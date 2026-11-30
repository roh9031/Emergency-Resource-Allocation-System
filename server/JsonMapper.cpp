#include "JsonMapper.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>

#include "algorithms/AllocatorFactory.h"
#include "algorithms/BinarySearch.h"
#include "algorithms/MergeSort.h"

namespace {

using Json = nlohmann::json;
using IdIndex = std::pair<int, int>;

std::vector<IdIndex> sortedById(std::vector<IdIndex> pairs) {
    MergeSort<IdIndex>([](const IdIndex& a, const IdIndex& b) { return a.first < b.first; })
        .sort(pairs);
    return pairs;
}

const BinarySearch<IdIndex, int>& idFinder() {
    static const BinarySearch<IdIndex, int> finder([](const IdIndex& p) { return p.first; });
    return finder;
}

Json idList(const std::vector<int>& ids) {
    Json out = Json::array();
    for (int id : ids) out.push_back(id);
    return out;
}

Json pairList(const std::vector<std::pair<int, int>>& pairs, const char* a, const char* b) {
    Json out = Json::array();
    for (const auto& p : pairs) out.push_back({{a, p.first}, {b, p.second}});
    return out;
}

Json nullableDeadline(int minutes) {
    return minutes > 0 ? Json(minutes) : Json(nullptr);
}

// --- input helpers: each one adds a problem instead of throwing

bool readInt(const Json& obj, const char* key, const std::string& where, bool required,
             int& out, std::vector<std::string>& problems) {
    if (!obj.contains(key)) {
        if (required) problems.push_back(where + ": missing \"" + key + "\"");
        return false;
    }
    const Json& v = obj.at(key);
    if (!v.is_number_integer() || v.get<long long>() < std::numeric_limits<int>::min() ||
        v.get<long long>() > std::numeric_limits<int>::max()) {
        problems.push_back(where + ": \"" + key + "\" must be a whole number");
        return false;
    }
    out = v.get<int>();
    return true;
}

bool readDouble(const Json& obj, const char* key, const std::string& where, double& out,
                std::vector<std::string>& problems) {
    if (!obj.contains(key)) {
        problems.push_back(where + ": missing \"" + key + "\"");
        return false;
    }
    const Json& v = obj.at(key);
    if (!v.is_number() || !std::isfinite(v.get<double>())) {
        problems.push_back(where + ": \"" + key + "\" must be a number");
        return false;
    }
    out = v.get<double>();
    return true;
}

std::string readString(const Json& obj, const char* key) {
    if (obj.contains(key) && obj.at(key).is_string()) return obj.at(key).get<std::string>();
    return "";
}

bool checkLatLon(double lat, double lon, const std::string& where,
                 std::vector<std::string>& problems) {
    bool ok = true;
    if (lat < -90.0 || lat > 90.0) {
        problems.push_back(where + ": lat must be in [-90, 90]");
        ok = false;
    }
    if (lon < -180.0 || lon > 180.0) {
        problems.push_back(where + ": lon must be in [-180, 180]");
        ok = false;
    }
    return ok;
}

// Adds "duplicate id" problems; ids are (id, position in the JSON array)
void checkUnique(const std::vector<IdIndex>& sorted, const std::string& what,
                 std::vector<std::string>& problems) {
    for (std::size_t i = 1; i < sorted.size(); ++i) {
        if (sorted[i].first == sorted[i - 1].first) {
            problems.push_back(what + "[" + std::to_string(sorted[i].second) +
                               "]: duplicate id " + std::to_string(sorted[i].first));
        }
    }
}

}  // namespace

JsonMapper::Json JsonMapper::error(int status, const std::string& message,
                                   const std::vector<std::string>& problems) {
    Json e = {{"status", status}, {"message", message}};
    if (!problems.empty()) e["problems"] = problems;
    return {{"error", e}};
}

JsonMapper::Json JsonMapper::summary(const ScenarioRepository::Entry& e) {
    long long demand = 0, supply = 0;
    for (const Site& s : e.data.sites) demand += s.demand();
    for (const Depot& d : e.data.depots) supply += d.supply();
    return {{"name", e.name},
            {"title", e.title},
            {"sites", e.data.sites.size()},
            {"depots", e.data.depots.size()},
            {"links", e.data.links.size()},
            {"totalDemand", demand},
            {"totalSupply", supply},
            {"problems", e.data.problems.size()},
            {"hasRoads", e.hasRoads},
            {"deadline", nullableDeadline(e.deadline)}};
}

