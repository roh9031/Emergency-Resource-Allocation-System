// Unit tests for BatchRunner (cli/BatchRunner.h)
// The full default grid takes minutes, so run() is only tested on argument
// errors; the CSV and summary writers are tested on hand-made rows
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "BatchRunner.h"
#include "algorithms/AllocatorFactory.h"
#include "test_harness.h"

#ifndef RELIEFROUTE_SOURCE_DIR
#define RELIEFROUTE_SOURCE_DIR "."
#endif

namespace {

ExperimentRunner::Row row(const std::string& method, double rho, double gap) {
    ExperimentRunner::Row r{};
    r.method = method;
    r.seed = 1;
    r.scarcity = rho;
    r.gap = gap;
    r.coverage = 0.5;
    r.minFill = 0.25;
    r.valid = true;
    return r;
}

int countLines(const std::string& text) {
    int lines = 0;
    for (char c : text) {
        if (c == '\n') ++lines;
    }
    return lines;
}

// 1. CSV: one header plus one line per row, 18 columns each
void testCsvShape() {
    std::ostringstream out;
    BatchRunner::writeCsv({row("A1", 0.5, 0.1), row("A2", 0.5, 0.0)}, out);
    const std::string text = out.str();
    CHECK_EQ(countLines(text), 3);
    CHECK(text.rfind("scenario,method,seed,", 0) == 0);
    const std::string firstData = text.substr(text.find('\n') + 1);
    int commas = 0;
    for (char c : firstData.substr(0, firstData.find('\n'))) {
        if (c == ',') ++commas;
    }
    CHECK_EQ(commas, 17);
}

// 2. Summary: rows with the same (method, rho) are averaged into one line
void testSummaryAveragesGroups() {
    std::ostringstream out;
    BatchRunner::writeSummary(
        {row("A1", 0.5, 0.1), row("A1", 0.5, 0.3), row("A2", 0.5, 0.0)}, out);
    const std::string text = out.str();
    CHECK(text.find("0.200") != std::string::npos);  // mean A1 gap (0.1 + 0.3) / 2
    CHECK_EQ(countLines(text), 6);  // blank, title, header, rule, then 2 groups
}

// 3. Bad arguments: missing file name, too many, non-numeric or zero seeds
void testBadArguments() {
    std::ostringstream out, err;
    char prog[] = "reliefroute-experiments";
    char file[] = "unused.csv";
    char bad[] = "abc";
    char zero[] = "0";
    char* none[] = {prog};
    char* badSeeds[] = {prog, file, bad};
    char* zeroSeeds[] = {prog, file, zero};
    char* tooMany[] = {prog, file, zero, zero};
    CHECK_EQ(BatchRunner::run(1, none, out, err), 1);
    CHECK_EQ(BatchRunner::run(3, badSeeds, out, err), 1);
    CHECK_EQ(BatchRunner::run(3, zeroSeeds, out, err), 1);
    CHECK_EQ(BatchRunner::run(4, tooMany, out, err), 1);
    CHECK(err.str().find("usage") != std::string::npos);
}

// 4. The default grid is the documented one
void testDefaultGrid() {
    const auto g = BatchRunner::defaultGrid(3);
    CHECK_EQ(g.seeds, 3);
    CHECK_EQ(g.sizes.size(), static_cast<std::size_t>(2));
    CHECK_EQ(g.scarcities.size(), static_cast<std::size_t>(5));
    CHECK_EQ(g.reaches.size(), static_cast<std::size_t>(4));
    CHECK_EQ(g.criticalShares.size(), static_cast<std::size_t>(3));
}

/* 5. Folder mode on two committed samples: 2 folders x every method rows,
   labelled by folder name, exit code 0 (all valid). A missing folder fails */
void testFolderMode() {
    std::string base = std::string(RELIEFROUTE_SOURCE_DIR) + "/data/sample/";
    std::string basic = base + "basic", motivating = base + "motivating/";
    std::string csvPath = "batch_runner_folder_test.csv";
    char prog[] = "reliefroute-experiments";
    char flag[] = "--folders";
    char* args[] = {prog, flag, &csvPath[0], &basic[0], &motivating[0]};
    std::ostringstream out, err;
    CHECK_EQ(BatchRunner::run(5, args, out, err), 0);

    std::ifstream file(csvPath);
    std::stringstream content;
    content << file.rdbuf();
    file.close();
    std::remove(csvPath.c_str());
    const int methods = static_cast<int>(AllocatorFactory::availableIds().size());
    CHECK_EQ(countLines(content.str()), 1 + 2 * methods);
    CHECK(content.str().find("\nbasic,A2,") != std::string::npos);
    CHECK(content.str().find("\nmotivating,A1,") != std::string::npos);  // trailing / dropped
    CHECK(out.str().find("motivating") != std::string::npos);

    std::string missing = base + "no_such_folder";
    char* bad[] = {prog, flag, &csvPath[0], &missing[0]};
    std::ostringstream out2, err2;
    CHECK_EQ(BatchRunner::run(4, bad, out2, err2), 1);
    CHECK(err2.str().find("cannot load") != std::string::npos);
    std::remove(csvPath.c_str());

    char* tooFew[] = {prog, flag, &csvPath[0]};
    CHECK_EQ(BatchRunner::run(3, tooFew, out2, err2), 1);
}

}  // namespace

void runBatchRunnerTests() {
    RUN_TEST(testCsvShape);
    RUN_TEST(testSummaryAveragesGroups);
    RUN_TEST(testBadArguments);
    RUN_TEST(testDefaultGrid);
    RUN_TEST(testFolderMode);
}
