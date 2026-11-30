# ReliefRoute

**When is greedy good enough?** A web-based emergency resource allocation system with a C++ engine that compares greedy, maximum-flow, lexicographic-flow, min-cost-flow, and max-min fair allocation under scarcity.

> Course project for `Fundamentals Of Computer Engineering`. Team: `Rohini Bidnurmath`, `Catalina Buitano`.

**Live demo:** <https://emergency-resource-allocation-system.onrender.com/> (free hosting: after 15 minutes without visitors it sleeps, so the first load can take about 30 s).

**Intended users:** emergency planners who must split a limited supply of relief kits from several depots across affected sites, and who want to know when a simple, explainable rule (most urgent site first) is close enough to the best possible allocation.

## Research question

For a capacitated single-commodity allocation model, under what combinations of supply scarcity, network reachability, and urgency distribution do transparent greedy policies achieve near-optimal urgency-weighted delivery, and when do they incur substantial losses relative to an exact network-flow benchmark?

The full proposal is in [`docs/proposal/`](docs/proposal/).

## Methods

| ID | Method | Role |
|----|--------|------|
| A1 | Urgency-first greedy | Heuristic being studied |
| A2 | Edmonds–Karp max flow | Maximum volume, arbitrary tie-breaking |
| A3 | Lexicographic flow | Max volume, then max urgency |
| A4 | Urgency-weighted min-cost flow | Exact optimum (main benchmark) |
| A5 | Max-min fair allocation | Equity benchmark |

Supporting algorithms (all written by us): merge sort, binary search, grid nearest-node search, BFS (Edmonds–Karp), Dijkstra, Bellman–Ford.

## Current status (iteration 4)

All five methods (A1–A5) run on the samples, on synthetic grids and on the Hurricane Milton case study, every result is checked by `AllocationValidator`, and a **web app** (C++ REST server + browser map) runs them on real Florida road travel times with supply and road-closure what-ifs and a scenario editor. The command-line menu from iteration 3 still works: **read three CSV files → validate them → allocate → print the result**, with bad input lines reported and skipped instead of crashing the program.

On the samples, A1 (urgency-first greedy, `LinkGreedyAllocator`, built on our own merge sort and binary search) and A2 (Edmonds–Karp maximum flow) already show the trade-off the project studies:

| Sample | A1 kits delivered | A2 kits delivered | A1 urgency-weighted | A2 urgency-weighted |
|--------|------------------:|------------------:|--------------------:|--------------------:|
| `basic/` | 18 | 18 | 172 | 172 |
| `motivating/` | 1 | 2 | 10 | 19 |
| `invalid/` | 17 | 17 | 113 | 107 |
| `large/` | 3982 | 3990 | 23894.1 | 20071.5 |

Urgency-weighted delivery is the sum of kits × site urgency. A2 delivers the most kits but ignores urgency, so on `large/` greedy delivers 8 fewer kits but about 19% more urgency-weighted value.

The samples give the allowed depot → site connections in a third file, `links.csv`; the Milton scenarios in the web app build them from road travel times instead. See [`data/README.md`](data/README.md).

## Build

