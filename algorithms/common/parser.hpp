#pragma once
#include "graph.hpp"
#include "utils.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <stdexcept>

// takes a .gr graph (PACE CHALLENGE 2025 format) and transforms it into a CSR format
inline std::pair<graph, std::vector<Interval>> parse_gr(std::istream& in, bool interval = false) {
    if (!in) throw std::runtime_error("error reading input");
    std::vector<Interval> intervals;
    std::vector<bool> seen;

    int n = 0;
    long long m = 0;
    bool headerFound = false;
    long long lineN = 0;
    std::string meta_type;
    std::string meta;
    int meta_value;
    double meta_d;

    std::vector<std::pair<int,int>> edges;
    std::vector<int> deg;
    std::vector<int> offsets;
    std::vector<int> neighbors;

    graph graph;

    std::string line;
    while (std::getline(in, line)) {
        // remove tailing \r
        if (!line.empty() && line.back() == '\r') line.pop_back();

        // line counter
        lineN++;

        // empty line
        if ( line.empty() ) continue; // throw std::runtime_error("empty line detected, line " + std::to_string(i))

        std::istringstream entry(line);
        // comment
        if (line[0] == 'c') {
            std::string c;
            error_if(!(entry >> c) || c != "c","comment format wrong, line " + std::to_string(lineN));
            if (entry >> meta_type) {
                // handle interval
                if(meta_type == "interval") {
                    if (!interval) continue;
                    int v, l, r;

                    // interval read before header
                    error_if(!headerFound, "interval line before header, line " + std::to_string(lineN));

                    error_if(!(entry >> v >> l >> r),"l and r not integers, line " + std::to_string(lineN));
                    error_if(v < 1 || v > n, "naming error, line " + std::to_string(lineN));
                    error_if(seen[v-1], "duplicate interval name detected, line " + std::to_string(lineN));
                    error_if(l < 0 || r < 0, "negative interval bounds read, line " + std::to_string(lineN));
                    error_if(l > r, "l shouldn't be higher than r, line " + std::to_string(lineN));
                    error_if(!(entry >> std::ws).eof(),"each interval should consist of 3 values, line " + std::to_string(lineN));

                    // add interval
                    seen[v-1] = true;
                    intervals[v-1] = {.l = l, .r = r};
                }
                // parse meta
                else if(meta_type == "source") {
                    std::getline(entry >> std::ws, meta);
                    error_if(meta.empty(), "error while reading source, line " + std::to_string(lineN));
                    error_if(graph.file_source.has_value(), "duplicate source, line " + std::to_string(lineN));
                    graph.file_source = meta;
                }
                else if(meta_type == "class") {
                    error_if(!(entry >> meta), "error while reading class, line " + std::to_string(lineN));
                    error_if(graph.file_class.has_value(), "duplicate class, line " + std::to_string(lineN));
                    if(meta == "chordal") {
                        graph.file_class = "chordal";
                    } else if(meta == "interval") {
                        graph.file_class = "interval";
                    }else if(meta == "non-chordal") {
                        graph.file_class = "non-chordal";
                    } else error_if(true, "unrecognized class, line " + std::to_string(lineN));
                    error_if(!(entry >> std::ws).eof(),"class format wrong, line " + std::to_string(lineN));
                }
                else if(meta_type == "omega") {
                    error_if(!(entry >> meta_value), "error while reading omega, line " + std::to_string(lineN));
                    error_if(graph.file_omega.has_value(), "duplicate omega, line " + std::to_string(lineN));
                    graph.file_omega = meta_value;
                    error_if(meta_value < 0, "negative omega value, line " + std::to_string(lineN));
                    error_if(!(entry >> std::ws).eof(),"omega format wrong, line " + std::to_string(lineN));
                }
                else if(meta_type == "gamma") {
                    error_if(!(entry >> meta_value), "error while reading gamma, line " + std::to_string(lineN));
                    error_if(graph.file_gamma.has_value(), "duplicate gamma, line " + std::to_string(lineN));
                    graph.file_gamma = meta_value;
                    error_if(meta_value < 0, "negative gamma value, line " + std::to_string(lineN));
                    error_if(!(entry >> std::ws).eof(),"gamma format wrong, line " + std::to_string(lineN));
                }
                else if(meta_type == "k") {
                    error_if(!(entry >> meta_value), "error while reading k, line " + std::to_string(lineN));
                    error_if(graph.k.has_value(), "duplicate k, line " + std::to_string(lineN));
                    graph.k = meta_value;
                    error_if(meta_value < 0, "negative k value, line " + std::to_string(lineN));
                    error_if(!(entry >> std::ws).eof(),"k format wrong, line " + std::to_string(lineN));
                }
                else if(meta_type == "r") {
                    error_if(!(entry >> meta_d), "error while reading r, line " + std::to_string(lineN));
                    error_if(graph.r.has_value(), "duplicate r, line " + std::to_string(lineN));
                    graph.r = meta_d;
                    error_if(meta_d < 0.0 || meta_d > 1.0, "erroneous r value, line " + std::to_string(lineN));
                    error_if(!(entry >> std::ws).eof(),"r format wrong, line " + std::to_string(lineN));
                }
                else if (meta_type == "seed") {
                    std::uint64_t seed;
                    error_if(!(entry >> seed), "error while reading seed, line " + std::to_string(lineN));
                    error_if(graph.gen_seed.has_value(), "duplicate seed, line " + std::to_string(lineN));
                    graph.gen_seed = seed;
                    error_if(!(entry >> std::ws).eof(),"seed format wrong, line " + std::to_string(lineN));
                }
            }
            continue;
        }

        if (line[0] == 'p') {
            // more than one header
            error_if (headerFound == true, "multiple headers, line " + std::to_string(lineN));

            // read header
            std::string p, ds;
            error_if(!(entry >> p >> ds >> n >> m) || ds != "ds" || p != "p","header format wrong, line " + std::to_string(lineN));

            error_if(!(entry >> std::ws).eof(),"header format wrong, line " + std::to_string(lineN));

            // ngative vertices or edges
            error_if(n < 0 || m < 0, "negative numbers read, line " + std::to_string(lineN));

            // offsets vector
            offsets.resize(n + 1, 0);

            // neighbors vector
            neighbors.resize(2 * m);

            // edges vector
            edges.reserve(m);

            // degrees of the vertices
            deg.resize(n, 0);

            // intervals vector
            if (interval) {
                intervals.resize(n);
                seen.resize(n, false);
            }

            headerFound = true;
            continue;
        }

        // edge read before header
        error_if(!headerFound, "edge line before haeder, line " + std::to_string(lineN));

        int u, v;

        error_if(!(entry >> u >> v),"u and v not integers, line " + std::to_string(lineN));
        error_if(!(entry >> std::ws).eof(),"each edge should consist of 2 vertices, line " + std::to_string(lineN));
        error_if(u < 1 || v < 1,"u and v can't be less than 1, line " + std::to_string(lineN));
        error_if(u > n || v > n,"u and v can't be more than n, line " + std::to_string(lineN));
        error_if(u == v,"u and v can't be the same, line " + std::to_string(lineN));

        --u; --v; // convert from 1 indexed to 0 indexed

        edges.emplace_back(u, v);
        ++deg[u]; ++deg[v];
    }

    error_if(!headerFound,"no header detected");

    error_if(graph.file_gamma && *graph.file_gamma > n, "gamma must not be higher than n");
    error_if(graph.file_omega && *graph.file_omega > n, "omega must not be higher than n");

    error_if(edges.size() != static_cast<size_t>(m),"error reading edges");

    for (int i = 0; i < seen.size(); i++) {
        error_if(!seen[i], "missing interval " + std::to_string(i+1));
    }

    // fill in offsets
    for (int i = 0; i < n; i++) offsets[i + 1] = offsets[i] + deg[i];

    // fill the neighbors vector
    std::vector<int> pos(offsets.begin(), offsets.end() - 1);
    for (auto [x, y] : edges) {
        neighbors[pos[x]++] = y;
        neighbors[pos[y]++] = x;
    }

    // sort the neighbor sublists
    for (int i = 0; i < n; i++) {
        auto b = neighbors.begin() + offsets[i], e = neighbors.begin() + offsets[i + 1];
        std::sort(b, e);
        error_if(std::adjacent_find(b, e) != e, "duplicate edge detected");
    }


    // load the graph
    graph.n = n; graph.m = m;
    graph.offsets = std::move(offsets);
    graph.neighbors = std::move(neighbors);

    return {graph, intervals};
}

// Convenience wrapper: opens the file and adds the path to error messages
inline std::pair<graph, std::vector<Interval>> parse_gr_file(const std::filesystem::path& path, bool interval = false) {
    std::ifstream in(path);
    error_if(!in, "cannot open file: " + path.string());
    try {
        return parse_gr(in, interval);
    } catch (const std::runtime_error& e) {
        throw std::runtime_error(path.string() + ": " + e.what());
    }
}