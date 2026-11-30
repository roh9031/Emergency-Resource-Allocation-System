#include "BatchRunner.h"

#include <cstddef>
#include <exception>
#include <fstream>
#include <iomanip>
#include <ostream>
#include <string>
#include <vector>

#include "algorithms/AllocatorFactory.h"
#include "io/SampleLoader.h"

// Time O(1) space O(1)
ExperimentRunner::Grid BatchRunner::defaultGrid(int seeds) {
    return {{50, 200}, {0.3, 0.5, 0.7, 0.9, 1.1}, {0.1, 0.25, 0.5, 1.0}, {0.1, 0.3, 0.5},
            seeds, 10};
}

// Time O(1) space O(1)
ExperimentRunner::Grid BatchRunner::timingGrid(int repeats) {
    ExperimentRunner::Grid g{{50, 100, 200, 500, 1000}, {0.5}, {0.25}, {0.3}, 5, 10};
    g.repeats = repeats;
    return g;
}

/* Pseudocode
   groups = []                      // (method, size) with sums, first-seen order
   for each row: find its group by linear scan (few groups), add runtime, gap,
                 coverage and count
   print one line per group with the means
   Time O(R G) space O(G) */
void BatchRunner::writeTimingSummary(const std::vector<ExperimentRunner::Row>& rows,
                                     std::ostream& out) {
    struct Group {
        std::string method;
        int size;
        double ms = 0.0, gap = 0.0, coverage = 0.0;
        int count = 0;
    };
    std::vector<Group> groups;
    for (const auto& r : rows) {
        std::size_t g = 0;
        while (g < groups.size() && !(groups[g].method == r.method && groups[g].size == r.sites)) {
            ++g;
        }
        if (g == groups.size()) groups.push_back({r.method, r.sites});
        groups[g].ms += r.runtimeMs;
        groups[g].gap += r.gap;
        groups[g].coverage += r.coverage;
        ++groups[g].count;
    }
    out << "\nMean per method and size (runtime = mean of the repeated runs)\n"
        << std::left << std::setw(8) << "Method" << std::right << std::setw(7) << "sites"
        << std::setw(8) << "runs" << std::setw(14) << "runtime ms" << std::setw(10) << "gap"
        << std::setw(11) << "coverage" << "\n"
        << std::string(58, '-') << "\n";
    for (const Group& g : groups) {
        out << std::left << std::setw(8) << g.method << std::right << std::setw(7) << g.size
            << std::setw(8) << g.count << std::fixed << std::setprecision(4) << std::setw(14)
            << g.ms / g.count << std::setprecision(4) << std::setw(10) << g.gap / g.count
            << std::setprecision(3) << std::setw(11) << g.coverage / g.count << "\n";
    }
    out.unsetf(std::ios::floatfield);
}

// Time O(R) space O(1)
void BatchRunner::writeCsv(const std::vector<ExperimentRunner::Row>& rows, std::ostream& out) {
    out << "scenario,method,seed,sites,depots,scarcity,reach,critical_share,demand,supply,"
           "delivered,weighted,gap,coverage,min_fill,sites_with_nothing,runtime_ms,valid\n";
    for (const auto& r : rows) {
        out << r.scenario << ',' << r.method << ',' << r.seed << ',' << r.sites << ','
            << r.depots << ','
            << r.scarcity << ',' << r.reach << ',' << r.criticalShare << ',' << r.demand << ','
            << r.supply << ',' << r.delivered << ',' << r.weighted << ',' << r.gap << ','
            << r.coverage << ',' << r.minFill << ',' << r.sitesWithNothing << ','
            << r.runtimeMs << ',' << (r.valid ? 1 : 0) << '\n';
    }
}

namespace {

struct Group {
    std::string method;
    double scarcity;
    int count;
    double gap, coverage, minFill, runtimeMs;
};

}  // namespace

