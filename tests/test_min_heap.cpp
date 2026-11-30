// Unit tests for MinHeap (core/algorithms/MinHeap.h)
#include <stdexcept>
#include <vector>

#include "algorithms/MinHeap.h"
#include "test_harness.h"

namespace {

// 1. Normal: entries come out smallest key first
void testPopsInKeyOrder() {
    MinHeap h;
    const double keys[] = {5.0, 1.0, 4.0, 2.0, 3.0};
    for (int i = 0; i < 5; ++i) {
        h.push(keys[i], i);
    }
    CHECK_EQ(h.size(), 5);
    CHECK_EQ(h.top().key, 1.0);
    for (double expected = 1.0; expected <= 5.0; expected += 1.0) {
        CHECK_EQ(h.pop().key, expected);
    }
    CHECK(h.empty());
}

// 2. Boundary: equal keys come out by smaller value; one entry; reuse after empty
void testTiesAndSingle() {
    MinHeap h;
    h.push(2.0, 9);
    h.push(2.0, 3);
    h.push(2.0, 7);
    CHECK_EQ(h.pop().value, 3);
    CHECK_EQ(h.pop().value, 7);
    CHECK_EQ(h.pop().value, 9);
    h.push(0.0, 1);
    CHECK_EQ(h.size(), 1);
    CHECK_EQ(h.pop().value, 1);
    CHECK(h.empty());
}

// 3. Invalid: top or pop on an empty heap
void testEmptyThrows() {
    MinHeap h;
    CHECK_THROWS(h.top(), std::out_of_range);
    CHECK_THROWS(h.pop(), std::out_of_range);
}

// 4. Larger: 1000 pseudo-random keys (with repeats) mixed with pops come out sorted
void testManyKeys() {
    MinHeap h;
    unsigned state = 12345;
    for (int i = 0; i < 1000; ++i) {
        state = state * 1103515245u + 12345u;
        h.push(static_cast<double>((state >> 16) % 200), i);
        if (i % 7 == 0) {
            h.pop();  // pops in between must keep the heap valid
        }
    }
    double last = -1.0;
    int count = 0;
    while (!h.empty()) {
        const MinHeap::Entry e = h.pop();
        CHECK(e.key >= last);
        last = e.key;
        ++count;
    }
    CHECK_EQ(count, 1000 - 143);  // i = 0, 7, ..., 994 popped
}

}  // namespace

void runMinHeapTests() {
    RUN_TEST(testPopsInKeyOrder);
    RUN_TEST(testTiesAndSingle);
    RUN_TEST(testEmptyThrows);
    RUN_TEST(testManyKeys);
}
