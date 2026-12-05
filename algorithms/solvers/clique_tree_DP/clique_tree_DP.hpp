#pragma once
#include <climits>
#include <algorithm>

#include "../../common/graph.hpp"
#include "../peo/peo_utils.hpp"
#include "../../common/solution.hpp"
#include "../../common/utils.hpp"

#include "dp_utils.hpp"
#include "DP_solution_recovery.hpp"

inline CliqueTree build_clique_tree(const graph& gr, const std::vector<int>& order) {
    CliqueTree tree;

    error_if(static_cast<int>(order.size()) != gr.n, "graph and peo length don't match");

    tree.peo = order;
    tree.pos.assign(gr.n, -1);
    tree.parent.assign(gr.n, -1);
    tree.bag.assign(gr.n, {});

    // fill pos
    for (int i = 0; i < static_cast<int>(order.size()); i++) {
        tree.pos[order[i]] = i;
    }

    // fill bags
    for (int v = 0; v < gr.n; v++) {
        int min_pos = gr.n+1;
        // add the vertex itself to the bag
        tree.bag[v].push_back(v);
        for (const int u : gr.neighbors_of(v)) {
            // add later neighbors to the bag
            if (tree.pos[u] > tree.pos[v]) tree.bag[v].push_back(u);

            // look for parent
            if (tree.pos[u] < min_pos && tree.pos[u] > tree.pos[v]) min_pos = tree.pos[u];
        }

        // bag size
        tree.width = std::max(tree.width, static_cast<int>(tree.bag[v].size()) - 1);

        // store parent if it exists
        if (min_pos != gr.n + 1) tree.parent[v] = order[min_pos];
    }

    return tree;
}

inline solution clique_tree_DP(const graph& gr, Recovery recover_sol, const int max_bag_size = 14) {
    solution result;
    result.solver = Solver::tree_dp;

    // guard against huge memory allocation (3^19 ints is 4.6 GB)
    error_if(max_bag_size > 19, "max width too high, aborted");

    // trivial cases of n=0
    if (gr.n == 0) {
        result.optimal = true;

        if (recover_sol == Recovery::optimum_only) {
            result.status = Status::optimum_solved;

        } else {
            result.status = Status::set_solved;
        }

        result.info["optimum"] = std::to_string(0);

        return result;
    }

    // create peo and check chordality
    const std::vector<int> peo = peo_from_mcs(gr);
    if (!is_peo(gr, peo)) {
        result.status = Status::error;
        result.info["error"] ="graph is not chordal";
        return result;
    }

    // build the clique tree
    const CliqueTree tree = build_clique_tree(gr, peo);

    // check for max size, as at high width, int would overflow and memory would run out
    if (tree.width + 1 > max_bag_size) {
        result.status = Status::oom;
        result.info["omega"] = std::to_string(tree.width + 1);
        return result;
    }

    Helper helper;

    // calculate powers of 3 beforehand
    helper.pow3.assign(tree.width + 2, 1);
    for (int i = 1; i < static_cast<int>(helper.pow3.size()); ++i) {
        helper.pow3[i] = helper.pow3[i - 1] * 3;
    }

    // look for the children
    std::vector<std::vector<int>> children(gr.n);
    for (int v = 0; v < gr.n; ++v) {
        if (tree.parent[v] != -1) children[tree.parent[v]].push_back(v);
    }

    // create each node's tables
    std::vector<Table> tables(gr.n);

    // run the algorithm
    for (const int v : tree.peo) {
        Table t;
        if (children[v].empty()) {
            // leaf, so build it
            t = helper.empty_t;
            for (const int x : tree.bag[v]) {
                t = introduce(t, x, helper);
            }
        } else {
            // lift first child
            t = lift(children[v][0], v, tree, tables, helper);

            // join the other children tables (i > 0)
            for (std::size_t i = 1; i < children[v].size(); ++i) {
                t = join(t, lift(children[v][i], v, tree, tables, helper), helper);
            }
        }

        // save the resulting table
        tables[v] = std::move(t);
    }

    int optimum = 0;
    for (int v = 0; v < gr.n; ++v) {
        if (tree.parent[v] == -1) {
            optimum += forget(tables[v], v, helper).cost[0];
            error_if(optimum >= Helper::INF, "error, tree DP found no optimum");
        }
    }

    if (recover_sol == Recovery::set) {
        result.ds = recover_solution(gr, tree, tables, children, helper);
        error_if(static_cast<int>(result.ds.size()) != optimum, "mismatch in the set size and optimum");
        result.status = Status::set_solved;
    } else {
        result.status = Status::optimum_solved;
        result.info["result"] = "solution not recovered";
    }

    result.info["optimum"] = std::to_string(optimum);
    result.optimal = true;


    return result;
}
