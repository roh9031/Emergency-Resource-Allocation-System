/* Directed road network for travel times (DIMACS .gr / .co data)
 Nodes are 0..n-1 inside the program (DIMACS files number them 1..n;
 DimacsGraphReader converts). Each arc has a travel time in whole seconds
 (at least 1) and an open flag: closing a road (what-if mode) marks both
 directions closed, and Dijkstra skips closed arcs. Coordinates (lat, lon in
 degrees) are optional per node; SpatialGrid needs them to snap sites and
 depots to their nearest node */
#pragma once

#include <vector>

// One directed road segment leaving a node
struct RoadArc {
    int to;            // head node, 0..n-1
    int seconds;       // travel time, >= 1
    bool open = true;  // false while the road is closed
};

class RoadGraph {
public:
    // Throws std::invalid_argument if numNodes < 1
    // Time O(n) space O(n)
    explicit RoadGraph(int numNodes);

    // Time O(1) space O(1)
    int numNodes() const;
    int numArcs() const;

    /* Adds the arc from -> to and returns its number (0, 1, 2, ... in the
       order arcs are added). Throws std::out_of_range for a bad node and
       std::invalid_argument for seconds < 1 or from == to
       Time O(1) amortized space O(1) */
    int addArc(int from, int to, int seconds);

    // Arcs leaving node (open and closed). Throws std::out_of_range
    // Time O(1) space O(1)
    const std::vector<RoadArc>& arcsFrom(int node) const;

    /* Sets a node's position. Throws std::out_of_range for a bad node and
       std::invalid_argument if lat is outside [-90, 90] or lon outside
       [-180, 180] (or either is NaN). Time O(1) space O(1) */
    void setCoordinates(int node, double lat, double lon);

    // Throws std::out_of_range for a bad node. Time O(1) space O(1)
    bool hasCoordinates(int node) const;
    // Also throw std::logic_error if the node has no coordinates
    double lat(int node) const;
    double lon(int node) const;

    /* Closes the road between u and v: every arc u -> v and v -> u. Returns
       how many arcs were closed (0 if there is no such road, so the caller
       can report it). Throws std::out_of_range for a bad node
       Time O(deg(u) + deg(v)) space O(1) */
    int closeRoad(int u, int v);

    // Reopens every closed arc. Time O(n + E) space O(1)
    void reopenAll();

private:
    void checkNode(int node, const char* where) const;

    std::vector<std::vector<RoadArc>> adj_;  // adj_[u] = arcs leaving u
    std::vector<double> lat_;                // NaN until set
    std::vector<double> lon_;
    int numArcs_ = 0;
};