JsonMapper::Json JsonMapper::scenario(const ScenarioRepository::Entry& e) {
    Json sites = Json::array(), depots = Json::array(), links = Json::array();
    long long demand = 0, supply = 0;
    for (const Site& s : e.data.sites) {
        sites.push_back({{"id", s.id()}, {"name", s.name()}, {"demand", s.demand()},
                         {"urgency", s.urgency()}, {"lat", s.lat()}, {"lon", s.lon()}});
        demand += s.demand();
    }
    for (const Depot& d : e.data.depots) {
        depots.push_back({{"id", d.id()}, {"name", d.name()}, {"supply", d.supply()},
                          {"lat", d.lat()}, {"lon", d.lon()}});
        supply += d.supply();
    }
    for (const Link& l : e.data.links) {
        Json link = {{"depotId", l.depotId}, {"siteId", l.siteId}, {"capacity", l.capacity}};
        if (e.hasRoads) link["minutes"] = l.travelMinutes;
        links.push_back(link);
    }
    return {{"name", e.name},
            {"title", e.title},
            {"sites", sites},
            {"depots", depots},
            {"links", links},
            {"unreachableSites", idList(AllocationService::unreachableSites(e.data))},
            {"totals", {{"demand", demand}, {"supply", supply}}},
            {"problems", e.data.problems},
            {"hasRoads", e.hasRoads},
            {"deadline", nullableDeadline(e.deadline)}};
}

JsonMapper::Json JsonMapper::methods() {
    Json list = Json::array();
    for (const auto& m : AllocatorFactory::createAll()) {
        list.push_back({{"id", m->id()}, {"name", m->name()}});
    }
    return {{"methods", list}};
}

JsonMapper::Json JsonMapper::run(const std::string& scenarioName, const LoadedData& data,
                                 bool hasRoads, const Overrides& overrides,
                                 const AllocationService::RunReport& report) {
    Json results = Json::array();
    for (const AllocationService::MethodRun& r : report.results) {
        const ExperimentRunner::Row& m = r.metrics;
        Json shipments = Json::array();
        for (const Allocation& a : r.result.shipments()) {
            if (a.units == 0) continue;
            Json s = {{"depotId", a.depotId}, {"siteId", a.siteId}, {"units", a.units}};
            if (hasRoads) {
                for (const Link& l : data.links) {  // L is small (hundreds) per shipment
                    if (l.depotId == a.depotId && l.siteId == a.siteId) {
                        s["minutes"] = l.travelMinutes;
                        break;
                    }
                }
            }
            shipments.push_back(s);
        }
        Json sites = Json::array();
        for (const AllocationService::SiteFill& f : r.sites) {
            sites.push_back({{"siteId", f.siteId}, {"received", f.received},
                             {"demand", f.demand}, {"fill", f.fill}});
        }
        results.push_back({{"method", m.method},
                           {"name", r.name},
                           {"metrics",
                            {{"delivered", m.delivered},
                             {"weighted", m.weighted},
                             {"gap", m.gap},
                             {"coverage", m.coverage},
                             {"minFill", m.minFill},
                             {"sitesWithNothing", m.sitesWithNothing},
                             {"runtimeMs", m.runtimeMs},
                             {"valid", m.valid}}},
                           {"shipments", shipments},
                           {"sites", sites}});
    }
    return {{"scenario", scenarioName},
            {"overrides",
             {{"supply", pairList(overrides.supply, "depotId", "units")},
              {"closed", pairList(overrides.closed, "u", "v")},
              {"deadline", nullableDeadline(overrides.deadline)}}},
            {"network",
             {{"source", hasRoads ? "roads" : "links.csv"},
              {"links", data.links.size()},
              {"unreachableSites", idList(report.unreachableSites)}}},
            {"totals", {{"demand", report.totalDemand}, {"supply", report.totalSupply}}},
            {"results", results},
            {"best", {{"method", report.bestMethod}, {"weighted", report.bestWeighted}}}};
}

