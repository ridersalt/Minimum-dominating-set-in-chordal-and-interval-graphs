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
inline graph parse_gr(std::istream& in) {
    if (!in) throw std::runtime_error("error reading input");

    int n = 0;
    long long m = 0;
    bool headerFound = false;
    long long lineN = 0;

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

        // comment
        if (line[0] == 'c') continue;

        std::istringstream entry(line);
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

    error_if(edges.size() != static_cast<size_t>(m),"error reading edges");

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

    return graph;
}

// Convenience wrapper: opens the file and adds the path to error messages
inline graph parse_gr_file(const std::filesystem::path& path) {
    std::ifstream in(path);
    error_if(!in, "cannot open file: " + path.string());
    try {
        return parse_gr(in);
    } catch (const std::runtime_error& e) {
        throw std::runtime_error(path.string() + ": " + e.what());
    }
}