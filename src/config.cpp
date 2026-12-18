#include "tsp_eax_ga/config.hpp"

#include <CLI/CLI.hpp>
#include <filesystem>
#include <glaze/toml.hpp>

namespace Tsp {

std::expected<Config, std::string> parse_config(int argc, char *argv[]) {
    CLI::App app{"TSP EAX Genetic Algorithm Solver"};

    std::filesystem::path config_path = "config.toml";
    app.add_option("-c,--config", config_path, "Path to TOML config file");

    // Pre-parse only `--config` first so we know which TOML file to load
    app.allow_extras();
    try {
        app.parse(argc, argv);
    } catch (const CLI::ParseError &e) {
        return std::unexpected(e.what());
    }

    // Load the TOML file automatically into the struct, or generate default `config.toml`
    Config config{};
    if (std::filesystem::exists(config_path)) {
        std::string buffer;
        if (const auto ec = glz::read_file_toml(config, config_path.string(), buffer); ec) {
            return std::unexpected("TOML error: " + glz::format_error(ec, buffer));
        }
    } else if (config_path == "config.toml") {
        std::string buffer;
        if (const auto ec = glz::write_file_toml(config, config_path.string(), buffer); ec) {
            return std::unexpected("Failed to write default config.toml: " +
                                   glz::format_error(ec, buffer));
        }
    } else {
        return std::unexpected("Config file does not exist: " + config_path.string());
    }

    // Register CLI flags to override the loaded TOML values
    app.allow_extras(false);
    app.add_option("--cities", config.num_cities, "Number of cities");
    app.add_option("--pop-size", config.pop_size, "Population size");
    app.add_option("--children", config.num_children, "Children per parent pair");
    app.add_option("--max-gens", config.max_gen_count, "Maximum generations");
    app.add_option("--stagnant", config.max_stagnant_gens, "Max stagnant generations");

    try {
        app.parse(argc, argv);
    } catch (const CLI::ParseError &e) {
        return std::unexpected(e.what());
    }

    if (config.num_cities < 3) {
        return std::unexpected("Invalid parameter value: cities must be at least 3");
    }
    if (config.pop_size < 2) {
        return std::unexpected("Invalid parameter value: pop-size must be at least 2");
    }
    if (config.num_children < 1) {
        return std::unexpected("Invalid parameter value: children must be at least 1");
    }

    return config;
}

} // namespace Tsp
