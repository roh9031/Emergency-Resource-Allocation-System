// Unit tests for RoadLinkBuilder (core/algorithms/RoadLinkBuilder.h)
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "algorithms/RoadLinkBuilder.h"
#include "test_harness.h"

namespace {

/* Three nodes on a line of latitude 28: A (-82.0) <-> B (-81.9) <-> C (-81.8),
   10 min per road. Depot 1 sits on A, site 10 on B, site 20 on C, and
   site 30 is 0.05 degrees of latitude (5.566 km) north of C, so it adds
   5.566 / 30 * 60 = 11.13 min of access at 30 km/h */
RoadGraph line() {
    RoadGraph g(3);
    g.setCoordinates(0, 28.0, -82.0);
    g.setCoordinates(1, 28.0, -81.9);
    g.setCoordinates(2, 28.0, -81.8);
    g.addArc(0, 1, 600);
    g.addArc(1, 0, 600);
    g.addArc(1, 2, 600);
    g.addArc(2, 1, 600);
    return g;
}

LoadedData data() {
    LoadedData d;
    d.sites.emplace_back(10, "B", 5, 2.0, 28.0, -81.9);
    d.sites.emplace_back(20, "C", 7, 3.0, 28.0, -81.8);
    d.sites.emplace_back(30, "north of C", 9, 4.0, 28.05, -81.8);
    d.depots.emplace_back(1, "at A", 100, 28.0, -82.0);
    return d;
}

// 1. Normal: snapping sets node(); links carry road + access minutes
void testBuildsLinks() {
    const RoadGraph g = line();
    LoadedData d = data();
    const RoadLinkBuilder b(g, d);
    CHECK_EQ(d.depots[0].node(), 0);
    CHECK_EQ(d.sites[0].node(), 1);
    CHECK_EQ(d.sites[1].node(), 2);
    CHECK_EQ(d.sites[2].node(), 2);

    const std::vector<Link> links = b.build(g, 120.0);
    CHECK_EQ(static_cast<int>(links.size()), 3);
    CHECK_EQ(links[0].siteId, 10);
    CHECK_EQ(links[0].capacity, 5);
    CHECK(std::fabs(links[0].travelMinutes - 10.0) < 1e-9);
    CHECK(std::fabs(links[1].travelMinutes - 20.0) < 1e-9);
    CHECK(std::fabs(links[2].travelMinutes - (20.0 + 0.05 * 111.32 / 30.0 * 60.0)) < 1e-6);
    CHECK_EQ(links[2].depotId, 1);
}

// 2. Boundary: the deadline is inclusive (exactly 20 min keeps C, not site 30);
//    deadline 0 keeps nothing here
void testDeadline() {
    const RoadGraph g = line();
    LoadedData d = data();
    const RoadLinkBuilder b(g, d);
    const std::vector<Link> at20 = b.build(g, 20.0);
    CHECK_EQ(static_cast<int>(at20.size()), 2);
    CHECK_EQ(at20[1].siteId, 20);
    CHECK(b.build(g, 0.0).empty());
}

// 3. A closure on a copy of the graph removes the links behind it
void testClosure() {
    const RoadGraph g = line();
    LoadedData d = data();
    const RoadLinkBuilder b(g, d);
    RoadGraph closed = g;
    closed.closeRoad(1, 2);
    const std::vector<Link> links = b.build(closed, 120.0);
    CHECK_EQ(static_cast<int>(links.size()), 1);
    CHECK_EQ(links[0].siteId, 10);
    CHECK_EQ(static_cast<int>(b.build(g, 120.0).size()), 3);  // original untouched
}

// 4. Invalid: bad access speed, different graph, bad deadline
void testInvalid() {
    const RoadGraph g = line();
    LoadedData d = data();
    CHECK_THROWS(RoadLinkBuilder(g, d, 0.0), std::invalid_argument);
    const RoadLinkBuilder b(g, d);
    CHECK_THROWS(b.build(RoadGraph(2), 60.0), std::invalid_argument);
    CHECK_THROWS(b.build(g, -1.0), std::invalid_argument);
    CHECK_THROWS(b.build(g, std::nan("")), std::invalid_argument);
    CHECK_THROWS(b.build(-1.0), std::invalid_argument);
}

// 5. The cached open-road table gives the same links as a fresh Dijkstra run
void testCachedMatchesFresh() {
    const RoadGraph g = line();
    LoadedData d = data();
    const RoadLinkBuilder b(g, d);
    for (double deadline : {0.0, 10.0, 20.0, 31.13, 31.14, 500.0}) {
        const std::vector<Link> cached = b.build(deadline);
        const std::vector<Link> fresh = b.build(g, deadline);
        CHECK_EQ(cached.size(), fresh.size());
        for (std::size_t i = 0; i < cached.size() && i < fresh.size(); ++i) {
            CHECK_EQ(cached[i].siteId, fresh[i].siteId);
            CHECK_EQ(cached[i].travelMinutes, fresh[i].travelMinutes);
        }
    }
    CHECK_EQ(b.build(31.13).size(), static_cast<std::size_t>(2));  // site 30 is at 31.133
    CHECK_EQ(b.build(31.14).size(), static_cast<std::size_t>(3));
}

// 6. applyNodes copies the snap to data with the same ids, rejects other data
void testApplyNodes() {
    const RoadGraph g = line();
    LoadedData d = data();
    const RoadLinkBuilder b(g, d);
    LoadedData same = data();  // same ids, not snapped yet
    CHECK_EQ(same.sites[1].node(), -1);
    b.applyNodes(same);
    CHECK_EQ(same.sites[1].node(), 2);
    CHECK_EQ(same.depots[0].node(), 0);

    LoadedData fewer = data();
    fewer.sites.pop_back();
    CHECK_THROWS(b.applyNodes(fewer), std::invalid_argument);
    LoadedData otherId = data();
    otherId.depots[0] = Depot(2, "other", 1, 28.0, -82.0);
    CHECK_THROWS(b.applyNodes(otherId), std::invalid_argument);
}

}  // namespace

void runRoadLinkBuilderTests() {
    RUN_TEST(testBuildsLinks);
    RUN_TEST(testDeadline);
    RUN_TEST(testClosure);
    RUN_TEST(testInvalid);
    RUN_TEST(testCachedMatchesFresh);
    RUN_TEST(testApplyNodes);
}
