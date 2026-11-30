/* Nearest road node to a point, so sites and depots can be snapped onto a
 RoadGraph. The nodes are put into square buckets of cellDegrees x
 cellDegrees; a query searches rings of buckets outward from the point's
 bucket and stops once no unseen bucket can hold anything closer.
 Distances use the equirectangular approximation (longitude scaled by the
 cosine of the graph's mean latitude): under 0.1% off the true distance over
 the few km a snap covers, and it makes the ring bound exact.
 Only nodes with coordinates are indexed. The grid keeps a reference to the
 graph, which must outlive it */
#pragma once

#include <vector>

#include "domain/RoadGraph.h"

class SpatialGrid {
public:
    /* Throws std::invalid_argument if cellDegrees <= 0 (or NaN), if no node
       has coordinates, or if the grid would need more than kMaxCells buckets
       Time O(n + R*C) space O(n + R*C), R x C = buckets over the nodes' extent */
    explicit SpatialGrid(const RoadGraph& graph, double cellDegrees = 0.05);

    /* Closest node with coordinates (smallest id on a tie). Throws
       std::invalid_argument if lat/lon is out of range or NaN
       Time O(k^2 + m) where k = rings searched and m = nodes in them;
       O(1 + nodes per bucket) when the point is near the road network */
    int nearestNode(double lat, double lon) const;

    // Approximate distance in km from node to the point (same metric as
    // nearestNode). Throws like RoadGraph::lat. Time O(1) space O(1)
    double distanceKm(int node, double lat, double lon) const;

    static constexpr long long kMaxCells = 4000000;

private:
    // Time O(1) space O(1)
    int rowOf(double lat) const;
    int colOf(double lon) const;

    const RoadGraph& graph_;
    double cell_;
    double minLat_ = 0.0, maxLat_ = 0.0, minLon_ = 0.0, maxLon_ = 0.0;
    int rows_ = 0, cols_ = 0;
    double kmPerDegLon_ = 0.0;                // 111.32 * cos(mean latitude)
    std::vector<std::vector<int>> buckets_;   // buckets_[row * cols_ + col] = node ids
};
