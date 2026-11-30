// Unit tests for SpatialGrid (core/domain/SpatialGrid.h)
#include <stdexcept>

#include "domain/SpatialGrid.h"
#include "test_harness.h"

namespace {

// 1. Normal: a point next to a node snaps to it
void testSnapsToClosest() {
    RoadGraph g(3);
    g.setCoordinates(0, 28.00, -82.00);
    g.setCoordinates(1, 28.10, -82.10);
    g.setCoordinates(2, 28.50, -81.50);
    const SpatialGrid grid(g);
    CHECK_EQ(grid.nearestNode(28.01, -82.01), 0);
    CHECK_EQ(grid.nearestNode(28.09, -82.08), 1);
    CHECK_EQ(grid.nearestNode(28.45, -81.55), 2);
    CHECK(grid.distanceKm(0, 28.00, -82.00) < 1e-9);
    // 0.1 degrees of latitude is about 11.1 km
    CHECK(grid.distanceKm(0, 28.10, -82.00) > 11.0 && grid.distanceKm(0, 28.10, -82.00) < 11.2);
}

// 2. Boundary: a point far outside the network, a single node, equal distances,
//    nodes without coordinates are ignored
void testBoundaries() {
    RoadGraph g(4);
    g.setCoordinates(1, 28.0, -82.0);
    g.setCoordinates(2, 28.0, -81.0);
    g.setCoordinates(3, 29.0, -81.5);
    const SpatialGrid grid(g, 0.1);
    CHECK_EQ(grid.nearestNode(40.0, -81.5), 3);    // far north
    CHECK_EQ(grid.nearestNode(20.0, -82.2), 1);    // far south-west
    CHECK_EQ(grid.nearestNode(28.0, -81.5), 1);    // halfway between 1 and 2: smaller id

    RoadGraph one(1);
    one.setCoordinates(0, 10.0, 10.0);
    CHECK_EQ(SpatialGrid(one).nearestNode(-50.0, 120.0), 0);
}

// 3. Invalid: bad cell size, no coordinates at all, bad query point
void testInvalid() {
    RoadGraph g(2);
    CHECK_THROWS(SpatialGrid(g), std::invalid_argument);  // no coordinates
    g.setCoordinates(0, 28.0, -82.0);
    CHECK_THROWS(SpatialGrid(g, 0.0), std::invalid_argument);
    CHECK_THROWS(SpatialGrid(g, -1.0), std::invalid_argument);
    const SpatialGrid grid(g);
    CHECK_THROWS(grid.nearestNode(91.0, 0.0), std::invalid_argument);
    CHECK_THROWS(grid.nearestNode(0.0, 181.0), std::invalid_argument);
}

// 4. Against a scan of every node, for 300 nodes and 200 queries spread over
//    (and beyond) a Florida-sized box, with a small and a large cell size
void testMatchesLinearScan() {
    unsigned state = 4242;
    auto uniform = [&state](double low, double high) {
        state = state * 1103515245u + 12345u;
        return low + (high - low) * ((state >> 8) % 1000000) / 1000000.0;
    };
    RoadGraph g(300);
    for (int v = 0; v < 300; ++v) {
        g.setCoordinates(v, uniform(25.0, 31.0), uniform(-87.0, -80.0));
    }
    const double cells[] = {0.05, 1.0};
    for (double cell : cells) {
        const SpatialGrid grid(g, cell);
        for (int q = 0; q < 200; ++q) {
            const double lat = uniform(24.0, 32.0), lon = uniform(-88.0, -79.0);
            int best = 0;
            for (int v = 1; v < 300; ++v) {
                if (grid.distanceKm(v, lat, lon) < grid.distanceKm(best, lat, lon)) {
                    best = v;
                }
            }
            CHECK_EQ(grid.nearestNode(lat, lon), best);
        }
    }
}

}  // namespace

void runSpatialGridTests() {
    RUN_TEST(testSnapsToClosest);
    RUN_TEST(testBoundaries);
    RUN_TEST(testInvalid);
    RUN_TEST(testMatchesLinearScan);
}
