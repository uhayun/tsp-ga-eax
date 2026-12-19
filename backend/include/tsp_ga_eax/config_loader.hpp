
#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>

namespace tsp {

struct Config {
    std::size_t num_cities = 300;
    std::size_t pop_size = 50;
    std::size_t num_children = 10; // Several children a parent-pair, keeping the shortest (best)
    std::size_t max_gens_count = 1000;
    std::size_t max_stagnant_gens = 40; // Maximum generations without improvement before stopping
};

// Loads TOML configuration, applies CLI overrides, and validates the result
class ConfigLoader {
  public:
    // Loads default configuration, applies TOML and terminal argument overrides, then validates
    std::expected<Config, std::string> load(int argc, char *argv[]) const;

  private:
    // Loads configuration from TOML, creates it with defaults if missing, and handles file safety
    std::expected<void, std::string> load_toml(Config &config) const;

    // Parses positional command-line arguments, overrides TOML values, and rejects invalid
    // arguments
    std::expected<void, std::string> parse_args(Config &config, int argc, char *argv[]) const;

    // Validates configuration values against their allowed ranges
    std::expected<void, std::string> validate(const Config &config) const;
};

// Read-only access to the active configuration
const Config &get_config();

// Sets the active configuration, call once from main
void set_config(Config config);

} // namespace tsp
