#pragma once
#include <vector>

// data structure to make remoing and adding items, also picking ones faster
// having the position enable use to remove items in O(1)
class VertexSet {
public:
    explicit VertexSet(const int n) : pos(n, -1) {}

    // function to check if the item is contained in the set without having to scan it
    bool contains(const int v) const { return pos[v] != -1; }
    int  size() const                { return static_cast<int>(items.size()); }
    bool empty() const               { return items.empty(); }
    int  at(const int i) const       { return items[i]; }            // for random picks
    const std::vector<int>& get_items() const { return items; }   // for scanning

    void insert(const int v) {
        if (contains(v)) return;
        pos[v] = size();
        items.push_back(v);
    }

    void erase(const int v) {
        if (!contains(v)) return;

        // take the last item of the set
        const int last = items.back();

        // move last into the erased item's spot
        const int i = pos[v];
        items[i] = last;
        pos[last] = i;

        // remove the item from the set
        items.pop_back();
        pos[v] = -1;
    }

private:
    // the items themselves
    std::vector<int> items;
    // their position in the set
    std::vector<int> pos;
};
