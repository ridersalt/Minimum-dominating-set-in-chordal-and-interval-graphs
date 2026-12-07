// Tests for the instance generator program apps/generate.cpp ([D1], [D2], [D4]).
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-12-07.
// See AI_tests.md ([G4]).
//
// The test runs the built generate executable (path from CMake) and reads its
// output back, so it covers the program as the runner will use it.
// For chordal (n, k) with k <= n and interval (n, r) parameter sets, several seeds
// each (one seed above 2^32):
// 1. exit code 0; stdout is one CSV row with 9 fields: file name, class, generator,
//    n, m, k or r, seed, omega, git commit (non-empty).
// 2. The file reads back with the parser: class, source (chordal_gen / interval_gen),
//    n, k or r, seed and omega equal the arguments and the row; m equals the row.
// 3. Every metadata line (git_commit, source, class, omega, seed, n, k/r) appears
//    exactly once; "c peo" exactly once for chordal files, never for interval files.
// 4. chordal: "c peo" is a permutation of 1..n and a PEO (own check: later
//    neighbours of each vertex pairwise adjacent); omega equals 1 + the largest
//    later-neighbour set of that order.
// 5. interval: the interval model is complete; the edges equal a pairwise overlap
//    check of the stored intervals (n <= 300); omega equals the largest number of
//    intervals sharing a point (sweep over the endpoints).
// 6. The file holds exactly what the generator functions return for the same
//    arguments (edges, PEO, intervals).
// 7. Same arguments give a byte-identical file; --print-graph writes the same bytes;
//    another seed gives another graph.
// 8. Invalid arguments (r outside [0, 1], n = 0, k = 0, k > n, neither or both of --path
//    and --print-graph, unknown generator or option, missing value, too few
//    arguments) exit with a non-zero code and create no file.
// Not covered: trailing characters in numbers ("12abc"), r = 0 (open decision).
// Exit code 0 if all checks pass, 1 otherwise.

#include "parser.hpp"
#include "../generators/chordal_gen.hpp"
#include "../generators/interval_gen.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#ifndef GENERATE_EXE
#error "GENERATE_EXE must point to the generate executable (set in CMakeLists.txt)"
#endif
#ifndef OUT_DIR
#error "OUT_DIR must point to a scratch directory (set in CMakeLists.txt)"
#endif

