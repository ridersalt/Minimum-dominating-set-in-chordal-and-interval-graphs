// Whole-graph tests for the clique-tree DP
// (algorithms/solvers/clique_tree_DP/clique_tree_DP.hpp), including the [C3]
// cross-check against the ilp.
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-12-01.
// See AI_tests.md ([G4]).
//
// Every graph is solved twice: with Recovery::set (status set_solved, ds must be a
// dominating set marked optimal, |ds| = info["optimum"]) and with
// Recovery::optimum_only (status optimum_solved, marked optimal, info["optimum"]
// the same value).
// 1. Hand-picked graphs with known optimum (paths, star, isolated vertices, two
//    triangles, 3-sun, clique, several components).
// 2. Rejections: C4 (not chordal) gives status error; a clique above max_bag_size
//    gives status oom with info["omega"].
// 3. Random chordal graphs, n <= 16: optimum equals brute force.
// 4. Random interval graphs, n <= 300: optimum equals the certified PEO greedy.
// 5. Random chordal graphs, n <= 300, small cliques: optimum equals the ilp ([C3]).
// Exit code 0 if all checks pass, 1 otherwise.

#include "parser.hpp"
#include "solvers/ilp/ILP.hpp"
#include "solvers/clique_tree_DP/clique_tree_DP.hpp"
#include "solvers/peo/peo_sweep.hpp"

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

// Random chordal graph: every new vertex is joined to a clique ({u} plus part of
// the clique u was joined to). keep_prob_percent limits how much of that clique is
// kept, which keeps omega small for the larger graphs.
EdgeSet random_chordal(int n, std::mt19937& rng, int keep_prob_percent = 50) {
    std::vector<std::vector<int>> attached_to(n);
    EdgeSet edges;
    for (int v = 1; v < n; ++v) {
        if (rng() % 8 == 0) continue;
        const int u = static_cast<int>(rng() % v);
        std::vector<int> clique = {u};
        for (int w : attached_to[u])
            if (static_cast<int>(rng() % 100) < keep_prob_percent) clique.push_back(w);
        for (int w : clique) edges.insert({std::min(v, w), std::max(v, w)});
        attached_to[v] = clique;
    }
    return edges;
}

std::vector<Interval> random_intervals(int n, std::mt19937& rng) {
    std::vector<Interval> intervals(n);
    for (Interval& iv : intervals) {
        const int l = static_cast<int>(rng() % (4 * n + 10));
        iv = {l, l + static_cast<int>(rng() % 15)};
    }
    return intervals;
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

// Runs the DP; an exception is reported as a failure instead of ending the test.
std::optional<solution> run_dp(const graph& g, Recovery recover, const std::string& name, int max_bag_size = 14) {
    try {
        return clique_tree_DP(g, recover, max_bag_size);
    } catch (const std::exception& e) {
        report(false, name, std::string("exception: ") + e.what());
        return std::nullopt;
    }
}

std::optional<int> info_optimum(const solution& s) {
    const auto it = s.info.find("optimum");
    if (it == s.info.end()) return std::nullopt;
    return std::stoi(it->second);
}

// Solves g with and without recovery and checks that both runs agree. Returns the
// optimum (|ds| of the recovered set), or nullopt with a failure reported.
std::optional<int> dp_optimum(const graph& g, const std::string& name) {
    const auto with_set = run_dp(g, Recovery::set, name + " [recover]");
    const auto without_set = run_dp(g, Recovery::optimum_only, name + " [no recover]");
    if (!with_set || !without_set) return std::nullopt;

    report(with_set->status == Status::set_solved, name + " [recover] (status set_solved)",
           "status " + to_string(with_set->status));
    report(with_set->optimal, name + " [recover] (marked optimal)");
    const std::string problem = validate(g, with_set->ds);
    report(problem.empty(), name + " [recover] (dominating set)", problem);
    const int size = static_cast<int>(with_set->ds.size());
    const auto opt_set = info_optimum(*with_set);
    report(opt_set && *opt_set == size, name + " [recover] (|ds| = info[\"optimum\"])",
           "|ds| " + std::to_string(size) + ", info " + (opt_set ? std::to_string(*opt_set) : "missing"));

    report(without_set->status == Status::optimum_solved, name + " [no recover] (status optimum_solved)",
           "status " + to_string(without_set->status));
    report(without_set->optimal, name + " [no recover] (marked optimal)");
    const auto opt = info_optimum(*without_set);
    report(opt && *opt == size, name + " [no recover] (same optimum in info[\"optimum\"])",
           "info " + (opt ? std::to_string(*opt) : "missing") + ", recovered |ds| " + std::to_string(size));
    return size;
}

void check_optimum(const graph& g, int expected, const std::string& name, const std::string& source) {
    if (const auto got = dp_optimum(g, name))
        report(*got == expected, name + " (equals " + source + ")",
               "DP " + std::to_string(*got) + ", " + source + " " + std::to_string(expected));
}

} // namespace

