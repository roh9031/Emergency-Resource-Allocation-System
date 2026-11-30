#include "algorithms/MinHeap.h"

#include <stdexcept>
#include <utility>

// Time O(1) space O(1)
bool MinHeap::empty() const { return items_.empty(); }
int MinHeap::size() const { return static_cast<int>(items_.size()); }

// Time O(1) space O(1)
bool MinHeap::before(const Entry& a, const Entry& b) {
    if (a.key != b.key) {
        return a.key < b.key;
    }
    return a.value < b.value;
}

/* Pseudocode
   append the entry at the end, then siftUp from there
   Time O(log n) space O(1) amortized */
void MinHeap::push(double key, int value) {
    items_.push_back({key, value});
    siftUp(static_cast<int>(items_.size()) - 1);
}

// Time O(1) space O(1)
const MinHeap::Entry& MinHeap::top() const {
    if (items_.empty()) {
        throw std::out_of_range("MinHeap::top: heap is empty");
    }
    return items_[0];
}

/* Pseudocode
   result = slot 0; move the last entry into slot 0; siftDown(0)
   Time O(log n) space O(1) */
MinHeap::Entry MinHeap::pop() {
    if (items_.empty()) {
        throw std::out_of_range("MinHeap::pop: heap is empty");
    }
    const Entry result = items_[0];
    items_[0] = items_.back();
    items_.pop_back();
    if (!items_.empty()) {
        siftDown(0);
    }
    return result;
}

/* Pseudocode
   while i is not the root and items[i] comes before its parent:
       swap with the parent, i = parent
   Time O(log n) (one step per level) space O(1) */
void MinHeap::siftUp(int i) {
    while (i > 0) {
        const int parent = (i - 1) / 2;
        if (!before(items_[i], items_[parent])) {
            break;
        }
        std::swap(items_[i], items_[parent]);
        i = parent;
    }
}

/* Pseudocode
   loop: smallest = whichever of i, 2i+1, 2i+2 comes first
         if smallest == i stop, else swap and continue from smallest
   Time O(log n) space O(1) */
void MinHeap::siftDown(int i) {
    const int n = static_cast<int>(items_.size());
    while (true) {
        int smallest = i;
        const int left = 2 * i + 1;
        const int right = left + 1;
        if (left < n && before(items_[left], items_[smallest])) {
            smallest = left;
        }
        if (right < n && before(items_[right], items_[smallest])) {
            smallest = right;
        }
        if (smallest == i) {
            return;
        }
        std::swap(items_[i], items_[smallest]);
        i = smallest;
    }
}
