// Unit tests for AllocationService (core/service/AllocationService.h)
// Hand-computed run reports on the motivating instance, the supply what-if,
// unreachable sites and the grid averages
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "algorithms/AllocatorFactory.h"
#include "service/AllocationService.h"
#include "test_harness.h"

namespace {

bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

/* X (demand 1, urgency 10), Y (demand 1, urgency 9), Z (demand 2, urgency 1,
   no link); depots A, B with 1 kit; links A->X, A->Y, B->X */
LoadedData threeSites() {
    LoadedData d;
    d.sites.emplace_back(1, "X", 1, 10.0, 0.0, 0.0);
    d.sites.emplace_back(2, "Y", 1, 9.0, 0.0, 0.0);
    d.sites.emplace_back(3, "Z", 2, 1.0, 0.0, 0.0);
    d.depots.emplace_back(1, "A", 1, 0.0, 0.0);
    d.depots.emplace_back(2, "B", 1, 0.0, 0.0);
    d.links.push_back({1, 1, 1});
    d.links.push_back({1, 2, 1});
    d.links.push_back({2, 1, 1});
    return d;
}

/* 1. A1 vs A4 by hand: A1 ships A->X only (10), A4 ships A->Y, B->X (19).
   Gap of A1 = 9/19; fills per site in data order; Z is unreachable */
void testRunHandComputed() {
    const auto report = AllocationService().run(threeSites(), {"A1", "A4"});
    CHECK_EQ(report.results.size(), static_cast<std::size_t>(2));
    CHECK_EQ(report.results[0].metrics.method, std::string("A1"));
    CHECK_EQ(report.results[1].metrics.method, std::string("A4"));
    CHECK_EQ(report.results[0].name, std::string("greedy (urgency first)"));
    CHECK(near(report.results[0].metrics.weighted, 10.0));
    CHECK(near(report.results[1].metrics.weighted, 19.0));
    CHECK(near(report.results[0].metrics.gap, 9.0 / 19.0));
    CHECK(near(report.results[1].metrics.gap, 0.0));
    CHECK_EQ(report.bestMethod, std::string("A4"));
    CHECK(near(report.bestWeighted, 19.0));
    CHECK_EQ(report.totalDemand, 4LL);
    CHECK_EQ(report.totalSupply, 2LL);
    CHECK_EQ(report.unreachableSites.size(), static_cast<std::size_t>(1));
    CHECK_EQ(report.unreachableSites[0], 3);

    const auto& fills = report.results[1].sites;  // A4
    CHECK_EQ(fills.size(), static_cast<std::size_t>(3));
    CHECK_EQ(fills[0].siteId, 1);
    CHECK_EQ(fills[0].received, 1LL);
    CHECK(near(fills[0].fill, 1.0));
    CHECK_EQ(fills[2].received, 0LL);
    CHECK(near(fills[2].fill, 0.0));
    for (const auto& r : report.results) CHECK(r.metrics.valid);
}

// 2. No ids = every available method, in factory order
void testRunDefaultsToAllMethods() {
    const auto report = AllocationService().run(threeSites(), {});
    const auto ids = AllocatorFactory::availableIds();
    CHECK_EQ(report.results.size(), ids.size());
    for (std::size_t i = 0; i < ids.size() && i < report.results.size(); ++i) {
        CHECK_EQ(report.results[i].metrics.method, ids[i]);
        CHECK(report.results[i].result.runtimeMs() >= 0.0);
    }
}

// 3. Unknown or repeated ids are rejected before anything runs
void testRunRejectsBadIds() {
    CHECK_THROWS(AllocationService().run(threeSites(), {"A9"}), std::invalid_argument);
    CHECK_THROWS(AllocationService().run(threeSites(), {"A1", "A1"}), std::invalid_argument);
}

/* 4. Supply what-if: B gets 0 -> only 1 kit left; the original is unchanged.
   Unknown depot, a depot twice, and negative units are rejected */
void testWithSupply() {
    const LoadedData d = threeSites();
    const LoadedData changed = AllocationService::withSupply(d, {{2, 0}});
    CHECK_EQ(changed.depots[1].supply(), 0);
    CHECK_EQ(changed.depots[0].supply(), 1);
    CHECK_EQ(d.depots[1].supply(), 1);
    CHECK_EQ(AllocationService().run(changed, {"A4"}).results[0].metrics.delivered, 1LL);

    CHECK_THROWS(AllocationService::withSupply(d, {{9, 1}}), std::invalid_argument);
    CHECK_THROWS(AllocationService::withSupply(d, {{1, 2}, {1, 3}}), std::invalid_argument);
    CHECK_THROWS(AllocationService::withSupply(d, {{1, -1}}), std::invalid_argument);
    CHECK_EQ(AllocationService::withSupply(d, {}).depots.size(), static_cast<std::size_t>(2));
}

// 5. A link with capacity 0 does not make a site reachable; empty data is fine
void testUnreachableSites() {
    LoadedData d = threeSites();
    d.links.push_back({2, 3, 0});
    const auto out = AllocationService::unreachableSites(d);
    CHECK_EQ(out.size(), static_cast<std::size_t>(1));
    CHECK_EQ(out[0], 3);
    CHECK(AllocationService::unreachableSites(LoadedData{}).empty());
}

/* 6. Grid: one cell per (grid cell, method); meanGap of A4 is 0 (it is the
   optimum, up to integer-cost rounding) and every mean is in range */
void testRunGrid() {
    ExperimentRunner::Grid g{{20}, {0.5, 1.1}, {0.3}, {0.3}, 2, 10};
    const auto report = AllocationService().runGrid(g);
    const std::size_t k = AllocatorFactory::availableIds().size();
    CHECK_EQ(report.cells.size(), 2 * k);
    CHECK_EQ(report.rows, static_cast<int>(2 * 2 * k));
    for (const auto& c : report.cells) {
        CHECK_EQ(c.size, 20);
        CHECK(c.meanGap >= 0.0 && c.meanGap <= c.maxGap + 1e-12 && c.maxGap <= 1.0);
        CHECK(c.meanMinFill >= 0.0 && c.meanMinFill <= 1.0);
        if (c.method == "A4") CHECK(c.meanGap < 1e-6);
    }
    CHECK(near(report.cells[0].scarcity, 0.5));
    CHECK(near(report.cells[k].scarcity, 1.1));
}

}  // namespace

void runAllocationServiceTests() {
    RUN_TEST(testRunHandComputed);
    RUN_TEST(testRunDefaultsToAllMethods);
    RUN_TEST(testRunRejectsBadIds);
    RUN_TEST(testWithSupply);
    RUN_TEST(testUnreachableSites);
    RUN_TEST(testRunGrid);
}
