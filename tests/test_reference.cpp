// Reference-case test [C4]: every solver on every instance in instances/reference/
// (all subfolders), against the optimum stored in the file.
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-12-06.
// See AI_tests.md ([G4]).
//
// Expected values come from the parser (graph.file_gamma, file_omega, file_class),
// i.e. the same code the driver uses, reading these comment lines:
//   c gamma <k>         optimum (required)
//   c omega <k>         clique number (chordal instances)
//   c class <name>      "chordal", "interval" or "non-chordal"; files without a
//                       class line (House of Graphs) are treated as chordal
//   c interval v l r    interval model (read for class interval)
//
// Checks per instance (every returned set also goes through the independent
// checker in checker/, [C2]):
//  - class: chordal files have a PEO (MCS order passes is_peo) and the stored omega
//    equals compute_omega; "non-chordal" files have none; interval files carry a
//    complete interval model.
//  - ilp: set_solved, optimal, |D| = gamma.
//  - clique-tree DP: chordal with omega <= 14: set_solved with |D| = optimum = gamma,
//    and optimum_only gives the same optimum; omega > 14: oom without a set;
//    non-chordal: error without a set.
//  - PEO greedy: chordal: valid set, |D| >= gamma, |D| = gamma if marked optimal,
//    lower bound <= gamma; non-chordal: refused (exception or status error), no set.
//  - sweep: interval: set_solved, optimal, |D| = gamma; other files: reading them
//    with the interval flag fails (that is how the driver reports "no model").
//  - greedy, greedy with reductions, DmDS (2000 iterations, seed 1): valid set,
//    |D| >= gamma.
// Exit code 0 if all checks pass, 1 otherwise.

#include "parser.hpp"
#include "solvers/clique_tree_DP/clique_tree_DP.hpp"
#include "solvers/dmds/DmDS.hpp"
#include "solvers/greedy/greedy.hpp"
#include "solvers/ilp/ILP.hpp"
#include "solvers/peo/peo_sweep.hpp"
#include "solvers/peo/peo_utils.hpp"

#include "../checker/checker.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#ifndef REFERENCE_DIR
#error "REFERENCE_DIR must point to instances/reference (set in CMakeLists.txt)"
#endif