int main() {
    // --- 1. Hand-picked graphs -------------------------------------------------------------
    const std::vector<std::tuple<std::string, std::string, int>> hand_picked = {
        {"path P3", "p ds 3 2\n1 2\n2 3\n", 1},
        {"path P5", "p ds 5 4\n1 2\n2 3\n3 4\n4 5\n", 2},
        {"path P7", "p ds 7 6\n1 2\n2 3\n3 4\n4 5\n5 6\n6 7\n", 3},
        {"star K1,4", "p ds 5 4\n1 2\n1 3\n1 4\n1 5\n", 1},
        {"isolated vertices", "p ds 3 0\n", 3},
        {"two triangles sharing a vertex", "p ds 5 6\n1 2\n1 3\n2 3\n3 4\n3 5\n4 5\n", 1},
        {"3-sun", "p ds 6 9\n1 2\n1 3\n2 3\n4 1\n4 2\n5 2\n5 3\n6 1\n6 3\n", 2},
        {"clique K5", "p ds 5 10\n1 2\n1 3\n1 4\n1 5\n2 3\n2 4\n2 5\n3 4\n3 5\n4 5\n", 1},
        {"three components (edge, P3, isolated)", "p ds 6 3\n1 2\n3 4\n4 5\n", 3},
    };
    for (const auto& [name, text, opt] : hand_picked) check_optimum(from_text(text), opt, name, "known optimum");

    // --- 2. Rejections ----------------------------------------------------------------------
    {
        const solution s = clique_tree_DP(from_text("p ds 4 4\n1 2\n2 3\n3 4\n4 1\n"), Recovery::set);
        report(s.status == Status::error, "C4 (not chordal) gives status error", "status " + to_string(s.status));
        report(s.ds.empty(), "C4 returns no set");
    }
    {
        const graph k5 = from_text("p ds 5 10\n1 2\n1 3\n1 4\n1 5\n2 3\n2 4\n2 5\n3 4\n3 5\n4 5\n");
        const solution s = clique_tree_DP(k5, Recovery::set, 4);
        report(s.status == Status::oom, "K5 with max_bag_size 4 gives status oom", "status " + to_string(s.status));
        report(s.info.count("omega") && s.info.at("omega") == "5", "K5 with max_bag_size 4 records omega = 5");
        report(s.ds.empty(), "K5 over the cap returns no set");
    }

    std::mt19937 rng(20261201);

    // --- 3. Random chordal graphs against brute force -----------------------------------------
    for (int t = 0; t < 1000; ++t) {
        const int n = 1 + static_cast<int>(rng() % 16);
        const graph g = from_edges(n, random_chordal(n, rng));
        check_optimum(g, brute_force_optimum(g), "chordal graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")",
                      "brute force");
    }

    // --- 4. Random interval graphs against the certified PEO greedy ----------------------------
    for (int t = 0; t < 200; ++t) {
        const int n = 1 + static_cast<int>(rng() % 300);
        const std::vector<Interval> intervals = random_intervals(n, rng);
        EdgeSet edges;
        for (auto [u, v] : interval_edges(intervals)) edges.insert({std::min(u, v), std::max(u, v)});
        const graph g = from_edges(n, edges);
        const std::string name = "interval graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";
        const solution exact = peo_sweep(g, &intervals);
        if (!exact.optimal) {
            report(false, name, "reference not certified");
            continue;
        }
        check_optimum(g, static_cast<int>(exact.ds.size()), name, "PEO greedy");
    }

    // --- 5. Larger chordal graphs against the ilp ([C3]) ----------------------------------------
    for (int t = 0; t < 200; ++t) {
        const int n = 1 + static_cast<int>(rng() % 300);
        const graph g = from_edges(n, random_chordal(n, rng, 30));
        const std::string name = "larger chordal graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";
        IlpParams params;
        params.time_limit_s = 60.0;
        const solution exact = ilp(g, params);
        if (exact.status != Status::set_solved) {
            report(false, name, "ilp did not solve it, status " + to_string(exact.status));
            continue;
        }
        check_optimum(g, static_cast<int>(exact.ds.size()), name, "ilp");
    }

    std::cout << passed << "/" << (passed + failed) << " DP checks passed\n";
    return failed == 0 ? 0 : 1;
}
