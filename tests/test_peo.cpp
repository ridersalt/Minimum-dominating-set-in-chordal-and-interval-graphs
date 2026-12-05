// Unit tests for the PEO code (algorithms/common/peo.hpp):
// peo_from_mcs (maximum cardinality search), is_peo and right_endpoint_order.
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-11-29.
// See AI_USAGE.md ([G4]).
//
// 1. is_peo on hand-picked orders (valid, invalid, not a permutation).
// 2. MCS on small chordal graphs: result is a permutation and a PEO.
// 3. MCS on non-chordal graphs (cycles C4..C30, C4 with extra vertices): is_peo rejects it.
// 4. Random chordal graphs (built so that the reversed construction order is a PEO):
//    MCS gives a PEO, and is_peo agrees with a naive definition-based check on the
//    MCS order, the construction order and random orders.
// 5. Random arbitrary graphs: is_peo agrees with the naive check.
// 6. Random interval instances: right_endpoint_order is a PEO.
// Exit code 0 if all checks pass, 1 otherwise.

#include "parser.hpp"
#include "../algorithms/solvers/peo/peo_utils.hpp"

#include <algorithm>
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

void add_edge(EdgeSet& edges, int u, int v) {
    edges.insert({std::min(u, v), std::max(u, v)});
}

std::string to_string(const std::vector<int>& v) {
    std::string s = "[";
    for (std::size_t i = 0; i < v.size(); ++i) s += (i ? " " : "") + std::to_string(v[i]);
    return s + "]";
}

bool is_permutation_of_vertices(const std::vector<int>& order, int n) {
    if (static_cast<int>(order.size()) != n) return false;
    std::vector<bool> seen(n, false);
    for (int v : order) {
        if (v < 0 || v >= n || seen[v]) return false;
        seen[v] = true;
    }
    return true;
}

// Straight from the definition: for every vertex, its later neighbours form a clique.
bool naive_is_peo(const graph& g, const std::vector<int>& order) {
    std::vector<int> position(g.n);
    for (int i = 0; i < g.n; ++i) position[order[i]] = i;
    auto adjacent = [&](int a, int b) {
        const auto nb = g.neighbors_of(a);
        return std::binary_search(nb.begin(), nb.end(), b);
    };
    for (int v = 0; v < g.n; ++v) {
        std::vector<int> later;
        for (int u : g.neighbors_of(v))
            if (position[u] > position[v]) later.push_back(u);
        for (std::size_t i = 0; i < later.size(); ++i)
            for (std::size_t j = i + 1; j < later.size(); ++j)
                if (!adjacent(later[i], later[j])) return false;
    }
    return true;
}

// MCS result must be a permutation and a PEO.
void mcs_on_chordal(const std::string& name, const graph& g) {
    const std::vector<int> order = peo_from_mcs(g);
    report(is_permutation_of_vertices(order, g.n), name + " (MCS returns a permutation)", to_string(order));
    report(is_peo(g, order), name + " (MCS order is a PEO)", to_string(order));
}

// Random chordal graph: every new vertex v is joined to {u} plus a random subset of
// the clique u was joined to. That set is a clique, so the earlier neighbours of v
// form a clique, i.e. the reversed construction order (n-1, ..., 0) is a PEO.
// Some vertices stay unattached, which gives several components.
EdgeSet random_chordal(int n, std::mt19937& rng) {
    std::vector<std::vector<int>> attached_to(n);
    EdgeSet edges;
    for (int v = 1; v < n; ++v) {
        if (rng() % 8 == 0) continue;
        const int u = static_cast<int>(rng() % v);
        std::vector<int> clique = {u};
        for (int w : attached_to[u])
            if (rng() % 2) clique.push_back(w);
        for (int w : clique) add_edge(edges, v, w);
        attached_to[v] = clique;
    }
    return edges;
}

std::vector<int> random_order(int n, std::mt19937& rng) {
    std::vector<int> order(n);
    for (int i = 0; i < n; ++i) order[i] = i;
    // shuffle by hand (std::shuffle's result differs between standard libraries)
    for (int i = n; i > 1; --i) std::swap(order[i - 1], order[rng() % i]);
    return order;
}

} // namespace

