#include "evaluation/InstanceGenerator.h"

#include <cmath>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

/* Small, portable draws on top of std::mt19937 (whose output is fixed by the
   standard). <random>'s distributions are not, so they are avoided here */
class Draw {
public:
    explicit Draw(unsigned seed) : rng_(seed) {}

    // Uniform double in [0, 1)
    double unit() { return rng_() / 4294967296.0; }  // 2^32

    // Uniform int in [lo, hi]
    int between(int lo, int hi) {
        const std::uint32_t span = static_cast<std::uint32_t>(hi - lo + 1);
        return lo + static_cast<int>(rng_() % span);
    }

    // Uniform double in [lo, hi)
    double real(double lo, double hi) { return lo + (hi - lo) * unit(); }

private:
    std::mt19937 rng_;
};

bool inUnitRange(double x) {
    return x >= 0.0 && x <= 1.0;  // false for NaN
}

}  // namespace

/* Pseudocode
   check spec
   for each site j: demand 5..50; critical with probability criticalShare
                    (urgency 8..10) else urgency 1..5; random coordinates
   totalSupply = round(rho * totalDemand)
   weights w_i in [1, 2) per depot; supply_i = floor(totalSupply * w_i / sum w),
   the remainder (< m units) goes one each to the first depots
   for each depot i, site j: with probability reach add link i -> j,
       capacity = demand_j, travel time 5..120 minutes
   Time O(n m), space O(n + m + L) */
LoadedData InstanceGenerator::generate(const Spec& spec) const {
    if (spec.sites < 0 || spec.depots < 0) {
        throw std::invalid_argument("InstanceGenerator: negative number of sites or depots");
    }
    if (!(spec.scarcity >= 0.0)) {
        throw std::invalid_argument("InstanceGenerator: scarcity must be >= 0");
    }
    if (!inUnitRange(spec.reach) || !inUnitRange(spec.criticalShare)) {
        throw std::invalid_argument("InstanceGenerator: reach and criticalShare must be in [0, 1]");
    }

    Draw draw(spec.seed);
    LoadedData data;

    // --- Sites
    long long totalDemand = 0;
    for (int j = 1; j <= spec.sites; ++j) {
        const int demand = draw.between(5, 50);
        const bool critical = draw.unit() < spec.criticalShare;
        const double urgency = critical ? draw.real(8.0, 10.0) : draw.real(1.0, 5.0);
        data.sites.emplace_back(j, "Site " + std::to_string(j), demand, urgency,
                                draw.real(25.0, 31.0), draw.real(-87.0, -80.0));
        totalDemand += demand;
    }

    // --- Depots: total supply fixed by rho, split by random weights
    const long long totalSupply = std::llround(spec.scarcity * static_cast<double>(totalDemand));
    std::vector<double> weight(spec.depots);
    double weightSum = 0.0;
    for (int i = 0; i < spec.depots; ++i) {
        weight[i] = draw.real(1.0, 2.0);
        weightSum += weight[i];
    }
    std::vector<long long> supply(spec.depots, 0);
    long long assigned = 0;
    for (int i = 0; i < spec.depots; ++i) {
        supply[i] = static_cast<long long>(std::floor(totalSupply * weight[i] / weightSum));
        assigned += supply[i];
    }
    for (int i = 0; assigned < totalSupply && spec.depots > 0; i = (i + 1) % spec.depots) {
        ++supply[i];  // rounding remainder, fewer than m units
        ++assigned;
    }
    for (int i = 0; i < spec.depots; ++i) {
        data.depots.emplace_back(i + 1, "Depot " + std::to_string(i + 1),
                                 static_cast<int>(supply[i]), draw.real(25.0, 31.0),
                                 draw.real(-87.0, -80.0));
    }

    // --- Links: each pair independently with probability reach
    for (int i = 1; i <= spec.depots; ++i) {
        for (int j = 1; j <= spec.sites; ++j) {
            if (draw.unit() < spec.reach) {
                Link link{i, j, data.sites[j - 1].demand()};
                link.travelMinutes = draw.real(5.0, 120.0);
                data.links.push_back(link);
            }
        }
    }
    return data;
}
