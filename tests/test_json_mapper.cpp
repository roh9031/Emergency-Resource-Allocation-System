// Unit tests for JsonMapper (server/JsonMapper.h)
// Output shapes match web/API.md; the editor parser lists every problem
#include <cstddef>
#include <string>
#include <vector>

#include "JsonMapper.h"
#include "test_harness.h"

namespace {

using Json = nlohmann::json;

ScenarioRepository::Entry motivating() {
    ScenarioRepository::Entry e;
    e.name = "motivating";
    e.title = "Sample: motivating";
    e.data.sites.emplace_back(1, "X", 1, 10.0, 35.6, -82.55);
    e.data.sites.emplace_back(2, "Y", 1, 9.0, 35.7, -82.4);
    e.data.depots.emplace_back(1, "A", 1, 35.58, -82.5);
    e.data.depots.emplace_back(2, "B", 1, 35.52, -82.65);
    e.data.links.push_back({1, 1, 1});
    e.data.links.push_back({1, 2, 1});
    e.data.links.push_back({2, 1, 1});
    return e;
}

bool hasProblemContaining(const std::vector<std::string>& problems, const std::string& text) {
    for (const std::string& p : problems) {
        if (p.find(text) != std::string::npos) return true;
    }
    return false;
}

// 1. Error body: {"error": {"status", "message", ["problems"]}}
void testError() {
    const Json plain = JsonMapper::error(404, "gone");
    CHECK_EQ(plain["error"]["status"].get<int>(), 404);
    CHECK_EQ(plain["error"]["message"].get<std::string>(), std::string("gone"));
    CHECK(!plain["error"].contains("problems"));
    const Json listed = JsonMapper::error(400, "bad", {"a", "b"});
    CHECK_EQ(listed["error"]["problems"].size(), static_cast<std::size_t>(2));
}

// 2. Summary and full scenario carry the documented fields
void testSummaryAndScenario() {
    const auto e = motivating();
    const Json s = JsonMapper::summary(e);
    CHECK_EQ(s["sites"].get<int>(), 2);
    CHECK_EQ(s["links"].get<int>(), 3);
    CHECK_EQ(s["totalDemand"].get<long long>(), 2LL);
    CHECK_EQ(s["totalSupply"].get<long long>(), 2LL);
    CHECK(!s["hasRoads"].get<bool>());
    CHECK(s["deadline"].is_null());

    const Json full = JsonMapper::scenario(e);
    CHECK_EQ(full["sites"][0]["urgency"].get<double>(), 10.0);
    CHECK_EQ(full["depots"][1]["name"].get<std::string>(), std::string("B"));
    CHECK_EQ(full["links"][2]["depotId"].get<int>(), 2);
    CHECK(!full["links"][0].contains("minutes"));  // no roads
    CHECK(full["unreachableSites"].empty());
    CHECK_EQ(full["totals"]["demand"].get<long long>(), 2LL);
}

// 3. Run response: overrides echoed, network, results in order, best
void testRun() {
    const auto e = motivating();
    const auto report = AllocationService().run(e.data, {"A1", "A2"});
    JsonMapper::Overrides o;
    o.supply = {{2, 1}};
    const Json j = JsonMapper::run("motivating", e.data, false, o, report);
    CHECK_EQ(j["scenario"].get<std::string>(), std::string("motivating"));
    CHECK_EQ(j["overrides"]["supply"][0]["depotId"].get<int>(), 2);
    CHECK(j["overrides"]["deadline"].is_null());
    CHECK_EQ(j["network"]["source"].get<std::string>(), std::string("links.csv"));
    CHECK_EQ(j["results"][0]["method"].get<std::string>(), std::string("A1"));
    CHECK_EQ(j["results"][0]["metrics"]["delivered"].get<long long>(), 1LL);
    CHECK_EQ(j["results"][0]["shipments"].size(), static_cast<std::size_t>(1));
    CHECK_EQ(j["results"][1]["sites"].size(), static_cast<std::size_t>(2));
    CHECK_EQ(j["best"]["method"].get<std::string>(), std::string("A2"));
}

// 4. A good editor scenario parses with no problems
void testParseGood() {
    const Json body = Json::parse(R"({
        "title": "T", "deadline": 90,
        "sites": [{"id": 5, "name": "S", "demand": 3, "urgency": 2.5, "lat": 28, "lon": -82}],
        "depots": [{"id": 1, "supply": 2, "lat": 28.1, "lon": -82.1}],
        "links": [{"depotId": 1, "siteId": 5, "capacity": 3}]
    })");
    std::vector<std::string> problems;
    const auto out = JsonMapper::parseScenario(body, problems);
    CHECK(problems.empty());
    CHECK_EQ(out.title, std::string("T"));
    CHECK_EQ(out.deadline, 90);
    CHECK(out.hasLinks);
    CHECK_EQ(out.data.sites.size(), static_cast<std::size_t>(1));
    CHECK_EQ(out.data.depots[0].name(), std::string(""));  // name optional
    CHECK_EQ(out.data.links[0].capacity, 3);
}

