/* Batch mode for the experiments (no prompts)
   reliefroute-experiments <out.csv> [seeds]
       every available method over the default synthetic grid (scarcity x
       reach x critical share x size, seeds 1..seeds); prints mean gap,
       coverage and minimum fill rate per method and scarcity level
   reliefroute-experiments --timing <out.csv> [repeats]
       runtime vs size: sizes {50, 100, 200, 500, 1000}, one setting
       (rho 0.5, reach 0.25, critical 0.3), 5 seeds, every method run
       `repeats` times per instance (default 10) and the mean reported;
       prints mean runtime and gap per (method, size)
   reliefroute-experiments --folders <out.csv> <folder> [<folder> ...]
       every available method on each scenario folder (sites.csv, depots.csv,
       links.csv), e.g. the real-data case study; prints one line per
       (folder, method)
 Either way: one CSV row per (instance, method), and every allocation is
 checked by AllocationValidator (exit code 1 if any fails)
 This is the I/O layer around ExperimentRunner; the numbers come from there */
#pragma once

#include <iosfwd>
#include <string>
#include <vector>

#include "evaluation/ExperimentRunner.h"

class BatchRunner {
public:
    /* The proposal's grid, minus the two largest sizes (1000 and 5000 sites
       take minutes per instance for A5):
       sizes {50, 200}, scarcity {0.3, 0.5, 0.7, 0.9, 1.1},
       reach {0.1, 0.25, 0.5, 1.0}, critical share {0.1, 0.3, 0.5}
       Time O(1) space O(1) */
    static ExperimentRunner::Grid defaultGrid(int seeds);

    /* The --timing grid described above. Time O(1) space O(1) */
    static ExperimentRunner::Grid timingGrid(int repeats);

    /* Mean runtime, gap and coverage per (method, size), in first-seen
       order. Time O(R G), G = number of groups; space O(G) */
    static void writeTimingSummary(const std::vector<ExperimentRunner::Row>& rows,
                                   std::ostream& out);

    /* Header line, then one comma-separated line per row
       Time O(R) space O(1), R = number of rows */
    static void writeCsv(const std::vector<ExperimentRunner::Row>& rows, std::ostream& out);

    /* Mean gap, coverage and min fill per (method, scarcity), in first-seen
       order. Linear scan over the groups: there are only (methods x
       scarcities) of them
       Time O(R G), G = number of groups; space O(G) */
    static void writeSummary(const std::vector<ExperimentRunner::Row>& rows, std::ostream& out);

    /* One line per row: scenario, method, kits, weighted value, gap,
       coverage, min fill, sites with nothing, runtime
       Time O(R) space O(1) */
    static void writeScenarioTable(const std::vector<ExperimentRunner::Row>& rows,
                                   std::ostream& out);

    /* Parses argv, runs, writes the CSV file and prints the summary to out
       Returns 0 on success; 1 (with a message on err) for bad arguments or a
       file that cannot be written. Also reports any invalid allocation
       Time: the experiment's cost; space O(R) */
    static int run(int argc, char* argv[], std::ostream& out, std::ostream& err);
};