/* Pseudocode
   for each node u, each arc u -> v:
       twoWay = some arc v -> u exists
       if twoWay and u > v: skip (listed from v)
       if twoWay and an earlier arc u -> v was listed: skip (parallel arc)
       emit {u+1, v+1, minutes, from, to[, oneWay]}
   Time O(sum deg^2) space O(E) */
JsonMapper::Json JsonMapper::roads(const RoadGraph& graph) {
    Json list = Json::array();
    for (int u = 0; u < graph.numNodes(); ++u) {
        const std::vector<RoadArc>& out = graph.arcsFrom(u);
        for (std::size_t i = 0; i < out.size(); ++i) {
            const int v = out[i].to;
            bool twoWay = false;
            for (const RoadArc& back : graph.arcsFrom(v)) {
                if (back.to == u) {
                    twoWay = true;
                    break;
                }
            }
            if (twoWay && u > v) continue;
            bool repeat = false;
            for (std::size_t j = 0; j < i; ++j) {
                if (out[j].to == v) {
                    repeat = true;
                    break;
                }
            }
            if (repeat) continue;
            Json road = {{"u", u + 1},
                         {"v", v + 1},
                         {"minutes", out[i].seconds / 60.0},
                         {"from", {graph.lat(u), graph.lon(u)}},
                         {"to", {graph.lat(v), graph.lon(v)}}};
            if (!twoWay) road["oneWay"] = true;
            list.push_back(road);
        }
    }
    return {{"roads", list}, {"nodes", graph.numNodes()}, {"count", list.size()}};
}

JsonMapper::Json JsonMapper::grid(const ExperimentRunner::Grid& g,
                                  const AllocationService::GridReport& r) {
    Json cells = Json::array();
    for (const AllocationService::GridCell& c : r.cells) {
        cells.push_back({{"size", c.size},
                         {"scarcity", c.scarcity},
                         {"reach", c.reach},
                         {"critical", c.critical},
                         {"method", c.method},
                         {"meanGap", c.meanGap},
                         {"maxGap", c.maxGap},
                         {"meanMinFill", c.meanMinFill},
                         {"meanRuntimeMs", c.meanRuntimeMs}});
    }
    return {{"grid",
             {{"sizes", g.sizes},
              {"scarcity", g.scarcities},
              {"reach", g.reaches},
              {"critical", g.criticalShares},
              {"seeds", g.seeds}}},
            {"cells", cells},
            {"rows", r.rows}};
}

/* Pseudocode
   body must be an object with arrays "sites" and "depots" ("links" optional)
   each item: read and range-check every field; build Site / Depot / Link
   ids unique (MergeSort, adjacent check); every link's depot and site exist
   (BinarySearch); no (depot, site) pair twice
   Time and space as documented in the header */
