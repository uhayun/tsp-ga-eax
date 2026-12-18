#pragma once

#include "city.hpp"
#include "edge.hpp"
#include "tour.hpp"

#include <cstddef>
#include <random>
#include <unordered_set>
#include <utility>
#include <vector>

namespace eax {

class Crossover {
  public:
    // Labels whether edge is from parent A/B
    enum class Parent { A, B };

    // Labels an ordinary edge with its originating parent
    struct TaggedEdge {
        Edge edge;
        Parent parent;
    };

    // Measurements of how cycles relate to each other
    struct AbCycleWeights {
        // Number of cities cycle `i` shares with other cycles in common
        std::vector<int> shared_cities_total;

        // Number of cities cycles `i` and `j` have in common
        std::vector<std::vector<int>> shared_cities_between;
    };

    using Edges = std::vector<Edge>;
    using AbCycle = std::vector<TaggedEdge>;
    using AbCycles = std::vector<AbCycle>; // Full set of AB-cycles from the AB-graph

    // Per-parent-pair data computed once by init_crossover and reused for every
    // child
    struct ParentPairData {
        Edges edges_a;
        AbCycles cycles;
        AbCycleWeights weights;
        std::vector<int> cycle_half_edge_counts;
    };

    // TODO: comment here
    [[nodiscard]] static ParentPairData init_crossover(const Tour &parent_a, const Tour &parent_b,
                                                       const Cities &cities);

    // TODO: change comment:
    // Performs Edge Assembly Crossover (EAX) between 2 parent tours,
    // and returns the resulting offspring (child)
    [[nodiscard]] static Tour crossover(const AbCycles &cycles, const Edges &edges_a,
                                        const Cities &cities, const AbCycleWeights &weights,
                                        const std::vector<int> &cycle_half_edge_counts,
                                        std::mt19937_64 &rng);

  private:
    // Hash function for using a `TaggedEdge` in an `unordered_set`
    struct TaggedEdgeHash {
        std::size_t operator()(const TaggedEdge &te) const noexcept;
    };

    // Equality function for using a `TaggedEdge` in an `unordered_set`
    // 2 `TaggedEdge`s are considered equal if they:
    // connect the same cities + come from the same parent
    struct TaggedEdgeEqual {
        bool operator()(const TaggedEdge &lhs, const TaggedEdge &rhs) const noexcept;
    };

    using EdgeKey = std::pair<std::size_t, std::size_t>;

    // Hash function for using an `EdgeKey` in an `unordered_set`
    struct EdgeHash {
        std::size_t operator()(const EdgeKey &key) const noexcept;
    };

    // A set of edges, edges order doesn't matter, O(1) average
    // insert/erase/lookup
    using EdgeSet = std::unordered_set<EdgeKey, EdgeHash>;

    // Same as `EdgeSet`, but carries origin parent tag (A/B)
    using TaggedEdgeSet = std::unordered_set<TaggedEdge, TaggedEdgeHash, TaggedEdgeEqual>;

    using TaggedEdges = std::vector<TaggedEdge>;
    using AbGraph = std::vector<std::vector<TaggedEdge>>;
    using ESet = std::vector<AbCycle>; // Selected subset forming the E-set
    using Subtours = std::vector<Edges>;

    // Extracts all edges from a tour, including the closing edge
    // from the last city to the first using modulo the tour length
    // e.g., { 1, 4, 2, 3 } to { (1, 4), (4, 2), (2, 3), (3, 1) }
    static Edges get_edges(const Tour &tour);

    // Labels each edge with the parent (A or B) it originated from
    static TaggedEdges tag_edges_with_parent(const Edges &edges_a, const Edges &edges_b);

    // Builds the AB adjacency graph used to search for AB-cycles
    // Contains just A-only edges or B-only edges, does not contain A and B shared
    // edges Example AB adjacency graph:
    //
    // graph[0] = {
    //     { {0, 1}, Parent::A },
    //     { {1, 4}, Parent::B }
    // };
    static AbGraph build_ab_graph(const TaggedEdges &edges, std::size_t num_cities);

