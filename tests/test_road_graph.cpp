// Unit tests for RoadGraph (core/domain/RoadGraph.h)
#include <cmath>
#include <limits>
#include <stdexcept>

#include "domain/RoadGraph.h"
#include "test_harness.h"

namespace {

// 1. Normal: arcs are stored per tail node, numbered in the order added
void testAddArcs() {
    RoadGraph g(3);
    CHECK_EQ(g.numNodes(), 3);
    CHECK_EQ(g.numArcs(), 0);
    CHECK_EQ(g.addArc(0, 1, 60), 0);
    CHECK_EQ(g.addArc(1, 2, 90), 1);
    CHECK_EQ(g.addArc(1, 0, 60), 2);
    CHECK_EQ(g.numArcs(), 3);
    CHECK_EQ(static_cast<int>(g.arcsFrom(1).size()), 2);
    CHECK_EQ(g.arcsFrom(1)[0].to, 2);
    CHECK_EQ(g.arcsFrom(1)[0].seconds, 90);
    CHECK(g.arcsFrom(1)[0].open);
    CHECK(g.arcsFrom(2).empty());
}

// 2. Boundary: one node, no arcs; parallel arcs are kept (OSM has them)
void testBoundaries() {
    RoadGraph one(1);
    CHECK_EQ(one.numNodes(), 1);
    CHECK(one.arcsFrom(0).empty());
    RoadGraph g(2);
    g.addArc(0, 1, 1);  // shortest allowed time
    g.addArc(0, 1, 5);
    CHECK_EQ(static_cast<int>(g.arcsFrom(0).size()), 2);
}

// 3. Invalid: no nodes, bad node numbers, zero/negative time, self loop
void testInvalidInput() {
    CHECK_THROWS(RoadGraph(0), std::invalid_argument);
    CHECK_THROWS(RoadGraph(-3), std::invalid_argument);
    RoadGraph g(2);
    CHECK_THROWS(g.addArc(0, 2, 10), std::out_of_range);
    CHECK_THROWS(g.addArc(-1, 1, 10), std::out_of_range);
    CHECK_THROWS(g.addArc(0, 1, 0), std::invalid_argument);
    CHECK_THROWS(g.addArc(0, 1, -5), std::invalid_argument);
    CHECK_THROWS(g.addArc(1, 1, 10), std::invalid_argument);
    CHECK_THROWS(g.arcsFrom(2), std::out_of_range);
    CHECK_EQ(g.numArcs(), 0);  // nothing was added by the failed calls
}

// 4. Coordinates: unset until given, range checked, NaN rejected
void testCoordinates() {
    RoadGraph g(2);
    CHECK(!g.hasCoordinates(0));
    CHECK_THROWS(g.lat(0), std::logic_error);
    g.setCoordinates(0, 35.6, -82.55);
    CHECK(g.hasCoordinates(0));
    CHECK_EQ(g.lat(0), 35.6);
    CHECK_EQ(g.lon(0), -82.55);
    g.setCoordinates(1, -90.0, 180.0);  // boundary values allowed
    CHECK_EQ(g.lat(1), -90.0);
    CHECK_THROWS(g.setCoordinates(1, 90.5, 0.0), std::invalid_argument);
    CHECK_THROWS(g.setCoordinates(1, 0.0, -180.1), std::invalid_argument);
    CHECK_THROWS(g.setCoordinates(1, std::numeric_limits<double>::quiet_NaN(), 0.0),
                 std::invalid_argument);
    CHECK_THROWS(g.setCoordinates(5, 0.0, 0.0), std::out_of_range);
    CHECK_EQ(g.lat(1), -90.0);  // a rejected call changes nothing
}

/* 5. Road closures (what-if mode): closing u-v closes both directions and
   only that road; closing a road that does not exist returns 0;
   reopenAll undoes every closure */
void testCloseAndReopen() {
    RoadGraph g(3);
    g.addArc(0, 1, 60);
    g.addArc(1, 0, 60);
    g.addArc(1, 2, 30);  // one-way
    CHECK_EQ(g.closeRoad(1, 0), 2);
    CHECK(!g.arcsFrom(0)[0].open);
    CHECK(!g.arcsFrom(1)[0].open);
    CHECK(g.arcsFrom(1)[1].open);         // 1 -> 2 untouched
    CHECK_EQ(g.closeRoad(0, 1), 0);       // already closed
    CHECK_EQ(g.closeRoad(0, 2), 0);       // no such road
    CHECK_EQ(g.closeRoad(2, 1), 1);       // one-way road: one arc
    CHECK_THROWS(g.closeRoad(0, 3), std::out_of_range);
    g.reopenAll();
    CHECK(g.arcsFrom(0)[0].open);
    CHECK(g.arcsFrom(1)[0].open);
    CHECK(g.arcsFrom(1)[1].open);
}

// 6. Larger graph: a 200 x 200 grid with two-way roads (159,200 arcs)
void testLargeGrid() {
    const int side = 200;
    RoadGraph g(side * side);
    for (int r = 0; r < side; ++r) {
        for (int c = 0; c < side; ++c) {
            const int u = r * side + c;
            if (c + 1 < side) { g.addArc(u, u + 1, 10); g.addArc(u + 1, u, 10); }
            if (r + 1 < side) { g.addArc(u, u + side, 10); g.addArc(u + side, u, 10); }
        }
    }
    CHECK_EQ(g.numArcs(), 4 * side * (side - 1));
    CHECK_EQ(static_cast<int>(g.arcsFrom(0).size()), 2);              // corner
    CHECK_EQ(static_cast<int>(g.arcsFrom(side + 1).size()), 4);       // inside
}

}  // namespace

void runRoadGraphTests() {
    RUN_TEST(testAddArcs);
    RUN_TEST(testBoundaries);
    RUN_TEST(testInvalidInput);
    RUN_TEST(testCoordinates);
    RUN_TEST(testCloseAndReopen);
    RUN_TEST(testLargeGrid);
}
