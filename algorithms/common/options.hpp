#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "utils.hpp"

struct Options {
    Solver solver;
    std::string instance;
    std::string solution_path;
    int repetition = 0;
    std::uint64_t seed = 1;
    std::optional<double>    time_limit_s;
    std::optional<long long> max_iterations;
    int max_bag = 14;
    bool recover = true;
    bool verbose = false;
    bool print_solution = false;
    std::string trace_path;
};