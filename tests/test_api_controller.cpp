// Unit tests for ApiController (server/ApiController.h)
// Every route of web/API.md called directly (no socket): statuses, the
// documented example values, the what-if parameters, the editor round trip
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "ApiController.h"
#include "io/DimacsGraphReader.h"
#include "test_harness.h"

#ifndef RELIEFROUTE_SOURCE_DIR
#define RELIEFROUTE_SOURCE_DIR "."
#endif

namespace {

using Json = nlohmann::json;
using Query = std::vector<std::pair<std::string, std::string>>;

struct Fixture {
    ScenarioRepository repo;
    ApiController api;
    Fixture()
        : api(repo, std::string(RELIEFROUTE_SOURCE_DIR) +
                        "/data/case_study/milton/sensitivity_results.csv") {
        repo.loadFromRoot(RELIEFROUTE_SOURCE_DIR);
    }
    ApiController::Response get(const std::string& path, const Query& q = {}) const {
        return api.handle({"GET", path, q, ""});
    }
    ApiController::Response post(const std::string& path, const std::string& body) const {
        return api.handle({"POST", path, {}, body});
    }
};

Json body(const ApiController::Response& r) { return Json::parse(r.body); }

// 1. health, methods, scenario list, one scenario, unknown routes
void testBasicRoutes() {
    const Fixture f;
    CHECK_EQ(f.get("/api/health").status, 200);
    const auto methods = body(f.get("/api/methods"));
    CHECK_EQ(methods["methods"].size(), static_cast<std::size_t>(5));
    const auto list = body(f.get("/api/scenarios"));
    CHECK_EQ(list["scenarios"].size(), static_cast<std::size_t>(14));
    const auto basic = f.get("/api/scenarios/basic");
    CHECK_EQ(basic.status, 200);
    CHECK_EQ(body(basic)["sites"].size(), static_cast<std::size_t>(3));
    CHECK_EQ(f.get("/api/scenarios/nope").status, 404);
    CHECK_EQ(f.get("/api/scenarios/basic/roads").status, 404);  // no roads
    CHECK_EQ(f.get("/api/nothing").status, 404);
    CHECK_EQ(f.post("/api/run", "").status, 404);  // run is GET only
    CHECK_EQ(body(f.get("/api/nothing"))["error"]["status"].get<int>(), 404);
}

// 2. The API.md example: motivating, A1 = 10 with gap 9/19, A2 = 19 is best
void testRunMotivating() {
    const Fixture f;
    const auto r = f.get("/api/run", {{"scenario", "motivating"}, {"methods", "A1,A2"}});
    CHECK_EQ(r.status, 200);
    const Json j = body(r);
    CHECK_EQ(j["results"].size(), static_cast<std::size_t>(2));
    CHECK_EQ(j["results"][0]["metrics"]["weighted"].get<double>(), 10.0);
    CHECK(j["results"][0]["metrics"]["gap"].get<double>() > 0.473 &&
          j["results"][0]["metrics"]["gap"].get<double>() < 0.474);
    CHECK_EQ(j["best"]["method"].get<std::string>(), std::string("A2"));
    CHECK_EQ(j["best"]["weighted"].get<double>(), 19.0);
}

// 3. Parameter errors are 400, an unknown scenario 404
void testRunErrors() {
    const Fixture f;
    CHECK_EQ(f.get("/api/run").status, 400);
    CHECK_EQ(f.get("/api/run", {{"scenario", "nope"}}).status, 404);
    CHECK_EQ(f.get("/api/run", {{"scenario", "basic"}, {"methods", "A9"}}).status, 400);
    CHECK_EQ(f.get("/api/run", {{"scenario", "basic"}, {"methods", "A1,A1"}}).status, 400);
    CHECK_EQ(f.get("/api/run", {{"scenario", "basic"}, {"supply", "1:x"}}).status, 400);
    CHECK_EQ(f.get("/api/run", {{"scenario", "basic"}, {"supply", "1"}}).status, 400);
    CHECK_EQ(f.get("/api/run", {{"scenario", "basic"}, {"supply", "99:1"}}).status, 400);
    CHECK_EQ(f.get("/api/run", {{"scenario", "basic"}, {"closed", "1-2"}}).status, 400);
    CHECK_EQ(f.get("/api/run", {{"scenario", "basic"}, {"deadline", "90"}}).status, 400);
}

// 4. Supply what-if on basic: depot 1 set to 0 leaves only depot 2's stock
void testRunSupplyOverride() {
    const Fixture f;
    const Json before = body(f.get("/api/run", {{"scenario", "basic"}, {"methods", "A2"}}));
    const Json after =
        body(f.get("/api/run", {{"scenario", "basic"}, {"methods", "A2"}, {"supply", "1:0"}}));
    CHECK(after["totals"]["supply"].get<long long>() < before["totals"]["supply"].get<long long>());
    CHECK(after["results"][0]["metrics"]["delivered"].get<long long>() <=
          after["totals"]["supply"].get<long long>());
    CHECK_EQ(after["overrides"]["supply"][0]["units"].get<int>(), 0);
}

// 5. Experiments: the 45 Milton rows; a small grid; grid limits
void testExperiments() {
    const Fixture f;
    const Json s = body(f.get("/api/experiments/sensitivity"));
    CHECK_EQ(s["rows"].size(), static_cast<std::size_t>(45));
    CHECK_EQ(s["rows"][0]["deadline"].get<int>(), 60);

    const auto g = f.get("/api/experiments/grid",
                         {{"sizes", "20"}, {"scarcity", "0.5"}, {"reach", "0.3"}, {"seeds", "2"}});
    CHECK_EQ(g.status, 200);
    CHECK_EQ(body(g)["cells"].size(), static_cast<std::size_t>(5));
    CHECK_EQ(body(g)["rows"].get<int>(), 10);

    CHECK_EQ(f.get("/api/experiments/grid", {{"seeds", "11"}}).status, 400);
    CHECK_EQ(f.get("/api/experiments/grid", {{"sizes", "501"}}).status, 400);
    CHECK_EQ(f.get("/api/experiments/grid", {{"sizes", "2.5"}}).status, 400);
    CHECK_EQ(f.get("/api/experiments/grid", {{"reach", "0"}}).status, 400);
    CHECK_EQ(f.get("/api/experiments/grid", {{"scarcity", "-1"}}).status, 400);
    CHECK_EQ(f.get("/api/experiments/grid", {{"critical", "2"}}).status, 400);
    CHECK_EQ(f.get("/api/experiments/grid",
                   {{"sizes", "500,500"}, {"scarcity", "0.5,1.1"}, {"seeds", "10"}})
                 .status,
             400);  // 1000 sites x 2 x 3 x 1 x 10 > 20,000
}

/* 6. Editor round trip: POST a scenario -> 201 custom-1 -> it can be run;
   problems -> 400 with a list; bad JSON -> 400 */
void testSaveScenario() {
    const Fixture f;
    const auto created = f.post("/api/scenarios", R"({
        "title": "tiny",
        "sites": [{"id": 1, "demand": 3, "urgency": 2, "lat": 28, "lon": -82}],
        "depots": [{"id": 1, "supply": 2, "lat": 28.1, "lon": -82.1}],
        "links": [{"depotId": 1, "siteId": 1, "capacity": 5}]})");
    CHECK_EQ(created.status, 201);
    CHECK_EQ(body(created)["name"].get<std::string>(), std::string("custom-1"));
    const Json run = body(f.get("/api/run", {{"scenario", "custom-1"}, {"methods", "A4"}}));
    CHECK_EQ(run["results"][0]["metrics"]["delivered"].get<long long>(), 2LL);

