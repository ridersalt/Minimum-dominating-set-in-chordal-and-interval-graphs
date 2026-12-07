// Tests for the improvement log written by solve --trace (apps/solve.cpp).
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-12-07.
// See AI_tests.md ([G4]).
//
// The test runs the built solve executable (path from CMake) on a few graphs written
// to a scratch directory and reads the trace file back. The DmDS log itself (start,
// improvements, end) is checked in test_dmds; this test covers the file and the
// command line:
// 1. dmds with --trace (iteration limit, several seeds and graphs): exit code 0, one
//    CSV row with 17 fields and status set_solved; the trace file starts with the
//    header "event,iteration,time_s,size", every further line has 4 fields with a
//    known event, integer iteration and size, and a number as time; first line
//    "start", last line "end" at the iteration limit (a single vertex stops before
//    the first pass is counted: end at 0) with the size from the row.
// 2. The file holds the same entries (event, iteration, size) as calling dmds directly
//    with the same seed and limit. Not covered: whether times are rounded when written
//    (they differ between runs, so there is no reference value).
// 3. Time limit: the end time is at or after the limit.
// 4. An existing trace file is overwritten (one header, not appended).
// 5. --trace with any other solver exits non-zero, prints one error row (17 fields,
//    status error) and creates no file.
// 6. A trace path that cannot be opened exits non-zero and prints exactly one row
//    (the error row, no normal row before it).
// 7. dmds without --trace writes no trace file.
// Exit code 0 if all checks pass, 1 otherwise.

#include "parser.hpp"
#include "../algorithms/solvers/dmds/DmDS.hpp"

#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#ifndef SOLVE_EXE
#error "SOLVE_EXE must point to the solve executable (set in CMakeLists.txt)"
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

// Runs solve with the given arguments, stdout to out_file. Returns the exit code.
int run_solve(const std::string& args, const fs::path& out_file) {
    std::string cmd = quote(SOLVE_EXE) + " " + args + " > " + quote(out_file) + " 2> " +
                      quote(fs::path(OUT_DIR) / "stderr.txt");
#ifdef _WIN32
    cmd = "\"" + cmd + "\""; // cmd.exe strips one pair of outer quotes
#endif
    return std::system(cmd.c_str());
}

std::vector<std::string> read_lines(const fs::path& p) {
    std::ifstream in(p);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> out;
    std::string field;
    std::istringstream in(s);
    while (std::getline(in, field, ',')) out.push_back(field);
    if (!s.empty() && s.back() == ',') out.emplace_back();
    return out;
}

bool is_integer(const std::string& s) {
    return !s.empty() && s.find_first_not_of("0123456789") == std::string::npos;
}

struct Entry {
    std::string event;
    long long iteration;
    double time;
    int size;
};

// Reads a trace file; reports format problems and returns the entries that parse.
std::vector<Entry> read_trace(const fs::path& file, const std::string& name) {
    std::vector<Entry> entries;
    const std::vector<std::string> lines = read_lines(file);
    report(!lines.empty() && lines[0] == "event,iteration,time_s,size", name + " (trace header)",
           lines.empty() ? "empty file" : "'" + lines[0] + "'");
    bool format_ok = true;
    for (std::size_t i = 1; i < lines.size(); ++i) {
        const std::vector<std::string> f = split(lines[i]);
        if (f.size() != 4 || (f[0] != "start" && f[0] != "improvement" && f[0] != "end") || !is_integer(f[1]) ||
            !is_integer(f[3])) {
            format_ok = false;
            report(false, name + " (trace line " + std::to_string(i + 1) + " format)", "'" + lines[i] + "'");
            continue;
        }
        try {
            std::size_t pos = 0;
            const double t = std::stod(f[2], &pos);
            if (pos != f[2].size()) throw std::invalid_argument("trailing characters");
            entries.push_back({f[0], std::stoll(f[1]), t, std::stoi(f[3])});
        } catch (const std::exception&) {
            format_ok = false;
            report(false, name + " (trace line " + std::to_string(i + 1) + " time)", "'" + f[2] + "'");
        }
    }
    report(format_ok, name + " (every trace line has 4 valid fields)");
    return entries;
}

fs::path write_graph(const std::string& file_name, const std::string& text) {
    const fs::path p = fs::path(OUT_DIR) / file_name;
    std::ofstream(p) << text;
    return p;
}

