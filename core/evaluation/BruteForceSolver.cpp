#include "evaluation/BruteForceSolver.h"

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "algorithms/CostScale.h"

namespace {

// Linear scans are fine here: the solver only runs on tiny instances
int indexOfDepot(const LoadedData& data, int id) {
    for (std::size_t i = 0; i < data.depots.size(); ++i) {
        if (data.depots[i].id() == id) return static_cast<int>(i);
    }
    return -1;
}

int indexOfSite(const LoadedData& data, int id) {
    for (std::size_t j = 0; j < data.sites.size(); ++j) {
        if (data.sites[j].id() == id) return static_cast<int>(j);
    }
    return -1;
}

int smallest(int a, int b, int c) {
    const int s = a < b ? a : b;
    return s < c ? s : c;
}

// Depth-first search over links: state shared by all recursion levels
struct Search {
    std::vector<int> linkDepot;      // depot index of link k
    std::vector<int> linkSite;       // site index of link k
    std::vector<int> linkCap;        // capacity of link k
    std::vector<long long> weight;   // scaled urgency of site j
    std::vector<int> supplyLeft;     // per depot
    std::vector<int> demandLeft;     // per site
    std::vector<int> units;          // current choice per link
    std::vector<int> bestUnits;
    long long bestValue = -1;
    long long bestTotal = -1;

    /* Tries every amount on link k, then recurses to k + 1
       value/total are the weighted value and units of links 0..k-1 */
    void explore(std::size_t k, long long value, long long total) {
        if (k == units.size()) {
            if (value > bestValue || (value == bestValue && total > bestTotal)) {
                bestValue = value;
                bestTotal = total;
                bestUnits = units;
            }
            return;
        }
        const int d = linkDepot[k];
        const int s = linkSite[k];
        const int most = smallest(linkCap[k], supplyLeft[d], demandLeft[s]);
        for (int x = 0; x <= most; ++x) {
            units[k] = x;
            supplyLeft[d] -= x;
            demandLeft[s] -= x;
            explore(k + 1, value + x * weight[s], total + x);
            supplyLeft[d] += x;  // undo before trying the next amount
            demandLeft[s] += x;
        }
        units[k] = 0;
    }
};

}  // namespace

/* Pseudocode
   map every link to (depot index, site index); check capacities
   P = product over links of (min(cap, supply, demand) + 1); if P > limit: throw
   explore(k, value, total):
       if k == L: keep this allocation if value (then total) is the best so far
       for x = 0 .. min(cap_k, supplyLeft[d_k], demandLeft[s_k]):
           take x units on link k, explore(k + 1, value + x * w[s_k], total + x),
           give the x units back
   Time O(P + L (m + n)), space O(L + m + n) */
BruteForceSolver::Optimum BruteForceSolver::solve(const LoadedData& data) const {
    Search search;
    for (const Site& site : data.sites) {
        search.weight.push_back(std::llround(site.urgency() * kCostScale));
        search.demandLeft.push_back(site.demand());
    }
    for (const Depot& depot : data.depots) {
        search.supplyLeft.push_back(depot.supply());
    }

    long long space = 1;
    for (const Link& link : data.links) {
        const int d = indexOfDepot(data, link.depotId);
        const int s = indexOfSite(data, link.siteId);
        if (d == -1 || s == -1) {
            throw std::invalid_argument("BruteForceSolver: unknown depot or site in link " +
                                        std::to_string(link.depotId) + " -> " +
                                        std::to_string(link.siteId));
        }
        if (link.capacity < 0) {
            throw std::invalid_argument("BruteForceSolver: negative capacity");
        }
        search.linkDepot.push_back(d);
        search.linkSite.push_back(s);
        search.linkCap.push_back(link.capacity);

        const int choices =
            smallest(link.capacity, data.depots[d].supply(), data.sites[s].demand()) + 1;
        space *= choices;
        if (space > kMaxSearchSpace) {
            throw std::length_error("BruteForceSolver: instance too large to enumerate");
        }
    }

    search.units.assign(data.links.size(), 0);
    search.explore(0, 0, 0);

    Optimum best{search.bestValue, search.bestTotal, AllocationResult("BF")};
    for (std::size_t k = 0; k < data.links.size(); ++k) {
        best.allocation.add(data.links[k].depotId, data.links[k].siteId, search.bestUnits[k]);
    }
    return best;
}
