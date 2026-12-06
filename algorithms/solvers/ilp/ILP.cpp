#include <cmath>

#include "../../common/graph.hpp"
#include "../../common/solution.hpp"
#include "../../common/utils.hpp"

#include "ILP.hpp"
#include "Highs.h"

namespace {

    // options
    void set_options(Highs& highs, const IlpParams& params) {
        error_if(highs.setOptionValue("output_flag", false) != HighsStatus::kOk,
            "ilp: output_flag");
        error_if(highs.setOptionValue("time_limit", params.time_limit_s) != HighsStatus::kOk,
            "ilp: time_limit");
        error_if(highs.setOptionValue("threads", params.threads) != HighsStatus::kOk,
            "ilp: threads");
        error_if(highs.setOptionValue("random_seed", params.random_seed) != HighsStatus::kOk,
            "ilp: random_seed");
        error_if(highs.setOptionValue("mip_rel_gap", 0.0) != HighsStatus::kOk,
            "ilp: mip_rel_gap");
    }

    // model: variables and constraints
    void build_model(Highs& highs, const graph& gr) {
        // setup values
        const HighsInt n = gr.n;
        const std::vector<double> lower_bound(n, 0.0);
        const std::vector<double> upper_bound(n, 1.0);

        // add variables
        error_if(highs.addVars(gr.n, lower_bound.data(), upper_bound.data()) != HighsStatus::kOk,
            "error while adding variables");


        // configure cost
        const std::vector<double> cost(n, 1.0);
        error_if(highs.changeColsCost(0, n - 1, cost.data()) != HighsStatus::kOk,
            "error while configuring costs");

        // makes them integer (will be binary because of the boundaries)
        const std::vector<HighsVarType> type(n, HighsVarType::kInteger);
        error_if(highs.changeColsIntegrality(0, n - 1, type.data()) != HighsStatus::kOk,
            "error while configuring values as integer");


        /////////////////////////////////////////////////////


        // one row per vertex: v itself plus its neighbours, so n + 2m nonzeros
        const HighsInt nnz = gr.n + static_cast<HighsInt>(gr.neighbors.size());

        std::vector<HighsInt> starts(gr.n);
        std::vector<HighsInt> indices;
        indices.reserve(nnz);

        for (int v = 0; v < gr.n; ++v) {
            starts[v] = static_cast<HighsInt>(indices.size());   // row v begins here
            indices.push_back(v);                                // x_v itself (closed neighbourhood)
            for (const int u : gr.neighbors_of(v)) indices.push_back(u);
        }

        const std::vector<double> values(nnz, 1.0);              // every coefficient is 1
        const std::vector<double> row_lower(gr.n, 1.0);          // sum >= 1
        const std::vector<double> row_upper(gr.n, kHighsInf);    // no upper limit

        error_if( highs.addRows(gr.n, row_lower.data(), row_upper.data(),
                      nnz, starts.data(), indices.data(), values.data())  != HighsStatus::kOk,
                      "error while adding rows");
    }

    // writes the solution in a compatible way to the other algos
    std::vector<int> extract_set(const Highs& highs, const int n) {
        const HighsSolution& sol = highs.getSolution();
        error_if(!sol.value_valid, "ilp: no solution values available");

        std::vector<int> ds;
        for (int v = 0; v < n; ++v) {
            if (sol.col_value[v] > 0.5) ds.push_back(v);
        }

        // check if the values match
        const double obj = highs.getInfo().objective_function_value;
        error_if(std::lround(obj) != static_cast<long>(ds.size()), "ilp: objective and set size disagree");

        return ds;
    }

} // namespace

solution ilp(const graph& gr, const IlpParams& params) {
    solution result;
    result.solver = Solver::ilp;

    // trivial cases of n=0 and n=1
    if (gr.n <= 1) {
        result.status = Status::set_solved;
        result.optimal = true;

        if (gr.n == 0) { // n=0
            result.ds = {};
            result.optimum = 0;
        } else {         // n=1
            result.ds = {0};
            result.optimum = 1;
        }

        return result;
    }

    // setup highs model
    Highs highs;
    set_options(highs, params);
    build_model(highs, gr);

    HighsStatus run_status;
    try {
        run_status = highs.run();
    } catch (const std::bad_alloc&) {
        // out of memory
        result.status = Status::oom;
        return result;
    }

    // error
    if (run_status == HighsStatus::kError) {
        result.status = Status::error;
        return result;
    }

    // get status
    const HighsModelStatus model_status = highs.getModelStatus();

    // bool to run extract if a non-optimal solution is found before timeout
    const bool has_solution = highs.getInfo().primal_solution_status == kSolutionStatusFeasible;

    switch (model_status) {
        // found an optimal solution
        case HighsModelStatus::kOptimal:
            result.status  = Status::set_solved;
            result.optimal = true;
            result.ds      = extract_set(highs, gr.n);
            result.optimum = static_cast<int>(result.ds.size());
            break;

        // timeout, extract non-optimal solution if found
        case HighsModelStatus::kTimeLimit:
            result.status = Status::timeout;
            if (has_solution) result.ds = extract_set(highs, gr.n);
            break;

        // out of memory
        case HighsModelStatus::kMemoryLimit:
            result.status = Status::oom;
            break;

        default:   // any other status would be an error here (MDS is always feasible)
            result.status = Status::error;

            // record the error
            result.info["highs_model_status"] = highs.modelStatusToString(model_status);
            break;
    }

    // record infos after a successful run
    if ( model_status == HighsModelStatus::kOptimal || model_status == HighsModelStatus::kTimeLimit) {
        const HighsInfo& info = highs.getInfo();

        // lower bound
        const double bound = info.mip_dual_bound;
        if (std::isfinite(bound) && bound > 0.5) {
            result.info["lower_bound"] = std::to_string(static_cast<long long>(std::ceil(bound - 1e-6)));
        }

        // mip gap
        result.info["mip_gap"] = std::to_string(info.mip_gap);

        // branch count
        result.info["mip_node_count"] = std::to_string(info.mip_node_count);
    }

    return result;
}
