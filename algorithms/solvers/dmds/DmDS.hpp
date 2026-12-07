#pragma once

#include <algorithm>
#include <cstdint>
#include <random>
#include <chrono>

#include "../greedy/greedy.hpp"
#include "../../common/graph.hpp"
#include "../../common/solution.hpp"
#include "../../common/utils.hpp"
#include "vertexset.hpp"

inline solution dmds(const graph& gr, StopCriterion stop_criterion, std::uint64_t seed = 1, double alpha = 0.5, int bms_t = 50) {
    solution result;
    std::vector<Improvement> improvements;

    error_if(!stop_criterion.max_iterations && !stop_criterion.time_limit_s, "dmds: no stop criterion");

    // iteration counter
    long long iter = 0;

    // random generator
    std::mt19937_64 rng(seed);

    // use the greedy strategy as base for improvement (with reduction activated)
    std::vector<int> ds = greedy(gr, true).ds;

    // frequency
    std::vector<int> freq(gr.n, 0);

    // dominating set
    VertexSet d_set(gr.n);
    for (const int v : ds) d_set.insert(v);
    // undominated vertices
    VertexSet ud_set(gr.n);

    // number of vertices dominating u
    std::vector<int> cover(gr.n, 0);
    for (const int u : ds) {
        for (const int v : gr.neighbors_of(u)) ++cover[v];
        ++cover[u];
    }

    // gain of each vertex (0 for now because everything is already dominated)
    std::vector<int> gain(gr.n, 0);

    // loss of each vertex
    std::vector<int> loss(gr.n);
    for (int const u : ds) {
        // only it dominates itself
        if (cover[u] == 1) ++loss[u];

        // increase loss of every neighbor only it dominates
        for (const int v : gr.neighbors_of(u)) {
            if (cover[v] == 1) ++loss[u];
        }

    }

    // to calculate age
    std::vector<long long> last_changed(gr.n, 0);
    auto age = [&](const int v) {
        return iter - last_changed[v];
    };

    // will contain the union of the closed neighborhood of undominated vertices
    std::vector<int>  candidates;
    std::vector<bool> is_candidate(gr.n, false);
    candidates.reserve(gr.n);

    //---------------lambda functions---------------

    // function to find the old dominator
    auto find_dominator = [&](const int w, const int except) {
        // it is its own dominator
        if (d_set.contains(w) && w != except) return w;

        // find the dominator from neighbors
        for (const int x : gr.neighbors_of(w))
            if (d_set.contains(x) && x != except) return x;
        return -1;
    };

    // function to add the vertex to the current solution
    auto add = [&](const int v) {
        // adding the vertex
        d_set.insert(v);

        // updating frequency and age
        ++freq[v];
        last_changed[v] = iter;

        // function to update domination state and cover of vertexes
        auto update = [&](const int w) {
            // the vertex cover increases
            ++cover[w];

            if (cover[w] == 1) {                   // w is newly dominated
                // remove from undominated set
                ud_set.erase(w);

                // w no longer counts itself as a gain
                --gain[w];

                // w no longer counts for its neighbors
                for (const int x : gr.neighbors_of(w)) --gain[x];

                // increase v's loss cause it's now the only one dominating w
                ++loss[v];

            } else if (cover[w] == 2) {            // w had exactly one dominator before v
                // find it
                const int u = find_dominator(w, v);

                // decrease its loss because now removing it doesn't un-dominate w anymore
                --loss[u];
            }
        };

        // update the gain and loss
        update(v);
        for (const int w : gr.neighbors_of(v)) update(w);
    };

    // function to remove the vertex to the current solution
    auto remove = [&](const int v) {
        // erase it
        d_set.erase(v);

        // update age
        last_changed[v] = iter;

        // function to update domination state and cover of vertexes
        auto update = [&](const int w) {
            // the vertex cover decreases
            --cover[w];

            if (cover[w] == 0) {                   // w lost its only dominator
                // add to undominated set
                ud_set.insert(w);

                // it counts itself as gain now
                ++gain[w];

                // increase the gain of its neighbors
                for (int const x : gr.neighbors_of(w)) ++gain[x];

                // remove the loss gained from being the only dominator
                --loss[v];
            } else if (cover[w] == 1) {            // exactly one dominator left
                // find it (no except here, so except value is -1 here)
                const int u = find_dominator(w, -1);

                // increase its loss because it's the only one dominating it now
                ++loss[u];
            }
        };

        // update the gain and loss
        update(v);
        for (const int w : gr.neighbors_of(v)) update(w);
    };

    // comparator 1 (best to remove)
    auto cmp1 = [&](const int a, const int b) {
        if (loss[a] != loss[b]) return loss[a] < loss[b];
        if (age(a) != age(b)) return age(a) > age(b);
        if (freq[a] != freq[b]) return freq[a] > freq[b];
        return a < b;
    };

    // comparator 2 (best to add)
    auto cmp2 = [&](const int a, const int b) {
        if (gain[a] != gain[b]) return gain[a] > gain[b];
        if (age(a) != age(b)) return age(a) > age(b);
        if (freq[a] != freq[b]) return freq[a] < freq[b];
        return a < b;
    };

    // bms implementation
    auto bms = [&]() {
        int best = -1;
        int counter = 0;
        while (counter < bms_t) {
            int random = d_set.at(std::uniform_int_distribution<int>(0, d_set.size()-1)(rng));
            if (best == -1 || cmp1(random, best)) best = random;
            counter++;
        }
        return best;
    };

    //----------------------------------------------

    // start time
    const auto start = std::chrono::steady_clock::now();

    // lambda to calculate time
    auto elapsed = [&] {
        const std::chrono::duration<double> d = std::chrono::steady_clock::now() - start;
        return d.count();
    };

    // improvement log
    Improvement base("start", 0, 0.0, static_cast<int>(ds.size()));
    improvements.push_back(base);

    bool loop = true;
    while (loop) {
        // 2 if (2-1) swap, 3 if (3-2) swap
        int rm_num = 1;

        /////////////////////////redundancy/////////////////////////

        if (ud_set.empty()) {
            // remove redundant vertices
            for (int i = 0; i < d_set.size(); ) {
                if (const int v = d_set.at(i); loss[v] == 0) remove(v);
                else i++;
            }

            // save the new solution if it is smaller
            if (d_set.size() < static_cast<int>(ds.size())) {
                ds = d_set.get_items();

                // improvement log
                const int new_size = static_cast<int>(ds.size());
                Improvement new_improvement("improvement",iter+1, elapsed(), new_size);
                improvements.push_back(new_improvement);
            }

            // catch for n = 0
            if (ds.empty()) break;

            // exit if 1 vertex is enough to dominate everything
            if (ds.size() == 1) break;

            // find the element with the lowest loss
            // tie breaking by higher age and then higher frequency and finally the smallest index
            auto it = std::ranges::min_element(d_set.get_items(), cmp1);

            // remove the item
            remove(*it);
        }

        /////////////////////////////u1/////////////////////////////

        // choose a random vertex from the dominant set and remove it (u1)
        if (!d_set.empty()) {
            int random = std::uniform_int_distribution<int>(0, d_set.size()-1)(rng);
            remove(d_set.at(random));
            rm_num = 2;
        }

        /////////////////////////////u2/////////////////////////////

        // (3-1) swap part 1
        if (std::uniform_real_distribution<double>(0.0, 1.0)(rng) < alpha && !d_set.empty()) {
            int v = bms();
            remove(v); // (u2)
            rm_num = 3;
        }

        /////////////////////////////w1/////////////////////////////

        // function to add to a set with no duplication
        candidates.clear();
        auto collect = [&](const int x) {
            if (!is_candidate[x]) { is_candidate[x] = true; candidates.push_back(x); }
        };

        // calculate the union of the closed neighborhood of undominated vertices
        for (const int u : ud_set.get_items()) {
            collect(u);
            for (const int x : gr.neighbors_of(u)) collect(x);
        }

        // find the element with the highest gain (w1)
        // tie breaking by higher age and then lowest frequency and finally the smallest index
        auto it1 = std::ranges::min_element(candidates, cmp2);

        // add it
        add(*it1);

        /////////////////////////////w2/////////////////////////////

        // (3-2) swap part 2(w2)
        if (!ud_set.empty() && rm_num == 3) {
            // find the element with the highest gain (w2)
            // tie breaking by higher age and then lowest frequency and finally the smallest index
            auto it2 = std::ranges::min_element(candidates, cmp2);

            add(*it2);
        }

        /////////////////////////////////////////////////////////////

        // reset is_candidate
        for (const int x : candidates) is_candidate[x] = false;

        // increase iteration count
        iter++;
        if (stop_criterion.max_iterations && iter >= *stop_criterion.max_iterations) break;
        if (stop_criterion.time_limit_s && elapsed() >= *stop_criterion.time_limit_s) break;
    }

    // improvement log
    const int end_size = static_cast<int>(ds.size());
    Improvement end("end", iter, elapsed(), end_size);
    improvements.push_back(end);

    result.improvements = std::move(improvements);

    // save the set
    result.ds = ds;

    // add info
    result.solver = Solver::dmds;
    result.status = Status::set_solved;
    result.info["iterations"] = std::to_string(iter);
    result.info["seed"] = std::to_string(seed);
    result.info["alpha"] = std::to_string(alpha);
    result.info["bms_t"] = std::to_string(bms_t);

    return result;
}