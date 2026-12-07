#pragma once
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

    int degree(int v) const { return offsets[v + 1] - offsets[v]; }

    std::span<const int> neighbors_of(const int v) const {
        return {neighbors.data() + offsets[v], neighbors.data() + offsets[v + 1]};
    }
};
