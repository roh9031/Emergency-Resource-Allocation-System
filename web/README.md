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

1. **Scenario map** — depots (squares, sized by supply), sites (circles, colored by urgency); click to inspect; search by ID.
2. **Run panel** — choose method(s); what-if: change depot supplies (`supply` parameter) and re-run; draw deliveries as lines; shade sites by fill rate.
3. **Comparison dashboard** — metrics table and bar charts for A1–A5.
4. **Experiments page** — launch a grid; greedy-gap heat map.

## To do

- [ ] Map loads a scenario and draws one allocation
- [ ] Run panel with supply what-if, comparison dashboard
- [ ] Experiments page (Milton sensitivity table, grid heat map), screenshots for README

Road closures and the scenario editor were cut from scope with the road network.
