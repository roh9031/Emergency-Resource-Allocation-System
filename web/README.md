# web/

Browser frontend. Served as static files by the C++ server.

## Rules

- Plain HTML, CSS, and JavaScript (no build step).
- **No algorithms in JavaScript.** The frontend only calls `/api/...` and displays results. This keeps all graded algorithm work in C++.
- Libraries: Leaflet (map, OpenStreetMap tiles) and Chart.js (charts), loaded from a CDN.

## API

Every route, parameter and JSON response is specified in [`API.md`](API.md).

## Files to create

- `index.html` — layout: map, side panel, dashboard tab
- `app.js` — API calls, map drawing, charts
- `style.css`

## Screens

1. **Scenario map** — depots (squares, sized by supply), sites (circles, colored by urgency); click to inspect; search by ID; draw the road network; click a road to close it (and again to reopen).
2. **Scenario editor** — add, move and delete sites and depots on the map; edit demand, urgency and supply; save as a new scenario (`POST /api/scenarios`).
3. **Run panel** — choose method(s) and deadline; what-if: change depot supplies and close roads, then re-run; draw deliveries as lines; shade sites by fill rate.
4. **Comparison dashboard** — metrics table and bar charts for A1–A5.
5. **Experiments page** — launch a grid; greedy-gap heat map.

## Running

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
./build-release/reliefroute-server
```

Then open <http://localhost:8080/>. The server serves this folder, so no CORS
setup is needed. Leaflet, OpenStreetMap tiles and Chart.js come from the
internet; without it the page says so (the tables still work).

## Classes (`app.js`)

| Class | Role |
|-------|------|
| `ApiClient` | One method per route of `API.md`; turns error JSON into an `Error` with the server's message and problems |
| `MapView` | Leaflet map: depots, sites, shipment lines, fill-rate colors, road layer on one canvas |
| `RunPanel` | Method checkboxes, deadline, supply what-ifs, closed roads, turned into `/api/run` parameters |
| `Dashboard` | Comparison table and Chart.js bar charts for one run |
| `ExperimentsView` | Milton sensitivity table and the synthetic grid heat map |
| `Editor` | Working copy of a scenario: add, drag, change, delete; saved with `POST /api/scenarios` |
| `App` | Wires the panels together |

## Done

- [x] Map loads a scenario and draws one allocation (lines sized by kits, sites shaded by fill)
- [x] Run panel with supply what-if, comparison dashboard
- [x] Road layer with click-to-close (shown once the server has `/roads`), scenario editor
- [x] Experiments page (Milton sensitivity table, grid heat map)
- [ ] Screenshots for the README
