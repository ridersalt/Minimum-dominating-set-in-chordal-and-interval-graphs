// Unit tests for the greedy solver (algorithms/greedy.hpp).
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-11-29.
// See AI_USAGE.md ([G4]).
//
// 1. Small graphs with a known optimum where the greedy must reach it.
// 2. Random graphs (fixed seed):
//    - the result is a dominating set, with no duplicates, all vertices in range;
//    - it is identical to a naive O(n^2) greedy with the same tie-breaking rule
//      (largest score, then largest vertex index) and the same redundancy removal
//      (in order of selection), which checks the priority-queue bookkeeping;
//    - no vertex of the result is redundant (minimality after redundancy removal);
//    - for n <= 12: |D| >= optimum (brute force) and |D| <= H(Delta+1) * optimum.
// Exit code 0 if all checks pass, 1 otherwise.
//
// Note: the domination check here is a local helper. Once checker/ exists ([C2]),
// tests should use it instead.

#include "../algorithms/solvers/greedy/greedy.hpp"
#include "parser.hpp"

#include <cstdint>
#include <iostream>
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

graph from_text(const std::string& text) {
    std::istringstream in(text);
    return parse_gr(in);
}

graph from_edges(int n, const std::set<std::pair<int, int>>& edges) {
    std::ostringstream text;
    text << "p ds " << n << " " << edges.size() << "\n";
    for (auto [u, v] : edges) text << u + 1 << " " << v + 1 << "\n";
    return from_text(text.str());
}

// Empty string if D is a valid dominating set of g, otherwise the reason.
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

// Straightforward O(n^2) greedy with the same tie-breaking rule as greedy():
// largest number of undominated vertices in N[v], ties -> largest vertex index.
std::vector<int> naive_greedy(const graph& g) {
    std::vector<int> score(g.n);
    std::vector<bool> dominated(g.n, false);
    std::vector<int> D;
    int count = 0;
    for (int v = 0; v < g.n; ++v) score[v] = g.degree(v) + 1;
    while (count < g.n) {
        int best = 0;
        for (int v = 1; v < g.n; ++v)
            if (score[v] >= score[best]) best = v;
        D.push_back(best);
        std::vector<int> closed(g.neighbors_of(best).begin(), g.neighbors_of(best).end());
        closed.push_back(best);
        for (int w : closed) {
            if (dominated[w]) continue;
            dominated[w] = true;
            ++count;
            --score[w];
            for (int x : g.neighbors_of(w)) --score[x];
        }
    }

    // Redundancy removal, in the order the vertices were chosen: drop a vertex
    // if every vertex in its closed neighbourhood is dominated at least twice.
    std::vector<int> cover(g.n, 0);
    for (int d : D) {
        ++cover[d];
        for (int u : g.neighbors_of(d)) ++cover[u];
    }
    std::vector<int> kept;
    for (int d : D) {
        bool redundant = cover[d] >= 2;
        for (int u : g.neighbors_of(d)) redundant = redundant && cover[u] >= 2;
        if (redundant) {
            --cover[d];
            for (int u : g.neighbors_of(d)) --cover[u];
        } else {
            kept.push_back(d);
        }
    }
    return kept;
}

// Empty string if no vertex of D can be removed without losing domination,
// otherwise the first redundant vertex found.
std::string check_minimal(const graph& g, const std::vector<int>& D) {
    std::vector<int> cover(g.n, 0);
    for (int d : D) {
        ++cover[d];
        for (int u : g.neighbors_of(d)) ++cover[u];
    }
    for (int d : D) {
        bool redundant = cover[d] >= 2;
        for (int u : g.neighbors_of(d)) redundant = redundant && cover[u] >= 2;
        if (redundant) return "vertex " + std::to_string(d) + " is redundant";
    }
    return "";
}

// Size of a minimum dominating set by trying all subsets (only for n <= 12).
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

// Runs greedy(); an exception is reported as a failure instead of ending the test.
solution run_greedy(const graph& g, const std::string& name) {
    try {
        return greedy(g);
    } catch (const std::exception& e) {
        report(false, name, std::string("exception: ") + e.what());
        solution failed_run;
        failed_run.status = Status::error;
        return failed_run;
    }
}