    // Transforms the AB-graph into AB-cycles by repeatedly walking an alternating
    // path between A/B edges from an arbitrary edge until returning to the
    // starting city
    static AbCycles build_ab_cycles(const AbGraph &graph, const TaggedEdges &edges);

    // Builds measurements (weights) for each cycle based on their relationships
    static AbCycleWeights build_ab_cycle_weights(const AbCycles &cycles, std::size_t num_cities);

    // Gets half the number of edges for each cycle
    static std::vector<int> get_cycle_half_edge_counts(const AbCycles &cycles);

    // Selects a subset (E-set) of AB-cycles to form the E-set for the crossover
    // operation Starts from a random anchor cycle and adds cycles built around it
    // to build an initial E-set, then improves it by iteratively adding/removing
    // cycles to minimize the number of conflicting cities in the E-set
    // (`improve_e_set`)
    static ESet select_e_set(const AbCycles &cycles, const AbCycleWeights &weights,
                             const std::vector<int> &cycle_half_edge_counts, std::mt19937_64 &rng);

    // Minimizes number of conflicting cities in the E-set
    // by iteratively adding/removing cycles
    [[nodiscard]] static std::vector<int>
    improve_e_set(std::size_t anchor_cycle_idx, const std::vector<std::size_t> &initial_cycles_idxs,
                  const std::vector<int> &shared_cities_total,
                  const std::vector<std::vector<int>> &shared_cities_between,
                  int max_stagnant_iters, int max_frozen_iters);

    // Returns a standard representation of an edge
    // so that (t, z) and (z, t) are treated as identical
    [[nodiscard]] static EdgeKey normalize_edge(const Edge &edge);

    // Returns whether an edge exists in an edge-set using an
    // average O(1) hash-table lookup
    static bool contains_edge(const EdgeSet &edge_set, const Edge &edge);

    // Builds a hash set of edges for fast memory lookups
    static EdgeSet build_edge_set(const Edges &edges);

    // Returns edges in `src` which do not appear in `other`
    static Edges get_unique_edges(const Edges &src, const Edges &other);

    // Given endpoint of an edge, returns other endpoint
    static std::size_t get_other_endpoint(const TaggedEdge &te, std::size_t curr_city);

    // Builds the initial collection of unused edges,
    // each edge being tracked once rather than once per endpoint:
    // (if edge (t, z) exists, there's no need for edge (z, t))
    static TaggedEdgeSet build_unused_edges_set(const TaggedEdges &edges);

    // Returns an intermediate, invalid solution represented as an edge-set
    // by removing A-edges that are in the E-set,
    // and adding B-edges that are in the E-set for each cycle
    //
    // This breaks the global full lap-around cycle into disconnected loops,
    // though keeps every city connected to 2 edges
    // (since every removed A-edge is immediately rebalanced by adding the next
    // B-edge in line)
    static EdgeSet build_initial_offspring_edges(const Edges &edges_a, const ESet &e_set);

    // Decomposes the list of edges (`initial_offspring_edges`) into a list of
    // subtours
    static Subtours decompose_edges_into_subtours(const EdgeSet &initial_offspring_edges,
                                                  std::size_t num_cities);

    // Returns the index of the subtour with the least number of elements
    static std::size_t get_shortest_subtour_idx(const Subtours &subtours);

    // Merges all subtours into a single valid type-edges tour, repeatedly taking
    // the shortest subtour and merging it with whichever other subtour gives the
    // cheapest merge: from the merged subtours, 2 edges are cut (one from each
    // subtour) and 2 edges are added (the cheapest way to reconnect the
    // previously cut edges). This process resumes until one subtour is left (they
    // reduce by merging together)
    static Edges merge_subtours_to_tour(Subtours subtours, const Cities &cities);

    // Turns type-edges tour to a regular tour to return
    // e.g., { {1, 2}, {2, 4}, {4, 3}, {3, 1} } to { 1, 2, 4, 3 }
    static Tour edges_to_tour(const Edges &tour_edges, std::size_t num_cities);
};

} // namespace eax
