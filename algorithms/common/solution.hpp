#pragma once
#include <map>
#include <string>
#include <vector>

enum class Status { set_solved, optimum_solved, timeout, oom, error };

inline std::string to_string(const Status s) {
    switch (s) {
        case Status::set_solved:  return "solved";
        case Status::optimum_solved: return "optimum solved";
        case Status::timeout: return "timeout";
        case Status::oom:     return "oom";
        case Status::error:   return "error";
    }
    return "error";
}

struct solution {
    std::vector<int> ds; // 0-indexed
    std::string solver;
    bool optimal = false;
    Status status = Status::error;
    // additional information, like lower bound, is it optimal, etc...
    std::map<std::string, std::string> info;
};
