#include "domain/SpatialGrid.h"

#include <cmath>
#include <stdexcept>

namespace {
constexpr double kKmPerDegLat = 111.32;
constexpr double kPi = 3.14159265358979323846;
}  // namespace

/* Pseudocode
   bounding box and mean latitude of the nodes with coordinates
   rows = floor((maxLat - minLat) / cell) + 1, cols likewise
   every node goes into bucket (rowOf(lat), colOf(lon))
   Time O(n + R*C) space O(n + R*C) */
SpatialGrid::SpatialGrid(const RoadGraph& graph, double cellDegrees)
    : graph_(graph), cell_(cellDegrees) {
    if (!(cellDegrees > 0.0)) {
        throw std::invalid_argument("SpatialGrid: cellDegrees must be > 0");
    }
    int counted = 0;
    double latSum = 0.0;
    for (int v = 0; v < graph.numNodes(); ++v) {
        if (!graph.hasCoordinates(v)) {
            continue;
        }
        const double la = graph.lat(v), lo = graph.lon(v);
        if (counted == 0) {
            minLat_ = maxLat_ = la;
            minLon_ = maxLon_ = lo;
        }
        minLat_ = std::fmin(minLat_, la);
        maxLat_ = std::fmax(maxLat_, la);
        minLon_ = std::fmin(minLon_, lo);
        maxLon_ = std::fmax(maxLon_, lo);
        latSum += la;
        ++counted;
    }
    if (counted == 0) {
        throw std::invalid_argument("SpatialGrid: no node has coordinates");
    }
    const long long rows = static_cast<long long>((maxLat_ - minLat_) / cell_) + 1;
    const long long cols = static_cast<long long>((maxLon_ - minLon_) / cell_) + 1;
    if (rows * cols > kMaxCells) {
        throw std::invalid_argument("SpatialGrid: cellDegrees too small for the graph's extent");
    }
    rows_ = static_cast<int>(rows);
    cols_ = static_cast<int>(cols);
    kmPerDegLon_ = kKmPerDegLat * std::cos(latSum / counted * kPi / 180.0);
    buckets_.assign(static_cast<std::size_t>(rows * cols), {});
    for (int v = 0; v < graph.numNodes(); ++v) {
        if (graph.hasCoordinates(v)) {
            buckets_[rowOf(graph.lat(v)) * cols_ + colOf(graph.lon(v))].push_back(v);
        }
    }
}

// Bucket row of a latitude, clamped into the grid. Time O(1) space O(1)
int SpatialGrid::rowOf(double lat) const {
    const int r = static_cast<int>(std::floor((lat - minLat_) / cell_));
    return r < 0 ? 0 : (r >= rows_ ? rows_ - 1 : r);
}

int SpatialGrid::colOf(double lon) const {
    const int c = static_cast<int>(std::floor((lon - minLon_) / cell_));
    return c < 0 ? 0 : (c >= cols_ ? cols_ - 1 : c);
}

// Time O(1) space O(1)
double SpatialGrid::distanceKm(int node, double lat, double lon) const {
    const double dy = (graph_.lat(node) - lat) * kKmPerDegLat;
    const double dx = (graph_.lon(node) - lon) * kmPerDegLon_;
    return std::sqrt(dx * dx + dy * dy);
}

/* Pseudocode
   (r0, c0) = bucket of the point (clamped into the grid)
   for k = 0, 1, 2, ...:
       for each bucket at ring k (max(|dr|, |dc|) == k) inside the grid:
           keep the closest node seen
       // a bucket at ring k+1 is at least k whole buckets away from
       // the point's bucket in latitude or longitude
       if best found and k * cell * min(km per degree) >= best distance: stop
       if ring k already covered the whole grid: stop
   A point outside the grid starts from its clamped bucket; its real
   distance to any node is at least the clamped point's, so the bound holds
   and candidates are compared by their real distance.
   Time O(k^2 + m) space O(1) */
int SpatialGrid::nearestNode(double lat, double lon) const {
    if (!(lat >= -90.0 && lat <= 90.0) || !(lon >= -180.0 && lon <= 180.0)) {
        throw std::invalid_argument("SpatialGrid::nearestNode: lat/lon out of range");
    }
    const int r0 = rowOf(lat), c0 = colOf(lon);  // the clamped point's bucket
    const double kmPerCell = cell_ * std::fmin(kKmPerDegLat, kmPerDegLon_);
    const int maxRing = rows_ > cols_ ? rows_ : cols_;
    int best = -1;
    double bestKm = 0.0;
    for (int k = 0; k <= maxRing; ++k) {
        for (int r = r0 - k; r <= r0 + k; ++r) {
            if (r < 0 || r >= rows_) {
                continue;
            }
            const bool edgeRow = (r == r0 - k || r == r0 + k);
            // inner rows only have the two end buckets of the ring
            const int step = edgeRow ? 1 : (k == 0 ? 1 : 2 * k);
            for (int c = c0 - k; c <= c0 + k; c += step) {
                if (c < 0 || c >= cols_) {
                    continue;
                }
                for (int v : buckets_[r * cols_ + c]) {
                    const double km = distanceKm(v, lat, lon);
                    if (best == -1 || km < bestKm || (km == bestKm && v < best)) {
                        best = v;
                        bestKm = km;
                    }
                }
            }
        }
        if (best != -1 && k * kmPerCell >= bestKm) {
            break;
        }
    }
    return best;
}
