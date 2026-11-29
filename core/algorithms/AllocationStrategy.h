/* Common interface of the five allocation methods A1-A5
 The service layer stores allocators as AllocationStrategy pointers and runs
 any of them the same way (polymorphism)
 Input is LoadedData: sites, depots and the allowed depot -> site links,
 whether the links come from links.csv or from road travel times
 Header-only: an abstract class with no data and no method bodies */
#pragma once

#include <string>

#include "domain/Allocation.h"
#include "io/SampleLoader.h"

class AllocationStrategy {
public:
    // Virtual so deleting a subclass through an AllocationStrategy pointer
    // runs the subclass destructor
    virtual ~AllocationStrategy() = default;

    // Allocates the depots' supply to the sites over the allowed links
    // Time and space depend on the subclass; each override documents its own
    virtual AllocationResult allocate(const LoadedData& data) const = 0;

    // Short method id "A1" to "A5"
    // Time O(1) space O(1)
    virtual std::string id() const = 0;

    // Human-readable name shown in menus and result tables
    // Time O(1) space O(1)
    virtual std::string name() const = 0;
};
