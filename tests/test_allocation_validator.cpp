// Unit tests for AllocationValidator (core/evaluation/AllocationValidator.h)
// Each invalid case breaks exactly ONE rule, so a check that never fires is
// caught; the valid cases come from real allocator output
#include <cstddef>
#include <string>
#include <vector>

#include "algorithms/LinkGreedyAllocator.h"
#include "algorithms/LinkMaxFlowAllocator.h"
#include "evaluation/AllocationValidator.h"
#include "io/SampleLoader.h"
#include "test_harness.h"

#ifndef RELIEFROUTE_SOURCE_DIR
#define RELIEFROUTE_SOURCE_DIR "."
#endif

namespace {

// Two depots (1: supply 5, 2: supply 3), two sites (1: demand 4, 2: demand 6)
// Links 1->1 cap 4, 1->2 cap 5, 2->2 cap 3; there is NO link 2->1
LoadedData small() {
    LoadedData d;
    d.sites.emplace_back(1, "S1", 4, 2.0, 0.0, 0.0);
    d.sites.emplace_back(2, "S2", 6, 1.0, 0.0, 0.0);
    d.depots.emplace_back(1, "D1", 5, 0.0, 0.0);
    d.depots.emplace_back(2, "D2", 3, 0.0, 0.0);
    d.links.push_back({1, 1, 4});
    d.links.push_back({1, 2, 5});
    d.links.push_back({2, 2, 3});
    return d;
}

// True if some message contains `part`
bool mentions(const std::vector<std::string>& problems, const std::string& part) {
    for (const auto& p : problems) {
        if (p.find(part) != std::string::npos) return true;
    }
    return false;
}

// 1. A feasible hand-made allocation and an empty one are both valid
void testValidAndEmptyResults() {
    const LoadedData d = small();
    AllocationResult r("T");
    r.add(1, 1, 4);
    r.add(1, 2, 1);
    r.add(2, 2, 3);
    CHECK(AllocationValidator().isValid(d, r));
    CHECK(AllocationValidator().isValid(d, AllocationResult("T")));
    CHECK(AllocationValidator().isValid(LoadedData{}, AllocationResult("T")));
}

// 2. Shipping on a pair that is not in links.csv (depot 2 -> site 1)
void testNotAnAllowedLink() {
    AllocationResult r("T");
    r.add(2, 1, 1);
    const auto problems = AllocationValidator().check(small(), r);
    CHECK_EQ(problems.size(), static_cast<std::size_t>(1));
    CHECK(mentions(problems, "not an allowed link"));
}

// 3. More units than the link capacity (1 -> 2 has capacity 5)
void testOverLinkCapacity() {
    LoadedData d = small();
    d.depots[0] = Depot(1, "D1", 10, 0.0, 0.0);  // enough supply: only capacity breaks
    AllocationResult r("T");
    r.add(1, 2, 6);
    const auto problems = AllocationValidator().check(d, r);
    CHECK_EQ(problems.size(), static_cast<std::size_t>(1));
    CHECK(mentions(problems, "over link capacity"));
}

// 4. A depot ships more than its supply over several links (4 + 2 > 5)
void testOverSupply() {
    AllocationResult r("T");
    r.add(1, 1, 4);
    r.add(1, 2, 2);
    const auto problems = AllocationValidator().check(small(), r);
    CHECK_EQ(problems.size(), static_cast<std::size_t>(1));
    CHECK(mentions(problems, "over supply: depot 1"));
}

// 5. A site receives more than its demand from two depots (5 + 3 > 6)
void testOverDemand() {
    LoadedData d = small();
    d.depots[0] = Depot(1, "D1", 10, 0.0, 0.0);
    AllocationResult r("T");
    r.add(1, 2, 5);
    r.add(2, 2, 3);
    const auto problems = AllocationValidator().check(d, r);
    CHECK_EQ(problems.size(), static_cast<std::size_t>(1));
    CHECK(mentions(problems, "over demand: site 2"));
}

// 6. The same pair twice, and ids that do not exist
void testDuplicateAndUnknownIds() {
    AllocationResult dup("T");
    dup.add(1, 1, 1);
    dup.add(1, 1, 1);
    CHECK(mentions(AllocationValidator().check(small(), dup), "pair listed twice"));

    AllocationResult unknown("T");
    unknown.add(9, 1, 1);
    unknown.add(1, 9, 1);
    const auto problems = AllocationValidator().check(small(), unknown);
    CHECK(mentions(problems, "unknown depot"));
    CHECK(mentions(problems, "unknown site"));
}

std::string sample(const std::string& name) {
    return std::string(RELIEFROUTE_SOURCE_DIR) + "/data/sample/" + name;
}

// 7. Real allocator output on every sample passes, for both A1 and A2
void testAllocatorsOnSamplesAreValid() {
    for (const char* name : {"basic", "motivating", "invalid", "large"}) {
        const LoadedData d = SampleLoader().load(sample(name));
        CHECK(AllocationValidator().isValid(d, LinkMaxFlowAllocator().allocate(d)));
        CHECK(AllocationValidator().isValid(d, LinkGreedyAllocator().allocate(d)));
    }
}

}  // namespace

void runAllocationValidatorTests() {
    RUN_TEST(testValidAndEmptyResults);
    RUN_TEST(testNotAnAllowedLink);
    RUN_TEST(testOverLinkCapacity);
    RUN_TEST(testOverSupply);
    RUN_TEST(testOverDemand);
    RUN_TEST(testDuplicateAndUnknownIds);
    RUN_TEST(testAllocatorsOnSamplesAreValid);
}
