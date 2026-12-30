
#pragma once

#include "city.hpp"
#include "tour.hpp"

#include <functional>
#include <random>
#include <vector>

namespace tsp::ga {

class Ga {
  public:
    // GA's one-time setup: seeds the RNG, builds the initial population,
    // and computes its tour lengths.
    // Keeps a reference to `loaded_cities`, so it must outlive this object
    explicit Ga(const Cities &loaded_cities);

    // Runs one GA generation (EAX adapted - no mutation step):
    // parents selection, offspring evaluation, offspring replacement.
    // The best child replaces parent A, unless it is longer
    void run_gen();

    // Runs GA generations until the stop condition is satisfied:
    // calling `on_gen` with the shortest tour after each one
    // TODO: temporary end-condition, check further
    void run(const std::function<void(const Tour &)> &on_gen);

    // Returns the shortest tour in the population
    [[nodiscard]] const Tour &get_shortest_tour() const;

  private:
    const Cities &cities;

    Tours pop;
    std::vector<double> fitness_scores; // Tour lengthes, shorter is better
    std::mt19937_64 rng;

    // Builds initial population of `POP_SIZE` tours,
    // each constructed greedily then improved with a search heuristic
    void build_init_pop();

    // Selects the shortest tour from a set of `NUM_CANDS` candidates
    // using tournament selection
    std::size_t select_tour(std::size_t num_cands = 3);
};

} // namespace tsp::ga
