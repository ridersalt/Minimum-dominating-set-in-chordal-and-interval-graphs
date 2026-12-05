#pragma once

#include <algorithm>
#include <random>

#include "../algorithms/common/graph.hpp"
#include "../algorithms/common/utils.hpp"
#include "../algorithms/solvers/peo/peo_utils.hpp"

inline graph generateTree(const int n, std::mt19937_64& rng) {
    std::vector<std::pair<int,int>> edges;
    std::vector<int> deg(n,0);

    for (int i = 1; i < n; i++) {
        int random = std::uniform_int_distribution<int>(0, i-1)(rng);
        edges.emplace_back(i,random);
        ++ deg[i]; ++deg[random];
    }

    return graph_from_edges(n, edges, deg);
}

inline std::vector<std::vector<int>> GrowingSubtree(const graph& host_tree, const int k, std::mt19937_64& rng) {
    const int n = host_tree.n;

    error_if(k > n || k <= 0, "k value incorrect");

    auto get_rand = [&](const int p) {
        return std::uniform_int_distribution<int>(0, p-1)(rng);
    };

    std::vector<std::vector<int>> subtrees(n);
    for (int i = 0; i < n; i++) {
        // select a random vertex to be the starting point of the tree
        int random = get_rand(n);
        subtrees[i].push_back(random);

        // vertex to check if a vertex is in it
        std::vector<bool> in_T(host_tree.n, false);
        in_T[random] = true;

        // number of neighbors outside the tree
        std::vector<int> outside_neighbors(n,0);
        for (int j = 0; j < n; j++) outside_neighbors[j] = host_tree.degree(j);
        // decrease the outside neighbors of the starting vertex's neighbors
        for (int j : host_tree.neighbors_of(random)) --outside_neighbors[j];

        // select a random number to be the maximal size of the subtree
        random = get_rand(k);
        for (int j = 0; j < random; j++) {
            // find the members of the subtree that have outside neighbors
            std::vector<int> candidates;
            for (int iter = 0; iter < subtrees[i].size(); iter++) {
                if (outside_neighbors[subtrees[i][iter]] != 0) candidates.push_back(subtrees[i][iter]);
            }

            // break if none
            if (candidates.size() == 0) break;

            // select a random one
            const int random2 = candidates[get_rand(candidates.size())];

            // select a random neighbor until an outside one is found
            int neighbor_pos = get_rand(host_tree.neighbors_of(random2).size());
            while (in_T[host_tree.neighbors_of(random2)[neighbor_pos]]) {
                neighbor_pos = get_rand(host_tree.neighbors_of(random2).size());
            }
            int neighbor = host_tree.neighbors_of(random2)[neighbor_pos];

            // add it to the subtree
            subtrees[i].push_back(neighbor);
            in_T[neighbor] = true;

            // decrease outside neighbor of its neighbors
            for (const int iter : host_tree.neighbors_of(neighbor)) --outside_neighbors[iter];
        }
    }

    return subtrees;
}

inline std::pair<graph, std::pair<int, std::vector<int>>> chordal_gen(const int n, const int k, const std::uint64_t seed = 1) {
    std::mt19937_64 rng(seed);

    const graph host_tree = generateTree(n, rng);

    std::vector<std::vector<int>> subtrees = GrowingSubtree(host_tree, k, rng);
    for (std::vector<int>& subtree : subtrees) {
        std::ranges::sort(subtree.begin(), subtree.end());
    }

    std::vector<std::pair<int,int>> edges;
    std::vector<int> deg(n,0);

    // create edges and calculate degrees
    for (int i = 0; i < n; i++) {
        for (int j = i+1; j < n; j++) {
            // calculate intersection
            std::vector<int> intersect;
            std::ranges::set_intersection(subtrees[i].begin(), subtrees[i].end(), subtrees[j].begin(), subtrees[j].end(), std::inserter(intersect,intersect.begin()));

            // two subtree nodes are connected if their vertex sets intersect
            if (intersect.size() != 0) {
                edges.emplace_back(i,j);
                ++deg[i]; ++deg[j];
            }
        }
    }
    // build the graph
    graph gr =  graph_from_edges(n, edges, deg);

    // compute a peo
    std::vector<int> peo = peo_from_mcs(gr);
    error_if(!is_peo(gr, peo), "computed order is not a peo");

    std::vector<int> peo_pos(n);
    for (int i = 0; i < n; i++) {
        peo_pos[peo[i]] = i;
    }

    // calculate ω
    int max = -1;
    for (const int u : peo) {
        int omega = 0;
        for (const int v : gr.neighbors_of(u)) {
            if (peo_pos[v] > peo_pos[u]) omega++;
        }
        omega++;
        if (omega > max) max = omega;
    }

    return {gr, {max, peo}};
}