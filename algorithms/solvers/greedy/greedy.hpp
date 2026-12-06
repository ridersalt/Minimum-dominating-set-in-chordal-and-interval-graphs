#pragma once
#include <algorithm>
#include <queue>

#include "../../common/graph.hpp"
#include "../../common/solution.hpp"
#include "../../common/utils.hpp"
#include "../../common/reduce.hpp"

/** chooses the vertex with the most non dominated neighbors,
 *  on equal number, chooses the one with the highest index
 *  redundancy removal at the end, follows the order of selection
 *  */
inline solution greedy(const graph &gr, const bool red = false) {
    solution result;

    if (gr.n == 0) {
        result.status = Status::set_solved;
        result.solver  = red ? Solver::greedy_reduced : Solver::greedy;
        return result;
    }

    // if (gr.n == 1) {
    //     result.ds = {0};
    //     result.status = Status::solved;
    //     return result;
    // }

    std::vector<bool> is_dominated(gr.n, false);
    std::vector<int> undominated_neighbors(gr.n);
    int dominated = 0;

    if (red) {
        result.solver = Solver::greedy_reduced;
        // compute the reduction if the flag is set
        const std::vector<bool> reduction = reduce(gr);

        // add the vertices from the reduction to the dominating set
        for (int i = 0; i < gr.n; ++i) {
            if (reduction[i]) result.ds.push_back(i);
        }

        // mark them and their neighbors as dominated
        for (const int i : result.ds) {
            // the vertex itself
            if (!is_dominated[i]) { is_dominated[i] = true; ++dominated; }

            // their neighbors
            for (int j : gr.neighbors_of(i)) {
                if (!is_dominated[j]) { is_dominated[j] = true; ++dominated; }
            }
        }

        // calculate the number of undominated neighbors of each vertex
        for (int u = 0; u < gr.n; ++u) {
            // the vertex itself
            int count = is_dominated[u] ? 0 : 1;
            // its neighbors
            for (const int v : gr.neighbors_of(u)) if (!is_dominated[v]) count++;
            undominated_neighbors[u] = count;
        }
    } else {
        result.solver = Solver::greedy;
        // calculate the number of undominated neighbors of each vertex
        for (int i = 0; i < gr.n; ++i) {
            undominated_neighbors[i] = gr.degree(i) + 1;
        }
    }

    // (score, vertex); the largest score is on top
    // Tie-breaking: LARGEST index is chosen
    std::priority_queue<std::pair<int,int>> pq;
    for (int i = 0; i < gr.n; ++i) pq.emplace(undominated_neighbors[i], i);

    while (dominated < gr.n) {
        // find the vertex with the highest number of undominated neighbors (top of the queue)
        auto [s, index] = pq.top(); pq.pop();

        // avoid outdated entries
        if (s != undominated_neighbors[index]) continue;

        //// auto it = std::ranges::max_element(undominated_neighbors);
        //// const int index = static_cast<int>(it - undominated_neighbors.begin());

        error_if(undominated_neighbors[index] == 0,"no undominated vertices but loop still runs");

        // add it to the dominated set
        result.ds.push_back(index);

        // create a vector of the vertex and itself together
        std::vector<int> closed(gr.neighbors_of(index).begin(), gr.neighbors_of(index).end());
        closed.push_back(index);

        // process the array accordingly
        for (const int neighbor : closed) {
            // neighbor already dominated
            if (is_dominated[neighbor]) continue;

            // mark neighbor as dominated and reduce its undominated_neighbors value of its own neighbors
            is_dominated[neighbor] = true;
            dominated++;
            undominated_neighbors[neighbor]--;
            pq.push({undominated_neighbors[neighbor], neighbor});

            // reduce its neighbors' undominated_neighbors value
            for (const int neighbor2 : gr.neighbors_of(neighbor)) {
                undominated_neighbors[neighbor2]--;
                pq.push({undominated_neighbors[neighbor2], neighbor2});
            }
        }
    }

    // number of vertices dominating u
    std::vector<int> cover(gr.n, 0);
    for (const int u : result.ds) {
        for (const int v : gr.neighbors_of(u)) ++cover[v];
        ++cover[u];
    }

    // help function to check if a vertxe is redundant
    // it is redundant if it and all its neighbors are covered more than once
    auto is_redundant = [&](int u) {
        if (cover[u] < 2) return false;
        for (const int v : gr.neighbors_of(u))
            if (cover[v] < 2) return false;
        return true;
    };

    // help function to delete update the cover after deleting a redandant vertex
    auto remove_cover = [&](int u) {
        --cover[u];
        for (const int v : gr.neighbors_of(u)) --cover[v];
    };

    // vector containing non-redundant vertices
    std::vector<int> kept;

    // check for any redundancy
    for (const int u : result.ds) {
        if (is_redundant(u)) {
            remove_cover(u);
        } else {
            kept.push_back(u);
        }
    }

    // save the new vector
    result.ds = std::move(kept);

    result.status = Status::set_solved;

    return result;
}
