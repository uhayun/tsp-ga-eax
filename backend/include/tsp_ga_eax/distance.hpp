#pragma once

#include "tsp_ga_eax/city.hpp"
#include "tsp_ga_eax/edge.hpp"
#include "tsp_ga_eax/tour.hpp"

namespace tsp::ga::length {

// Returns air distance [km] between 2 points using the Haversine formula.
// Using the Haversine formula because it has up to ~0.5% error (typically less), so it's not worth
// using more precise formulas (e.g., Vincenty's)
double compute_dist(const City &city1, const City &city2);

// Wrapper function for computing distance between the edge's 2 cities
// using `compute_dist`
double compute_edge_len(const Edge &edge, const Cities &cities);

// Computes total distance of a tour by summing the distances between consecutive cities
double compute_tour_len(const Tour &tour, const Cities &cities);

} // namespace tsp::ga::length