std::string path_graph(int n) {
    std::string text = "p ds " + std::to_string(n) + " " + std::to_string(n - 1) + "\n";
    for (int v = 1; v < n; ++v) text += std::to_string(v) + " " + std::to_string(v + 1) + "\n";
    return text;
}

// A random graph (fixed seed, raw mt19937 output so it is the same everywhere).
std::string random_graph(int n, int sparsity, unsigned seed) {
    std::mt19937 rng(seed);
    std::vector<std::pair<int, int>> edges;
    for (int u = 1; u <= n; ++u)
        for (int v = u + 1; v <= n; ++v)
            if (rng() % sparsity == 0) edges.push_back({u, v});
    std::string text = "p ds " + std::to_string(n) + " " + std::to_string(edges.size()) + "\n";
    for (const auto& [u, v] : edges) text += std::to_string(u) + " " + std::to_string(v) + "\n";
    return text;
}

// --- 1., 2. dmds with an iteration limit -------------------------------------------------
// expected_end: iteration of the end entry (the limit, or 0 when DmDS stops at once)
void check_iteration_run(const fs::path& graph_file, long long limit, std::uint64_t seed, long long expected_end) {
    const std::string name = graph_file.filename().string() + " seed=" + std::to_string(seed);
    const fs::path trace = fs::path(OUT_DIR) / ("trace_" + graph_file.stem().string() + "_" + std::to_string(seed) + ".csv");
    const fs::path row_file = fs::path(OUT_DIR) / "row.txt";
    fs::remove(trace);

    const int code = run_solve("dmds " + quote(graph_file) + " --max-iterations " + std::to_string(limit) +
                               " --seed " + std::to_string(seed) + " --trace " + quote(trace), row_file);
    report(code == 0, name + " (exit code 0)", std::to_string(code));
    const std::vector<std::string> rows = read_lines(row_file);
    report(rows.size() == 1, name + " (one CSV row)", std::to_string(rows.size()) + " lines");
    if (rows.size() != 1) return;
    const std::vector<std::string> row = split(rows[0]);
    report(row.size() == 17, name + " (row has 17 fields)", rows[0]);
    if (row.size() != 17) return;
    report(row[8] == "set_solved", name + " (row status set_solved)", row[8]);

    report(fs::exists(trace), name + " (trace file written)");
    if (!fs::exists(trace)) return;
    const std::vector<Entry> entries = read_trace(trace, name);
    report(entries.size() >= 2, name + " (trace has start and end)");
    if (entries.size() < 2) return;
    report(entries.front().event == "start", name + " (first line is start)", entries.front().event);
    report(entries.back().event == "end", name + " (last line is end)", entries.back().event);
    report(entries.back().iteration == expected_end, name + " (end at iteration " + std::to_string(expected_end) + ")",
           std::to_string(entries.back().iteration));
    report(std::to_string(entries.back().size) == row[11], name + " (end size = size in the row)",
           std::to_string(entries.back().size) + " vs " + row[11]);

    // same entries as a direct call with the same seed and limit
    const graph g = parse_gr_file(graph_file).first;
    StopCriterion stop;
    stop.max_iterations = limit;
    const solution direct = dmds(g, stop, seed);
    bool same = direct.improvements.size() == entries.size();
    for (std::size_t i = 0; same && i < entries.size(); ++i) {
        const Improvement& d = direct.improvements[i];
        same = d.type == entries[i].event && d.iteration == entries[i].iteration && d.size == entries[i].size;
    }
    report(same, name + " (trace = direct dmds call: event, iteration, size)",
           std::to_string(entries.size()) + " lines vs " + std::to_string(direct.improvements.size()) + " entries");

}

} // namespace

