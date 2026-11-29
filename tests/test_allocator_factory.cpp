// Unit tests for AllocatorFactory (core/algorithms/AllocatorFactory.h)
#include <cstddef>
#include <stdexcept>
#include <string>

#include "algorithms/AllocatorFactory.h"
#include "evaluation/AllocationValidator.h"
#include "io/SampleLoader.h"
#include "test_harness.h"

#ifndef RELIEFROUTE_SOURCE_DIR
#define RELIEFROUTE_SOURCE_DIR "."
#endif

namespace {

// 1. Every available id creates a method that reports that same id, and its
//    result carries the id too (no mix-up between ids and classes)
void testCreateEachId() {
    for (const std::string& id : AllocatorFactory::availableIds()) {
        const auto method = AllocatorFactory::create(id);
        CHECK(method != nullptr);
        CHECK_EQ(method->id(), id);
        CHECK(!method->name().empty());
        CHECK_EQ(method->allocate(LoadedData{}).methodId(), id);
    }
}

// 2. Unknown and not-yet-available ids are rejected with a clear exception
void testUnknownIdsThrow() {
    CHECK_THROWS(AllocatorFactory::create("A9"), std::invalid_argument);
    CHECK_THROWS(AllocatorFactory::create(""), std::invalid_argument);
    CHECK_THROWS(AllocatorFactory::create("a1"), std::invalid_argument);  // ids are exact
}

// 3. createAll returns one method per available id, in order, and each one
//    produces a valid allocation on a real sample (polymorphic use)
void testCreateAllRunsEveryMethod() {
    const auto ids = AllocatorFactory::availableIds();
    const auto all = AllocatorFactory::createAll();
    CHECK_EQ(all.size(), ids.size());
    const LoadedData d = SampleLoader().load(std::string(RELIEFROUTE_SOURCE_DIR) +
                                             "/data/sample/invalid");
    for (std::size_t i = 0; i < all.size() && i < ids.size(); ++i) {
        CHECK_EQ(all[i]->id(), ids[i]);
        CHECK(AllocationValidator().isValid(d, all[i]->allocate(d)));
    }
}

}  // namespace

void runAllocatorFactoryTests() {
    RUN_TEST(testCreateEachId);
    RUN_TEST(testUnknownIdsThrow);
    RUN_TEST(testCreateAllRunsEveryMethod);
}
