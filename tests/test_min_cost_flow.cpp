// Unit tests for FlowNetwork::bellmanFord / augment and the min-cost flow
// allocators A4 (LinkMinCostFlowAllocator) and A3 (LinkLexicographicFlowAllocator)
// Expected values are worked out by hand, from data/sample/README.md, or by a
// brute-force oracle that tries every possible allocation of small instances
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "algorithms/FlowNetwork.h"
#include "algorithms/LinkGreedyAllocator.h"
#include "algorithms/LinkLexicographicFlowAllocator.h"
#include "algorithms/LinkMaxFlowAllocator.h"
#include "algorithms/LinkMinCostFlowAllocator.h"
#include "io/SampleLoader.h"
#include "test_harness.h"

#ifndef RELIEFROUTE_SOURCE_DIR
#define RELIEFROUTE_SOURCE_DIR "."
#endif

namespace {

LoadedData sample(const std::string& name) {
    return SampleLoader().load(std::string(RELIEFROUTE_SOURCE_DIR) + "/data/sample/" + name);
}

void addSite(LoadedData& d, int id, int demand, double urgency) {
    d.sites.emplace_back(id, "Site " + std::to_string(id), demand, urgency, 0.0, 0.0);
}
void addDepot(LoadedData& d, int id, int supply) {
    d.depots.emplace_back(id, "Depot " + std::to_string(id), supply, 0.0, 0.0);
}

// Sum of units x urgency of the receiving site
double value(const AllocationResult& r, const LoadedData& d) {
    double v = 0.0;
    for (const auto& a : r.shipments()) {
        for (const auto& s : d.sites) {
            if (s.id() == a.siteId) v += a.units * s.urgency();
        }
    }
    return v;
}

long long unitsOn(const AllocationResult& r, int depotId, int siteId) {
    long long total = 0;
    for (const auto& a : r.shipments()) {
        if (a.depotId == depotId && a.siteId == siteId) total += a.units;
    }
    return total;
}

// Every shipment on a real link within capacity; supply and demand respected
void checkFeasible(const LoadedData& d, const AllocationResult& r) {
    for (const auto& a : r.shipments()) {
        bool found = false;
        for (const auto& link : d.links) {
            if (link.depotId == a.depotId && link.siteId == a.siteId) {
                found = true;
                CHECK(a.units <= link.capacity);
            }
        }
        CHECK(found);
    }
    for (const auto& dep : d.depots) {
        long long out = 0;
        for (const auto& a : r.shipments()) if (a.depotId == dep.id()) out += a.units;
        CHECK(out <= dep.supply());
    }
    for (const auto& s : d.sites) {
        long long in = 0;
        for (const auto& a : r.shipments()) if (a.siteId == s.id()) in += a.units;
        CHECK(in <= s.demand());
    }
}

bool near(double a, double b) { return a - b < 1e-6 && b - a < 1e-6; }

// ---------- FlowNetwork::bellmanFord / augment ----------

/* 1. Normal: two routes s -> a -> t (cost 5) and s -> b -> t (cost 1);
   Bellman-Ford picks the cheaper one, augment pushes its bottleneck (2) */
void testBellmanFordPicksCheapestPath() {
    FlowNetwork net(4);  // 0 = s, 1 = a, 2 = b, 3 = t
    const int sa = net.addEdge(0, 1, 5, 5);
    const int sb = net.addEdge(0, 2, 2, 1);
    net.addEdge(1, 3, 5, 0);
    net.addEdge(2, 3, 5, 0);
    const FlowNetwork::PathResult p = net.bellmanFord(0, 3);
    CHECK(p.reachable);
    CHECK_EQ(p.cost, 1LL);
    CHECK_EQ(net.augment(0, 3), 2);
    CHECK_EQ(net.flowOn(sb), 2);
    CHECK_EQ(net.flowOn(sa), 0);
    // b is now full: the next cheapest path is through a
    const FlowNetwork::PathResult q = net.bellmanFord(0, 3);
    CHECK(q.reachable);
    CHECK_EQ(q.cost, 5LL);
}

// 2. Negative costs are handled (the reason Dijkstra is not enough)
void testBellmanFordNegativeCost() {
    FlowNetwork net(4);
    net.addEdge(0, 1, 1, 2);
    net.addEdge(1, 3, 1, -10);  // s -> 1 -> t costs -8
    net.addEdge(0, 2, 1, 0);
    net.addEdge(2, 3, 1, -3);   // s -> 2 -> t costs -3
    const FlowNetwork::PathResult p = net.bellmanFord(0, 3);
    CHECK(p.reachable);
    CHECK_EQ(p.cost, -8LL);
}

// 3. No path: not reachable, cost 0, and augment refuses
void testBellmanFordUnreachable() {
    FlowNetwork net(3);
    net.addEdge(0, 1, 4, 0);
    const FlowNetwork::PathResult p = net.bellmanFord(0, 2);
    CHECK(!p.reachable);
    CHECK_EQ(p.cost, 0LL);
    CHECK_THROWS(net.augment(0, 2), std::logic_error);
}

// 4. Invalid use: augment with no stored path, or twice on one path; bad nodes
void testAugmentAndArgumentErrors() {
    FlowNetwork net(2);
    net.addEdge(0, 1, 3, 0);
    CHECK_THROWS(net.augment(0, 1), std::logic_error);    // no bellmanFord yet
    CHECK(net.bellmanFord(0, 1).reachable);
    CHECK_EQ(net.augment(0, 1), 3);
    CHECK_THROWS(net.augment(0, 1), std::logic_error);    // path already used
    CHECK_THROWS(net.bellmanFord(0, 0), std::invalid_argument);
    CHECK_THROWS(net.bellmanFord(0, 5), std::out_of_range);
}

// 5. A negative-cost cycle reachable from s is reported, not looped on forever
void testNegativeCycleDetected() {
    FlowNetwork net(4);
    net.addEdge(0, 1, 1, 0);
    net.addEdge(1, 2, 1, -2);
    net.addEdge(2, 1, 1, -2);  // 1 -> 2 -> 1 costs -4
    net.addEdge(2, 3, 1, 0);
    CHECK_THROWS(net.bellmanFord(0, 3), std::logic_error);
}

// ---------- allocators ----------

/* 6. Motivating example: the urgency optimum ships A -> Y and B -> X:
   2 kits, value 10 + 9 = 19 (greedy A1 gets only 10) */
void testMotivating() {
    const LoadedData d = sample("motivating");
    for (const AllocationResult& r :
         {LinkMinCostFlowAllocator().allocate(d), LinkLexicographicFlowAllocator().allocate(d)}) {
        CHECK_EQ(r.totalUnits(), 2LL);
        CHECK_EQ(unitsOn(r, 1, 2), 1LL);  // A -> Y
        CHECK_EQ(unitsOn(r, 2, 1), 1LL);  // B -> X
        CHECK(near(value(r, d), 19.0));
        checkFeasible(d, r);
    }
    CHECK_EQ(LinkMinCostFlowAllocator().allocate(d).methodId(), std::string("A4"));
    CHECK_EQ(LinkLexicographicFlowAllocator().allocate(d).methodId(), std::string("A3"));
}

/* 7. basic/: supply 18 < demand 23. Best value: X (urgency 10) gets its 10,
   Y (urgency 9) gets the other 8, Z (urgency 4) nothing: 100 + 72 = 172 */
void testBasicByHand() {
    const LoadedData d = sample("basic");
    const AllocationResult r = LinkMinCostFlowAllocator().allocate(d);
    CHECK_EQ(r.totalUnits(), 18LL);
    CHECK(near(value(r, d), 172.0));
    long long toZ = unitsOn(r, 1, 3) + unitsOn(r, 2, 3);
    CHECK_EQ(toZ, 0LL);
    checkFeasible(d, r);
}

/* 8. Optimality on every sample: A4 is never below A1 or A2 in value, and A3
   delivers exactly as many kits as A2 (both are maximum flows) */
void testNeverWorseThanA1A2() {
    for (const char* name : {"basic", "motivating", "invalid", "large"}) {
        const LoadedData d = sample(name);
        const AllocationResult a1 = LinkGreedyAllocator().allocate(d);
        const AllocationResult a2 = LinkMaxFlowAllocator().allocate(d);
        const AllocationResult a3 = LinkLexicographicFlowAllocator().allocate(d);
        const AllocationResult a4 = LinkMinCostFlowAllocator().allocate(d);
        CHECK(value(a4, d) >= value(a1, d) - 1e-6);
        CHECK(value(a4, d) >= value(a2, d) - 1e-6);
        CHECK_EQ(a3.totalUnits(), a2.totalUnits());
        CHECK(value(a3, d) >= value(a2, d) - 1e-6);
        checkFeasible(d, a3);
        checkFeasible(d, a4);
    }
}

/* 9. Brute-force oracle on 300 random small instances (2 depots, 3 sites, up
   to 6 links, capacities 0-2): try EVERY integer flow on the links, keep the
   feasible ones, and compare
     A4 value  == best value of all feasible allocations
     A3 kits   == most kits of all feasible allocations
     A3 value  == best value among the allocations with the most kits */
void testBruteForceOracle() {
    std::uint32_t seed = 12345;
    auto rnd = [&seed](int bound) {  // fixed-seed LCG: same instances every run
        seed = seed * 1103515245u + 12345u;
        return static_cast<int>((seed >> 16) % static_cast<std::uint32_t>(bound));
    };
    for (int trial = 0; trial < 300; ++trial) {
        LoadedData d;
        for (int i = 1; i <= 2; ++i) addDepot(d, i, rnd(4));
        for (int j = 1; j <= 3; ++j) addSite(d, j, rnd(4), 1 + rnd(9));
        for (int i = 1; i <= 2; ++i)
            for (int j = 1; j <= 3; ++j)
                if (rnd(3) != 0) d.links.push_back({i, j, rnd(3)});

        // Enumerate every flow vector f[k] in [0, cap_k]
        const std::size_t L = d.links.size();
        std::vector<int> f(L, 0);
        double bestValue = 0.0;
        long long bestKits = 0;
        double bestValueAtBestKits = 0.0;
        while (true) {
            bool ok = true;
            for (const auto& dep : d.depots) {
                int out = 0;
                for (std::size_t k = 0; k < L; ++k) if (d.links[k].depotId == dep.id()) out += f[k];
                ok = ok && out <= dep.supply();
            }
            for (const auto& s : d.sites) {
                int in = 0;
                for (std::size_t k = 0; k < L; ++k) if (d.links[k].siteId == s.id()) in += f[k];
                ok = ok && in <= s.demand();
            }
            if (ok) {
                long long kits = 0;
                double v = 0.0;
                for (std::size_t k = 0; k < L; ++k) {
                    kits += f[k];
                    v += f[k] * d.sites[d.links[k].siteId - 1].urgency();
                }
                if (v > bestValue) bestValue = v;
                if (kits > bestKits || (kits == bestKits && v > bestValueAtBestKits)) {
                    if (kits > bestKits) bestValueAtBestKits = v;
                    bestKits = kits;
                    if (v > bestValueAtBestKits) bestValueAtBestKits = v;
                }
            }
            std::size_t k = 0;  // next vector, like counting in mixed radix
            while (k < L && f[k] == d.links[k].capacity) f[k++] = 0;
            if (k == L) break;
            ++f[k];
        }

        const AllocationResult a4 = LinkMinCostFlowAllocator().allocate(d);
        const AllocationResult a3 = LinkLexicographicFlowAllocator().allocate(d);
        CHECK(near(value(a4, d), bestValue));
        CHECK_EQ(a3.totalUnits(), bestKits);
        CHECK(near(value(a3, d), bestValueAtBestKits));
        checkFeasible(d, a4);
        checkFeasible(d, a3);
    }
}

// 10. Empty data and no links: no crash, nothing ships
void testEmptyAndNoLinks() {
    CHECK_EQ(LinkMinCostFlowAllocator().allocate(LoadedData{}).totalUnits(), 0LL);
    LoadedData d;
    addSite(d, 1, 5, 3.0);
    addDepot(d, 1, 5);
    CHECK_EQ(LinkMinCostFlowAllocator().allocate(d).totalUnits(), 0LL);
    CHECK_EQ(LinkLexicographicFlowAllocator().allocate(d).totalUnits(), 0LL);
}

// 11. Invalid input is rejected before any work
void testInvalidInputThrows() {
    LoadedData dupDepot;
    addSite(dupDepot, 1, 1, 1.0);
    addDepot(dupDepot, 1, 1);
    addDepot(dupDepot, 1, 2);
    CHECK_THROWS(LinkMinCostFlowAllocator().allocate(dupDepot), std::invalid_argument);

    LoadedData unknownSite;
    addSite(unknownSite, 1, 1, 1.0);
    addDepot(unknownSite, 1, 1);
    unknownSite.links.push_back({1, 99, 1});
    CHECK_THROWS(LinkMinCostFlowAllocator().allocate(unknownSite), std::invalid_argument);

    LoadedData negativeCap;
    addSite(negativeCap, 1, 1, 1.0);
    addDepot(negativeCap, 1, 1);
    negativeCap.links.push_back({1, 1, -1});
    CHECK_THROWS(LinkLexicographicFlowAllocator().allocate(negativeCap), std::invalid_argument);

    LoadedData dupLink;
    addSite(dupLink, 1, 1, 1.0);
    addDepot(dupLink, 1, 1);
    dupLink.links.push_back({1, 1, 1});
    dupLink.links.push_back({1, 1, 1});
    CHECK_THROWS(LinkMinCostFlowAllocator().allocate(dupLink), std::invalid_argument);
}

/* 12. Larger input: large/ (200 sites, 20 depots, 400 links). A3 delivers the
   maximum 3990 kits like A2; A4's value is at least A1's and A2's */
void testLarge() {
    const LoadedData d = sample("large");
    const AllocationResult a3 = LinkLexicographicFlowAllocator().allocate(d);
    const AllocationResult a4 = LinkMinCostFlowAllocator().allocate(d);
    CHECK_EQ(a3.totalUnits(), 3990LL);
    CHECK(value(a4, d) >= value(LinkGreedyAllocator().allocate(d), d) - 1e-6);
    checkFeasible(d, a4);
}

/* 13. Stop rules. With link-only data every path ends on a site -> sink arc
   (cost -urgency < 0), so A3 and A4 give the same allocation on the samples;
   they differ once paths can cost >= 0 (travel times). Check the rules directly:
   A4 stops on a non-negative path, A3 keeps going while any path is left */
struct A4Probe : LinkMinCostFlowAllocator {
    using LinkMinCostFlowAllocator::shouldStop;
};
struct A3Probe : LinkLexicographicFlowAllocator {
    using LinkLexicographicFlowAllocator::shouldStop;
};
void testStopRules() {
    const A4Probe a4;
    const A3Probe a3;
    CHECK(a4.shouldStop(false, 0));
    CHECK(a4.shouldStop(true, 0));       // boundary: no gain -> stop
    CHECK(a4.shouldStop(true, 7));
    CHECK(!a4.shouldStop(true, -1));
    CHECK(a3.shouldStop(false, 0));
    CHECK(!a3.shouldStop(true, 0));
    CHECK(!a3.shouldStop(true, 7));      // one more kit beats urgency value
    CHECK(!a3.shouldStop(true, -1));
}

}  // namespace

void runMinCostFlowTests() {
    RUN_TEST(testBellmanFordPicksCheapestPath);
    RUN_TEST(testBellmanFordNegativeCost);
    RUN_TEST(testBellmanFordUnreachable);
    RUN_TEST(testAugmentAndArgumentErrors);
    RUN_TEST(testNegativeCycleDetected);
    RUN_TEST(testMotivating);
    RUN_TEST(testBasicByHand);
    RUN_TEST(testNeverWorseThanA1A2);
    RUN_TEST(testBruteForceOracle);
    RUN_TEST(testEmptyAndNoLinks);
    RUN_TEST(testInvalidInputThrows);
    RUN_TEST(testLarge);
    RUN_TEST(testStopRules);
}
