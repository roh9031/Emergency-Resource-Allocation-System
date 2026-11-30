// Unit tests for ApiController (server/ApiController.h)
// Every route of web/API.md called directly (no socket): statuses, the
// documented example values, the what-if parameters, the editor round trip
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "ApiController.h"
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

}  // namespace

void runApiControllerTests() {
    RUN_TEST(testBasicRoutes);
    RUN_TEST(testRunMotivating);
    RUN_TEST(testRunErrors);
    RUN_TEST(testRunSupplyOverride);
    RUN_TEST(testExperiments);
    RUN_TEST(testSaveScenario);
}