    const auto bad = f.post("/api/scenarios",
                            R"({"sites": [{"id": 1, "demand": 1, "urgency": 0, "lat": 0, "lon": 0}],
                                "depots": []})");
    CHECK_EQ(bad.status, 400);
    CHECK(body(bad)["error"]["problems"].size() >= 2);  // urgency + links missing
    CHECK_EQ(f.post("/api/scenarios", "{bad").status, 400);
    CHECK_EQ(f.post("/api/scenarios", R"({"base": "nope", "sites": [], "depots": [], "links": []})")
                 .status,
             400);
}

/* A road scenario on data/sample/roads/tiny.gr: 1 <-> 2 (1 min),
   2 <-> 3 (2 min), one-way 3 -> 4 (0.5 min). The depot sits on node 1 and
   the sites on nodes 2, 3, 4, so with no access time the road links are
   1 -> 10 (1 min), 1 -> 20 (3 min), 1 -> 30 (3.5 min) */
void addTinyRoads(ScenarioRepository& repo) {
    const std::string dir = std::string(RELIEFROUTE_SOURCE_DIR) + "/data/sample/roads/";
    auto roads = std::make_shared<const RoadGraph>(
        DimacsGraphReader().read(dir + "tiny.gr", dir + "tiny.co"));
    ScenarioRepository::Entry e;
    e.name = "tinyroads";
    e.title = "tiny roads";
    e.data.depots.emplace_back(1, "D", 10, 35.60, -82.55);
    e.data.sites.emplace_back(10, "on 2", 4, 2.0, 35.58, -82.50);
    e.data.sites.emplace_back(20, "on 3", 4, 3.0, 35.70, -82.40);
    e.data.sites.emplace_back(30, "on 4", 4, 4.0, 35.52, -82.65);
    auto builder = std::make_shared<const RoadLinkBuilder>(*roads, e.data);
    e.data.links = builder->build(60);
    e.hasRoads = true;
    e.deadline = 60;
    e.roads = roads;
    e.linkBuilder = builder;
    repo.add(std::move(e));
}

