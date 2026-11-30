/* Seeded synthetic scenarios for the experiments
 Every number the research question varies is an input, so each experiment
 cell is reproducible from (spec, seed):
   scarcity       rho = total supply / total demand (0.3 = only 30% can be met)
   reach          probability that a given depot -> site pair is linked
   criticalShare  fraction of sites that are critical (urgency 8-10; the
                  others get urgency 1-5)
 Demands are 5-50 kits, link capacity is the site's demand (so links only
 bind through reachability), travel times are 5-120 minutes
 The same spec and seed always give the same instance with the same compiler
 (std::mt19937 is fully specified; the distributions are implemented here,
 not taken from <random>, so results do not change between compilers) */
#pragma once

#include "io/SampleLoader.h"

class InstanceGenerator {
public:
    struct Spec {
        int sites;
        int depots;
        double scarcity;       // rho >= 0
        double reach;          // in [0, 1]
        double criticalShare;  // in [0, 1]
        unsigned seed;
    };

    /* Throws std::invalid_argument if sites < 0, depots < 0, scarcity < 0,
       or reach / criticalShare are outside [0, 1] (NaN is rejected too)
       Ids are 1..sites and 1..depots; total supply is round(rho x total
       demand), split over the depots at random
       Time O(n m) (one coin flip per depot-site pair), space O(n + m + L) */
    LoadedData generate(const Spec& spec) const;
};
