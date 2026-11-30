#include "algorithms/Dijkstra.h"

#include <limits>
#include <stdexcept>
#include <string>

#include "algorithms/MinHeap.h"

// Time O(1) space O(1)
double Dijkstra::unreachable() { return std::numeric_limits<double>::infinity(); }

/* Pseudocode
   dist[v] = infinity for all v; dist[source] = 0; heap = {(0, source)}
   while heap not empty:
       (d, u) = heap.pop()
       if d > dist[u]: continue          // stale entry (lazy deletion)
       for each open arc u -> v with t seconds:
           if d + t < dist[v]: dist[v] = d + t; heap.push(dist[v], v)
   return dist / 60 (unreachable stays infinity)
   Correct because all weights are >= 1: when u is popped with d == dist[u],
   no later path can be shorter.
   Time O((n + E) log E) space O(n + E) */
std::vector<double> Dijkstra::run(const RoadGraph& graph, int source) {
    const int n = graph.numNodes();
    if (source < 0 || source >= n) {
        throw std::out_of_range("Dijkstra::run: source " + std::to_string(source) +
                                " is not in 0.." + std::to_string(n - 1));
    }
    // Seconds are summed in double: exact for whole numbers below 2^53
    std::vector<double> seconds(n, unreachable());
    seconds[source] = 0.0;
    MinHeap heap;
    heap.push(0.0, source);
    while (!heap.empty()) {
        const MinHeap::Entry top = heap.pop();
        const int u = top.value;
        if (top.key > seconds[u]) {
            continue;
        }
        for (const RoadArc& arc : graph.arcsFrom(u)) {
            if (!arc.open) {
                continue;
            }
            const double through = top.key + arc.seconds;
            if (through < seconds[arc.to]) {
                seconds[arc.to] = through;
                heap.push(through, arc.to);
            }
        }
    }
    for (double& s : seconds) {
        s /= 60.0;  // infinity / 60 is still infinity
    }
    return seconds;
}