int main() {
    fs::create_directories(OUT_DIR);
    const fs::path row_file = fs::path(OUT_DIR) / "row.txt";

    const fs::path path300 = write_graph("path300.gr", path_graph(300));
    const fs::path rnd = write_graph("random200.gr", random_graph(200, 20, 20261207));
    const fs::path single = write_graph("single.gr", "p ds 1 0\n");

    // --- 1., 2. -------------------------------------------------------------------------
    for (const std::uint64_t seed : {1ULL, 2ULL, 123456789012ULL}) {
        check_iteration_run(path300, 3000, seed, 3000);
        check_iteration_run(rnd, 2000, seed, 2000);
    }
    // single vertex: |D| = 1 from the start, DmDS stops in its first pass before the
    // pass is counted, so the end entry has iteration 0 (= info["iterations"])
    check_iteration_run(single, 50, 1, 0);

    // --- 3. time limit -------------------------------------------------------------------
    {
        const fs::path trace = fs::path(OUT_DIR) / "trace_time.csv";
        fs::remove(trace);
        const int code = run_solve("dmds " + quote(path300) + " --time-limit 0.3 --trace " + quote(trace), row_file);
        report(code == 0, "time limit (exit code 0)");
        const std::vector<Entry> entries = read_trace(trace, "time limit");
        if (!entries.empty())
            report(entries.back().event == "end" && entries.back().time >= 0.3, "time limit (end at or after 0.3 s)",
                   entries.back().event + " at " + std::format("{}", entries.back().time));
    }

    // --- 4. overwrite ----------------------------------------------------------------------
    {
        const fs::path trace = fs::path(OUT_DIR) / "trace_overwrite.csv";
        fs::remove(trace);
        const std::string args = "dmds " + quote(rnd) + " --max-iterations 500 --trace " + quote(trace);
        run_solve(args, row_file);
        const std::size_t first_lines = read_lines(trace).size();
        run_solve(args, row_file);
        const std::vector<std::string> lines = read_lines(trace);
        report(lines.size() == first_lines, "second run overwrites the trace file",
               std::to_string(first_lines) + " lines, then " + std::to_string(lines.size()));
        int headers = 0;
        for (const auto& l : lines) headers += l == "event,iteration,time_s,size";
        report(headers == 1, "overwritten trace file has one header", std::to_string(headers));
    }

    // --- 5. --trace with other solvers -----------------------------------------------------
    for (const std::string solver : {"greedy", "greedy_reduced", "peo_greedy", "tree_dp", "ilp"}) {
        const fs::path trace = fs::path(OUT_DIR) / ("trace_" + solver + ".csv");
        fs::remove(trace);
        const std::string extra = solver == "ilp" ? " --time-limit 10" : "";
        const int code = run_solve(solver + " " + quote(rnd) + extra + " --trace " + quote(trace), row_file);
        const std::vector<std::string> rows = read_lines(row_file);
        const std::string name = "--trace with " + solver;
        report(code != 0, name + " (non-zero exit code)");
        report(!fs::exists(trace), name + " (no trace file)");
        report(rows.size() == 1 && split(rows[0]).size() == 17 && split(rows[0])[8] == "error",
               name + " (one error row with 17 fields)", rows.empty() ? "no row" : rows[0]);
    }

    // --- 6. trace path that cannot be opened -----------------------------------------------
    {
        const fs::path trace = fs::path(OUT_DIR) / "no_such_dir" / "trace.csv";
        fs::remove_all(fs::path(OUT_DIR) / "no_such_dir");
        const int code = run_solve("dmds " + quote(rnd) + " --max-iterations 100 --trace " + quote(trace), row_file);
        const std::vector<std::string> rows = read_lines(row_file);
        report(code != 0, "unwritable trace path (non-zero exit code)");
        report(rows.size() == 1, "unwritable trace path (exactly one row)", std::to_string(rows.size()) + " rows");
        if (rows.size() == 1)
            report(split(rows[0]).size() == 17 && split(rows[0])[8] == "error",
                   "unwritable trace path (the row is the error row)", rows[0]);
    }

    // --- 7. no --trace, no file --------------------------------------------------------------
    {
        std::size_t files_before = 0, files_after = 0;
        for (const auto& e : fs::directory_iterator(OUT_DIR)) files_before += e.is_regular_file();
        const int code = run_solve("dmds " + quote(rnd) + " --max-iterations 100", row_file);
        for (const auto& e : fs::directory_iterator(OUT_DIR)) files_after += e.is_regular_file();
        report(code == 0, "dmds without --trace (exit code 0)");
        report(files_after == files_before, "dmds without --trace writes no file",
               std::to_string(files_before) + " files before, " + std::to_string(files_after) + " after");
    }

    std::cout << passed << "/" << (passed + failed) << " trace checks passed\n";
    return failed == 0 ? 0 : 1;
}
