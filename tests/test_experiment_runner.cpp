// Unit tests for ExperimentRunner (core/evaluation/ExperimentRunner.h)
// measure() is checked against hand-computed metrics; run() is checked for
// its row count, order, gap definition and validity on real methods
#include <cmath>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "algorithms/AllocatorFactory.h"
#include "evaluation/ExperimentRunner.h"
#include "test_harness.h"

namespace {

bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

/* Motivating-style data: X (demand 1, urgency 10), Y (demand 1, urgency 9),
   Z (demand 2, urgency 1, no links). Depots A, B with 1 kit each */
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

/* 1. Greedy-style result A->X only: delivered 1, weighted 10, coverage 1/4,
   Y and Z get nothing (2 sites), minFill over LINKED sites = Y's 0 (Z has
   no link, so it does not count) */
void testMeasureHandComputed() {
    AllocationResult r("A1");
    r.add(1, 1, 1);
    const auto row = ExperimentRunner::measure(threeSites(), r);
    CHECK_EQ(row.method, std::string("A1"));
    CHECK_EQ(row.delivered, 1LL);
    CHECK(near(row.weighted, 10.0));
    CHECK_EQ(row.demand, 4LL);
    CHECK_EQ(row.supply, 2LL);
    CHECK(near(row.coverage, 0.25));
    CHECK_EQ(row.sitesWithNothing, 2);
    CHECK(near(row.minFill, 0.0));
    CHECK(row.valid);
}

// 2. The optimal result A->Y, B->X: weighted 19, minFill 1 over linked sites;
//    an impossible result (A ships 2) is flagged invalid
void testMeasureOptimumAndInvalid() {
    AllocationResult best("A2");
    best.add(1, 2, 1);
    best.add(2, 1, 1);
    const auto row = ExperimentRunner::measure(threeSites(), best);
    CHECK(near(row.weighted, 19.0));
    CHECK(near(row.minFill, 1.0));
    CHECK_EQ(row.sitesWithNothing, 1);  // only Z

    AllocationResult bad("BAD");
    bad.add(1, 1, 1);
    bad.add(1, 2, 1);  // depot A has only 1 kit
    CHECK(!ExperimentRunner::measure(threeSites(), bad).valid);
}

// 3. Empty data: no division by zero, coverage 0, minFill 1
void testMeasureEmpty() {
    const auto row = ExperimentRunner::measure(LoadedData{}, AllocationResult("A2"));
    CHECK_EQ(row.delivered, 0LL);
    CHECK(near(row.coverage, 0.0));
    CHECK(near(row.minFill, 1.0));
    CHECK(row.valid);
}

ExperimentRunner::Grid smallGrid() {
    return {{20}, {0.5, 1.1}, {0.3}, {0.3}, 2, 10};
}

/* 4. run(): one row per (cell, seed, method) in the documented order, every
   result valid, gap in [0, 1] and exactly 0 for the best method per instance */
void testRunRowsOrderAndGap() {
    const auto methods = AllocatorFactory::createAll();
    const auto rows = ExperimentRunner().run(smallGrid(), methods);
    const std::size_t k = methods.size();
    CHECK_EQ(rows.size(), static_cast<std::size_t>(2 * 2) * k);  // 2 rho x 2 seeds
    for (std::size_t i = 0; i < rows.size(); ++i) {
        CHECK(rows[i].valid);
        CHECK(rows[i].gap >= 0.0 && rows[i].gap <= 1.0);
        CHECK_EQ(rows[i].method, methods[i % k]->id());
        CHECK_EQ(rows[i].depots, 2);  // 20 sites / 10 per depot
    }
    for (std::size_t first = 0; first < rows.size(); first += k) {
        double minGap = 1.0;
        for (std::size_t r = first; r < first + k; ++r) {
            if (rows[r].gap < minGap) minGap = rows[r].gap;
        }
        CHECK(near(minGap, 0.0));
    }
    CHECK(near(rows[0].scarcity, 0.5));
    CHECK_EQ(rows[0].seed, 1U);
    CHECK_EQ(rows[k].seed, 2U);
}

// 5. Bad grids and an empty method list are rejected
void testRunRejectsBadInput() {
    const auto methods = AllocatorFactory::createAll();
    ExperimentRunner::Grid g = smallGrid();
    g.seeds = 0;
    CHECK_THROWS(ExperimentRunner().run(g, methods), std::invalid_argument);
    g = smallGrid();
    g.sitesPerDepot = 0;
    CHECK_THROWS(ExperimentRunner().run(g, methods), std::invalid_argument);
    const std::vector<std::unique_ptr<AllocationStrategy>> none;
    CHECK_THROWS(ExperimentRunner().run(smallGrid(), none), std::invalid_argument);
}

/* 6. runOnInstance: one row per method with the given label and the
   instance's own counts, every result valid, the best method's gap 0 */
void testRunOnInstance() {
    const auto methods = AllocatorFactory::createAll();
    const auto rows = ExperimentRunner().runOnInstance("three", threeSites(), methods);
    CHECK_EQ(rows.size(), methods.size());
    double minGap = 1.0;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        CHECK_EQ(rows[i].scenario, std::string("three"));
        CHECK_EQ(rows[i].method, methods[i]->id());
        CHECK_EQ(rows[i].sites, 3);
        CHECK_EQ(rows[i].depots, 2);
        CHECK(rows[i].valid);
        if (rows[i].gap < minGap) minGap = rows[i].gap;
    }
    CHECK(near(minGap, 0.0));
    const std::vector<std::unique_ptr<AllocationStrategy>> none;
    CHECK_THROWS(ExperimentRunner().runOnInstance("x", threeSites(), none),
                 std::invalid_argument);
}

/* 7. Repeated timing: the same metrics as one run, a mean runtime >= 0,
   repeats < 1 rejected (in runOnInstance and in a grid) */
void testRepeats() {
    const auto methods = AllocatorFactory::createAll();
    const auto once = ExperimentRunner().runOnInstance("t", threeSites(), methods, 1);
    const auto many = ExperimentRunner().runOnInstance("t", threeSites(), methods, 25);
    CHECK_EQ(once.size(), many.size());
    for (std::size_t i = 0; i < once.size() && i < many.size(); ++i) {
        CHECK_EQ(many[i].delivered, once[i].delivered);
        CHECK(near(many[i].weighted, once[i].weighted));
        CHECK(many[i].runtimeMs >= 0.0);
        CHECK(many[i].valid);
    }
    CHECK_THROWS(ExperimentRunner().runOnInstance("t", threeSites(), methods, 0),
                 std::invalid_argument);
    ExperimentRunner::Grid g{{10}, {0.5}, {0.5}, {0.3}, 1, 5};
    g.repeats = 0;
    CHECK_THROWS(ExperimentRunner().run(g, methods), std::invalid_argument);
    g.repeats = 3;
    CHECK_EQ(ExperimentRunner().run(g, methods).size(), methods.size());
}

}  // namespace

void runExperimentRunnerTests() {
    RUN_TEST(testMeasureHandComputed);
    RUN_TEST(testMeasureOptimumAndInvalid);
    RUN_TEST(testMeasureEmpty);
    RUN_TEST(testRunRowsOrderAndGap);
    RUN_TEST(testRunRejectsBadInput);
    RUN_TEST(testRunOnInstance);
    RUN_TEST(testRepeats);
}
