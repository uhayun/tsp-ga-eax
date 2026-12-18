#include "tsp_ga_eax/ipc.hpp"

#include <curl/curl.h>
#include <dotenv/dotenv.hpp>

#include <iostream>
#include <print>
#include <stdexcept>
#include <string>

using namespace tsp;

int main() {
    dotenv::load(".env");

    const auto username = dotenv::get<std::string>("GEONAMES_USERNAME");
    std::println("GEONAMES_USERNAME loaded: {}", username.has_value());

    curl_global_init(CURL_GLOBAL_DEFAULT);

    try {
        ipc::run();
    } catch (const std::exception &e) {
        std::println(std::cerr, "Error: {}", e.what());
        curl_global_cleanup();
        return 1;
    }

    curl_global_cleanup();

    return 0;
}
