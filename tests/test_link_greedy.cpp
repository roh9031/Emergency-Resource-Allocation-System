// Unit tests for LinkGreedyAllocator (core/algorithms/LinkGreedyAllocator.h)
// Expected allocations worked out by hand from the greedy rule; the max-flow
// totals (A2) come from data/sample/README.md
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string>

#include "algorithms/LinkGreedyAllocator.h"
#include "algorithms/LinkMaxFlowAllocator.h"
#include "io/SampleLoader.h"
#include "test_harness.h"

#ifndef RELIEFROUTE_SOURCE_DIR
#define RELIEFROUTE_SOURCE_DIR "."
#endif

namespace {

void addSite(LoadedData& d, int id, int demand, double urgency) {
    d.sites.emplace_back(id, "Site " + std::to_string(id), demand, urgency, 0.0, 0.0);
}
void addDepot(LoadedData& d, int id, int supply) {
    d.depots.emplace_back(id, "Depot " + std::to_string(id), supply, 0.0, 0.0);
}
void addLink(LoadedData& d, int depotId, int siteId, int capacity) {
    d.links.push_back({depotId, siteId, capacity});
}

long long unitsOn(const AllocationResult& r, int depotId, int siteId) {
    long long total = 0;
    for (const auto& a : r.shipments()) {
        if (a.depotId == depotId && a.siteId == siteId) total += a.units;
    }
    return total;
}

long long unitsTo(const AllocationResult& r, int siteId) {
    long long total = 0;
    for (const auto& a : r.shipments()) {
        if (a.siteId == siteId) total += a.units;
    }
    return total;
}

// Every shipment uses a real link within capacity; depot / site totals stay
// within supply / demand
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
        CHECK(a.units > 0);
    }
    for (const auto& depot : d.depots) {
        long long out = 0;
        for (const auto& a : r.shipments()) {
            if (a.depotId == depot.id()) out += a.units;
        }
        CHECK(out <= depot.supply());
    }
    for (const auto& site : d.sites) {
        CHECK(unitsTo(r, site.id()) <= site.demand());
    }
}

LoadedData sample(const std::string& name) {
    return SampleLoader().load(std::string(RELIEFROUTE_SOURCE_DIR) + "/data/sample/" + name);
}

/* 1. Normal case, basic/: X (urgency 10) first takes 10 from A; Y (9) takes the
   2 left at A and 6 from B; Z (4) gets nothing. 18 = all supply, same as A2 */
void testBasicByHand() {
    const LoadedData d = sample("basic");
    const AllocationResult r = LinkGreedyAllocator().allocate(d);
    CHECK_EQ(r.methodId(), std::string("A1"));
    CHECK_EQ(r.totalUnits(), 18LL);
    CHECK_EQ(unitsOn(r, 1, 1), 10LL);  // A -> X
    CHECK_EQ(unitsOn(r, 1, 2), 2LL);   // A -> Y
    CHECK_EQ(unitsOn(r, 2, 2), 6LL);   // B -> Y
    CHECK_EQ(unitsTo(r, 3), 0LL);      // Z (least urgent) is left out
    checkFeasible(d, r);
}

/* 2. Motivating example: greedy ships A -> X first and never undoes it, so Y
   (reachable only from A) gets nothing: 1 kit where max flow (A2) gets 2 */
void testMotivatingGreedyFallsShort() {
    const LoadedData d = sample("motivating");
    const AllocationResult greedy = LinkGreedyAllocator().allocate(d);
    const AllocationResult maxFlow = LinkMaxFlowAllocator().allocate(d);
    CHECK_EQ(greedy.totalUnits(), 1LL);
    CHECK_EQ(unitsOn(greedy, 1, 1), 1LL);  // A -> X
    CHECK_EQ(unitsTo(greedy, 2), 0LL);     // Y stranded
    CHECK_EQ(maxFlow.totalUnits(), 2LL);
    checkFeasible(d, greedy);
}

// 3. Urgency decides who gets scarce supply: one depot, two sites, 5 kits
void testMostUrgentServedFirst() {
    LoadedData d;
    addSite(d, 1, 5, 2.0);  // low urgency, listed first
    addSite(d, 2, 5, 9.0);  // high urgency
    addDepot(d, 1, 5);
    addLink(d, 1, 1, 5);
    addLink(d, 1, 2, 5);
    const AllocationResult r = LinkGreedyAllocator().allocate(d);
    CHECK_EQ(unitsTo(r, 2), 5LL);
    CHECK_EQ(unitsTo(r, 1), 0LL);
}

