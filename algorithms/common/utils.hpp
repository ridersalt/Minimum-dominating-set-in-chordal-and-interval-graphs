#pragma once
#include <optional>
#include <stdexcept>
#include <string>

#include "graph.hpp"

struct Interval { int l, r; };

struct StopCriterion {
    std::optional<double>    time_limit_s;     // stop when elapsed >= this
    std::optional<long long> max_iterations;   // stop when iterations >= this
};

inline void error_if(bool condition, const std::string& message) {
    if (condition) throw std::runtime_error(message);
}

// Two closed intervals overlap if neither ends before the other starts.
// Decide the convention for touching endpoints ([1,3] and [3,5]) and write it down.
inline std::vector<std::pair<int,int>> interval_edges(const std::vector<Interval>& intervals) {
    // vector that stores the egdes
    std::vector<std::pair<int,int>> edges;

    // create an edge if the intervals overlap
    for (int u = 0; u < static_cast<int>(intervals.size()); ++u) {
        for (int v = u + 1; v < static_cast<int>(intervals.size()); ++v) {
            if (intervals[u].l <= intervals[v].r && intervals[v].l <= intervals[u].r) {
                edges.emplace_back(u, v);
            }
        }
    }


    return edges;
}

inline bool check_dominated(graph& gr, std::vector<int>& ds) {
    return false;
}
