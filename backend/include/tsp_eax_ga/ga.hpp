#pragma once

#include "city.hpp"
#include "tour.hpp"

#include <random>
#include <vector>

namespace tsp::ga {

struct InitGaResult {
    Tours pop;
    std::vector<double> fitness_scores;
    std::mt19937_64 rng;
};

// Initializes the GA by doing things which need to be done once:
//   - Creating the true random number generator
//   - Building the initial population
//   - Computing the initial population's fitness scores
// Returns: the population, corresponding fitness scores, random number generator
InitGaResult init_ga(const Cities &cities);

// Runs one generation of the GA (EAX adapted - no mutation step):
// parents selection, offspring evaluation, offspring replacement.
// Returns the best of NUM_CHILDREN offspring children
Tour run_gen(Tours &pop, std::vector<double> &fitness_scores, std::mt19937_64 &rng,
             const Cities &cities);

} // namespace tsp::ga
