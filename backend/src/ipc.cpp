#include "tsp_ga_eax/ipc.hpp"

#include "tsp_ga_eax/city_loader.hpp"
#include "tsp_ga_eax/config_loader.hpp"
#include "tsp_ga_eax/distance.hpp"
#include "tsp_ga_eax/frontend_launcher.hpp"
#include "tsp_ga_eax/ga.hpp"
#include "tsp_ga_eax/tour.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <format>
#include <iostream>
#include <limits>
#include <optional>
#include <print>
#include <string>
#include <system_error>

namespace tsp::ipc {

namespace {

using Json = nlohmann::json;
using namespace std::chrono_literals;

constexpr std::chrono::seconds ACK_TIMEOUT = 10s;
constexpr std::chrono::seconds LOVE2D_CONN_TIMEOUT = 10s;

// Shapes a collection of cities into a JSON array,
// followed by a newline to mark the data transmission's termination
std::string cities_to_json(const Cities &cities) {
    Json json = Json::array();

    for (const City &city : cities) {
        json.push_back({{"lat", city.lat}, {"lng", city.lng}});
    }

    return json.dump() + '\n';
}

// Shapes a cities-tour into a JSON array,
// followed by a newline to mark the data transmission's termination
std::string tour_to_json(const Tour &tour) { return Json(tour).dump() + '\n'; }

} // namespace

IpcServer::IpcServer() : socket_(io_) {}

void IpcServer::init() {
    try {
        try {
            // Port 0: the OS assigns a free private port
            acceptor_.emplace(io_, tcp::endpoint(asio::ip::address_v4::loopback(), 0));
        } catch (const asio::system_error &) {
            acceptor_.emplace(io_,
                              tcp::endpoint(asio::ip::address_v4::loopback(), FALLBACK_PORT_NUM));
        }

        // Actual port number in use: dynamic, private from the OS (or the fallback)
        const unsigned short port_num = acceptor_->local_endpoint().port();

        std::println("IPC server connection listening on port: {}", port_num);

        frontend::launch(port_num);
    } catch (const asio::system_error &e) {
        std::println(std::cerr, "Network initialization failed: {}", e.what());
        throw;
    } catch (const std::exception &e) {
        std::println(std::cerr, "Failed to launch LÖVE2D frontend: {}", e.what());
        throw;
    }
}

void IpcServer::connect() {
    bool is_connected = false;
    std::error_code accept_ec;

    acceptor_->async_accept(socket_, [&](const std::error_code &ec) {
        accept_ec = ec;
        is_connected = true;
    });

    // Block execution until LÖVE2D connects
    io_.run_for(LOVE2D_CONN_TIMEOUT);

    if (!is_connected) {
        acceptor_->cancel();
        throw std::runtime_error(
            std::format("LÖVE2D didn't connect in time ({}s)", LOVE2D_CONN_TIMEOUT.count()));
    }

    if (accept_ec) {
        throw std::system_error(accept_ec, "Failed to accept connection from LÖVE2D");
    }

    std::println("Connected!");

    // Disable Nagle's algorithm so tours are sent immediately instead of being buffered
    socket_.set_option(tcp::no_delay(true));
}

void IpcServer::wait_for_ack() {
    char ack{};
    bool is_timed_out = false;
    bool is_read_completed = false;
    std::error_code read_ec;

    io_.restart();

    asio::steady_timer timer(io_);
    timer.expires_after(ACK_TIMEOUT);

    asio::async_read(socket_, asio::buffer(&ack, 1), [&](const std::error_code &ec, std::size_t) {
        read_ec = ec;
        is_read_completed = true;
        timer.cancel();
    });

    timer.async_wait([&](const std::error_code &ec) {
        if (!ec && !is_read_completed) {
            is_timed_out = true;
            socket_.cancel();
        }
    });

    io_.run();

    if (is_timed_out) {
        throw asio::system_error(asio::error::timed_out,
                                 "Timed out waiting for LÖVE2D acknowledgement");
    }

    if (read_ec) {
        throw asio::system_error(read_ec, "Failed to receive LÖVE2D acknowledgement");
    }

    if (ack != '\n') {
        throw std::runtime_error("Invalid acknowledgement received from LÖVE2D");
    }
}

void IpcServer::send_cities(const Cities &cities) {
    std::println("Try sending cities to LÖVE2D");
    asio::write(socket_, asio::buffer(cities_to_json(cities)));

    wait_for_ack();
}

void IpcServer::send_tour(const Tour &tour) {
    std::println("Try sending tour to LÖVE2D");
    asio::write(socket_, asio::buffer(tour_to_json(tour)));

    wait_for_ack();
}

void IpcServer::run() {
    std::optional<Cities> loaded_cities;

    try {
        init();
    } catch (const asio::system_error &) {
        return;
    } catch (const std::exception &) {
        return;
    }

    try {
        connect();

        // Build & send once the cities array to LÖVE2D
        std::println("Load cities");
        loaded_cities = cities::load();

        std::println("Try sending cities");
        send_cities(*loaded_cities);
        std::println("Cities sent");
    } catch (const std::system_error &e) {
        std::println(std::cerr, "TCP handshake failed: {}", e.what());
        return;
    } catch (const std::exception &e) {
        std::println(std::cerr, "Failed to load cities: {}", e.what());
        return;
    }

    try {
        std::println("Initialize GA");
        ga::Ga solver(*loaded_cities);

        std::size_t gen_count = 0;
        std::size_t stagnant_gens = 0;
        double best_tour_len = std::numeric_limits<double>::max();

        // Temporary end-condition, later will benchmark/further check
        while (stagnant_gens < get_config().max_stagnant_gens &&
               gen_count < get_config().max_gens_count) {
            std::println("Compute tour. Generation: {}", gen_count);
            solver.run_gen();
            gen_count++;

            const Tour &curr_tour = solver.best_tour();
            double curr_tour_len = tsp::ga::compute_tour_len(curr_tour, *loaded_cities);

            std::println("gen {} len {:.1f} best {:.1f}", gen_count, curr_tour_len, best_tour_len);

            // Tour improved
            if (curr_tour_len < best_tour_len) {
                best_tour_len = curr_tour_len;
                stagnant_gens = 0;
            } else {
                stagnant_gens++;
            }

            send_tour(curr_tour);
        }
    } catch (const asio::system_error &e) {
        std::println(std::cerr, "IPC communication failed: {}", e.what());
    } catch (const std::exception &e) {
        std::println(std::cerr, "Failed during GA simulation: {}", e.what());
    }
}

} // namespace tsp::ipc
