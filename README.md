# ReliefRoute

**When is greedy good enough?** A web-based emergency resource allocation system with a C++ engine that compares greedy, maximum-flow, lexicographic-flow, min-cost-flow, and max-min fair allocation under scarcity.

> Course project for `Fundamentals Of Computer Engineering`. Team: `Rohini Bidnurmath`, `Catalina Buitano`.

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

Supporting algorithms (all written by us): merge sort, binary search, BFS (Edmonds–Karp), Bellman–Ford. Dijkstra and grid nearest-node search were planned for road travel times and cut from scope (see Known limitations).

## Current status (iteration 3 prototype)

The prototype runs end to end: **read three CSV files → validate them → allocate with A1 (urgency-first greedy), A2 (Edmonds–Karp maximum flow) or both → print the result**. Bad input lines are reported and skipped instead of crashing the program.

A2 is the core operation. The second approach, **A1 urgency-first greedy** (`LinkGreedyAllocator`, built on our own merge sort and binary search), runs over the same input, and the menu can compare the two side by side. On the samples they already show the trade-off the project studies:

| Sample | A1 kits delivered | A2 kits delivered | A1 urgency-weighted | A2 urgency-weighted |
|--------|------------------:|------------------:|--------------------:|--------------------:|
| `basic/` | 18 | 18 | 172 | 172 |
| `motivating/` | 1 | 2 | 10 | 19 |
| `invalid/` | 17 | 17 | 113 | 107 |
| `large/` | 3982 | 3990 | 23894.1 | 20071.5 |

Urgency-weighted delivery is the sum of kits × site urgency. A2 delivers the most kits but ignores urgency, so on `large/` greedy delivers 8 fewer kits but about 19% more urgency-weighted value.

Until travel times exist (iteration 4), the allowed depot → site connections come from a third file, `links.csv`. See [`data/README.md`](data/README.md).

## Build

