/* Creates allocation methods from their ids ("A1" to "A5") so the CLI the
 experiment runner and the tests never name a concrete class
 Only the methods that exist in this build are offered A3 and A4 (min-cost
 flow) are added here when they are merged at that point A5 should pass A4
 as its leftover method  */
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "algorithms/AllocationStrategy.h"

class AllocatorFactory {
public:
    /* Ids of the methods available in this build, in order
       Time O(1) space O(1) (a fixed small list) */
    static std::vector<std::string> availableIds();

    /* New instance of method `id`
       Throws std::invalid_argument for an id that is not available
       Time O(1) space O(1) */
    static std::unique_ptr<AllocationStrategy> create(const std::string& id);

    /* One instance of every available method, in availableIds() order
       Time O(k) space O(k) k = number of methods */
    static std::vector<std::unique_ptr<AllocationStrategy>> createAll();
};
