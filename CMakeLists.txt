cmake_minimum_required(VERSION 3.16)
project(ReliefRoute CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)
# MinGW: put the C++ runtime inside each .exe, so it runs from any terminal
# (otherwise Windows may load an incompatible libstdc++ DLL from PATH and crash)
if(MINGW)
    add_link_options(-static)
endif()

# core library: uncomment each .cpp as it is created. Header-only classes
# (BinarySearch, MergeSort, AllocationStrategy, CostScale) need no entry
add_library(core STATIC
    # domain: problem data with validated invariants
    core/domain/Site.cpp
    core/domain/Depot.cpp
    core/domain/Params.cpp
    core/domain/RoadGraph.cpp
    # core/domain/Scenario.cpp
    core/domain/SpatialGrid.cpp
    core/domain/Allocation.cpp

    # algorithms: all graded algorithms
    core/algorithms/FlowNetwork.cpp
    core/algorithms/LinkMaxFlowAllocator.cpp
    core/algorithms/LinkGreedyAllocator.cpp
    core/algorithms/LinkMinCostFlowAllocator.cpp
    core/algorithms/LinkLexicographicFlowAllocator.cpp
    core/algorithms/MinHeap.cpp
    core/algorithms/Dijkstra.cpp
    core/algorithms/RoadLinkBuilder.cpp
    # core/algorithms/GreedyAllocator.cpp
    # core/algorithms/FlowBasedAllocator.cpp
    # core/algorithms/EdmondsKarpAllocator.cpp
    # core/algorithms/MinCostFlowAllocator.cpp
    # core/algorithms/LexicographicFlowAllocator.cpp
    core/algorithms/MaxMinFairAllocator.cpp
    core/algorithms/AllocatorFactory.cpp

    # evaluation: checking, measuring, experiments
    core/evaluation/AllocationValidator.cpp
    # core/evaluation/MetricsCalculator.cpp
    core/evaluation/BruteForceSolver.cpp
    core/evaluation/InstanceGenerator.cpp
    core/evaluation/ExperimentRunner.cpp
    core/evaluation/Timer.cpp

    # io: files in and out, with validation
    core/io/CsvReader.cpp
    core/io/SampleLoader.cpp
    core/io/DimacsGraphReader.cpp
    # core/io/ScenarioLoader.cpp
    # core/io/ResultWriter.cpp

    # service: single entry point for the CLI, the server and the tests
    core/service/AllocationService.cpp
)
target_include_directories(core PUBLIC core)

# Command-line interface 
# UI code shared by the executable and the CLI tests
add_library(cliui STATIC
    cli/InputReader.cpp
    cli/TablePrinter.cpp
    cli/MenuApp.cpp
)
target_include_directories(cliui PUBLIC cli)
target_link_libraries(cliui PUBLIC core)

add_executable(reliefroute-cli cli/main.cpp)
target_link_libraries(reliefroute-cli PRIVATE cliui)

# Batch experiments: every method over the parameter grid, results as CSV
add_library(batch STATIC cli/BatchRunner.cpp)
target_include_directories(batch PUBLIC cli)
target_link_libraries(batch PUBLIC core)
add_executable(reliefroute-experiments cli/experiments_main.cpp)
target_link_libraries(reliefroute-experiments PRIVATE batch)

# REST server (web/API.md): routes and JSON in a library so the tests can
# call them without a socket; third_party headers are SYSTEM so their
# warnings do not drown ours
add_library(api STATIC
    server/ScenarioRepository.cpp
    server/JsonMapper.cpp
    server/ApiController.cpp
)
target_include_directories(api PUBLIC server)
target_include_directories(api SYSTEM PUBLIC third_party)
target_link_libraries(api PUBLIC core)

find_package(Threads REQUIRED)
add_executable(reliefroute-server server/main.cpp server/ApiServer.cpp)
target_include_directories(reliefroute-server SYSTEM PRIVATE third_party/httplib)
target_link_libraries(reliefroute-server PRIVATE api Threads::Threads)
if(WIN32)
    # cpp-httplib needs Windows 10 APIs and Winsock
    target_compile_definitions(reliefroute-server PRIVATE _WIN32_WINNT=0x0A00)
    target_link_libraries(reliefroute-server PRIVATE ws2_32)
endif()

# Tests 
enable_testing()
add_executable(unit-tests
    tests/test_main.cpp
    tests/test_flow_network.cpp
    tests/test_binary_search.cpp
    tests/test_allocation_result.cpp
    tests/test_allocation_strategy.cpp
    tests/test_site.cpp
    tests/test_depot.cpp
    tests/test_params.cpp
    tests/test_csv_reader.cpp
    tests/test_sample_loader.cpp
    tests/test_timer.cpp
    tests/test_link_max_flow.cpp
    tests/test_cli.cpp
    tests/test_merge_sort.cpp
    tests/test_link_greedy.cpp
    tests/test_allocation_validator.cpp
    tests/test_brute_force_solver.cpp
    tests/test_max_min_fair.cpp
    tests/test_allocator_factory.cpp
    tests/test_instance_generator.cpp
    tests/test_experiment_runner.cpp
    tests/test_batch_runner.cpp
    tests/test_min_cost_flow.cpp
    tests/test_allocation_service.cpp
    tests/test_scenario_repository.cpp
    tests/test_json_mapper.cpp
    tests/test_api_controller.cpp
    tests/test_road_graph.cpp
    tests/test_dimacs_graph_reader.cpp
    tests/test_min_heap.cpp
    tests/test_dijkstra.cpp
    tests/test_spatial_grid.cpp
    tests/test_road_link_builder.cpp
)
target_link_libraries(unit-tests PRIVATE core cliui batch api)
# Lets loader tests find data/sample/ no matter where ctest runs from
target_compile_definitions(unit-tests PRIVATE RELIEFROUTE_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME unit-tests COMMAND unit-tests)
# An infinite loop in a flow algorithm fails the test instead of hanging ctest
set_tests_properties(unit-tests PROPERTIES TIMEOUT 30)
