// Unit tests for build_clique_tree (algorithms/solvers/clique_tree_DP.hpp).
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-11-30.
// See AI_USAGE.md ([G4]).
//
// The clique tree of a PEO: bag[v] = {v} plus the later neighbours L(v), parent[v] =
// earliest later neighbour (-1 if none), width = largest bag - 1 = omega - 1.
// 1. Hand-picked cases with exact expected bags, parents and width: two triangles
//    sharing a vertex, empty graph, isolated vertices, path, clique.
// 2. Random chordal graphs (MCS order) and random interval graphs (right-endpoint
//    order): every structural property is checked against its definition:
//    peo/pos consistent; bag[v][0] = v and bag[v] \ {v} = L(v); parent is the
//    earliest later neighbour; every bag is a clique; every edge lies in a bag;
//    the bags containing a vertex form a connected subtree (running intersection);
//    bag[v] and bag[parent] share exactly L(v); number of roots = number of
//    connected components; width = omega - 1 (omega by brute force for n <= 16).
// Exit code 0 if all checks pass, 1 otherwise.

#include "parser.hpp"
#include "../algorithms/solvers/peo/peo_utils.hpp"
#include "../algorithms/solvers/clique_tree_DP/clique_tree_DP.hpp"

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
// the clique u was joined to), so the graph is chordal by construction.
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

std::vector<Interval> random_intervals(int n, std::mt19937& rng) {
    std::vector<Interval> intervals(n);
    for (Interval& iv : intervals) {
        const int l = static_cast<int>(rng() % (4 * n + 10));
        iv = {l, l + static_cast<int>(rng() % 15)};
    }
    return intervals;
}

bool adjacent(const graph& g, int u, int v) {
    const auto nb = g.neighbors_of(u);
    return std::find(nb.begin(), nb.end(), v) != nb.end();
}

// Size of a largest clique by trying all subsets (n <= 16).
int brute_force_omega(const graph& g) {
    const int n = g.n;
    std::vector<std::uint32_t> adj(n, 0);
    for (int v = 0; v < n; ++v)
        for (int u : g.neighbors_of(v)) adj[v] |= 1u << u;
    int best = 0;
    for (std::uint32_t s = 1; s < (1u << n); ++s) {
        const int size = __builtin_popcount(s);
        if (size <= best) continue;
        bool clique = true;
        for (int v = 0; v < n && clique; ++v)
            if ((s >> v & 1) && (s & ~adj[v] & ~(1u << v))) clique = false;
        if (clique) best = size;
    }
    return best;
}

int count_components(const graph& g) {
    std::vector<int> label(g.n, -1);
    int components = 0;
    for (int s = 0; s < g.n; ++s) {
        if (label[s] != -1) continue;
        std::vector<int> stack = {s};
        label[s] = components;
        while (!stack.empty()) {
            const int v = stack.back();
            stack.pop_back();
            for (int u : g.neighbors_of(v))
                if (label[u] == -1) { label[u] = components; stack.push_back(u); }
        }
        ++components;
    }
    return components;
}

std::optional<CliqueTree> build(const graph& g, const std::vector<int>& order, const std::string& name) {
    try {
        return build_clique_tree(g, order);
    } catch (const std::exception& e) {
        report(false, name, std::string("exception: ") + e.what());
        return std::nullopt;
    }
}

