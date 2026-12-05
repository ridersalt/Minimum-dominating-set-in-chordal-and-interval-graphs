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

enum class Solver { greedy, greedy_reduced, peo_greedy, interval_sweep, simplified_dmds, tree_dp, ilp, error};

inline Solver solver_from_name(const std::string& name) {
    if (name == "greedy")     return Solver::greedy;
    if (name == "greedy_reduced") return Solver::greedy_reduced;
    if (name == "peo_greedy") return Solver::peo_greedy;
    if (name == "sweep")      return Solver::interval_sweep;
    if (name == "dmds")       return Solver::simplified_dmds;
    if (name == "dp")         return Solver::tree_dp;
    if (name == "ilp")        return Solver::ilp;

    throw std::runtime_error("unknown solver: " + name);
}

struct solution {
    std::vector<int> ds; // 0-indexed
    Solver solver = Solver::error;
    bool optimal = false;
    Status status = Status::error;
    // additional information, like lower bound, is it optimal, etc...
    std::map<std::string, std::string> info;
};
