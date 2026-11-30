#include "algorithms/MaxMinFairAllocator.h"

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

#include "algorithms/BinarySearch.h"
#include "algorithms/FlowNetwork.h"
#include "algorithms/LinkMaxFlowAllocator.h"
#include "algorithms/LinkMinCostFlowAllocator.h"
#include "algorithms/MergeSort.h"

namespace {

// A fill rate num/den kept exactly as two integers (den > 0)
struct Fraction {
    long long num;
    long long den;
};

// a < b without division: a.num/a.den < b.num/b.den  <=>  a.num*b.den < b.num*a.den
bool fractionLess(const Fraction& a, const Fraction& b) {
    return a.num * b.den < b.num * a.den;
}

// Real id -> position in the input vector sorted by id for BinarySearch
struct IdIndex {
    long long key;
    int index;
};

long long pairKey(int depotId, int siteId) {
    return (static_cast<long long>(depotId) << 32) + static_cast<long long>(siteId);
}

// Sorts (key, position) entries so BinarySearch can map a key to a position
// Time O(k log k) space O(k)
std::vector<IdIndex> sortedByKey(std::vector<IdIndex> entries) {
    MergeSort<IdIndex>([](const IdIndex& a, const IdIndex& b) { return a.key < b.key; })
        .sort(entries);
    return entries;
}

const BinarySearch<IdIndex, long long> findKey([](const IdIndex& e) { return e.key; });

// Position for `key`, assuming it is present (validate() guarantees that)
int positionOf(const std::vector<IdIndex>& sorted, long long key) {
    return sorted[findKey.find(sorted, key)].index;
}

// The A2 network (same node numbering) with a chosen cap on every site arc
struct Built {
    FlowNetwork net;
    std::vector<int> linkEdge;  // arc id of each link, as in A2
    int source;
    int sink;
};

/* source -> depot i (supply), depot -> site per link (capacity),
   site j -> sink (siteCap[j])
   Time O(m + n + L) space O(V + E) */
Built build(const LoadedData& data, const std::vector<int>& depotOf,
            const std::vector<int>& siteOf, const std::vector<int>& siteCap) {
    const int m = static_cast<int>(data.depots.size());
    const int n = static_cast<int>(data.sites.size());
    Built b{FlowNetwork(m + n + 2), std::vector<int>(data.links.size(), -1), 0, m + n + 1};
    for (int i = 0; i < m; ++i) {
        b.net.addEdge(b.source, 1 + i, data.depots[i].supply());
    }
    for (int j = 0; j < n; ++j) {
        b.net.addEdge(1 + m + j, b.sink, siteCap[j]);
    }
    for (std::size_t k = 0; k < data.links.size(); ++k) {
        b.linkEdge[k] = b.net.addEdge(1 + depotOf[k], 1 + m + siteOf[k], data.links[k].capacity);
    }
    return b;
}

// floor(lambda * demand) for reachable sites, 0 for the others
// Time O(n) space O(n)
std::vector<int> capsAt(const LoadedData& data, const std::vector<bool>& reachable,
                        const Fraction& lambda) {
    std::vector<int> caps(data.sites.size(), 0);
    for (std::size_t j = 0; j < data.sites.size(); ++j) {
        if (reachable[j]) {
            caps[j] = static_cast<int>(lambda.num * data.sites[j].demand() / lambda.den);
        }
    }
    return caps;
}

/* lambda is feasible if a flow can fill every site arc of capsAt(lambda) at
   once, i.e. max flow == sum of those caps
   Time O(V E^2) space O(V + E) */
bool feasible(const LoadedData& data, const std::vector<int>& depotOf,
              const std::vector<int>& siteOf, const std::vector<bool>& reachable,
              const Fraction& lambda) {
    const std::vector<int> caps = capsAt(data, reachable, lambda);
    long long need = 0;
    for (int c : caps) need += c;
    Built b = build(data, depotOf, siteOf, caps);
    return b.net.maxFlow(b.source, b.sink) == need;
}

}  // namespace

// Time O(1) space O(1)
MaxMinFairAllocator::MaxMinFairAllocator(std::shared_ptr<const AllocationStrategy> leftover)
    : leftover_(leftover ? std::move(leftover)
                         : std::make_shared<const LinkMinCostFlowAllocator>()) {}

/* Pseudocode
   validate(data)                                   (same checks as A2)
   map each link to (depot position, site position) (sort ids + BinarySearch)
   reachable[j] = some link to j has capacity > 0 from a depot with supply > 0
   candidates = {0/1} + {k/d_j : reachable j, d_j > 0, k = 0..d_j}
   sort candidates (MergeSort, compared by cross-multiplication)
   lo = 0, hi = last                                 <- candidates[0] = 0 is feasible
   while lo < hi:                                    <- binary search on lambda
       mid = (lo + hi + 1) / 2
       if feasible(candidates[mid]): lo = mid else hi = mid - 1
   phase 1: max flow with site caps floor(candidates[lo] * d_j); f1[k] = flow on link k
   reduced data: supply - sent, demand - received, capacity - f1[k]
   r2 = leftover(reduced data)
   result A5: for each link k, f1[k] + units r2 shipped on link k
   Feasibility is monotone (lower caps are always easier to fill), which is
   what makes the binary search correct
   Time O(C log C + (log C) V E^2 + leftover), space O(C + V + E) */
