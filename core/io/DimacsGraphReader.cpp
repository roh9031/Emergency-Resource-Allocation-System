#include "io/DimacsGraphReader.h"

#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

// Splits a line on whitespace. Time O(L) space O(L)
std::vector<std::string> tokens(const std::string& line) {
    std::istringstream in(line);
    std::vector<std::string> out;
    std::string t;
    while (in >> t) {
        out.push_back(t);
    }
    return out;
}

// Whole token must be an integer that fits in long long. Time O(L) space O(1)
bool parseInt(const std::string& token, long long& value) {
    if (token.empty()) {
        return false;
    }
    errno = 0;
    char* end = nullptr;
    value = std::strtoll(token.c_str(), &end, 10);
    return errno == 0 && end == token.c_str() + token.size();
}

[[noreturn]] void fail(const std::string& name, int lineNo, const std::string& message) {
    throw std::invalid_argument(name + ":" + std::to_string(lineNo) + ": " + message);
}

// Reads token i as an integer in [low, high] or fails with what it should be
long long field(const std::vector<std::string>& t, std::size_t i, long long low,
                long long high, const char* what, const std::string& name, int lineNo) {
    long long v = 0;
    if (!parseInt(t[i], v)) {
        fail(name, lineNo, std::string(what) + " '" + t[i] + "' is not an integer");
    }
    if (v < low || v > high) {
        fail(name, lineNo, std::string(what) + " " + t[i] + " is out of range " +
                               std::to_string(low) + ".." + std::to_string(high));
    }
    return v;
}

constexpr long long kMaxNodes = 100000000;  // far above any state road network

}  // namespace

/* Pseudocode
   graph = none
   for each line (numbered from 1):
       skip blank lines and lines starting with c
       p sp n m : only once and before any arc; graph = RoadGraph(n)
       a u v w  : needs the p line; 1 <= u, v <= n; w >= 1; graph.addArc(u-1, v-1, w)
       other    : error
   at the end: the p line was found and the number of arcs read == m
   Time O(C + n + E): every character is read once, addArc is O(1) amortized
   Space O(n + E) for the graph */
RoadGraph DimacsGraphReader::readGraph(std::istream& in, const std::string& name) const {
    std::vector<RoadGraph> holder;  // empty until the p line (RoadGraph has no default)
    long long expectedArcs = 0;
    long long arcsRead = 0;
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        const std::vector<std::string> t = tokens(line);
        if (t.empty() || t[0] == "c") {
            continue;
        }
        if (t[0] == "p") {
            if (!holder.empty()) {
                fail(name, lineNo, "second problem line");
            }
            if (t.size() != 4 || t[1] != "sp") {
                fail(name, lineNo, "problem line must be 'p sp <nodes> <arcs>'");
            }
            const long long n = field(t, 2, 1, kMaxNodes, "node count", name, lineNo);
            expectedArcs = field(t, 3, 0, 20 * kMaxNodes, "arc count", name, lineNo);
            holder.emplace_back(static_cast<int>(n));
        } else if (t[0] == "a") {
            if (holder.empty()) {
                fail(name, lineNo, "arc before the problem line");
            }
            if (t.size() != 4) {
                fail(name, lineNo, "arc line must be 'a <u> <v> <seconds>'");
            }
            RoadGraph& g = holder.front();
            const long long u = field(t, 1, 1, g.numNodes(), "node", name, lineNo);
            const long long v = field(t, 2, 1, g.numNodes(), "node", name, lineNo);
            const long long w = field(t, 3, 1, 2147483647LL, "travel time", name, lineNo);
            if (u == v) {
                fail(name, lineNo, "arc from node " + t[1] + " to itself");
            }
            g.addArc(static_cast<int>(u - 1), static_cast<int>(v - 1), static_cast<int>(w));
            ++arcsRead;
        } else {
            fail(name, lineNo, "unknown line type '" + t[0] + "'");
        }
    }
    if (holder.empty()) {
        fail(name, lineNo, "no problem line 'p sp <nodes> <arcs>'");
    }
    if (arcsRead != expectedArcs) {
        fail(name, lineNo, "problem line says " + std::to_string(expectedArcs) +
                               " arcs but " + std::to_string(arcsRead) + " were read");
    }
    return holder.front();
}

/* Pseudocode
   for each line: skip blank / c lines
       p aux sp co n : once, n == graph.numNodes()
       v id x y      : 1 <= id <= n, not seen before;
                       graph.setCoordinates(id-1, lat = y / 1e6, lon = x / 1e6)
   at the end: every node had a v line
   Time O(C + n) space O(n) for the seen flags */
void DimacsGraphReader::readCoordinates(std::istream& in, const std::string& name,
                                        RoadGraph& graph) const {
    const int n = graph.numNodes();
    std::vector<bool> seen(n, false);
    bool header = false;
    int count = 0;
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        const std::vector<std::string> t = tokens(line);
        if (t.empty() || t[0] == "c") {
            continue;
        }
        if (t[0] == "p") {
            if (header) {
                fail(name, lineNo, "second problem line");
            }
            if (t.size() != 5 || t[1] != "aux" || t[2] != "sp" || t[3] != "co") {
                fail(name, lineNo, "problem line must be 'p aux sp co <nodes>'");
            }
            const long long count2 = field(t, 4, 1, kMaxNodes, "node count", name, lineNo);
            if (count2 != n) {
                fail(name, lineNo, "coordinate file has " + t[4] +
                                       " nodes but the graph has " + std::to_string(n));
            }
            header = true;
        } else if (t[0] == "v") {
            if (!header) {
                fail(name, lineNo, "vertex before the problem line");
            }
            if (t.size() != 4) {
                fail(name, lineNo, "vertex line must be 'v <id> <lon> <lat>'");
            }
            const long long id = field(t, 1, 1, n, "node", name, lineNo);
            const long long x = field(t, 2, -180000000LL, 180000000LL, "longitude", name, lineNo);
            const long long y = field(t, 3, -90000000LL, 90000000LL, "latitude", name, lineNo);
            if (seen[id - 1]) {
                fail(name, lineNo, "node " + t[1] + " has coordinates twice");
            }
            seen[id - 1] = true;
            ++count;
            graph.setCoordinates(static_cast<int>(id - 1), y / 1e6, x / 1e6);
        } else {
            fail(name, lineNo, "unknown line type '" + t[0] + "'");
        }
    }
    if (!header) {
        fail(name, lineNo, "no problem line 'p aux sp co <nodes>'");
    }
    if (count != n) {
        for (int i = 0; i < n; ++i) {
            if (!seen[i]) {
                fail(name, lineNo, "node " + std::to_string(i + 1) + " has no coordinates");
            }
        }
    }
}

// Time O(C + n + E) space O(n + E)
RoadGraph DimacsGraphReader::read(const std::string& grPath, const std::string& coPath) const {
    std::ifstream gr(grPath);
    if (!gr) {
        throw std::runtime_error("DimacsGraphReader: cannot open " + grPath);
    }
    RoadGraph graph = readGraph(gr, grPath);
    std::ifstream co(coPath);
    if (!co) {
        throw std::runtime_error("DimacsGraphReader: cannot open " + coPath);
    }
    readCoordinates(co, coPath, graph);
    return graph;
}
