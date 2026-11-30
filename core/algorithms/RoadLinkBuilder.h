/* Builds depot -> site links from road travel times, replacing links.csv for
 a scenario with a road network.
 The constructor snaps every site and depot to its nearest road node
 (SpatialGrid) and stores the node on the Site / Depot (setNode). The
 straight-line distance from the point to that node is driven at
 accessKmh (local roads that the major-road graph leaves out), so
   minutes(d, s) = access(d) + Dijkstra road time + access(s)
 It also runs Dijkstra once per depot on the open graph and keeps the
 D x S table, so links for any deadline are a filter of that table.
 A link is kept when minutes <= deadline, with the site's demand as
 capacity (as in scripts/build_case_study.py).
 build(roads, deadline) takes a graph again so a road-closure what-if can
 pass a copy with some roads closed: snapping does not change, travel
 times do, so that call runs Dijkstra again */
#pragma once

#include <vector>

#include "domain/RoadGraph.h"
#include "io/SampleLoader.h"

class RoadLinkBuilder {
public:
    /* Snaps data.sites and data.depots onto graph (setNode on each), then
       runs Dijkstra from every depot. Throws std::invalid_argument if
       accessKmh <= 0 or the graph has no coordinates (SpatialGrid)
       Time O(n + R*C + (S + D) q + D (n + E) log E) space O(n + E + R*C + D S),
       q = one nearestNode query, R x C = grid buckets */
    RoadLinkBuilder(const RoadGraph& graph, LoadedData& data, double accessKmh = 30.0);

    /* Links on the open graph with minutes <= deadlineMinutes, in depot
       order then site order (as given to the constructor), each with
       travelMinutes. Throws std::invalid_argument for a negative / NaN
       deadline. Time O(D S) space O(D S) */
    std::vector<Link> build(double deadlineMinutes) const;

    /* The same on roads, which must have the constructor graph's nodes
       (closures allowed). Throws std::invalid_argument for a different node
       count or a bad deadline. Time O(D (n + E) log E + D S) space O(n + E + D S) */
    std::vector<Link> build(const RoadGraph& roads, double deadlineMinutes) const;

    /* Sets node() on the sites and depots of other data with the same ids
       in the same order (the Milton variants differ only in supply).
       Throws std::invalid_argument if the ids differ. Time O(S + D) space O(1) */
    void applyNodes(LoadedData& other) const;

    // Time O(1) space O(1)
    double accessKmh() const;
    int numNodes() const;

private:
    struct Point {
        int id;
        int node;
        double accessMinutes;
        int demand;  // sites only
    };

    // links from a D x S table of road minutes. Time O(D S) space O(D S)
    std::vector<Link> filter(const std::vector<std::vector<double>>& roadMinutes,
                             double deadlineMinutes) const;
    // D x S road minutes (no access) on roads. Time O(D (n + E) log E + D S)
    std::vector<std::vector<double>> roadTable(const RoadGraph& roads) const;

    double accessKmh_;
    int numNodes_;
    std::vector<Point> sites_;
    std::vector<Point> depots_;
    std::vector<std::vector<double>> openMinutes_;  // roadTable of the open graph
};
