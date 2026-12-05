#pragma once
#include <vector>

#include "utils.hpp"

inline std::vector<bool> reduce(const graph& gr) {
    std::vector<bool> reduction(gr.n, false);

    for (int v = 0; v < gr.n; ++v) {
        // rule 1: isolated vertex
        if (gr.degree(v) == 0) reduction[v] = true;

        // rule 2: leaf
        if (gr.degree(v) == 1) {
            if (gr.degree(gr.neighbors_of(v)[0]) == 1) { // isolated pair (add the one with the lower index)
                if (v < gr.neighbors_of(v)[0]) reduction[v] = true;
            } else { // dangling vertex
                reduction[gr.neighbors_of(v)[0]] = true;
            }
        }
    }

    return reduction;
}
