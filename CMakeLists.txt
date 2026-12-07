# -----------------------------------------------------------------------------
# Build configuration for the MDS thesis project.
#
# AI-generated: this file was created with Claude Code (Claude Opus 5.5) on
# 2026-11-28. See AI_USAGE.md ([G4]).
#
# Toolchain: MSYS2 UCRT64 (g++, CMake, Ninja); exact versions in env/toolchain.md.
# Build (Release), with C:\msys64\ucrt64\bin on PATH:
#   cmake -S . -B cmake-build-release-mingw -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build cmake-build-release-mingw
#   ctest --test-dir cmake-build-release-mingw
# CLion: use the Release-MinGW profile (same build directory).
# -----------------------------------------------------------------------------
cmake_minimum_required(VERSION 3.20)
project(mds_chordal_interval LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Default to Release so all own algorithms are measured with the same
# optimisation flags ([C1] fairness).
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Link MinGW executables statically so they don't depend on whichever
# libstdc++-6.dll comes first on PATH (Git for Windows ships an older one).
if(MINGW)
  add_link_options(-static)
endif()

# --- External ilp solver: HiGHS (MIT licence) --------------------------------
# Fetched and built together with the project; the pinned tag is the version
# that has to be recorded in env/ ([E3]) and THIRD_PARTY.md ([G3]).
include(FetchContent)
FetchContent_Declare(
  highs
  GIT_REPOSITORY https://github.com/ERGO-Code/HiGHS.git
  GIT_TAG        v1.16.0
  GIT_SHALLOW    TRUE
)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING     OFF CACHE BOOL "" FORCE)
set(ZLIB              OFF CACHE BOOL "" FORCE)  # only for compressed model files; keeps the exe DLL-free
FetchContent_MakeAvailable(highs)

enable_testing()

# --- Smoke test: checks that HiGHS compiles, links and solves a tiny MIP ------
add_executable(highs_smoke tests/highs_smoke.cpp)
target_link_libraries(highs_smoke PRIVATE highs::highs)
add_test(NAME highs_smoke COMMAND highs_smoke)

# --- Header-only code: graph, parser and all algorithms except the ilp --------
# INTERFACE = nothing is compiled here; linking it only adds the include paths.
add_library(mds_core INTERFACE)
target_include_directories(mds_core INTERFACE algorithms algorithms/common)

# --- ilp: the only compiled algorithm, the only place that sees HiGHS ---------
# HiGHS is PRIVATE: targets that link mds_ilp do not get HiGHS headers.
add_library(mds_ilp STATIC algorithms/solvers/ilp/ILP.cpp)
target_link_libraries(mds_ilp PUBLIC mds_core PRIVATE highs::highs)

# --- Parser tests: valid and malformed .gr inputs ------------------------------
add_executable(test_parser tests/test_parser.cpp)
target_link_libraries(test_parser PRIVATE mds_core)
add_test(NAME test_parser COMMAND test_parser)

# --- Greedy tests: known optima, random graphs, comparison with a naive greedy --
add_executable(test_greedy tests/test_greedy.cpp)
target_link_libraries(test_greedy PRIVATE mds_core)
add_test(NAME test_greedy COMMAND test_greedy)

# --- Writer tests: round trips through the parser, interval instances ----------
add_executable(test_writer tests/test_writer.cpp)
target_link_libraries(test_writer PRIVATE mds_core)
add_test(NAME test_writer COMMAND test_writer)

# --- PEO tests: MCS, is_peo, right-endpoint order -------------------------------
add_executable(test_peo tests/test_peo.cpp)
target_link_libraries(test_peo PRIVATE mds_core)
add_test(NAME test_peo COMMAND test_peo)

# --- PEO greedy tests: brute-force optima, interval certificate, lower bounds ----
add_executable(test_peo_greedy tests/test_peo_greedy.cpp)
target_link_libraries(test_peo_greedy PRIVATE mds_core)
add_test(NAME test_peo_greedy COMMAND test_peo_greedy)

# --- DmDS tests: validity, optimum bounds, reproducibility, stop criteria ---------
# _GLIBCXX_ASSERTIONS: out-of-range vector accesses abort the test (test only, not
# the measured builds).
add_executable(test_dmds tests/test_dmds.cpp)
target_link_libraries(test_dmds PRIVATE mds_core)
target_compile_definitions(test_dmds PRIVATE _GLIBCXX_ASSERTIONS)
add_test(NAME test_dmds COMMAND test_dmds)