namespace {

namespace fs = std::filesystem;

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

std::string quote(const fs::path& p) { return "\"" + p.string() + "\""; }

// Runs generate with the given arguments, stdout to out_file, stderr to a log.
// Returns the exit code (0 = success).
int run_generate(const std::string& args, const fs::path& out_file) {
    std::string cmd = quote(GENERATE_EXE) + " " + args + " > " + quote(out_file) + " 2> " +
                      quote(fs::path(OUT_DIR) / "stderr.txt");
#ifdef _WIN32
    cmd = "\"" + cmd + "\""; // cmd.exe strips one pair of outer quotes
#endif
    return std::system(cmd.c_str());
}

std::string read_bytes(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::vector<std::string> read_lines(const fs::path& p) {
    std::ifstream in(p);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    return lines;
}

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::string field;
    std::istringstream in(s);
    while (std::getline(in, field, sep)) out.push_back(field);
    if (!s.empty() && s.back() == sep) out.emplace_back();
    return out;
}

// Comment lines "c key ...": key -> list of the rest of the line (one entry per line).
std::map<std::string, std::vector<std::string>> comment_lines(const std::vector<std::string>& lines) {
    std::map<std::string, std::vector<std::string>> out;
    for (const std::string& line : lines) {
        if (line.rfind("c ", 0) != 0) continue;
        std::istringstream in(line.substr(2));
        std::string key, rest;
        in >> key;
        std::getline(in >> std::ws, rest);
        out[key].push_back(rest);
    }
    return out;
}

std::set<std::pair<int, int>> edge_set(const graph& g) {
    std::set<std::pair<int, int>> e;
    for (int u = 0; u < g.n; ++u)
        for (const int v : g.neighbors_of(u))
            if (u < v) e.insert({u, v});
    return e;
}

struct Case {
    std::string generator; // "chordal" or "interval"
    int n;
    int k;                 // chordal
    double r;              // interval
    std::uint64_t seed;
};

std::string param_string(const Case& c) {
    return c.generator == "chordal" ? std::to_string(c.k) : std::format("{}", c.r);
}

std::string case_name(const Case& c) {
    return c.generator + " n=" + std::to_string(c.n) + (c.generator == "chordal" ? " k=" : " r=") +
           param_string(c) + " seed=" + std::to_string(c.seed);
}

fs::path case_file(const Case& c, const std::string& suffix = "") {
    return fs::path(OUT_DIR) / (c.generator + "_" + std::to_string(c.n) + "_" + param_string(c) + "_" +
                                std::to_string(c.seed) + suffix + ".gr");
}

void check_case(const Case& c) {
    const std::string name = case_name(c);
    const bool chordal = c.generator == "chordal";
    const fs::path file = case_file(c);
    const fs::path row_file = fs::path(OUT_DIR) / "row.txt";
    fs::remove(file);

    const std::string args = c.generator + " " + std::to_string(c.n) + " " + param_string(c) +
                             " --seed " + std::to_string(c.seed);
    const int code = run_generate(args + " --path " + quote(file), row_file);
    report(code == 0, name + " (exit code 0)", "exit code " + std::to_string(code));
    report(fs::exists(file), name + " (file written)");
    if (code != 0 || !fs::exists(file)) return;

    // --- 2. read back with the parser ----------------------------------------------
    graph g;
    std::vector<Interval> intervals;
    try {
        std::tie(g, intervals) = parse_gr_file(file, !chordal);
    } catch (const std::exception& e) {
        report(false, name + " (parse)", e.what());
        return;
    }
    report(g.n == c.n, name + " (n)", std::to_string(g.n));
    report(g.file_class == c.generator, name + " (class)", g.file_class.value_or("missing"));
    report(g.file_source == (chordal ? "chordal_gen" : "interval_gen"), name + " (source)",
           g.file_source.value_or("missing"));
    report(g.gen_seed == c.seed, name + " (seed)",
           g.gen_seed ? std::to_string(*g.gen_seed) : std::string("missing"));
    if (chordal) {
        report(g.k == c.k && !g.r, name + " (k stored, no r)");
    } else {
        report(g.r == c.r && !g.k, name + " (r stored exactly, no k)",
               g.r ? std::format("{}", *g.r) : std::string("missing"));
    }
    report(g.file_omega.has_value(), name + " (omega stored)");
    const int omega_file = g.file_omega.value_or(-1);

    // --- 1. CSV row ------------------------------------------------------------------
    const std::vector<std::string> out = read_lines(row_file);
    std::vector<std::string> non_empty;
    for (const auto& l : out)
        if (!l.empty()) non_empty.push_back(l);
    report(non_empty.size() == 1, name + " (one row on stdout)", std::to_string(non_empty.size()) + " lines");
    if (!non_empty.empty()) {
        const std::vector<std::string> f = split(non_empty[0], ',');
        report(f.size() == 9, name + " (row has 9 fields)", non_empty[0]);
        if (f.size() == 9) {
            const std::vector<std::string> expected = {
                file.filename().string(), c.generator, c.generator, std::to_string(c.n),
                std::to_string(g.m), param_string(c), std::to_string(c.seed), std::to_string(omega_file)};
            for (std::size_t i = 0; i < expected.size(); ++i)
                report(f[i] == expected[i], name + " (row field " + std::to_string(i + 1) + ")",
                       "'" + f[i] + "', expected '" + expected[i] + "'");
            report(!f[8].empty(), name + " (row has a git commit)");
        }
    }

    // --- 3. metadata lines -----------------------------------------------------------
    const std::vector<std::string> lines = read_lines(file);
    const auto meta = comment_lines(lines);
    auto count = [&](const std::string& key) {
        const auto it = meta.find(key);
        return it == meta.end() ? 0 : static_cast<int>(it->second.size());
    };
    for (const std::string key : {"git_commit", "source", "class", "omega", "seed", "n"})
        report(count(key) == 1, name + " (one 'c " + key + "' line)", std::to_string(count(key)));
    report(count("k") == (chordal ? 1 : 0), name + " (c k lines)", std::to_string(count("k")));
    report(count("r") == (chordal ? 0 : 1), name + " (c r lines)", std::to_string(count("r")));
    report(count("peo") == (chordal ? 1 : 0), name + " (c peo lines)", std::to_string(count("peo")));
    if (count("n") == 1) report(meta.at("n")[0] == std::to_string(c.n), name + " (c n value)", meta.at("n")[0]);
    if (count("git_commit") == 1)
        report(!meta.at("git_commit")[0].empty(), name + " (c git_commit not empty)");

    // adjacency for the own checks
    std::vector<std::set<int>> adj(g.n);
    for (const auto& [u, v] : edge_set(g)) {
        adj[u].insert(v);
        adj[v].insert(u);
    }

    if (chordal) {
        // --- 4. PEO and omega --------------------------------------------------------
        if (count("peo") != 1) return;
        std::vector<int> peo;
        std::istringstream in(meta.at("peo")[0]);
        int v;
        while (in >> v) peo.push_back(v - 1);
        report(in.eof(), name + " (c peo only numbers)");
        std::vector<int> pos(g.n, -1);
        bool perm = static_cast<int>(peo.size()) == g.n;
        for (int i = 0; perm && i < static_cast<int>(peo.size()); ++i) {
            if (peo[i] < 0 || peo[i] >= g.n || pos[peo[i]] != -1) perm = false;
            else pos[peo[i]] = i;
        }
        report(perm, name + " (c peo is a permutation of 1..n)");
        if (!perm) return;
        bool is_peo_ok = true;
        int omega = g.n > 0 ? 1 : 0;
        for (int u = 0; u < g.n && is_peo_ok; ++u) {
            std::vector<int> later;
            for (const int w : adj[u])
                if (pos[w] > pos[u]) later.push_back(w);
            omega = std::max(omega, static_cast<int>(later.size()) + 1);
            for (std::size_t a = 0; a < later.size() && is_peo_ok; ++a)
                for (std::size_t b = a + 1; b < later.size(); ++b)
                    if (!adj[later[a]].contains(later[b])) {
                        is_peo_ok = false;
                        break;
                    }
        }
        report(is_peo_ok, name + " (c peo is a PEO)");
        if (is_peo_ok)
            report(omega == omega_file, name + " (omega = largest later-neighbour set + 1)",
                   "stored " + std::to_string(omega_file) + ", from PEO " + std::to_string(omega));

        // --- 6. same as the generator function -------------------------------------
        const auto [ref, ref_peo] = chordal_gen(c.n, c.k, c.seed);
        report(edge_set(ref) == edge_set(g), name + " (edges equal chordal_gen)");
        report(ref_peo == peo, name + " (c peo equals chordal_gen's order)");
    } else {
        // --- 5. interval model and omega ---------------------------------------------
        report(static_cast<int>(intervals.size()) == g.n, name + " (interval model complete)");
        if (static_cast<int>(intervals.size()) != g.n) return;
        if (g.n <= 300) {
            std::set<std::pair<int, int>> overlap;
            for (int u = 0; u < g.n; ++u)
                for (int v = u + 1; v < g.n; ++v)
                    if (intervals[u].l <= intervals[v].r && intervals[v].l <= intervals[u].r) overlap.insert({u, v});
            report(overlap == edge_set(g), name + " (edges = pairwise overlap of the stored intervals)");
        }
        // largest number of intervals containing one point: open before close at equal x
        std::vector<std::pair<int, int>> events; // (x, 0 = open / 1 = close)
        for (const Interval& iv : intervals) {
            events.push_back({iv.l, 0});
            events.push_back({iv.r, 1});
        }
        std::sort(events.begin(), events.end());
        int depth = 0, omega = 0;
        for (const auto& [x, type] : events) {
            depth += type == 0 ? 1 : -1;
            omega = std::max(omega, depth);
        }
        report(omega == omega_file, name + " (omega = largest point depth)",
               "stored " + std::to_string(omega_file) + ", depth " + std::to_string(omega));

        // --- 6. same as the generator function -------------------------------------
        const auto [ref, ref_intervals] = interval_gen(c.n, c.r, c.seed);
        report(edge_set(ref) == edge_set(g), name + " (edges equal interval_gen)");
        bool same = ref_intervals.size() == intervals.size();
        for (std::size_t i = 0; same && i < intervals.size(); ++i)
            same = ref_intervals[i].l == intervals[i].l && ref_intervals[i].r == intervals[i].r;
        report(same, name + " (intervals equal interval_gen)");
    }

    // --- 7. reproducibility ----------------------------------------------------------
    const std::string bytes = read_bytes(file);
    const fs::path again = case_file(c, "_again");
    fs::remove(again);
    run_generate(args + " --path " + quote(again), row_file);
    report(read_bytes(again) == bytes, name + " (same arguments give the same file)");
    const fs::path printed = case_file(c, "_printed");
    const int print_code = run_generate(args + " --print-graph", printed);
    report(print_code == 0 && read_bytes(printed) == bytes, name + " (--print-graph writes the same bytes)");
    if (c.n >= 50) {
        const fs::path other = case_file(c, "_other_seed");
        fs::remove(other);
        const std::string other_args = c.generator + " " + std::to_string(c.n) + " " + param_string(c) +
                                       " --seed " + std::to_string(c.seed + 1);
        run_generate(other_args + " --path " + quote(other), row_file);
        try {
            const graph o = parse_gr_file(other, !chordal).first;
            report(edge_set(o) != edge_set(g), name + " (another seed gives another graph)");
        } catch (const std::exception& e) {
            report(false, name + " (another seed: parse)", e.what());
        }
    }
}

void check_rejected(const std::string& args, const std::string& why) {
    const fs::path file = fs::path(OUT_DIR) / "rejected.gr";
    fs::remove(file);
    const std::string full = args.find("--path") == std::string::npos ? args : args + " " + quote(file);
    const int code = run_generate(full, fs::path(OUT_DIR) / "rejected_out.txt");
    report(code != 0, "rejected: " + why + " (non-zero exit code)", "'" + full + "' exit code 0");
    report(!fs::exists(file), "rejected: " + why + " (no file written)");
}

} // namespace

