#pragma once
#include <cstdint>
#include <optional>
#include <vector>
#include <span>
#include <string>

struct graph {
    int n = 0;
    long long m = 0;
    std::vector<int> offsets;    // size n+1
    std::vector<int> neighbors;  // size 2m

    std::optional<int> file_gamma;
    std::optional<int> file_omega;
    std::optional<std::string> file_class;
    std::optional<std::string> file_source;
    std::optional<int> k;
    std::optional<double> r;
    std::optional<std::uint64_t> gen_seed;

    int degree(const int v) const { return offsets[v + 1] - offsets[v]; }

    std::span<const int> neighbors_of(const int v) const {
        return {neighbors.data() + offsets[v], neighbors.data() + offsets[v + 1]};
    }

    std::vector<std::pair<int, int>> edges() const {
        std::vector<std::pair<int, int>> edges;
        for (int u = 0; u < n; u++) {
            for (int v : neighbors_of(u)) {
                if (u < v) edges.emplace_back(u, v);
            }
        }
        return edges;
    }
};