JsonMapper::EditedScenario JsonMapper::parseScenario(const Json& body,
                                                     std::vector<std::string>& problems) {
    EditedScenario out;
    if (!body.is_object()) {
        problems.push_back("body must be a JSON object");
        return out;
    }
    out.base = readString(body, "base");
    out.title = readString(body, "title");
    if (body.contains("deadline") && !body.at("deadline").is_null()) {
        int dl = 0;
        if (readInt(body, "deadline", "deadline", true, dl, problems)) {
            if (dl < 1) {
                problems.push_back("deadline: must be >= 1 minute");
            } else {
                out.deadline = dl;
            }
        }
    }
    bool arrays = true;
    for (const char* key : {"sites", "depots"}) {
        if (!body.contains(key) || !body.at(key).is_array()) {
            problems.push_back(std::string("\"") + key + "\" must be an array");
            arrays = false;
        }
    }
    if (!arrays) return out;

    std::vector<IdIndex> siteIds, depotIds;
    const Json& sites = body.at("sites");
    for (std::size_t i = 0; i < sites.size(); ++i) {
        const std::string where = "sites[" + std::to_string(i) + "]";
        const Json& s = sites[i];
        if (!s.is_object()) {
            problems.push_back(where + ": must be an object");
            continue;
        }
        int id = 0, demand = 0;
        double urgency = 0.0, lat = 0.0, lon = 0.0;
        bool ok = readInt(s, "id", where, true, id, problems);
        ok = readInt(s, "demand", where, true, demand, problems) && ok;
        ok = readDouble(s, "urgency", where, urgency, problems) && ok;
        ok = readDouble(s, "lat", where, lat, problems) && ok;
        ok = readDouble(s, "lon", where, lon, problems) && ok;
        if (!ok) continue;
        if (id < 0) problems.push_back(where + ": id must be >= 0");
        if (demand < 0) problems.push_back(where + ": demand must be >= 0");
        if (!(urgency > 0.0)) problems.push_back(where + ": urgency must be > 0");
        if (!checkLatLon(lat, lon, where, problems) || id < 0 || demand < 0 || !(urgency > 0.0)) {
            continue;
        }
        out.data.sites.emplace_back(id, readString(s, "name"), demand, urgency, lat, lon);
        siteIds.push_back({id, static_cast<int>(i)});
    }

    const Json& depots = body.at("depots");
    for (std::size_t i = 0; i < depots.size(); ++i) {
        const std::string where = "depots[" + std::to_string(i) + "]";
        const Json& d = depots[i];
        if (!d.is_object()) {
            problems.push_back(where + ": must be an object");
            continue;
        }
        int id = 0, supply = 0;
        double lat = 0.0, lon = 0.0;
        bool ok = readInt(d, "id", where, true, id, problems);
        ok = readInt(d, "supply", where, true, supply, problems) && ok;
        ok = readDouble(d, "lat", where, lat, problems) && ok;
        ok = readDouble(d, "lon", where, lon, problems) && ok;
        if (!ok) continue;
        if (id < 0) problems.push_back(where + ": id must be >= 0");
        if (supply < 0) problems.push_back(where + ": supply must be >= 0");
        if (!checkLatLon(lat, lon, where, problems) || id < 0 || supply < 0) continue;
        out.data.depots.emplace_back(id, readString(d, "name"), supply, lat, lon);
        depotIds.push_back({id, static_cast<int>(i)});
    }

    const std::vector<IdIndex> sitesById = sortedById(siteIds);
    const std::vector<IdIndex> depotsById = sortedById(depotIds);
    checkUnique(sitesById, "sites", problems);
    checkUnique(depotsById, "depots", problems);

    if (body.contains("links") && !body.at("links").is_null()) {
        if (!body.at("links").is_array()) {
            problems.push_back("\"links\" must be an array");
            return out;
        }
        out.hasLinks = true;
        const Json& links = body.at("links");
        std::vector<Link> kept;
        for (std::size_t i = 0; i < links.size(); ++i) {
            const std::string where = "links[" + std::to_string(i) + "]";
            const Json& l = links[i];
            if (!l.is_object()) {
                problems.push_back(where + ": must be an object");
                continue;
            }
            int depotId = 0, siteId = 0, capacity = 0;
            bool ok = readInt(l, "depotId", where, true, depotId, problems);
            ok = readInt(l, "siteId", where, true, siteId, problems) && ok;
            ok = readInt(l, "capacity", where, true, capacity, problems) && ok;
            if (!ok) continue;
            if (capacity < 0) {
                problems.push_back(where + ": capacity must be >= 0");
                continue;
            }
            if (idFinder().find(depotsById, depotId) == -1) {
                problems.push_back(where + ": unknown depot id " + std::to_string(depotId));
                continue;
            }
            if (idFinder().find(sitesById, siteId) == -1) {
                problems.push_back(where + ": unknown site id " + std::to_string(siteId));
                continue;
            }
            kept.push_back({depotId, siteId, capacity});
        }
        // the same (depot, site) pair twice
        std::vector<Link> byPair = kept;
        MergeSort<Link>([](const Link& a, const Link& b) {
            return a.depotId != b.depotId ? a.depotId < b.depotId : a.siteId < b.siteId;
        }).sort(byPair);
        for (std::size_t k = 1; k < byPair.size(); ++k) {
            if (byPair[k].depotId == byPair[k - 1].depotId &&
                byPair[k].siteId == byPair[k - 1].siteId) {
                problems.push_back("links: depot " + std::to_string(byPair[k].depotId) +
                                   " -> site " + std::to_string(byPair[k].siteId) +
                                   " given twice");
            }
        }
        out.data.links = kept;
    }
    return out;
}
