#pragma once

#include "city.hpp"
#include "edge.hpp"

#include <cmath>
#include <numbers>

namespace tsp::ga {

// Returns air distance [km] between 2 points using Haversine formula
// < ~0.5% error (typically less), not worth using more precise formulas (e.g., Vincenty's)
inline double compute_haversine_distance(const City &city1, const City &city2) {
    // Convert coordinates (in degrees) to radians
    auto degrees_to_radians = [](const double deg) { return deg * std::numbers::pi / 180.0; };

    const double lat1 = degrees_to_radians(city1.lat);
    const double lng1 = degrees_to_radians(city1.lng);
    const double lat2 = degrees_to_radians(city2.lat);
    const double lng2 = degrees_to_radians(city2.lng);

    // Differences in latitude/longitude between the 2 points (radians)
    const double delta_lat = lat2 - lat1;
    const double delta_lng = lng2 - lng1;

    // Compute haversine of the central angle in order to compute angular distance ("c") later
    const double a = std::pow(std::sin(delta_lat / 2.0), 2) +
                     std::cos(lat1) * std::cos(lat2) * std::pow(std::sin(delta_lng / 2.0), 2);

    // Compute angular distance (radians)
    const double c = 2 * std::atan2(std::sqrt(a), std::sqrt(1 - a));

    constexpr double EARTH_RADIUS_KM = 6371.0;
    return EARTH_RADIUS_KM * c; // Air distance (km)
}

// Wrapper function for computing distance between the edge's 2 cities
// using `compute_haversine_distance`
inline double compute_edge_len(const Edge &edge, const Cities &cities) {
    const City &from = cities[edge.from];
    const City &to = cities[edge.to];

    return compute_haversine_distance(from, to);
}

// Computes total distance of a tour by summing the distances between consecutive cities
inline double compute_tour_len(const Tour &tour, const Cities &cities) {
    double len = 0.0;
    for (std::size_t i = 0; i < tour.size(); i++) {
        len += tsp::ga::compute_edge_len({tour[i], tour[(i + 1) % tour.size()]}, cities);
    }

    return len;
}

} // namespace tsp::ga
