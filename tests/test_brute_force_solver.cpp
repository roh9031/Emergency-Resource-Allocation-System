// Unit tests for BruteForceSolver (core/evaluation/BruteForceSolver.h)
// Hand-solved cases check the search itself; randomized tiny instances check
// it against A2 (max flow) and A1 (greedy), so the oracle and the allocators
// verify each other
#include <cmath>
#include <random>
#include <stdexcept>
#include <string>

#include "algorithms/CostScale.h"
#include "algorithms/LinkGreedyAllocator.h"
#include "algorithms/LinkMaxFlowAllocator.h"
#include "evaluation/AllocationValidator.h"
#include "evaluation/BruteForceSolver.h"
#include "io/SampleLoader.h"
#include "test_harness.h"

#ifndef RELIEFROUTE_SOURCE_DIR
#define RELIEFROUTE_SOURCE_DIR "."
#endif

namespace {

long long unitsOn(const AllocationResult& r, int depotId, int siteId) {
    long long total = 0;
    for (const auto& a : r.shipments()) {
        if (a.depotId == depotId && a.siteId == siteId) total += a.units;
    }
    return total;
}

// Same scaled weighting the solver uses, for any allocator's result
long long scaledValue(const LoadedData& d, const AllocationResult& r) {
    long long value = 0;
    for (const auto& a : r.shipments()) {
        for (const auto& s : d.sites) {
            if (s.id() == a.siteId) value += a.units * std::llround(s.urgency() * kCostScale);
        }
    }
    return value;
}

/* Random tiny instance: 1-3 depots, 1-3 sites, each pair linked with
   probability 1/2, supplies/demands/capacities 0-3. At most 9 links with at
   most 4 choices each, but supplies and demands keep the real space small */
LoadedData randomTiny(std::mt19937& rng, bool equalUrgency) {
    std::uniform_int_distribution<int> count(1, 3), amount(0, 3), coin(0, 1), urg(1, 9);
    LoadedData d;
    const int m = count(rng), n = count(rng);
    for (int i = 1; i <= m; ++i) d.depots.emplace_back(i, "D", amount(rng), 0.0, 0.0);
    for (int j = 1; j <= n; ++j) {
        d.sites.emplace_back(j, "S", amount(rng), equalUrgency ? 1.0 : urg(rng), 0.0, 0.0);
    }
    for (int i = 1; i <= m; ++i) {
        for (int j = 1; j <= n; ++j) {
            if (coin(rng)) d.links.push_back({i, j, amount(rng)});
        }
    }
    return d;
}

// 1. Motivating example: the unique optimum is A->Y, B->X, value 10 + 9 = 19
void testMotivatingOptimum() {
    LoadedData d;
    d.sites.emplace_back(1, "X", 1, 10.0, 0.0, 0.0);
    d.sites.emplace_back(2, "Y", 1, 9.0, 0.0, 0.0);
    d.depots.emplace_back(1, "A", 1, 0.0, 0.0);
    d.depots.emplace_back(2, "B", 1, 0.0, 0.0);
    d.links.push_back({1, 1, 1});
    d.links.push_back({1, 2, 1});
    d.links.push_back({2, 1, 1});
    const auto best = BruteForceSolver().solve(d);
    CHECK_EQ(best.scaledValue, 19 * kCostScale);
    CHECK_EQ(best.units, 2LL);
    CHECK_EQ(unitsOn(best.allocation, 1, 2), 1LL);  // A -> Y
    CHECK_EQ(unitsOn(best.allocation, 2, 1), 1LL);  // B -> X
}

/* 2. Scarcity: one depot with 3 kits, an urgent site (urgency 5, demand 2)
   and a mild one (urgency 1, demand 5). Best: 2 to the urgent site, the last
   1 to the mild one = 2*5 + 1*1 = 11 */
void testUrgentSiteServedFirstWhenScarce() {
    LoadedData d;
    d.sites.emplace_back(1, "Urgent", 2, 5.0, 0.0, 0.0);
    d.sites.emplace_back(2, "Mild", 5, 1.0, 0.0, 0.0);
    d.depots.emplace_back(1, "D", 3, 0.0, 0.0);
    d.links.push_back({1, 1, 10});
    d.links.push_back({1, 2, 10});
    const auto best = BruteForceSolver().solve(d);
    CHECK_EQ(best.scaledValue, 11 * kCostScale);
    CHECK_EQ(unitsOn(best.allocation, 1, 1), 2LL);
    CHECK_EQ(unitsOn(best.allocation, 1, 2), 1LL);
}

// 3. Empty data and data without links: value 0, nothing shipped
void testEmptyAndNoLinks() {
    const auto empty = BruteForceSolver().solve(LoadedData{});
    CHECK_EQ(empty.scaledValue, 0LL);
    CHECK_EQ(empty.allocation.totalUnits(), 0LL);

    LoadedData d;
    d.sites.emplace_back(1, "S", 4, 2.0, 0.0, 0.0);
    d.depots.emplace_back(1, "D", 4, 0.0, 0.0);
    CHECK_EQ(BruteForceSolver().solve(d).units, 0LL);
}

// 4. Bad input and instances that are too big to enumerate
void testRejectsBadOrLargeInput() {
    LoadedData unknown;
    unknown.sites.emplace_back(1, "S", 1, 1.0, 0.0, 0.0);
    unknown.depots.emplace_back(1, "D", 1, 0.0, 0.0);
    unknown.links.push_back({7, 1, 1});
    CHECK_THROWS(BruteForceSolver().solve(unknown), std::invalid_argument);

    const LoadedData large = SampleLoader().load(std::string(RELIEFROUTE_SOURCE_DIR) +
                                                 "/data/sample/large");
    CHECK_THROWS(BruteForceSolver().solve(large), std::length_error);
}

/* 5. Equal urgencies: maximising value = maximising units, so the solver's
   units must equal A2's maximum flow on 300 random tiny instances, and both
   allocations must pass the validator */
void testMatchesMaxFlowWhenUrgenciesEqual() {
    std::mt19937 rng(7);
    for (int trial = 0; trial < 300; ++trial) {
        const LoadedData d = randomTiny(rng, true);
        const auto best = BruteForceSolver().solve(d);
        const AllocationResult a2 = LinkMaxFlowAllocator().allocate(d);
        CHECK_EQ(best.units, a2.totalUnits());
        CHECK(AllocationValidator().isValid(d, best.allocation));
        CHECK(AllocationValidator().isValid(d, a2));
    }
}

/* 6. Random urgencies: the optimum is an upper bound, so neither A1 nor A2
   may ever beat it in urgency-weighted value (300 random tiny instances) */
void testNoAllocatorBeatsTheOptimum() {
    std::mt19937 rng(11);
    for (int trial = 0; trial < 300; ++trial) {
        const LoadedData d = randomTiny(rng, false);
        const long long best = BruteForceSolver().solve(d).scaledValue;
        CHECK(scaledValue(d, LinkGreedyAllocator().allocate(d)) <= best);
        CHECK(scaledValue(d, LinkMaxFlowAllocator().allocate(d)) <= best);
    }
}

}  // namespace

void runBruteForceSolverTests() {
    RUN_TEST(testMotivatingOptimum);
    RUN_TEST(testUrgentSiteServedFirstWhenScarce);
    RUN_TEST(testEmptyAndNoLinks);
    RUN_TEST(testRejectsBadOrLargeInput);
    RUN_TEST(testMatchesMaxFlowWhenUrgenciesEqual);
    RUN_TEST(testNoAllocatorBeatsTheOptimum);
}
