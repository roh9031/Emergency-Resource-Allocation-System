/* Single entry point for running allocation methods (the Facade the server,
 the CLI and the tests go through, so a result in the browser matches the
 experiments). No file or console I/O here.

 run():      every requested method on one instance, each result timed,
             validated and measured, with the gap to the best method of the
             run (the exact optimality gap when A4 is included) and the fill
             of every site, for the map and the comparison dashboard
 runGrid():  a synthetic grid through ExperimentRunner, averaged per
             (grid cell, method) so a heat map needs no arithmetic in the
             frontend
 withSupply(): the supply what-if (a copy with some depot supplies replaced)
 unreachableSites(): sites no method can serve (no link with capacity > 0) */
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "domain/Allocation.h"
#include "evaluation/ExperimentRunner.h"
#include "io/SampleLoader.h"

class AllocationService {
public:
    struct SiteFill {
        int siteId;
        long long received;
        int demand;
        double fill;  // received / demand, 1 when demand is 0
    };

    struct MethodRun {
        std::string name;              // display name of the method
        ExperimentRunner::Row metrics;  // delivered, weighted, gap, ... (method id inside)
        AllocationResult result;        // shipments (real ids) and runtime
        std::vector<SiteFill> sites;    // one per site, in data.sites order
    };

    struct RunReport {
        std::vector<MethodRun> results;  // in the order of the requested ids
        std::string bestMethod;          // highest weighted value (first on ties)
        double bestWeighted = 0.0;
        long long totalDemand = 0;
        long long totalSupply = 0;
        std::vector<int> unreachableSites;
    };

    struct GridCell {
        int size;
        double scarcity;
        double reach;
        double critical;
        std::string method;
        double meanGap;
        double maxGap;
        double meanMinFill;
        double meanRuntimeMs;
    };

    struct GridReport {
        std::vector<GridCell> cells;  // grid order (size, scarcity, reach, critical), then method
        int rows = 0;                 // individual runs averaged
    };

    /* Runs the methods `methodIds` (empty = every available method) on data
       Throws std::invalid_argument for an unknown or repeated method id, and
       whatever the methods throw for invalid data
       Time: the methods' own costs + O(K + n log n) per method for the fills
       (K shipments, n sites) + the validator inside measure(); space O(k (K + n)) */
    RunReport run(const LoadedData& data, const std::vector<std::string>& methodIds) const;

    /* Runs every available method on the grid and averages each (cell, method)
       over the seeds. Throws std::invalid_argument like ExperimentRunner::run
       Time: ExperimentRunner::run + O(rows); space O(rows) */
    GridReport runGrid(const ExperimentRunner::Grid& grid) const;

    /* Copy of data with depot supplies replaced, overrides = (depotId, units)
       Throws std::invalid_argument for an unknown depot id, a depot named
       twice, or negative units (the original is never changed)
       Time O(m log m + r log m), m depots, r overrides; space O(m + r) */
    static LoadedData withSupply(const LoadedData& data,
                                 const std::vector<std::pair<int, int>>& overrides);

    /* Ids of the sites that have no link with capacity > 0 (in data.sites order)
       Time O(L log L + n log L) with our MergeSort and BinarySearch; space O(L) */
    static std::vector<int> unreachableSites(const LoadedData& data);
};