/* 5. Every kind of bad input is reported (and nothing throws): wrong types,
   ranges, duplicate ids, unknown link ends, a link twice, non-object body */
void testParseProblems() {
    const Json body = Json::parse(R"({
        "deadline": 0,
        "sites": [{"id": 1, "demand": -1, "urgency": 0, "lat": 91, "lon": 0},
                  {"id": 2, "demand": 1, "urgency": 1, "lat": 0, "lon": 0},
                  {"id": 2, "demand": 1, "urgency": 1, "lat": 0, "lon": 0},
                  {"id": "x", "demand": 1.5, "lat": 0, "lon": 0}],
        "depots": [{"id": 1, "supply": 1, "lat": 0, "lon": 200}, {"id": 3, "supply": 1, "lat": 0, "lon": 0}],
        "links": [{"depotId": 9, "siteId": 2, "capacity": 1},
                  {"depotId": 3, "siteId": 7, "capacity": 1},
                  {"depotId": 3, "siteId": 2, "capacity": -1},
                  {"depotId": 3, "siteId": 2, "capacity": 1},
                  {"depotId": 3, "siteId": 2, "capacity": 1}]
    })");
    std::vector<std::string> p;
    JsonMapper::parseScenario(body, p);
    CHECK(hasProblemContaining(p, "deadline: must be >= 1"));
    CHECK(hasProblemContaining(p, "sites[0]: demand must be >= 0"));
    CHECK(hasProblemContaining(p, "sites[0]: urgency must be > 0"));
    CHECK(hasProblemContaining(p, "sites[0]: lat must be"));
    CHECK(hasProblemContaining(p, "duplicate id 2"));
    CHECK(hasProblemContaining(p, "sites[3]: \"id\" must be a whole number"));
    CHECK(hasProblemContaining(p, "sites[3]: \"demand\" must be a whole number"));
    CHECK(hasProblemContaining(p, "sites[3]: missing \"urgency\""));
    CHECK(hasProblemContaining(p, "depots[0]: lon must be"));
    CHECK(hasProblemContaining(p, "links[0]: unknown depot id 9"));
    CHECK(hasProblemContaining(p, "links[1]: unknown site id 7"));
    CHECK(hasProblemContaining(p, "links[2]: capacity must be >= 0"));
    CHECK(hasProblemContaining(p, "given twice"));

    std::vector<std::string> p2;
    JsonMapper::parseScenario(Json::array(), p2);
    CHECK(hasProblemContaining(p2, "body must be a JSON object"));
    std::vector<std::string> p3;
    JsonMapper::parseScenario(Json::parse(R"({"sites": 3})"), p3);
    CHECK(hasProblemContaining(p3, "\"sites\" must be an array"));
    CHECK(hasProblemContaining(p3, "\"depots\" must be an array"));
}

}  // namespace

void runJsonMapperTests() {
    RUN_TEST(testError);
    RUN_TEST(testSummaryAndScenario);
    RUN_TEST(testRun);
    RUN_TEST(testParseGood);
    RUN_TEST(testParseProblems);
}
