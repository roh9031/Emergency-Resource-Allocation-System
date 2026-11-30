#include "ScenarioRepository.h"

#include <fstream>
#include <stdexcept>
#include <utility>

namespace {

// A folder counts as a scenario if its sites.csv can be opened
bool hasScenario(const std::string& folder) {
    std::ifstream probe(folder + "/sites.csv");
    return probe.good();
}

}  // namespace

// Time and space as documented in the header
int ScenarioRepository::loadFromRoot(const std::string& root) {
    struct Known {
        std::string name;
        std::string folder;
        std::string title;
    };
    std::vector<Known> known = {
        {"basic", "data/sample/basic", "Sample: basic"},
        {"motivating", "data/sample/motivating", "Sample: motivating (greedy fails)"},
        {"invalid", "data/sample/invalid", "Sample: invalid lines"},
        {"large", "data/sample/large", "Sample: large (200 sites)"},
        {"milton", "data/case_study/milton", "Hurricane Milton DR-4834 (rho 0.5, 120 min)"},
    };
    for (const char* rho : {"0.3", "0.5", "0.9"}) {
        for (const char* dl : {"60", "120", "240"}) {
            const std::string tag = std::string("rho") + rho + "_dl" + dl;
            known.push_back({"milton_" + tag, "data/case_study/milton/sensitivity/" + tag,
                             std::string("Milton: rho ") + rho + ", " + dl + " min"});
        }
    }

    int loaded = 0;
    for (const Known& k : known) {
        const std::string folder = root + "/" + k.folder;
        if (!hasScenario(folder)) continue;
        Entry e;
        e.name = k.name;
        e.title = k.title;
        e.data = SampleLoader().load(folder);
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
                                          bool hasRoads, int deadline) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string name;
    do {
        name = "custom-" + std::to_string(nextCustom_++);
    } while (containsLocked(name));
    Entry e;
    e.name = name;
    e.title = title.empty() ? name : title;
    e.data = std::move(data);
    e.hasRoads = hasRoads;
    e.deadline = deadline;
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