Requirements: a C++17 compiler (GCC 9+ or Clang 10+) and CMake 3.16+. Nothing to install: the two libraries the server uses are single headers already in `third_party/` (see below). On Windows we use [MSYS2](https://www.msys2.org/) UCRT64 (`g++`, `cmake`, `ninja`); with MinGW the executables are linked statically, so they run from any terminal.

From the repository root:

```bash
cmake -S . -B build
cmake --build build
```

**Windows, Git Bash:** `cmake` and `g++` must be the MSYS2 ones. Put the compiler's folder first on `PATH`, once per terminal or in `~/.bashrc`:

```bash
export PATH="/c/msys64/ucrt64/bin:$PATH"
```

(Builds made before static linking was added could crash or exit with `0xc0000139` when Git's older `libstdc++-6.dll` was found first; rebuild to fix.)

## Web app (server + browser)

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
./build-release/reliefroute-server            # from the repository root; --port 8080 --root .
```

Then open <http://localhost:8080/>. The server loads the 4 samples, Milton and its 9 sensitivity variants (14 scenarios), serves `web/` at `/` and the REST API at `/api/...`; it listens on this computer only (127.0.0.1). Try it without the frontend:

```bash
curl "http://localhost:8080/api/run?scenario=motivating&methods=A1,A4"
curl "http://localhost:8080/api/run?scenario=milton&methods=A1,A4,A5&supply=1:0"   # what-if: depot 1 empty
```

In the browser: pick a scenario, run methods and see the shipments on the map (sites shaded by fill rate), compare A1–A5 on the Compare tab, change depot supplies or the deadline, show the roads and click one to close it, edit sites and depots and save a new scenario, and explore the Milton sensitivity table and a synthetic grid heat map on the Experiments tab (`web/README.md`).

### Deploy (free, Docker)

The `Dockerfile` builds the server, runs the unit tests (a failing test stops the build) and packs the server with `web/` and the scenario data:

```bash
docker build -t reliefroute .
docker run -p 8080:8080 reliefroute     # then open http://localhost:8080/
```

On [Render](https://render.com) (free tier): New → Web Service → connect the GitHub repository → it detects the `Dockerfile` → Instance type Free → Create. Render sets `PORT`, which the server reads, and the container listens on `0.0.0.0` (`--host`). A free service sleeps after 15 minutes without traffic, so the first request after that takes about 30 s. Saved editor scenarios are capped at 100 and disappear on restart.

Every route, parameter and JSON response is documented in [`web/API.md`](web/API.md). Layers: `ApiServer` (cpp-httplib, static files, CORS) → `ApiController` (routes and checks, unit tested without a socket) → `AllocationService` (the one entry point that runs, times, validates and measures methods) → the allocators. `ScenarioRepository` holds the scenarios (thread-safe); `JsonMapper` converts to and from JSON.

## Run

Run from the repository root, so the default sample folder is found.

**Interactive menu:**

```bash
./build/reliefroute-cli
```

| Option | What it does |
|--------|--------------|
| 1. Load a sample folder | asks for a folder; Enter loads `data/sample/basic` |
| 2. Show load problems | every skipped line as `<file>:<line>: <message>` |
| 3. Run allocation | asks for a method: 1. A1 greedy, 2. A2 max flow, 3. A3 lexicographic flow, 4. A4 min-cost flow, 5. A5 max-min fair (each prints the shipment table and per-site fill rates), or 6. Compare all (kits delivered, urgency-weighted value and runtime per method) |
| 4. Exit | |

Bad input (letters, decimals, numbers out of range) is asked again, both in the menu and at the method prompt. A missing folder prints an error and the menu continues.

**One shot:** load a folder, list its problems, run every menu method, print each table and the comparison, exit:

```bash
./build/reliefroute-cli data/sample/motivating
```

Example output (shortened):

```
Allocation (A1)
Depot        ->  Site          Units
------------------------------------
Depot A (1)  ->  Site X (1)        1
...
Allocation (A2)
Depot        ->  Site          Units
------------------------------------
Depot A (1)  ->  Site Y (2)        1
Depot B (2)  ->  Site X (1)        1
...
Comparison
Method                                            Kits   Weighted value   Runtime (ms)
--------------------------------------------------------------------------------------
A1 greedy (urgency first)                            1            10.00          0.015
A2 max flow                                          2            19.00          0.023
A3 lexicographic flow (max kits, then urgency)       2            19.00          0.203
A4 min-cost flow (max urgency value)                 2            19.00          0.014
A5 max-min fair (equal fill first, then A4)          2            19.00          0.056
```

Greedy serves the most urgent site X first from depot A, so Y (reachable only from A) gets nothing and only 1 kit is delivered. Max flow finds the allocation that delivers both. Runtimes vary from run to run.

## Sample data

Four scenarios in [`data/sample/`](data/sample/), each with `sites.csv`, `depots.csv` and `links.csv`:

| Folder | What it tests | Expected max flow |
|--------|---------------|-------------------|
| `basic/` | normal case: 2 depots compete for 3 sites | 18 |
| `motivating/` | the case greedy gets wrong | 2 (exactly A→Y, B→X) |
| `invalid/` | 7 deliberate bad lines mixed with valid ones | 17 (from the valid lines) |
| `large/` | 200 sites, 20 depots, 400 links | 3990 (= total supply) |

[`data/sample/README.md`](data/sample/README.md) explains how each expected value was derived and lists every bad line in `invalid/`. `large/` is generated by `python scripts/make_sample_large.py` (fixed seed, standard library only); the generated files are committed, so Python is not needed to build or test.

## Experiments

`reliefroute-experiments` runs every available method (A1 to A5) with no prompts, checks every result with `AllocationValidator`, and writes one CSV row per (instance, method). Build it in Release mode for timing:

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
# synthetic grid: sizes {50, 200} x scarcity {0.3..1.1} x reach {0.1..1} x critical share {0.1..0.5}, 30 seeds
./build-release/reliefroute-experiments experiments/results/grid.csv 30
# runtime vs size: 50 to 1000 sites, 5 instances each, every method timed over 10 repeated runs (mean)
./build-release/reliefroute-experiments --timing experiments/results/timing.csv 10
# any scenario folders, e.g. the real-data case study
./build-release/reliefroute-experiments --folders out.csv data/case_study/milton
```

Columns: `scenario, method, seed, sites, depots, scarcity, reach, critical_share, demand, supply, delivered, weighted, gap, coverage, min_fill, sites_with_nothing, runtime_ms, valid`. `weighted` = Σ kits × site urgency; `gap` = (best weighted among the methods run on that instance − weighted) / best; with A4 in the run the best is the exact optimum, so `gap` is the optimality gap (A4's own gap is 0, up to about 1e-7 from rounding urgencies to integer costs); `min_fill` = smallest delivered/demand over sites that have at least one link.

### Figures

`python scripts/plot_results.py` (needs `pandas` and `matplotlib`) draws these from the grid CSV (30 seeds, Release), the Milton results and one `/api/experiments/grid` call for the runtimes (the commands are in the script's docstring):

![A1 gap heat map](docs/figures/gap_heatmap.png)

- **Greedy fails when sites have few depots.** A1's mean gap to the optimum is 1.5–3.7% when each site reaches 10% of the depots and at most 0.8% from 25% reach up; with every depot in reach it is 0. Scarcity matters much less than reach. A single instance can be far worse than the mean (the motivating sample loses 47%).

![Milton sensitivity](docs/figures/milton_sensitivity.png)

![Runtime vs size](docs/figures/runtime.png)

- **Runtime:** at 500 sites A1 takes 1.6 ms, A2–A4 about 15 ms and A5 about 70 ms per instance (its binary search runs a max flow per step). All grow polynomially; nothing here is slow enough to matter for a county-level plan.

## Case study: Hurricane Milton (FEMA DR-4834)

Real public data for Florida's 51 Milton counties, built by `scripts/build_case_study.py` into [`data/case_study/milton/`](data/case_study/milton/) (45 hospitals as depots, 21,881 kits of demand). **Assumptions** (full list and logged counts in [`data/SOURCES.md`](data/SOURCES.md) section 7):

- demand = 1 kit per 1,000 residents (Census 2025); urgency = 1 + 9 × SVI percentile (1-10), median if missing;
- depots = the largest open general acute care hospital with a known bed count in each county (psychiatric, rehabilitation, long-term care, military, children's and other types excluded); supply = ρ × total demand, split by beds;
- travel time in `links.csv` (and the table below) = straight-line distance ÷ 50 km/h; a link exists if it is ≤ the deadline;
- travel time in the web app = Dijkstra on the OpenStreetMap major roads (`roads.gr`, 55,156 nodes, 94,476 arcs, `data/SOURCES.md` section 5) + a 30 km/h access leg from each county centre or hospital to its nearest road node.

Default scenario ρ = 0.5, deadline 120 min. Sensitivity set: ρ ∈ {0.3, 0.5, 0.9} × deadline ∈ {60, 120, 240} min; results in `data/case_study/milton/sensitivity_results.csv` (all 45 allocations valid). A4 is the exact optimum (bold); A3 gives the same allocation as A4 on every scenario (see below), so it is not listed:

| ρ | Deadline | Weighted A1 / A2 / **A4** / A5 | A1 gap to optimum | Min fill A1 / A2 / A4 / A5 | Counties with nothing A1 / A2 / A4 / A5 |
|---|----------|--------------------------------|-------------------|----------------------------|-----------------------------------------|
| 0.3 | 60 | 51,098 / 46,724 / **51,108** / 49,612 | 0.02% | 0 / 0 / 0 / 0.07 | 18 / 15 / 17 / 3 |
| 0.3 | 120 | 55,049 / 46,820 / **55,310** / 50,965 | 0.5% | 0 / 0 / 0 / 0.14 | 24 / 22 / 28 / 0 |
| 0.3 | 240 | 56,438 / 47,871 / **56,515** / 49,300 | 0.1% | 0 / 0 / 0 / 0.22 | 29 / 26 / 30 / 0 |
| 0.5 | 60 | 80,812 / 77,216 / **81,397** / 79,423 | 0.7% | 0 / 0 / 0 / 0.19 | 12 / 11 / 12 / 3 |
| 0.5 | 120 | 88,942 / 80,239 / **90,125** / 84,421 | 1.3% | 0 / 0 / 0 / 0.29 | 19 / 15 / 21 / 0 |
| 0.5 | 240 | 92,166 / 80,266 / **92,773** / 82,181 | 0.7% | 0 / 0 / 0 / 0.44 | 20 / 15 / 24 / 0 |
| 0.9 | 60 | 117,269 / 130,605 / **130,986** / 127,397 | **10.5%** | 0 / 0 / 0.11 / 0.37 | 8 / 4 / 3 / 3 |
| 0.9 | 120 | 142,167 / 144,181 / **145,690** / 141,219 | 2.4% | 0 / 0.44 / 0 / 0.63 | 5 / 0 / 1 / 0 |
| 0.9 | 240 | 153,136 / 146,910 / **155,619** / 147,919 | 1.6% | 0 / 0 / 0 / 0.86 | 6 / 1 / 8 / 0 |

- **Greedy is near-optimal when stock is scarce**: within 1.3% of the optimum for ρ ≤ 0.5. With ample stock and a short deadline it loses 10.5% (2,216 fewer kits than the optimum), because it fills urgent counties from depots that other counties needed.
- **Max flow (A2) is never the right target**: it delivers as many kits as A4 but up to 15% less urgency-weighted value.
- **The optimum is not fair**: A4 leaves up to 30 reachable counties with nothing. A5 leaves none, at a 2–13% cost in weighted value.
- **A3 = A4 here**: with no travel-time cost on links, every augmenting path in A4 lowers the cost, so the urgency optimum is always also a maximum flow.
- A5's guarantee is phase 1: every reachable county gets ⌊λ·demand⌋. Rounding down makes small counties' fill slightly below λ, and the leftover (A4) goes to urgent counties, so the min fill reported for A5 is the phase 1 floor unless the leftover happens to top it up.
- With a 60-minute deadline, 3 counties have no hospital in range, so every method leaves them empty.

**With road travel times** (server, `GET /api/run?scenario=milton`): at 120 min the roads give 714 links instead of 405, since major roads are faster than 50 km/h. Weighted A1 / A2 / **A4** / A5 = 90,542 / 79,829 / **91,043** / 82,247; A1 (nearest depot first) is 0.55% from the optimum; counties with nothing 23 / 15 / 23 / 0. Trying depots in id order instead gave A1 90,681 (0.4%): nearest-first lets a county use up its nearest hospital even when another county had no other one in range. A 45-minute deadline leaves 99 links and 9 counties out of reach. Closing 200 roads and rebuilding every link (45 Dijkstra runs) takes 0.26 s.

## Tests

```bash
ctest --test-dir build --output-on-failure
```

One test executable (`unit-tests`) runs every test file in [`tests/`](tests/) with a small assert-style harness (`tests/test_harness.h`, no external framework). Each test file covers one class, with normal, boundary, invalid, empty and large cases. The allocator tests check the expected values above, both from hand-built data and through the real loader.

## Progress

| Feature | Status | Evidence or remaining work |
|---------|--------|----------------------------|
| Sample input files | Complete | `data/sample/`: four scenarios with derived expected results |
| Load input data | Complete | `CsvReader`, `SampleLoader`: checks field count, numbers, negatives, duplicate IDs, unknown links; reports `<file>:<line>` |
| Domain classes | Complete | `Site`, `Depot`, `Params` with validated constructors |
| Residual flow network + Edmonds–Karp | Complete | `FlowNetwork::maxFlow`, 21 unit tests |
| A2 allocation (core operation) | Complete | `LinkMaxFlowAllocator`: 18 / 2 / 17 / 3990 on the four samples |
| Results and timing | Complete | `AllocationResult`, `Timer` |
| Command-line menu | Complete | `cli/`: menu with A1–A5 and a compare-all option, one-shot mode, table and fill-rate summary |
| Binary search | Complete | `BinarySearch` template, used by the greedy allocator |
| Merge sort | Complete | `MergeSort` template (stable) and `UrgencyOrder`, 7 unit tests |
| A1 greedy (second approach) | Complete | `LinkGreedyAllocator`: each site's depots nearest first by travel time (lowest id on ties, so id order on `links.csv`); unit tests, in the menu |
| Road network and Dijkstra travel times | Complete | `scripts/build_road_network.py` (OSMnx → DIMACS, 55,156 nodes); `RoadGraph`, `DimacsGraphReader`; `Dijkstra` with our own `MinHeap` (checked against Bellman–Ford); `SpatialGrid` nearest node (checked against a full scan); `RoadLinkBuilder`: links when travel time ≤ deadline, road closures |
| A5 max-min fair | Complete | `MaxMinFairAllocator`: exact binary search over fill rates k/dⱼ with max flow as the check, leftover by A4; 9 unit tests |
| A3, A4 (min-cost flow, Bellman–Ford) | Complete | `LinkMinCostFlowAllocator` (A4, exact urgency optimum), `LinkLexicographicFlowAllocator` (A3); 13 unit tests incl. a brute-force oracle on 300 instances |
| Allocation validator, brute-force checker | Complete | `AllocationValidator` checks every result; `BruteForceSolver` matches A2 on 300 random tiny instances |
| Allocator factory | Complete | `AllocatorFactory`: every method created by id |
| Comparison experiments | Complete (A1–A5) | `InstanceGenerator`, `ExperimentRunner`, `reliefroute-experiments` (synthetic grid and folders); figures by `scripts/plot_results.py` in `docs/figures/` |
| Real-data case study | Complete | Hurricane Milton DR-4834, 51 counties, 9-scenario sensitivity set (straight-line travel times); road travel times in the web app |
| Allocation service | Complete | `AllocationService`: one entry point that runs, times, validates and measures methods; supply what-if; grid averages; 6 unit tests |
| REST server | Complete | `reliefroute-server`: every route of `web/API.md` incl. the road layer, road closures, deadline and road-based editor links; `ApiController`, `JsonMapper`, `ScenarioRepository`, `ApiServer`; 15 unit tests without a socket |
| Web frontend | Complete | `web/` (`index.html`, `app.js`, `style.css`): map and run panel, supply and deadline what-ifs, road layer with click-to-close, comparison dashboard, scenario editor, experiments page |
| Deployment | Ready | `Dockerfile` (builds, runs the tests, serves on `$PORT`); free hosting on Render, see "Deploy" above |

## Known limitations

- **The sensitivity table uses straight-line links.** `links.csv` and `sensitivity_results.csv` come from straight-line distance at 50 km/h; only the web app uses road travel times. Sample scenarios have hand-made links and no roads.
- **Major roads only.** Minor roads are left out to keep the graph small, so each point reaches the network by a straight 30 km/h access leg. Florida's divided highways are two one-way carriageways in OpenStreetMap, so closing one means closing both.
- **A3 and A4 coincide on link-only data.** Links carry no cost, so the urgency optimum is always a maximum flow; A3 would differ from A4 only with a cost on links (such as travel time).
- **A5 never moves a fair shipment.** Its leftover phase (A4) works on what phase 1 leaves, so A5 can deliver fewer kits than A2 or A4 (e.g. 17,151 vs 17,712 on Milton ρ = 0.9, 60 min).
- **A1's nearest-first order is not always better.** With road times A1 tries each county's nearest hospital first; on Milton that is 0.15 points further from the optimum than id order, because a county can use up a hospital another county had no alternative to. On `links.csv` all times are 0, so A1 falls back to id order.
- **A2 looks up sites and depots by linear scan**, which is O(n) per link. That is fine for these sizes. A1 already uses sort once + binary search, and A2 will share that in iteration 4.
- **Edited scenarios live in memory.** `POST /api/scenarios` keeps them until the server restarts; nothing is written to disk.

## Repository layout

| Folder | What goes there | Owner |
|--------|-----------------|-------|
| `core/` | All algorithms and data types (pure C++, no I/O in algorithms) | both (per class in `core/README.md`) |
| `server/` | C++ REST API over the core | Rohini |
| `cli/` | C++ menu (`reliefroute-cli`) and batch experiments (`reliefroute-experiments`) | Catalina (menu), Rohini (batch) |
| `web/` | Browser frontend (display only, no algorithms) | Catalina |
| `tests/` | Unit tests, one file per class, plus the API tests | both |
| `data/` | Samples, the Milton case study and its road network (raw downloads are not committed) | Rohini |
| `scripts/` | Data preparation, road network download, figures (Python) | Rohini |
| `experiments/` | Experiment design and raw results | Rohini |
| `docs/` | Proposal and report figures | both |
| `third_party/` | Header-only libraries (httplib, json) | Rohini |
| `references/` | Citations of the papers we used (not the PDFs) | both |

Every folder has its own README.

**Third-party code** (unchanged, each with its license file next to it): [cpp-httplib](https://github.com/yhirose/cpp-httplib) v0.18.3 (`third_party/httplib/`, MIT) for HTTP, and [nlohmann/json](https://github.com/nlohmann/json) v3.11.3 (`third_party/nlohmann/`, MIT) for JSON. Neither contains any of the graded algorithms.

## Contributing

Read [`CONTRIBUTING.md`](CONTRIBUTING.md).
