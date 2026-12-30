#pragma once

#include <cstddef>

// Represents an edge {from_idx, to_idx} between 2 cities in a tour
struct Edge {
    std::size_t from;
    std::size_t to;

    bool operator==(const Edge &) const = default;
};
