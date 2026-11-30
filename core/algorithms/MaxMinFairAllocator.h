/* A5: max-min fair allocation (the equity benchmark)
 Phase 1 (fairness): find the largest common fill rate lambda such that EVERY
 reachable site i can receive floor(lambda * demand_i) kits at the same time
 and ship exactly that a site is reachable if it has at least one link with
 capacity > 0 from a depot with supply > 0; unreachable sites get nothing
 whatever happens, so they must not force lambda down to 0
 Phase 2 (leftover): the stock, demand and link capacity still left after
 phase 1 are handed to a second method, by default A4 (urgency-weighted
 min-cost flow), so the stock left after the fair share goes to the most
 urgent sites it can reach; any other AllocationStrategy can be passed in
 Phase 2 never moves a phase 1 shipment, so A5 can deliver fewer kits than
 A2 when a fair phase 1 shipment blocks a route the maximum flow needs

 lambda is searched over its only possible break points the fractions k/d_j
 (k = 0..d_j) of each reachable site's demand: between two consecutive
 fractions no floor(lambda * d_i) changes so the largest feasible break
 point is the exact answer the fractions are kept as integer pairs, so no
 floating-point rounding can move a floor */
#pragma once

#include <memory>
#include <string>

#include "algorithms/AllocationStrategy.h"
#include "domain/Allocation.h"
#include "io/SampleLoader.h"

class MaxMinFairAllocator : public AllocationStrategy {
public:
    /* leftover: the method that distributes what phase 1 leaves nullptr
       (the default) means A4 min-cost flow
       Time O(1) space O(1) */
    explicit MaxMinFairAllocator(std::shared_ptr<const AllocationStrategy> leftover = nullptr);

    // Time O(1) space O(1)
    std::string id() const override { return "A5"; }
    std::string name() const override { return "max-min fair"; }

    /* Returns the phase 1 shipments plus the leftover method's shipments,
       added together per link with methodId "A5"
       Throws std::invalid_argument for the same inputs as A2
       (LinkMaxFlowAllocator::validate)
       m depots, n sites, L links, V = m + n + 2, E = m + n + L,
       C = sum over reachable sites of (demand + 1) candidate fill rates
       Time O(C log C) to sort the candidates + O(log C) max-flow runs of
       O(V E^2) each + one leftover run; space O(C + V + E) */
    AllocationResult allocate(const LoadedData& data) const override;

private:
    std::shared_ptr<const AllocationStrategy> leftover_;
};
