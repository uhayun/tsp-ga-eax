#include "tsp_ga_eax/config_loader.hpp"

#include <CLI/CLI.hpp>
#include <glaze/toml.hpp>

#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace tsp {

namespace {

constexpr int MAX_ARGS = 5;
constexpr std::string_view PATH = "config.toml";
constexpr std::uintmax_t MAX_CONFIG_FILE_SIZE_BYTES = std::uintmax_t{16} * 1024;

Config g_config;

constexpr std::size_t MIN_CITIES = 3;
constexpr std::size_t MAX_CITIES = 400;
constexpr std::size_t MIN_POP_SIZE = 2;
constexpr std::size_t MAX_POP_SIZE = 100;
constexpr std::size_t MAX_CHILDREN = 20;
constexpr std::size_t MAX_GENS = 2000;
constexpr std::size_t MAX_NON_IMPROVING_GENS = 100;

} // namespace

std::expected<Config, std::string> ConfigLoader::load(int argc, char *argv[]) const {
    Config config{};

    if (const std::expected<void, std::string> result = load_toml(config); !result) {
        return std::unexpected(result.error());
    }

    if (const std::expected<void, std::string> result = parse_args(config, argc, argv); !result) {
        return std::unexpected(result.error());
    }

    if (const std::expected<void, std::string> result = validate(config); !result) {
        return std::unexpected(result.error());
    }

    return config;
}

std::expected<void, std::string> ConfigLoader::load_toml(Config &config) const {
    std::string buffer;

    std::error_code ec;
    const bool exists = std::filesystem::exists(PATH, ec);

    if (ec) {
        return std::unexpected(std::format("Failed to check config file: {}", ec.message()));
    }

    if (!exists) {
        const glz::error_ctx err = glz::write_file_toml(config, PATH, buffer);

        if (err) {
            return std::unexpected(glz::format_error(err, buffer));
        }

        return {};
    }

    std::ifstream file(std::filesystem::path(PATH), std::ios::binary);

    if (!file) {
        return std::unexpected("Failed to open configuration file.");
    }

    buffer.resize(MAX_CONFIG_FILE_SIZE_BYTES + 1);

    file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));

    const std::streamsize bytes_read = file.gcount();

    if (file.bad()) {
        return std::unexpected("Failed to read configuration file.");
    }

    if (std::cmp_greater(bytes_read, MAX_CONFIG_FILE_SIZE_BYTES)) {
        return std::unexpected("Configuration file is too large, you mighty hacker!");
    }

    buffer.resize(static_cast<std::size_t>(bytes_read));

    const glz::error_ctx err = glz::read_toml(config, buffer);

    if (err) {
        return std::unexpected(glz::format_error(err, buffer));
    }

    return {};
}

std::expected<void, std::string> ConfigLoader::parse_args(Config &config, int argc,
                                                          char *argv[]) const {
    if (argc > MAX_ARGS + 1) {
        return std::unexpected("Too many arguments. Enter 0-5 arguments.");
    }

    CLI::App app{"TSP Solver and Visualizer"};

    app.add_option("num_cities", config.num_cities);
    app.add_option("pop_size", config.pop_size);
    app.add_option("num_children", config.num_children);
    app.add_option("max_gens_count", config.max_gens_count);
    app.add_option("max_consecutive_non_improving_gens", config.max_consecutive_non_improving_gens);

    try {
        app.parse(argc, argv);
    } catch (const CLI::ParseError &error) {
        return std::unexpected(error.what());
    }

    return {};
}

std::expected<void, std::string> ConfigLoader::validate(const Config &config) const {
    if (config.num_cities < MIN_CITIES || config.num_cities > MAX_CITIES) {
        return std::unexpected("num_cities must be 3-400");
    }

    if (config.pop_size < MIN_POP_SIZE || config.pop_size > MAX_POP_SIZE) {
        return std::unexpected("pop_size must be 2-100");
    }

    if (config.num_children < 1 || config.num_children > MAX_CHILDREN) {
        return std::unexpected("num_children must be 1-20");
    }

    if (config.max_gens_count < 1 || config.max_gens_count > MAX_GENS) {
        return std::unexpected("max_gens_count must be 1-2000");
    }

    if (config.max_consecutive_non_improving_gens > MAX_NON_IMPROVING_GENS) {
        return std::unexpected("max_non_improving_gens must be 1-100");
    }

    if (config.proxy_url.empty() || config.proxy_url.ends_with('/')) {
        return std::unexpected("proxy_url must be set, without a trailing slash");
    }

    return {};
}

const Config &get_config() { return g_config; }

void set_config(Config config) { g_config = config; }

} // namespace tsp
