# AI usage log ([G4])

Format: `date | tool and model | file or section | what was produced | extent of adoption | verification`

 - CMakeLists file:

2026-11-28 | Claude Code (Claude Opus 5.5) | CMakeLists.txt, tests/highs_smoke.cpp | CMake build setup: C++20, Release default, HiGHS v1.16.0 via FetchContent, ctest registration, plus a smoke test that HiGHS links and solves a tiny binary MIP | adopted unchanged | skimmed through it and ran it manually to check if it builds properly

2026-11-28 | Claude Code (Claude Opus 5.5) | CMakeLists.txt (static linking) | add_link_options(-static) for MinGW and HiGHS ZLIB=OFF so executables need no DLLs from PATH | adopted unchanged | ran manually to check if it didn't break anything

2026-11-29 | Claude Code (Claude Opus 5.5) | CMakeLists.txt (mds_core, mds_ilp targets) | INTERFACE target for the header-only code, static library for ILP.cpp with HiGHS linked PRIVATE, test_parser switched to mds_core, driver placeholder | adopted unchanged | TODO (AI built with MSYS2 g++, ctest 2/2 pass)

 - code:

2026-11-28 | Claude Code (Claude Opus 5.5) | parse_gr_file (in algorithms/common/parser.hpp) | Wrapper that opens a .gr file, calls parse_gr(std::istream&) and prefixes errors with the path; also suggested the stream/file split. Rest of the parser is own work (some edge cases pointed out by AI, see entry below for the tests details) | adopted unchanged | read it through and ran it to confirm it worked.

2026-11-29 | Claude Code (Claude Opus 5.5) | algorithms/greedy/greedy.hpp  | advice on improving finding the highest score vertex:using a priority queue with lazy delete (O((n + m) log n)) instead of scanning all scores and getting max (O(k·n+n+m), worst case O(n²)) produced was pseudo algorithm. | used as inspiration | read through and decided to adopt it so the test isn't biased because of bad implementation.

2026-11-29 | Claude Code (Claude Opus 5.5) | is_peo() in (algorithms/solvers/peo/peo_utils.hpp) | Linear-time PEO check: per vertex, its earliest later neighbour (parent) must be adjacent to all its other later neighbours; requirements collected per parent, one marking pass each, O(n + m). Attributed to Rose, Tarjan & Lueker (1976), reference still to be checked | adopted unchanged | AI compared it with a naive definition-based check on 3000 random chordal graphs with MCS and random orders and 3000 arbitrary graphs: always identical; rejects C4..C40; n = 200000 in 0.02 s; ctest 4/4 pass.

2026-11-30 | Claude Code (Claude Opus 5.5) | algorithms/solvers/dmds/vertexset.hpp  | advice on using a pos array to reduce the complexity of set.remove() to O(1), produced was pseudo algorithm. | used as inspiration | read through and implemented it so the DmDS algo isn't slowed down by an unimportant part of the algorithm (it wouldn't be fair to compared to ilp on the same lime limit otherwise).

2026-11-30 | Claude Code (Claude Opus 5.5) | algorithms/solvers/ilp/ilp.cpp  | general advice on how the ilp caller should be structured, rundown on settings and parameters, only the highs.addRows() setup (line 52-70) was fully AI generated, the rest is based on the structure given but written by hand. | highs.addRows() setup adopted unchanged, rest used as inspiration | read through the setup carefully to understand it and ran tests with it.

2026-12-01 | Claude Code (Claude Opus 5.5) | no code (related is one function, see the next entry for details) | overall structure of how a solution can be recovered from the DP, produced was an explanation on how the algorithm work. | used as inspiration (one part proved too prone to mistakes, so it was generated instead, see entry below) | read through the explanation and implemented based on it.

2026-12-01 | Claude Code (Claude Opus 5.5) | find_child_state() in algorithms/solvers/clique_tree_DP/DP_solution_recovery.hpp | function that finds the child states that resulted in the join, generated was a working function. | adapted most unchanged (some adaptation to fit in with the other functions) | read through the function to see what it does.


 - other:

2026-11-28 | Claude Code (Claude Opus 5.5) | env/toolchain.md, CMakeLists.txt (build instructions header) | Toolchain record (versions read from the machine) and updated build commands for MSYS2/Ninja | adopted unchanged | checked each entry.

2026-11-30 | Claude Code (Claude Opus 5.5) | env/toolchain.md (HiGHS details) | HiGHS commit hash, run-time version, build options and the solver options used by ILP.cpp | adopted unchanged | checked the entries

2026-12-06  Claude Code (Claude Opus 5.5) | CMakeLists.txt | recommendation to add the current git hash to the data output of tests | followed the recommendation and adopted the generated CMake snippet unchanged | read through the CMake snipped and added it, also added a default "unknown" value in solve.cpp