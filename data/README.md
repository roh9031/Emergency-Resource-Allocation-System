# data/

| Folder | Contents | Committed? |
|--------|----------|------------|
| `raw/` | Original downloads (large) | No (gitignored) |
| `processed/` | Reserved for intermediate script output; currently empty (the scripts write straight to `case_study/`) | No |
| `sample/` | Tiny hand-made scenarios for testing and demos | Yes |
| `case_study/` | Real-data scenarios built by `scripts/build_case_study.py` (small CSVs) and the road network from `scripts/build_road_network.py` | Yes |

## Case study

**Hurricane Milton, FEMA DR-4834 (Florida, declared 2024-10-11)**: 51 affected counties as sites, the largest usable general acute care hospital in each as a depot (45 depots). Built by `scripts/build_case_study.py` into `case_study/milton/` (ρ = 0.5, deadline 120 min) plus 9 variants in `case_study/milton/sensitivity/` (ρ ∈ {0.3, 0.5, 0.9} × deadline ∈ {60, 120, 240} min). Every rule, assumption and logged count is in `SOURCES.md` section 7. The synthetic grid experiments use scenarios from `InstanceGenerator` instead.

`case_study/milton/sensitivity_results.csv` holds A1 to A5 on all 9 variants (from `reliefroute-experiments --folders`).

## Sources (downloaded into `raw/`)

| Dataset | Used for |
|---------|----------|
| OpenFEMA Disaster Declarations Summaries (v2) | Affected counties (sites) |
| Census county population estimates (CO-EST2025-alldata) | Demand |
| CDC/ATSDR Social Vulnerability Index 2022 (county) | Urgency weights |
| Census Gazetteer counties file (2026) | County coordinates |
| HIFLD hospitals (DataLumos archive) | Depot locations |
| OpenStreetMap, downloaded with the Python library OSMnx | Road network and travel times |

Exact URLs, versions, access dates, and licenses for every file are in `SOURCES.md`.

**Road network:** the DIMACS 9th Challenge server was unreachable, so the road graph is built from OpenStreetMap with OSMnx (major roads of peninsular Florida, OSM speeds) and exported in the **DIMACS `.gr`/`.co` format** as `case_study/milton/roads.gr` / `roads.co`: 55,156 nodes, 94,476 arcs (`SOURCES.md` section 5). Dijkstra on it gives the travel times. Map data © OpenStreetMap contributors (ODbL).

## Derived values (assumptions)

Case study (full table in `SOURCES.md` section 7):

- Demand = ceil(population / 1,000): 1 kit per 1,000 residents, whole county affected.
- Urgency = 1 + 9 × SVI overall percentile (`RPL_THEMES`), range 1-10; missing SVI gets the median.
- Depot supply = round(ρ × total demand), split in proportion to hospital beds.
- Travel time in the files (`links.csv`) = straight-line (haversine) distance ÷ 50 km/h; a link exists if it is ≤ the deadline.
- Travel time in the server = road time by Dijkstra on `roads.gr` (whole seconds, at least 1) + an access leg at 30 km/h from each county centre or hospital to its nearest road node. At 120 min this gives 714 links instead of the 405 straight-line ones, because major roads are faster than 50 km/h.

## Case-study files (`case_study/milton/`)

| File | Format |
|------|--------|
| `sites.csv` | `id,name,demand,urgency,lat,lon`. `id` = 5-digit county FIPS as an integer; `urgency` = SVI score (`double`, > 0) |
| `depots.csv` | `id,name,supply,lat,lon`. `id` = 1, 2, 3 …; `supply` from the documented assumption |
| `links.csv` | `depotId,siteId,capacity` (straight-line rule, below); `links_detail.csv` adds `distance_km,travel_minutes` |
| `roads.gr` | DIMACS arcs `a u v w`, 1-based nodes, weight `w` = travel time in whole seconds (≥ 1) |
| `roads.co` | DIMACS coordinates `v id lon lat`, integers with 6 implied decimals (longitude first) |

## Links (`links.csv`)

Each scenario has `links.csv` with columns `depotId,siteId,capacity`: one row per depot → site connection that is allowed, and the most units it can carry. In `sample/` the links are hand-made; in `case_study/` a link exists when straight-line travel time ≤ the deadline. For the Milton scenarios the server ignores `links.csv` and builds links from Dijkstra travel times instead (travel time ≤ deadline); road closures rebuild them.

## Scripts (`scripts/`)

- `build_case_study.py` (done): joins FEMA + Census + SVI + Gazetteer on county FIPS, plus HIFLD hospitals → `sites.csv`, `depots.csv`, `links.csv`, `links_detail.csv` in `case_study/<name>/`, plus the sensitivity variants.
- `build_road_network.py` (done, needs `pip install osmnx`): OSMnx download of major roads around the affected counties → `roads.gr`, `roads.co`.
- `plot_results.py` (done, needs `pip install pandas matplotlib`): the three figures in `docs/figures/` from the experiment CSVs.
