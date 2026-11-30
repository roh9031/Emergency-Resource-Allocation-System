/* A3: lexicographic flow = maximum number of kits first, then, among all
 allocations that deliver that maximum, the highest urgency-weighted value
 (min-cost MAXIMUM flow)

 Same network and successive-shortest-paths loop as A4; the only difference
 is the stop rule: A3 keeps augmenting while ANY path is left, even one that
 lowers the urgency value (pathCost >= 0), because one more kit always wins
 over value. Since each augmentation uses the cheapest path, the final flow
 is the cheapest one of maximum size.

 Compared with A2 (also maximum kits): same kit count, but A2 ignores urgency
 when several maximum allocations exist, A3 picks the most urgent one */
#pragma once

#include <string>

#include "algorithms/LinkMinCostFlowAllocator.h"

class LinkLexicographicFlowAllocator : public LinkMinCostFlowAllocator {
public:
    // "A3"
    std::string id() const override;
    std::string name() const override { return "lexicographic flow (max kits, then urgency)"; }

protected:
    // A3: stop only when no augmenting path is left. Time O(1) space O(1)
    bool shouldStop(bool reachable, long long pathCost) const override;
};
