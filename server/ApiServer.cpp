#include "ApiServer.h"

#include <utility>

#include <httplib.h>

namespace {

void addCors(httplib::Response& res) {
    res.set_header("Access-Control-Allow-Origin", "*");
    res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    res.set_header("Access-Control-Allow-Headers", "Content-Type");
}

}  // namespace

ApiServer::ApiServer(const ApiController& controller, std::string webDir)
    : controller_(controller), webDir_(std::move(webDir)) {}

bool ApiServer::listen(const std::string& host, int port) {
    httplib::Server server;
    // An edited Milton scenario is about 15 KB; 2 MB leaves plenty of room
    // and stops a huge body from filling memory on a public server
    server.set_payload_max_length(2 * 1024 * 1024);

    auto forward = [this](const httplib::Request& req, httplib::Response& res) {
        ApiController::Request request;
        request.method = req.method;
        request.path = req.path;
        for (const auto& kv : req.params) request.query.push_back({kv.first, kv.second});
        request.body = req.body;
        const ApiController::Response response = controller_.handle(request);
        res.status = response.status;
        res.set_content(response.body, "application/json");
        addCors(res);
    };
    server.Get(R"(/api/.*)", forward);
    server.Post(R"(/api/.*)", forward);
    server.Options(R"(/api/.*)", [](const httplib::Request&, httplib::Response& res) {
        res.status = 204;
        addCors(res);
    });

    server.set_mount_point("/", webDir_);
    return server.listen(host, port);
}
