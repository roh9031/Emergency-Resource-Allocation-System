// reliefroute-server: REST API (web/API.md) plus the web frontend
//   reliefroute-server [--port 8080] [--root <repository root>] [--host 127.0.0.1]
// Run from the repository root (the default --root is "."), then open
// http://localhost:8080/
// The default host 127.0.0.1 accepts connections from this computer only.
// For a deployment (Dockerfile) pass --host 0.0.0.0; if the PORT environment
// variable is set (as hosting platforms do), it is the default port.
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

#include "ApiController.h"
#include "ApiServer.h"
#include "ScenarioRepository.h"

namespace {

bool parsePort(const std::string& text, int& port) {
    try {
        std::size_t used = 0;
        port = std::stoi(text, &used);
        return used == text.size() && port >= 1 && port <= 65535;
    } catch (const std::exception&) {
        return false;
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    int port = 8080;
    if (const char* env = std::getenv("PORT")) {
        if (!parsePort(env, port)) {
            std::cerr << "bad PORT environment variable: " << env << "\n";
            return 2;
        }
    }
    std::string root = ".";
    std::string host = "127.0.0.1";
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--port" && i + 1 < argc) {
            if (!parsePort(argv[++i], port)) {
                std::cerr << "bad port: " << argv[i] << "\n";
                return 2;
            }
        } else if (arg == "--root" && i + 1 < argc) {
            root = argv[++i];
        } else if (arg == "--host" && i + 1 < argc) {
            host = argv[++i];
        } else {
            std::cerr << "usage: reliefroute-server [--port 8080] [--root <repository root>]"
                         " [--host 127.0.0.1]\n";
            return 2;
        }
    }

    ScenarioRepository repo;
    try {
        const int loaded = repo.loadFromRoot(root);
        std::cout << "Loaded " << loaded << " scenarios from " << root << std::endl;
        if (loaded == 0) {
            std::cerr << "no scenarios found: run from the repository root or pass --root\n";
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "could not load scenarios: " << e.what() << "\n";
        return 1;
    }

    const ApiController controller(repo,
                                   root + "/data/case_study/milton/sensitivity_results.csv");
    ApiServer server(controller, root + "/web");
    std::cout << "ReliefRoute server on http://" << (host == "127.0.0.1" ? "localhost" : host)
              << ":" << port << "/ (Ctrl+C to stop)" << std::endl;
    if (!server.listen(host, port)) {
        std::cerr << "could not listen on " << host << ":" << port << " (in use?)\n";
        return 1;
    }
    return 0;
}
