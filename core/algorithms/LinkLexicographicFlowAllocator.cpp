#include "algorithms/LinkLexicographicFlowAllocator.h"

std::string LinkLexicographicFlowAllocator::id() const { return "A3"; }

bool LinkLexicographicFlowAllocator::shouldStop(bool reachable, long long /*pathCost*/) const {
    return !reachable;
}
