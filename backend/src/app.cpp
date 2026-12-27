#include "tsp_ga_eax/app.hpp"

#include "tsp_ga_eax/city_loader.hpp"
#include "tsp_ga_eax/ga.hpp"

#include <iostream>
#include <optional>
#include <print>
#include <system_error>

namespace tsp {

void run_app(ipc::IpcServer &server) {
    std::optional<Cities> loaded_cities;

    server.init();

    try {
        server.connect();

        std::println("Load cities");
        loaded_cities = cities::load();

        std::println("Try sending cities");
        server.send_cities(*loaded_cities);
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
        solver.run([&](const Tour &tour) { server.send_tour(tour); });
    } catch (const asio::system_error &e) {
        std::println(std::cerr, "IPC communication failed: {}", e.what());
    } catch (const std::exception &e) {
        std::println(std::cerr, "Failed during GA simulation: {}", e.what());
    }
}

} // namespace tsp