#include "service/AllocationService.h"

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "algorithms/AllocationStrategy.h"
#include "algorithms/AllocatorFactory.h"
#include "algorithms/BinarySearch.h"
#include "algorithms/MergeSort.h"
#include "evaluation/Timer.h"

namespace {

using IdIndex = std::pair<int, int>;  // (real id, position in the data vector)

// (id, position) pairs sorted by id with our MergeSort, ready for BinarySearch
// Time O(k log k) space O(k)
std::vector<IdIndex> sortedById(std::vector<IdIndex> pairs) {
    MergeSort<IdIndex>([](const IdIndex& a, const IdIndex& b) { return a.first < b.first; })
        .sort(pairs);
    return pairs;
}

const BinarySearch<IdIndex, int>& idFinder() {
    static const BinarySearch<IdIndex, int> finder([](const IdIndex& p) { return p.first; });
    return finder;
}

// Kits received per site (data.sites order) and the fill rates
// Time O(n log n + K log n) space O(n)
std::vector<AllocationService::SiteFill> siteFills(const LoadedData& data,
                                                   const AllocationResult& result) {
    std::vector<IdIndex> pairs;
    for (std::size_t j = 0; j < data.sites.size(); ++j) {
        pairs.push_back({data.sites[j].id(), static_cast<int>(j)});
    }
    const std::vector<IdIndex> byId = sortedById(pairs);
    std::vector<long long> received(data.sites.size(), 0);
    for (const Allocation& a : result.shipments()) {
        const int k = idFinder().find(byId, a.siteId);
        if (k != -1) received[byId[k].second] += a.units;
    }
    std::vector<AllocationService::SiteFill> fills;
    for (std::size_t j = 0; j < data.sites.size(); ++j) {
        const int demand = data.sites[j].demand();
        const double fill = demand > 0 ? static_cast<double>(received[j]) / demand : 1.0;
        fills.push_back({data.sites[j].id(), received[j], demand, fill});
    }
    return fills;
}

}  // namespace

/* Pseudocode
   ids = methodIds, or every available id if empty; reject repeats
   for each id: method = factory.create(id)            <- unknown id throws
       time allocate(data); row = measure(data, result); fills = siteFills
   best = max weighted (first on ties); gap = (best - weighted) / best
   Time and space as documented in the header */
AllocationService::RunReport AllocationService::run(
    const LoadedData& data, const std::vector<std::string>& methodIds) const {
    const std::vector<std::string> ids =
        methodIds.empty() ? AllocatorFactory::availableIds() : methodIds;
    for (std::size_t i = 0; i < ids.size(); ++i) {
        for (std::size_t j = 0; j < i; ++j) {
            if (ids[i] == ids[j]) {
                throw std::invalid_argument("method '" + ids[i] + "' requested twice");
            }
        }
    }
    std::vector<std::unique_ptr<AllocationStrategy>> methods;
    for (const std::string& id : ids) {
        methods.push_back(AllocatorFactory::create(id));  // validates every id first
    }

    RunReport report;
    for (const auto& method : methods) {
        Timer timer;
        timer.start();
        AllocationResult result = method->allocate(data);
        timer.stop();
        result.setRuntimeMs(timer.elapsedMs());

        ExperimentRunner::Row row = ExperimentRunner::measure(data, result);
        row.sites = static_cast<int>(data.sites.size());
        row.depots = static_cast<int>(data.depots.size());
        std::vector<SiteFill> fills = siteFills(data, result);
        report.results.push_back({method->name(), row, std::move(result), std::move(fills)});
    }

    for (const MethodRun& r : report.results) {
        if (report.bestMethod.empty() || r.metrics.weighted > report.bestWeighted) {
            report.bestMethod = r.metrics.method;
            report.bestWeighted = r.metrics.weighted;
        }
    }
    for (MethodRun& r : report.results) {
        r.metrics.gap = report.bestWeighted > 0.0
                            ? (report.bestWeighted - r.metrics.weighted) / report.bestWeighted
                            : 0.0;
    }
    for (const Site& s : data.sites) report.totalDemand += s.demand();
    for (const Depot& d : data.depots) report.totalSupply += d.supply();
    report.unreachableSites = unreachableSites(data);
    return report;
}

