/* Independent check of any allocation method's output (A1-A5)
 Given the input data and a result, lists every way the result breaks the
 model's constraints. Used by the tests and by ExperimentRunner, so a bug in
 one allocator cannot silently produce impossible numbers

 A result is valid when:
   - every shipment uses a known depot and a known site
   - every shipment uses an allowed link (the pair appears in data.links)
   - no depot -> site pair appears twice in the result
   - units on a link <= that link's capacity
   - each depot ships <= its supply, each site receives <= its demand */
#pragma once

#include <string>
#include <vector>

#include "domain/Allocation.h"
#include "io/SampleLoader.h"

class AllocationValidator {
public:
    /* Returns one message per violation, empty if the result is valid.
       Assumes data itself is valid (unique ids, each link listed once), as
       every allocator checks before running
       K shipments, L links, m depots, n sites
       Time O((K + L) log(K + L) + m log m + n log n + K (log m + log n))
       (merge sort once, then binary search per shipment)
       Space O(K + L + m + n) */
    std::vector<std::string> check(const LoadedData& data,
                                   const AllocationResult& result) const;

    // check(data, result).empty(), same cost
    bool isValid(const LoadedData& data, const AllocationResult& result) const;
};