int main() {
    fs::create_directories(OUT_DIR);

    const std::vector<std::uint64_t> seeds = {1, 2, 123456789012ULL};
    std::vector<Case> cases;
    for (const int n : {1, 10, 200, 1500})
        for (const int k : {1, 3, 10})
            if (k <= n) // k > n is rejected by chordal_gen, checked below
                for (const std::uint64_t s : seeds) cases.push_back({"chordal", n, k, 0.0, s});
    for (const int n : {1, 10, 200, 1500})
        for (const double r : {0.001, 0.05, 1.0})
            for (const std::uint64_t s : seeds) cases.push_back({"interval", n, 0, r, s});
    for (const Case& c : cases) check_case(c);

    // --- 8. invalid arguments ------------------------------------------------------------
    check_rejected("interval 10 1.5 --path", "r > 1");
    check_rejected("interval 10 -0.1 --path", "r < 0");
    check_rejected("chordal 0 3 --path", "n = 0");
    check_rejected("interval 0 0.1 --path", "n = 0 (interval)");
    check_rejected("chordal 10 0 --path", "k = 0");
    check_rejected("chordal 10 -2 --path", "k < 0");
    check_rejected("chordal 2 3 --path", "k > n (rejected by chordal_gen)");
    check_rejected("chordal 10 3", "neither --path nor --print-graph");
    check_rejected("chordal 10 3 --print-graph --path", "both --path and --print-graph");
    check_rejected("split 10 3 --path", "unknown generator");
    check_rejected("chordal 10 3 --sed 4 --path", "unknown option");
    check_rejected("chordal 10 3 --path " + quote(fs::path(OUT_DIR) / "x.gr") + " --seed", "missing value after --seed");
    check_rejected("chordal 10", "too few arguments");
    check_rejected("chordal abc 3 --path", "n not a number");
    check_rejected("interval 10 abc --path", "r not a number");

    std::cout << cases.size() << " generator runs, " << passed << "/" << (passed + failed)
              << " generate checks passed\n";
    return failed == 0 ? 0 : 1;
}
