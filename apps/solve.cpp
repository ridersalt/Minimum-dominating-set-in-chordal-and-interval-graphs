#ifndef GIT_COMMIT
#define GIT_COMMIT "unknown"
#endif

#include <iostream>
#include <climits>
#include <chrono>
#include <fstream>

#include "../algorithms/common/writer.hpp"
#include "../algorithms/common/utils.hpp"
#include "../algorithms/common/parser.hpp"
#include "../algorithms/common/options.hpp"

#include "../algorithms/solvers/greedy/greedy.hpp"
#include "../algorithms/solvers/peo/peo_sweep.hpp"
#include "../algorithms/solvers/dmds/DmDS.hpp"
#include "../algorithms/solvers/clique_tree_DP/clique_tree_DP.hpp"
#include "../algorithms/solvers/ilp/ILP.hpp"

#include "../checker/checker.hpp"

#include "memory/memory.hpp"

struct RowValues {};

static Options parse_args(const int argc, char** argv) {
    error_if(argc < 3, "usage: solve solver_name instance.gr [options]");
    Options opt;
    opt.solver   = solver_from_name(argv[1]);
    opt.instance = argv[2];
    bool stop_criterion = false;

    for (int i = 3; i < argc; ++i) {
        const std::string arg = argv[i];

        // flags that take a value: read the next word
        auto value = [&]() -> std::string {
            error_if(i + 1 >= argc, "missing value after " + arg);
            return argv[++i];
        };

        // set the options values
        if      (arg == "--time-limit") {
            error_if(stop_criterion, "more than 1 stop criterion");
                                         opt.time_limit_s  = std::stod(value());
            error_if(opt.time_limit_s <= 0, "invalid time limit");
            stop_criterion = true;
        } else if (arg == "--max-iterations") {
            error_if(stop_criterion, "more than 1 stop criterion");
                                         opt.max_iterations  = std::stoll(value());
            error_if(opt.max_iterations <= 0, "invalid iteration limit");
            stop_criterion = true;
        }
        else if (arg == "--seed")        opt.seed          = std::stoull(value());
        else if (arg == "--max-bag") {
                                         opt.max_bag       = std::stoi(value());
            error_if(opt.max_bag <= 0, "max bag must be higher than 0");
        }
        else if (arg == "--solution")    opt.solution_path = value();
        else if (arg == "--repetition")  opt.repetition    = std::stoi(value());
        else if (arg == "--no-recover")  opt.recover       = false;
        else if (arg == "--verbose")     opt.verbose       = true;
        else error_if(true, "unknown option: " + arg);
    }
    return opt;
}

static solution call_solver(const Options& opt, const graph& gr, const std::vector<Interval>& intervals) {
    solution result;

    switch (opt.solver) {
        case Solver::greedy: {
            result = greedy(gr, false);
            break;
        }

        case Solver::greedy_reduced: {
            result = greedy(gr, true);
            break;
        }

        case Solver::peo_greedy: {
            result = peo_sweep(gr);
            break;
        }

        case Solver::interval_sweep: {
            result = peo_sweep(gr, &intervals);
            break;
        }

        case Solver::simplified_dmds: {
            StopCriterion stop_criterion;
            stop_criterion.time_limit_s = opt.time_limit_s;
            stop_criterion.max_iterations = opt.max_iterations;
            result = dmds(gr, stop_criterion, opt.seed);
            break;
        }

        case Solver::tree_dp: {
            Recovery recover = opt.recover ? Recovery::set : Recovery::optimum_only;
            result = clique_tree_DP(gr, recover, opt.max_bag);
            break;
        }

        case Solver::ilp: {
            IlpParams params;
            error_if(!opt.time_limit_s, "ilp needs --time-limit");
            params.time_limit_s = opt.time_limit_s.value();
            error_if(opt.seed > static_cast<std::uint64_t>(INT_MAX), "ilp: seed must be at most " + std::to_string(INT_MAX));
            params.random_seed = static_cast<int>(opt.seed);
            result = ilp(gr, params);
            break;
        }

        default: error_if(true, "unknown solver");
    }

    return result;
}

static void print_row(std::ostream& out, const Options& opt, const RowValues& values) {

}

int main(const int argc, char** argv) {
    Options opt;
    try {
        opt = parse_args(argc, argv);
    } catch (const std::exception& e) {
        std::cerr << "solve: " << e.what() << "\n";
        return 1;
    }

    try {
        solution result;
        auto [gr, intervals] = parse_gr_file(opt.instance, opt.solver == Solver::interval_sweep);

        // start timer
        std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();

        // call the specified solver
        result = call_solver(opt, gr, intervals);

        std::chrono::duration<double> duration = std::chrono::steady_clock::now() - start;

        // check peak memory usage
        const double memory = peak_memory_mb();

        // verify dominance
        std::string checker_result = "not checked";
        std::vector<std::string> log;
        if (result.status == Status::set_solved || !result.ds.empty()) {
            std::ifstream in(opt.instance);
            error_if(!in, "cannot open file: " + opt.instance);
            auto [first, second] = check_dominance(in, result.ds);
            checker_result = first? "true" : "false";
            log = second;
        }

        // compute omega
        if (!result.omega) result.omega = compute_omega(gr, peo_from_mcs(gr));

        // write the solution
        if (!opt.solution_path.empty()) { // path given
            // open file
            std::ofstream file(opt.solution_path);
            error_if(!file, "cannot open solution file: " + opt.solution_path);
            // write to it
            write_solution(file, result, checker_result, log, duration, memory, opt, GIT_COMMIT);
            error_if(!file, "error while writing solution file: " + opt.solution_path);
        } else { // write to cout
            write_solution(std::cout, result, checker_result, log, duration, memory, opt, GIT_COMMIT);
        }

    } catch (const std::exception& e) {
        std::cerr << "solve: " << e.what() << "\n";
        return 1;
    }
}