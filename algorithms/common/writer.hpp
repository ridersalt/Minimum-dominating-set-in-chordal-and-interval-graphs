#pragma once
#include <algorithm>
#include <iosfwd>
#include <iostream>
#include <map>
#include <set>
#include <vector>

#include "utils.hpp"
#include "solution.hpp"
#include "options.hpp"

inline void write_gr(std::ostream& out, const int n,
              std::vector<std::pair<int,int>> edges,
              const std::map<std::string, std::string>& meta,
              const std::vector<Interval>* intervals = nullptr) {
    error_if((intervals != nullptr) && (static_cast<int>(intervals->size()) != n),"mismatch between the number of vertices and intervals");

    // order edges
    for (auto& [u, v] : edges) {
        if (u > v) std::swap(u, v);
    }
    std::ranges::sort(edges);

    if (!meta.empty()) {
        if (meta.contains("git_commit")) out << "c git_commit " << meta.at("git_commit") << "\n";
        if (meta.contains("source")) out << "c source " << meta.at("source") << "\n";
        if (meta.contains("class")) out << "c class " << meta.at("class") << "\n";
        if (meta.contains("omega")) out << "c omega " << meta.at("omega") << "\n";
        if (meta.contains("seed")) out << "c seed " << meta.at("seed") << "\n";
        if (meta.contains("n")) out << "c n " << meta.at("n") << "\n";
        if (meta.contains("k")) out << "c k " << meta.at("k") << "\n";
        if (meta.contains("r")) out << "c r " << meta.at("r") << "\n";
        if (meta.contains("peo")) out << "c peo " << meta.at("peo") << "\n";

        // set to avoid repetition
        static const std::set<std::string> written = {"git_commit", "source", "class", "omega", "seed", "n", "k", "r", "peo"};
        // print out any other meta data
        for (const auto& [key, value] : meta) {
            if (!written.contains(key)) out << "c " << key << " " << value << "\n";
        }
    }

    // header
    out << "p ds " << n << " " << edges.size() << "\n";

    // edges
    for (auto [first, second] : edges) {
        out << first+1 << " " << second+1 << "\n";
    }

    // write the intervals as comments at the end
    if (intervals != nullptr) {
        for (int v = 0; v < n; ++v) {
            out << "c interval " << v + 1 << " " << (*intervals)[v].l << " " << (*intervals)[v].r << "\n";
        }
    }

    error_if(!out, "error while writing .gr output");
}

inline void write_interval_gr(std::ostream& out,
                              const std::vector<Interval>& intervals,
                              const std::map<std::string, std::string>& meta) {
    const auto edges = interval_edges(intervals);
    write_gr(out, static_cast<int>(intervals.size()), edges, meta, &intervals);
}

inline void write_solution(std::ostream& out, const graph& gr, const solution& result, const std::string& checker_result,
    const std::vector<std::string>& log, const std::chrono::duration<double> duration,
    const double memory, const Options& opt, const std::string& git_commit) {
    if (opt.verbose) {
        // print the solver and status
        out << "c built from commit: " << git_commit << "\n";
        if (gr.file_source) {
            out << "c source " << gr.file_source.value() << "\n";
            if (gr.k) out << ";n=" << gr.n << ";k=" << gr.k.value();
            if (gr.r) out << ";n=" << gr.n << ";r=" << gr.r.value();
            out << "\n";
        }
        out << "c solver: " << to_string(result.solver) << "\n";
        out << "c status: " << to_string(result.status) << "\n";
        out << "c optimal: " << (result.optimal ? "true" : "false") << "\n";
        if (result.omega) {
            out << "c the graph is chordal"<< "\n";
            out << "c omega: " << *result.omega << "\n";
        } else out << "c the graph isn't chordal"<< "\n";
        out << "c duration: " << duration.count() << " s\n";
        out << "c memory peak: " << memory << "MiB\n";
        out << "c options:\n";
        out << "c - instance: " << opt.instance << "\n";
        out << "c - seed: " << opt.seed << "\n";
        if (opt.time_limit_s) out << "c - time limit:  " << *opt.time_limit_s << " s\n";
        if (opt.max_iterations) out << "c - iteration limit:  " << *opt.max_iterations << "\n";
        out << "c - max bag: " << opt.max_bag << "\n";
        out << "c - recover: " << (opt.recover ? "true" : "false") << "\n";

        // print additional data
        if (!result.info.empty()) {
            for (const auto &[first, second] : result.info) {
                out << "c info: " << first << " : " << second << "\n";
            }
        }
    }

    // print check result
    if (checker_result == "true") out << "c dominating: true\n";
    else if (checker_result == "false") out << "c dominating: false\n";
    else if (result.status == Status::optimum_solved) {
        out << "c dominating: unknown, no set returned\n";
    } else out << "c dominating: unknown, checker didn't run\n";

    // print undominated vertices if they exist
    if (!log.empty()) {
        for (const std::string& entry : log) out << "c " << entry << "\n";
    }

    // print solution
    if (result.status == Status::set_solved || !result.ds.empty()) {
        if (result.optimum) out << "c optimum: " << std::to_string(*result.optimum) << "\n";
        out << "c set size:" << "\n";
        out << std::to_string(result.ds.size()) << "\n";
    } else if (result.optimum) out << "c optimum: " << std::to_string(*result.optimum) << "\n";

    if (!result.ds.empty()) {
        out << "c set vertices:" << "\n";
        for (const auto & entry : result.ds) {
            out << std::to_string(entry+1) << "\n";
        }
    }
}
