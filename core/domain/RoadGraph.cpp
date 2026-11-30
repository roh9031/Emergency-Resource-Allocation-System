#include "domain/RoadGraph.h"

#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

// Time O(n) space O(n)
RoadGraph::RoadGraph(int numNodes) {
    if (numNodes < 1) {
        throw std::invalid_argument("RoadGraph: needs at least one node");
    }
    adj_.resize(numNodes);
    lat_.assign(numNodes, std::numeric_limits<double>::quiet_NaN());
    lon_.assign(numNodes, std::numeric_limits<double>::quiet_NaN());
}

int RoadGraph::numNodes() const { return static_cast<int>(adj_.size()); }
int RoadGraph::numArcs() const { return numArcs_; }

// Time O(1) space O(1)
void RoadGraph::checkNode(int node, const char* where) const {
    if (node < 0 || node >= numNodes()) {
        throw std::out_of_range(std::string("RoadGraph::") + where + ": node " +
                                std::to_string(node) + " is not in 0.." +
                                std::to_string(numNodes() - 1));
    }
}

// Time O(1) amortized space O(1)
int RoadGraph::addArc(int from, int to, int seconds) {
    checkNode(from, "addArc");
    checkNode(to, "addArc");
    if (from == to) {
        throw std::invalid_argument("RoadGraph::addArc: arc from a node to itself");
    }
    if (seconds < 1) {
        throw std::invalid_argument("RoadGraph::addArc: travel time must be >= 1 second");
    }
    adj_[from].push_back({to, seconds, true});
    return numArcs_++;
}

// Time O(1) space O(1)
const std::vector<RoadArc>& RoadGraph::arcsFrom(int node) const {
    checkNode(node, "arcsFrom");
    return adj_[node];
}

// Time O(1) space O(1)
void RoadGraph::setCoordinates(int node, double lat, double lon) {
    checkNode(node, "setCoordinates");
    // Written as !(inside) so NaN is rejected as well
    if (!(lat >= -90.0 && lat <= 90.0)) {
        throw std::invalid_argument("RoadGraph::setCoordinates: latitude outside [-90, 90]");
    }
    if (!(lon >= -180.0 && lon <= 180.0)) {
        throw std::invalid_argument("RoadGraph::setCoordinates: longitude outside [-180, 180]");
    }
    lat_[node] = lat;
    lon_[node] = lon;
}

// Time O(1) space O(1)
bool RoadGraph::hasCoordinates(int node) const {
    checkNode(node, "hasCoordinates");
    return !std::isnan(lat_[node]);
}

double RoadGraph::lat(int node) const {
    if (!hasCoordinates(node)) {
        throw std::logic_error("RoadGraph::lat: node has no coordinates");
    }
    return lat_[node];
}

double RoadGraph::lon(int node) const {
    if (!hasCoordinates(node)) {
        throw std::logic_error("RoadGraph::lon: node has no coordinates");
    }
    return lon_[node];
}

/* Pseudocode
   closed = 0
   for each arc e leaving u: if e.to == v and e.open: e.open = false, closed++
   for each arc e leaving v: if e.to == u and e.open: e.open = false, closed++
   return closed
   Time O(deg(u) + deg(v)) space O(1) */
int RoadGraph::closeRoad(int u, int v) {
    checkNode(u, "closeRoad");
    checkNode(v, "closeRoad");
    int closed = 0;
    for (RoadArc& arc : adj_[u]) {
        if (arc.to == v && arc.open) {
            arc.open = false;
            ++closed;
        }
    }
    for (RoadArc& arc : adj_[v]) {
        if (arc.to == u && arc.open) {
            arc.open = false;
            ++closed;
        }
    }
    return closed;
}

// Time O(n + E) space O(1)
void RoadGraph::reopenAll() {
    for (std::vector<RoadArc>& arcs : adj_) {
        for (RoadArc& arc : arcs) {
            arc.open = true;
        }
    }
}