int main() {
    // --- 1. is_peo on hand-picked orders ----------------------------------------
    {
        // star with centre 0 and leaves 1, 2, 3
        const graph star = from_text("p ds 4 3\n1 2\n1 3\n1 4\n");
        report(is_peo(star, {1, 2, 3, 0}), "star, leaves first is a PEO");
        report(!is_peo(star, {0, 1, 2, 3}), "star, centre first is not a PEO");

        // path 0-1-2
        const graph path = from_text("p ds 3 2\n1 2\n2 3\n");
        report(is_peo(path, {0, 2, 1}), "path, ends first is a PEO");
        report(!is_peo(path, {1, 0, 2}), "path, middle first is not a PEO");

        // not a permutation
        report(!is_peo(path, {0, 1}), "order too short is rejected");
        report(!is_peo(path, {0, 1, 2, 0}), "order too long is rejected");
        report(!is_peo(path, {0, 0, 2}), "duplicate vertex is rejected");
        report(!is_peo(path, {0, 1, 3}), "vertex out of range is rejected");
        report(!is_peo(path, {1, 2, 3}), "1-indexed order is rejected");

        // empty graph
        const graph empty = from_text("p ds 0 0\n");
        report(is_peo(empty, {}), "empty graph, empty order is a PEO");
    }

    // --- 2. MCS on small chordal graphs -------------------------------------------
    mcs_on_chordal("empty graph", from_text("p ds 0 0\n"));
    mcs_on_chordal("single vertex", from_text("p ds 1 0\n"));
    mcs_on_chordal("isolated vertices", from_text("p ds 4 0\n"));
    mcs_on_chordal("path P5", from_text("p ds 5 4\n1 2\n2 3\n3 4\n4 5\n"));
    mcs_on_chordal("star K1,3", from_text("p ds 4 3\n1 2\n1 3\n1 4\n"));
    mcs_on_chordal("triangle", from_text("p ds 3 3\n1 2\n1 3\n2 3\n"));
    mcs_on_chordal("K4", from_text("p ds 4 6\n1 2\n1 3\n1 4\n2 3\n2 4\n3 4\n"));
    mcs_on_chordal("two triangles sharing an edge + pendant",
                   from_text("p ds 5 6\n1 2\n1 3\n2 3\n2 4\n3 4\n4 5\n"));
    mcs_on_chordal("3-sun", from_text("p ds 6 9\n1 2\n1 3\n2 3\n4 1\n4 2\n5 2\n5 3\n6 1\n6 3\n"));
    mcs_on_chordal("two components (triangle + edge)",
                   from_text("p ds 5 4\n1 2\n1 3\n2 3\n4 5\n"));

    // --- 3. MCS on non-chordal graphs ---------------------------------------------
    for (int k = 4; k <= 30; ++k) {
        EdgeSet cycle;
        for (int i = 0; i < k; ++i) add_edge(cycle, i, (i + 1) % k);
        const graph g = from_edges(k, cycle);
        report(!is_peo(g, peo_from_mcs(g)), "C" + std::to_string(k) + " is rejected");
    }
    {
        // C4 (0-1-2-3) plus a triangle hanging off vertex 0 and an isolated vertex
        const graph g = from_text("p ds 7 7\n1 2\n2 3\n3 4\n4 1\n1 5\n1 6\n5 6\n");
        report(!is_peo(g, peo_from_mcs(g)), "C4 inside a larger graph is rejected");
    }

    // --- 4. Random chordal graphs --------------------------------------------------
    // Raw mt19937 output (no std::*_distribution) so the cases are identical on
    // every compiler and standard library.
    std::mt19937 rng(20261129);
    for (int t = 0; t < 2000; ++t) {
        const int n = 1 + static_cast<int>(rng() % 60);
        const graph g = from_edges(n, random_chordal(n, rng));
        const std::string name = "random chordal graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";

        const std::vector<int> mcs = peo_from_mcs(g);
        report(is_permutation_of_vertices(mcs, n), name + " (MCS returns a permutation)");
        report(is_peo(g, mcs), name + " (MCS order is a PEO)");
        report(naive_is_peo(g, mcs), name + " (MCS order is a PEO, naive check)");

        std::vector<int> construction(n);
        for (int i = 0; i < n; ++i) construction[i] = n - 1 - i;
        report(is_peo(g, construction), name + " (reversed construction order is a PEO)");

        const std::vector<int> shuffled = random_order(n, rng);
        report(is_peo(g, shuffled) == naive_is_peo(g, shuffled), name + " (is_peo == naive on random order)");
    }

    // --- 5. Random arbitrary graphs ------------------------------------------------
    for (int t = 0; t < 2000; ++t) {
        const int n = 1 + static_cast<int>(rng() % 30);
        const int density = static_cast<int>(rng() % 1000);
        EdgeSet edges;
        for (int u = 0; u < n; ++u)
            for (int v = u + 1; v < n; ++v)
                if (static_cast<int>(rng() % 1000) < density) add_edge(edges, u, v);
        const graph g = from_edges(n, edges);
        const std::string name = "random graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";

        const std::vector<int> mcs = peo_from_mcs(g);
        report(is_permutation_of_vertices(mcs, n), name + " (MCS returns a permutation)");
        report(is_peo(g, mcs) == naive_is_peo(g, mcs), name + " (is_peo == naive on MCS order)");
        const std::vector<int> shuffled = random_order(n, rng);
        report(is_peo(g, shuffled) == naive_is_peo(g, shuffled), name + " (is_peo == naive on random order)");
    }

    // --- 6. Random interval instances: right-endpoint order --------------------------
    for (int t = 0; t < 1000; ++t) {
        const int n = 1 + static_cast<int>(rng() % 40);
        std::vector<Interval> intervals(n);
        for (Interval& iv : intervals) {
            const int a = static_cast<int>(rng() % 60);
            const int b = static_cast<int>(rng() % 60);
            iv = {std::min(a, b), std::max(a, b)};
        }
        EdgeSet edges;
        for (auto [u, v] : interval_edges(intervals)) add_edge(edges, u, v);
        const graph g = from_edges(n, edges);
        const std::vector<int> order = right_endpoint_order(intervals);
        const std::string name = "random interval instance #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";
        report(is_permutation_of_vertices(order, n), name + " (right_endpoint_order is a permutation)");
        report(is_peo(g, order), name + " (right-endpoint order is a PEO)");
    }

    std::cout << passed << "/" << (passed + failed) << " PEO checks passed\n";
    return failed == 0 ? 0 : 1;
}
