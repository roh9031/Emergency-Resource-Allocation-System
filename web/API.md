# ReliefRoute REST API

The contract between the C++ server (`server/`) and the browser frontend
(`web/`). The frontend only calls these routes and draws what comes back:
every allocation, metric, sum and average is computed in C++.

## Conventions

- Base URL: `http://localhost:8080`. The server also serves `web/` at `/`
  (so `http://localhost:8080/` opens `web/index.html`).
- Every route is `GET`, so they can be tried in the browser address bar.
- Responses are JSON (`Content-Type: application/json`) with the header
  `Access-Control-Allow-Origin: *`, so a page opened from another port also works.
- Ids are integers. Site ids in the case study are 5-digit county FIPS
  (e.g. `12086`); depot ids are 1, 2, 3, ...
- Coordinates are degrees (`lat`, `lon`). Fill rates and coverage are
  fractions in [0, 1]. Runtimes are milliseconds.
- Method ids: `A1` greedy, `A2` max flow, `A3` lexicographic flow,
  `A4` min-cost flow (exact urgency optimum), `A5` max-min fair.
  `GET /api/methods` is the authority on which ones are available.

### Errors

Any failure returns a non-200 status and this body:

```json
{ "error": { "status": 404, "message": "unknown scenario 'miltn'" } }
```

| Status | When |
|--------|------|
| 400 | missing or malformed parameter (bad number, unknown method id, bad `supply` override) |
| 404 | unknown scenario or route |
| 500 | an allocation failed validation or threw (a bug; the message says which method) |

## Scenarios

A scenario is a folder with `sites.csv`, `depots.csv` and `links.csv`. The
server finds them at start-up and gives each a name:

| Name | Folder |
|------|--------|
| `basic`, `motivating`, `invalid`, `large` | `data/sample/<name>/` |
| `milton` | `data/case_study/milton/` (ρ = 0.5, deadline 120 min) |
| `milton_rho0.3_dl60` ... `milton_rho0.9_dl240` | `data/case_study/milton/sensitivity/rho<r>_dl<d>/` (9 variants) |

## Routes

### `GET /api/health`

```json
{ "status": "ok" }
```

### `GET /api/methods`

The methods the server can run, in display order.

```json
{ "methods": [
  { "id": "A1", "name": "greedy (urgency first)" },
  { "id": "A2", "name": "max flow" },
  { "id": "A5", "name": "max-min fair" }
] }
```

(A3 and A4 appear here once they are added to the factory.)

### `GET /api/scenarios`

One summary per scenario, for the scenario picker.

```json
{ "scenarios": [
  { "name": "milton", "title": "Hurricane Milton DR-4834 (rho 0.5, 120 min)",
    "sites": 51, "depots": 45, "links": 405,
    "totalDemand": 21881, "totalSupply": 10940, "problems": 0 },
  { "name": "basic", "title": "Sample: basic",
    "sites": 3, "depots": 2, "links": 6,
    "totalDemand": 23, "totalSupply": 18, "problems": 0 }
] }
```

`problems` = number of bad input lines the loader skipped (only `invalid` has any).

### `GET /api/scenarios/{name}`

Everything needed to draw the map.

```json
{
  "name": "motivating",
  "title": "Sample: motivating",
  "sites": [
    { "id": 1, "name": "Site X", "demand": 1, "urgency": 10.0, "lat": 35.60, "lon": -82.55 },
    { "id": 2, "name": "Site Y", "demand": 1, "urgency": 9.0, "lat": 35.70, "lon": -82.40 }
  ],
  "depots": [
    { "id": 1, "name": "Depot A", "supply": 1, "lat": 35.58, "lon": -82.50 },
    { "id": 2, "name": "Depot B", "supply": 1, "lat": 35.52, "lon": -82.65 }
  ],
  "links": [
    { "depotId": 1, "siteId": 1, "capacity": 1 },
    { "depotId": 1, "siteId": 2, "capacity": 1 },
    { "depotId": 2, "siteId": 1, "capacity": 1 }
  ],
  "unreachableSites": [],
  "totals": { "demand": 2, "supply": 2 },
  "problems": []
}
```

- `unreachableSites`: ids of sites with no link at all (no method can serve them).
- `problems`: the loader's messages, `"<file>:<line>: <message>"`.

### `GET /api/run?scenario={name}&methods={ids}[&supply={overrides}]`

