#pragma once

#include <cstddef>
#include <expected>
#include <string>

namespace tsp {

struct Config {
    std::size_t num_cities = 350;
    std::size_t pop_size = 200;
    int num_children = 10;
    std::size_t max_gen_count = 1000;
    std::size_t max_stagnant_gens = 40;
};

// Parses CLI arguments, loads the TOML configuration, applies CLI overrides,
// and validates the result
std::expected<Config, std::string> parse_config(int argc, char *argv[]);

} // namespace tsp