// 7. Roads: the /roads layer, closures and deadline on /api/run, road-based editor
void testRoads() {
    Fixture f;
    addTinyRoads(f.repo);

    const auto roads = f.get("/api/scenarios/tinyroads/roads");
    CHECK_EQ(roads.status, 200);
    const Json r = body(roads);
    CHECK_EQ(r["count"].get<int>(), 3);  // 1-2 and 2-3 once each, 3 -> 4 one way
    CHECK_EQ(r["nodes"].get<int>(), 4);
    CHECK_EQ(r["roads"][0]["u"].get<int>(), 1);
    CHECK_EQ(r["roads"][0]["v"].get<int>(), 2);
    CHECK_EQ(r["roads"][0]["minutes"].get<double>(), 1.0);
    CHECK(!r["roads"][0].contains("oneWay"));
    CHECK(r["roads"][2]["oneWay"].get<bool>());

    const Json all = body(f.get("/api/run", {{"scenario", "tinyroads"}, {"methods", "A4"}}));
    CHECK_EQ(all["network"]["source"].get<std::string>(), std::string("roads"));
    CHECK_EQ(all["network"]["links"].get<int>(), 3);
    CHECK(all["results"][0]["shipments"][0].contains("minutes"));

    // closing 2-3 cuts off 20 and 30; it applies to this run only
    const Json cut = body(f.get("/api/run",
                                {{"scenario", "tinyroads"}, {"methods", "A4"}, {"closed", "3-2"}}));
    CHECK_EQ(cut["network"]["links"].get<int>(), 1);
    CHECK_EQ(cut["network"]["unreachableSites"].size(), static_cast<std::size_t>(2));
    CHECK_EQ(cut["overrides"]["closed"][0]["u"].get<int>(), 3);
    CHECK_EQ(body(f.get("/api/run", {{"scenario", "tinyroads"}}))["network"]["links"].get<int>(),
             3);

    // deadline 3 keeps 1 and 3 minutes, not 3.5
    const Json dl = body(f.get("/api/run", {{"scenario", "tinyroads"}, {"deadline", "3"}}));
    CHECK_EQ(dl["network"]["links"].get<int>(), 2);
    CHECK_EQ(dl["overrides"]["deadline"].get<int>(), 3);

    CHECK_EQ(f.get("/api/run", {{"scenario", "tinyroads"}, {"closed", "1-3"}}).status, 400);
    CHECK_EQ(f.get("/api/run", {{"scenario", "tinyroads"}, {"closed", "0-1"}}).status, 400);
    CHECK_EQ(f.get("/api/run", {{"scenario", "tinyroads"}, {"closed", "1-9"}}).status, 400);
    CHECK_EQ(f.get("/api/run", {{"scenario", "tinyroads"}, {"deadline", "0"}}).status, 400);
    CHECK_EQ(f.get("/api/run", {{"scenario", "tinyroads"}, {"deadline", "1441"}}).status, 400);

    // editor on a road base: links come from the roads, "links" not needed
    const auto created = f.post("/api/scenarios", R"({
        "base": "tinyroads", "title": "new depot on 3", "deadline": 2,
        "sites": [{"id": 10, "demand": 4, "urgency": 2, "lat": 35.58, "lon": -82.50},
                  {"id": 30, "demand": 4, "urgency": 4, "lat": 35.52, "lon": -82.65}],
        "depots": [{"id": 5, "supply": 6, "lat": 35.70, "lon": -82.40}]})");
    CHECK_EQ(created.status, 201);
    const Json c = body(created);
    CHECK(c["hasRoads"].get<bool>());
    CHECK_EQ(c["deadline"].get<int>(), 2);
    CHECK_EQ(c["links"].get<int>(), 2);  // 3 -> 2 (2 min) and 3 -> 4 (0.5 min)
    const std::string name = c["name"].get<std::string>();
    const Json run2 = body(f.get("/api/run", {{"scenario", name}, {"closed", "2-3"}}));
    CHECK_EQ(run2["network"]["links"].get<int>(), 1);
    CHECK_EQ(f.get("/api/scenarios/" + name + "/roads").status, 200);
}

}  // namespace

void runApiControllerTests() {
    RUN_TEST(testBasicRoutes);
    RUN_TEST(testRunMotivating);
    RUN_TEST(testRunErrors);
    RUN_TEST(testRunSupplyOverride);
    RUN_TEST(testExperiments);
    RUN_TEST(testSaveScenario);
    RUN_TEST(testRoads);
}
