// Tests for the instance generators (generators/chordal_gen.hpp after Seker et al.
// 2022, generators/interval_gen.hpp after Scheinerman 1990).
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-12-05.
// See AI_tests.md ([G4]).
//
// The references here are own code (naive PEO check, brute-force clique, pairwise
// interval overlap), so a bug in peo_utils or interval_edges cannot hide a
// generator bug.
// chordal:
// 1. Host tree: n - 1 edges, connected, simple.
// 2. GrowingSubtree: n subtrees, each of size 1..k, without repeated nodes, and
//    connected in the host tree; k = 0 and k > n are rejected.
// 3. chordal_gen equals the intersection graph of the subtrees built from the same
//    seed (host tree, then subtrees, as in chordal_gen).
// 4. Small graphs (n <= 16): graph simple and symmetric, returned order is a
//    permutation and a PEO (naive check), class recorded as chordal, recorded
//    omega (graph.file_omega) equals the brute-force largest clique, same seed
//    gives the same graph.
// 5. Larger graphs (n up to 1500): returned order is a PEO, recorded omega equals
//    the largest "vertex + later neighbours" set of that order.
// interval:
// 6. Every interval lies in [0, 1e8] with l <= r and length at most 2r (scaled),
//    lengths vary (not unit intervals), the edges equal a pairwise overlap check,
//    class recorded as interval, recorded omega equals brute force (n <= 16) or the
//    right-endpoint PEO, same seed gives the same intervals; r = 0 gives points.
// Exit code 0 if all checks pass, 1 otherwise.

#include "../generators/chordal_gen.hpp"
#include "../generators/interval_gen.hpp"

#include <algorithm>
#include <iostream>
#include <optional>
#include <queue>
#include <random>
#include <set>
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

