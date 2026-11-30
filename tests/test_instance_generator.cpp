// Unit tests for InstanceGenerator (core/evaluation/InstanceGenerator.h)
// Each experiment factor (scarcity, reach, critical share) is checked to do
// exactly what its name says, plus reproducibility from the seed
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>

#include "algorithms/AllocatorFactory.h"
#include "evaluation/AllocationValidator.h"
#include "evaluation/InstanceGenerator.h"
#include "test_harness.h"

namespace {

InstanceGenerator::Spec spec(double rho, double reach, double critical, unsigned seed = 1) {
    return {40, 5, rho, reach, critical, seed};
}

long long totalDemand(const LoadedData& d) {
    long long t = 0;
    for (const auto& s : d.sites) t += s.demand();
    return t;
}

long long totalSupply(const LoadedData& d) {
    long long t = 0;
    for (const auto& dep : d.depots) t += dep.supply();
    return t;
}

// 1. Sizes, ids 1..n / 1..m, demands 5-50 and travel times 5-120
void testShapeAndRanges() {
    const LoadedData d = InstanceGenerator().generate(spec(0.5, 0.5, 0.3));
    CHECK_EQ(d.sites.size(), static_cast<std::size_t>(40));
    CHECK_EQ(d.depots.size(), static_cast<std::size_t>(5));
    for (std::size_t j = 0; j < d.sites.size(); ++j) {
        CHECK_EQ(d.sites[j].id(), static_cast<int>(j) + 1);
        CHECK(d.sites[j].demand() >= 5 && d.sites[j].demand() <= 50);
    }
    for (const auto& l : d.links) {
        CHECK(l.travelMinutes >= 5.0 && l.travelMinutes < 120.0);
        CHECK_EQ(l.capacity, d.sites[l.siteId - 1].demand());
    }
}

// 2. Scarcity: total supply is round(rho x total demand), also for 0 and > 1
void testScarcitySetsTotalSupply() {
    for (double rho : {0.0, 0.3, 0.7, 1.0, 1.1}) {
        const LoadedData d = InstanceGenerator().generate(spec(rho, 0.5, 0.3));
        CHECK_EQ(totalSupply(d), std::llround(rho * static_cast<double>(totalDemand(d))));
    }
}

// 3. Reach: 0 gives no links, 1 links every depot to every site
void testReachExtremes() {
    CHECK_EQ(InstanceGenerator().generate(spec(0.5, 0.0, 0.3)).links.size(),
             static_cast<std::size_t>(0));
    CHECK_EQ(InstanceGenerator().generate(spec(0.5, 1.0, 0.3)).links.size(),
             static_cast<std::size_t>(40 * 5));
}

// 4. Critical share: 0 means every urgency < 5, 1 means every urgency >= 8
void testCriticalShareExtremes() {
    for (const auto& s : InstanceGenerator().generate(spec(0.5, 0.5, 0.0)).sites) {
        CHECK(s.urgency() >= 1.0 && s.urgency() < 5.0);
    }
    for (const auto& s : InstanceGenerator().generate(spec(0.5, 0.5, 1.0)).sites) {
        CHECK(s.urgency() >= 8.0 && s.urgency() < 10.0);
    }
}

// 5. Same seed -> identical instance; another seed -> a different one
void testReproducibleFromSeed() {
    const LoadedData a = InstanceGenerator().generate(spec(0.5, 0.5, 0.3, 42));
    const LoadedData b = InstanceGenerator().generate(spec(0.5, 0.5, 0.3, 42));
    const LoadedData c = InstanceGenerator().generate(spec(0.5, 0.5, 0.3, 43));
    CHECK_EQ(a.links.size(), b.links.size());
    bool same = true;
    for (std::size_t j = 0; j < a.sites.size(); ++j) {
        same = same && a.sites[j].demand() == b.sites[j].demand() &&
               a.sites[j].urgency() == b.sites[j].urgency();
    }
    CHECK(same);
    bool differs = a.links.size() != c.links.size();
    for (std::size_t j = 0; j < a.sites.size() && !differs; ++j) {
        differs = a.sites[j].demand() != c.sites[j].demand();
    }
    CHECK(differs);
}

// 6. Invalid specs are rejected, including NaN; empty specs are fine
void testInvalidSpecs() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    CHECK_THROWS(InstanceGenerator().generate({-1, 5, 0.5, 0.5, 0.3, 1}), std::invalid_argument);
    CHECK_THROWS(InstanceGenerator().generate({10, -1, 0.5, 0.5, 0.3, 1}), std::invalid_argument);
    CHECK_THROWS(InstanceGenerator().generate(spec(-0.1, 0.5, 0.3)), std::invalid_argument);
    CHECK_THROWS(InstanceGenerator().generate(spec(nan, 0.5, 0.3)), std::invalid_argument);
    CHECK_THROWS(InstanceGenerator().generate(spec(0.5, 1.5, 0.3)), std::invalid_argument);
    CHECK_THROWS(InstanceGenerator().generate(spec(0.5, 0.5, nan)), std::invalid_argument);
    const LoadedData empty = InstanceGenerator().generate({0, 0, 0.5, 0.5, 0.3, 1});
    CHECK(empty.sites.empty() && empty.depots.empty() && empty.links.empty());
}

// 7. Generated data is valid input: every method's result passes the validator
void testEveryMethodRunsOnGeneratedData() {
    for (unsigned seed = 1; seed <= 5; ++seed) {
        const LoadedData d = InstanceGenerator().generate(spec(0.5, 0.3, 0.3, seed));
        for (const auto& method : AllocatorFactory::createAll()) {
            CHECK(AllocationValidator().isValid(d, method->allocate(d)));
        }
    }
}

}  // namespace

void runInstanceGeneratorTests() {
    RUN_TEST(testShapeAndRanges);
    RUN_TEST(testScarcitySetsTotalSupply);
    RUN_TEST(testReachExtremes);
    RUN_TEST(testCriticalShareExtremes);
    RUN_TEST(testReproducibleFromSeed);
    RUN_TEST(testInvalidSpecs);
    RUN_TEST(testEveryMethodRunsOnGeneratedData);
}
