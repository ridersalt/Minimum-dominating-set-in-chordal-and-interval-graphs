// Unit tests for the table operations of the clique-tree DP
// (algorithms/solvers/clique_tree_DP/dp_utils.hpp) and the two recovery helpers
// (algorithms/solvers/clique_tree_DP/DP_solution_recovery.h).
//
// AI-generated: created with Claude Code (Claude Opus 5.5) on 2026-12-01.
// See AI_tests.md ([G4]).
//
// Labels per bag vertex: WAIT = 0 (not in D, not dominated yet), DOM = 1 (not in D,
// dominated), IN = 2 (in D). A state is the base-3 number of the labels, digit i
// belonging to the i-th smallest vertex of the table.
//
// introduce:
// 1. Worked example from the explanation: introduce a, then b into the empty table.
// 2. Leaf tables: introducing all vertices of a clique X (random order) into the empty
//    table must give, for every state, the minimum |D| over D subset of X with that
//    labelling (brute force over all subsets); vertex list sorted; order of
//    introduction does not matter.
// 3. Arbitrary input tables (random costs, INF entries, random vertex ids): result
//    equals a naive reference that decodes every state into a label vector.
// forget:
// 4. Worked example: forget a from the {a, b} table, then b (optimum of a-b is 1).
// 5. Leaf tables of a clique with one vertex forgotten: against brute force (the
//    forgotten vertex must be dominated); forgetting all vertices leaves one entry,
//    the optimum of the clique (1).
// 6. Arbitrary input tables against a naive reference; forgetting a vertex that is
//    not in the table, or from the empty table, is rejected.
// join:
// 7. Worked example: path a - v - b, join of the two lifted child tables over {v},
//    then forget v gives the optimum 1.
// 8. Two subtrees sharing a clique X, each with private vertices adjacent to all of
//    X (built with introduce/forget): every entry of the joined table equals brute
//    force over all subsets of the combined graph.
// 9. Arbitrary input tables against a naive reference; tables over different vertex
//    lists are rejected.
// recovery:
// 10. split_join on arbitrary tables: for every finite state of join(a, b) the
//     returned pair (p, l) is finite in a and b, combines into that state by the
//     join rules, and a[p] + b[l] - #IN equals the joined cost; an INF target is
//     rejected.
// 11. find_child_state on arbitrary child tables, lifted like the DP does (forget
//     the child, introduce the missing parent-bag vertices in random order): for
//     every finite lifted state the returned child state t is finite, the child is
//     not WAIT in t, and lifting t alone (with the naive reference) gives exactly
//     that state at exactly the lifted cost; an INF lifted state is rejected.
// Exit code 0 if all checks pass, 1 otherwise.

#include "../algorithms/solvers/clique_tree_DP/clique_tree_DP.hpp"

#include <algorithm>
#include <iostream>
#include <random>
#include <string>
#include <tuple>
#include <vector>

