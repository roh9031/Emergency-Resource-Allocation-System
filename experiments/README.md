# experiments/

## Design

| Factor | Proposal | Run (`BatchRunner::defaultGrid`) |
|--------|----------|----------------------------------|
| Scarcity ρ = total supply / total demand | 0.3, 0.5, 0.7, 0.9, 1.1 | same |
| Reachability (share of depots linked to each site) | 0.1, 0.25, 0.5, 1.0 | same |
| Urgency skew (share of critical sites) | 10%, 30%, 50% | same |
| Sites n | 50, 200, 1000, 5000 | 50, 200 (depots = n / 10) |
| Seeds per setting | 30 | 30 |

The two largest sizes were dropped from the grid: 3,600 instances × 5 methods
at n ≤ 200 already take 28 s in Release, and the runtime figure covers growth
up to 500 sites separately (`/api/experiments/grid`, see
`scripts/plot_results.py`). Fixed seeds mean instances never need to be
stored; `InstanceGenerator` regenerates them.

## Run

```bash
./build-release/reliefroute-experiments experiments/results/grid.csv 30
./build-release/reliefroute-experiments --timing experiments/results/timing.csv 10
./build-release/reliefroute-experiments --folders out.csv data/case_study/milton
python scripts/plot_results.py
```

## Folders

- `configs/grid_small.cfg` — the grid from the proposal, written as a config
  file; the experiments program has the same grid built in
  (`BatchRunner::defaultGrid`) and does not read it.
- `results/` — raw output CSVs (git-ignored). Figures go to `docs/figures/`;
  the Milton summary is committed as
  `data/case_study/milton/sensitivity_results.csv`.