// 4. Boundary: link capacity, not supply, limits a shipment; capacity 0 ships nothing
void testCapacityLimits() {
    LoadedData d;
    addSite(d, 1, 10, 5.0);
    addDepot(d, 1, 10);
    addDepot(d, 2, 10);
    addLink(d, 1, 1, 3);
    addLink(d, 2, 1, 0);
    const AllocationResult r = LinkGreedyAllocator().allocate(d);
    CHECK_EQ(unitsOn(r, 1, 1), 3LL);
    CHECK_EQ(unitsOn(r, 2, 1), 0LL);
    CHECK_EQ(r.shipments().size(), static_cast<std::size_t>(1));
}

// 5. Empty data and no links: no crash, nothing ships
void testEmptyAndNoLinks() {
    CHECK_EQ(LinkGreedyAllocator().allocate(LoadedData{}).totalUnits(), 0LL);
    LoadedData d;
    addSite(d, 1, 5, 1.0);
    addDepot(d, 1, 5);
    const AllocationResult r = LinkGreedyAllocator().allocate(d);
    CHECK_EQ(r.totalUnits(), 0LL);
    CHECK(r.shipments().empty());
}

// 6. Larger input: large/ (200 sites, 20 depots, 400 links) is feasible and
//    never beats max flow; invalid/ (after the loader) as well
void testLargeAndInvalidSamples() {
    for (const char* name : {"large", "invalid"}) {
        const LoadedData d = sample(name);
        const AllocationResult greedy = LinkGreedyAllocator().allocate(d);
        const AllocationResult maxFlow = LinkMaxFlowAllocator().allocate(d);
        checkFeasible(d, greedy);
        CHECK(greedy.totalUnits() <= maxFlow.totalUnits());
        CHECK(greedy.totalUnits() > 0);
    }
}

// 7. Invalid input is rejected before any work
void testInvalidInputThrows() {
    LoadedData dupDepot;
    addSite(dupDepot, 1, 1, 1.0);
    addDepot(dupDepot, 1, 1);
    addDepot(dupDepot, 1, 2);
    CHECK_THROWS(LinkGreedyAllocator().allocate(dupDepot), std::invalid_argument);

    LoadedData unknownSite;
    addSite(unknownSite, 1, 1, 1.0);
    addDepot(unknownSite, 1, 1);
    addLink(unknownSite, 1, 99, 1);
    CHECK_THROWS(LinkGreedyAllocator().allocate(unknownSite), std::invalid_argument);

    LoadedData negativeCap;
    addSite(negativeCap, 1, 1, 1.0);
    addDepot(negativeCap, 1, 1);
    addLink(negativeCap, 1, 1, -1);
    CHECK_THROWS(LinkGreedyAllocator().allocate(negativeCap), std::invalid_argument);

    LoadedData dupLink;
    addSite(dupLink, 1, 1, 1.0);
    addDepot(dupLink, 1, 1);
    addLink(dupLink, 1, 1, 1);
    addLink(dupLink, 1, 1, 1);
    CHECK_THROWS(LinkGreedyAllocator().allocate(dupLink), std::invalid_argument);
}

// 8. The caller's data is not reordered (the allocator sorts copies)
void testInputUnchanged() {
    const LoadedData d = sample("basic");
    const LoadedData before = d;
    LinkGreedyAllocator().allocate(d);
    CHECK_EQ(d.sites[0].id(), before.sites[0].id());
    CHECK_EQ(d.sites[2].id(), before.sites[2].id());
    CHECK_EQ(d.links[0].siteId, before.links[0].siteId);
}

/* 9. Depots are tried in ascending id order (core/README.md), whatever the row
   order of links.csv: the same links listed backwards give the same result */
void testRowOrderDoesNotMatter() {
    LoadedData forward;
    addSite(forward, 1, 6, 5.0);
    addDepot(forward, 1, 4);
    addDepot(forward, 2, 4);
    addDepot(forward, 3, 4);
    addLink(forward, 1, 1, 4);
    addLink(forward, 2, 1, 4);
    addLink(forward, 3, 1, 4);
    LoadedData backward = forward;
    backward.links = {{3, 1, 4}, {2, 1, 4}, {1, 1, 4}};

    const AllocationResult a = LinkGreedyAllocator().allocate(forward);
    const AllocationResult b = LinkGreedyAllocator().allocate(backward);
    // Lowest ids first: depot 1 gives 4, depot 2 gives the remaining 2, depot 3 nothing
    for (const AllocationResult* r : {&a, &b}) {
        CHECK_EQ(unitsOn(*r, 1, 1), 4LL);
        CHECK_EQ(unitsOn(*r, 2, 1), 2LL);
        CHECK_EQ(unitsOn(*r, 3, 1), 0LL);
    }
}


