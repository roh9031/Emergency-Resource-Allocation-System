/* Runs every allocation method on every instance of a parameter grid and
 records one row per (instance, method): the numbers the research question
 needs ("when is greedy good enough?")
 No file or console I/O here; BatchRunner (cli/) writes the rows as CSV

 Metrics per row (computed here until MetricsCalculator is merged):
   delivered      total kits shipped
   weighted       urgency-weighted delivery, sum of kits x site urgency
   gap            (best weighted on this instance - weighted) / best weighted,
                  0 if the best is 0. "best" is over the methods run; once A4
                  (the exact optimum) is among them it is the optimality gap
   coverage       delivered / total demand (0 if demand is 0)
   minFill        smallest delivered/demand over sites that have demand and
                  at least one link; 1 if there are none
   sitesWithNothing  sites with demand > 0 that receive 0 kits
   runtimeMs      wall time of allocate() (Timer)
   valid          the AllocationValidator found no violation */
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "algorithms/AllocationStrategy.h"
#include "io/SampleLoader.h"

class ExperimentRunner {
public:
    struct Grid {
        std::vector<int> sizes;              // number of sites n
        std::vector<double> scarcities;      // rho
        std::vector<double> reaches;         // link probability
        std::vector<double> criticalShares;  // share of critical sites
        int seeds;                           // seeds 1..seeds per cell
        int sitesPerDepot;                   // depots = max(1, n / sitesPerDepot)
        int repeats = 1;                     // timed runs per method, runtime = mean
    };

    struct Row {
        std::string scenario;  // "synthetic" for grid rows, a folder name otherwise
        std::string method;
        unsigned seed;
        int sites;
        int depots;
        double scarcity;
        double reach;
        double criticalShare;
        long long demand;
        long long supply;
        long long delivered;
        double weighted;
        double gap;
        double coverage;
        double minFill;
        int sitesWithNothing;
        double runtimeMs;
        bool valid;
    };

    /* Throws std::invalid_argument if seeds < 1, sitesPerDepot < 1,
       repeats < 1 or methods is empty (generator errors propagate)
       Rows are ordered by size, scarcity, reach, critical share, seed, then
       method in the given order
       Time: sum over the I = |sizes| |scarcities| |reaches| |shares| seeds
       instances of (generation O(n m) + every method's own cost + metrics
       O(K (log m + log n) + L)), space O(I k) rows, k = number of methods */
    std::vector<Row> run(const Grid& grid,
                         const std::vector<std::unique_ptr<AllocationStrategy>>& methods) const;

    /* Runs every method on one given instance (e.g. a real-data folder)
       and returns one row per method, labelled `scenario`, with gap filled in.
       Each method runs `repeats` times on the same data and runtimeMs is the
       mean (the metrics come from the last run; every run gives the same
       allocation). Throws std::invalid_argument if repeats < 1.
       Grid fields (seed, scarcity, reach, critical share) are left at 0;
       sites and depots are the instance's counts
       Throws std::invalid_argument if methods is empty
       Time: the methods' costs + measure() per method; space O(k) rows */
    std::vector<Row> runOnInstance(
        const std::string& scenario, const LoadedData& data,
        const std::vector<std::unique_ptr<AllocationStrategy>>& methods,
        int repeats = 1) const;

    /* Metrics of one result on one instance (gap left at 0; run() fills it
       in once every method has run). Public so it can be tested directly
       Time O(K log K + L log L + n log n + m log m) for the validator plus
       O((K + L) log n) for the sums; space O(K + L + n + m) */
    static Row measure(const LoadedData& data, const AllocationResult& result);
};
