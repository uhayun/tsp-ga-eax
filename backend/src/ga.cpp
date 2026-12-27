#include "tsp_ga_eax/ga.hpp"

#include "tsp_ga_eax/config_loader.hpp"
#include "tsp_ga_eax/crossover.hpp"
#include "tsp_ga_eax/distance.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <limits>
#include <print>
#include <random>
#include <ranges>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace tsp::ga {

namespace {

// Builds a single tour derived from cities by greedily
// getting the nearest unvisited each iteration to be the next city
Tour build_greedy_tour(const Cities &cities, std::mt19937_64 &rng) {
    std::size_t num_cities = cities.size();
    std::vector<bool> is_visited(num_cities, false);

    // Get a random start city
    std::uniform_int_distribution<std::size_t> distrib(0, num_cities - 1);
    std::size_t start_city_idx = distrib(rng);

    // Initialize tour with the random start city
    Tour tour;
    tour.reserve(num_cities);
    tour.push_back(start_city_idx);
    is_visited[start_city_idx] = true;

    for (std::size_t i = 1; i < num_cities; i++) {
        std::size_t curr_city_idx = tour.back();

        auto best_dist = std::numeric_limits<double>::infinity();
        std::size_t nearest_city_idx = 0;
        bool found_next = false;

        // Find next unused nearest city
        for (std::size_t cand_city_idx = 0; cand_city_idx < num_cities; cand_city_idx++) {
            if (is_visited[cand_city_idx]) {
                continue;
            }

            double dist = length::compute_dist(cities[curr_city_idx], cities[cand_city_idx]);

            if (dist < best_dist) {
                best_dist = dist;
                nearest_city_idx = cand_city_idx;
                found_next = true;
            }
        }

        // Sanity check: was a next city found?
        if (!found_next) {
            throw std::logic_error("No unvisited city found");
        }

        tour.push_back(nearest_city_idx);
        is_visited[nearest_city_idx] = true;
    }

    return tour;
}

// Improves a tour using a search heuristic: repeatedly finds a pair of edges whose
// swapping shortens the tour, until it finds no improving swap left
void improve_tour(Tour &tour, const Cities &cities) {
    const std::size_t num_cities = cities.size();
    bool improved = true;

    // Keep until no swap improvement is left/found
    while (improved) {
        improved = false;

        for (std::size_t i = 0; i < num_cities - 1; i++) {
            for (std::size_t j = i + 1; j < num_cities; j++) {
                std::size_t edge1_a = tour[i];
                std::size_t edge1_b = tour[(i + 1) % num_cities];

                std::size_t edge2_a = tour[j];
                std::size_t edge2_b = tour[(j + 1) % num_cities];

                const double before_dist = length::compute_dist(cities[edge1_a], cities[edge1_b]) +
                                           length::compute_dist(cities[edge2_a], cities[edge2_b]);

                const double after_dist = length::compute_dist(cities[edge1_a], cities[edge2_a]) +
                                          length::compute_dist(cities[edge1_b], cities[edge2_b]);

                if (after_dist < before_dist) {
                    std::ranges::reverse(std::span{tour}.subspan(i + 1, j - i));

                    improved = true;
                }
            }
        }
    }
}

} // namespace

// Builds initial population of `POP_SIZE` tours,
// each constructed greedily then improved with a search heuristic
void Ga::build_init_pop() {
    pop.reserve(get_config().pop_size);

    for (std::size_t i = 0; i < get_config().pop_size; i++) {
        Tour tour = build_greedy_tour(cities, rng);
        improve_tour(tour, cities);
        pop.push_back(std::move(tour));
        std::println("Initial tour {}/{}", i + 1, get_config().pop_size);
    }
}

// Tournament-selects the shortest (best) tour from a set of `num_cands` candidates
std::size_t Ga::select_tour(const std::size_t num_cands) {
    assert(!pop.empty());

    std::uniform_int_distribution<std::size_t> distrib(0, pop.size() - 1);
    std::size_t best_cand_idx = distrib(rng);
    double best_score = fitness_scores[best_cand_idx];

    for (std::size_t i = 0; i < num_cands - 1; i++) {
        const std::size_t cand_idx = distrib(rng);
        const double cand_score = fitness_scores[cand_idx];

        if (cand_score < best_score) {
            // Current candidate becomes the best candidate
            best_cand_idx = cand_idx;
            best_score = cand_score;
        }
    }

    return best_cand_idx;
}

Ga::Ga(const Cities &cities) : cities(cities), rng(std::random_device{}()) {
    build_init_pop();

    fitness_scores.reserve(pop.size());

    for (const auto &tour : pop) {
        fitness_scores.push_back(length::compute_tour_len(tour, cities));
    }
}

void Ga::run_gen() {
    const std::size_t parent_a_idx = select_tour();
    const std::size_t parent_b_idx = select_tour();

    const eax::InitCrossoverResult parent_data =
        eax::init_crossover(pop[parent_a_idx], pop[parent_b_idx], cities);

    const eax::Edges &edges_a = parent_data.edges;
    const eax::AbCycles &cycles = parent_data.ab_cycles;
    const eax::AbCycleWeights &weights = parent_data.ab_cycle_weights;
    const std::vector<std::size_t> &half_edge_counts = parent_data.cycle_half_edge_counts;

    if (cycles.empty()) {
        return;
    }

    Tour best_child;
    double best_len = std::numeric_limits<double>::infinity();

    for (std::size_t i = 0; i < get_config().num_children; i++) {
        Tour child = eax::crossover(cycles, edges_a, cities, weights, half_edge_counts, rng);
        const double len = length::compute_tour_len(child, cities);

        if (len < best_len) {
            best_len = len;
            best_child = std::move(child);
        }
    }

    if (best_len > fitness_scores[parent_a_idx]) {
        return;
    }

    fitness_scores[parent_a_idx] = best_len;
    pop[parent_a_idx] = std::move(best_child);
}

const Tour &Ga::get_shortest_tour() const {
    return pop[std::ranges::distance(fitness_scores.begin(),
                                     std::ranges::min_element(fitness_scores))];
}

void Ga::run(const std::function<void(const Tour &)> &on_gen) {
    std::println("Running the GA");

    std::size_t gen_count = 0;
    std::size_t consecutive_non_improving_gens = 0;
    auto shortest_tour_len = std::numeric_limits<double>::max();

    while (consecutive_non_improving_gens < get_config().max_consecutive_non_improving_gens &&
           gen_count < get_config().max_gens_count) {
        run_gen();
        gen_count++;

        const Tour &tour = get_shortest_tour();
        const double tour_len = length::compute_tour_len(tour, cities);

        if (tour_len < shortest_tour_len) {
            shortest_tour_len = tour_len;
            consecutive_non_improving_gens = 0;
        } else {
            consecutive_non_improving_gens++;
        }

        std::println("Generation: {}. Current tour length: {:.1f}. Best tour's length: {:.1f}",
                     gen_count, tour_len, shortest_tour_len);

        on_gen(tour);
    }
}

} // namespace tsp::ga