// Time O(R G) space O(G)
void BatchRunner::writeSummary(const std::vector<ExperimentRunner::Row>& rows,
                               std::ostream& out) {
    std::vector<Group> groups;
    for (const auto& r : rows) {
        std::size_t g = 0;
        while (g < groups.size() &&
               !(groups[g].method == r.method && groups[g].scarcity == r.scarcity)) {
            ++g;
        }
        if (g == groups.size()) groups.push_back({r.method, r.scarcity, 0, 0, 0, 0, 0});
        groups[g].count += 1;
        groups[g].gap += r.gap;
        groups[g].coverage += r.coverage;
        groups[g].minFill += r.minFill;
        groups[g].runtimeMs += r.runtimeMs;
    }

    out << "\nMean per method and scarcity (rho = supply / demand)\n"
        << std::left << std::setw(8) << "Method" << std::right << std::setw(6) << "rho"
        << std::setw(8) << "runs" << std::setw(12) << "gap" << std::setw(12) << "coverage"
        << std::setw(12) << "min fill" << std::setw(14) << "runtime ms" << "\n"
        << std::string(72, '-') << "\n";
    const std::ios::fmtflags saved = out.flags();
    for (const auto& g : groups) {
        out << std::left << std::setw(8) << g.method << std::right << std::fixed
            << std::setprecision(1) << std::setw(6) << g.scarcity << std::setw(8) << g.count
            << std::setprecision(3) << std::setw(12) << g.gap / g.count << std::setw(12)
            << g.coverage / g.count << std::setw(12) << g.minFill / g.count << std::setw(14)
            << g.runtimeMs / g.count << "\n";
        out.flags(saved);
    }
}

// Time O(R) space O(1)
void BatchRunner::writeScenarioTable(const std::vector<ExperimentRunner::Row>& rows,
                                     std::ostream& out) {
    std::size_t nameW = 8;  // "Scenario"
    for (const auto& r : rows) {
        if (r.scenario.size() > nameW) nameW = r.scenario.size();
    }
    out << "\n" << std::left << std::setw(static_cast<int>(nameW)) << "Scenario" << std::right
        << std::setw(8) << "Method" << std::setw(8) << "Kits" << std::setw(12) << "Weighted"
        << std::setw(8) << "Gap" << std::setw(10) << "Coverage" << std::setw(10) << "Min fill"
        << std::setw(10) << "Nothing" << std::setw(12) << "Runtime ms" << "\n"
        << std::string(nameW + 78, '-') << "\n";
    const std::ios::fmtflags saved = out.flags();
    for (const auto& r : rows) {
        out << std::left << std::setw(static_cast<int>(nameW)) << r.scenario << std::right
            << std::setw(8) << r.method << std::setw(8) << r.delivered << std::fixed
            << std::setprecision(1) << std::setw(12) << r.weighted << std::setprecision(3)
            << std::setw(8) << r.gap << std::setw(10) << r.coverage << std::setw(10)
            << r.minFill << std::setw(10) << r.sitesWithNothing << std::setw(12)
            << r.runtimeMs << "\n";
        out.flags(saved);
    }
}

namespace {

// Folder name without the leading path, used as the scenario label
std::string lastPart(std::string path) {
    while (!path.empty() && (path.back() == '/' || path.back() == '\\')) path.pop_back();
    const std::size_t cut = path.find_last_of("/\\");
    return cut == std::string::npos ? path : path.substr(cut + 1);
}

// Counts rows the validator rejected and reports them on err
int reportInvalid(const std::vector<ExperimentRunner::Row>& rows, std::ostream& err) {
    int invalid = 0;
    for (const auto& r : rows) {
        if (!r.valid) ++invalid;
    }
    if (invalid > 0) {
        err << invalid << " allocation(s) failed validation, see the 'valid' column\n";
    }
    return invalid;
}

}  // namespace

