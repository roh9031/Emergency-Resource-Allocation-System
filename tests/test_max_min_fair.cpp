/* Unit tests for MaxMinFairAllocator (core/algorithms/MaxMinFairAllocator.h)
 Expected fill rates worked out by hand; random instances check the
 fairness guarantee against A1, A2 and A4 */
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "algorithms/LinkGreedyAllocator.h"
#include "algorithms/LinkMaxFlowAllocator.h"
#include "algorithms/LinkMinCostFlowAllocator.h"
#include "algorithms/MaxMinFairAllocator.h"
#include "evaluation/AllocationValidator.h"
#include "io/SampleLoader.h"
#include "test_harness.h"

#ifndef RELIEFROUTE_SOURCE_DIR
#define RELIEFROUTE_SOURCE_DIR "."
#endif

namespace {

long long unitsTo(const AllocationResult& r, int siteId) {
    long long total = 0;
    for (const auto& a : r.shipments()) {
        if (a.siteId == siteId) total += a.units;
    }
    return total;
}

// A leftover method that ships nothing to see phase 1 on its own
class NothingStrategy : public AllocationStrategy {
public:
    AllocationResult allocate(const LoadedData&) const override {
        return AllocationResult("NONE");
    }
    std::string id() const override { return "NONE"; }
    std::string name() const override { return "ships nothing"; }
};

/* 1. Scarcity with very different urgencies: 4 kits, two sites needing 4
   each (urgency 10 and 1). Fairness ignores urgency: both get 2 (fill 1/2),
   where A4 would give all 4 to the urgent site */
void testEqualShareUnderScarcity() {
    LoadedData d;
    d.sites.emplace_back(1, "Urgent", 4, 10.0, 0.0, 0.0);
    d.sites.emplace_back(2, "Mild", 4, 1.0, 0.0, 0.0);
    d.depots.emplace_back(1, "D", 4, 0.0, 0.0);
    d.links.push_back({1, 1, 10});
    d.links.push_back({1, 2, 10});
    const AllocationResult r = MaxMinFairAllocator().allocate(d);
    CHECK_EQ(r.methodId(), std::string("A5"));
    CHECK_EQ(unitsTo(r, 1), 2LL);
    CHECK_EQ(unitsTo(r, 2), 2LL);
}

// 2. Motivating example: lambda = 1 is feasible (A->Y, B->X), both sites full
void testMotivatingBothSitesFull() {
    LoadedData d;
    d.sites.emplace_back(1, "X", 1, 10.0, 0.0, 0.0);
    d.sites.emplace_back(2, "Y", 1, 9.0, 0.0, 0.0);
    d.depots.emplace_back(1, "A", 1, 0.0, 0.0);
    d.depots.emplace_back(2, "B", 1, 0.0, 0.0);
    d.links.push_back({1, 1, 1});
    d.links.push_back({1, 2, 1});
    d.links.push_back({2, 1, 1});
    const AllocationResult r = MaxMinFairAllocator().allocate(d);
    CHECK_EQ(unitsTo(r, 1), 1LL);
    CHECK_EQ(unitsTo(r, 2), 1LL);
}

// 3. A site with no link does not drag lambda down to 0 for everyone else
void testUnreachableSiteIgnored() {
    LoadedData d;
    d.sites.emplace_back(1, "Linked", 4, 1.0, 0.0, 0.0);
    d.sites.emplace_back(2, "Cut off", 4, 1.0, 0.0, 0.0);
    d.depots.emplace_back(1, "D", 4, 0.0, 0.0);
    d.links.push_back({1, 1, 4});
    const AllocationResult r = MaxMinFairAllocator().allocate(d);
    CHECK_EQ(unitsTo(r, 1), 4LL);
    CHECK_EQ(unitsTo(r, 2), 0LL);
}

/* 4. Phase 1 vs phase 2: 12 kits; site 1 (demand 10, link 10), site 2
   (demand 10, link only 2). Site 2 can reach at most 2/10, so lambda = 1/5
   and phase 1 ships 2 + 2. With no leftover method that is all; with the
   default (A4) the 8 kits left go to site 1, which then gets 10 */
void testLeftoverPhase() {
    LoadedData d;
    d.sites.emplace_back(1, "Wide road", 10, 1.0, 0.0, 0.0);
    d.sites.emplace_back(2, "Narrow road", 10, 1.0, 0.0, 0.0);
    d.depots.emplace_back(1, "D", 12, 0.0, 0.0);
    d.links.push_back({1, 1, 10});
    d.links.push_back({1, 2, 2});

    const AllocationResult fairOnly =
        MaxMinFairAllocator(std::make_shared<NothingStrategy>()).allocate(d);
    CHECK_EQ(unitsTo(fairOnly, 1), 2LL);
    CHECK_EQ(unitsTo(fairOnly, 2), 2LL);

    const AllocationResult full = MaxMinFairAllocator().allocate(d);
    CHECK_EQ(unitsTo(full, 1), 10LL);
    CHECK_EQ(unitsTo(full, 2), 2LL);
    CHECK(AllocationValidator().isValid(d, full));
}

/* 5. Break points must be exact: supply 6, demands 2 and 8. lambda = 5/8
   gives floor(1.25) + floor(5) = 1 + 5 = 6 kits, feasible; 3/4 needs 1 + 6 = 7.
   A floating-point lambda just below 5/8 would ship only 1 + 4 = 5 in phase 1 */
void testExactBreakPoints() {
    LoadedData d;
    d.sites.emplace_back(1, "Small", 2, 1.0, 0.0, 0.0);
    d.sites.emplace_back(2, "Big", 8, 1.0, 0.0, 0.0);
    d.depots.emplace_back(1, "D", 6, 0.0, 0.0);
    d.links.push_back({1, 1, 10});
    d.links.push_back({1, 2, 10});
    const AllocationResult r =
        MaxMinFairAllocator(std::make_shared<NothingStrategy>()).allocate(d);
    CHECK_EQ(unitsTo(r, 1), 1LL);
    CHECK_EQ(unitsTo(r, 2), 5LL);
}

// 6. Empty data and the same invalid inputs as A2 are rejected
void testEmptyAndInvalid() {
    CHECK_EQ(MaxMinFairAllocator().allocate(LoadedData{}).totalUnits(), 0LL);
    LoadedData d;
    d.sites.emplace_back(1, "S", 1, 1.0, 0.0, 0.0);
    d.depots.emplace_back(1, "D", 1, 0.0, 0.0);
    d.links.push_back({1, 99, 1});
    CHECK_THROWS(MaxMinFairAllocator().allocate(d), std::invalid_argument);
}

std::string sample(const std::string& name) {
    return std::string(RELIEFROUTE_SOURCE_DIR) + "/data/sample/" + name;
}

// 7. Valid on every sample and never more kits than the maximum flow (A2)
void testSamplesValidAndMaximal() {
    for (const char* name : {"basic", "motivating", "invalid", "large"}) {
        const LoadedData d = SampleLoader().load(sample(name));
        const AllocationResult r = MaxMinFairAllocator().allocate(d);
        CHECK(AllocationValidator().isValid(d, r));
        CHECK(r.totalUnits() <= LinkMaxFlowAllocator().allocate(d).totalUnits());
    }
}

/* 8. Fairness guarantee on 300 random instances: if another method gives
   every reachable site a fill rate of at least mu, A5 gives every reachable
   site at least floor(mu * demand) */
void testNeverLessFairThanA1OrA2() {
    std::mt19937 rng(5);
    std::uniform_int_distribution<int> count(1, 4), amount(0, 6), coin(0, 1);
    for (int trial = 0; trial < 300; ++trial) {
        LoadedData d;
        const int m = count(rng), n = count(rng);
        for (int i = 1; i <= m; ++i) d.depots.emplace_back(i, "D", amount(rng), 0.0, 0.0);
        for (int j = 1; j <= n; ++j) d.sites.emplace_back(j, "S", amount(rng), 1.0 + j, 0.0, 0.0);
        for (int i = 1; i <= m; ++i) {
            for (int j = 1; j <= n; ++j) {
                if (coin(rng)) d.links.push_back({i, j, amount(rng)});
            }
        }
        // reachable sites, as A5 defines them
        std::vector<bool> reachable(n + 1, false);
        for (const Link& l : d.links) {
            if (l.capacity > 0 && d.depots[l.depotId - 1].supply() > 0) reachable[l.siteId] = true;
        }
        const AllocationResult fair = MaxMinFairAllocator().allocate(d);
        CHECK(AllocationValidator().isValid(d, fair));
        for (const AllocationResult& other :
             {LinkGreedyAllocator().allocate(d), LinkMaxFlowAllocator().allocate(d),
              LinkMinCostFlowAllocator().allocate(d)}) {
            // mu = smallest fill rate of `other` over reachable sites with demand > 0,
            // kept as the fraction got/need
            long long muGot = 1, muNeed = 1;
            for (int j = 1; j <= n; ++j) {
                const int need = d.sites[j - 1].demand();
                if (!reachable[j] || need == 0) continue;
                const long long got = unitsTo(other, j);
                if (got * muNeed < muGot * need) {
                    muGot = got;
                    muNeed = need;
                }
            }
            for (int j = 1; j <= n; ++j) {
                if (!reachable[j]) continue;
                const long long floorShare = muGot * d.sites[j - 1].demand() / muNeed;
                CHECK(unitsTo(fair, j) >= floorShare);
            }
        }
    }
}

double weighted(const AllocationResult& r, const LoadedData& d) {
    double v = 0.0;
    for (const auto& a : r.shipments()) {
        for (const auto& s : d.sites) {
            if (s.id() == a.siteId) v += a.units * s.urgency();
        }
    }
    return v;
}

/* 9. The default leftover (A4) sends what is left to the most urgent site.
   12 kits; sites 1 (urgency 1) and 2 (urgency 9) on wide links, site 3
   (urgency 5) on a link of capacity 1, all demand 10. Site 3 caps lambda at
   1/10, so phase 1 ships 1 + 1 + 1; the 9 kits left all go to site 2
   (1 x 1 + 10 x 9 + 1 x 5 = 96). With A2 as leftover the value is never higher */
void testLeftoverFollowsUrgency() {
    LoadedData d;
    d.sites.emplace_back(1, "Mild", 10, 1.0, 0.0, 0.0);
    d.sites.emplace_back(2, "Urgent", 10, 9.0, 0.0, 0.0);
    d.sites.emplace_back(3, "Narrow", 10, 5.0, 0.0, 0.0);
    d.depots.emplace_back(1, "D", 12, 0.0, 0.0);
    d.links.push_back({1, 1, 10});
    d.links.push_back({1, 2, 10});
    d.links.push_back({1, 3, 1});

    const AllocationResult r = MaxMinFairAllocator().allocate(d);
    CHECK_EQ(unitsTo(r, 1), 1LL);
    CHECK_EQ(unitsTo(r, 2), 10LL);
    CHECK_EQ(unitsTo(r, 3), 1LL);
    CHECK(weighted(r, d) > 96.0 - 1e-9 && weighted(r, d) < 96.0 + 1e-9);
    CHECK(AllocationValidator().isValid(d, r));

    const AllocationResult withA2 =
        MaxMinFairAllocator(std::make_shared<LinkMaxFlowAllocator>()).allocate(d);
    CHECK_EQ(withA2.totalUnits(), 12LL);
    CHECK(weighted(withA2, d) <= weighted(r, d) + 1e-9);
}

}  // namespace

void runMaxMinFairTests() {
    RUN_TEST(testEqualShareUnderScarcity);
    RUN_TEST(testMotivatingBothSitesFull);
    RUN_TEST(testUnreachableSiteIgnored);
    RUN_TEST(testLeftoverPhase);
    RUN_TEST(testExactBreakPoints);
    RUN_TEST(testEmptyAndInvalid);
    RUN_TEST(testSamplesValidAndMaximal);
    RUN_TEST(testNeverLessFairThanA1OrA2);
    RUN_TEST(testLeftoverFollowsUrgency);
}
