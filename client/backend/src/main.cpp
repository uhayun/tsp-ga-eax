#include "tsp_ga_eax/app.hpp"
#include "tsp_ga_eax/config_loader.hpp"
#include "tsp_ga_eax/ipc.hpp"

#include <curl/curl.h>

#include <expected>
#include <iostream>
#include <print>
#include <stdexcept>
#include <string>
#include <system_error>

using namespace tsp;

int main(int argc, char *argv[]) {
    // Load configuration: defaults -> config.toml -> CLI overrides, then validate
    const std::expected<Config, std::string> config = ConfigLoader{}.load(argc, argv);
    if (!config) {
        std::cerr << config.error() << '\n';
        return 1;
    }
    set_config(*config);

    curl_global_init(CURL_GLOBAL_DEFAULT);

    try {
        ipc::IpcServer ipc;
        run_app(ipc);
    } catch (const std::exception &e) {
        std::println(std::cerr, "Error: {}", e.what());
        curl_global_cleanup();
        return 1;
    }

    curl_global_cleanup();
    return 0;
}
