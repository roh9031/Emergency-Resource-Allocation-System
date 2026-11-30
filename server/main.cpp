// reliefroute-server: REST API (web/API.md) plus the web frontend
//   reliefroute-server [--port 8080] [--root <repository root>]
// Run from the repository root (the default --root is "."), then open
// http://localhost:8080/
#include <exception>
#include <iostream>
#include <string>

#include "ApiController.h"
#include "ApiServer.h"
#include "ScenarioRepository.h"

int main(int argc, char* argv[]) {
    int port = 8080;
    std::string root = ".";
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--port" && i + 1 < argc) {
            try {
                port = std::stoi(argv[++i]);
            } catch (const std::exception&) {
                std::cerr << "bad port: " << argv[i] << "\n";
                return 2;
            }
        } else if (arg == "--root" && i + 1 < argc) {
            root = argv[++i];
        } else {
            std::cerr << "usage: reliefroute-server [--port 8080] [--root <repository root>]\n";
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
    std::cout << "ReliefRoute server on http://localhost:" << port << "/ (Ctrl+C to stop)"
              << std::endl;
    // Only this computer can connect (no firewall prompt, nothing exposed on the network)
    if (!server.listen("127.0.0.1", port)) {
        std::cerr << "could not listen on port " << port << " (in use?)\n";
        return 1;
    }
    return 0;
}
