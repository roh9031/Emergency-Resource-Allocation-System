#include "algorithms/AllocatorFactory.h"

#include <stdexcept>

#include "algorithms/LinkGreedyAllocator.h"
#include "algorithms/LinkLexicographicFlowAllocator.h"
#include "algorithms/LinkMinCostFlowAllocator.h"
#include "algorithms/LinkMaxFlowAllocator.h"
#include "algorithms/MaxMinFairAllocator.h"

namespace {

}  // namespace

// Time O(1) space O(1)
std::vector<std::string> AllocatorFactory::availableIds() {
    return {"A1", "A2", "A3", "A4", "A5"};
}

// Time O(1) space O(1)
std::unique_ptr<AllocationStrategy> AllocatorFactory::create(const std::string& id) {
    if (id == "A1") return std::make_unique<LinkGreedyAllocator>();
    if (id == "A2") return std::make_unique<LinkMaxFlowAllocator>();
    if (id == "A3") return std::make_unique<LinkLexicographicFlowAllocator>();
    if (id == "A4") return std::make_unique<LinkMinCostFlowAllocator>();
    // A5's leftover phase uses A2 until A4 exists (see MaxMinFairAllocator.h)
    if (id == "A5") return std::make_unique<MaxMinFairAllocator>();
    throw std::invalid_argument("AllocatorFactory: method '" + id +
                                "' is not available in this build");
}

// Time O(k) space O(k)
std::vector<std::unique_ptr<AllocationStrategy>> AllocatorFactory::createAll() {
    std::vector<std::unique_ptr<AllocationStrategy>> all;
    for (const std::string& id : availableIds()) {
        all.push_back(create(id));
    }
    return all;
}
