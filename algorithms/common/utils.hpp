#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <numeric>

#include "graph.hpp"

inline void error_if(bool condition, const std::string& message) {
    if (condition) throw std::runtime_error(message);
}

struct Interval { int l, r; };

struct StopCriterion {
    std::optional<double>    time_limit_s;     // stop when elapsed >= this
    std::optional<long long> max_iterations;   // stop when iterations >= this
};

enum class Status { set_solved, optimum_solved, timeout, oom, error };

inline std::string to_string(const Status s) {
    switch (s) {
        case Status::set_solved:  return "set_solved";
        case Status::optimum_solved: return "optimum_solved";
        case Status::timeout: return "timeout";
        case Status::oom:     return "oom";
        case Status::error:   return "error";
    }
    return "error";
}

enum class Solver { greedy, greedy_reduced, peo_greedy, interval_sweep, simplified_dmds, tree_dp, ilp, error};

inline Solver solver_from_name(const std::string& name) {
    if (name == "greedy")         return Solver::greedy;
    if (name == "greedy_reduced") return Solver::greedy_reduced;
    if (name == "peo_greedy")     return Solver::peo_greedy;
    if (name == "sweep")          return Solver::interval_sweep;
    if (name == "dmds")           return Solver::simplified_dmds;
    if (name == "tree_dp")        return Solver::tree_dp;
    if (name == "ilp")            return Solver::ilp;

    throw std::runtime_error("unknown solver: " + name);
}

inline std::string to_string(const Solver& solver) {
    if (solver == Solver::greedy)          return "greedy";
    if (solver == Solver::greedy_reduced)  return "greedy_reduced";
    if (solver == Solver::peo_greedy)      return "peo_greedy";
    if (solver == Solver::interval_sweep)  return "sweep";
    if (solver == Solver::simplified_dmds) return "dmds";
    if (solver == Solver::tree_dp)         return "tree_dp";
    if (solver == Solver::ilp)             return "ilp";

    return "error";
}

inline graph graph_from_edges(const int n, const std::vector<std::pair<int,int>>& edges, const std::vector<int>& deg) {
    // offsets vector
    std::vector<int> offsets(n + 1, 0);

    // neighbors vector
    std::vector<int> neighbors(2 * edges.size());

    // fill in offsets
    for (int i = 0; i < n; i++) offsets[i + 1] = offsets[i] + deg[i];

    // fill the neighbors vector
    std::vector<int> pos(offsets.begin(), offsets.end() - 1);
    for (auto [x, y] : edges) {
        neighbors[pos[x]++] = y;
        neighbors[pos[y]++] = x;
    }

    // sort the neighbor sublists
    for (int i = 0; i < n; i++) {
        auto b = neighbors.begin() + offsets[i], e = neighbors.begin() + offsets[i + 1];
        std::sort(b, e);
        error_if(std::adjacent_find(b, e) != e, "duplicate edge detected");
    }

    graph graph;
    // load the graph
    graph.n = n; graph.m = static_cast<long long>(edges.size());
    graph.offsets = std::move(offsets);
    graph.neighbors = std::move(neighbors);

    return graph;
}

// Two closed intervals overlap if neither ends before the other starts.
// for touching endpoints (example: [1,3] and [3,5]) they are considered overlapping.
inline std::vector<std::pair<int,int>> interval_edges(const std::vector<Interval>& intervals) {
    // vector that stores the egdes
    std::vector<std::pair<int,int>> edges;

    // sort intervals
    std::vector<int> order(intervals.size());
    std::iota(order.begin(), order.end(), 0);
    std::ranges::sort(order, {}, [&](const int i) { return std::pair(intervals[i].l, i); });

    // create an edge if the intervals overlap
    for (int a = 0; a < static_cast<int>(order.size()); ++a) {
        const int u = order[a];

        for (int b = a + 1; b < static_cast<int>(order.size()); ++b) {
            const int v = order[b];

            // stop when v starts after u ends
            if (intervals[v].l > intervals[u].r) break;

            // add interval
            edges.emplace_back(std::min(u, v), std::max(u, v));
        }
    }

    return edges;
}

inline graph graph_from_interval(const int n, const std::vector<Interval>& intervals) {
    std::vector<std::pair<int,int>> edges = interval_edges(intervals);
    std::vector<int> deg(n, 0);
    for (auto [first, second] : edges) {
        ++deg[first]; ++deg[second];
    }
    return graph_from_edges(n, edges, deg);
}
