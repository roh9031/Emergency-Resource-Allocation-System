#include "algorithms/AllocatorFactory.h"

#include <stdexcept>

#include "algorithms/LinkGreedyAllocator.h"
#include "algorithms/LinkMaxFlowAllocator.h"
#include "algorithms/MaxMinFairAllocator.h"

namespace {

/* LinkGreedyAllocator (A1) does not implement AllocationStrategy yet (that is
   part of the A1 iteration 4 work) this adapter lets the factory offer it
   now delete it and use make_unique<LinkGreedyAllocator>() once A1 derives
   from AllocationStrategy */
class GreedyAdapter : public AllocationStrategy {
public:
    // Same cost as LinkGreedyAllocator::allocate
    AllocationResult allocate(const LoadedData& data) const override {
        return LinkGreedyAllocator().allocate(data);
    }
    std::string id() const override { return "A1"; }
    std::string name() const override { return "greedy (urgency first)"; }
};

}  // namespace

// Time O(1) space O(1)
std::vector<std::string> AllocatorFactory::availableIds() {
    return {"A1", "A2", "A5"};
}

// Time O(1) space O(1)
std::unique_ptr<AllocationStrategy> AllocatorFactory::create(const std::string& id) {
    if (id == "A1") return std::make_unique<GreedyAdapter>();
    if (id == "A2") return std::make_unique<LinkMaxFlowAllocator>();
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
