#pragma once
#include "../../common/graph.hpp"
#include "../../common/solution.hpp"

struct IlpParams {
    double time_limit_s = 60.0;
    int    random_seed  = 1;
    int    threads      = 1;     // [C1]: single-threaded, like DmDS
};

solution ilp(const graph& gr, const IlpParams& params = {});