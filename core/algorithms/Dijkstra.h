/* Single-source shortest travel times on a RoadGraph (Dijkstra's algorithm
 with our own binary MinHeap). Closed arcs (RoadGraph::closeRoad) are
 skipped, which is how the road-closure what-if changes the links.
 Arc weights are whole seconds (>= 1, so never negative, which Dijkstra
 needs); the result is in minutes because deadlines are in minutes */
#pragma once

#include <vector>

#include "domain/RoadGraph.h"

class Dijkstra {
public:
    // Marks a node that cannot be reached from the source
    static double unreachable();

    /* minutes[v] = shortest travel time from source to v over open arcs,
       unreachable() if there is no path. Throws std::out_of_range for a bad
       source
       Time O((n + E) log E) space O(n + E): each arc can push one heap entry */
    static std::vector<double> run(const RoadGraph& graph, int source);
};
