// Unit tests for Dijkstra (core/algorithms/Dijkstra.h)
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "algorithms/Dijkstra.h"
#include "io/DimacsGraphReader.h"
#include "test_harness.h"

#ifndef RELIEFROUTE_SOURCE_DIR
#define RELIEFROUTE_SOURCE_DIR "."
#endif

namespace {

RoadGraph tiny() {
    const std::string dir = std::string(RELIEFROUTE_SOURCE_DIR) + "/data/sample/roads/";
    return DimacsGraphReader().read(dir + "tiny.gr", dir + "tiny.co");
}

// 1. Normal: tiny.gr is 1 <-> 2 (60 s), 2 <-> 3 (120 s), 3 -> 4 (30 s)
void testTinyFromFirstNode() {
    const std::vector<double> m = Dijkstra::run(tiny(), 0);
    CHECK_EQ(static_cast<int>(m.size()), 4);
    CHECK_EQ(m[0], 0.0);
    CHECK_EQ(m[1], 1.0);
    CHECK_EQ(m[2], 3.0);
    CHECK_EQ(m[3], 3.5);
}

// 2. Boundary: the one-way 3 -> 4 means node 4 reaches nothing; a one-node graph
void testOneWayAndSingleNode() {
    const std::vector<double> m = Dijkstra::run(tiny(), 3);
    CHECK_EQ(m[3], 0.0);
    CHECK(std::isinf(m[0]) && std::isinf(m[1]) && std::isinf(m[2]));
    CHECK_EQ(Dijkstra::run(RoadGraph(1), 0)[0], 0.0);
}

// 3. Closed roads are skipped: closing 2-3 cuts 3 and 4 off from 1;
//    a shorter path that is closed falls back to the longer open one
void testClosedRoads() {
    RoadGraph g = tiny();
    CHECK_EQ(g.closeRoad(1, 2), 2);
    const std::vector<double> m = Dijkstra::run(g, 0);
    CHECK_EQ(m[1], 1.0);
    CHECK(std::isinf(m[2]) && std::isinf(m[3]));

    RoadGraph h(3);
    h.addArc(0, 2, 60);   // direct, 1 min
    h.addArc(0, 1, 120);  // detour, 2 + 2 min
    h.addArc(1, 2, 120);
    CHECK_EQ(Dijkstra::run(h, 0)[2], 1.0);
    h.closeRoad(0, 2);
    CHECK_EQ(Dijkstra::run(h, 0)[2], 4.0);
    h.reopenAll();
    CHECK_EQ(Dijkstra::run(h, 0)[2], 1.0);
}

// 4. Invalid: source outside 0..n-1
void testBadSource() {
    const RoadGraph g = tiny();
    CHECK_THROWS(Dijkstra::run(g, -1), std::out_of_range);
    CHECK_THROWS(Dijkstra::run(g, 4), std::out_of_range);
}

// 5. Against Bellman-Ford (relax every arc n-1 times) on pseudo-random graphs
//    with parallel arcs and some closed roads
void testMatchesBellmanFord() {
    unsigned state = 777;
    auto next = [&state](int mod) {
        state = state * 1103515245u + 12345u;
        return static_cast<int>((state >> 16) % static_cast<unsigned>(mod));
    };
    for (int trial = 0; trial < 20; ++trial) {
        const int n = 2 + next(30);
        RoadGraph g(n);
        const int arcs = next(4 * n);
        for (int i = 0; i < arcs; ++i) {
            const int u = next(n), v = next(n);
            if (u != v) {
                g.addArc(u, v, 1 + next(600));
            }
        }
        for (int i = 0; i < 3; ++i) {
            g.closeRoad(next(n), next(n));
        }
        const int source = next(n);
        std::vector<double> bf(n, Dijkstra::unreachable());
        bf[source] = 0.0;
        for (int round = 0; round + 1 < n; ++round) {
            for (int u = 0; u < n; ++u) {
                for (const RoadArc& a : g.arcsFrom(u)) {
                    if (a.open && bf[u] + a.seconds < bf[a.to]) {
                        bf[a.to] = bf[u] + a.seconds;
                    }
                }
            }
        }
        const std::vector<double> m = Dijkstra::run(g, source);
        for (int v = 0; v < n; ++v) {
            const double expected = bf[v] / 60.0;
            CHECK(m[v] == expected || std::fabs(m[v] - expected) < 1e-9);
        }
    }
}

}  // namespace

void runDijkstraTests() {
    RUN_TEST(testTinyFromFirstNode);
    RUN_TEST(testOneWayAndSingleNode);
    RUN_TEST(testClosedRoads);
    RUN_TEST(testBadSource);
    RUN_TEST(testMatchesBellmanFord);
}
