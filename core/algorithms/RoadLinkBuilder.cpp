#include "algorithms/RoadLinkBuilder.h"

#include <stdexcept>

#include "algorithms/Dijkstra.h"
#include "domain/SpatialGrid.h"

namespace {

void checkDeadline(double deadlineMinutes) {
    if (!(deadlineMinutes >= 0.0)) {
        throw std::invalid_argument("RoadLinkBuilder::build: deadline must be >= 0");
    }
}

}  // namespace

/* Pseudocode
   grid = SpatialGrid(graph)
   for each site / depot p: node = grid.nearestNode(p.lat, p.lon)
       p.setNode(node); access = grid.distanceKm(node, p) / accessKmh * 60
   openMinutes = roadTable(graph)
   Time O(n + R*C + (S + D) q + D (n + E) log E) space O(n + E + R*C + D S) */
RoadLinkBuilder::RoadLinkBuilder(const RoadGraph& graph, LoadedData& data, double accessKmh)
    : accessKmh_(accessKmh), numNodes_(graph.numNodes()) {
    if (!(accessKmh > 0.0)) {
        throw std::invalid_argument("RoadLinkBuilder: accessKmh must be > 0");
    }
    const SpatialGrid grid(graph);
    for (Site& s : data.sites) {
        const int node = grid.nearestNode(s.lat(), s.lon());
        s.setNode(node);
        const double minutes = grid.distanceKm(node, s.lat(), s.lon()) / accessKmh * 60.0;
        sites_.push_back({s.id(), node, minutes, s.demand()});
    }
    for (Depot& d : data.depots) {
        const int node = grid.nearestNode(d.lat(), d.lon());
        d.setNode(node);
        const double minutes = grid.distanceKm(node, d.lat(), d.lon()) / accessKmh * 60.0;
        depots_.push_back({d.id(), node, minutes, 0});
    }
    openMinutes_ = roadTable(graph);
}

double RoadLinkBuilder::accessKmh() const { return accessKmh_; }
int RoadLinkBuilder::numNodes() const { return numNodes_; }

/* Pseudocode
   for each depot d: time = Dijkstra(roads, d.node)   // closed arcs skipped
                     row d = time[s.node] for each site s
   Time O(D (n + E) log E + D S) space O(n + E + D S) */
std::vector<std::vector<double>> RoadLinkBuilder::roadTable(const RoadGraph& roads) const {
    std::vector<std::vector<double>> table;
    table.reserve(depots_.size());
    for (const Point& d : depots_) {
        const std::vector<double> time = Dijkstra::run(roads, d.node);
        std::vector<double> row;
        row.reserve(sites_.size());
        for (const Point& s : sites_) {
            row.push_back(time[s.node]);
        }
        table.push_back(row);
    }
    return table;
}

/* Pseudocode
   for each depot d, each site s:
       m = d.access + road[d][s] + s.access
       if m <= deadline: add link (d, s, capacity s.demand, m)
   Time O(D S) space O(D S) */
std::vector<Link> RoadLinkBuilder::filter(const std::vector<std::vector<double>>& roadMinutes,
                                          double deadlineMinutes) const {
    std::vector<Link> links;
    for (std::size_t i = 0; i < depots_.size(); ++i) {
        for (std::size_t j = 0; j < sites_.size(); ++j) {
            const double minutes =
                depots_[i].accessMinutes + roadMinutes[i][j] + sites_[j].accessMinutes;
            if (minutes <= deadlineMinutes) {  // infinity (no road) never passes
                Link link{depots_[i].id, sites_[j].id, sites_[j].demand};
                link.travelMinutes = minutes;
                links.push_back(link);
            }
        }
    }
    return links;
}

// Time O(D S) space O(D S)
std::vector<Link> RoadLinkBuilder::build(double deadlineMinutes) const {
    checkDeadline(deadlineMinutes);
    return filter(openMinutes_, deadlineMinutes);
}

// Time O(D (n + E) log E + D S) space O(n + E + D S)
std::vector<Link> RoadLinkBuilder::build(const RoadGraph& roads, double deadlineMinutes) const {
    if (roads.numNodes() != numNodes_) {
        throw std::invalid_argument("RoadLinkBuilder::build: graph has a different node count");
    }
    checkDeadline(deadlineMinutes);
    return filter(roadTable(roads), deadlineMinutes);
}

// Time O(S + D) space O(1)
void RoadLinkBuilder::applyNodes(LoadedData& other) const {
    if (other.sites.size() != sites_.size() || other.depots.size() != depots_.size()) {
        throw std::invalid_argument("RoadLinkBuilder::applyNodes: different sites or depots");
    }
    for (std::size_t j = 0; j < sites_.size(); ++j) {
        if (other.sites[j].id() != sites_[j].id) {
            throw std::invalid_argument("RoadLinkBuilder::applyNodes: different site ids");
        }
    }
    for (std::size_t i = 0; i < depots_.size(); ++i) {
        if (other.depots[i].id() != depots_[i].id) {
            throw std::invalid_argument("RoadLinkBuilder::applyNodes: different depot ids");
        }
    }
    for (std::size_t j = 0; j < sites_.size(); ++j) other.sites[j].setNode(sites_[j].node);
    for (std::size_t i = 0; i < depots_.size(); ++i) other.depots[i].setNode(depots_[i].node);
}
