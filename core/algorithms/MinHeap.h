/* Binary min-heap of (key, value) pairs, written for Dijkstra (no
 std::priority_queue in graded code). Stored as an array where the children
 of slot i are 2i+1 and 2i+2, so the smallest key is always in slot 0.
 Ties on key are broken by the smaller value, so results are deterministic.
 Dijkstra uses it with "lazy deletion": a node may be pushed again with a
 smaller key, and the stale entry is skipped when it is popped */
#pragma once

#include <vector>

class MinHeap {
public:
    struct Entry {
        double key;  // e.g. travel time so far
        int value;   // e.g. node id
    };

    // Time O(1) space O(1)
    bool empty() const;
    int size() const;

    // Adds an entry. Time O(log n) space O(1) amortized
    void push(double key, int value);

    // Smallest entry. Throws std::out_of_range if empty. Time O(1) space O(1)
    const Entry& top() const;

    // Removes and returns the smallest entry. Throws std::out_of_range if
    // empty. Time O(log n) space O(1)
    Entry pop();

private:
    // true if a should be above b in the heap. Time O(1) space O(1)
    static bool before(const Entry& a, const Entry& b);
    void siftUp(int i);
    void siftDown(int i);

    std::vector<Entry> items_;
};
