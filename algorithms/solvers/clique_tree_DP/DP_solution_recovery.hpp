#pragma once
#include <utility>

#include "../../common/utils.hpp"
#include "../../common/graph.hpp"
#include "dp_utils.hpp"

// rerun the join to find the combination that resulted in the target
inline std::pair<int, int> split_join(const Table& prev, const Table& lifted, const Table& joined,
                                      const int target, const Helper& h) {
    error_if(prev.vertices != lifted.vertices, "join must be called on the same vertex set");

    const int k = static_cast<int>(prev.vertices.size());

    auto keep_finite = [&](const std::vector<int>& cost) {
        std::vector<int> finite_costs;
        for (int s = 0; s < static_cast<int>(cost.size()); ++s) {
            // skip infinite entries
            if (cost[s] >= Helper::INF) continue;

            finite_costs.push_back(s);
        }
        return finite_costs;
    };

    const std::vector<int> finite_states_a = keep_finite(prev.cost);
    const std::vector<int> finite_states_b = keep_finite(lifted.cost);

    for (const int a : finite_states_a) {
        for (const int b : finite_states_b) {
            bool incompatible = false;

            int state = 0;
            int count = 0;

            for (int i = 0; i < k; ++i) {
                // state of vertex i in A
                const int l1 = h.digit(a, i);
                // state of vertex i in B
                const int l2 = h.digit(b, i);

                // IN is incompatible with anything else
                if ((l1 == Helper::IN && l2 != Helper::IN) || (l2 == Helper::IN && l1 != Helper::IN)) {
                    incompatible = true; break;
                }

                // count the number of vertices with state IN
                if (l1 == Helper::IN) count++;

                if (l1 == l2) state += l1*h.pow3[i]; // same state in both stay in the reset
                else state += Helper::DOM*h.pow3[i]; // here only WAIT+DOM is possible, which reults in DOM
            }

            if (incompatible) continue;

            const int joined_cost = prev.cost[a] + lifted.cost[b] - count;

            if (state == target && joined_cost == joined.cost[target]) return {a, b};
        }
    }

    // give error if you didn't find it
    error_if(true, "split_join: no matching pair");
    return {};
}


// Recovery, step C: find a state t of the child's own table (over bag[c]) that,
// lifted to the parent's bag (forget c, introduce the missing vertices), gives
// exactly `lifted_state` at exactly the cost lifted.cost[lifted_state].
// -----------------------------     written by AI     -----------------------------
inline int find_child_state(const Table& child_table, const int child,
                            const Table& lifted, const int lifted_state, const Helper& h) {
    // index of the child itself in its own table
    const int ci = static_cast<int>(std::ranges::lower_bound(child_table.vertices, child)
                                    - child_table.vertices.begin());
    error_if(ci == static_cast<int>(child_table.vertices.size()) || child_table.vertices[ci] != child,
             "find_child_state: child not in its own table");

    // for every vertex of the lifted table: its index in the child table,
    // or -1 if it was introduced during the lift
    const int k = static_cast<int>(lifted.vertices.size());
    std::vector<int> child_index(k, -1);
    for (int i = 0; i < k; ++i) {
        const int x = lifted.vertices[i];
        const auto it = std::ranges::lower_bound(child_table.vertices, x);
        if (it != child_table.vertices.end() && *it == x)
            child_index[i] = static_cast<int>(it - child_table.vertices.begin());
    }

    // facts about the target state that don't depend on t
    int intro_in = 0;      // introduced vertices that are IN
    bool any_in = false;   // any IN at all in the lifted state
    for (int i = 0; i < k; ++i) {
        const int label = h.digit(lifted_state, i);
        if (label == Helper::IN) {
            any_in = true;
            if (child_index[i] == -1) ++intro_in;
        }
    }
    const int target_cost = lifted.cost[lifted_state];

    // try every finite state of the child's table
    for (int t = 0; t < static_cast<int>(child_table.cost.size()); ++t) {
        if (child_table.cost[t] >= Helper::INF) continue;

        // the cost must match: child's cost plus one per introduced IN vertex
        if (child_table.cost[t] + intro_in != target_cost) continue;

        // forget would have dropped t if the child itself is undominated
        if (h.digit(t, ci) == Helper::WAIT) continue;

        // lift t by hand
        int state = 0;
        for (int i = 0; i < k; ++i) {
            int label;
            if (child_index[i] == -1) {
                // introduced vertex: IN as the target says, else dominated iff some IN exists
                label = h.digit(lifted_state, i) == Helper::IN ? Helper::IN
                      : (any_in ? Helper::DOM : Helper::WAIT);
            } else {
                // shared vertex: keeps IN / DOM; WAIT becomes DOM if an introduced vertex is IN
                const int lc = h.digit(t, child_index[i]);
                label = (lc == Helper::IN)                    ? Helper::IN
                      : (lc == Helper::DOM || intro_in > 0)   ? Helper::DOM
                                                              : Helper::WAIT;
            }
            state += label * h.pow3[i];
        }

        if (state == lifted_state) return t;
    }

    error_if(true, "find_child_state: no matching state");
    return -1;  // never reached
}


inline std::vector<int> recover_solution(const graph& gr, const CliqueTree& tree,
    const std::vector<Table>& tables, const std::vector<std::vector<int>>& children, const Helper& helper) {

    std::vector<int> chosen(gr.n, -1);

    // assign roots
    for (int r = 0; r < gr.n; ++r) {
        // only look at roots
        if (tree.parent[r] != -1) continue;
        const std::vector<int>& c = tables[r].cost;
        // keep the state with the lower cost to match
        chosen[r] = (c[Helper::IN] <= c[Helper::DOM]) ? Helper::IN : Helper::DOM;
    }

    // do the reverse of the algorithm (go in reverse peo)
    for (int idx = gr.n - 1; idx >= 0; --idx) {
        const int v = tree.peo[idx];
        const int m = static_cast<int>(children[v].size());

        // leaf node
        if (m == 0) continue;

        // lifted child tables
        std::vector<Table> L(m);
        // partial joins of lifted tables
        std::vector<Table> P(m);

        // computer the lifted tables
        for (int i = 0; i < m; ++i) L[i] = lift(children[v][i], v, tree, tables, helper);

        // compute the join tables
        P[0] = L[0];
        for (int i = 1; i < m; ++i) P[i] = join(P[i - 1], L[i], helper);

        // undoing the joins and marking the choices
        std::vector<int> lifted_choice(m);
        int target = chosen[v];

        // decrementing to counteract join's direction
        for (int i = m - 1; i >= 1; --i) {
            const auto [p, l] = split_join(P[i - 1], L[i], P[i], target, helper);
            // mark choice made
            lifted_choice[i] = l;

            // save p for the next loop
            target = p;
        }

        // target ends up as the first chosen lifted table
        lifted_choice[0] = target;

        // read the children's states
        for (int i = 0; i < m; ++i) {
            const int c = children[v][i];
            chosen[c] = find_child_state(tables[c], c, L[i], lifted_choice[i], helper);
        }
    }

    std::vector<int> sol;

    // recover the dominating set
    for (int v = 0; v < gr.n; ++v) {
        const std::vector<int>& vertices = tables[v].vertices;
        const int i = static_cast<int>(std::ranges::lower_bound(vertices, v) - vertices.begin());
        if (helper.digit(chosen[v], i) == Helper::IN) sol.push_back(v);
    }

    return sol;
}
