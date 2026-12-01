// Unit tests for the independent solution checker (checker/checker.hpp, [C2]).
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-12-01.
// See AI_tests.md ([G4]).
//
// Like the checker itself, this test includes nothing from algorithms/: graphs are
// written as .gr text here and the reference check below is its own code.
// D is passed 0-indexed (as in solution.ds); the graph text is 1-indexed.
// 1. Hand-picked cases: path with a correct and a wrong D, isolated vertices (in D
//    or not), empty graph, empty D, comment / "c peo" / blank lines ignored, an
//    off-by-one shifted D rejected; the log names exactly the undominated vertices
//    (1-indexed).
// 2. Rejected inputs (std::exception, never a crash): D vertex out of range,
//    duplicate in D, empty input, only comments, edge before the header, edge
//    vertex 0 or n+1, non-numeric edge line.
// 3. 2000 random graphs (n <= 30) with random D: ok and log equal a naive
//    reference on an adjacency matrix.
// Exit code 0 if all checks pass, 1 otherwise.

#include "checker.hpp"

#include <algorithm>
#include <iostream>
#include <random>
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

std::pair<bool, std::vector<std::string>> run(const std::string& text, const std::vector<int>& d) {
    std::istringstream in(text);
    return check_dominance(in, d);
}

std::string undominated_message(int v_one_based) {
    return "vertex " + std::to_string(v_one_based) + " is not dominated";
}

// Checks result and log; expected_undominated is 1-indexed.
void expect(const std::string& name, const std::string& text, const std::vector<int>& d,
            const std::vector<int>& expected_undominated) {
    try {
        const auto [ok, log] = run(text, d);
        std::vector<std::string> expected_log;
        for (int v : expected_undominated) expected_log.push_back(undominated_message(v));
        report(ok == expected_undominated.empty(), name + " (result)",
               std::string("got ") + (ok ? "dominating" : "not dominating"));
        report(log == expected_log, name + " (log)",
               log.empty() ? "empty log" : "first entry: " + log.front());
    } catch (const std::exception& e) {
        report(false, name, std::string("exception: ") + e.what());
    }
}

// True if the checker rejects the input with a std::exception.
void expect_rejected(const std::string& name, const std::string& text, const std::vector<int>& d) {
    bool rejected = false;
    try {
        run(text, d);
    } catch (const std::exception&) {
        rejected = true;
    }
    report(rejected, name + " is rejected");
}

}  // namespace

int main() {
    const std::string path3 = "p ds 3 2\n1 2\n2 3\n";
    const std::string path5 = "p ds 5 4\n1 2\n2 3\n3 4\n4 5\n";

    // --- 1. Hand-picked cases ---------------------------------------------------------
    expect("path P3, D = {middle}", path3, {1}, {});
    expect("path P3, D = {first}", path3, {0}, {3});
    expect("path P3, D = {}", path3, {}, {1, 2, 3});
    expect("path P5, D = {2, 4}", path5, {1, 3}, {});
    // the same D shifted by one (1-indexed passed as 0-indexed): vertex 1 undominated
    expect("path P5, D shifted by one", path5, {2, 4}, {1});
    expect("isolated vertex 3 not in D", "p ds 3 1\n1 2\n", {0}, {3});
    expect("isolated vertex 3 in D", "p ds 3 1\n1 2\n", {0, 2}, {});
    expect("only isolated vertices, all in D", "p ds 3 0\n", {0, 1, 2}, {});
    expect("empty graph, empty D", "p ds 0 0\n", {}, {});
    expect("edge listed with larger endpoint first", "p ds 3 2\n2 1\n3 2\n", {1}, {});
    expect("comments, c peo line and blank lines are ignored",
           "c generated\np ds 3 2\nc peo 1 2 3\n\n1 2\n\nc meta family=path\n2 3\n", {1}, {});

    // --- 2. Rejected inputs -------------------------------------------------------------
    expect_rejected("D vertex -1", path3, {-1});
    expect_rejected("D vertex n (one past the end, 0-indexed)", path3, {3});
    expect_rejected("duplicate vertex in D", path3, {1, 1});
    expect_rejected("empty input", "", {});
    expect_rejected("only comments", "c nothing here\n", {});
    expect_rejected("edge before the header", "1 2\np ds 3 1\n", {0});
    expect_rejected("edge with vertex 0", "p ds 3 1\n0 2\n", {0});
    expect_rejected("edge with vertex n + 1", "p ds 3 1\n1 4\n", {0});
    expect_rejected("non-numeric edge line", "p ds 3 1\nx y\n", {0});

    // --- 3. Random graphs against a naive reference -----------------------------------------
    std::mt19937 rng(20261201);
    for (int t = 0; t < 2000; ++t) {
        const int n = static_cast<int>(rng() % 31);  // 0..30
        const int sparsity = 1 + static_cast<int>(rng() % 8);
        std::vector<std::vector<bool>> adj(n, std::vector<bool>(n, false));
        std::vector<std::pair<int, int>> edges;
        for (int u = 0; u < n; ++u)
            for (int v = u + 1; v < n; ++v)
                if (rng() % sparsity == 0) {
                    adj[u][v] = adj[v][u] = true;
                    edges.push_back(rng() % 2 ? std::make_pair(u, v) : std::make_pair(v, u));
                }
        std::shuffle(edges.begin(), edges.end(), rng);
        std::ostringstream text;
        text << "p ds " << n << " " << edges.size() << "\n";
        for (auto [u, v] : edges) text << u + 1 << " " << v + 1 << "\n";

        std::vector<int> d;
        const int keep = 1 + static_cast<int>(rng() % 4);  // keep each vertex with prob 1/keep
        for (int v = 0; v < n; ++v)
            if (rng() % keep == 0) d.push_back(v);
        std::shuffle(d.begin(), d.end(), rng);

        std::vector<int> undominated;
        for (int v = 0; v < n; ++v) {
            bool covered = std::find(d.begin(), d.end(), v) != d.end();
            for (int u : d) covered = covered || adj[u][v];
            if (!covered) undominated.push_back(v + 1);
        }
        expect("random graph #" + std::to_string(t) + " (n=" + std::to_string(n) + ")", text.str(), d, undominated);
    }

    std::cout << passed << "/" << (passed + failed) << " checker checks passed\n";
    return failed == 0 ? 0 : 1;
}
