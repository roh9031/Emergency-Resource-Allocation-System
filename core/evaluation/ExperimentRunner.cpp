#include "evaluation/ExperimentRunner.h"

#include <cstddef>
#include <stdexcept>
#include <vector>

#include "algorithms/BinarySearch.h"
#include "algorithms/MergeSort.h"
#include "evaluation/AllocationValidator.h"
#include "evaluation/InstanceGenerator.h"
#include "evaluation/Timer.h"

namespace {

// Site id -> position, sorted for BinarySearch
struct IdIndex {
    int id;
    int index;
};

}  // namespace

/* Pseudocode
   sort (site id, position) pairs; received[j] = 0; linked[j] = false
   for each shipment: j = BinarySearch(site id); received[j] += units
   for each link: linked[site] = true
   delivered = sum units; weighted = sum units x urgency
   coverage = delivered / demand; for each site with demand > 0:
       if received == 0: sitesWithNothing++
       if linked: minFill = min(minFill, received / demand)
   valid = AllocationValidator.isValid
   Time O((K + L) log n + n log n) + validator; space O(n) + validator */
ExperimentRunner::Row ExperimentRunner::measure(const LoadedData& data,
                                                const AllocationResult& result) {
    std::vector<IdIndex> sites;
    for (std::size_t j = 0; j < data.sites.size(); ++j) {
        sites.push_back({data.sites[j].id(), static_cast<int>(j)});
    }
    MergeSort<IdIndex>([](const IdIndex& a, const IdIndex& b) { return a.id < b.id; })
        .sort(sites);
    const BinarySearch<IdIndex, int> find([](const IdIndex& e) { return e.id; });

    std::vector<long long> received(data.sites.size(), 0);
    std::vector<bool> linked(data.sites.size(), false);
    Row row{};
    row.method = result.methodId();
    row.runtimeMs = result.runtimeMs();

    for (const Allocation& a : result.shipments()) {
        const int pos = find.find(sites, a.siteId);
        if (pos == -1) continue;  // the validator reports unknown sites
        const int j = sites[pos].index;
        received[j] += a.units;
        row.delivered += a.units;
        row.weighted += a.units * data.sites[j].urgency();
    }
    for (const Link& l : data.links) {
        const int pos = find.find(sites, l.siteId);
        if (pos != -1 && l.capacity > 0) linked[sites[pos].index] = true;
    }

    row.minFill = 1.0;
    for (std::size_t j = 0; j < data.sites.size(); ++j) {
        const int demand = data.sites[j].demand();
        row.demand += demand;
        if (demand == 0) continue;
        if (received[j] == 0) ++row.sitesWithNothing;
        if (linked[j]) {
            const double fill = static_cast<double>(received[j]) / demand;
            if (fill < row.minFill) row.minFill = fill;
        }
    }
    for (const Depot& d : data.depots) row.supply += d.supply();
    row.coverage = row.demand > 0 ? static_cast<double>(row.delivered) / row.demand : 0.0;
    row.valid = AllocationValidator().isValid(data, result);
    return row;
}

/* Pseudocode
   for n in sizes, rho in scarcities, r in reaches, c in shares, s in 1..seeds:
       data = InstanceGenerator.generate(n, max(1, n / sitesPerDepot), rho, r, c, s)
       for each method: time allocate(data), row = measure(data, result)
       best = max weighted over this instance's rows
       gap = (best - weighted) / best for each row (0 if best == 0)
   Time and space as documented in the header */
std::vector<ExperimentRunner::Row> ExperimentRunner::run(
    const Grid& grid, const std::vector<std::unique_ptr<AllocationStrategy>>& methods) const {
    if (grid.seeds < 1 || grid.sitesPerDepot < 1) {
        throw std::invalid_argument("ExperimentRunner: seeds and sitesPerDepot must be >= 1");
    }
    if (methods.empty()) {
        throw std::invalid_argument("ExperimentRunner: no methods to run");
    }

    std::vector<Row> rows;
    for (int n : grid.sizes) {
        const int m = n / grid.sitesPerDepot > 0 ? n / grid.sitesPerDepot : 1;
        for (double rho : grid.scarcities) {
            for (double reach : grid.reaches) {
                for (double critical : grid.criticalShares) {
                    for (int s = 1; s <= grid.seeds; ++s) {
                        const unsigned seed = static_cast<unsigned>(s);
                        const LoadedData data =
                            InstanceGenerator().generate({n, m, rho, reach, critical, seed});

                        const std::size_t first = rows.size();
                        for (const auto& method : methods) {
                            Timer timer;
                            timer.start();
                            AllocationResult result = method->allocate(data);
                            timer.stop();
                            result.setRuntimeMs(timer.elapsedMs());

                            Row row = measure(data, result);
                            row.seed = seed;
                            row.sites = n;
                            row.depots = m;
                            row.scarcity = rho;
                            row.reach = reach;
                            row.criticalShare = critical;
                            rows.push_back(row);
                        }

                        // Gap against the best method on this same instance
                        double best = 0.0;
                        for (std::size_t r = first; r < rows.size(); ++r) {
                            if (rows[r].weighted > best) best = rows[r].weighted;
                        }
                        for (std::size_t r = first; r < rows.size(); ++r) {
                            rows[r].gap = best > 0.0 ? (best - rows[r].weighted) / best : 0.0;
                        }
                    }
                }
            }
        }
    }
    return rows;
}
