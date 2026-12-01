# Toolchain and measurement environment ([E3])

Recorded 2026-11-28. Versions were read from the machine with `--version` / system queries.
Freeze these before the measurement series (M6); any change must be recorded here with a date.

## Build toolchain (MSYS2 UCRT64, `C:\msys64\ucrt64`)

| Component | Version | Source |
|---|---|---|
| C++ compiler | g++ 16.2.0 (MSYS2 Rev7) | `pacman`, package `mingw-w64-ucrt-x86_64-gcc` |
| C compiler (used by HiGHS) | gcc 16.2.0 (MSYS2 Rev7) | same |
| CMake | 4.5.1 | `mingw-w64-ucrt-x86_64-cmake` |
| Build tool | Ninja 1.13.2 | `mingw-w64-ucrt-x86_64-ninja` |
| C++ standard | C++20 | `CMakeLists.txt` |
| Build type | Release (CMake default flags for g++: `-O3 -DNDEBUG`) | `CMakeLists.txt` |

All own algorithms are built with this one toolchain and build type ([C1]).
IDE: CLion, profile `Release-MinGW` (build directory `cmake-build-release-mingw`).
The IDE does not affect the build; any CMake + Ninja call with the toolchain above is equivalent.

## Libraries

| Library | Version | How it is obtained | Licence |
|---|---|---|---|
| HiGHS (ILP solver) | v1.16.0 | CMake `FetchContent`, pinned git tag | MIT |

HiGHS details (checked 2026-11-30):
- `highsVersion()` at run time reports `1.16.0` (printed by `tests/highs_smoke.cpp`).
- Tag `v1.16.0` resolves to commit `f3f113d230429a8c0014b12ab0dd1a3847e58c55`.
- Built from source together with the project, same compiler and build type as above;
  options set in `CMakeLists.txt`: static library (`BUILD_SHARED_LIBS OFF`), no HiGHS
  tests (`BUILD_TESTING OFF`), no zlib support (`ZLIB OFF`).
- Solver options used by `ilp`: `output_flag = false`,
  `threads` and `random_seed` from `IlpParams` (default 1 and 1), `mip_rel_gap = 0`
  (HiGHS default is 1e-4), `time_limit` from `IlpParams`.

## Machine

| Item | Value |
|---|---|
| OS | Windows 10 Home, version 10.0.19045, 64-bit |
| CPU | 12th Gen Intel Core i7-12700H (14 cores / 20 threads, base clock 2.7 GHz) |
| RAM | 15.7 GB usable |

## Measurement conditions

TODO: fill in before M6 (power plan / plugged in, background programs closed,
time limit, number of repetitions, single-threaded runs).

Note: the i7-12700H is a hybrid CPU (performance and efficiency cores). Runtimes can
differ depending on which core type a run is scheduled on; decide how to handle this
(e.g. pinning the process to a performance core) and document it here.
