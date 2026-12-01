#pragma once
#include <sstream>
#include <istream>
#include <string>
#include <vector>
#include <stdexcept>
#include <utility>

inline std::pair<bool, std::vector<std::string>> check_dominance(std::istream& in, const std::vector<int>& dset) {
    bool dominating = true;
    std::vector<bool> in_ds;
    std::vector<bool> dominated;
    std::vector<std::string> log;
    int n = -1;
    int m;

    std::string line;
    while (std::getline(in, line)) {
        if ( line.empty() ) continue;

        // comment
        if (line[0] == 'c') continue;

        std::istringstream entry(line);
        if (line[0] == 'p') {
            // read header
            std::string p, ds;
            entry >> p >> ds >> n >> m;

            in_ds.resize(n,false);
            dominated.resize(n,false);
            for (const int dominant : dset) {
                if (dominant < 0 || dominant >= n) throw std::runtime_error("invalid vertex");
                if (in_ds[dominant]) throw std::runtime_error("duplicate vertex");
                in_ds[dominant] = true;
            }

            continue;
        }

        if (n < 0) throw std::runtime_error("no header");

        int u, v;

        if (!(entry >> u >> v) || u < 1 || u > n || v < 1 || v > n) throw std::runtime_error("incorrect vertex labels");

        u--; v--;

        if (in_ds[u]) dominated[v] = true;
        if (in_ds[v]) dominated[u] = true;
    }

    if (n < 0) throw std::runtime_error("no header");

    for (int u = 0; u < n; ++u) {
        if (!in_ds[u] && !dominated[u]) {
            dominating = false;
            log.push_back("vertex " + std::to_string(u + 1) + " is not dominated");
        }
    }

    return {dominating, log};
}