namespace {

int failed = 0;
int passed = 0;

void report(bool ok, const std::string& name, const std::string& detail = "") {
    if (ok) {
        ++passed;
    } else {
        ++failed;
        std::cout << "FAIL  " << name << (detail.empty() ? "" : ": " + detail) << "\n";
    }
}

constexpr int W = Helper::WAIT, D = Helper::DOM, I = Helper::IN, INF = Helper::INF;

Helper make_helper(int max_vertices) {
    Helper h;
    h.pow3.assign(max_vertices + 2, 1);
    for (int i = 1; i < static_cast<int>(h.pow3.size()); ++i) h.pow3[i] = h.pow3[i - 1] * 3;
    return h;
}

// Independent encoding, so a bug in Helper::digit cannot hide a bug in introduce.
std::vector<int> decode(int s, int k) {
    std::vector<int> labels(k);
    for (int i = 0; i < k; ++i) { labels[i] = s % 3; s /= 3; }
    return labels;
}

int encode(const std::vector<int>& labels) {
    int s = 0;
    for (int i = static_cast<int>(labels.size()) - 1; i >= 0; --i) s = s * 3 + labels[i];
    return s;
}

std::string show(const std::vector<int>& labels) {
    std::string out = "(";
    for (std::size_t i = 0; i < labels.size(); ++i) out += (i ? "," : "") + std::string(1, "WDI"[labels[i]]);
    return out + ")";
}

// Leaf table of a clique X with nothing below it: for each D subset of X the labels
// are IN for D, DOM for the rest if D is non-empty (clique), WAIT otherwise.
std::vector<int> brute_force_leaf(int k) {
    std::vector<int> cost(encode(std::vector<int>(k, I)) + 1, INF);
    for (int mask = 0; mask < (1 << k); ++mask) {
        std::vector<int> labels(k);
        for (int i = 0; i < k; ++i) labels[i] = (mask >> i & 1) ? I : (mask ? D : W);
        const int s = encode(labels);
        cost[s] = std::min(cost[s], __builtin_popcount(mask));
    }
    return cost;
}

// Naive introduce: decode each state, apply the rules on label vectors.
Table naive_introduce(const Table& t, int x) {
    const int k = static_cast<int>(t.vertices.size());
    Table out;
    out.vertices = t.vertices;
    const int j = static_cast<int>(std::lower_bound(out.vertices.begin(), out.vertices.end(), x) - out.vertices.begin());
    out.vertices.insert(out.vertices.begin() + j, x);
    int size = 1;
    for (int i = 0; i <= k; ++i) size *= 3;
    out.cost.assign(size, INF);
    for (int s = 0; s < static_cast<int>(t.cost.size()); ++s) {
        if (t.cost[s] >= INF) continue;
        std::vector<int> labels = decode(s, k);
        const bool has_in = std::find(labels.begin(), labels.end(), I) != labels.end();

        std::vector<int> not_in = labels;
        not_in.insert(not_in.begin() + j, has_in ? D : W);
        out.cost[encode(not_in)] = std::min(out.cost[encode(not_in)], t.cost[s]);

        std::vector<int> in = labels;
        for (int& l : in) if (l == W) l = D;
        in.insert(in.begin() + j, I);
        out.cost[encode(in)] = std::min(out.cost[encode(in)], t.cost[s] + 1);
    }
    return out;
}

// Leaf table of a clique X after forgetting the vertex at index f: minimum |D| over
// D subset of X such that X[f] is in D or dominated (D non-empty), labels of the
// others as in brute_force_leaf.
std::vector<int> brute_force_leaf_forgotten(int k, int f) {
    std::vector<int> cost(encode(std::vector<int>(k - 1, I)) + 1, INF);
    for (int mask = 1; mask < (1 << k); ++mask) {  // mask 0: X[f] stays undominated
        std::vector<int> labels;
        for (int i = 0; i < k; ++i)
            if (i != f) labels.push_back((mask >> i & 1) ? I : D);
        const int s = encode(labels);
        cost[s] = std::min(cost[s], __builtin_popcount(mask));
    }
    return cost;
}

// Naive forget: decode each state, drop it if x is WAIT, otherwise remove x's label.
Table naive_forget(const Table& t, int x) {
    const int k = static_cast<int>(t.vertices.size());
    const int i = static_cast<int>(std::find(t.vertices.begin(), t.vertices.end(), x) - t.vertices.begin());
    Table out;
    out.vertices = t.vertices;
    out.vertices.erase(out.vertices.begin() + i);
    int size = 1;
    for (int j = 0; j < k - 1; ++j) size *= 3;
    out.cost.assign(size, INF);
    for (int s = 0; s < static_cast<int>(t.cost.size()); ++s) {
        if (t.cost[s] >= INF) continue;
        std::vector<int> labels = decode(s, k);
        if (labels[i] == W) continue;
        labels.erase(labels.begin() + i);
        out.cost[encode(labels)] = std::min(out.cost[encode(labels)], t.cost[s]);
    }
    return out;
}

// Naive join: decode both states; IN must match on both sides; otherwise DOM if
// dominated on either side, WAIT if on neither; IN vertices are counted once.
Table naive_join(const Table& a, const Table& b) {
    const int k = static_cast<int>(a.vertices.size());
    Table out;
    out.vertices = a.vertices;
    out.cost.assign(a.cost.size(), INF);
    for (int sa = 0; sa < static_cast<int>(a.cost.size()); ++sa) {
        if (a.cost[sa] >= INF) continue;
        for (int sb = 0; sb < static_cast<int>(b.cost.size()); ++sb) {
            if (b.cost[sb] >= INF) continue;
            const std::vector<int> la = decode(sa, k), lb = decode(sb, k);
            std::vector<int> labels(k);
            int ins = 0;
            bool ok = true;
            for (int i = 0; i < k && ok; ++i) {
                if ((la[i] == I) != (lb[i] == I)) ok = false;
                else if (la[i] == I) { labels[i] = I; ++ins; }
                else labels[i] = (la[i] == D || lb[i] == D) ? D : W;
            }
            if (!ok) continue;
            const int s = encode(labels);
            out.cost[s] = std::min(out.cost[s], a.cost[sa] + b.cost[sb] - ins);
        }
    }
    return out;
}

// Graph for test 8: a clique X = {0..k-1} plus private vertices, each adjacent to
// all of X and to nothing else. Brute force over all subsets D: for each labelling of
// X (IN = in D, DOM = not in D but a neighbour is, WAIT = neither) the smallest |D|
// that dominates every private vertex.
std::vector<int> brute_force_clique_with_private(int k, int privates) {
    const int n = k + privates;
    std::vector<int> cost(encode(std::vector<int>(k, I)) + 1, INF);
    for (int mask = 0; mask < (1 << n); ++mask) {
        const int in_x = mask & ((1 << k) - 1);
        bool private_ok = true;
        bool private_in_d = false;
        for (int p = k; p < n; ++p) {
            const bool in = mask >> p & 1;
            private_in_d |= in;
            if (!in && in_x == 0) private_ok = false;  // p's neighbours are exactly X
        }
        if (!private_ok) continue;
        std::vector<int> labels(k);
        for (int i = 0; i < k; ++i)
            labels[i] = (in_x >> i & 1) ? I : ((in_x != 0 || private_in_d) ? D : W);
        const int s = encode(labels);
        cost[s] = std::min(cost[s], __builtin_popcount(mask));
    }
    return cost;
}

// Table over X = {0..k-1} for a subtree holding `privates` private vertices with the
// given ids (each adjacent to all of X): introduce X, then for each private vertex
// introduce and forget it.
Table subtree_with_private(int k, const std::vector<int>& private_ids, const Helper& h) {
    Table t = h.empty_t;
    for (int x = 0; x < k; ++x) t = introduce(t, x, h);
    for (int p : private_ids) t = forget(introduce(t, p, h), p, h);
    return t;
}

// Lift like the DP does: forget the child, then introduce every vertex of the
// parent bag that is missing (in the given order).
template <typename Forget, typename Introduce>
Table lift_with(const Table& child_table, int child, const std::vector<int>& parent_bag, Forget fg, Introduce in) {
    Table t = fg(child_table, child);
    for (int x : parent_bag)
        if (!std::binary_search(t.vertices.begin(), t.vertices.end(), x)) t = in(t, x);
    return t;
}

// Random table over `vertices` (sorted) with costs 0..19, about a third INF.
Table random_table(const std::vector<int>& vertices, std::mt19937& rng) {
    Table t;
    t.vertices = vertices;
    int size = 1;
    for (std::size_t i = 0; i < vertices.size(); ++i) size *= 3;
    t.cost.resize(size);
    for (int& c : t.cost) c = (rng() % 3 == 0) ? INF : static_cast<int>(rng() % 20);
    return t;
}

// `count` distinct random ids in 0..range-1.
std::vector<int> distinct_ids(int count, int range, std::mt19937& rng) {
    std::vector<int> ids;
    while (static_cast<int>(ids.size()) < count) {
        const int id = static_cast<int>(rng() % range);
        if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
    }
    return ids;
}

// True if f throws (used for inputs that must be rejected).
template <typename F>
bool throws(F f) {
    try {
        f();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

// Compares two tables entry by entry; reports the first difference.
void check_equal(const Table& got, const Table& expected, const std::string& name) {
    if (got.vertices != expected.vertices) {
        report(false, name + " (vertex list)");
        return;
    }
    if (got.cost.size() != expected.cost.size()) {
        report(false, name + " (table size)",
               std::to_string(got.cost.size()) + " entries, expected " + std::to_string(expected.cost.size()));
        return;
    }
    for (std::size_t s = 0; s < got.cost.size(); ++s) {
        if (got.cost[s] != expected.cost[s]) {
            const auto label = show(decode(static_cast<int>(s), static_cast<int>(got.vertices.size())));
            const auto value = [](int c) { return c >= INF ? std::string("INF") : std::to_string(c); };
            report(false, name + " (entries)",
                   "state " + label + " is " + value(got.cost[s]) + ", expected " + value(expected.cost[s]));
            return;
        }
    }
    report(true, name);
}

} // namespace

int main() {
    const Helper h = make_helper(10);

    // --- 1. Worked example: introduce a = 3, then b = 7 ----------------------------------
    {
        const Table ab = introduce(introduce(h.empty_t, 3, h), 7, h);
        Table expected;
        expected.vertices = {3, 7};
        expected.cost.assign(9, INF);
        expected.cost[encode({W, W})] = 0;
        expected.cost[encode({D, I})] = 1;
        expected.cost[encode({I, D})] = 1;
        expected.cost[encode({I, I})] = 2;
        check_equal(ab, expected, "worked example {a, b}");
    }

    std::mt19937 rng(20261201);

    // --- 2. Leaf tables of a clique against brute force -----------------------------------
    for (int t = 0; t < 500; ++t) {
        const int k = static_cast<int>(rng() % 8);  // 0..7 vertices
        std::vector<int> ids;
        while (static_cast<int>(ids.size()) < k) {
            const int id = static_cast<int>(rng() % 50);
            if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
        }
        Table table = h.empty_t;
        for (int id : ids) table = introduce(table, id, h);  // random order

        Table expected;
        expected.vertices = ids;
        std::sort(expected.vertices.begin(), expected.vertices.end());
        expected.cost = brute_force_leaf(k);
        check_equal(table, expected, "leaf table #" + std::to_string(t) + " (k=" + std::to_string(k) + ")");
    }

    // --- 3. Arbitrary input tables against the naive reference ---------------------------
    for (int t = 0; t < 2000; ++t) {
        const int k = static_cast<int>(rng() % 7);  // 0..6 vertices before the introduce
        Table input;
        while (static_cast<int>(input.vertices.size()) < k + 1) {
            const int id = static_cast<int>(rng() % 30);
            if (std::find(input.vertices.begin(), input.vertices.end(), id) == input.vertices.end())
                input.vertices.push_back(id);
        }
        const int x = input.vertices.back();  // the vertex to introduce, at a random position
        input.vertices.pop_back();
        std::sort(input.vertices.begin(), input.vertices.end());
        input.cost.resize(h.pow3[k]);
        for (int& c : input.cost) c = (rng() % 3 == 0) ? INF : static_cast<int>(rng() % 20);

        check_equal(introduce(input, x, h), naive_introduce(input, x),
                    "arbitrary table #" + std::to_string(t) + " (k=" + std::to_string(k) + ")");
    }

    // --- introduce rejects a vertex that is already in the table --------------------------
    report(throws([&] { introduce(introduce(h.empty_t, 4, h), 4, h); }),
           "introducing a vertex twice is rejected");

    // --- 4. forget: worked example -----------------------------------------------------------
    {
        const Table ab = introduce(introduce(h.empty_t, 3, h), 7, h);
        const Table b = forget(ab, 3, h);
        Table expected;
        expected.vertices = {7};
        expected.cost = {INF, 1, 1};  // (W), (D), (I)
        check_equal(b, expected, "forget a from {a, b}");

        Table expected_none;
        expected_none.cost = {1};
        check_equal(forget(b, 7, h), expected_none, "forget a, then b: optimum of a-b is 1");
    }

    // --- 5. forget: leaf tables of a clique against brute force -----------------------------
    for (int t = 0; t < 500; ++t) {
        const int k = 1 + static_cast<int>(rng() % 7);  // 1..7 vertices
        std::vector<int> ids;
        while (static_cast<int>(ids.size()) < k) {
            const int id = static_cast<int>(rng() % 50);
            if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
        }
        Table table = h.empty_t;
        for (int id : ids) table = introduce(table, id, h);
        std::sort(ids.begin(), ids.end());
        const int f = static_cast<int>(rng() % k);
        const std::string name = "leaf table #" + std::to_string(t) + " (k=" + std::to_string(k) + ")";

        Table expected;
        expected.vertices = ids;
        expected.vertices.erase(expected.vertices.begin() + f);
        expected.cost = brute_force_leaf_forgotten(k, f);
        check_equal(forget(table, ids[f], h), expected, name + ", one vertex forgotten");

        // forget everything in random order: one entry left, the optimum of a clique
        std::vector<int> rest = ids;
        std::shuffle(rest.begin(), rest.end(), rng);
        for (int id : rest) table = forget(table, id, h);
        report(table.vertices.empty() && table.cost == std::vector<int>{1}, name + ", all forgotten: single entry 1");
    }

    // --- 6. forget: arbitrary input tables against the naive reference ----------------------
    for (int t = 0; t < 2000; ++t) {
        const int k = 1 + static_cast<int>(rng() % 7);  // 1..7 vertices before the forget
        Table input;
        while (static_cast<int>(input.vertices.size()) < k) {
            const int id = static_cast<int>(rng() % 30);
            if (std::find(input.vertices.begin(), input.vertices.end(), id) == input.vertices.end())
                input.vertices.push_back(id);
        }
        std::sort(input.vertices.begin(), input.vertices.end());
        input.cost.resize(h.pow3[k]);
        for (int& c : input.cost) c = (rng() % 3 == 0) ? INF : static_cast<int>(rng() % 20);
        const int x = input.vertices[rng() % k];

        check_equal(forget(input, x, h), naive_forget(input, x),
                    "forget, arbitrary table #" + std::to_string(t) + " (k=" + std::to_string(k) + ")");
    }
    {
        const Table table = introduce(introduce(h.empty_t, 3, h), 7, h);
        for (const int missing : {0, 5, 99})
            report(throws([&] { forget(table, missing, h); }),
                   "forgetting vertex " + std::to_string(missing) + " (not in {3, 7}) is rejected");
        report(throws([&] { forget(h.empty_t, 3, h); }), "forgetting from the empty table is rejected");
    }

    // --- 7. join: worked example, path a - v - b (a = 1, v = 5, b = 9) ----------------------
    {
        const Table from_a = forget(introduce(introduce(h.empty_t, 1, h), 5, h), 1, h);
        const Table from_b = forget(introduce(introduce(h.empty_t, 9, h), 5, h), 9, h);
        const Table joined = join(from_a, from_b, h);
        Table expected;
        expected.vertices = {5};
        expected.cost = {INF, 2, 1};  // (W), (D), (I)
        check_equal(joined, expected, "join, path a-v-b");

        Table expected_root;
        expected_root.cost = {1};
        check_equal(forget(joined, 5, h), expected_root, "join, path a-v-b, then forget v: optimum 1");
    }

    // --- 8. join: two subtrees sharing a clique, against brute force -----------------------
    for (int t = 0; t < 300; ++t) {
        const int k = static_cast<int>(rng() % 5);               // |X| = 0..4
        const int left = static_cast<int>(rng() % 4);            // private vertices per side
        const int right = static_cast<int>(rng() % 4);
        std::vector<int> left_ids, right_ids;
        for (int p = 0; p < left; ++p) left_ids.push_back(k + p);
        for (int p = 0; p < right; ++p) right_ids.push_back(k + left + p);
        const std::string name = "join, clique of " + std::to_string(k) + " with " + std::to_string(left) +
                                 " + " + std::to_string(right) + " private vertices #" + std::to_string(t);

        const Table a = subtree_with_private(k, left_ids, h);
        const Table b = subtree_with_private(k, right_ids, h);
        Table expected;
        for (int x = 0; x < k; ++x) expected.vertices.push_back(x);
        expected.cost = brute_force_clique_with_private(k, left + right);
        check_equal(join(a, b, h), expected, name);
    }

    // --- 9. join: arbitrary input tables against the naive reference ------------------------
    for (int t = 0; t < 1000; ++t) {
        const int k = static_cast<int>(rng() % 6);  // 0..5 vertices
        Table a, b;
        while (static_cast<int>(a.vertices.size()) < k) {
            const int id = static_cast<int>(rng() % 30);
            if (std::find(a.vertices.begin(), a.vertices.end(), id) == a.vertices.end()) a.vertices.push_back(id);
        }
        std::sort(a.vertices.begin(), a.vertices.end());
        b.vertices = a.vertices;
        for (Table* table : {&a, &b}) {
            table->cost.resize(h.pow3[k]);
            for (int& c : table->cost) c = (rng() % 3 == 0) ? INF : static_cast<int>(rng() % 20);
        }
        check_equal(join(a, b, h), naive_join(a, b),
                    "join, arbitrary tables #" + std::to_string(t) + " (k=" + std::to_string(k) + ")");
    }
    {
        const Table ab = introduce(introduce(h.empty_t, 3, h), 7, h);
        const Table ac = introduce(introduce(h.empty_t, 3, h), 8, h);
        report(throws([&] { join(ab, ac, h); }), "join of tables over different vertex lists is rejected");
    }

    // --- 10. split_join: every finite joined state is explained -----------------------------
    for (int t = 0; t < 1000; ++t) {
        const int k = static_cast<int>(rng() % 6);  // 0..5 vertices
        std::vector<int> vertices = distinct_ids(k, 30, rng);
        std::sort(vertices.begin(), vertices.end());
        const Table a = random_table(vertices, rng);
        const Table b = random_table(vertices, rng);
        const Table joined = join(a, b, h);
        const std::string name = "split_join, arbitrary tables #" + std::to_string(t) + " (k=" + std::to_string(k) + ")";

        bool ok = true;
        std::string detail;
        int inf_target = -1;
        for (int s = 0; s < static_cast<int>(joined.cost.size()) && ok; ++s) {
            if (joined.cost[s] >= INF) {
                inf_target = s;
                continue;
            }
            int p = -1, l = -1;
            try {
                std::tie(p, l) = split_join(a, b, joined, s, h);
            } catch (const std::exception& e) {
                ok = false;
                detail = "state " + show(decode(s, k)) + ": exception " + e.what();
                break;
            }
            if (p < 0 || p >= static_cast<int>(a.cost.size()) || l < 0 || l >= static_cast<int>(b.cost.size()) ||
                a.cost[p] >= INF || b.cost[l] >= INF) {
                ok = false;
                detail = "state " + show(decode(s, k)) + ": returned pair out of range or INF";
                break;
            }
            // combine p and l with the join rules (independent of the solver code)
            const std::vector<int> la = decode(p, k), lb = decode(l, k);
            std::vector<int> labels(k);
            int ins = 0;
            for (int i = 0; i < k && ok; ++i) {
                if ((la[i] == I) != (lb[i] == I)) ok = false;
                else if (la[i] == I) { labels[i] = I; ++ins; }
                else labels[i] = (la[i] == D || lb[i] == D) ? D : W;
            }
            if (!ok || encode(labels) != s || a.cost[p] + b.cost[l] - ins != joined.cost[s]) {
                ok = false;
                detail = "state " + show(decode(s, k)) + ": pair " + show(la) + " + " + show(lb) +
                         " does not give it at cost " + std::to_string(joined.cost[s]);
            }
        }
        report(ok, name, detail);
        if (inf_target != -1)
            report(throws([&] { split_join(a, b, joined, inf_target, h); }), name + ", INF target is rejected");
    }

    // --- 11. find_child_state: every finite lifted state is explained ------------------------
    for (int t = 0; t < 1000; ++t) {
        // child table over {c} + shared; parent bag = shared + introduced (c not in it).
        // A real child shares at least its parent with the parent bag.
        const int shared_count = 1 + static_cast<int>(rng() % 3);  // 1..3
        const int intro_count = static_cast<int>(rng() % 3);       // 0..2
        const std::vector<int> ids = distinct_ids(1 + shared_count + intro_count, 30, rng);
        const int c = ids[0];
        std::vector<int> child_vertices(ids.begin(), ids.begin() + 1 + shared_count);
        std::vector<int> parent_bag(ids.begin() + 1, ids.end());
        std::sort(child_vertices.begin(), child_vertices.end());
        std::shuffle(parent_bag.begin(), parent_bag.end(), rng);
        const Table child_table = random_table(child_vertices, rng);
        const std::string name = "find_child_state #" + std::to_string(t) + " (shared " +
                                 std::to_string(shared_count) + ", introduced " + std::to_string(intro_count) + ")";

        const Table lifted = lift_with(child_table, c, parent_bag,
                                       [&](const Table& x, int v) { return forget(x, v, h); },
                                       [&](const Table& x, int v) { return introduce(x, v, h); });
        const int ci = static_cast<int>(std::find(child_vertices.begin(), child_vertices.end(), c) - child_vertices.begin());
        const int kc = static_cast<int>(child_vertices.size());
        const int kl = static_cast<int>(lifted.vertices.size());

        bool ok = true;
        std::string detail;
        int inf_state = -1;
        for (int s = 0; s < static_cast<int>(lifted.cost.size()); ++s) {
            if (lifted.cost[s] >= INF) {
                inf_state = s;
                continue;
            }
            int found = -1;
            try {
                found = find_child_state(child_table, c, lifted, s, h);
            } catch (const std::exception& e) {
                ok = false;
                detail = "lifted state " + show(decode(s, kl)) + ": exception " + e.what();
                break;
            }
            if (found < 0 || found >= static_cast<int>(child_table.cost.size()) || child_table.cost[found] >= INF) {
                ok = false;
                detail = "lifted state " + show(decode(s, kl)) + ": returned state out of range or INF";
                break;
            }
            if (decode(found, kc)[ci] == W) {
                ok = false;
                detail = "lifted state " + show(decode(s, kl)) + ": child is WAIT in " + show(decode(found, kc));
                break;
            }
            // lift the single entry `found` with the naive reference
            Table single;
            single.vertices = child_vertices;
            single.cost.assign(child_table.cost.size(), INF);
            single.cost[found] = child_table.cost[found];
            const Table single_lifted = lift_with(single, c, parent_bag, naive_forget, naive_introduce);
            if (single_lifted.cost[s] != lifted.cost[s]) {
                ok = false;
                detail = "lifted state " + show(decode(s, kl)) + " (cost " + std::to_string(lifted.cost[s]) +
                         ") is not reached from child state " + show(decode(found, kc));
                break;
            }
        }
        report(ok, name, detail);
        if (inf_state != -1)
            report(throws([&] { find_child_state(child_table, c, lifted, inf_state, h); }),
                   name + ", INF lifted state is rejected");
    }

    std::cout << passed << "/" << (passed + failed) << " tree DP checks passed\n";
    return failed == 0 ? 0 : 1;
}