AllocationResult MaxMinFairAllocator::allocate(const LoadedData& data) const {
    LinkMaxFlowAllocator::validate(data);

    // --- Map every link's real ids to vector positions
    std::vector<IdIndex> depotEntries, siteEntries, linkEntries;
    for (std::size_t i = 0; i < data.depots.size(); ++i) {
        depotEntries.push_back({data.depots[i].id(), static_cast<int>(i)});
    }
    for (std::size_t j = 0; j < data.sites.size(); ++j) {
        siteEntries.push_back({data.sites[j].id(), static_cast<int>(j)});
    }
    for (std::size_t k = 0; k < data.links.size(); ++k) {
        linkEntries.push_back(
            {pairKey(data.links[k].depotId, data.links[k].siteId), static_cast<int>(k)});
    }
    const std::vector<IdIndex> depots = sortedByKey(depotEntries);
    const std::vector<IdIndex> sites = sortedByKey(siteEntries);
    const std::vector<IdIndex> links = sortedByKey(linkEntries);

    std::vector<int> depotOf(data.links.size()), siteOf(data.links.size());
    std::vector<bool> reachable(data.sites.size(), false);
    for (std::size_t k = 0; k < data.links.size(); ++k) {
        depotOf[k] = positionOf(depots, data.links[k].depotId);
        siteOf[k] = positionOf(sites, data.links[k].siteId);
        if (data.links[k].capacity > 0 && data.depots[depotOf[k]].supply() > 0) {
            reachable[siteOf[k]] = true;
        }
    }

    // --- Candidate fill rates: the only values where some floor changes
    std::vector<Fraction> candidates{{0, 1}};
    for (std::size_t j = 0; j < data.sites.size(); ++j) {
        const int d = data.sites[j].demand();
        if (!reachable[j] || d == 0) continue;
        for (int k = 0; k <= d; ++k) {
            candidates.push_back({k, d});
        }
    }
    MergeSort<Fraction>(fractionLess).sort(candidates);

    // --- Binary search for the largest feasible candidate
    std::size_t lo = 0;
    std::size_t hi = candidates.size() - 1;
    while (lo < hi) {
        const std::size_t mid = (lo + hi + 1) / 2;  // round up so lo = mid always moves
        if (feasible(data, depotOf, siteOf, reachable, candidates[mid])) {
            lo = mid;
        } else {
            hi = mid - 1;
        }
    }

    // --- Phase 1: ship exactly floor(lambda * d_j) to every reachable site
    Built fair = build(data, depotOf, siteOf, capsAt(data, reachable, candidates[lo]));
    fair.net.maxFlow(fair.source, fair.sink);
    std::vector<int> f1(data.links.size());
    std::vector<int> sent(data.depots.size(), 0), received(data.sites.size(), 0);
    for (std::size_t k = 0; k < data.links.size(); ++k) {
        f1[k] = fair.net.flowOn(fair.linkEdge[k]);
        sent[depotOf[k]] += f1[k];
        received[siteOf[k]] += f1[k];
    }

    // --- Phase 2: hand what is left to the leftover method
    LoadedData rest;
    for (std::size_t i = 0; i < data.depots.size(); ++i) {
        const Depot& d = data.depots[i];
        rest.depots.emplace_back(d.id(), d.name(), d.supply() - sent[i], d.lat(), d.lon());
    }
    for (std::size_t j = 0; j < data.sites.size(); ++j) {
        const Site& s = data.sites[j];
        rest.sites.emplace_back(s.id(), s.name(), s.demand() - received[j], s.urgency(),
                                s.lat(), s.lon());
    }
    for (std::size_t k = 0; k < data.links.size(); ++k) {
        Link l = data.links[k];
        l.capacity -= f1[k];
        rest.links.push_back(l);
    }
    const AllocationResult extra = leftover_->allocate(rest);

    std::vector<int> total = f1;
    for (const Allocation& a : extra.shipments()) {
        const int pos = findKey.find(links, pairKey(a.depotId, a.siteId));
        if (pos == -1) {
            throw std::logic_error("MaxMinFairAllocator: leftover method shipped on a pair "
                                   "that is not a link");
        }
        total[links[pos].index] += a.units;
    }

    AllocationResult result("A5");
    for (std::size_t k = 0; k < data.links.size(); ++k) {
        result.add(data.links[k].depotId, data.links[k].siteId, total[k]);
    }
    return result;
}
