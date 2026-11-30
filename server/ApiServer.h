/* HTTP layer: adapts cpp-httplib to ApiController and serves web/ as static
 files. Every /api/... request is turned into an ApiController::Request, so
 no route logic lives here. Adds the CORS headers of web/API.md and answers
 the browser's OPTIONS preflight for the JSON POST */
#pragma once

#include <string>

#include "ApiController.h"

class ApiServer {
public:
    /* controller: handles every /api/ route (not owned, must outlive the server)
       webDir: folder served at / (index.html, app.js, ...); missing is allowed
       Time O(1) space O(1) */
    ApiServer(const ApiController& controller, std::string webDir);

    /* Blocks, serving requests until the process stops. Returns false if
       the address cannot be bound (e.g. the port is in use)
       Time: unbounded (server loop); space: one thread pool */
    bool listen(const std::string& host, int port);

private:
    const ApiController& controller_;
    std::string webDir_;
};
