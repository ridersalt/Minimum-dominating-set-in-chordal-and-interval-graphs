#pragma once
#include <random>

#include "../algorithms/common/graph.hpp"
#include "../algorithms/common/utils.hpp"

inline std::pair<graph, std::vector<Interval>> interval_gen(const int n, const double r, const std::uint64_t seed) {
    std::mt19937_64 gen(seed);
    std::vector<Interval> intervals;

    // multiply the float so the intervals can be written with ints without being smushed
    auto convert_int = [&](const double d) {
        return static_cast<int>(d * 100000000);
    };

    for (int i = 0; i < n; i++) {
        const double center = std::uniform_real_distribution<double>(0, 1)(gen);
        const double radius = std::uniform_real_distribution<double>(0, r)(gen);

        // calculate interval's left
        const int left = convert_int(std::max(0.0, center - radius));
        // calculate interval's right
        const int right = convert_int(std::min(1.0, center + radius));

        // add the interval
        intervals.push_back(Interval(left, right));
    }

    // create the graph
    graph gr = graph_from_interval(n, intervals);
    const std::vector<int> peo = peo_from_mcs(gr);
    std::optional<int> omega = compute_omega(gr, peo);
    error_if(!omega, "bug: generated graph is not interval (it fail chordality check)");
    gr.file_omega = omega;
    gr.file_class = "interval";
    gr.r = r;
    gr.gen_seed = seed;

    return {gr, intervals};
}
