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
// 3. Reduction rules (greedy(g, true), algorithms/common/reduce.hpp), on random
//    graphs with many leaves and isolated vertices:
//    - reduce() marks exactly the expected vertices (own reference): every
//      isolated vertex, the neighbour of every leaf, and the lower end of an
//      isolated edge (K2);
//    - the result is a minimal dominating set without duplicates and contains
//      every forced vertex (a forced vertex is never redundant);
//    - for n <= 12: |D| >= optimum (brute force);
//    - on graphs where no rule applies, greedy(g, true) equals greedy(g).
// Exit code 0 if all checks pass, 1 otherwise.
//
// Note: the domination check here is a local helper. Once checker/ exists ([C2]),
// tests should use it instead.

#include "../algorithms/solvers/greedy/greedy.hpp"
#include "parser.hpp"

#include <algorithm>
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
    return parse_gr(in).first;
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
solution run_greedy(const graph& g, const std::string& name, bool use_reduction = false) {
    try {
        return greedy(g, use_reduction);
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

// Expected forced vertices, written independently of reduce(): isolated vertices,
// the neighbour of a leaf, and the lower end of an isolated edge.
std::vector<bool> expected_forced(const graph& g) {
    std::vector<bool> forced(g.n, false);
    for (int v = 0; v < g.n; ++v) {
        if (g.degree(v) == 0) forced[v] = true;
        if (g.degree(v) != 1) continue;
        const int u = g.neighbors_of(v)[0];
        if (g.degree(u) == 1) forced[std::min(u, v)] = true;
        else forced[u] = true;
    }
    return forced;
}

// Random graph with many leaves and isolated vertices: pendant vertices on a
// growing core, some extra core edges, isolated vertices and isolated edges.
std::set<std::pair<int, int>> random_leafy_edges(int n, std::mt19937& rng) {
    std::set<std::pair<int, int>> edges;
    for (int v = 1; v < n; ++v) {
        const int kind = static_cast<int>(rng() % 6);
        if (kind == 0) continue;                                    // isolated (for now)
        if (kind == 1 && v + 1 < n) {                               // isolated edge
            edges.insert({v, v + 1});
            ++v;
            continue;
        }
        const int u = static_cast<int>(rng() % v);
        edges.insert({std::min(u, v), std::max(u, v)});             // pendant on the core
        if (kind >= 4) {                                            // extra core edge
            const int w = static_cast<int>(rng() % v);
            if (w != u) edges.insert({std::min(u, w), std::max(u, w)});
        }
    }
    return edges;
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

    // --- 3. Reduction rules ---------------------------------------------------------
    for (int t = 0; t < 2000; ++t) {
        const int n = 1 + static_cast<int>(rng() % 40);
        const graph g = from_edges(n, random_leafy_edges(n, rng));
        const std::string name = "reduction #" + std::to_string(t) + " (n=" + std::to_string(n) +
                                 ", m=" + std::to_string(g.m) + ")";

        const std::vector<bool> forced = expected_forced(g);
        report(reduce(g) == forced, name + " (reduce marks the expected vertices)");

        const solution s = run_greedy(g, name, true);
        const std::string problem = validate(g, s.ds);
        report(problem.empty(), name + " (dominating set)", problem);
        const std::string redundant = check_minimal(g, s.ds);
        report(redundant.empty(), name + " (minimal)", redundant);
        bool contains_forced = true;
        for (int v = 0; v < n; ++v)
            if (forced[v] && std::find(s.ds.begin(), s.ds.end(), v) == s.ds.end()) contains_forced = false;
        report(contains_forced, name + " (contains every forced vertex)");
        if (n <= 12) {
            const int opt = brute_force_optimum(g);
            report(static_cast<int>(s.ds.size()) >= opt, name + " (not below optimum)",
                   "|D| = " + std::to_string(s.ds.size()) + " < optimum " + std::to_string(opt));
        }
    }
    // no rule applies (cycle plus chords, minimum degree >= 2): same result as plain greedy
    for (int t = 0; t < 300; ++t) {
        const int n = 3 + static_cast<int>(rng() % 30);
        std::set<std::pair<int, int>> edges;
        for (int v = 0; v < n; ++v) {
            const int w = (v + 1) % n;
            edges.insert({std::min(v, w), std::max(v, w)});
        }
        for (int e = 0; e < n / 2; ++e) {
            const int u = static_cast<int>(rng() % n), v = static_cast<int>(rng() % n);
            if (u != v) edges.insert({std::min(u, v), std::max(u, v)});
        }
        const graph g = from_edges(n, edges);
        const std::string name = "no rule applies #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";
        report(run_greedy(g, name, true).ds == run_greedy(g, name).ds, name + " (same result as without reduction)");
    }

    std::cout << passed << "/" << (passed + failed) << " greedy checks passed\n";
    return failed == 0 ? 0 : 1;
}