Runs one or more methods on a scenario and returns everything for the map and
the comparison dashboard.

| Parameter | Required | Example | Meaning |
|-----------|----------|---------|---------|
| `scenario` | yes | `milton` | scenario name |
| `methods` | no | `A1,A2,A5` | comma-separated ids; default: all available |
| `supply` | no | `3:500,7:0` | **what-if**: replace depot supplies (`depotId:units`, units ≥ 0) for this run only |

```json
{
  "scenario": "motivating",
  "overrides": { "supply": [] },
  "totals": { "demand": 2, "supply": 2 },
  "results": [
    {
      "method": "A1",
      "name": "greedy (urgency first)",
      "metrics": {
        "delivered": 1, "weighted": 10.0, "gap": 0.4737,
        "coverage": 0.5, "minFill": 0.0, "sitesWithNothing": 1,
        "runtimeMs": 0.012, "valid": true
      },
      "shipments": [
        { "depotId": 1, "siteId": 1, "units": 1 }
      ],
      "sites": [
        { "siteId": 1, "received": 1, "demand": 1, "fill": 1.0 },
        { "siteId": 2, "received": 0, "demand": 1, "fill": 0.0 }
      ]
    },
    {
      "method": "A2",
      "name": "max flow",
      "metrics": {
        "delivered": 2, "weighted": 19.0, "gap": 0.0,
        "coverage": 1.0, "minFill": 1.0, "sitesWithNothing": 0,
        "runtimeMs": 0.010, "valid": true
      },
      "shipments": [
        { "depotId": 1, "siteId": 2, "units": 1 },
        { "depotId": 2, "siteId": 1, "units": 1 }
      ],
      "sites": [
        { "siteId": 1, "received": 1, "demand": 1, "fill": 1.0 },
        { "siteId": 2, "received": 1, "demand": 1, "fill": 1.0 }
      ]
    }
  ],
  "best": { "method": "A2", "weighted": 19.0 }
}
```

- `results` follow the order of `methods`.
- `gap` = 1 − weighted / best weighted among **the methods in this run**
  (0 for the best one). Once A4 is included, it is the gap to the exact optimum.
- `minFill` counts only sites that have at least one link (see `unreachableSites`).
- `sites` has one entry per site, in the scenario's site order, so the map can
  shade every county by `fill`.
- Shipments with 0 units are left out.

### `GET /api/experiments/sensitivity`

The Milton ρ × deadline results (from
`data/case_study/milton/sensitivity_results.csv`), for the experiments page.

```json
{ "rows": [
  { "scenario": "rho0.3_dl60", "rho": 0.3, "deadline": 60, "method": "A1",
    "delivered": 6500, "weighted": 51098.4, "gap": 0.0, "coverage": 0.297,
    "minFill": 0.0, "sitesWithNothing": 18, "runtimeMs": 0.184, "valid": true }
] }
```

### `GET /api/experiments/grid?sizes=..&scarcity=..&reach=..&seeds=..`

Runs a small synthetic grid live (the greedy-gap heat map).

| Parameter | Default | Limits |
|-----------|---------|--------|
| `sizes` | `50` | comma list, each 1-500 |
| `scarcity` | `0.3,0.5,0.7,0.9,1.1` | comma list, each > 0 |
| `reach` | `0.1,0.3,0.5` | comma list, each in (0, 1] |
| `critical` | `0.3` | comma list, each in [0, 1] |
| `seeds` | `3` | 1-10 |

Requests beyond the limits get 400, so one request cannot hang the server.

```json
{
  "grid": { "sizes": [50], "scarcity": [0.3, 0.5], "reach": [0.1, 0.3],
            "critical": [0.3], "seeds": 3 },
  "cells": [
    { "size": 50, "scarcity": 0.3, "reach": 0.1, "critical": 0.3, "method": "A1",
      "meanGap": 0.0, "maxGap": 0.0, "meanMinFill": 0.0, "meanRuntimeMs": 0.02 }
  ],
  "rows": 60
}
```

- `cells`: one per (grid cell, method), averaged over the seeds, so the
  frontend draws the heat map straight from `meanGap`.
- `rows`: how many individual runs were averaged.

## Not in the API (out of scope)

- Road closures and road travel times: the road network was cut; links come
  from straight-line travel time (see `data/SOURCES.md` section 7).
- Editing or saving scenarios: the `supply` override covers the what-if case
  without changing any file.
