// Unit tests for the simplified DmDS local search (algorithms/solvers/DmDS.hpp).
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-11-30.
// See AI_USAGE.md ([G4]).
//
// DmDS is a heuristic, so the tests never require it to find the optimum. They check:
// 1. Input handling: no stop criterion is rejected; empty graph, isolated vertices,
//    single vertex, star, path, 3-sun give valid results.
// 2. Small random graphs (n <= 14, varying density): result is a dominating set without
//    duplicates, never smaller than the brute-force optimum ([C3]) and never larger than
//    the greedy start solution; status, solver name and info fields are set.
// 3. Larger interval graphs (n <= 300): never smaller than the optimum computed by the
//    PEO greedy with right-endpoint order (certified optimal there).
// 4. Reproducibility: same seed and iteration limit give the same set.
// 5. Stop criteria: the iteration limit is respected exactly; a time limit alone stops
//    the run close to the limit.
// The test target is built with _GLIBCXX_ASSERTIONS, so out-of-range vector accesses
// abort instead of passing silently. Exit code 0 if all checks pass, 1 otherwise.

#include "parser.hpp"
#include "../algorithms/solvers/dmds/DmDS.hpp"
#include "../algorithms/solvers/greedy/greedy.hpp"
#include "../algorithms/solvers/peo/peo_sweep.hpp"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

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

using EdgeSet = std::set<std::pair<int, int>>;

graph from_text(const std::string& text) {
    std::istringstream in(text);
    return parse_gr(in).first;
}

graph from_edges(int n, const EdgeSet& edges) {
    std::ostringstream text;
    text << "p ds " << n << " " << edges.size() << "\n";
    for (auto [u, v] : edges) text << u + 1 << " " << v + 1 << "\n";
    return from_text(text.str());
}

std::vector<Interval> random_intervals(int n, int range, std::mt19937& rng) {
    std::vector<Interval> intervals(n);
    for (Interval& iv : intervals) {
        const int a = static_cast<int>(rng() % range);
        const int b = static_cast<int>(rng() % range);
        iv = {std::min(a, b), std::max(a, b)};
    }
    return intervals;
}

graph from_intervals(const std::vector<Interval>& intervals) {
    EdgeSet edges;
    for (auto [u, v] : interval_edges(intervals)) edges.insert({std::min(u, v), std::max(u, v)});
    return from_edges(static_cast<int>(intervals.size()), edges);
}

// Empty string if D is a dominating set without duplicates, otherwise the reason.
std::string validate(const graph& g, const std::vector<int>& D) {
    std::vector<bool> in_d(g.n, false), dominated(g.n, false);
    for (int v : D) {
        if (v < 0 || v >= g.n) return "vertex " + std::to_string(v) + " out of range";
        if (in_d[v]) return "vertex " + std::to_string(v) + " appears twice";
        in_d[v] = true;
        dominated[v] = true;
        for (int u : g.neighbors_of(v)) dominated[u] = true;
    }
    for (int v = 0; v < g.n; ++v)
        if (!dominated[v]) return "vertex " + std::to_string(v) + " not dominated";
    return "";
}

// Size of a minimum dominating set by trying all subsets (n <= 20).
int brute_force_optimum(const graph& g) {
    const int n = g.n;
    if (n == 0) return 0;
    std::vector<std::uint32_t> closed(n);
    for (int v = 0; v < n; ++v) {
        closed[v] = 1u << v;
        for (int u : g.neighbors_of(v)) closed[v] |= 1u << u;
    }
    const std::uint32_t all = (1u << n) - 1;
    int best = n;
    for (std::uint32_t subset = 1; subset <= all; ++subset) {
        const int size = __builtin_popcount(subset);
        if (size >= best) continue;
        std::uint32_t covered = 0;
        for (int v = 0; v < n; ++v)
            if (subset & (1u << v)) covered |= closed[v];
        if (covered == all) best = size;
    }
    return best;
}

StopCriterion iterations(long long k) {
    StopCriterion s;
    s.max_iterations = k;
    return s;
}

// Runs dmds; an exception is reported as a failure instead of ending the test.
std::optional<solution> run(const graph& g, const StopCriterion& stop, std::uint64_t seed, const std::string& name) {
    try {
        return dmds(g, stop, seed);
    } catch (const std::exception& e) {
        report(false, name, std::string("exception: ") + e.what());
        return std::nullopt;
    }
}

// Checks shared by all runs.
void check_common(const graph& g, const solution& s, const std::string& name) {
    const std::string problem = validate(g, s.ds);
    report(problem.empty(), name + " (dominating set)", problem);
    report(s.status == Status::set_solved, name + " (status)", "status is " + to_string(s.status));
    report(s.solver == Solver::simplified_dmds, name + " (solver is Solver::simplified_dmds)");
    report(!s.optimal, name + " (heuristic never claims optimality)");
    for (const char* key : {"iterations", "seed", "alpha", "bms_t"})
        report(s.info.count(key) == 1, name + " (info[\"" + key + "\"] set)");
}

