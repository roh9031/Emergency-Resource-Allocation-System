/* Reads a road network in the DIMACS 9th Challenge format
 .gr file (arcs):          c <comment>
                           p sp <nodes> <arcs>       exactly once, before any arc
                           a <u> <v> <seconds>       1 <= u, v <= nodes, seconds >= 1
 .co file (coordinates):   c <comment>
                           p aux sp co <nodes>       must match the .gr file
                           v <id> <lon> <lat>        integers with 6 implied
                                                     decimals, longitude first
 Every node needs exactly one v line. Blank lines are skipped. Node ids are
 1-based in the files and 0-based in the RoadGraph (node = id - 1).
 Unlike SampleLoader, a bad line is not skipped: a road graph with a missing
 arc would give wrong travel times, so the whole read fails with
 std::invalid_argument("<name>:<line>: <message>") */
#pragma once

#include <istream>
#include <string>

#include "domain/RoadGraph.h"

class DimacsGraphReader {
public:
    /* Reads grPath, then coPath into one graph
       Throws std::runtime_error (naming the path) if a file cannot be opened,
       std::invalid_argument for bad content
       Time O(C + n + E) space O(n + E), C = characters in both files */
    RoadGraph read(const std::string& grPath, const std::string& coPath) const;

    /* The .gr part on its own; name is used in error messages
       Time O(C + n + E) space O(n + E) */
    RoadGraph readGraph(std::istream& in, const std::string& name) const;

    /* The .co part: sets the coordinates of every node of graph
       Time O(C + n) space O(n) */
    void readCoordinates(std::istream& in, const std::string& name, RoadGraph& graph) const;
};
