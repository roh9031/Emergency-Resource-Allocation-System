"""Build a real-data ReliefRoute scenario from one FEMA disaster declaration.

Usage (from the repository root, raw files in data/raw/, see data/SOURCES.md):
    python scripts/build_case_study.py                      # Hurricane Milton defaults
    python scripts/build_case_study.py --disaster 4834 --out data/case_study/milton

Writes <out>/sites.csv, depots.csv, links.csv (the format SampleLoader reads)
plus links_detail.csv (distance and travel time of every link, for reference),
and <out>/sensitivity/rho<r>_dl<d>/ for every scarcity x deadline pair.

Modelling rules (all documented in data/SOURCES.md and the README):
  sites     every county named in the declaration (DR only); id = county FIPS
  demand    ceil(population / KITS_PER) kits, Census 2025 estimate
  urgency   1 + 9 x SVI overall percentile (RPL_THEMES), so 1..10;
            counties with missing SVI (-999) get the median urgency of the others
  depots    open HIFLD hospitals in the affected counties with a known bed
            count (> 0; -999 and other placeholders dropped) and TYPE
            GENERAL ACUTE CARE (psychiatric, rehabilitation, long-term care,
            military, children's, special and unknown types dropped), the largest by
            beds in each county (ties: lower HIFLD ID); ids 1..m by county FIPS
  supply    round(rho x total demand), split in proportion to beds
            (largest-remainder rounding, so the parts add up exactly)
  travel    straight-line (haversine) km from county centre to hospital,
            divided by SPEED_KMH; a link exists if travel <= deadline
  capacity  link capacity = the site's demand (does not bind)
Only the Python standard library is used.
"""
import argparse
import csv
import io
import json
import math
import os
import zipfile
from statistics import median

KITS_PER = 1000      # residents per kit
SPEED_KMH = 50.0     # assumed average speed over the straight-line distance
EARTH_KM = 6371.0088  # mean Earth radius
SENSITIVITY_RHO = [0.3, 0.5, 0.9]
SENSITIVITY_DEADLINE = [60, 120, 240]
DEPOT_TYPE = "GENERAL ACUTE CARE"  # HIFLD TYPE kept as depots (no psychiatric, rehab, ...)