void check_size(const graph& g, const solution& s, int opt, const std::string& name) {
    const int size = static_cast<int>(s.ds.size());
    report(size >= opt, name + " (not below optimum)",
           "|D| = " + std::to_string(size) + " < optimum " + std::to_string(opt));
    const int greedy_size = static_cast<int>(greedy(g).ds.size());
    report(size <= greedy_size, name + " (not larger than greedy start)",
           "|D| = " + std::to_string(size) + " > greedy " + std::to_string(greedy_size));
}

} // namespace

int main() {
    // --- 1. Input handling and hand-picked cases ----------------------------------
    {
        bool threw = false;
        try {
            dmds(from_text("p ds 3 2\n1 2\n2 3\n"), StopCriterion{});
        } catch (const std::exception&) {
            threw = true;
        }
        report(threw, "no stop criterion is rejected");
    }
    const std::vector<std::pair<std::string, std::string>> hand_picked = {
        {"empty graph", "p ds 0 0\n"},
        {"single vertex", "p ds 1 0\n"},
        {"isolated vertices", "p ds 3 0\n"},
        {"single edge", "p ds 2 1\n1 2\n"},
        {"star K1,4", "p ds 5 4\n1 2\n1 3\n1 4\n1 5\n"},
        {"path P5", "p ds 5 4\n1 2\n2 3\n3 4\n4 5\n"},
        {"path P7", "p ds 7 6\n1 2\n2 3\n3 4\n4 5\n5 6\n6 7\n"},
        {"3-sun", "p ds 6 9\n1 2\n1 3\n2 3\n4 1\n4 2\n5 2\n5 3\n6 1\n6 3\n"},
        {"C4 (DmDS works on any graph)", "p ds 4 4\n1 2\n2 3\n3 4\n4 1\n"},
    };
    for (const auto& [name, text] : hand_picked) {
        const graph g = from_text(text);
        if (const auto s = run(g, iterations(500), 1, name)) {
            check_common(g, *s, name);
            check_size(g, *s, brute_force_optimum(g), name);
        }
    }

    // Raw mt19937 output for the instances (no std::*_distribution), so the graphs
    // are identical on every standard library.
    std::mt19937 rng(20261130);

    // --- 2. Small random graphs against the brute-force optimum ---------------------
    int reached_optimum = 0, small_runs = 0;
    for (int t = 0; t < 2000; ++t) {
        const int n = 1 + static_cast<int>(rng() % 14);
        const int sparsity = 1 + static_cast<int>(rng() % 6);  // edge probability 1/sparsity
        EdgeSet edges;
        for (int u = 0; u < n; ++u)
            for (int v = u + 1; v < n; ++v)
                if (rng() % sparsity == 0) edges.insert({u, v});
        const graph g = from_edges(n, edges);
        const std::string name = "small graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";
        if (const auto s = run(g, iterations(1000), t, name)) {
            check_common(g, *s, name);
            const int opt = brute_force_optimum(g);
            check_size(g, *s, opt, name);
            ++small_runs;
            if (static_cast<int>(s->ds.size()) == opt) ++reached_optimum;
        }
    }

    // --- 3. Larger interval graphs against the certified PEO greedy optimum ---------
    for (int t = 0; t < 200; ++t) {
        const int n = 1 + static_cast<int>(rng() % 300);
        const std::vector<Interval> intervals = random_intervals(n, 4 * n + 10, rng);
        const graph g = from_intervals(intervals);
        const std::string name = "interval graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";
        const solution exact = peo_sweep(g, &intervals);
        if (!exact.optimal) {
            report(false, name, "reference solution not certified");
            continue;
        }
        if (const auto s = run(g, iterations(2000), t, name)) {
            check_common(g, *s, name);
            check_size(g, *s, static_cast<int>(exact.ds.size()), name);
        }
    }

    // --- 4. Reproducibility -----------------------------------------------------------
    {
        const std::vector<Interval> intervals = random_intervals(150, 400, rng);
        const graph g = from_intervals(intervals);
        const auto a = run(g, iterations(5000), 42, "same seed run A");
        const auto b = run(g, iterations(5000), 42, "same seed run B");
        if (a && b) report(a->ds == b->ds, "same seed and iteration limit give the same set");
    }

    // --- 5. Stop criteria ---------------------------------------------------------------
    {
        // path on 300 vertices: optimum 100, so |D*| stays above 1 and the run cannot
        // end early
        EdgeSet path;
        for (int v = 0; v + 1 < 300; ++v) path.insert({v, v + 1});
        const graph g = from_edges(300, path);
        if (const auto s = run(g, iterations(1234), 7, "iteration limit")) {
            report(s->info.at("iterations") == "1234", "iteration limit is respected",
                   "iterations = " + s->info.at("iterations"));
        }

        StopCriterion time_only;
        time_only.time_limit_s = 0.2;
        const auto begin = std::chrono::steady_clock::now();
        const auto s = run(g, time_only, 7, "time limit only");
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
        if (s) {
            check_common(g, *s, "time limit only");
            report(seconds >= 0.2 && seconds < 1.0, "time limit only stops near the limit",
                   "took " + std::to_string(seconds) + " s for a 0.2 s limit");
        }
    }

    std::cout << "info: DmDS reached the optimum on " << reached_optimum << "/" << small_runs
              << " small graphs (1000 iterations; not a pass/fail criterion)\n";
    std::cout << passed << "/" << (passed + failed) << " DmDS checks passed\n";
    return failed == 0 ? 0 : 1;
}
