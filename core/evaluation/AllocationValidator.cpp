#include "evaluation/AllocationValidator.h"

#include <cstddef>
#include <string>
#include <vector>

#include "algorithms/BinarySearch.h"
#include "algorithms/MergeSort.h"

namespace {

/* One number per (depot, site) pair so pairs can be sorted and searched as a
single key Ids are non-negative ints so depot * 2^32 + site is unique */
long long pairKey(int depotId, int siteId) {
    return (static_cast<long long>(depotId) << 32) + static_cast<long long>(siteId);
}

std::string pairText(int depotId, int siteId) {
    return "depot " + std::to_string(depotId) + " -> site " + std::to_string(siteId);
}

}  // namespace

/* Pseudocode
   links     = data.links sorted by (depotId, siteId)       (MergeSort)
   shipments = result shipments sorted by (depotId, siteId)  (MergeSort)
   depots, sites sorted by id; sent[d] = 0, received[s] = 0
   for each shipment k:
       if k > 0 and same pair as k-1: report duplicate
       d = BinarySearch(depots, depotId); s = BinarySearch(sites, siteId)
       if d or s missing: report unknown id, continue
       l = BinarySearch(links, pairKey)
       if l missing: report "not an allowed link"
       else if units > capacity(l): report over capacity
       sent[d] += units; received[s] += units
   for each depot d: if sent[d] > supply(d): report
   for each site s: if received[s] > demand(s): report
   Time O((K + L) log(K + L) + m log m + n log n + K (log m + log n)),
   space O(K + L + m + n) */
std::vector<std::string> AllocationValidator::check(const LoadedData& data,
                                                    const AllocationResult& result) const {
    std::vector<std::string> problems;

    // Sort copies so duplicates are adjacent and lookups can use BinarySearch
    std::vector<Link> links = data.links;
    MergeSort<Link>([](const Link& a, const Link& b) {
        return pairKey(a.depotId, a.siteId) < pairKey(b.depotId, b.siteId);
    }).sort(links);

    std::vector<Allocation> shipments = result.shipments();
    MergeSort<Allocation>([](const Allocation& a, const Allocation& b) {
        return pairKey(a.depotId, a.siteId) < pairKey(b.depotId, b.siteId);
    }).sort(shipments);

    std::vector<Depot> depots = data.depots;
    MergeSort<Depot>([](const Depot& a, const Depot& b) { return a.id() < b.id(); })
        .sort(depots);
    std::vector<Site> sites = data.sites;
    MergeSort<Site>([](const Site& a, const Site& b) { return a.id() < b.id(); }).sort(sites);

    const BinarySearch<Link, long long> findLink(
        [](const Link& l) { return pairKey(l.depotId, l.siteId); });
    const BinarySearch<Depot, int> findDepot([](const Depot& d) { return d.id(); });
    const BinarySearch<Site, int> findSite([](const Site& s) { return s.id(); });

    // long long totals: many int shipments cannot overflow
    std::vector<long long> sent(depots.size(), 0);
    std::vector<long long> received(sites.size(), 0);

    // Per-shipment checks
    for (std::size_t k = 0; k < shipments.size(); ++k) {
        const Allocation& a = shipments[k];
        const std::string where = pairText(a.depotId, a.siteId);

        if (k > 0 && shipments[k - 1].depotId == a.depotId &&
            shipments[k - 1].siteId == a.siteId) {
            problems.push_back("pair listed twice: " + where);
        }

        const int d = findDepot.find(depots, a.depotId);
        const int s = findSite.find(sites, a.siteId);
        if (d == -1) {
            problems.push_back("unknown depot: " + where);
        }
        if (s == -1) {
            problems.push_back("unknown site: " + where);
        }
        if (d == -1 || s == -1) {
            continue;  // totals cannot be attributed
        }

        const int l = findLink.find(links, pairKey(a.depotId, a.siteId));
        if (l == -1) {
            problems.push_back("not an allowed link: " + where);
        } else if (a.units > links[l].capacity) {
            problems.push_back("over link capacity: " + where + " ships " +
                               std::to_string(a.units) + ", capacity " +
                               std::to_string(links[l].capacity));
        }
        sent[d] += a.units;
        received[s] += a.units;
    }

    // --- Per-depot and per-site totals
    for (std::size_t i = 0; i < depots.size(); ++i) {
        if (sent[i] > depots[i].supply()) {
            problems.push_back("over supply: depot " + std::to_string(depots[i].id()) +
                               " ships " + std::to_string(sent[i]) + ", supply " +
                               std::to_string(depots[i].supply()));
        }
    }
    for (std::size_t j = 0; j < sites.size(); ++j) {
        if (received[j] > sites[j].demand()) {
            problems.push_back("over demand: site " + std::to_string(sites[j].id()) +
                               " receives " + std::to_string(received[j]) + ", demand " +
                               std::to_string(sites[j].demand()));
        }
    }
    return problems;
}

// Time and space as check
bool AllocationValidator::isValid(const LoadedData& data,
                                  const AllocationResult& result) const {
    return check(data, result).empty();
}
