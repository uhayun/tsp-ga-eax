
#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>

namespace tsp {

namespace {

constexpr std::size_t DEFAULT_NUM_CITIES = 300;
constexpr std::size_t DEFAULT_POP_SIZE = 50;
constexpr std::size_t DEFAULT_NUM_CHILDREN = 10;
constexpr std::size_t DEFAULT_MAX_GENS_COUNT = 1000;
constexpr std::size_t DEFAULT_MAX_NON_IMPROVING_GENS = 40;
constexpr std::string_view DEFAULT_PROXY_URL = "http://localhost:8080";

} // namespace

struct Config {
    std::size_t num_cities = DEFAULT_NUM_CITIES;
    std::size_t pop_size = DEFAULT_POP_SIZE;
    std::size_t num_children = DEFAULT_NUM_CHILDREN; // Several children a parent-pair, keeping the shortest (best)
    std::size_t max_gens_count = DEFAULT_MAX_GENS_COUNT;
    std::size_t max_consecutive_non_improving_gens = DEFAULT_MAX_NON_IMPROVING_GENS;
    std::string proxy_url{DEFAULT_PROXY_URL};
};

// Loads TOML configuration, applies CLI overrides, and validates the result
class ConfigLoader {
  public:
    // Loads default configuration, applies TOML and terminal argument overrides, then validates
    std::expected<Config, std::string> load(int argc, char *argv[]) const;

  private:
    // Loads configuration from TOML, creates it with defaults if missing, and handles file safety
    std::expected<void, std::string> load_toml(Config &config) const;

    // Parses positional command-line arguments, overrides TOML values,
    // and rejects invalid arguments
    std::expected<void, std::string> parse_args(Config &config, int argc, char *argv[]) const;

    // Validates configuration values against their allowed ranges
    [[nodiscard]] std::expected<void, std::string> validate(const Config &config) const;
};

// Read-only access to the active configuration
const Config &get_config();

// Sets the active configuration, call once from main
void set_config(Config config);

} // namespace tsp