Requirements: a C++17 compiler (GCC 9+ or Clang 10+) and CMake 3.16+. No other libraries are needed. On Windows we use [MSYS2](https://www.msys2.org/) UCRT64 (`g++`, `cmake`, `ninja`).

From the repository root:

```bash
cmake -S . -B build
cmake --build build
```

**Windows, Git Bash:** if the tests or the program exit immediately with code `0xc0000139`, Git's own older `libstdc++-6.dll` is being found before the compiler's. Put the compiler's folder first on `PATH`, once per terminal or in `~/.bashrc`:

```bash
export PATH="/c/msys64/ucrt64/bin:$PATH"
```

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
| 3. Run allocation | asks for a method: 1. A1 greedy, 2. A2 max flow (each prints the shipment table and per-site fill rates), or 3. Compare A1 vs A2 (kits delivered, urgency-weighted value and runtime per method) |
| 4. Exit | |

Bad input (letters, decimals, numbers out of range) is asked again, both in the menu and at the method prompt. A missing folder prints an error and the menu continues.

**One shot:** load a folder, list its problems, run both methods, print both tables and the comparison, exit:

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
Method                       Kits   Weighted value   Runtime (ms)
-----------------------------------------------------------------
A1 greedy (urgency first)       1            10.00          0.015
A2 max flow                     2            19.00          0.015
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

`reliefroute-experiments` runs every available method (A1, A2, A5 so far) with no prompts, checks every result with `AllocationValidator`, and writes one CSV row per (instance, method). Build it in Release mode for timing:

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
# synthetic grid: sizes {50, 200} x scarcity {0.3..1.1} x reach {0.1..1} x critical share {0.1..0.5}, 30 seeds
./build-release/reliefroute-experiments experiments/results/grid.csv 30
# any scenario folders, e.g. the real-data case study
./build-release/reliefroute-experiments --folders out.csv data/case_study/milton
```

Columns: `scenario, method, seed, sites, depots, scarcity, reach, critical_share, demand, supply, delivered, weighted, gap, coverage, min_fill, sites_with_nothing, runtime_ms, valid`. `weighted` = Σ kits × site urgency; `gap` = (best weighted among the methods run on that instance − weighted) / best, which becomes the optimality gap once A4 is included; `min_fill` = smallest delivered/demand over sites that have at least one link.

## Case study: Hurricane Milton (FEMA DR-4834)

Real public data for Florida's 51 Milton counties, built by `scripts/build_case_study.py` into [`data/case_study/milton/`](data/case_study/milton/) (45 hospitals as depots, 21,881 kits of demand). **Assumptions** (full list and logged counts in [`data/SOURCES.md`](data/SOURCES.md) section 7):

- demand = 1 kit per 1,000 residents (Census 2025); urgency = 1 + 9 × SVI percentile (1-10), median if missing;
- depots = the largest open general acute care hospital with a known bed count in each county (psychiatric, rehabilitation, long-term care, military, children's and other types excluded); supply = ρ × total demand, split by beds;
- travel time = straight-line distance ÷ 50 km/h; a link exists if it is ≤ the deadline (no road network; cut from scope).

Default scenario ρ = 0.5, deadline 120 min. Sensitivity set: ρ ∈ {0.3, 0.5, 0.9} × deadline ∈ {60, 120, 240} min; results in `data/case_study/milton/sensitivity_results.csv` (all 27 allocations valid):

| ρ | Deadline | Weighted A1 / A2 / A5 | Min fill A1 / A2 / A5 | Counties with nothing A1 / A2 / A5 |
|---|----------|-----------------------|-----------------------|------------------------------------|
| 0.3 | 60 | **51,098** / 46,724 / 46,459 | 0 / 0 / 0.11 | 18 / 15 / 3 |
| 0.3 | 120 | **55,049** / 46,820 / 47,366 | 0 / 0 / 0.11 | 24 / 22 / 0 |
| 0.3 | 240 | **56,438** / 47,871 / 49,300 | 0 / 0 / 0.22 | 29 / 26 / 0 |
| 0.5 | 60 | **80,812** / 77,216 / 76,509 | 0 / 0 / 0.19 | 12 / 11 / 3 |
| 0.5 | 120 | **88,942** / 80,239 / 80,285 | 0 / 0 / 0.29 | 19 / 15 / 0 |
| 0.5 | 240 | **92,166** / 80,266 / 82,181 | 0 / 0 / 0.44 | 20 / 15 / 0 |
| 0.9 | 60 | 117,269 / **130,605** / 126,588 | 0 / 0 / 0.37 | 8 / 4 / 3 |
| 0.9 | 120 | 142,167 / **144,181** / 141,142 | 0 / 0.44 / 0.57 | 5 / 0 / 0 |
| 0.9 | 240 | **153,136** / 146,910 / 147,919 | 0 / 0 / 0.86 | 6 / 1 / 0 |

With scarce stock, greedy (A1) delivers the most urgency-weighted value but leaves the most counties with nothing; with ample stock and a short deadline it falls behind max flow (10% weighted, 2,216 kits). A5 never leaves a reachable county empty. With a 60-minute deadline, 3 counties have no hospital in range at all, so every method leaves them empty. The exact benchmark A4 is not in this table yet.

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
| Command-line menu | Complete | `cli/`: menu with method choice and A1 vs A2 comparison, one-shot mode, table and fill-rate summary |
| Binary search | Complete | `BinarySearch` template, used by the greedy allocator |
| Merge sort | Complete | `MergeSort` template (stable) and `UrgencyOrder`, 7 unit tests |
| A1 greedy (second approach) | Complete over `links.csv` | `LinkGreedyAllocator`, 9 unit tests, in the menu; remaining (iteration 4): depot order by travel time |
| Road network and Dijkstra travel times | Cut from scope | straight-line travel time at 50 km/h is used instead (case study); see Known limitations |
| A5 max-min fair | Complete | `MaxMinFairAllocator`: exact binary search over fill rates k/dⱼ with max flow as the check, leftover by A2 until A4 exists; 8 unit tests |
| A3, A4 (min-cost flow, Bellman–Ford) | Planned (iteration 4) | lexicographic flow and the exact urgency-weighted optimum |
| Allocation validator, brute-force checker | Complete | `AllocationValidator` checks every result; `BruteForceSolver` matches A2 on 300 random tiny instances |
| Allocator factory | Complete | `AllocatorFactory`: every method created by id |
| Comparison experiments | Complete (A1, A2, A5) | `InstanceGenerator`, `ExperimentRunner`, `reliefroute-experiments` (synthetic grid and folders) |
| Real-data case study | Complete | Hurricane Milton DR-4834, 51 counties, 9-scenario sensitivity set; straight-line travel times |
| REST server and web map | Planned | after the C++ engine is complete |

## Known limitations

- **Links are given, not computed from roads.** Sample links come from `links.csv`; the case study derives them from straight-line distance at 50 km/h. Road travel times (an OpenStreetMap road graph with Dijkstra) were cut from scope for time; straight-line distance underestimates real travel, especially across water.
- **No exact optimum yet.** A2 maximises the kits delivered but ignores urgency; A1 follows urgency but never undoes a shipment; A5 maximises the smallest fill rate. The urgency-weighted optimum (A4) is not merged yet, so experiment "gaps" are measured against the best of the methods run.
- **A1 tries depots in ID order.** Without travel times, each site's depots are tried lowest ID first; in iteration 4 the order becomes nearest depot first.
- **Coordinates are used only for straight-line distance.** `lat` and `lon` set the case-study links (haversine) and place sites and depots on the web map; no road routing.
- **A2 looks up sites and depots by linear scan**, which is O(n) per link. That is fine for these sizes. A1 already uses sort once + binary search, and A2 will share that in iteration 4.
- **No server or web interface yet.** The menu, one-shot mode and `reliefroute-experiments` batch mode are the interfaces.

## Repository layout

| Folder | What goes there | Owner |
|--------|-----------------|-------|
| `core/` | All algorithms and data types (pure C++, no I/O in algorithms) | A + B |
| `server/` | C++ REST API over the core | A |
| `cli/` | C++ menu and batch mode over the core | B |
| `web/` | Browser frontend (display only, no algorithms) | B |
| `tests/` | Unit, API, and consistency tests | both |
| `data/` | Input data (raw downloads are not committed) | A |
| `scripts/` | Data download and preprocessing (Python) | A |
| `experiments/` | Experiment configs and results | B |
| `docs/` | Proposal, API reference, design notes, report | both |
| `third_party/` | Header-only libraries (httplib, json) | A |

Every folder has its own README with a to-do list.

## Contributing

Read [`CONTRIBUTING.md`](CONTRIBUTING.md).
