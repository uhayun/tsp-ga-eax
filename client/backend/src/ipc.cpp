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

constexpr std::chrono::seconds ACK_TIMEOUT = 20s; // Longer than the proxy's 15s map fetch timeout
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
        acceptor_.emplace(io_, tcp::endpoint(asio::ip::address_v4::loopback(), 0));
    } catch (const asio::system_error &) {
        acceptor_.emplace(io_, tcp::endpoint(asio::ip::address_v4::loopback(), FALLBACK_PORT_NUM));
    }

    const unsigned short port_num = acceptor_->local_endpoint().port();

    std::println("IPC server connection listening on port: {}", port_num);

    frontend::launch(port_num);
}

void IpcServer::connect() {
    if (!acceptor_) {
        throw std::logic_error(R"("IpcServer::init" must be called before "connect")");
    }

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

} // namespace tsp::ipc