/* Pseudocode
   rows = ExperimentRunner.run(grid, every method)   <- ordered cell, seed, method
   per cell: k methods x seeds rows; for method index i, average rows i, i + k, ...
   Time and space as documented in the header */
AllocationService::GridReport AllocationService::runGrid(const ExperimentRunner::Grid& grid) const {
    const auto methods = AllocatorFactory::createAll();
    const std::vector<ExperimentRunner::Row> rows = ExperimentRunner().run(grid, methods);

    GridReport report;
    report.rows = static_cast<int>(rows.size());
    const std::size_t k = methods.size();
    const std::size_t perCell = k * static_cast<std::size_t>(grid.seeds);
    for (std::size_t first = 0; first + perCell <= rows.size(); first += perCell) {
        const ExperimentRunner::Row& head = rows[first];
        for (std::size_t i = 0; i < k; ++i) {
            double gapSum = 0.0, gapMax = 0.0, fillSum = 0.0, msSum = 0.0;
            for (std::size_t r = first + i; r < first + perCell; r += k) {
                gapSum += rows[r].gap;
                if (rows[r].gap > gapMax) gapMax = rows[r].gap;
                fillSum += rows[r].minFill;
                msSum += rows[r].runtimeMs;
            }
            const double n = static_cast<double>(grid.seeds);
            report.cells.push_back({head.sites, head.scarcity, head.reach, head.criticalShare,
                                    rows[first + i].method, gapSum / n, gapMax, fillSum / n,
                                    msSum / n});
        }
    }
    return report;
}

/* Pseudocode
   sort (depot id, position) with MergeSort; for each override:
       binary search the depot (unknown -> throw); repeated depot or units < 0 -> throw
   copy data and rebuild each overridden Depot with its new supply
   Time and space as documented in the header */
LoadedData AllocationService::withSupply(const LoadedData& data,
                                         const std::vector<std::pair<int, int>>& overrides) {
    std::vector<IdIndex> pairs;
    for (std::size_t i = 0; i < data.depots.size(); ++i) {
        pairs.push_back({data.depots[i].id(), static_cast<int>(i)});
    }
    const std::vector<IdIndex> byId = sortedById(pairs);

    std::vector<int> newSupply(data.depots.size(), -1);  // -1 = unchanged
    for (const auto& o : overrides) {
        const int k = idFinder().find(byId, o.first);
        if (k == -1) {
            throw std::invalid_argument("supply override: unknown depot id " +
                                        std::to_string(o.first));
        }
        if (o.second < 0) {
            throw std::invalid_argument("supply override: negative supply for depot " +
                                        std::to_string(o.first));
        }
        const int pos = byId[k].second;
        if (newSupply[pos] != -1) {
            throw std::invalid_argument("supply override: depot " + std::to_string(o.first) +
                                        " given twice");
        }
        newSupply[pos] = o.second;
    }

    LoadedData copy = data;
    for (std::size_t i = 0; i < copy.depots.size(); ++i) {
        if (newSupply[i] == -1) continue;
        const Depot& d = data.depots[i];
        Depot replaced(d.id(), d.name(), newSupply[i], d.lat(), d.lon());
        replaced.setNode(d.node());
        copy.depots[i] = replaced;
    }
    return copy;
}

/* Pseudocode
   sort the site ids of links with capacity > 0 (MergeSort)
   a site is unreachable when BinarySearch does not find its id there
   Time and space as documented in the header */
std::vector<int> AllocationService::unreachableSites(const LoadedData& data) {
    std::vector<IdIndex> served;
    for (const Link& link : data.links) {
        if (link.capacity > 0) served.push_back({link.siteId, 0});
    }
    const std::vector<IdIndex> byId = sortedById(served);
    std::vector<int> out;
    for (const Site& s : data.sites) {
        if (idFinder().find(byId, s.id()) == -1) out.push_back(s.id());
    }
    return out;
}
