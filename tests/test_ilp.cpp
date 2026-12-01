// Unit tests for the ilp solver (algorithms/solvers/ilp.cpp, HiGHS).
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-11-30.
// See AI_USAGE.md ([G4]).
//
// 1. Hand-picked cases with known optimum: empty graph, single vertex, two isolated
//    vertices, single edge, star, paths, cycles (also non-chordal), 3-sun, clique.
// 2. Small random graphs (n <= 14, varying density): size equals the brute-force
//    optimum, status solved, certified optimal.
// 3. Interval graphs (n <= 300): size equals the certified PEO greedy optimum
//    (first [C3]-style cross-check between two exact methods).
// 4. Time limit: a large random graph with a tiny limit ends with status timeout;
//    a set returned on timeout must still be dominating, and the lower bound must not
//    exceed its size.
// Every returned set is checked for domination and duplicates; a recorded lower bound
// must never exceed the optimum. Exit code 0 if all checks pass, 1 otherwise.

#include "parser.hpp"
#include "../algorithms/solvers/ilp/ILP.hpp"
#include "../algorithms/solvers/peo/peo_sweep.hpp"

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
    return parse_gr(in);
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

std::optional<int> recorded_lower_bound(const solution& s) {
    const auto it = s.info.find("lower_bound");
    if (it == s.info.end()) return std::nullopt;
    return std::stoi(it->second);
}

// Runs the ilp; an exception is reported as a failure instead of ending the test.
std::optional<solution> run(const graph& g, double time_limit_s, const std::string& name) {
    try {
        IlpParams params;
        params.time_limit_s = time_limit_s;
        return ilp(g, params);
    } catch (const std::exception& e) {
        report(false, name, std::string("exception: ") + e.what());
        return std::nullopt;
    }
}

// The ilp must solve the instance to optimality and return exactly `opt` vertices.
void check_exact(const graph& g, int opt, const std::string& name) {
    const auto s = run(g, 60.0, name);
    if (!s) return;
    const std::string problem = validate(g, s->ds);
    report(problem.empty(), name + " (dominating set)", problem);
    report(s->solver == "ilp", name + " (solver name)", "solver is " + s->solver);
    report(s->status == Status::set_solved, name + " (status solved)", "status is " + to_string(s->status));
    report(s->optimal, name + " (marked optimal)");
    report(static_cast<int>(s->ds.size()) == opt, name + " (equals optimum)",
           "|D| = " + std::to_string(s->ds.size()) + ", optimum " + std::to_string(opt));
    if (const auto lb = recorded_lower_bound(*s))
        report(*lb <= opt, name + " (lower bound <= optimum)",
               "lower bound " + std::to_string(*lb) + " > optimum " + std::to_string(opt));
}

} // namespace

int main() {
    // --- 1. Hand-picked cases -------------------------------------------------------
    const std::vector<std::pair<std::string, std::string>> hand_picked = {
        {"empty graph", "p ds 0 0\n"},
        {"single vertex", "p ds 1 0\n"},
        {"two isolated vertices", "p ds 2 0\n"},
        {"single edge", "p ds 2 1\n1 2\n"},
        {"isolated vertices", "p ds 3 0\n"},
        {"star K1,4", "p ds 5 4\n1 2\n1 3\n1 4\n1 5\n"},
        {"path P5", "p ds 5 4\n1 2\n2 3\n3 4\n4 5\n"},
        {"path P7", "p ds 7 6\n1 2\n2 3\n3 4\n4 5\n5 6\n6 7\n"},
        {"cycle C4", "p ds 4 4\n1 2\n2 3\n3 4\n4 1\n"},
        {"cycle C7", "p ds 7 7\n1 2\n2 3\n3 4\n4 5\n5 6\n6 7\n7 1\n"},
        {"3-sun", "p ds 6 9\n1 2\n1 3\n2 3\n4 1\n4 2\n5 2\n5 3\n6 1\n6 3\n"},
        {"clique K5", "p ds 5 10\n1 2\n1 3\n1 4\n1 5\n2 3\n2 4\n2 5\n3 4\n3 5\n4 5\n"},
    };
    for (const auto& [name, text] : hand_picked) {
        const graph g = from_text(text);
        check_exact(g, brute_force_optimum(g), name);
    }

    // Raw mt19937 output (no std::*_distribution), so the graphs are identical on
    // every standard library.
    std::mt19937 rng(20261130);

    // --- 2. Small random graphs against the brute-force optimum -----------------------
    for (int t = 0; t < 1000; ++t) {
        const int n = 1 + static_cast<int>(rng() % 14);
        const int sparsity = 1 + static_cast<int>(rng() % 6);  // edge probability 1/sparsity
        EdgeSet edges;
        for (int u = 0; u < n; ++u)
            for (int v = u + 1; v < n; ++v)
                if (rng() % sparsity == 0) edges.insert({u, v});
        const graph g = from_edges(n, edges);
        check_exact(g, brute_force_optimum(g), "small graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")");
    }

    // --- 3. Interval graphs against the certified PEO greedy optimum ------------------
    for (int t = 0; t < 100; ++t) {
        const int n = 1 + static_cast<int>(rng() % 300);
        // short intervals (length < 20) so the optimum is not trivially 1
        std::vector<Interval> intervals = random_intervals(n, 4 * n + 10, rng);
        for (Interval& iv : intervals) iv.r = iv.l + static_cast<int>((iv.r - iv.l) % 20);
        const graph g = from_intervals(intervals);
        const std::string name = "interval graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";
        const solution exact = peo_sweep(g, &intervals);
        if (!exact.optimal) {
            report(false, name, "reference solution not certified");
            continue;
        }
        check_exact(g, static_cast<int>(exact.ds.size()), name);
    }

    // --- 4. Time limit ------------------------------------------------------------------
    {
        // sparse random graph, n = 5000, average degree about 6: far too large to
        // solve in 1 ms
        const int n = 5000;
        EdgeSet edges;
        while (static_cast<int>(edges.size()) < 3 * n) {
            const int u = static_cast<int>(rng() % n), v = static_cast<int>(rng() % n);
            if (u != v) edges.insert({std::min(u, v), std::max(u, v)});
        }
        const graph g = from_edges(n, edges);
        if (const auto s = run(g, 0.001, "tiny time limit")) {
            report(s->status == Status::timeout, "tiny time limit (status timeout)",
                   "status is " + to_string(s->status));
            report(!s->optimal, "tiny time limit (not marked optimal)");
            if (!s->ds.empty()) {
                const std::string problem = validate(g, s->ds);
                report(problem.empty(), "tiny time limit (returned set is dominating)", problem);
                if (const auto lb = recorded_lower_bound(*s))
                    report(*lb <= static_cast<int>(s->ds.size()), "tiny time limit (lower bound <= |D|)");
            }
        }
    }

    std::cout << passed << "/" << (passed + failed) << " ilp checks passed\n";
    return failed == 0 ? 0 : 1;
}
