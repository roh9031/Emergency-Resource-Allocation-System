"""Download the major roads around a case study from OpenStreetMap and write
them as a DIMACS road network (the format DimacsGraphReader reads).

Usage (from the repository root, needs `pip install osmnx`):
    python scripts/build_road_network.py                       # Milton defaults
    python scripts/build_road_network.py --case data/case_study/milton

Writes <case>/roads.gr and <case>/roads.co:
  roads.gr  p sp <nodes> <arcs>, then a <u> <v> <seconds> per direction
  roads.co  p aux sp co <nodes>, then v <id> <lon x 1e6> <lat x 1e6>
Node ids are 1..n in order of OpenStreetMap id, so a rerun on the same data
gives the same file.

Modelling rules (documented in data/SOURCES.md):
  area      bounding box of every site and depot in <case>, plus --pad degrees
  roads     highway = motorway, trunk, primary, secondary (and their _link
            ramps); smaller roads are left out to keep the graph small
  graph     OSMnx simplified graph (only junctions and dead ends are nodes),
            largest strongly connected component only, so every node can
            reach every other node and Dijkstra never strands a snapped site
  time      OSMnx edge speeds (OSM maxspeed where tagged, else the mean of
            the same highway type) -> travel time, rounded to whole seconds
            (at least 1); two arcs u -> v keep the faster one
Downloads are cached in --cache (data/raw/ is git-ignored).
"""
import argparse
import csv
import os

import osmnx as ox

ROAD_TYPES = ["motorway", "trunk", "primary", "secondary"]


def read_points(case):
    """(lat, lon) of every site and depot of the case study."""
    points = []
    for name in ("sites.csv", "depots.csv"):
        with open(os.path.join(case, name), newline="", encoding="utf-8") as f:
            for row in csv.DictReader(f):
                points.append((float(row["lat"]), float(row["lon"])))
    return points


def download(points, pad, cache):
    ox.settings.use_cache = True
    ox.settings.cache_folder = cache
    ox.settings.log_console = True
    # One Overpass query for the whole box: with only major roads the answer
    # is small, while OSMnx's default splitting (50 km squares) means ~100
    # queries that each wait for a server slot
    ox.settings.max_query_area_size = 1e12
    ox.settings.requests_timeout = 900
    ox.settings.overpass_settings = "[out:json][timeout:900]{maxsize}"
    south = min(p[0] for p in points) - pad
    north = max(p[0] for p in points) + pad
    west = min(p[1] for p in points) - pad
    east = max(p[1] for p in points) + pad
    types = "|".join(t + "|" + t + "_link" for t in ROAD_TYPES)
    graph = ox.graph_from_bbox((west, south, east, north), network_type="drive",
                               custom_filter=f'["highway"~"^({types})$"]', simplify=True)
    graph = ox.truncate.largest_component(graph, strongly=True)
    graph = ox.add_edge_speeds(graph)
    return ox.add_edge_travel_times(graph), (south, west, north, east)


def write_dimacs(graph, case):
    osm_ids = sorted(graph.nodes)
    number = {osm: i + 1 for i, osm in enumerate(osm_ids)}
    fastest = {}
    for u, v, data in graph.edges(data=True):
        if u == v:
            continue
        key = (number[u], number[v])
        seconds = max(1, round(data["travel_time"]))
        if key not in fastest or seconds < fastest[key]:
            fastest[key] = seconds

    gr = os.path.join(case, "roads.gr")
    with open(gr, "w", encoding="ascii", newline="\n") as f:
        f.write("c ReliefRoute road network from OpenStreetMap (ODbL), "
                "scripts/build_road_network.py\n")
        f.write(f"c roads: {', '.join(ROAD_TYPES)} (+ _link); weights in seconds\n")
        f.write(f"p sp {len(osm_ids)} {len(fastest)}\n")
        for (u, v) in sorted(fastest):
            f.write(f"a {u} {v} {fastest[(u, v)]}\n")

    co = os.path.join(case, "roads.co")
    with open(co, "w", encoding="ascii", newline="\n") as f:
        f.write("c coordinates for roads.gr: v <id> <lon> <lat>, 6 implied decimals\n")
        f.write(f"p aux sp co {len(osm_ids)}\n")
        for osm in osm_ids:
            node = graph.nodes[osm]
            f.write(f"v {number[osm]} {round(node['x'] * 1e6)} {round(node['y'] * 1e6)}\n")
    return gr, co, len(osm_ids), len(fastest)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--case", default="data/case_study/milton")
    ap.add_argument("--pad", type=float, default=0.2, help="degrees around the points")
    ap.add_argument("--cache", default="data/raw/osm_cache")
    args = ap.parse_args()

    points = read_points(args.case)
    graph, box = download(points, args.pad, args.cache)
    gr, co, nodes, arcs = write_dimacs(graph, args.case)
    print(f"box (S, W, N, E): {tuple(round(b, 3) for b in box)}")
    print(f"nodes: {nodes}  arcs: {arcs}")
    print(f"wrote {gr} ({os.path.getsize(gr) // 1024} KB) and {co} "
          f"({os.path.getsize(co) // 1024} KB)")


if __name__ == "__main__":
    main()
