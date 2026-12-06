#pragma once

#include <algorithm>
#include <numeric>
#include <queue>

#include "../../common/utils.hpp"

inline std::vector<int> right_endpoint_order(const std::vector<Interval>& intervals) {
    // vector that will be holding the ordered indexes
    std::vector<int> order(intervals.size());

    // fill it with the ascending indexes
    std::iota(order.begin(), order.end(), 0);

    // order the indexes based on the right endpoint oof their corresponding interval
    std::ranges::sort(order, [&](const int a, const int b) {
        if (intervals[a].r != intervals[b].r) return intervals[a].r < intervals[b].r;
        // if they have the same endpoint, choose the one that comes first
        return a < b;
    });

    return order;
}

inline std::vector<int> peo_from_mcs(const graph& gr) {
    std::vector<int> peo;
    std::vector<int> counter(gr.n, 0);
    std::vector<bool> visited(gr.n, false);

    // priority queue to get maximum counter the easiest
    // (score, vertex); the largest score is on top
    std::priority_queue<std::pair<int,int>> pq;
    for (int i = 0; i < gr.n; ++i) pq.emplace(counter[i], i);

    for (int i = 0; i < gr.n; ++i) {
        // find the unvisited vertex with the highest counter
        while (visited[pq.top().second]) pq.pop();
        const int u = pq.top().second;

        // mark it as visited
        visited[u] = true;

        // add it to the order
        peo.push_back(u);

        // increse the score of its unvisited neighbors
        for (const int v : gr.neighbors_of(u)) {
            if (!visited[v]) {
                counter[v]++;
                pq.emplace(counter[v], v);
            }
        }
    }

    // reverse the visiting order from MCS to get a peo (only work for chordal graphs)
    std::ranges::reverse(peo);

    return peo;
}

inline int calculate_lower_bound(const graph& gr, const std::vector<int>& witnesses) {
    std::vector<bool> taken(gr.n, false);   // vertex lies in N[w] of an already kept witness
    int lower_bound = 0;

    for (const int w : witnesses) {
        // test if the closed neighborhood of the witness overlaps with another's
        bool free = !taken[w];
        for (const int x : gr.neighbors_of(w)) {
            if (!free) break;
            if (taken[x]) free = false;
        }

        // witness neighborhood overlap, skip to the next one
        if (!free) continue;

        // keep it and claim its whole closed neighborhood
        taken[w] = true;
        for (const int x : gr.neighbors_of(w)) taken[x] = true;
        ++lower_bound;
    }

    return lower_bound;
}

// Checks whether `order` is a perfect elimination ordering (PEO) of gr: for every
// vertex v, the neighbours of v that come later in `order` form a clique.
//
// AI-generated (Claude Code, Claude Opus 5.5, 2026-11-29), see AI_USAGE.md ([G4]).
//
// Linear-time test, O(n + m): let p be the earliest later neighbour of v (its
// "parent"). The ordering is a PEO iff every other later neighbour of v is adjacent
// to p. (If so, by induction from the back, the later neighbours of p form a clique,
// so v's later neighbours do too.) The requirements are collected per parent and
// checked with one marking pass per parent.
// Usually attributed to Rose, Tarjan & Lueker (1976): check the original before citing.
//
// Returns false if `order` is not a permutation of 0..n-1.
inline bool is_peo(const graph& gr, const std::vector<int>& order) {
    if (static_cast<int>(order.size()) != gr.n) return false;

    // position[v] = index of v in the ordering
    std::vector<int> position(gr.n, -1);
    for (int i = 0; i < gr.n; ++i) {
        const int v = order[i];
        if (v < 0 || v >= gr.n || position[v] != -1) return false;
        position[v] = i;
    }

    // required[p] = vertices that must be neighbours of p
    std::vector<std::vector<int>> required(gr.n);
    for (int v = 0; v < gr.n; ++v) {
        int parent = -1;
        for (const int u : gr.neighbors_of(v)) {
            if (position[u] > position[v] && (parent == -1 || position[u] < position[parent])) parent = u;
        }
        if (parent == -1) continue;   // no later neighbours
        for (const int u : gr.neighbors_of(v)) {
            if (position[u] > position[v] && u != parent) required[parent].push_back(u);
        }
    }

    // mark[u] == p  <=>  u is a neighbour of p (marks are reused, never reset)
    std::vector<int> mark(gr.n, -1);
    for (int p = 0; p < gr.n; ++p) {
        if (required[p].empty()) continue;
        for (const int u : gr.neighbors_of(p)) mark[u] = p;
        for (const int u : required[p]) {
            if (mark[u] != p) return false;
        }
    }
    return true;
}

inline std::optional<int> compute_omega(const graph& gr, const std::vector<int>& peo) {
    if (!is_peo(gr, peo)) return std::nullopt;

    std::vector<int> peo_pos(gr.n);
    for (int i = 0; i < gr.n; i++) {
        peo_pos[peo[i]] = i;
    }

    // calculate ω
    int max = 0;
    for (const int u : peo) {
        int omega = 0;
        for (const int v : gr.neighbors_of(u)) {
            if (peo_pos[v] > peo_pos[u]) omega++;
        }
        omega++;
        if (omega > max) max = omega;
    }

    return max;
}

