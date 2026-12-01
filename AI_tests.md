# AI usage log (tests) ([G4])

Format: `date | tool and model | file or section | what was produced | extent of adoption | verification`

note: tests are run manually even if the AI runs them itself to cross check: last time these tests were manually run and confirmed to pass: 2026-12-01.

2026-11-28 | Claude Code (Claude Opus 5.5) | tests/test_parser.cpp, CMakeLists.txt (test_parser target) | Parser unit tests: 23 inline .gr cases (7 valid with expected CSR, 16 malformed with expected error) plus a missing-file case for parse_gr_file; registered with ctest | adopted unchanged | tested manually (need to add msys64 to $env:Path so it uses that version).

2026-11-29 | Claude Code (Claude Opus 5.5) | tests/test_writer.cpp, CMakeLists.txt (test_writer target) | Writer tests: exact text for a small interval instance; write_gr -> parse_gr round trips (6 edge cases, 1000 random graphs with mixed endpoint order and shuffled edges); 1000 random interval instances checked for correct overlap edges, round trip and right-endpoint order being a PEO; interval-count mismatch error. "c meta" not tested yet (writer TODO). Writer itself is own work | adopted unchanged | TODO AI ran ctest: 6020/6020 pass, also checker for index base change (a copy of the writer without the +1 conversion fails 1922 checks).

