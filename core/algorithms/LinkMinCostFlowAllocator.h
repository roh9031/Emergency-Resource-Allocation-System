/* A4 for the iteration 3/4 prototype: min-cost flow by successive shortest
 paths with Bellman-Ford, over the allowed links of the loaded data
 (same input as A1 and A2)

 Network: source -> depot i (cap supply_i, cost 0)
          depot -> site for each link (cap = link capacity, cost 0)
          site j -> sink (cap demand_j, cost -urgency_j * kCostScale)
 Every kit that reaches site j lowers the total cost by urgency_j, so the
 cheapest flow is the one with the highest urgency-weighted value.

 A4 keeps augmenting along the cheapest path while that path still lowers
 the cost (pathCost < 0): the result is the EXACT maximum urgency-weighted
 value, the benchmark A1 (greedy) and A2 (max flow) are measured against.
 Bellman-Ford is needed (not Dijkstra) because costs are negative.

 A3 (LinkLexicographicFlowAllocator) is the same code with a different stop
 rule, so A3 overrides only shouldStop() and id() */
#pragma once

#include <string>

#include "algorithms/AllocationStrategy.h"
#include "domain/Allocation.h"
#include "io/SampleLoader.h"

class LinkMinCostFlowAllocator : public AllocationStrategy {
public:
    virtual ~LinkMinCostFlowAllocator() = default;

    /* Returns one shipment per link that carries kits (REAL ids) and method id
       id(). Runtime is not set here; the caller times the run
       Throws std::invalid_argument (before any work) for a negative or
       duplicate depot or site id, a negative link capacity, a link to an
       unknown depot or site, or the same depot -> site link twice
       Empty data gives an empty result
       m depots, n sites, L links, V = m + n + 2 nodes, E = m + n + L arcs,
       F = kits delivered (at most total supply)
       Time O(F * V * E): at most F augmentations (each pushes >= 1 kit), one
       O(V * E) Bellman-Ford each, plus O((m + n + L) log(m + n + L)) setup
       Space O(V + E) */
    AllocationResult allocate(const LoadedData& data) const override;

    // "A4"
    std::string id() const override;

    std::string name() const override { return "min-cost flow (max urgency value)"; }

protected:
    /* Decides, after each Bellman-Ford, whether to stop augmenting
       A4: stop when no path is left or the cheapest path no longer lowers the
       cost (pathCost >= 0), i.e. one more kit would not add urgency value
       Time O(1) space O(1) */
    virtual bool shouldStop(bool reachable, long long pathCost) const;
};
