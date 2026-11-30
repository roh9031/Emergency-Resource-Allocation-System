# scripts/

Python helpers for data preparation and plotting only. **No allocation algorithms here** those are in C++.

## Scripts to write

- `download_data.py` — fetch raw datasets into `data/raw/` and log URLs and dates.
- `build_case_study.py` (done) — join FEMA counties + Census population + SVI + Gazetteer on county FIPS; pick hospitals as depots; write `data/case_study/<name>/` (`sites.csv`, `depots.csv`, `links.csv`, `links_detail.csv`) plus the ρ × deadline sensitivity set. Standard library only: `python scripts/build_case_study.py` (defaults: Hurricane Milton DR-4834, ρ = 0.5, deadline 120 min, 50 km/h). Assumptions: `data/SOURCES.md` section 7.
- `make_sample_large.py` — generate `data/sample/large/` (200 sites, 20 depots, fixed seed); its comments explain why the expected max flow equals total supply. Standard library only: `python scripts/make_sample_large.py`.
- `build_road_network.py` (done) — OSMnx download of the major roads around the Milton counties → `data/case_study/milton/roads.gr` / `roads.co` (DIMACS). Needs `pip install osmnx`. Settings and counts: `data/SOURCES.md` section 5.
- `plot_results.py` (done) — `docs/figures/gap_heatmap.png` (A1 gap over scarcity × reach), `milton_sensitivity.png` (weighted value and counties with nothing, 9 scenarios), `runtime.png` (runtime vs size per method, log scale). Needs `pip install pandas matplotlib`; inputs in its docstring.

Setup:
```bash
python3 -m venv .venv && source .venv/bin/activate
pip install pandas matplotlib requests
```
