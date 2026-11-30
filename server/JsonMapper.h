/* Converts between the C++ objects and the JSON documented in web/API.md
 Output: every response body. Input: the editor's scenario (POST
 /api/scenarios), checked field by field so a bad request gets a list of
 problems instead of a crash. No sockets here, so it is tested directly */
#pragma once

#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "ScenarioRepository.h"
#include "evaluation/ExperimentRunner.h"
#include "service/AllocationService.h"

class JsonMapper {
public:
    using Json = nlohmann::json;

    // What-if settings echoed back in a run response
    struct Overrides {
        std::vector<std::pair<int, int>> supply;              // (depotId, units)
        std::vector<std::pair<int, int>> closed;              // (u, v) roads
        int deadline = 0;                                     // 0 = not given
    };

    // An edited scenario as sent by the editor
    struct EditedScenario {
        std::string base;    // "" = none
        std::string title;
        int deadline = 0;    // 0 = not given
        bool hasLinks = false;
        LoadedData data;
    };

    // { "status": 404, "message": ..., ["problems": [...]] } wrapped in "error"
    // Time O(p) space O(p), p = problems
    static Json error(int status, const std::string& message,
                      const std::vector<std::string>& problems = {});

    // Picker summary of one scenario. Time O(n + m) space O(1) extra
    static Json summary(const ScenarioRepository::Entry& e);

    // Full scenario for the map. Time O(n + m + L log L) space O(n + m + L)
    static Json scenario(const ScenarioRepository::Entry& e);

    // Every available method {id, name}. Time O(k) space O(k)
    static Json methods();

    /* One /api/run response; data is the instance actually run (after the
       supply override). Time O(k (K + n)) space the same */
    static Json run(const std::string& scenarioName, const LoadedData& data, bool hasRoads,
                    const Overrides& overrides, const AllocationService::RunReport& report);

    // /api/experiments/grid response. Time O(cells) space O(cells)
    static Json grid(const ExperimentRunner::Grid& g, const AllocationService::GridReport& r);

    /* Reads an editor scenario. Every problem found is appended to problems
       ("sites[2]: urgency must be > 0"); the result is usable only when no
       problem was added. Never throws for bad content
       Time O((n + m + L) log(n + m + L)) with our MergeSort and BinarySearch;
       space O(n + m + L) */
    static EditedScenario parseScenario(const Json& body, std::vector<std::string>& problems);
};