double harmonic(int k) {
    double h = 0.0;
    for (int i = 1; i <= k; ++i) h += 1.0 / i;
    return h;
}

void known_case(const std::string& name, const std::string& text, std::size_t expected_size) {
    const graph g = from_text(text);
    const solution s = run_greedy(g, name);
    const std::string problem = validate(g, s.ds);
    report(problem.empty(), name, problem);
    report(s.status == Status::set_solved, name + " (status)", "status is " + to_string(s.status));
    report(s.ds.size() == expected_size, name + " (size)",
           "|D| = " + std::to_string(s.ds.size()) + ", expected " + std::to_string(expected_size));
}

} // namespace

int main() {
    // --- 1. Small graphs with known optimum ---------------------------------
    known_case("empty graph",                 "p ds 0 0\n", 0);
    known_case("single vertex",               "p ds 1 0\n", 1);
    known_case("three isolated vertices",     "p ds 3 0\n", 3);
    known_case("single edge",                 "p ds 2 1\n1 2\n", 1);
    known_case("isolated vertex + edge",      "p ds 3 1\n1 2\n", 2);
    known_case("path P5",                     "p ds 5 4\n1 2\n2 3\n3 4\n4 5\n", 2);
    known_case("path P7",                     "p ds 7 6\n1 2\n2 3\n3 4\n4 5\n5 6\n6 7\n", 3);
    known_case("star K1,4",                   "p ds 5 4\n1 2\n1 3\n1 4\n1 5\n", 1);
    known_case("triangle",                    "p ds 3 3\n1 2\n1 3\n2 3\n", 1);
    known_case("K4",                          "p ds 4 6\n1 2\n1 3\n1 4\n2 3\n2 4\n3 4\n", 1);
    known_case("two triangles joined by path","p ds 7 7\n1 2\n1 3\n2 3\n3 4\n4 5\n5 6\n5 7\n", 2);

    // --- 2. Random graphs ----------------------------------------------------
    // Raw mt19937 output (no std::*_distribution) so the graphs are identical
    // on every compiler and standard library.
    std::mt19937 rng(20261129);
    const int random_graphs = 2000;
    for (int t = 0; t < random_graphs; ++t) {
        const int n = 1 + static_cast<int>(rng() % 40);
        const int density = static_cast<int>(rng() % 1000);   // edge probability in 1/1000
        std::set<std::pair<int, int>> edges;
        for (int u = 0; u < n; ++u)
            for (int v = u + 1; v < n; ++v)
                if (static_cast<int>(rng() % 1000) < density) edges.insert({u, v});

        const graph g = from_edges(n, edges);
        const std::string name = "random graph #" + std::to_string(t) + " (n=" + std::to_string(n) +
                                 ", m=" + std::to_string(edges.size()) + ")";
        const solution s = run_greedy(g, name);

        const std::string problem = validate(g, s.ds);
        report(problem.empty(), name, problem);
        report(s.status == Status::set_solved, name + " (status)");
        report(s.ds == naive_greedy(g), name + " (same result as naive greedy)");
        const std::string redundant = check_minimal(g, s.ds);
        report(redundant.empty(), name + " (minimal)", redundant);

        if (n <= 12) {
            const int opt = brute_force_optimum(g);
            int max_degree = 0;
            for (int v = 0; v < n; ++v) max_degree = std::max(max_degree, g.degree(v));
            const double bound = harmonic(max_degree + 1) * opt;
            const int size = static_cast<int>(s.ds.size());
            report(size >= opt, name + " (not below optimum)",
                   "|D| = " + std::to_string(size) + " < optimum " + std::to_string(opt));
            report(size <= bound + 1e-9, name + " (within H(Delta+1) * optimum)",
                   "|D| = " + std::to_string(size) + ", bound " + std::to_string(bound));
        }
    }

    std::cout << passed << "/" << (passed + failed) << " greedy checks passed\n";
    return failed == 0 ? 0 : 1;
}
