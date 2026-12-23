
#pragma once

#include "city.hpp"
#include "tour.hpp"

#include <random>
#include <vector>

namespace tsp::ga {

class Ga {
  public:
    explicit Ga(const Cities &cities);

    // Runs one generation of the GA (EAX adapted - no mutation step):
    // parents selection, offspring evaluation, offspring replacement.
    // The best child replaces parent A, unless it is longer
    void run_gen();

    // Returns the shortest tour in the population
    const Tour &best_tour() const;

  private:
    const Cities &cities;

    Tours pop;
    std::vector<double> fitness_scores; // Tour lengthes, the shorter - the better
    std::mt19937_64 rng;

    // Builds initial population of POP_SIZE tours,
    // each constructed greedily then improved with a search heuristic
    void build_init_pop();

    // Converts tour's distance into a fitness score, the higher the score the better it is
    double compute_fitness_score(const Tour &tour) const;

    // Selects the shortest (best) tour from a set of NUM_CANDS candidates
    // using tournament selection
    std::size_t tournament_select_tour(const int NUM_CANDS = 3);
};

} // namespace tsp::ga