// Checks every property of the clique tree against its definition.
void check_tree(const graph& g, const std::vector<int>& order, const CliqueTree& t, const std::string& name,
                std::optional<int> omega = std::nullopt) {
    const int n = g.n;
    const auto sized = [&](std::size_t s) { return static_cast<int>(s) == n; };
    if (!sized(t.peo.size()) || !sized(t.pos.size()) || !sized(t.parent.size()) || !sized(t.bag.size())) {
        report(false, name + " (vector sizes)",
               "peo " + std::to_string(t.peo.size()) + ", pos " + std::to_string(t.pos.size()) +
               ", parent " + std::to_string(t.parent.size()) + ", bag " + std::to_string(t.bag.size()) +
               ", expected " + std::to_string(n));
        return;
    }
    report(t.peo == order, name + " (peo stored)");
    bool pos_ok = true;
    for (int i = 0; i < n; ++i) pos_ok &= t.pos[order[i]] == i;
    report(pos_ok, name + " (pos is the inverse of order)");
    if (!pos_ok) return;
    bool parent_range_ok = true;
    for (int v = 0; v < n; ++v) parent_range_ok &= t.parent[v] >= -1 && t.parent[v] < n;
    report(parent_range_ok, name + " (parent is a vertex or -1)");
    if (!parent_range_ok) return;

    bool first_ok = true, later_ok = true, parent_ok = true, clique_ok = true, sep_ok = true;
    std::string detail;
    std::size_t max_bag = 0;
    int roots = 0;
    for (int v = 0; v < n; ++v) {
        const std::vector<int>& b = t.bag[v];
        max_bag = std::max(max_bag, b.size());
        if (b.empty() || b[0] != v) { first_ok = false; detail = "bag of " + std::to_string(v); continue; }

        // bag[v] \ {v} must equal L(v)
        std::set<int> expected, got(b.begin() + 1, b.end());
        for (int u : g.neighbors_of(v))
            if (t.pos[u] > t.pos[v]) expected.insert(u);
        if (expected != got || got.size() + 1 != b.size()) later_ok = false;

        // parent = earliest later neighbour
        int earliest = -1;
        for (int u : expected)
            if (earliest == -1 || t.pos[u] < t.pos[earliest]) earliest = u;
        if (t.parent[v] != earliest) parent_ok = false;
        if (t.parent[v] == -1) ++roots;

        // bag is a clique
        for (std::size_t i = 0; i < b.size(); ++i)
            for (std::size_t j = i + 1; j < b.size(); ++j)
                if (!adjacent(g, b[i], b[j])) clique_ok = false;

        // bag[v] and bag[parent] share exactly L(v)
        if (t.parent[v] != -1) {
            const std::vector<int>& pb = t.bag[t.parent[v]];
            std::set<int> shared;
            for (int x : b)
                if (std::find(pb.begin(), pb.end(), x) != pb.end()) shared.insert(x);
            if (shared != expected) sep_ok = false;
        }
    }
    report(first_ok, name + " (bag[v] starts with v)", detail);
    report(later_ok, name + " (bag[v] = {v} + later neighbours)");
    report(parent_ok, name + " (parent = earliest later neighbour, -1 if none)");
    report(clique_ok, name + " (every bag is a clique)");
    report(sep_ok, name + " (bag[v] and bag[parent] share exactly L(v))");
    report(roots == count_components(g), name + " (one root per connected component)",
           std::to_string(roots) + " roots, " + std::to_string(count_components(g)) + " components");

    // every edge lies in some bag
    bool edges_ok = true;
    for (int v = 0; v < n; ++v)
        for (int u : g.neighbors_of(v)) {
            const std::vector<int>& b = t.bag[t.pos[u] < t.pos[v] ? u : v];
            const int other = t.pos[u] < t.pos[v] ? v : u;
            if (std::find(b.begin(), b.end(), other) == b.end()) edges_ok = false;
        }
    report(edges_ok, name + " (every edge lies in a bag)");

    // running intersection: the nodes whose bag contains x form a connected subtree,
    // i.e. all but one of them have a parent whose bag also contains x
    bool connected_ok = true;
    std::vector<int> containing(n, 0), linked(n, 0);
    for (int v = 0; v < n; ++v)
        for (int x : t.bag[v]) {
            ++containing[x];
            const int p = t.parent[v];
            if (p != -1 && std::find(t.bag[p].begin(), t.bag[p].end(), x) != t.bag[p].end()) ++linked[x];
        }
    for (int x = 0; x < n; ++x)
        if (linked[x] != containing[x] - 1) connected_ok = false;
    report(connected_ok, name + " (bags containing a vertex form a connected subtree)");

    const int expected_width = n == 0 ? -1 : static_cast<int>(max_bag) - 1;
    report(t.width == expected_width, name + " (width = largest bag - 1)",
           "width " + std::to_string(t.width) + ", expected " + std::to_string(expected_width));
    if (omega)
        report(t.width == *omega - 1, name + " (width = omega - 1)",
               "width " + std::to_string(t.width) + ", omega " + std::to_string(*omega));
}

} // namespace

