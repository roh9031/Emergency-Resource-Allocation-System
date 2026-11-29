#include "algorithms/LinkMinCostFlowAllocator.h"

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "algorithms/BinarySearch.h"
#include "algorithms/CostScale.h"
#include "algorithms/FlowNetwork.h"
#include "algorithms/MergeSort.h"

namespace {

using IdIndex = std::pair<int, int>;  // (real id, position in the data vector)

// Sorts (id, position) pairs by id with MergeSort so ids can be binary searched
// Time O(k log k) space O(k)
std::vector<IdIndex> sortedById(std::vector<IdIndex> pairs) {
    MergeSort<IdIndex>([](const IdIndex& a, const IdIndex& b) { return a.first < b.first; })
        .sort(pairs);
    return pairs;
}

// Throws on a negative id or a duplicate (adjacent after sorting)
// Time O(k) space O(1)
void checkIds(const std::vector<IdIndex>& sorted, const std::string& what) {
    for (std::size_t i = 0; i < sorted.size(); ++i) {
        if (sorted[i].first < 0) {
            throw std::invalid_argument("min-cost flow: negative " + what + " id " +
                                        std::to_string(sorted[i].first));
        }
        if (i > 0 && sorted[i - 1].first == sorted[i].first) {
            throw std::invalid_argument("min-cost flow: duplicate " + what + " id " +
                                        std::to_string(sorted[i].first));
        }
    }
}

std::string linkText(const Link& link) {
    return " (link " + std::to_string(link.depotId) + " -> " + std::to_string(link.siteId) + ")";
}

}  // namespace

std::string LinkMinCostFlowAllocator::id() const { return "A4"; }

bool LinkMinCostFlowAllocator::shouldStop(bool reachable, long long pathCost) const {
    return !reachable || pathCost >= 0;
}

/* Pseudocode
   validate (ids sorted with MergeSort; lookups with BinarySearch)
   S = 0, depot i -> node 1 + i, site j -> node 1 + m + j, T = m + n + 1
   addEdge(S, depot i, supply_i, 0)
   addEdge(site j, T, demand_j, -round(urgency_j * kCostScale))
   linkEdge[k] = addEdge(depot of link k, site of link k, capacity_k, 0)
   loop:
       path = net.bellmanFord(S, T)                  <- cheapest residual path
       if shouldStop(path.reachable, path.cost): stop
       net.augment(S, T)                             <- push its bottleneck
   for each link k: result.add(depotId_k, siteId_k, net.flowOn(linkEdge[k]))
   Time O(F * V * E) space O(V + E) */
AllocationResult LinkMinCostFlowAllocator::allocate(const LoadedData& data) const {
    const int m = static_cast<int>(data.depots.size());
    const int n = static_cast<int>(data.sites.size());

    // --- 1. Validate (before building anything)
    std::vector<IdIndex> depotPairs, sitePairs;
    for (int i = 0; i < m; ++i) depotPairs.push_back({data.depots[i].id(), i});
    for (int j = 0; j < n; ++j) sitePairs.push_back({data.sites[j].id(), j});
    const std::vector<IdIndex> depotsById = sortedById(depotPairs);
    const std::vector<IdIndex> sitesById = sortedById(sitePairs);
    checkIds(depotsById, "depot");
    checkIds(sitesById, "site");

    const BinarySearch<IdIndex, int> findId([](const IdIndex& p) { return p.first; });
    std::vector<Link> byPair = data.links;
    MergeSort<Link>([](const Link& a, const Link& b) {
        return a.siteId != b.siteId ? a.siteId < b.siteId : a.depotId < b.depotId;
    }).sort(byPair);
    for (std::size_t k = 0; k < byPair.size(); ++k) {
        const Link& link = byPair[k];
        if (link.capacity < 0) {
            throw std::invalid_argument("min-cost flow: negative capacity" + linkText(link));
        }
        if (findId.find(depotsById, link.depotId) == -1) {
            throw std::invalid_argument("min-cost flow: unknown depot id" + linkText(link));
        }
        if (findId.find(sitesById, link.siteId) == -1) {
            throw std::invalid_argument("min-cost flow: unknown site id" + linkText(link));
        }
        if (k > 0 && byPair[k - 1].siteId == link.siteId &&
            byPair[k - 1].depotId == link.depotId) {
            throw std::invalid_argument("min-cost flow: duplicate link" + linkText(link));
        }
    }

    // --- 2. Build the network (node numbers are positions, not real ids)
    const int source = 0;
    const int sink = m + n + 1;
    FlowNetwork net(m + n + 2);
    for (int i = 0; i < m; ++i) {
        net.addEdge(source, 1 + i, data.depots[i].supply(), 0);
    }
    for (int j = 0; j < n; ++j) {
        const long long cost = -std::llround(data.sites[j].urgency() * kCostScale);
        net.addEdge(1 + m + j, sink, data.sites[j].demand(), cost);
    }
    std::vector<int> linkEdge(data.links.size(), -1);
    for (std::size_t k = 0; k < data.links.size(); ++k) {
        const Link& link = data.links[k];
        const int d = depotsById[findId.find(depotsById, link.depotId)].second;
        const int s = sitesById[findId.find(sitesById, link.siteId)].second;
        linkEdge[k] = net.addEdge(1 + d, 1 + m + s, link.capacity, 0);
    }

    // --- 3. Successive shortest paths
    while (true) {
        const FlowNetwork::PathResult path = net.bellmanFord(source, sink);
        if (shouldStop(path.reachable, path.cost)) {
            break;
        }
        net.augment(source, sink);
    }

    // --- 4. Read the flow on every link back as shipments (real ids)
    AllocationResult result(id());
    for (std::size_t k = 0; k < data.links.size(); ++k) {
        result.add(data.links[k].depotId, data.links[k].siteId, net.flowOn(linkEdge[k]));
    }
    return result;
}
