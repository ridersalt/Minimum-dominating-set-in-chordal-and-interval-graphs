// Build smoke test for the HiGHS dependency. Not part of the ilp solver.
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-11-28.
// See AI_USAGE.md ([G4]).
//
// Solves  min x0 + x1  s.t.  x0 + x1 >= 1,  x binary.
// Expected optimum: 1. Exit code 0 on success, 1 otherwise.

#include "Highs.h"
#include <cmath>
#include <iostream>

int main() {
    Highs highs;
    highs.setOptionValue("output_flag", false);

    highs.addVar(0.0, 1.0);
    highs.addVar(0.0, 1.0);
    highs.changeColCost(0, 1.0);
    highs.changeColCost(1, 1.0);
    highs.changeColIntegrality(0, HighsVarType::kInteger);
    highs.changeColIntegrality(1, HighsVarType::kInteger);

    const HighsInt idx[] = {0, 1};
    const double val[] = {1.0, 1.0};
    highs.addRow(1.0, kHighsInf, 2, idx, val);

    if (highs.run() != HighsStatus::kOk ||
        highs.getModelStatus() != HighsModelStatus::kOptimal) {
        std::cerr << "HiGHS smoke test: solve failed\n";
        return 1;
    }

    const double obj = highs.getInfo().objective_function_value;
    std::cout << "HiGHS " << highsVersion() << ": objective = " << obj << "\n";
    return std::fabs(obj - 1.0) < 1e-9 ? 0 : 1;
}
