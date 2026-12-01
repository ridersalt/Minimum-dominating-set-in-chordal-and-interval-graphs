#pragma once
#include <algorithm>
#include <climits>
#include <vector>

#include "../../common/utils.hpp"

enum class Recovery { set, optimum_only };

struct CliqueTree {
    std::vector<int> peo;
    std::vector<int> pos; // position in the peo
    std::vector<int> parent;
    std::vector<std::vector<int>> bag;
    int width = -1; // max bag size - 1  (= omega - 1)
};

struct Table {
    std::vector<int> vertices; // sorted by vertex id
    std::vector<int> cost;
};

struct Helper {
    // empty table
    Table empty_t;
    // powers of 3
    std::vector<int> pow3;

    Helper() {
        empty_t.vertices = {};
        empty_t.cost = {0};
    }

    // states + INF to initialize casts
    static constexpr int WAIT = 0, DOM = 1, IN = 2, INF = INT_MAX/2;

    // digits (states encoded into base 3)
    // WAIT = 0, DOM = 1, IN = 2
    int digit(const int s, const int i) const { return (s / pow3[i]) % 3; }

    // calculate new state
    int set_digit (const int s, const int i, const int label) const {
        return s + (label - digit(s, i)) * pow3[i];
    };
};

// keep the cheaper state
inline void relax (Table& t, const int state, const int value) {
    t.cost[state] = std::min(t.cost[state], value);
};

// add a vertex to a table
inline Table introduce(const Table& t, const int x, const Helper& h) {
    Table new_table;
    new_table.vertices = t.vertices;

    // size of the old table's vertex set
    const int k = static_cast<int>(t.vertices.size());

    // find x's index in the sorted vector (where to insert it)
    const int j = static_cast<int>(std::ranges::lower_bound(t.vertices, x) - t.vertices.begin());

    error_if((j < k && t.vertices[j] == x), "x is already in the set");

    // create new cost vector
    new_table.cost = std::vector<int>(h.pow3[k + 1], Helper::INF);

    // insert the new vertex
    new_table.vertices.insert(new_table.vertices.begin() + j, x);

    // calculate new cost after insertion
    auto insert = [&](const int s, const int label) {
        //         i < j            i = j                        i > j
        return s % h.pow3[j] + label * h.pow3[j] + (s / h.pow3[j]) * h.pow3[j + 1];
    };

    // check all states after insertion and keeps the one with the lowest cost
    for (int s = 0; s < h.pow3[k]; ++s) {
        const int c = t.cost[s];
        if (c >= Helper::INF) continue;

        // check if state has a vertex in D
        bool has_in = false;
        for (int i = 0; i < k; ++i) {
            if (h.digit(s, i) == Helper::IN) { has_in = true; break; }
        }

        // Case 1: x not in D
        if (has_in) { // dominated by that IN vertex
            relax(new_table, insert(s, Helper::DOM), c);
        } else {      // not dominated yet
            relax(new_table, insert(s, Helper::WAIT), c);
        }

        // Case 2: x in D
        int s2 = s;
        for (int i = 0; i < k; ++i) {
            if (h.digit(s2, i) == Helper::WAIT) {
                // x now dominates the undominated vertices
                s2 = h.set_digit(s2, i, Helper::DOM);
            }
        }

        // check if the new cost is lower
        relax(new_table, insert(s2, Helper::IN), c + 1);
    }

    return new_table;
}

// remove a vertex from a table
inline Table forget(const Table& t, const int x, const Helper& h) {
    Table new_table;
    new_table.vertices = t.vertices;

    // size of the old table's vertex set
    const int k = static_cast<int>(t.vertices.size());

    // find x's index in the sorted vector
    const int j = static_cast<int>(std::ranges::lower_bound(t.vertices, x) - t.vertices.begin());

    error_if((j == k || t.vertices[j] != x), "x must be in the set");

    // create new cost vector
    new_table.cost = std::vector<int>(h.pow3[k - 1], Helper::INF);

    // remove the vertex
    new_table.vertices.erase(new_table.vertices.begin() + j);

    // calculate new cost after removal
    auto remove = [&](const int s) {
        //         i < j                    i > j
        return s % h.pow3[j] + (s / h.pow3[j + 1]) * h.pow3[j];
    };

    // check all states after insertion and keeps the one with the lowest cost
    for (int s = 0; s < h.pow3[k]; ++s) {
        const int c = t.cost[s];
        if (c >= Helper::INF) continue;

        // x is undominated, drop state
        if (h.digit(s, j) == Helper::WAIT) continue;

        // update cost
        relax(new_table, remove(s), c);
    }

    return new_table;
}

// join two tables
inline Table join(const Table& A, const Table& B, const Helper& h) {
    error_if(A.vertices != B.vertices, "join must be called on the same vertex set");

    Table parent_table;
    parent_table.vertices = A.vertices;
    parent_table.cost = std::vector<int>(h.pow3[A.vertices.size()], Helper::INF);

    const int k = static_cast<int>(A.vertices.size());

    auto keep_finite = [&](const std::vector<int>& cost) {
        std::vector<int> finite_costs;
        for (int s = 0; s < static_cast<int>(cost.size()); ++s) {
            // skip infinite entries
            if (cost[s] >= Helper::INF) continue;

            finite_costs.push_back(s);
        }
        return finite_costs;
    };

    const std::vector<int> finite_states_a = keep_finite(A.cost);
    const std::vector<int> finite_states_b = keep_finite(B.cost);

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

            const int joined_cost = A.cost[a] + B.cost[b] - count;

            // save the lowest cost if it is compatible
            relax(parent_table, state, joined_cost);
        }
    }

    return parent_table;
}

// lift child c's table to the bag of its parent v
inline Table lift (const int child, const int v, const CliqueTree& tree, const std::vector<Table>& tables, const Helper& helper) {
    Table t = forget(tables[child], child, helper);

    for (const int x : tree.bag[v]) {
        if (!std::ranges::binary_search(t.vertices, x)) {
            t = introduce(t, x, helper);
        }
    }

    return t;
}