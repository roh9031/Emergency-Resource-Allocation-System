# server/

C++ REST server over the core (`reliefroute-server`). The contract with the
frontend is [`web/API.md`](../web/API.md).

| Class | Role |
|-------|------|
| `ScenarioRepository` | Thread-safe store of the scenarios: the 4 samples, Milton and its 9 sensitivity variants at start-up (with road links if the road network is there), `custom-N` from the editor |
| `JsonMapper` | C++ objects to JSON (every response) and the editor's JSON to checked `LoadedData` (every problem listed) |
| `ApiController` | Every route as a pure function, request to status and JSON; no socket, so it is unit tested directly |
| `ApiServer` | cpp-httplib adapter: `/api/...` to `ApiController`, `web/` as static files, CORS |
| `main.cpp` | `reliefroute-server [--port 8080] [--root .]` |

The allocations themselves go through `core/service/AllocationService`, the
same entry point the tests use.

Run from the repository root:

```bash
./build-release/reliefroute-server
```

## To do

- [x] Routes of `web/API.md` on `links.csv` scenarios, with tests
- [x] Roads: `/api/scenarios/{name}/roads`, `closed` and `deadline` on `/api/run`, road-based links for edited scenarios (`RoadGraph`, `DimacsGraphReader`, `Dijkstra`, `SpatialGrid`, `RoadLinkBuilder`)

With `data/case_study/milton/roads.gr` / `roads.co` present, the Milton
scenarios get their links from the roads at start-up: one `RoadLinkBuilder`
(snap + one Dijkstra per depot) is shared by all ten, and each deadline is a
filter of its cached travel times. A `closed` run copies the graph, closes
the roads and runs Dijkstra again for that request only.
