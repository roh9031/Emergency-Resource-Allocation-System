/* Thread-safe store of the scenarios the server offers (Repository pattern)
 At start-up it loads the sample folders and the Milton case study from the
 repository root; the editor adds "custom-N" scenarios at run time (kept in
 memory only). Milton and its variants share one road network
 (roads.gr / roads.co, if present): their links are then built from road
 travel time <= their deadline instead of links.csv. Entries are immutable
 once stored and handed out as
 shared_ptr<const Entry>, so a request keeps using its scenario even if
 another request adds one meanwhile. Names are unique */
#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "algorithms/RoadLinkBuilder.h"
#include "domain/RoadGraph.h"
#include "io/SampleLoader.h"

class ScenarioRepository {
public:
    // Saved scenarios live in memory, so a public server caps them
    static constexpr int kMaxCustom = 100;

    struct Entry {
        std::string name;    // used in URLs: "basic", "milton", "custom-1", ...
        std::string title;   // shown in the scenario picker
        LoadedData data;
        bool hasRoads = false;
        int deadline = 0;    // default deadline in minutes, 0 = none (no roads)
        // Set together with hasRoads: the shared road network and the
        // snapped sites/depots, so a request can rebuild the links
        std::shared_ptr<const RoadGraph> roads;
        std::shared_ptr<const RoadLinkBuilder> linkBuilder;
    };

    /* Loads every known folder under root that exists (samples, Milton and
       its 9 sensitivity variants); a missing folder is skipped, a folder that
       cannot be read throws std::runtime_error. If
       data/case_study/milton/roads.gr and roads.co exist, the Milton
       scenarios get road-based links (a bad road file throws). Returns how
       many were loaded
       Time: the loader's cost per folder, plus for roads one DIMACS read and
       one RoadLinkBuilder::build per Milton scenario; space: the loaded data */
    int loadFromRoot(const std::string& root);

    /* Stores a new entry. Throws std::invalid_argument if the name is empty
       or already used
       Time O(s) for the name check, s = scenarios stored; space O(1) extra */
    void add(Entry entry);

    /* Stores an edited scenario under the next free "custom-N" name and
       returns that name; roads and linkBuilder are null for a links-only
       scenario (hasRoads = roads != nullptr). Throws std::invalid_argument
       once kMaxCustom scenarios were saved. Time O(s) space O(1) extra */
    std::string addCustom(const std::string& title, LoadedData data, int deadline,
                          std::shared_ptr<const RoadGraph> roads = nullptr,
                          std::shared_ptr<const RoadLinkBuilder> linkBuilder = nullptr);

    // The entry called name, or nullptr. Time O(s) space O(1)
    std::shared_ptr<const Entry> find(const std::string& name) const;

    // Every entry in the order added. Time O(s) space O(s)
    std::vector<std::shared_ptr<const Entry>> all() const;

private:
    // Caller holds mutex_. Time O(s) space O(1)
    bool containsLocked(const std::string& name) const;

    mutable std::mutex mutex_;
    std::vector<std::shared_ptr<const Entry>> entries_;
    int nextCustom_ = 1;
    int customCount_ = 0;
};
