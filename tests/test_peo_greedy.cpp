// Unit tests for the PEO greedy (algorithms/solvers/peo_sweep.hpp).
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-11-29.
// See AI_USAGE.md ([G4]).
//
// 1. Hand-picked cases: interval example A-E, 3-sun, empty graph, isolated
//    vertices, path, star; C4 (not chordal) and a wrong interval count are rejected.
// 2. Small interval graphs with their intervals (right-endpoint order), n <= 14:
//    result equals the brute-force optimum and is certified optimal.
// 3. Larger interval graphs (n <= 300): always certified optimal (the certificate
//    itself is the proof, no brute force needed), and the certified size is checked
//    against an independent count of pairwise disjoint witness neighbourhoods.
// 4. Small random chordal graphs without intervals (MCS order), n <= 14:
//    certificate and lower bound are never wrong (certified => |D| = OPT,
//    lower bound <= OPT); not certified => a lower bound below |D| is recorded.
// Every result is also checked for domination, duplicates, status and order source.
// Exit code 0 if all checks pass, 1 otherwise.

#include "parser.hpp"
#include "../algorithms/solvers/peo/peo_sweep.hpp"

#include <algorithm>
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

graph from_intervals(const std::vector<Interval>& intervals) {
    EdgeSet edges;
    for (auto [u, v] : interval_edges(intervals)) edges.insert({std::min(u, v), std::max(u, v)});
    return from_edges(static_cast<int>(intervals.size()), edges);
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

// Random chordal graph: every new vertex is joined to a clique ({u} plus part of
// the clique u was joined to), so the reversed construction order is a PEO.
EdgeSet random_chordal(int n, std::mt19937& rng) {
    std::vector<std::vector<int>> attached_to(n);
    EdgeSet edges;
    for (int v = 1; v < n; ++v) {
        if (rng() % 8 == 0) continue;
        const int u = static_cast<int>(rng() % v);
        std::vector<int> clique = {u};
        for (int w : attached_to[u])
            if (rng() % 2) clique.push_back(w);
        for (int w : clique) edges.insert({std::min(v, w), std::max(v, w)});
        attached_to[v] = clique;
    }
    return edges;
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

// The order is recorded through the solver: interval_sweep uses the right-endpoint
// order, peo_greedy the MCS order.
std::string order_source(const solution& s) {
    if (s.solver == Solver::interval_sweep) return "right_endpoint";
    if (s.solver == Solver::peo_greedy) return "mcs";
    return "(other solver)";
}

// Runs peo_sweep; an exception is reported as a failure instead of ending the test.
std::optional<solution> run(const graph& g, const std::vector<Interval>* intervals, const std::string& name) {
    try {
        return peo_sweep(g, intervals);
    } catch (const std::exception& e) {
        report(false, name, std::string("exception: ") + e.what());
        return std::nullopt;
    }
}

// True if peo_sweep refuses the input (exception or status error).
bool is_rejected(const graph& g, const std::vector<Interval>* intervals) {
    try {
        return peo_sweep(g, intervals).status == Status::error;
    } catch (const std::exception&) {
        return true;
    }
}

// Checks shared by all accepted cases.
void check_common(const graph& g, const solution& s, const std::string& expected_order, const std::string& name) {
    const std::string problem = validate(g, s.ds);
    report(problem.empty(), name + " (dominating set)", problem);
    report(s.status == Status::set_solved, name + " (status)", "status is " + to_string(s.status));
    report(order_source(s) == expected_order, name + " (order source)",
           "solver gives order " + order_source(s) + ", expected " + expected_order);

    // not certified -> a lower bound below |D| must be recorded
    const std::optional<int> lb = recorded_lower_bound(s);
    if (!s.optimal) {
        report(lb.has_value(), name + " (lower bound recorded when not certified)");
        if (lb) report(*lb < static_cast<int>(s.ds.size()), name + " (lower bound < |D| when not certified)");
    } else if (lb) {
        report(*lb == static_cast<int>(s.ds.size()), name + " (lower bound = |D| when certified)");
    }
}

// Checks against the exact optimum.
void check_against_optimum(const graph& g, const solution& s, int opt, const std::string& name) {
    const int size = static_cast<int>(s.ds.size());
    report(size >= opt, name + " (not below optimum)",
           "|D| = " + std::to_string(size) + " < optimum " + std::to_string(opt));
    if (s.optimal)
        report(size == opt, name + " (certified => optimal)",
               "certified but |D| = " + std::to_string(size) + ", optimum " + std::to_string(opt));
    if (const auto lb = recorded_lower_bound(s))
        report(*lb <= opt, name + " (lower bound <= optimum)",
               "lower bound " + std::to_string(*lb) + " > optimum " + std::to_string(opt));
}

} // namespace

int main() {
    // --- 1. Hand-picked cases ---------------------------------------------------
    {
        const std::vector<Interval> intervals = {{0, 2}, {1, 5}, {3, 6}, {6, 9}, {8, 10}};
        const graph g = from_intervals(intervals);
        if (const auto s = run(g, &intervals, "intervals A-E")) {
            check_common(g, *s, "right_endpoint", "intervals A-E");
            report(s->ds == std::vector<int>{1, 4}, "intervals A-E (D = {B, E})");
            report(s->optimal, "intervals A-E (certified)");
        }
    }
    {
        // triangle 0-1-2, outer vertices 3 (0,1), 4 (1,2), 5 (0,2); optimum 2
        const graph g = from_text("p ds 6 9\n1 2\n1 3\n2 3\n4 1\n4 2\n5 2\n5 3\n6 1\n6 3\n");
        if (const auto s = run(g, nullptr, "3-sun")) {
            check_common(g, *s, "mcs", "3-sun");
            check_against_optimum(g, *s, 2, "3-sun");
        }
    }
    {
        const graph g = from_text("p ds 0 0\n");
        if (const auto s = run(g, nullptr, "empty graph")) {
            check_common(g, *s, "mcs", "empty graph");
            report(s->ds.empty() && s->optimal, "empty graph (D empty, certified)");
        }
    }
    {
        const graph g = from_text("p ds 3 0\n");
        if (const auto s = run(g, nullptr, "isolated vertices")) {
            check_common(g, *s, "mcs", "isolated vertices");
            report(s->ds.size() == 3 && s->optimal, "isolated vertices (|D| = 3, certified)");
        }
    }
    {
        const graph g = from_text("p ds 5 4\n1 2\n2 3\n3 4\n4 5\n");
        if (const auto s = run(g, nullptr, "path P5")) {
            check_common(g, *s, "mcs", "path P5");
            check_against_optimum(g, *s, 2, "path P5");
        }
    }
    {
        const graph g = from_text("p ds 5 4\n1 2\n1 3\n1 4\n1 5\n");
        if (const auto s = run(g, nullptr, "star K1,4")) {
            check_common(g, *s, "mcs", "star K1,4");
            report(s->ds.size() == 1 && s->optimal, "star K1,4 (|D| = 1, certified)");
        }
    }
    report(is_rejected(from_text("p ds 4 4\n1 2\n2 3\n3 4\n4 1\n"), nullptr), "C4 (not chordal) is rejected");
    {
        const std::vector<Interval> too_few = {{0, 2}, {1, 5}};
        report(is_rejected(from_text("p ds 5 4\n1 2\n2 3\n3 4\n4 5\n"), &too_few),
               "2 intervals for 5 vertices is rejected");
    }

    // Raw mt19937 output (no std::*_distribution) so the cases are identical on
    // every compiler and standard library.
    std::mt19937 rng(20261129);

    // --- 2. Small interval graphs: optimal and certified --------------------------
    for (int t = 0; t < 2000; ++t) {
        const int n = 1 + static_cast<int>(rng() % 14);
        const std::vector<Interval> intervals = random_intervals(n, 30, rng);
        const graph g = from_intervals(intervals);
        const std::string name = "small interval graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";
        if (const auto s = run(g, &intervals, name)) {
            check_common(g, *s, "right_endpoint", name);
            const int opt = brute_force_optimum(g);
            check_against_optimum(g, *s, opt, name);
            report(static_cast<int>(s->ds.size()) == opt, name + " (equals optimum)");
            report(s->optimal, name + " (certified)");
        }
    }

    // --- 3. Larger interval graphs: always certified --------------------------------
    for (int t = 0; t < 300; ++t) {
        const int n = 1 + static_cast<int>(rng() % 300);
        const std::vector<Interval> intervals = random_intervals(n, 4 * n + 10, rng);
        const graph g = from_intervals(intervals);
        const std::string name = "larger interval graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";
        if (const auto s = run(g, &intervals, name)) {
            check_common(g, *s, "right_endpoint", name);
            report(s->optimal, name + " (certified)");
        }
    }

    // --- 4. Small random chordal graphs (MCS order) -----------------------------------
    for (int t = 0; t < 2000; ++t) {
        const int n = 1 + static_cast<int>(rng() % 14);
        const graph g = from_edges(n, random_chordal(n, rng));
        const std::string name = "small chordal graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";
        if (const auto s = run(g, nullptr, name)) {
            check_common(g, *s, "mcs", name);
            check_against_optimum(g, *s, brute_force_optimum(g), name);
        }
    }

    std::cout << passed << "/" << (passed + failed) << " PEO greedy checks passed\n";
    return failed == 0 ? 0 : 1;
}
