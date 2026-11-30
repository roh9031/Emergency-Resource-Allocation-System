#include "ApiController.h"

#include <cmath>
#include <cstddef>
#include <exception>
#include <memory>
#include <stdexcept>
#include <utility>

#include <nlohmann/json.hpp>

#include "JsonMapper.h"
#include "algorithms/RoadLinkBuilder.h"
#include "domain/RoadGraph.h"
#include "io/CsvReader.h"

namespace {

using Json = nlohmann::json;

// Thrown by the parameter helpers; handle() turns it into a 400
struct BadRequest : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Grid limits so one request cannot keep the server busy for long
constexpr int kMaxGridSize = 500;
constexpr int kMaxSeeds = 10;
// Work budget: sum of sites over all instances (cells x seeds). A 500-site
// instance takes about 130 ms for all five methods in Release, so 20,000
// site-instances (e.g. 40 instances of 500 sites) is a few seconds
constexpr long long kMaxGridSiteRuns = 20000;
constexpr int kSitesPerDepot = 10;
// Longest deadline a run or an edited scenario may ask for (one day)
constexpr int kMaxDeadline = 1440;

ApiController::Response reply(int status, const Json& body) {
    return {status, body.dump()};
}

ApiController::Response fail(int status, const std::string& message,
                             const std::vector<std::string>& problems = {}) {
    return reply(status, JsonMapper::error(status, message, problems));
}

// Value of ?key=..., or nullptr. Time O(q) space O(1)
const std::string* param(const ApiController::Request& r, const std::string& key) {
    for (const auto& kv : r.query) {
        if (kv.first == key) return &kv.second;
    }
    return nullptr;
}

std::vector<std::string> splitOn(const std::string& text, char sep) {
    std::vector<std::string> parts;
    std::string current;
    for (char c : text) {
        if (c == sep) {
            parts.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    parts.push_back(current);
    return parts;
}

// Whole string must be an integer
int toInt(const std::string& s, const std::string& what) {
    std::size_t used = 0;
    long long v = 0;
    try {
        v = std::stoll(s, &used);
    } catch (const std::exception&) {
        throw BadRequest(what + ": '" + s + "' is not a whole number");
    }
    if (used != s.size() || v < -2147483647LL || v > 2147483647LL) {
        throw BadRequest(what + ": '" + s + "' is not a whole number");
    }
    return static_cast<int>(v);
}

// Whole string must be a finite number
double toDouble(const std::string& s, const std::string& what) {
    std::size_t used = 0;
    double v = 0.0;
    try {
        v = std::stod(s, &used);
    } catch (const std::exception&) {
        throw BadRequest(what + ": '" + s + "' is not a number");
    }
    if (used != s.size() || !std::isfinite(v)) {
        throw BadRequest(what + ": '" + s + "' is not a number");
    }
    return v;
}

// "a:b,c:d" (sep ':') or "a-b,c-d" (sep '-') into integer pairs
std::vector<std::pair<int, int>> pairsParam(const std::string& text, char sep,
                                            const std::string& what) {
    std::vector<std::pair<int, int>> out;
    if (text.empty()) return out;
    for (const std::string& item : splitOn(text, ',')) {
        const std::vector<std::string> two = splitOn(item, sep);
        if (two.size() != 2) {
            throw BadRequest(what + ": '" + item + "' should look like a" + sep + "b");
        }
        out.push_back({toInt(two[0], what), toInt(two[1], what)});
    }
    return out;
}

std::vector<double> doublesParam(const ApiController::Request& r, const std::string& key,
                                 const std::vector<double>& fallback) {
    const std::string* text = param(r, key);
    if (text == nullptr) return fallback;
    std::vector<double> out;
    for (const std::string& item : splitOn(*text, ',')) out.push_back(toDouble(item, key));
    return out;
}

// "rho0.3_dl60" -> (0.3, 60); (0, 0) if the name has another shape
std::pair<double, int> rhoAndDeadline(const std::string& scenario) {
    const std::size_t cut = scenario.find("_dl");
    if (scenario.rfind("rho", 0) != 0 || cut == std::string::npos) return {0.0, 0};
    try {
        return {std::stod(scenario.substr(3, cut - 3)), std::stoi(scenario.substr(cut + 3))};
    } catch (const std::exception&) {
        return {0.0, 0};
    }
}

}  // namespace

ApiController::ApiController(ScenarioRepository& repo, std::string sensitivityCsv)
    : repo_(repo), sensitivityCsv_(std::move(sensitivityCsv)) {}

/* Pseudocode
   match (method, path) against the routes of web/API.md; unknown -> 404
   BadRequest / invalid_argument -> 400, anything else -> 500 */
ApiController::Response ApiController::handle(const Request& request) const {
    try {
        const std::string& p = request.path;
        const std::string prefix = "/api/scenarios/";
        if (request.method == "GET") {
            if (p == "/api/health") return reply(200, {{"status", "ok"}});
            if (p == "/api/methods") return reply(200, JsonMapper::methods());
            if (p == "/api/scenarios") return scenarioList();
            if (p == "/api/run") return run(request);
            if (p == "/api/experiments/sensitivity") return sensitivity();
            if (p == "/api/experiments/grid") return grid(request);
            if (p.size() > prefix.size() && p.compare(0, prefix.size(), prefix) == 0) {
                const std::string rest = p.substr(prefix.size());
                const std::string roadsSuffix = "/roads";
                if (rest.size() > roadsSuffix.size() &&
                    rest.compare(rest.size() - roadsSuffix.size(), roadsSuffix.size(),
                                 roadsSuffix) == 0) {
                    return roads(rest.substr(0, rest.size() - roadsSuffix.size()));
                }
                if (rest.find('/') == std::string::npos) return scenarioDetail(rest);
            }
        } else if (request.method == "POST" && p == "/api/scenarios") {
            return saveScenario(request);
        }
        return fail(404, "no route " + request.method + " " + p);
    } catch (const BadRequest& e) {
        return fail(400, e.what());
    } catch (const std::invalid_argument& e) {
        return fail(400, e.what());
    } catch (const std::exception& e) {
        return fail(500, e.what());
    }
}

// Time O(s (n + m)) space O(s)
ApiController::Response ApiController::scenarioList() const {
    Json list = Json::array();
    for (const auto& e : repo_.all()) list.push_back(JsonMapper::summary(*e));
    return reply(200, {{"scenarios", list}});
}

ApiController::Response ApiController::scenarioDetail(const std::string& name) const {
    const auto e = repo_.find(name);
    if (!e) return fail(404, "unknown scenario '" + name + "'");
    return reply(200, JsonMapper::scenario(*e));
}

ApiController::Response ApiController::roads(const std::string& name) const {
    const auto e = repo_.find(name);
    if (!e) return fail(404, "unknown scenario '" + name + "'");
    if (!e->hasRoads) return fail(404, "scenario '" + name + "' has no road network");
    return reply(200, JsonMapper::roads(*e->roads));
}

/* Pseudocode
   scenario must exist; methods = comma list (empty = all)
   supply "id:units,..." -> AllocationService::withSupply
   closed / deadline only for scenarios with roads (400 otherwise):
       closed: copy the road graph, close each u-v (ids from /roads,
           1-based; a road that does not exist -> 400), links =
           linkBuilder.build(copy, deadline or the scenario's default)
       deadline only: links = linkBuilder.build(deadline) from cached times
   report = service.run(data, methods); any invalid result -> 500
   Time: with closed, a copy O(n + E) and D Dijkstra runs; with deadline
   only O(D S); plus the methods' cost */
ApiController::Response ApiController::run(const Request& request) const {
    const std::string* name = param(request, "scenario");
    if (name == nullptr || name->empty()) throw BadRequest("missing parameter 'scenario'");
    const auto e = repo_.find(*name);
    if (!e) return fail(404, "unknown scenario '" + *name + "'");

    std::vector<std::string> methods;
    if (const std::string* m = param(request, "methods")) {
        if (!m->empty()) methods = splitOn(*m, ',');
    }

    JsonMapper::Overrides overrides;
    if (const std::string* s = param(request, "supply")) {
        overrides.supply = pairsParam(*s, ':', "supply");
    }
    if (const std::string* c = param(request, "closed")) {
        overrides.closed = pairsParam(*c, '-', "closed");
    }
    if (const std::string* d = param(request, "deadline")) {
        overrides.deadline = toInt(*d, "deadline");
        if (overrides.deadline < 1 || overrides.deadline > kMaxDeadline) {
            throw BadRequest("deadline: must be from 1 to " + std::to_string(kMaxDeadline) +
                             " minutes");
        }
    }
    if (!e->hasRoads && (!overrides.closed.empty() || overrides.deadline > 0)) {
        throw BadRequest("scenario '" + *name +
                         "' has no road network, so 'closed' and 'deadline' do not apply");
    }

    LoadedData data = overrides.supply.empty()
                          ? e->data
                          : AllocationService::withSupply(e->data, overrides.supply);
    const int deadline = overrides.deadline > 0 ? overrides.deadline : e->deadline;
    if (!overrides.closed.empty()) {
        RoadGraph roads = *e->roads;  // this request's copy; the shared one stays open
        for (const auto& uv : overrides.closed) {
            const int n = roads.numNodes();
            if (uv.first < 1 || uv.first > n || uv.second < 1 || uv.second > n ||
                roads.closeRoad(uv.first - 1, uv.second - 1) == 0) {
                throw BadRequest("closed: there is no road " + std::to_string(uv.first) + "-" +
                                 std::to_string(uv.second));
            }
        }
        data.links = e->linkBuilder->build(roads, deadline);
    } else if (overrides.deadline > 0) {
        data.links = e->linkBuilder->build(deadline);  // open roads: cached times
    }
    const AllocationService::RunReport report = service_.run(data, methods);
    for (const auto& r : report.results) {
        if (!r.metrics.valid) {
            return fail(500, "method " + r.metrics.method + " produced an invalid allocation");
        }
    }
    return reply(200, JsonMapper::run(*name, data, e->hasRoads, overrides, report));
}

// Reads the committed Milton results CSV. Time O(rows) space O(rows)
ApiController::Response ApiController::sensitivity() const {
    CsvReader reader(sensitivityCsv_);
    std::vector<CsvReader::Row> rows;
    try {
        rows = reader.read();
    } catch (const std::runtime_error&) {
        return fail(404, "no sensitivity results at " + sensitivityCsv_);
    }
    if (rows.empty()) return reply(200, {{"rows", Json::array()}});

    const std::vector<std::string>& header = rows[0].fields;
    auto column = [&header](const std::string& name) {
        for (std::size_t i = 0; i < header.size(); ++i) {
            if (header[i] == name) return static_cast<int>(i);
        }
        throw std::runtime_error("sensitivity CSV has no column '" + name + "'");
    };
    const int cScenario = column("scenario"), cMethod = column("method"),
              cDelivered = column("delivered"), cWeighted = column("weighted"),
              cGap = column("gap"), cCoverage = column("coverage"), cMinFill = column("min_fill"),
              cNothing = column("sites_with_nothing"), cMs = column("runtime_ms"),
              cValid = column("valid");

    Json out = Json::array();
    for (std::size_t i = 1; i < rows.size(); ++i) {
        const std::vector<std::string>& f = rows[i].fields;
        if (f.size() != header.size()) continue;
        const auto rd = rhoAndDeadline(f[cScenario]);
        out.push_back({{"scenario", f[cScenario]},
                       {"rho", rd.first},
                       {"deadline", rd.second},
                       {"method", f[cMethod]},
                       {"delivered", std::stoll(f[cDelivered])},
                       {"weighted", std::stod(f[cWeighted])},
                       {"gap", std::stod(f[cGap])},
                       {"coverage", std::stod(f[cCoverage])},
                       {"minFill", std::stod(f[cMinFill])},
                       {"sitesWithNothing", std::stoi(f[cNothing])},
                       {"runtimeMs", std::stod(f[cMs])},
                       {"valid", f[cValid] == "1"}});
    }
    return reply(200, {{"rows", out}});
}

/* Pseudocode
   read sizes / scarcity / reach / critical / seeds (defaults in API.md),
   check every limit, then service.runGrid */
ApiController::Response ApiController::grid(const Request& request) const {
    ExperimentRunner::Grid g;
    for (double s : doublesParam(request, "sizes", {50})) {
        if (s != std::floor(s) || s < 1 || s > kMaxGridSize) {
            throw BadRequest("sizes: each must be a whole number from 1 to " +
                             std::to_string(kMaxGridSize));
        }
        g.sizes.push_back(static_cast<int>(s));
    }
    g.scarcities = doublesParam(request, "scarcity", {0.3, 0.5, 0.7, 0.9, 1.1});
    g.reaches = doublesParam(request, "reach", {0.1, 0.3, 0.5});
    g.criticalShares = doublesParam(request, "critical", {0.3});
    g.seeds = 3;
    if (const std::string* s = param(request, "seeds")) g.seeds = toInt(*s, "seeds");
    g.sitesPerDepot = kSitesPerDepot;

    for (double v : g.scarcities) {
        if (!(v > 0.0)) throw BadRequest("scarcity: each must be > 0");
    }
    for (double v : g.reaches) {
        if (!(v > 0.0 && v <= 1.0)) throw BadRequest("reach: each must be in (0, 1]");
    }
    for (double v : g.criticalShares) {
        if (!(v >= 0.0 && v <= 1.0)) throw BadRequest("critical: each must be in [0, 1]");
    }
    if (g.seeds < 1 || g.seeds > kMaxSeeds) {
        throw BadRequest("seeds: must be from 1 to " + std::to_string(kMaxSeeds));
    }
    long long sizeSum = 0;
    for (int n : g.sizes) sizeSum += n;
    const long long siteRuns = sizeSum * static_cast<long long>(g.scarcities.size()) *
                               static_cast<long long>(g.reaches.size()) *
                               static_cast<long long>(g.criticalShares.size()) * g.seeds;
    if (siteRuns > kMaxGridSiteRuns) {
        throw BadRequest("grid too large: " + std::to_string(siteRuns) +
                         " site-runs (sites x instances), at most " +
                         std::to_string(kMaxGridSiteRuns));
    }
    return reply(200, JsonMapper::grid(g, service_.runGrid(g)));
}

/* Pseudocode
   parse JSON (bad JSON -> 400); JsonMapper::parseScenario lists problems
   base, if given, must exist; links are required unless the base has roads
   store as custom-N -> 201 */
ApiController::Response ApiController::saveScenario(const Request& request) const {
    Json body;
    try {
        body = Json::parse(request.body);
    } catch (const nlohmann::json::parse_error& e) {
        return fail(400, std::string("body is not valid JSON: ") + e.what());
    }
    std::vector<std::string> problems;
    JsonMapper::EditedScenario edited = JsonMapper::parseScenario(body, problems);

    std::shared_ptr<const ScenarioRepository::Entry> base;
    if (!edited.base.empty()) {
        base = repo_.find(edited.base);
        if (!base) {
            problems.push_back("base: unknown scenario '" + edited.base + "'");
        }
    }
    const bool roadBase = base && base->hasRoads;
    if (!roadBase && !edited.hasLinks) {
        problems.push_back("links: required unless \"base\" is a scenario with roads");
    }
    if (edited.deadline > kMaxDeadline) {
        problems.push_back("deadline: must be at most " + std::to_string(kMaxDeadline) +
                           " minutes");
    }
    if (!problems.empty()) return fail(400, "invalid scenario", problems);

    if (!roadBase) {
        const std::string name = repo_.addCustom(edited.title, edited.data, 0);
        return reply(201, JsonMapper::summary(*repo_.find(name)));
    }
    // Road base: snap the edited sites and depots onto its roads and build
    // the links from travel time (any "links" sent are ignored, see API.md)
    const int deadline = edited.deadline > 0 ? edited.deadline : base->deadline;
    // shared_ptr from new, not make_shared: GCC 16 gives a false
    // -Warray-bounds on make_shared's inlined destructor of this class
    const std::shared_ptr<const RoadLinkBuilder> builder(
        new RoadLinkBuilder(*base->roads, edited.data));
    edited.data.links = builder->build(deadline);
    const std::string name =
        repo_.addCustom(edited.title, std::move(edited.data), deadline, base->roads, builder);
    return reply(201, JsonMapper::summary(*repo_.find(name)));
}
