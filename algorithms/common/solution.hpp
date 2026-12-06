#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "utils.hpp"

struct solution {
    std::vector<int> ds; // 0-indexed
    Solver solver = Solver::error;
    bool optimal = false;
    std::optional<int> optimum;
    std::optional<int> omega;
    Status status = Status::error;
    // additional information, like lower bound, etc...
    std::map<std::string, std::string> info;
};