// Time: one run per (folder, method) + loading; space O(R)
static int runFolders(int argc, char* argv[], std::ostream& out, std::ostream& err) {
    if (argc < 4) {
        err << "usage: reliefroute-experiments --folders <out.csv> <folder> [<folder> ...]\n";
        return 1;
    }
    std::ofstream file(argv[2]);
    if (!file) {
        err << "cannot write " << argv[2] << "\n";
        return 1;
    }
    const auto methods = AllocatorFactory::createAll();
    std::vector<ExperimentRunner::Row> rows;
    for (int i = 3; i < argc; ++i) {
        LoadedData data;
        try {
            data = SampleLoader().load(argv[i]);
        } catch (const std::exception& e) {
            err << "cannot load " << argv[i] << ": " << e.what() << "\n";
            return 1;
        }
        if (!data.problems.empty()) {
            err << argv[i] << ": " << data.problems.size() << " bad line(s) skipped\n";
        }
        for (const auto& row : ExperimentRunner().runOnInstance(lastPart(argv[i]), data, methods)) {
            rows.push_back(row);
        }
    }
    BatchRunner::writeCsv(rows, file);
    out << "Wrote " << rows.size() << " rows (" << methods.size() << " methods, "
        << (argc - 3) << " folders) to " << argv[2] << "\n";
    BatchRunner::writeScenarioTable(rows, out);
    return reportInvalid(rows, err) == 0 ? 0 : 1;
}

// --timing <out.csv> [repeats]. Time: the experiment's cost; space O(R)
static int runTiming(int argc, char* argv[], std::ostream& out, std::ostream& err) {
    if (argc < 3 || argc > 4) {
        err << "usage: reliefroute-experiments --timing <out.csv> [repeats]\n";
        return 1;
    }
    int repeats = 10;
    if (argc == 4) {
        try {
            std::size_t used = 0;
            repeats = std::stoi(argv[3], &used);
            if (used != std::string(argv[3]).size() || repeats < 1) throw 0;
        } catch (...) {
            err << "repeats must be a whole number >= 1, got '" << argv[3] << "'\n";
            return 1;
        }
    }
    std::ofstream file(argv[2]);
    if (!file) {
        err << "cannot write " << argv[2] << "\n";
        return 1;
    }
    const auto methods = AllocatorFactory::createAll();
    const auto rows = ExperimentRunner().run(BatchRunner::timingGrid(repeats), methods);
    BatchRunner::writeCsv(rows, file);
    out << "Wrote " << rows.size() << " rows (" << methods.size() << " methods, " << repeats
        << " timed runs each) to " << argv[2] << "\n";
    BatchRunner::writeTimingSummary(rows, out);
    return reportInvalid(rows, err) == 0 ? 0 : 1;
}

// Time: the experiment's cost; space O(R)
int BatchRunner::run(int argc, char* argv[], std::ostream& out, std::ostream& err) {
    if (argc >= 2 && std::string(argv[1]) == "--folders") {
        return runFolders(argc, argv, out, err);
    }
    if (argc >= 2 && std::string(argv[1]) == "--timing") {
        return runTiming(argc, argv, out, err);
    }
    if (argc < 2 || argc > 3) {
        err << "usage: reliefroute-experiments <out.csv> [seeds]\n"
               "       reliefroute-experiments --timing <out.csv> [repeats]\n"
               "       reliefroute-experiments --folders <out.csv> <folder> [<folder> ...]\n";
        return 1;
    }
    int seeds = 5;
    if (argc == 3) {
        try {
            std::size_t used = 0;
            seeds = std::stoi(argv[2], &used);
            if (used != std::string(argv[2]).size() || seeds < 1) throw 0;
        } catch (...) {
            err << "seeds must be a whole number >= 1, got '" << argv[2] << "'\n";
            return 1;
        }
    }

    std::ofstream file(argv[1]);
    if (!file) {
        err << "cannot write " << argv[1] << "\n";
        return 1;
    }

    const auto methods = AllocatorFactory::createAll();
    const auto rows = ExperimentRunner().run(defaultGrid(seeds), methods);
    writeCsv(rows, file);

    out << "Wrote " << rows.size() << " rows (" << methods.size() << " methods, " << seeds
        << " seeds per cell) to " << argv[1] << "\n";
    writeSummary(rows, out);
    return reportInvalid(rows, err) == 0 ? 0 : 1;
}
