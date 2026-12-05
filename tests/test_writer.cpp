// Unit tests for the .gr writer (algorithms/common/writer.hpp) and the
// interval -> graph conversion (interval_edges in algorithms/common/utils.hpp).
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-11-29.
// See AI_USAGE.md ([G4]).
//
// 1. Exact output for a small interval instance (header, 1-indexed edges,
//    "c interval" lines).
// 2. Round trip write_gr -> parse_gr on edge cases and random graphs: the parsed
//    graph has exactly the edges that were written.
// 3. Random interval instances: the edges are exactly the overlapping pairs, the
//    file parses, and the order by right endpoint is a perfect elimination ordering.
// 4. Errors: interval count != n.
// Not tested yet: "c meta" lines (writer TODO).
// Exit code 0 if all checks pass, 1 otherwise.

#include "parser.hpp"
#include "writer.hpp"

#include <algorithm>
#include <iostream>
#include <numeric>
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

// Edges of a parsed graph as a set of (smaller, larger) pairs.
EdgeSet edges_of(const graph& g) {
    EdgeSet result;
    for (int u = 0; u < g.n; ++u)
        for (int v : g.neighbors_of(u))
            if (u < v) result.insert({u, v});
    return result;
}

// The same edges, independent of the order of the endpoints.
EdgeSet normalised(const std::vector<std::pair<int, int>>& edges) {
    EdgeSet result;
    for (auto [u, v] : edges) result.insert({std::min(u, v), std::max(u, v)});
    return result;
}

// Writes the graph, parses it back and compares n, m and the edge set.
void round_trip(const std::string& name, int n, const std::vector<std::pair<int, int>>& edges) {
    std::ostringstream text;
    try {
        write_gr(text, n, edges, {});
        std::istringstream in(text.str());
        const graph g = parse_gr(in).first;
        report(g.n == n, name + " (n)", "n = " + std::to_string(g.n) + ", expected " + std::to_string(n));
        report(g.m == static_cast<long long>(edges.size()), name + " (m)");
        report(edges_of(g) == normalised(edges), name + " (edges)");
    } catch (const std::exception& e) {
        report(false, name, std::string("exception: ") + e.what() + "\n--- written text:\n" + text.str());
    }
}

// True if for every vertex, its neighbours that come later in `order` form a clique.
// Deliberately naive (straight from the definition), independent of is_peo in utils.hpp.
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

} // namespace

int main() {
    // --- 1. Exact output for a small interval instance ------------------------
    {
        const std::vector<Interval> intervals = {{0, 2}, {1, 5}, {3, 6}, {6, 9}, {8, 10}};
        std::ostringstream text;
        write_interval_gr(text, intervals, {});
        const std::string expected =
            "p ds 5 4\n"
            "1 2\n"
            "2 3\n"
            "3 4\n"
            "4 5\n"
            "c interval 1 0 2\n"
            "c interval 2 1 5\n"
            "c interval 3 3 6\n"
            "c interval 4 6 9\n"
            "c interval 5 8 10\n";
        report(text.str() == expected, "interval instance A-E (exact text)",
               "got:\n" + text.str() + "expected:\n" + expected);
    }

    // --- 2. Round trips --------------------------------------------------------
    round_trip("empty graph", 0, {});
    round_trip("isolated vertices only", 4, {});
    round_trip("single edge", 2, {{0, 1}});
    round_trip("edges given as (larger, smaller)", 4, {{1, 0}, {3, 2}, {2, 1}});
    round_trip("isolated vertex at the end", 5, {{0, 1}, {1, 2}, {2, 3}});
    round_trip("star, unsorted", 5, {{0, 3}, {0, 1}, {0, 4}, {0, 2}});

    // Raw mt19937 output (no std::*_distribution) so the cases are identical on
    // every compiler and standard library.
    std::mt19937 rng(20261129);
    for (int t = 0; t < 1000; ++t) {
        const int n = static_cast<int>(rng() % 50);
        const int density = static_cast<int>(rng() % 1000);
        std::vector<std::pair<int, int>> edges;
        for (int u = 0; u < n; ++u)
            for (int v = u + 1; v < n; ++v)
                if (static_cast<int>(rng() % 1000) < density) {
                    if (rng() % 2) edges.push_back({u, v});
                    else           edges.push_back({v, u});
                }
        // shuffle by hand (std::shuffle's result differs between standard libraries)
        for (std::size_t i = edges.size(); i > 1; --i) std::swap(edges[i - 1], edges[rng() % i]);
        round_trip("random graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")", n, edges);
    }

    // --- 3. Random interval instances ------------------------------------------
    for (int t = 0; t < 1000; ++t) {
        const int n = 1 + static_cast<int>(rng() % 40);
        std::vector<Interval> intervals(n);
        for (Interval& iv : intervals) {
            const int a = static_cast<int>(rng() % 60);
            const int b = static_cast<int>(rng() % 60);
            iv = {std::min(a, b), std::max(a, b)};
        }
        const std::string name = "random interval instance #" + std::to_string(t) + " (n=" + std::to_string(n) + ")";

        // edges are exactly the overlapping pairs (closed intervals, touching counts)
        EdgeSet expected;
        for (int u = 0; u < n; ++u)
            for (int v = u + 1; v < n; ++v)
                if (std::max(intervals[u].l, intervals[v].l) <= std::min(intervals[u].r, intervals[v].r))
                    expected.insert({u, v});
        report(normalised(interval_edges(intervals)) == expected, name + " (interval_edges)");

        try {
            std::ostringstream text;
            write_interval_gr(text, intervals, {});
            std::istringstream in(text.str());
            const graph g = parse_gr(in).first;
            report(edges_of(g) == expected, name + " (edges after round trip)");

            std::vector<int> order(n);
            std::iota(order.begin(), order.end(), 0);
            std::stable_sort(order.begin(), order.end(),
                             [&](int a, int b) { return intervals[a].r < intervals[b].r; });
            report(naive_is_peo(g, order), name + " (right-endpoint order is a PEO)");
        } catch (const std::exception& e) {
            report(false, name, std::string("exception: ") + e.what());
        }
    }

    // --- 4. Errors ---------------------------------------------------------------
    {
        const std::vector<Interval> intervals = {{0, 1}, {2, 3}, {4, 5}};
        std::ostringstream text;
        bool threw = false;
        try {
            write_gr(text, 4, {}, {}, &intervals);
        } catch (const std::runtime_error&) {
            threw = true;
        }
        report(threw, "interval count != n is rejected");
    }

    std::cout << passed << "/" << (passed + failed) << " writer checks passed\n";
    return failed == 0 ? 0 : 1;
}