/* 10. Nearest depot first (core/README.md: travel time asc, then id asc):
   depot 3 is closest, then depot 1, then depot 2, whatever the ids */
void testNearestDepotFirst() {
    LoadedData d;
    addSite(d, 1, 6, 5.0);
    addDepot(d, 1, 4);
    addDepot(d, 2, 4);
    addDepot(d, 3, 4);
    d.links = {{1, 1, 4, 30.0}, {2, 1, 4, 45.5}, {3, 1, 4, 12.0}};
    const AllocationResult r = LinkGreedyAllocator().allocate(d);
    CHECK_EQ(unitsOn(r, 3, 1), 4LL);  // nearest: all it can
    CHECK_EQ(unitsOn(r, 1, 1), 2LL);  // next nearest: the rest
    CHECK_EQ(unitsOn(r, 2, 1), 0LL);  // farthest: nothing left to send
    checkFeasible(d, r);
}

/* 11. Boundary: equal travel times fall back to the lowest depot id, so
   links.csv data (all travel times 0) keeps the iteration-3 result */
void testTravelTieUsesId() {
    LoadedData d;
    addSite(d, 1, 5, 5.0);
    addDepot(d, 1, 4);
    addDepot(d, 2, 4);
    addDepot(d, 3, 4);
    d.links = {{3, 1, 4, 20.0}, {2, 1, 4, 20.0}, {1, 1, 4, 50.0}};
    const AllocationResult r = LinkGreedyAllocator().allocate(d);
    CHECK_EQ(unitsOn(r, 2, 1), 4LL);  // tie at 20 min: id 2 before id 3
    CHECK_EQ(unitsOn(r, 3, 1), 1LL);
    CHECK_EQ(unitsOn(r, 1, 1), 0LL);
    const AllocationResult basic = LinkGreedyAllocator().allocate(sample("basic"));
    CHECK_EQ(basic.totalUnits(), 18LL);  // same as before travel times existed
}

/* 12. Nearest-first applies per site: the urgent site takes its nearest
   depot, which can leave a far depot for the next site */
void testNearestPerSite() {
    LoadedData d;
    addSite(d, 1, 3, 9.0);  // more urgent
    addSite(d, 2, 3, 2.0);
    addDepot(d, 1, 3);
    addDepot(d, 2, 3);
    d.links = {{1, 1, 3, 60.0}, {2, 1, 3, 5.0}, {1, 2, 3, 10.0}, {2, 2, 3, 15.0}};
    const AllocationResult r = LinkGreedyAllocator().allocate(d);
    CHECK_EQ(unitsOn(r, 2, 1), 3LL);  // site 1 takes depot 2 (5 min), not depot 1
    CHECK_EQ(unitsOn(r, 1, 2), 3LL);  // so depot 1 is still full for site 2
    CHECK_EQ(r.totalUnits(), 6LL);
}

// 13. Invalid: a negative or NaN travel time is rejected before any work
void testBadTravelTimeThrows() {
    LoadedData d;
    addSite(d, 1, 1, 1.0);
    addDepot(d, 1, 1);
    d.links = {{1, 1, 1, -1.0}};
    CHECK_THROWS(LinkGreedyAllocator().allocate(d), std::invalid_argument);
    d.links = {{1, 1, 1, std::numeric_limits<double>::quiet_NaN()}};
    CHECK_THROWS(LinkGreedyAllocator().allocate(d), std::invalid_argument);
}

}  // namespace

void runLinkGreedyTests() {
    RUN_TEST(testBasicByHand);
    RUN_TEST(testMotivatingGreedyFallsShort);
    RUN_TEST(testMostUrgentServedFirst);
    RUN_TEST(testCapacityLimits);
    RUN_TEST(testEmptyAndNoLinks);
    RUN_TEST(testLargeAndInvalidSamples);
    RUN_TEST(testInvalidInputThrows);
    RUN_TEST(testInputUnchanged);
    RUN_TEST(testRowOrderDoesNotMatter);
    RUN_TEST(testNearestDepotFirst);
    RUN_TEST(testTravelTieUsesId);
    RUN_TEST(testNearestPerSite);
    RUN_TEST(testBadTravelTimeThrows);
}
