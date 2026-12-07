#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "utils.hpp"

struct Improvement {
    std::string type;
    long long iteration = 0;
    double time = 0.0;
    int size = 0;

    Improvement(const std::string &type, const long long iteration, const double time, const int size) {
        this->type = type;
        this->iteration = iteration;
        this->time = time;
        this->size = size;
    }
};

struct solution {
    std::vector<int> ds; // 0-indexed
    Solver solver = Solver::error;
    bool optimal = false;
    std::optional<int> optimum;
    std::optional<int> omega;
    Status status = Status::error;
    // additional information, like lower bound, etc...
    std::map<std::string, std::string> info;
    std::vector<Improvement> improvements;
};