# --- ilp tests: brute-force optima, PEO greedy cross-check, time limit ------------
add_executable(test_ilp tests/test_ilp.cpp)
target_link_libraries(test_ilp PRIVATE mds_ilp)
add_test(NAME test_ilp COMMAND test_ilp)

# --- Clique tree tests: bags, parents, width, tree-decomposition properties ------
add_executable(test_clique_tree tests/test_clique_tree.cpp)
target_link_libraries(test_clique_tree PRIVATE mds_core)
target_compile_definitions(test_clique_tree PRIVATE _GLIBCXX_ASSERTIONS)
add_test(NAME test_clique_tree COMMAND test_clique_tree)

# --- Tree DP tests: table operations against brute force and naive references --
add_executable(test_tree_dp tests/test_tree_dp.cpp)
target_link_libraries(test_tree_dp PRIVATE mds_core)
target_compile_definitions(test_tree_dp PRIVATE _GLIBCXX_ASSERTIONS)
add_test(NAME test_tree_dp COMMAND test_tree_dp)

# --- Whole-graph DP tests: brute force, PEO greedy, ilp cross-check ([C3]) -------
add_executable(test_dp_full tests/test_dp_full.cpp)
target_link_libraries(test_dp_full PRIVATE mds_ilp)
target_compile_definitions(test_dp_full PRIVATE _GLIBCXX_ASSERTIONS)
add_test(NAME test_dp_full COMMAND test_dp_full)

# --- Driver --------------------------------------------------------------------
add_executable(solve apps/solve.cpp apps/memory/memory.cpp)
target_link_libraries(solve PRIVATE mds_core mds_ilp psapi)

# --- Instance generator ------------------------------------------------------
add_executable(generate apps/generate.cpp)
target_link_libraries(generate PRIVATE mds_core)

# git commit of the source the driver was built from
find_package(Git QUIET)
execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        OUTPUT_VARIABLE GIT_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE)
execute_process(COMMAND ${GIT_EXECUTABLE} status --porcelain --untracked-files=no
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        OUTPUT_VARIABLE GIT_DIRTY)
if(GIT_DIRTY)
  set(GIT_COMMIT "${GIT_COMMIT}-dirty")
endif()
target_compile_definitions(solve PRIVATE GIT_COMMIT="${GIT_COMMIT}")
target_compile_definitions(generate PRIVATE GIT_COMMIT="${GIT_COMMIT}")

# --- Checker tests ([C2]): the checker is separate from algorithms/, so this target
# does not link mds_core; it only sees the checker folder.
add_executable(test_checker tests/test_checker.cpp)
target_include_directories(test_checker PRIVATE checker)
target_compile_definitions(test_checker PRIVATE _GLIBCXX_ASSERTIONS)
add_test(NAME test_checker COMMAND test_checker)

# --- Generator tests: host tree, subtrees, PEO and omega, interval model ------------
add_executable(test_generators tests/test_generators.cpp)
target_link_libraries(test_generators PRIVATE mds_core)
target_compile_definitions(test_generators PRIVATE _GLIBCXX_ASSERTIONS)
add_test(NAME test_generators COMMAND test_generators)

# --- Generator program tests: runs the generate executable and reads its files back
add_executable(test_generate tests/test_generate.cpp)
target_link_libraries(test_generate PRIVATE mds_core)
target_compile_definitions(test_generate PRIVATE _GLIBCXX_ASSERTIONS
        GENERATE_EXE="$<TARGET_FILE:generate>"
        OUT_DIR="${CMAKE_CURRENT_BINARY_DIR}/test_generate_out")
add_dependencies(test_generate generate)
add_test(NAME test_generate COMMAND test_generate)

# --- Improvement log tests: runs solve --trace and reads the trace file back
add_executable(test_trace tests/test_trace.cpp)
target_link_libraries(test_trace PRIVATE mds_core)
target_compile_definitions(test_trace PRIVATE _GLIBCXX_ASSERTIONS
        SOLVE_EXE="$<TARGET_FILE:solve>"
        OUT_DIR="${CMAKE_CURRENT_BINARY_DIR}/test_trace_out")
add_dependencies(test_trace solve)
add_test(NAME test_trace COMMAND test_trace)

# --- Reference cases [C4]: every solver on instances/reference/ against the stored optimum
add_executable(test_reference tests/test_reference.cpp)
target_link_libraries(test_reference PRIVATE mds_core mds_ilp)
target_compile_definitions(test_reference PRIVATE _GLIBCXX_ASSERTIONS
        REFERENCE_DIR="${CMAKE_SOURCE_DIR}/instances/reference")
add_test(NAME test_reference COMMAND test_reference)
