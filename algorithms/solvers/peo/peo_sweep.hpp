#pragma once
#include <algorithm>
#include <numeric>
#include <queue>

#include "../../common/graph.hpp"
#include "../../common/solution.hpp"
#include "peo_utils.hpp"



inline solution peo_sweep(const graph& gr, const std::vector<Interval>* intervals = nullptr /** intervals to use interval representation */) {
    solution result;

    error_if((intervals != nullptr) && (static_cast<int>(intervals->size()) != gr.n),"mismatch between the number of vertices and intervals");

    // computing MCS (Maximum Cardinality Search) to get the PEO if not given an interval representation
    // use the ordered intervals as the peo if given (always optimal)
    const auto peo = intervals ? right_endpoint_order(*intervals) : peo_from_mcs(gr);

    error_if(!is_peo(gr, peo),"computed order is not a PEO: this instance isn't chordal");

    // calculate the placemnent of each vertice in the peo
    std::vector<int> positions(gr.n);
    for (int i = 0; i < gr.n; i++) {
        positions[peo[i]] = i;
    }

    std::vector<bool> dominated(gr.n, false);
    std::vector<int> witnesses;

    // peo greedy algorithm
    for (const int v : peo) {
        if (dominated[v]) continue;

        // latest neighbor in the order
        int best = v;
        for (const int u : gr.neighbors_of(v)) {
            if (positions[u] > positions[best]) best = u;
        }

        // add it to the dominating set
        result.ds.push_back(best);

        // record the witness to check for optimality later
        witnesses.push_back(v);

        // mark domination
        dominated[best] = true;
        for (const int u : gr.neighbors_of(best)) {
            dominated[u] = true;
        }
    }

    // optimality check
    std::vector<int> owner(gr.n, -1);
    bool disjoint = true;

    // go through the witnesses one by one
    for (const int v : witnesses) {

        // check if the vertex or its neighbors are already "owned" by a previous witness
        // vertex itself
        if (owner[v] != -1) disjoint = false;
        owner[v] = v;

        // its neighbors
        for (const int u : gr.neighbors_of(v)) {
            if (owner[u] != -1) disjoint = false;
            owner[u] = v;
        }
    }

    // record optimality
    if (disjoint) {
        result.optimal = true;
        result.optimum = static_cast<int>(result.ds.size());
    } else {
        // lower bound calculation if not optimal
        const int lower_bound = calculate_lower_bound(gr, witnesses);

        // record it
        result.info.emplace("lower_bound",std::to_string(lower_bound));
    }

    // fill in missing fields in the result
    result.status = Status::set_solved;
    result.solver = intervals ? Solver::interval_sweep : Solver::peo_greedy;

    return result;
}