int main() {
    // --- 1. Hand-picked cases -------------------------------------------------------
    {
        // two triangles {0,1,2} and {2,3,4}, PEO 0 1 3 4 2
        const graph g = from_text("p ds 5 6\n1 2\n1 3\n2 3\n3 4\n3 5\n4 5\n");
        const std::vector<int> order = {0, 1, 3, 4, 2};
        if (const auto t = build(g, order, "two triangles")) {
            check_tree(g, order, *t, "two triangles", 3);
            if (t->parent.size() == 5)
                report(t->parent == std::vector<int>{1, 2, -1, 4, 2}, "two triangles (parents 1 2 - 4 2)");
            if (t->bag.size() == 5) {
                const auto sorted = [](std::vector<int> b) { std::sort(b.begin() + 1, b.end()); return b; };
                report(sorted(t->bag[0]) == std::vector<int>{0, 1, 2} && sorted(t->bag[1]) == std::vector<int>{1, 2} &&
                       sorted(t->bag[2]) == std::vector<int>{2} && sorted(t->bag[3]) == std::vector<int>{3, 2, 4} &&
                       sorted(t->bag[4]) == std::vector<int>{4, 2},
                       "two triangles (exact bags)");
            }
        }
    }
    {
        const graph g = from_text("p ds 0 0\n");
        if (const auto t = build(g, {}, "empty graph")) check_tree(g, {}, *t, "empty graph");
    }
    {
        const graph g = from_text("p ds 3 0\n");
        const std::vector<int> order = {2, 0, 1};
        if (const auto t = build(g, order, "isolated vertices")) check_tree(g, order, *t, "isolated vertices", 1);
    }
    {
        const graph g = from_text("p ds 5 4\n1 2\n2 3\n3 4\n4 5\n");
        const std::vector<int> order = {0, 1, 2, 3, 4};
        if (const auto t = build(g, order, "path P5")) check_tree(g, order, *t, "path P5", 2);
    }
    {
        const graph g = from_text("p ds 4 6\n1 2\n1 3\n1 4\n2 3\n2 4\n3 4\n");
        const std::vector<int> order = {3, 1, 0, 2};
        if (const auto t = build(g, order, "clique K4")) check_tree(g, order, *t, "clique K4", 4);
    }

    std::mt19937 rng(20261130);

    // --- 2a. Random chordal graphs with MCS order --------------------------------------
    for (int t = 0; t < 2000; ++t) {
        const int n = 1 + static_cast<int>(rng() % (t < 1000 ? 16 : 200));
        const graph g = from_edges(n, random_chordal(n, rng));
        const std::vector<int> order = peo_from_mcs(g);
        const std::string name = "chordal graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";
        if (const auto tree = build(g, order, name))
            check_tree(g, order, *tree, name, n <= 16 ? std::optional<int>(brute_force_omega(g)) : std::nullopt);
    }

    // --- 2b. Random interval graphs with right-endpoint order ----------------------------
    for (int t = 0; t < 1000; ++t) {
        const int n = 1 + static_cast<int>(rng() % (t < 500 ? 16 : 200));
        const std::vector<Interval> intervals = random_intervals(n, rng);
        EdgeSet edges;
        for (auto [u, v] : interval_edges(intervals)) edges.insert({std::min(u, v), std::max(u, v)});
        const graph g = from_edges(n, edges);
        const std::vector<int> order = right_endpoint_order(intervals);
        const std::string name = "interval graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";
        if (const auto tree = build(g, order, name))
            check_tree(g, order, *tree, name, n <= 16 ? std::optional<int>(brute_force_omega(g)) : std::nullopt);
    }

    std::cout << passed << "/" << (passed + failed) << " clique tree checks passed\n";
    return failed == 0 ? 0 : 1;
}
