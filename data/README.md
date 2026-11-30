# data/

| Folder | Contents | Committed? |
|--------|----------|------------|
| `raw/` | Original downloads (large) | No (gitignored) |
| `processed/` | Files produced by the Python scripts in `scripts/` | No (regenerate with scripts) |
| `sample/` | Tiny hand-made scenarios for testing and demos | Yes |
| `case_study/` | Real-data scenarios built by `scripts/build_case_study.py` (small CSVs) | Yes |

## Case study

**Hurricane Milton, FEMA DR-4834 (Florida, declared 2024-10-11)**: 51 affected counties as sites, the largest usable general acute care hospital in each as a depot (45 depots). Built by `scripts/build_case_study.py` into `case_study/milton/` (ρ = 0.5, deadline 120 min) plus 9 variants in `case_study/milton/sensitivity/` (ρ ∈ {0.3, 0.5, 0.9} × deadline ∈ {60, 120, 240} min). Every rule, assumption and logged count is in `SOURCES.md` section 7. The main experiments still use synthetic scenarios from `InstanceGenerator`.

`case_study/milton/sensitivity_results.csv` holds A1, A2 and A5 on all 9 variants (from `reliefroute-experiments --folders`).

## Sources (downloaded into `raw/`)

| Dataset | Used for |
|---------|----------|
| OpenFEMA Disaster Declarations Summaries (v2) | Affected counties (sites) |
| Census county population estimates (CO-EST2025-alldata) | Demand |
| CDC/ATSDR Social Vulnerability Index 2022 (county) | Urgency weights |
| Census Gazetteer counties file (2026) | County coordinates |
| HIFLD hospitals (DataLumos archive) | Depot locations |
| OpenStreetMap, downloaded with the Python library OSMnx | Road network (planned, cut from scope; not downloaded) |

Exact URLs, versions, access dates, and licenses for every file are in `SOURCES.md`.

**Road network (cut from scope):** the plan was an OpenStreetMap road graph (OSMnx, exported as DIMACS `.gr`/`.co`, since the DIMACS 9th Challenge server was unreachable) with Dijkstra travel times. It was cut for time; the case study uses straight-line travel time instead (`SOURCES.md` section 7). The web map's background tiles are © OpenStreetMap contributors.

## Derived values (assumptions)

Case study (full table in `SOURCES.md` section 7):

- Demand = ceil(population / 1,000): 1 kit per 1,000 residents, whole county affected.
- Urgency = 1 + 9 × SVI overall percentile (`RPL_THEMES`), range 1-10; missing SVI gets the median.
- Depot supply = round(ρ × total demand), split in proportion to hospital beds.
- Travel time = straight-line (haversine) distance ÷ 50 km/h; a link exists if it is ≤ the deadline. (Road travel times were planned and cut from scope.)

## Processed files (`processed/`)

| File | Format |
|------|--------|
| `sites.csv` | `id,name,demand,urgency,lat,lon`. `id` = 5-digit county FIPS as an integer; `urgency` = SVI score (`double`, > 0) |
| `depots.csv` | `id,name,supply,lat,lon`. `id` = 1, 2, 3 …; `supply` from the documented assumption |

## Links (`links.csv`)

Each scenario has `links.csv` with columns `depotId,siteId,capacity`: one row per depot → site connection that is allowed, and the most units it can carry. In `sample/` the links are hand-made; in `case_study/` a link exists when straight-line travel time ≤ the deadline. (Computing links from road travel times with Dijkstra was planned and cut from scope.)

## Scripts (`scripts/`, iteration 4)

- `build_case_study.py` (done): joins FEMA + Census + SVI + Gazetteer on county FIPS, plus HIFLD hospitals → `sites.csv`, `depots.csv`, `links.csv`, `links_detail.csv` in `case_study/<name>/`, plus the sensitivity variants.
- `build_road_network.py`: cut from scope (no road network).
- `plot_results.py` (planned): figures from the experiment CSVs.
