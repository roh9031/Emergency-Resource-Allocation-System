// Unit tests for DimacsGraphReader (core/io/DimacsGraphReader.h)
#include <sstream>
#include <stdexcept>
#include <string>

#include "domain/RoadGraph.h"
#include "io/DimacsGraphReader.h"
#include "test_harness.h"

#ifndef RELIEFROUTE_SOURCE_DIR
#define RELIEFROUTE_SOURCE_DIR "."
#endif

namespace {

RoadGraph graphFrom(const std::string& text) {
    std::istringstream in(text);
    return DimacsGraphReader().readGraph(in, "test.gr");
}

// Returns the error message of a failing .gr read ("" if it did not fail)
std::string grError(const std::string& text) {
    try {
        graphFrom(text);
    } catch (const std::invalid_argument& e) {
        return e.what();
    }
    return "";
}

std::string coError(const std::string& text, int nodes) {
    RoadGraph g(nodes);
    std::istringstream in(text);
    try {
        DimacsGraphReader().readCoordinates(in, "test.co", g);
    } catch (const std::invalid_argument& e) {
        return e.what();
    }
    return "";
}

bool near(double a, double b) { return a - b < 1e-9 && b - a < 1e-9; }

// 1. Normal: comments and blank lines skipped, 1-based ids become 0-based
void testReadsArcs() {
    const RoadGraph g = graphFrom(
        "c a comment\n"
        "\n"
        "p sp 3 3\n"
        "a 1 2 60\n"
        "c comments may appear anywhere\n"
        "a 2 3 45\n"
        "a 3 1 10\n");
    CHECK_EQ(g.numNodes(), 3);
    CHECK_EQ(g.numArcs(), 3);
    CHECK_EQ(g.arcsFrom(0)[0].to, 1);
    CHECK_EQ(g.arcsFrom(0)[0].seconds, 60);
    CHECK_EQ(g.arcsFrom(2)[0].to, 0);
}

// 2. Normal: the sample files on disk (.gr then .co)
void testReadsSampleFiles() {
    const std::string dir = std::string(RELIEFROUTE_SOURCE_DIR) + "/data/sample/roads/";
    const RoadGraph g = DimacsGraphReader().read(dir + "tiny.gr", dir + "tiny.co");
    CHECK_EQ(g.numNodes(), 4);
    CHECK_EQ(g.numArcs(), 5);
    CHECK_EQ(g.arcsFrom(2)[1].to, 3);     // one-way 3 -> 4 (0-based 2 -> 3)
    CHECK(g.arcsFrom(3).empty());
    CHECK(near(g.lat(0), 35.6));           // v 1 -82550000 35600000: longitude first
    CHECK(near(g.lon(0), -82.55));
    CHECK(near(g.lat(3), 35.52));
}

// 3. Boundary: one node and no arcs; the largest and smallest coordinates
void testBoundaries() {
    const RoadGraph g = graphFrom("p sp 1 0\n");
    CHECK_EQ(g.numNodes(), 1);
    CHECK_EQ(g.numArcs(), 0);
    RoadGraph h(2);
    std::istringstream co("p aux sp co 2\nv 1 180000000 -90000000\nv 2 -180000000 90000000\n");
    DimacsGraphReader().readCoordinates(co, "test.co", h);
    CHECK(near(h.lon(0), 180.0));
    CHECK(near(h.lat(0), -90.0));
    CHECK(near(h.lat(1), 90.0));
}

/* 4. Invalid .gr content: each case fails with "<name>:<line>: ..." on the
   line that is wrong (the line number points the user at the problem) */
void testInvalidGraph() {
    CHECK(grError("").find("test.gr:0: no problem line") == 0);
    CHECK(grError("c only comments\n").find("no problem line") != std::string::npos);
    CHECK(grError("a 1 2 5\np sp 2 1\n").find("test.gr:1: arc before") == 0);
    CHECK(grError("p sp 2 1\np sp 2 1\n").find("test.gr:2: second problem") == 0);
    CHECK(grError("p max 2 1\n").find("problem line must be") != std::string::npos);
    CHECK(grError("p sp 0 0\n").find("node count 0 is out of range") != std::string::npos);
    CHECK(grError("p sp 2 1\na 1 3 5\n").find("test.gr:2: node 3 is out of range") == 0);
    CHECK(grError("p sp 2 1\na 0 1 5\n").find("node 0 is out of range") != std::string::npos);
    CHECK(grError("p sp 2 1\na 1 2 0\n").find("travel time 0 is out of range") != std::string::npos);
    CHECK(grError("p sp 2 1\na 1 2 5.5\n").find("'5.5' is not an integer") != std::string::npos);
    CHECK(grError("p sp 2 1\na 1 2x 5\n").find("'2x' is not an integer") != std::string::npos);
    CHECK(grError("p sp 2 1\na 1 2 5 9\n").find("arc line must be") != std::string::npos);
    CHECK(grError("p sp 2 1\na 2 2 5\n").find("to itself") != std::string::npos);
    CHECK(grError("p sp 2 1\nx 1 2 5\n").find("unknown line type 'x'") != std::string::npos);
    CHECK(grError("p sp 2 2\na 1 2 5\n").find("says 2 arcs but 1 were read") != std::string::npos);
    CHECK(grError("p sp 2 0\na 1 2 5\n").find("says 0 arcs but 1 were read") != std::string::npos);
}

// 5. Invalid .co content
void testInvalidCoordinates() {
    CHECK(coError("", 2).find("no problem line") != std::string::npos);
    CHECK(coError("v 1 0 0\n", 2).find("test.co:1: vertex before") == 0);
    CHECK(coError("p aux sp co 3\n", 2).find("has 3 nodes but the graph has 2") != std::string::npos);
    CHECK(coError("p aux sp co 2\nv 1 0 0\n", 2).find("node 2 has no coordinates") != std::string::npos);
    CHECK(coError("p aux sp co 2\nv 1 0 0\nv 1 5 5\nv 2 0 0\n", 2)
              .find("test.co:3: node 1 has coordinates twice") == 0);
    CHECK(coError("p aux sp co 2\nv 3 0 0\n", 2).find("node 3 is out of range") != std::string::npos);
    CHECK(coError("p aux sp co 2\nv 1 0 95000000\n", 2).find("latitude") != std::string::npos);
    CHECK(coError("p aux sp co 2\nv 1 -181000000 0\n", 2).find("longitude") != std::string::npos);
    CHECK(coError("p aux sp co 2\nv 1 0\n", 2).find("vertex line must be") != std::string::npos);
    CHECK(coError("p aux sp 2\n", 2).find("problem line must be") != std::string::npos);
}

// 6. Missing files: runtime_error that names the path
void testMissingFile() {
    bool named = false;
    try {
        DimacsGraphReader().read("no/such/file.gr", "no/such/file.co");
    } catch (const std::runtime_error& e) {
        named = std::string(e.what()).find("no/such/file.gr") != std::string::npos;
    }
    CHECK(named);
}

// 7. Larger input: a generated 100 x 100 grid (39,600 arcs) read from text
void testLargeGrid() {
    const int side = 100;
    std::ostringstream gr;
    gr << "p sp " << side * side << " " << 4 * side * (side - 1) << "\n";
    for (int r = 0; r < side; ++r) {
        for (int c = 0; c < side; ++c) {
            const int u = r * side + c + 1;
            if (c + 1 < side) gr << "a " << u << " " << u + 1 << " 7\na " << u + 1 << " " << u << " 7\n";
            if (r + 1 < side) gr << "a " << u << " " << u + side << " 7\na " << u + side << " " << u << " 7\n";
        }
    }
    const RoadGraph g = graphFrom(gr.str());
    CHECK_EQ(g.numNodes(), side * side);
    CHECK_EQ(g.numArcs(), 4 * side * (side - 1));
}

}  // namespace

void runDimacsGraphReaderTests() {
    RUN_TEST(testReadsArcs);
    RUN_TEST(testReadsSampleFiles);
    RUN_TEST(testBoundaries);
    RUN_TEST(testInvalidGraph);
    RUN_TEST(testInvalidCoordinates);
    RUN_TEST(testMissingFile);
    RUN_TEST(testLargeGrid);
}
