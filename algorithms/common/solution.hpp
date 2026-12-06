#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>
#include <stdexcept>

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

    throw std::runtime_error("unknown solver enum");
}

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
