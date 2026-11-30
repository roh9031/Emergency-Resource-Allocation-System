#include "ScenarioRepository.h"

#include <fstream>
#include <stdexcept>
#include <utility>

#include "io/DimacsGraphReader.h"

namespace {

bool canOpen(const std::string& path) {
    std::ifstream probe(path);
    return probe.good();
}

// A folder counts as a scenario if its sites.csv can be opened
bool hasScenario(const std::string& folder) { return canOpen(folder + "/sites.csv"); }

constexpr int kMiltonDeadline = 120;  // minutes, as in scripts/build_case_study.py

}  // namespace

// Time and space as documented in the header
int ScenarioRepository::loadFromRoot(const std::string& root) {
    struct Known {
        std::string name;
        std::string folder;
        std::string title;
        int deadline;  // > 0: a Milton scenario, which uses the roads if present
    };
    std::vector<Known> known = {
        {"basic", "data/sample/basic", "Sample: basic", 0},
        {"motivating", "data/sample/motivating", "Sample: motivating (greedy fails)", 0},
        {"invalid", "data/sample/invalid", "Sample: invalid lines", 0},
        {"large", "data/sample/large", "Sample: large (200 sites)", 0},
        {"milton", "data/case_study/milton", "Hurricane Milton DR-4834 (rho 0.5, 120 min)",
         kMiltonDeadline},
    };
    for (const char* rho : {"0.3", "0.5", "0.9"}) {
        for (const char* dl : {"60", "120", "240"}) {
            const std::string tag = std::string("rho") + rho + "_dl" + dl;
            known.push_back({"milton_" + tag, "data/case_study/milton/sensitivity/" + tag,
                             std::string("Milton: rho ") + rho + ", " + dl + " min",
                             std::stoi(dl)});
        }
    }

    // One road graph shared by every Milton scenario, read once
    std::shared_ptr<const RoadGraph> roads;
    const std::string gr = root + "/data/case_study/milton/roads.gr";
    const std::string co = root + "/data/case_study/milton/roads.co";
    if (canOpen(gr) && canOpen(co)) {
        roads = std::make_shared<const RoadGraph>(DimacsGraphReader().read(gr, co));
    }

    // The Milton variants differ only in supply, so one builder (one round
    // of Dijkstra runs) serves them all; a variant with other ids gets its own
    std::shared_ptr<const RoadLinkBuilder> builder;

    int loaded = 0;
    for (const Known& k : known) {
        const std::string folder = root + "/" + k.folder;
        if (!hasScenario(folder)) continue;
        Entry e;
        e.name = k.name;
        e.title = k.title;
        e.data = SampleLoader().load(folder);
        if (roads && k.deadline > 0) {
            // snap the sites and depots, then road links replace links.csv
            bool reused = false;
            if (builder) {
                try {
                    builder->applyNodes(e.data);
                    reused = true;
                } catch (const std::invalid_argument&) {
                }
            }
            // new, not make_shared: see ApiController::saveScenario (GCC warning)
            if (!reused) builder.reset(new RoadLinkBuilder(*roads, e.data));
            e.data.links = builder->build(k.deadline);
            e.hasRoads = true;
            e.deadline = k.deadline;
            e.roads = roads;
            e.linkBuilder = builder;
        }
        add(std::move(e));
        ++loaded;
    }
    return loaded;
}

// Time and space as documented in the header
void ScenarioRepository::add(Entry entry) {
    if (entry.name.empty()) {
        throw std::invalid_argument("ScenarioRepository: empty scenario name");
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (containsLocked(entry.name)) {
        throw std::invalid_argument("ScenarioRepository: scenario '" + entry.name +
                                    "' already exists");
    }
    entries_.push_back(std::make_shared<const Entry>(std::move(entry)));
}

// Time and space as documented in the header
std::string ScenarioRepository::addCustom(const std::string& title, LoadedData data,
                                          int deadline, std::shared_ptr<const RoadGraph> roads,
                                          std::shared_ptr<const RoadLinkBuilder> linkBuilder) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (customCount_ >= kMaxCustom) {
        throw std::invalid_argument("at most " + std::to_string(kMaxCustom) +
                                    " saved scenarios; they are cleared when the server restarts");
    }
    ++customCount_;
    std::string name;
    do {
        name = "custom-" + std::to_string(nextCustom_++);
    } while (containsLocked(name));
    Entry e;
    e.name = name;
    e.title = title.empty() ? name : title;
    e.data = std::move(data);
    e.hasRoads = roads != nullptr;
    e.deadline = deadline;
    e.roads = std::move(roads);
    e.linkBuilder = std::move(linkBuilder);
    entries_.push_back(std::make_shared<const Entry>(std::move(e)));
    return name;
}

// Time and space as documented in the header
std::shared_ptr<const ScenarioRepository::Entry> ScenarioRepository::find(
    const std::string& name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& e : entries_) {
        if (e->name == name) return e;
    }
    return nullptr;
}

// Time and space as documented in the header
std::vector<std::shared_ptr<const ScenarioRepository::Entry>> ScenarioRepository::all() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_;
}

// Time and space as documented in the header
bool ScenarioRepository::containsLocked(const std::string& name) const {
    for (const auto& e : entries_) {
        if (e->name == name) return true;
    }
    return false;
}
