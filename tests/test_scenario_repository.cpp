// Unit tests for ScenarioRepository (server/ScenarioRepository.h)
// Loading from the repository root, unique names, custom-N naming
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>

#include "ScenarioRepository.h"
#include "test_harness.h"

#ifndef RELIEFROUTE_SOURCE_DIR
#define RELIEFROUTE_SOURCE_DIR "."
#endif

namespace {

ScenarioRepository::Entry entry(const std::string& name) {
    ScenarioRepository::Entry e;
    e.name = name;
    e.title = "T " + name;
    return e;
}

/* 1. The repository root has the 4 samples, Milton and 9 sensitivity
   variants; motivating has 2 sites; a missing root loads nothing */
void testLoadFromRoot() {
    ScenarioRepository repo;
    CHECK_EQ(repo.loadFromRoot(RELIEFROUTE_SOURCE_DIR), 14);
    CHECK_EQ(repo.all().size(), static_cast<std::size_t>(14));
    const auto m = repo.find("motivating");
    CHECK(m != nullptr);
    if (m) CHECK_EQ(m->data.sites.size(), static_cast<std::size_t>(2));
    const auto milton = repo.find("milton");
    CHECK(milton != nullptr);
    if (milton) CHECK_EQ(milton->data.sites.size(), static_cast<std::size_t>(51));
    CHECK(repo.find("milton_rho0.9_dl240") != nullptr);
    CHECK(repo.find("nope") == nullptr);
    CHECK_EQ(repo.all()[0]->name, std::string("basic"));  // order added

    ScenarioRepository empty;
    CHECK_EQ(empty.loadFromRoot(std::string(RELIEFROUTE_SOURCE_DIR) + "/no/such/dir"), 0);
}

// 2. Names are unique and non-empty
void testAddRejectsDuplicates() {
    ScenarioRepository repo;
    repo.add(entry("a"));
    CHECK_THROWS(repo.add(entry("a")), std::invalid_argument);
    CHECK_THROWS(repo.add(entry("")), std::invalid_argument);
    CHECK_EQ(repo.all().size(), static_cast<std::size_t>(1));
}

// 3. Custom scenarios are numbered custom-1, custom-2, skipping taken names
void testAddCustom() {
    ScenarioRepository repo;
    repo.add(entry("custom-1"));
    const std::string first = repo.addCustom("Mine", LoadedData{}, 0);
    const std::string second =
        repo.addCustom("", LoadedData{}, 90, std::make_shared<const RoadGraph>(1));
    CHECK_EQ(first, std::string("custom-2"));
    CHECK_EQ(second, std::string("custom-3"));
    const auto e = repo.find(second);
    CHECK(e != nullptr);
    if (e) {
        CHECK_EQ(e->title, std::string("custom-3"));  // empty title -> name
        CHECK(e->hasRoads);
        CHECK_EQ(e->deadline, 90);
    }
}

// 4. A public server caps saved scenarios at kMaxCustom
void testCustomCap() {
    ScenarioRepository repo;
    for (int i = 0; i < ScenarioRepository::kMaxCustom; ++i) {
        repo.addCustom("", LoadedData{}, 0);
    }
    CHECK_THROWS(repo.addCustom("one too many", LoadedData{}, 0), std::invalid_argument);
    CHECK_EQ(repo.all().size(), static_cast<std::size_t>(ScenarioRepository::kMaxCustom));
}

}  // namespace

void runScenarioRepositoryTests() {
    RUN_TEST(testLoadFromRoot);
    RUN_TEST(testAddRejectsDuplicates);
    RUN_TEST(testAddCustom);
    RUN_TEST(testCustomCap);
}
