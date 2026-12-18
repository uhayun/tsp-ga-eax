#include "tsp_ga_eax/ipc.hpp"

#include "tsp_ga_eax/city_loader.hpp"
#include "tsp_ga_eax/config.hpp"
#include "tsp_ga_eax/distance.hpp"
#include "tsp_ga_eax/frontend_launcher.hpp"
#include "tsp_ga_eax/ga.hpp"

#include <asio.hpp>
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

// Shapes a collection of cities into a JSON array,
// followed by a newline to mark the data transmission's termination
std::string cities_to_json(const cities &cities) {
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

void run() {
    using tcp = asio::ip::tcp;

    asio::io_context io;

    std::optional<tcp::acceptor> acceptor;
    tcp::socket socket(io);
    std::optional<Cities> cities;

    constexpr unsigned short FALLBACK_PORT_NUM = 56767;

    try {
        try {
            // Port 0: the OS assigns a free private port
            acceptor.emplace(io, tcp::endpoint(asio::ip::address_v4::loopback(), 0));
        } catch (const asio::system_error &) {
            acceptor.emplace(io,
                             tcp::endpoint(asio::ip::address_v4::loopback(), FALLBACK_PORT_NUM));
        }

        // Actual port number in use: dynamic, private from the OS (or the fallback)
        const unsigned short port_num = acceptor->local_endpoint().port();

        std::println("IPC server connection listening on port: {}", port_num);

        frontend::launch(port_num);
    } catch (const asio::system_error &e) {
        std::println(std::cerr, "Network initialization failed: {}", e.what());
        return;
    } catch (const std::exception &e) {
        std::println(std::cerr, "Failed to launch LÖVE2D frontend: {}", e.what());
        return;
    }

    try {
        bool connected = false;
        std::error_code accept_ec;

        acceptor->async_accept(socket, [&](const std::error_code &ec) {
            accept_ec = ec;
            connected = true;
        });

        // Block execution until LÖVE2D connects
        constexpr std::chrono::seconds LOVE2D_CONN_TIMEOUT(10);
        io.run_for(LOVE2D_CONN_TIMEOUT);

        if (!connected) {
            acceptor->cancel();
            throw std::runtime_error(
                std::format("LÖVE2D didn't connect in time ({}s)", LOVE2D_CONN_TIMEOUT.count()));
        }

        if (accept_ec) {
            throw std::system_error(accept_ec, "Failed to accept connection from LÖVE2D");
        }

        std::println("Connected!");

        // Disable Nagle's algorithm so tours are sent immediately instead of being buffered
        socket.set_option(tcp::no_delay(true));

        // Build & send once the cities array to LÖVE2D
        std::println("Load cities");
        cities = cities::load();

        std::println("Try sending cities");
        asio::write(socket, asio::buffer(ipc::cities_to_json(*cities)));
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
        InitCrossoverResult parent_data = ga::init_ga(*cities);

        std::size_t gen_count = 0;
        std::size_t stagnant_gens = 0;
        double best_tour_len = std::numeric_limits<double>::max();

        // Temporary end-condition, later will benchmark/further check
        while (stagnant_gens < Config::MAX_STAGNANT_GENS && gen_count < Config::MAX_GEN_COUNT) {
            std::println("Compute tour. Generation: {}", gen_count);
            Tour curr_tour =
                ga::run_gen(parent_data.pop, parent_data.fitness_scores, parent_data.rng, *cities);
            gen_count++;

            double curr_tour_len = tsp::ga::tour_len(curr_tour, *cities);

            // Tour improved
            if (curr_tour_len < best_tour_len) {
                best_tour_len = curr_tour_len;
                stagnant_gens = 0;
            } else {
                stagnant_gens++;
            }

            // Send the chosen tour to LÖVE2D to draw each generation
            std::println("Try sending tour to Lua");
            asio::write(socket, asio::buffer(tour_to_json(curr_tour)));

            char ack;
            asio::read(socket, asio::buffer(&ack, 1));
        }
    } catch (const asio::system_error &e) {
        std::println(std::cerr, "LÖVE2D disconnected mid-simulation: {}", e.what());
    }
}

} // namespace tsp::ipc
