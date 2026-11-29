/* Exhaustive optimum for TINY instances, used only as a test oracle
 Tries every integer number of units on every link and keeps the feasible
 allocation with the highest urgency-weighted delivery (sum of units x site
 urgency); ties go to the larger number of units. A4 (min-cost flow) must
 match its value on every tiny instance, and with equal urgencies its units
 must equal A2's maximum flow

 Urgencies are turned into integers with kCostScale (algorithms/CostScale.h),
 the same scaling the flow-based methods use, so values compare exactly */
#pragma once

#include "domain/Allocation.h"
#include "io/SampleLoader.h"

class BruteForceSolver {
public:
    struct Optimum {
        long long scaledValue;  // sum of units x llround(urgency x kCostScale)
        long long units;        // total units of that allocation
        AllocationResult allocation;  // method id "BF"
    };

    /* Largest number of allocations tried before giving up; the search space
       is the product over links of (most units the link could carry + 1) */
    static constexpr long long kMaxSearchSpace = 20000000;

    /* Throws std::invalid_argument if a link names an unknown depot or site
       or has a negative capacity, and std::length_error if the search space
       exceeds kMaxSearchSpace (the instance is not tiny)
       L links, P = product of (min(capacity, supply, demand) + 1) over links
       Time O(P) (each leaf is reached in O(1) because value and totals are
       updated incrementally) plus O(L (m + n)) to map ids; space O(L + m + n)
       (recursion depth L) */
    Optimum solve(const LoadedData& data) const;
};