def haversine_km(lat1, lon1, lat2, lon2):
    """Great-circle distance in km between two points given in degrees."""
    p1, p2 = math.radians(lat1), math.radians(lat2)
    dp, dl = p2 - p1, math.radians(lon2 - lon1)
    a = math.sin(dp / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin(dl / 2) ** 2
    return 2 * EARTH_KM * math.asin(math.sqrt(a))


def read_counties(raw, disaster):
    """FIPS (5-digit string) of every county in DR declaration `disaster`."""
    fips = set()
    with open(os.path.join(raw, "DisasterDeclarationsSummaries.csv"), newline="",
              encoding="utf-8") as f:
        for row in csv.DictReader(f):
            if (row["disasterNumber"] == str(disaster) and row["declarationType"] == "DR"
                    and row["fipsCountyCode"] != "000"):
                fips.add(row["fipsStateCode"] + row["fipsCountyCode"])
    if not fips:
        raise SystemExit(f"no DR county rows for disaster {disaster}")
    return sorted(fips)


def read_population(raw):
    """FIPS -> (county name, 2025 population estimate)."""
    pop = {}
    with open(os.path.join(raw, "co-est2025-alldata.csv"), newline="", encoding="latin-1") as f:
        for row in csv.DictReader(f):
            if row["SUMLEV"] == "050":
                pop[row["STATE"] + row["COUNTY"]] = (row["CTYNAME"], int(row["POPESTIMATE2025"]))
    return pop


def read_svi(raw):
    """FIPS -> SVI overall percentile in [0, 1], or None when missing (-999)."""
    svi = {}
    with open(os.path.join(raw, "SVI_2022_US_COUNTY.csv"), newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            value = float(row["RPL_THEMES"])
            svi[row["STCNTY"].zfill(5)] = value if 0.0 <= value <= 1.0 else None
    return svi


def read_centres(raw):
    """FIPS -> (lat, lon) of the county's internal point (Census Gazetteer)."""
    centres = {}
    with zipfile.ZipFile(os.path.join(raw, "2026_Gaz_counties_national.zip")) as z:
        text = z.read("2026_Gaz_counties_national.txt").decode("latin-1")
    lines = text.splitlines()
    header = [h.strip() for h in lines[0].split("|")]
    for line in lines[1:]:
        row = dict(zip(header, (v.strip() for v in line.split("|"))))
        centres[row["GEOID"]] = (float(row["INTPTLAT"]), float(row["INTPTLONG"]))
    return centres


def read_hospitals(raw):
    """All HIFLD hospital records (properties only; LATITUDE/LONGITUDE are degrees)."""
    with zipfile.ZipFile(os.path.join(raw, "hospitals-3-geojson.zip")) as z:
        data = json.loads(z.read("hospitals-3-geojson.geojson"))
    return [f["properties"] for f in data["features"]]


def pick_depots(hospitals, counties, log):
    """Largest open general acute care hospital with a known bed count in each affected county."""
    wanted = set(counties)
    in_area = [h for h in hospitals if h.get("COUNTYFIPS") in wanted]
    open_ones = [h for h in in_area if h.get("STATUS") == "OPEN"]
    known_beds = [h for h in open_ones if isinstance(h.get("BEDS"), (int, float)) and h["BEDS"] > 0]
    acute = [h for h in known_beds if h.get("TYPE") == DEPOT_TYPE]
    log["hospitals in affected counties"] = len(in_area)
    log["hospitals not open (dropped)"] = len(in_area) - len(open_ones)
    log["open hospitals with unknown or placeholder beds (dropped)"] = len(open_ones) - len(known_beds)
    log[f"open hospitals with known beds, not {DEPOT_TYPE} (dropped)"] = len(known_beds) - len(acute)
    dropped_types = {}
    for h in known_beds:
        if h.get("TYPE") != DEPOT_TYPE:
            t = h.get("TYPE") or "(blank)"
            dropped_types[t] = dropped_types.get(t, 0) + 1
    for t in sorted(dropped_types, key=lambda t: (-dropped_types[t], t)):
        log[f"    dropped type {t}"] = dropped_types[t]

    best = {}
    for h in acute:
        c = h["COUNTYFIPS"]
        key = (-h["BEDS"], str(h["ID"]))  # most beds, then lower id
        if c not in best or key < best[c][0]:
            best[c] = (key, h)
    log["affected counties without a usable hospital"] = len(wanted) - len(best)
    return [best[c][1] for c in sorted(best)]


def split_supply(total, beds):
    """Integer parts proportional to beds that add up to exactly `total`."""
    if not beds:
        return []
    weight = sum(beds)
    exact = [total * b / weight for b in beds]
    parts = [math.floor(x) for x in exact]
    order = sorted(range(len(beds)), key=lambda i: (-(exact[i] - parts[i]), i))
    for i in order[: total - sum(parts)]:
        parts[i] += 1
    return parts


def write_csv(path, header, rows):
    with open(path, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(header)
        w.writerows(rows)


def write_scenario(folder, sites, depots, rho, deadline):
    """Writes one scenario folder and returns its summary counts."""
    os.makedirs(folder, exist_ok=True)
    total_demand = sum(s["demand"] for s in sites)
    supply = split_supply(round(rho * total_demand), [d["beds"] for d in depots])

    write_csv(os.path.join(folder, "sites.csv"), ["id", "name", "demand", "urgency", "lat", "lon"],
              [[s["id"], s["name"], s["demand"], f"{s['urgency']:.3f}", f"{s['lat']:.6f}",
                f"{s['lon']:.6f}"] for s in sites])
    write_csv(os.path.join(folder, "depots.csv"), ["id", "name", "supply", "lat", "lon"],
              [[d["id"], d["name"], supply[i], f"{d['lat']:.6f}", f"{d['lon']:.6f}"]
               for i, d in enumerate(depots)])

    links, detail, reached = [], [], set()
    for d in depots:
        for s in sites:
            km = haversine_km(s["lat"], s["lon"], d["lat"], d["lon"])
            minutes = km / SPEED_KMH * 60.0
            if minutes <= deadline:
                links.append([d["id"], s["id"], s["demand"]])
                detail.append([d["id"], s["id"], f"{km:.2f}", f"{minutes:.1f}"])
                reached.add(s["id"])
    write_csv(os.path.join(folder, "links.csv"), ["depotId", "siteId", "capacity"], links)
    write_csv(os.path.join(folder, "links_detail.csv"),
              ["depotId", "siteId", "distance_km", "travel_minutes"], detail)
    return {
        "sites": len(sites), "depots": len(depots), "links": len(links),
        "total demand": total_demand, "total supply": sum(supply),
        "sites with no depot within the deadline": len(sites) - len(reached),
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--disaster", type=int, default=4834)
    ap.add_argument("--raw", default="data/raw")
    ap.add_argument("--out", default="data/case_study/milton")
    ap.add_argument("--rho", type=float, default=0.5)
    ap.add_argument("--deadline", type=float, default=120.0, help="minutes")
    args = ap.parse_args()

    log = {}
    counties = read_counties(args.raw, args.disaster)
    pop, svi, centres = read_population(args.raw), read_svi(args.raw), read_centres(args.raw)
    missing = [c for c in counties if c not in pop or c not in centres]
    if missing:
        raise SystemExit(f"counties without population or coordinates: {missing}")

    known = [svi[c] for c in counties if svi.get(c) is not None]
    median_urgency = 1 + 9 * median(known)
    log["affected counties"] = len(counties)
    log["counties with missing SVI (given the median urgency)"] = len(counties) - len(known)

    sites = []
    for c in counties:
        name, people = pop[c]
        value = svi.get(c)
        sites.append({
            "id": int(c), "name": name, "demand": math.ceil(people / KITS_PER),
            "urgency": 1 + 9 * value if value is not None else median_urgency,
            "lat": centres[c][0], "lon": centres[c][1],
        })

    depots = [{"id": i + 1, "name": h["NAME"], "beds": int(h["BEDS"]),
               "lat": float(h["LATITUDE"]), "lon": float(h["LONGITUDE"])}
              for i, h in enumerate(pick_depots(read_hospitals(args.raw), counties, log))]

    print(f"Disaster DR-{args.disaster}")
    for k, v in log.items():
        print(f"  {k}: {v}")

    summary = write_scenario(args.out, sites, depots, args.rho, args.deadline)
    print(f"\nDefault scenario (rho = {args.rho}, deadline = {args.deadline:g} min, "
          f"{SPEED_KMH:g} km/h) -> {args.out}")
    for k, v in summary.items():
        print(f"  {k}: {v}")

    print("\nSensitivity set")
    print(f"  {'folder':<16}{'links':>7}{'demand':>8}{'supply':>8}{'unreached':>11}")
    for rho in SENSITIVITY_RHO:
        for deadline in SENSITIVITY_DEADLINE:
            name = f"rho{rho}_dl{deadline}"
            s = write_scenario(os.path.join(args.out, "sensitivity", name), sites, depots, rho,
                               deadline)
            print(f"  {name:<16}{s['links']:>7}{s['total demand']:>8}{s['total supply']:>8}"
                  f"{s['sites with no depot within the deadline']:>11}")


if __name__ == "__main__":
    main()