template <typename F>
bool throws(F f) {
    try {
        f();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

constexpr int SCALE = 100000000;  // interval_gen maps [0, 1] to [0, 1e8]

bool adjacent(const graph& g, int u, int v) {
    const auto nb = g.neighbors_of(u);
    return std::ranges::binary_search(nb, v);
}

// Empty if the graph is simple (sorted lists, no loops, no duplicates, symmetric,
// m matches), otherwise the reason.
std::string simple_graph_problem(const graph& g) {
    long long half_edges = 0;
    for (int u = 0; u < g.n; ++u) {
        const auto nb = g.neighbors_of(u);
        half_edges += static_cast<long long>(nb.size());
        for (std::size_t i = 0; i < nb.size(); ++i) {
            const int v = nb[i];
            if (v < 0 || v >= g.n) return "neighbour out of range at " + std::to_string(u);
            if (v == u) return "self-loop at " + std::to_string(u);
            if (i > 0 && nb[i - 1] >= v) return "neighbour list not strictly sorted at " + std::to_string(u);
            // arguments swapped on purpose: the reverse edge must exist too
            if (!adjacent(g, v, u)) return "edge " + std::to_string(u) + "-" + std::to_string(v) + " not symmetric";
        }
    }
    if (half_edges != 2 * g.m) return "m = " + std::to_string(g.m) + " but " + std::to_string(half_edges) + " half-edges";
    return "";
}

bool connected(const graph& g) {
    if (g.n == 0) return true;
    std::vector<bool> seen(g.n, false);
    std::queue<int> q;
    q.push(0);
    seen[0] = true;
    int count = 1;
    while (!q.empty()) {
        const int u = q.front();
        q.pop();
        for (int v : g.neighbors_of(u))
            if (!seen[v]) { seen[v] = true; ++count; q.push(v); }
    }
    return count == g.n;
}

// Nodes of `nodes` (distinct) induce a connected subgraph of the tree.
bool connected_in_tree(const graph& tree, const std::vector<int>& nodes) {
    std::vector<bool> in(tree.n, false), seen(tree.n, false);
    for (int x : nodes) in[x] = true;
    std::queue<int> q;
    q.push(nodes[0]);
    seen[nodes[0]] = true;
    std::size_t count = 1;
    while (!q.empty()) {
        const int u = q.front();
        q.pop();
        for (int v : tree.neighbors_of(u))
            if (in[v] && !seen[v]) { seen[v] = true; ++count; q.push(v); }
    }
    return count == nodes.size();
}

// Empty if order is a permutation of 0..n-1 and every vertex's later neighbours
// form a clique (naive check), otherwise the reason.
std::string peo_problem(const graph& g, const std::vector<int>& order) {
    if (static_cast<int>(order.size()) != g.n) return "order has wrong length";
    std::vector<int> pos(g.n, -1);
    for (int i = 0; i < g.n; ++i) {
        if (order[i] < 0 || order[i] >= g.n || pos[order[i]] != -1) return "order is not a permutation";
        pos[order[i]] = i;
    }
    for (int v = 0; v < g.n; ++v) {
        std::vector<int> later;
        for (int u : g.neighbors_of(v))
            if (pos[u] > pos[v]) later.push_back(u);
        for (std::size_t a = 0; a < later.size(); ++a)
            for (std::size_t b = a + 1; b < later.size(); ++b)
                if (!adjacent(g, later[a], later[b]))
                    return "later neighbours of " + std::to_string(v) + " are not a clique";
    }
    return "";
}

// Largest clique by trying all subsets (n <= 16).
int brute_force_omega(const graph& g) {
    int best = 0;
    for (int mask = 1; mask < (1 << g.n); ++mask) {
        const int size = __builtin_popcount(mask);
        if (size <= best) continue;
        bool clique = true;
        for (int u = 0; u < g.n && clique; ++u)
            if (mask >> u & 1)
                for (int v = u + 1; v < g.n && clique; ++v)
                    if ((mask >> v & 1) && !adjacent(g, u, v)) clique = false;
        if (clique) best = size;
    }
    return best;
}

// Largest {v} + later neighbours over the given PEO (= omega for a valid PEO).
int omega_from_peo(const graph& g, const std::vector<int>& order) {
    std::vector<int> pos(g.n);
    for (int i = 0; i < g.n; ++i) pos[order[i]] = i;
    int best = 0;
    for (int v = 0; v < g.n; ++v) {
        int size = 1;
        for (int u : g.neighbors_of(v))
            if (pos[u] > pos[v]) ++size;
        best = std::max(best, size);
    }
    return best;
}

using ChordalResult = decltype(chordal_gen(1, 1, 1));

// Runs chordal_gen; an exception is reported as a failure instead of ending the test.
std::optional<ChordalResult> run_chordal(int n, int k, std::uint64_t seed, const std::string& name) {
    try {
        return chordal_gen(n, k, seed);
    } catch (const std::exception& e) {
        report(false, name, std::string("exception: ") + e.what());
        return std::nullopt;
    }
}

} // namespace

int main() {
    // --- 1. Host tree --------------------------------------------------------------------
    for (int n = 1; n <= 200; n += 7) {
        std::mt19937_64 rng(n);
        const graph tree = generateTree(n, rng);
        const std::string name = "host tree n=" + std::to_string(n);
        report(tree.n == n && tree.m == n - 1, name + " (n vertices, n-1 edges)",
               "n " + std::to_string(tree.n) + ", m " + std::to_string(tree.m));
        report(connected(tree), name + " (connected)");
        const std::string problem = simple_graph_problem(tree);
        report(problem.empty(), name + " (simple)", problem);
    }

    // --- 2. GrowingSubtree --------------------------------------------------------------------
    for (int t = 0; t < 300; ++t) {
        const int n = 1 + t % 60;
        const int k = 1 + (t * 13) % n;
        std::mt19937_64 rng(t);
        const graph tree = generateTree(n, rng);
        const auto subtrees = GrowingSubtree(tree, k, rng);
        const std::string name = "subtrees #" + std::to_string(t) + " (n=" + std::to_string(n) + ", k=" + std::to_string(k) + ")";
        report(static_cast<int>(subtrees.size()) == n, name + " (n subtrees)");
        bool sizes_ok = true, distinct_ok = true, connected_ok = true;
        for (const auto& s : subtrees) {
            if (s.empty() || static_cast<int>(s.size()) > k) { sizes_ok = false; continue; }
            std::vector<int> sorted = s;
            std::ranges::sort(sorted);
            if (std::ranges::adjacent_find(sorted) != sorted.end()) distinct_ok = false;
            else if (!connected_in_tree(tree, s)) connected_ok = false;
        }
        report(sizes_ok, name + " (sizes in 1..k)");
        report(distinct_ok, name + " (no node twice)");
        report(connected_ok, name + " (each subtree connected in the host tree)");
    }
    {
        std::mt19937_64 rng(1);  // fixed seed on purpose: the test must be reproducible
        const graph tree = generateTree(5, rng);
        report(throws([&] { GrowingSubtree(tree, 0, rng); }), "k = 0 is rejected");
        report(throws([&] { GrowingSubtree(tree, 6, rng); }), "k > n is rejected");
    }

    // --- 3. chordal_gen is the intersection graph of the subtrees ------------------------------
    for (int t = 0; t < 200; ++t) {
        const int n = 1 + t % 40;
        const int k = 1 + (t * 7) % n;
        std::mt19937_64 rng(t);
        const graph tree = generateTree(n, rng);
        auto subtrees = GrowingSubtree(tree, k, rng);
        const std::string name3 = "chordal #" + std::to_string(t) + " (n=" + std::to_string(n) + ", k=" + std::to_string(k) + ")";
        const auto result = run_chordal(n, k, t, name3);
        if (!result) continue;
        const graph& g = result->first;
        bool same = g.n == n;
        for (int i = 0; i < n && same; ++i)
            for (int j = i + 1; j < n && same; ++j) {
                bool share = false;
                for (int x : subtrees[i])
                    if (std::ranges::find(subtrees[j], x) != subtrees[j].end()) share = true;
                if (share != adjacent(g, i, j)) same = false;
            }
        report(same, name3 + " equals the intersection graph of its subtrees");
    }

    // --- 4. Small chordal graphs: PEO, omega, reproducibility ------------------------------------
    for (int t = 0; t < 500; ++t) {
        const int n = 1 + t % 16;
        const int k = 1 + (t * 5) % n;
        const std::string name = "small chordal #" + std::to_string(t) + " (n=" + std::to_string(n) + ", k=" + std::to_string(k) + ")";
        const auto result = run_chordal(n, k, 1000 + t, name);
        if (!result) continue;
        const graph& g = result->first;
        const std::vector<int>& peo = result->second;
        report(g.file_class == std::optional<std::string>("chordal"), name + " (class recorded as chordal)");
        report(g.file_omega.has_value(), name + " (omega recorded)");
        const int omega = g.file_omega.value_or(-1);
        const std::string simple = simple_graph_problem(g);
        report(simple.empty(), name + " (simple graph)", simple);
        const std::string peo_bad = peo_problem(g, peo);
        report(peo_bad.empty(), name + " (returned order is a PEO)", peo_bad);
        const int expected = brute_force_omega(g);
        report(omega == expected, name + " (omega)", "returned " + std::to_string(omega) + ", brute force " + std::to_string(expected));
        if (const auto again = run_chordal(n, k, 1000 + t, name + " (second run)"))
            report(again->first.offsets == g.offsets && again->first.neighbors == g.neighbors && again->second == peo,
                   name + " (same seed, same output)");
    }

    // --- 5. Larger chordal graphs ---------------------------------------------------------------
    for (const auto [n, k] : std::vector<std::pair<int, int>>{{300, 1}, {300, 5}, {800, 3}, {1500, 2}, {1500, 10}}) {
        const std::string name = "chordal n=" + std::to_string(n) + ", k=" + std::to_string(k);
        const auto result = run_chordal(n, k, n + k, name);
        if (!result) continue;
        const graph& g = result->first;
        const std::vector<int>& peo = result->second;
        const std::string simple = simple_graph_problem(g);
        report(simple.empty(), name + " (simple graph)", simple);
        const std::string peo_bad = peo_problem(g, peo);
        report(peo_bad.empty(), name + " (returned order is a PEO)", peo_bad);
        if (peo_bad.empty())
            report(g.file_omega == omega_from_peo(g, peo), name + " (recorded omega matches the PEO)");
    }

    // --- 6. Interval generator -------------------------------------------------------------------
    for (int t = 0; t < 300; ++t) {
        const int n = 1 + (t * 11) % 400;
        const double r = 0.0005 * (1 + t % 60);  // 0.0005 .. 0.03
        const auto [g, intervals] = interval_gen(n, r, t);
        const std::string name = "interval #" + std::to_string(t) + " (n=" + std::to_string(n) + ", r=" + std::to_string(r) + ")";

        bool bounds_ok = static_cast<int>(intervals.size()) == n, length_ok = true;
        std::set<int> lengths;
        for (const Interval& iv : intervals) {
            if (iv.l < 0 || iv.r > SCALE || iv.l > iv.r) bounds_ok = false;
            if (iv.r - iv.l > 2.0 * r * SCALE + 2) length_ok = false;  // +2: rounding of both ends
            lengths.insert(iv.r - iv.l);
        }
        report(bounds_ok, name + " (n intervals inside [0, 1e8], l <= r)");
        report(length_ok, name + " (length at most 2r)");
        if (n >= 50) report(lengths.size() >= 10, name + " (lengths vary)", std::to_string(lengths.size()) + " distinct lengths");

        const std::string simple = simple_graph_problem(g);
        report(simple.empty(), name + " (simple graph)", simple);
        bool edges_ok = g.n == n;
        for (int u = 0; u < n && edges_ok; ++u)
            for (int v = u + 1; v < n && edges_ok; ++v) {
                const bool overlap = intervals[u].l <= intervals[v].r && intervals[v].l <= intervals[u].r;
                if (overlap != adjacent(g, u, v)) edges_ok = false;
            }
        report(edges_ok, name + " (edges equal pairwise overlap)");
        report(g.file_class == std::optional<std::string>("interval"), name + " (class recorded as interval)");
        if (n <= 16)
            report(g.file_omega == brute_force_omega(g), name + " (recorded omega equals brute force)");
        else
            report(g.file_omega == omega_from_peo(g, right_endpoint_order(intervals)),
                   name + " (recorded omega matches the right-endpoint PEO)");

        const auto [g2, intervals2] = interval_gen(n, r, t);
        bool same = intervals2.size() == intervals.size();
        for (std::size_t i = 0; i < intervals.size() && same; ++i)
            same = intervals[i].l == intervals2[i].l && intervals[i].r == intervals2[i].r;
        report(same, name + " (same seed, same intervals)");
    }
    {
        const auto [g, intervals] = interval_gen(200, 0.0, 7);
        bool points = true;
        for (const Interval& iv : intervals) points = points && iv.l == iv.r;
        report(points, "r = 0 gives point intervals");
    }

    std::cout << passed << "/" << (passed + failed) << " generator checks passed\n";
    return failed == 0 ? 0 : 1;
}
