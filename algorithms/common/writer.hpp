#pragma once
#include <algorithm>
#include <iosfwd>
#include <iostream>
#include <map>
#include <vector>

#include "utils.hpp"

inline void write_gr(std::ostream& out, const int n,
              std::vector<std::pair<int,int>> edges,
              const std::map<std::string, std::string>& meta,       // -> "c meta k=v ..."
              const std::vector<Interval>* intervals = nullptr) {   // -> "c interval v l r"
    // converting metadata to comments to be done later: TODO

    error_if((intervals != nullptr) && (static_cast<int>(intervals->size()) != n),"mismatch between the number of vertices and intervals");

    // order edges
    for (auto& [u, v] : edges) {
        if (u > v) std::swap(u, v);
    }
    std::ranges::sort(edges);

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
