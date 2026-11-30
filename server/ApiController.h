/* Every route of web/API.md as one pure function: request in, status and
 JSON body out. ApiServer only adapts cpp-httplib to this, so all the
 routing, parameter checks and error statuses are unit tested without
 opening a socket
 Statuses: 200 / 201 success, 400 bad parameter or body, 404 unknown
 scenario or route, 500 an allocation failed validation or threw */
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "ScenarioRepository.h"
#include "service/AllocationService.h"

class ApiController {
public:
    struct Request {
        std::string method;  // "GET" or "POST"
        std::string path;    // e.g. "/api/scenarios/milton"
        std::vector<std::pair<std::string, std::string>> query;  // decoded ?key=value pairs
        std::string body;    // POST body
    };

    struct Response {
        int status;
        std::string body;  // JSON text
    };

    /* repo: the scenarios to serve (not owned, must outlive the controller)
       sensitivityCsv: path of data/case_study/milton/sensitivity_results.csv
       Time O(1) space O(1) */
    ApiController(ScenarioRepository& repo, std::string sensitivityCsv);

    /* Routes the request; never throws (an unexpected exception becomes a 500)
       Time: the route's own cost (an allocation run is the methods' cost) */
    Response handle(const Request& request) const;

private:
    Response scenarioList() const;
    Response scenarioDetail(const std::string& name) const;
    Response roads(const std::string& name) const;
    Response run(const Request& request) const;
    Response sensitivity() const;
    Response grid(const Request& request) const;
    Response saveScenario(const Request& request) const;

    ScenarioRepository& repo_;
    std::string sensitivityCsv_;
    AllocationService service_;
};
