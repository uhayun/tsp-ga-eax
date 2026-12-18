#include "tsp_eax_ga/ga.hpp"
#include "tsp_eax_ga/config.hpp"
#include "tsp_eax_ga/crossover.hpp"
#include "tsp_eax_ga/distance.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <limits>
#include <print>
#include <random>
#include <ranges>
#include <stdexcept>
#include <utility>
#include <vector>

namespace tsp::ga {

namespace {

// Builds a single tour derived from cities by greedily
// getting the nearest unvisited each iteration to be the next city
Tour build_greedy_tour(const Cities &cities, std::mt19937_64 &rng) {
    std::size_t num_cities = cities.size();
    std::vector<bool> visited(num_cities, false);

    // Get a random start city
    std::uniform_int_distribution<std::size_t> distrib(0, num_cities - 1);
    std::size_t start_city_idx = distrib(rng);

    // Initialize tour with the random start city
    Tour tour;
    tour.reserve(num_cities);
    tour.push_back(start_city_idx);
    visited[start_city_idx] = true;

    for (std::size_t i = 1; i < num_cities; i++) {
        std::size_t curr_city_idx = tour.back();

        double best_dist = std::numeric_limits<double>::infinity();
        std::size_t nearest_city_idx = 0;
        bool found_next = false;

        // Find next unused nearest city
        for (std::size_t cand_city_idx = 0; cand_city_idx < num_cities; cand_city_idx++) {
            if (visited[cand_city_idx]) {
                continue;
            }

            double dist = compute_haversine_distance(cities[curr_city_idx], cities[cand_city_idx]);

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
        visited[nearest_city_idx] = true;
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
                // Edge 1's cities
                std::size_t edge1_a = tour[i];
                std::size_t edge1_b = tour[(i + 1) % num_cities];

                // Edge 2's cities
                std::size_t edge2_a = tour[j];
                std::size_t edge2_b = tour[(j + 1) % num_cities];

                const double before_dist =
                    compute_haversine_distance(cities[edge1_a], cities[edge1_b]) +
                    compute_haversine_distance(cities[edge2_a], cities[edge2_b]);

                const double after_dist =
                    compute_haversine_distance(cities[edge1_a], cities[edge2_a]) +
                    compute_haversine_distance(cities[edge1_b], cities[edge2_b]);

                if (after_dist < before_dist) {
                    std::ranges::reverse(tour.begin() + i + 1, tour.begin() + j + 1);
                    improved = true;
                }
            }
        }
    }
}

// Builds initial population of POP_SIZE tours,
// each constructed greedily then improved with a search heuristic
Tours build_init_pop(const Cities &cities, std::mt19937_64 &rng) {
    Tours pop;
    pop.reserve(Config::POP_SIZE);

    for (std::size_t i = 0; i < Config::POP_SIZE; i++) {
        Tour tour = build_greedy_tour(cities, rng);
        improve_tour(tour, cities);
        pop.push_back(std::move(tour));
        std::println("Initial tour {}/{}", i + 1, Config::POP_SIZE);
    }

    return pop;
}

// Converts tour's distance into a fitness score, the higher the score the better it is
double compute_fitness_score(const Tour &tour, const Cities &cities) {
    double dist = tour_len(tour, cities);

    // Fitness score is inversely proportional to distance
    // Add a small epsilon to avoid division by 0 (0 distance edge case)
    return 1.0 / (dist + 1e-9);
}

// Selects the shortest (best) tour from a set of NUM_CANDS candidates
// using tournament selection
std::size_t tournament_select_tour(const Tours &pop, const std::vector<double> &fitness_scores,
                                   std::mt19937_64 &rng, const int NUM_CANDS = 3) {
    assert(!pop.empty());

    std::uniform_int_distribution<std::size_t> distrib(0, pop.size() - 1);
    std::size_t best_cand_idx = distrib(rng);
    double best_score = fitness_scores[best_cand_idx];

    for (int i = 0; i < NUM_CANDS - 1; i++) {
        const std::size_t cand_idx = distrib(rng);
        const double cand_score = fitness_scores[cand_idx];

        if (best_score < cand_score) {
            // Current candidate becomes the best candidate
            best_cand_idx = cand_idx;
            best_score = cand_score;
        }
    }

    return best_cand_idx; // Best candidate from tournament
}

} // namespace

std::tuple<Tours, std::vector<double>, std::mt19937_64> init_ga(const Cities &cities) {
    std::random_device rd;
    std::mt19937_64 rng(rd());

    Tours pop = build_init_pop(cities, rng);

    std::vector<double> fitness_scores;
    fitness_scores.reserve(pop.size());

    for (const Tour &tour : pop) {
        fitness_scores.push_back(compute_fitness_score(tour, cities));
    }

    return {std::move(pop), std::move(fitness_scores), std::move(rng)};
}

Tour run_gen(Tours &pop, std::vector<double> &fitness_scores, std::mt19937_64 &rng,
             const Cities &cities) {
    const std::size_t parent_a_idx = tournament_select_tour(pop, fitness_scores, rng);
    const std::size_t parent_b_idx = tournament_select_tour(pop, fitness_scores, rng);

    ParentPairData parent_data = tsp::Crossover::init_crossover(pop[parent_a_idx], pop[parent_b_idx], cities);

    const Edges &edges_a = parent_data.edges_a;
    const AbCycles &cycles = parent_data.cycles;
    const AbCycleWeights &weights = parent_data.weights;
    const std::vector<int> &half_edge_counts = parent_data.cycle_half_edge_counts;

    if (cycles.empty()) {
        return pop[parent_a_idx];
    }

    Tour best_child;

    double best_len = std::numeric_limits<double>::infinity();

    for (int i = 0; i < Config::NUM_CHILDREN; i++) {
        Tour child =
            tsp::Crossover::crossover(cycles, edges_a, cities, weights, half_edge_counts, rng);
        const double len = tour_len(child, cities);

        if (len < best_len) {
            best_len = len;
            best_child = std::move(child);
        }
    }

    if (best_len > tour_len(pop[parent_a_idx], cities)) {
        return pop[parent_a_idx];
    }

    pop[parent_a_idx] = best_child;
    fitness_scores[parent_a_idx] = compute_fitness_score(best_child, cities);

    return best_child;
}

} // namespace tsp::ga
