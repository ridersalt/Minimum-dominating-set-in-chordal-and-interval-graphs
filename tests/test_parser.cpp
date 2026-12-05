// Unit tests for the .gr parser (algorithms/common/parser.hpp).
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-11-28.
// See AI_USAGE.md ([G4]).
//
// Each case is a small .gr text and either the expected CSR (offsets and
// neighbours, 0-indexed) or a substring the error message must contain.
// Exit code 0 if all cases pass, 1 otherwise.

#include "parser.hpp"

#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

struct Case {
    std::string name;
    std::string input;
    bool expect_ok;
    // when expect_ok:
    int n = 0;
    long long m = 0;
    std::vector<int> offsets;
    std::vector<int> neighbors;
    // when !expect_ok: substring of the error message
    std::string error_part;
};

Case ok(std::string name, std::string input, int n, long long m,
        std::vector<int> offsets, std::vector<int> neighbors) {
    return {std::move(name), std::move(input), true, n, m,
            std::move(offsets), std::move(neighbors), ""};
}

Case fails(std::string name, std::string input, std::string error_part) {
    return {std::move(name), std::move(input), false, 0, 0, {}, {},
            std::move(error_part)};
}

std::string to_string(const std::vector<int>& v) {
    std::string s = "[";
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i > 0) s += " ";
        s += std::to_string(v[i]);
    }
    return s + "]";
}

// Returns an empty string on success, otherwise a description of the failure.
std::string run_case(const Case& c) {
    std::istringstream in(c.input);
    try {
        graph g = parse_gr(in).first;
        if (!c.expect_ok) return "expected an error containing \"" + c.error_part + "\", but parsing succeeded";
        if (g.n != c.n) return "n = " + std::to_string(g.n) + ", expected " + std::to_string(c.n);
        if (g.m != c.m) return "m = " + std::to_string(g.m) + ", expected " + std::to_string(c.m);
        if (g.offsets != c.offsets) return "offsets " + to_string(g.offsets) + ", expected " + to_string(c.offsets);
        if (g.neighbors != c.neighbors) return "neighbors " + to_string(g.neighbors) + ", expected " + to_string(c.neighbors);
        return "";
    } catch (const std::runtime_error& e) {
        if (c.expect_ok) return std::string("unexpected error: ") + e.what();
        if (std::string(e.what()).find(c.error_part) == std::string::npos)
            return std::string("error \"") + e.what() + "\" does not contain \"" + c.error_part + "\"";
        return "";
    }
}

} // namespace

int main() {
    const std::vector<Case> cases = {
        // --- valid input ---------------------------------------------------
        ok("path P3 with comment", "c a comment\np ds 3 2\n1 2\n2 3\n",
           3, 2, {0, 1, 3, 4}, {1, 0, 2, 1}),
        ok("star, edges unsorted", "p ds 4 3\n3 1\n1 4\n2 1\n",
           4, 3, {0, 3, 4, 5, 6}, {1, 2, 3, 0, 0, 0}),
        ok("isolated vertex", "p ds 3 1\n1 2\n",
           3, 1, {0, 1, 2, 2}, {1, 0}),
        ok("no edges", "p ds 3 0\n",
           3, 0, {0, 0, 0, 0}, {}),
        ok("empty graph", "p ds 0 0\n",
           0, 0, {0}, {}),
        ok("blank lines and CRLF", "p ds 3 1\r\n\r\n1 2\r\n",
           3, 1, {0, 1, 2, 2}, {1, 0}),
        ok("comment between edges", "p ds 3 2\n1 2\nc meta family=path\n2 3\n",
           3, 2, {0, 1, 3, 4}, {1, 0, 2, 1}),

        // --- header errors -------------------------------------------------
        fails("no header", "c only a comment\n", "no header"),
        fails("empty input", "", "no header"),
        fails("two headers", "p ds 3 1\np ds 3 1\n1 2\n", "multiple headers, line 2"),
        fails("wrong problem name", "p td 3 1\n1 2\n", "header format wrong, line 1"),
        fails("extra value in header", "p ds 3 1 9\n1 2\n", "header format wrong, line 1"),
        fails("missing m in header", "p ds 3\n", "header format wrong, line 1"),
        fails("negative n", "p ds -1 0\n", "negative"),

        // --- edge errors ---------------------------------------------------
        fails("edge before header", "1 2\np ds 3 1\n", "line 1"),
        fails("too few edges", "p ds 3 2\n1 2\n", "error reading edges"),
        fails("too many edges", "p ds 3 1\n1 2\n2 3\n", "error reading edges"),
        fails("duplicate edge", "p ds 3 2\n1 2\n2 1\n", "duplicate"),
        fails("vertex above n", "p ds 3 1\n1 4\n", "more than n, line 2"),
        fails("vertex 0", "p ds 3 1\n0 1\n", "less than 1, line 2"),
        fails("self-loop", "p ds 3 1\n2 2\n", "can't be the same, line 2"),
        fails("extra value on edge line", "p ds 3 1\n1 2 7\n", "2 vertices"),
        fails("non-integer vertex", "p ds 3 1\n1 x\n", "not integers, line 2"),
    };

    int failed = 0;
    for (const Case& c : cases) {
        const std::string problem = run_case(c);
        if (problem.empty()) {
            std::cout << "PASS  " << c.name << "\n";
        } else {
            std::cout << "FAIL  " << c.name << ": " << problem << "\n";
            ++failed;
        }
    }

    // parse_gr_file: a missing file is reported with its path
    try {
        parse_gr_file("does_not_exist.gr");
        std::cout << "FAIL  missing file: no error\n";
        ++failed;
    } catch (const std::runtime_error& e) {
        if (std::string(e.what()).find("does_not_exist.gr") != std::string::npos) {
            std::cout << "PASS  missing file\n";
        } else {
            std::cout << "FAIL  missing file: error \"" << e.what() << "\" does not name the path\n";
            ++failed;
        }
    }

    const int total = static_cast<int>(cases.size()) + 1;
    std::cout << "\n" << (total - failed) << "/" << total << " parser tests passed\n";
    return failed == 0 ? 0 : 1;
}
