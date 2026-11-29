/* Batch mode for the experiments (no prompts)
   reliefroute-experiments <out.csv> [seeds]
 Runs every available method over the default grid (scarcity x reach x
 critical share x size, seeds 1..seeds), writes one CSV row per (instance,
 method) and prints a summary table: mean gap, mean coverage and mean minimum
 fill rate per method and scarcity level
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

    /* Header line, then one comma-separated line per row
       Time O(R) space O(1), R = number of rows */
    static void writeCsv(const std::vector<ExperimentRunner::Row>& rows, std::ostream& out);

    /* Mean gap, coverage and min fill per (method, scarcity), in first-seen
       order. Linear scan over the groups: there are only (methods x
       scarcities) of them
       Time O(R G), G = number of groups; space O(G) */
    static void writeSummary(const std::vector<ExperimentRunner::Row>& rows, std::ostream& out);

    /* Parses argv, runs, writes the CSV file and prints the summary to out
       Returns 0 on success; 1 (with a message on err) for bad arguments or a
       file that cannot be written. Also reports any invalid allocation
       Time: the experiment's cost; space O(R) */
    static int run(int argc, char* argv[], std::ostream& out, std::ostream& err);
};