namespace {

namespace fs = std::filesystem;

int failed = 0;
int passed = 0;

void report(bool ok, const std::string& name, const std::string& detail = "") {
    if (ok) {
        ++passed;
    } else {
        ++failed;
        std::cout << "FAIL  " << name << (detail.empty() ? "" : ": " + detail) << "\n";
    }
}

std::string checker_problem(const fs::path& path, const std::vector<int>& ds) {
    std::ifstream in(path);
    const auto [ok, log] = check_dominance(in, ds);
    if (ok) return "";
    return log.empty() ? "not dominating" : "not dominating: " + log.front();
}

// A returned set must exist, pass the checker and have the expected relation to gamma.
void check_set(const fs::path& path, const solution& s, int gamma, bool must_be_optimal, const std::string& name) {
    report(s.status == Status::set_solved, name + " (status set_solved)", "status " + to_string(s.status));
    if (s.status != Status::set_solved) return;
    const std::string problem = checker_problem(path, s.ds);
    report(problem.empty(), name + " (checker)", problem);
    const int size = static_cast<int>(s.ds.size());
    if (must_be_optimal) {
        report(size == gamma, name + " (|D| = gamma)", "|D| " + std::to_string(size) + ", gamma " + std::to_string(gamma));
    } else {
        report(size >= gamma, name + " (|D| >= gamma)", "|D| " + std::to_string(size) + ", gamma " + std::to_string(gamma));
        if (s.optimal)
            report(size == gamma, name + " (marked optimal, so |D| = gamma)",
                   "|D| " + std::to_string(size) + ", gamma " + std::to_string(gamma));
    }
}

// Runs f; an exception is reported as a failure instead of ending the test.
std::optional<solution> run(const std::function<solution()>& f, const std::string& name) {
    try {
        return f();
    } catch (const std::exception& e) {
        report(false, name, std::string("exception: ") + e.what());
        return std::nullopt;
    }
}

void check_instance(const fs::path& path) {
    const std::string file = fs::relative(path, REFERENCE_DIR).generic_string();

    graph g;
    std::vector<Interval> intervals;
    try {
        g = parse_gr_file(path).first;
    } catch (const std::exception& ex) {
        report(false, file + " (parse)", ex.what());
        return;
    }
    if (!g.file_gamma) {
        report(false, file, "no 'c gamma' line");
        return;
    }
    const int gamma = *g.file_gamma;
    const std::string cls = g.file_class.value_or("chordal");
    const bool interval = cls == "interval";
    const bool chordal = cls == "chordal" || interval;
    report(chordal || cls == "non-chordal", file + " (known class)", "class '" + cls + "'");

    // an interval file must carry a complete model (the parser checks every vertex)
    if (interval) {
        try {
            intervals = parse_gr_file(path, true).second;
            report(static_cast<int>(intervals.size()) == g.n, file + " (interval model complete)");
        } catch (const std::exception& ex) {
            report(false, file + " (interval model)", ex.what());
            return;
        }
    }

    // --- class membership --------------------------------------------------------------
    const std::vector<int> peo = peo_from_mcs(g);
    report(is_peo(g, peo) == chordal, file + (chordal ? " (has a PEO)" : " (has no PEO)"));
    const std::optional<int> omega = compute_omega(g, peo);
    if (chordal) {
        report(g.file_omega.has_value(), file + " (omega stored)");
        if (g.file_omega)
            report(omega == g.file_omega, file + " (stored omega = computed omega)",
                   "stored " + std::to_string(*g.file_omega) + ", computed " + (omega ? std::to_string(*omega) : "none"));
    }

    // --- ilp ---------------------------------------------------------------------------
    if (const auto s = run([&] { IlpParams p; p.time_limit_s = 60.0; return ilp(g, p); }, file + " ilp")) {
        check_set(path, *s, gamma, true, file + " ilp");
        report(s->optimal, file + " ilp (marked optimal)");
    }

    // --- clique-tree DP ----------------------------------------------------------------
    for (const Recovery mode : {Recovery::set, Recovery::optimum_only}) {
        const std::string name = file + (mode == Recovery::set ? " tree_dp" : " tree_dp [no recover]");
        const auto s = run([&] { return clique_tree_DP(g, mode, 14); }, name);
        if (!s) continue;
        if (!chordal) {
            report(s->status == Status::error && s->ds.empty(), name + " (not chordal: error, no set)",
                   "status " + to_string(s->status));
        } else if (omega && *omega > 14) {
            report(s->status == Status::oom && s->ds.empty(), name + " (omega above cap: oom, no set)",
                   "status " + to_string(s->status));
        } else {
            if (mode == Recovery::set) check_set(path, *s, gamma, true, name);
            else report(s->status == Status::optimum_solved, name + " (status optimum_solved)",
                        "status " + to_string(s->status));
            report(s->optimum == gamma, name + " (optimum = gamma)",
                   "optimum " + (s->optimum ? std::to_string(*s->optimum) : std::string("missing")));
        }
    }

    // --- PEO greedy (MCS order) --------------------------------------------------------
    // On a graph that is not chordal, peo_sweep throws (the driver turns that into an
    // error row); returning status error without a set is accepted as well.
    if (!chordal) {
        bool refused = false;
        try {
            const solution s = peo_sweep(g);
            refused = s.status == Status::error && s.ds.empty();
        } catch (const std::exception&) {
            refused = true;
        }
        report(refused, file + " peo_greedy (not chordal: refused, no set)");
    } else if (const auto s = run([&] { return peo_sweep(g); }, file + " peo_greedy")) {
        {
            check_set(path, *s, gamma, false, file + " peo_greedy");
            if (const auto it = s->info.find("lower_bound"); it != s->info.end())
                report(std::stoi(it->second) <= gamma, file + " peo_greedy (lower bound <= gamma)",
                       "lower bound " + it->second);
        }
    }

    // --- sweep (interval model) --------------------------------------------------------
    if (interval) {
        if (const auto s = run([&] { return peo_sweep(g, &intervals); }, file + " sweep")) {
            check_set(path, *s, gamma, true, file + " sweep");
            report(s->optimal, file + " sweep (marked optimal)");
        }
    } else {
        bool rejected = false;
        try {
            parse_gr_file(path, true);
        } catch (const std::exception&) {
            rejected = true;
        }
        report(rejected, file + " sweep (no interval model: reading with intervals fails)");
    }

    // --- heuristics --------------------------------------------------------------------
    if (const auto s = run([&] { return greedy(g, false); }, file + " greedy"))
        check_set(path, *s, gamma, false, file + " greedy");
    if (const auto s = run([&] { return greedy(g, true); }, file + " greedy_reduced"))
        check_set(path, *s, gamma, false, file + " greedy_reduced");
    if (const auto s = run([&] {
            StopCriterion stop;
            stop.max_iterations = 2000;
            return dmds(g, stop, 1);
        }, file + " dmds"))
        check_set(path, *s, gamma, false, file + " dmds");
}

} // namespace

int main() {
    std::vector<fs::path> files;
    for (const auto& entry : fs::recursive_directory_iterator(REFERENCE_DIR))
        if (entry.is_regular_file() && entry.path().extension() == ".gr") files.push_back(entry.path());
    std::sort(files.begin(), files.end());

    report(!files.empty(), "reference instances found", std::string("none in ") + REFERENCE_DIR);
    for (const fs::path& path : files) check_instance(path);

    std::cout << files.size() << " reference instances, " << passed << "/" << (passed + failed)
              << " reference checks passed\n";
    return failed == 0 ? 0 : 1;
}
