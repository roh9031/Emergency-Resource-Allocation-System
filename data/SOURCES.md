# Data sources

Every external dataset used by ReliefRoute, with enough detail to download it
again and cite. Raw downloads live in `data/raw/` and are
**not committed** (see `data/README.md`); cleaned files produced by `scripts/`
go in `data/processed/`. The files the app needs (`data/sample/`,
`data/case_study/`) are committed, so nothing has to be downloaded to build,
test or run it.

---

## 1. OpenFEMA Disaster Declarations Summaries (v2)

- **Title:** OpenFEMA Disaster Declarations Summaries (v2)
- **Publisher:** FEMA (OpenFEMA)
- **Page URL:** https://www.fema.gov/openfema-data-page/disaster-declarations-summaries-v2
- **File(s) downloaded:** the full CSV of Disaster Declarations Summaries v2 (70,599 records). File name: `DisasterDeclarationsSummaries.csv`
- **Version / vintage:** v2; last data refresh 11-10-2026 (as shown on the page)
- **Date accessed:** 11/09/2026
- **License / terms:** OpenFEMA Terms and Conditions (https://www.fema.gov/about/openfema/terms-conditions): free to use; a product must not suggest that FEMA endorses it, and must state that FEMA cannot vouch for data or analyses derived after retrieval.
- **Citation for the report:** FEMA. OpenFEMA Dataset: Disaster Declarations Summaries - v2. Retrieved from https://www.fema.gov/openfema-data-page/disaster-declarations-summaries-v2 on 11/09/2026. This product uses the FEMA OpenFEMA API, but is not endorsed by FEMA. The Federal Government or FEMA cannot vouch for the data or analyses derived from these data after the data have been retrieved from the Agency's website(s).
- **Notes:**
  - Used for: affected counties (sites).
  - Columns used by `scripts/build_case_study.py`: `disasterNumber`, `declarationType`, `fipsStateCode`, `fipsCountyCode` (to select counties); `state`, `incidentType`, `declarationTitle`, `declarationDate` (to choose the disaster).
  - Known quirks:
    - Keep `declarationType` DR only.
    - Drop `fipsCountyCode` 000 (statewide declarations).
    - One county appears several times per disaster.
    - Keep FIPS codes as text.

---

## 2. U.S. Census Bureau county population estimates

- **Title:** County Population Totals and Components of Change: 2020-2025 (`CO-EST2025-ALLDATA`)
- **Publisher:** U.S. Census Bureau
- **Page URL:** https://www.census.gov/data/tables/time-series/demo/popest/2020s-counties-total.html
- **File(s) downloaded:**
  - `co-est2025-alldata.csv` (data)
  - `CO-EST2025-ALLDATA.pdf` (file layout)
- **Version / vintage:** "Vintage 2025, released March 2026."
- **Date accessed:** 11/09/2026
- **License / terms:** U.S. federal government work, public domain (17 U.S.C. § 105); the Census Bureau asks to be credited as the source.
- **Citation for the report:** U.S. Census Bureau, Population Division. County Population Totals and Components of Change: 2020-2025 (CO-EST2025-ALLDATA), Vintage 2025. Released March 2026. https://www.census.gov/data/tables/time-series/demo/popest/2020s-counties-total.html. Accessed 11/09/2026.
- **Notes:**
  - Used for: demand. Case study rule: ceil(population / 1,000) kits, i.e. 1 kit per 1,000 residents and the whole county counted as affected (see section 7).
  - Columns used: `SUMLEV` (keep 050), `STATE`, `COUNTY`, `STNAME`, `CTYNAME`, `POPESTIMATE2025`.
  - Known quirks: latin-1 encoding (accented county names).

---

## 3. CDC/ATSDR Social Vulnerability Index (SVI), county level

- **Title:** CDC/ATSDR Social Vulnerability Index 2022 Database, U.S. (counties)
- **Publisher:** CDC/ATSDR
- **Page URL:** atsdr.cdc.gov/place-health/php/svi/svi-data-documentation-download.html
- **File(s) downloaded:**
  - CSV: Year 2022, Geography United States, Geography Type Counties. File name: `SVI_2022_US_COUNTY.csv`
  - 2022 documentation PDF. File name: `SVI2022Documentation_ZCTA.pdf` (note: this is the ZCTA documentation; the county file uses the same `RPL_THEMES` definition, but the county documentation PDF should be downloaded for the column dictionary)
- **Version / vintage:** 2022
- **Date accessed:** 11/09/2026
- **License / terms:** U.S. federal government work, public domain; CDC/ATSDR asks users to cite the database as below.
- **Citation for the report:** Centers for Disease Control and Prevention/Agency for Toxic Substances and Disease Registry/Geospatial Research, Analysis, and Services Program. CDC/ATSDR Social Vulnerability Index 2022 Database U.S. https://www.atsdr.cdc.gov/place-health/php/svi/svi-data-documentation-download.html. Accessed 11/09/2026. (Method: Flanagan et al. 2011, the proposal's reference [8].)
- **Notes:**
  - Used for: urgency weights.
  - Columns used: `STCNTY` (5-digit county FIPS) and `RPL_THEMES` (overall SVI percentile, 0-1; `-999` = missing).
  - Known quirks:
    - Don't open in Excel: it drops leading zeros in FIPS codes.
    - Hosting has changed before, so download early.

---

## 4. HIFLD OPEN Hospitals (DataLumos archive)

- **Title:** HIFLD OPEN Hospitals
- **Publisher:** Oak Ridge National Laboratory, and United States Department of Homeland Security; distributed by Inter-university Consortium for Political and Social Research (ICPSR), Ann Arbor, MI
- **Page URL:** https://www.datalumos.org/datalumos/project/239108/version/V1/view
- **File(s) downloaded:**
  - `hospitals-3-geojson.zip` (GeoJSON)
  - `metadata.xml`
- **Version / vintage:** V1, distributed 2025-10-22
- **Date accessed:** 11/09/2026
- **License / terms:** `metadata.xml` states "None (Public Use)" and "Public Domain Information" (HIFLD Open); the distributor assumes no liability for misuse.
- **Citation for the report:**
  Oak Ridge National Laboratory, and United States Department of Homeland Security. HIFLD OPEN Hospitals. Ann Arbor, MI: Inter-university Consortium for Political and Social Research [distributor], 2025-10-22. https://doi.org/10.3886/E239108V1
- **Notes:**
  - Used for: depot locations; supply is assumed (e.g. proportional to hospital beds).
  - Columns used: `ID`, `NAME`, `COUNTYFIPS`, `STATUS`, `TYPE`, `BEDS`, `LATITUDE`, `LONGITUDE`.
    - `TYPE`: only `GENERAL ACUTE CARE` hospitals become depots (section 7).
  - Known quirks:
    - The original HIFLD Open site was deactivated on August 26, 2025, which is why we use the archive.
    - The GeoJSON *geometry* is in Web Mercator metres (e.g. `[-9628529.2, 3671223.7]`), not degrees; use the `LATITUDE` / `LONGITUDE` properties instead.
    - `BEDS` uses `-999` as a placeholder for unknown; those hospitals are dropped.
    - `STATUS` is `OPEN` or `CLOSED`; closed hospitals are dropped.
    - Hosting has changed before, so download early.
  - Fire/EMS stations were considered as extra depots but are not used: hospitals alone give one depot in 45 of the 51 counties.

---

## 5. Road network

- **Title:** OpenStreetMap road data for Florida, downloaded with OSMnx (replaces the planned DIMACS 9th Challenge `USA-road-d.FLA`)
- **Publisher:** OpenStreetMap contributors, through the Overpass API; downloaded with OSMnx (Boeing, G. 2017/2025)
- **Page URL:** https://www.openstreetmap.org/ , https://osmnx.readthedocs.io/
- **File(s) downloaded:** one Overpass response (cached in `data/raw/osm_cache/`, git-ignored, about 150 MB); exported as `case_study/milton/roads.gr` (1.5 MB) and `roads.co` (1.4 MB)
- **Version / vintage:** OpenStreetMap data as of the download date; OSMnx 2.2.0, networkx 3.7
- **Date accessed:** 11/30/2026 (the DIMACS server was tried on 11/09/2026 and returned a 236-byte error page over http and https)
- **License / terms:** Open Database License (ODbL) 1.0. Attribution: © OpenStreetMap contributors
- **Citation for the report:** OpenStreetMap contributors (2026). Planet dump retrieved from https://planet.openstreetmap.org. Boeing, G. (2025). Modeling and Analyzing Urban Networks and Amenities with OSMnx. Geographical Analysis.
- **Notes:**
  - Built by `scripts/build_road_network.py` in DIMACS `.gr`/`.co` format, so the C++ reader (`DimacsGraphReader`) takes the same format the DIMACS files use.
  - Region: bounding box of the 51 Milton counties and 45 depots plus 0.2°: S 24.381, W -83.839, N 30.853, E -79.928 (peninsular Florida).
  - Roads: `highway` = motorway, trunk, primary, secondary and their `_link` ramps; one Overpass query (`max_query_area_size` raised so OSMnx does not split the box into ~100 slow queries).
  - Graph: OSMnx simplified (junctions and dead ends only), then the largest strongly connected component: 55,156 of 57,550 nodes, 94,476 arcs. Every node can reach every other, so a snapped site is never stranded.
  - Travel time: OSMnx edge speeds (OSM `maxspeed` where tagged, otherwise the mean of that highway type), rounded to whole seconds (≥ 1); of two arcs u → v the faster is kept.
  - Known quirks: most of Florida's primary and trunk roads are divided highways mapped as two one-way carriageways (84% of primary and 90% of trunk ways are one-way), so only 19% of arcs have a reverse arc and closing a divided highway means closing both carriageways. Minor roads are left out, so county centres and hospitals are connected to their nearest node by an "access" leg at 30 km/h.

---

## 6. Census Gazetteer Files: Counties (national)

- **Title:** 2026 National Counties Gazetteer File
- **Publisher:** U.S. Census Bureau
- **Page URL:** https://www.census.gov/geographies/reference-files/2026/geo/gazetter-file.html
- **File(s) downloaded:**
  - `2026_Gaz_counties_national.zip` (from https://www2.census.gov/geo/docs/maps-data/data/gazetteer/2026_Gazetteer/2026_Gaz_counties_national.zip)
  - Inside the zip: `2026_Gaz_counties_national.txt` (confirmed; the script reads it straight from the zip)
- **Version / vintage:** 2026
- **Date accessed:** 11/09/2026
- **License / terms:** U.S. federal government work, public domain (17 U.S.C. § 105).
- **Citation for the report:** U.S. Census Bureau. 2026 National Counties Gazetteer File. https://www.census.gov/geographies/reference-files/2026/geo/gazetter-file.html. Accessed 11/09/2026.
- **Notes:**
  - Used for: county latitude/longitude for sites.
  - Columns used: `GEOID` (5-digit county FIPS), `NAME`, `INTPTLAT`, `INTPTLONG`.
  - Known quirks:
    - Pipe-separated (`|`), not comma-separated (checked in the 2026 file).
    - Read `GEOID` as text so leading zeros survive.
    - Strip whitespace from column names (the last header can have trailing spaces).
    - The Census page notes some records contain special characters (e.g. accented county names), so check the file encoding when loading.
---

## 7. Case study: Hurricane Milton (DR-4834), derived data and assumptions

Built by `scripts/build_case_study.py` (Python standard library only) from
sources 1, 2, 3, 4 and 6. Output, committed because it is small:
`data/case_study/milton/` (default scenario) and
`data/case_study/milton/sensitivity/rho<r>_dl<d>/` (9 variants).

Regenerate (raw files in `data/raw/`):

```bash
python scripts/build_case_study.py --disaster 4834 --out data/case_study/milton
```

### Why Milton

Among Florida hurricane major-disaster declarations (DR only) in the FEMA
file, DR-4834 (declared 2024-10-11, 51 counties) is recent and mid-sized:
large enough for the methods to differ, small enough for every method to run
in milliseconds. Alternatives listed at the time: Isaias DR-4955 (2026, 15
counties), Helene DR-4828 (47), Idalia DR-4734 (49), Nicole DR-4680 (61),
Ian DR-4673 (67).

### Rules (every assumption)

| Quantity | Rule | Source |
|----------|------|--------|
| Sites | every county listed in DR-4834 (`declarationType` = DR, `fipsCountyCode` ≠ 000), one site per county; id = 5-digit county FIPS | FEMA |
| Site name | `CTYNAME` | Census |
| Demand | ceil(`POPESTIMATE2025` / 1,000): **1 kit per 1,000 residents**, whole population counted as affected | Census |
| Urgency | 1 + 9 × `RPL_THEMES` (overall SVI percentile, 0-1), so urgency is in **[1, 10]** and always > 0 | SVI |
| Missing SVI | a county with `RPL_THEMES` = -999 gets the **median urgency** of the affected counties that have SVI | SVI |
| Site location | county internal point `INTPTLAT`, `INTPTLONG` | Gazetteer |
| Depots | HIFLD hospitals in the affected counties that are `OPEN`, have a known bed count (`BEDS` > 0; -999 and other placeholders dropped) and have `TYPE` = `GENERAL ACUTE CARE` (psychiatric, rehabilitation, long-term care, military, children's, special and `NOT AVAILABLE` dropped, so bed counts reflect hospitals that serve the general public); in each county **only the hospital with the most beds** (tie: lower HIFLD `ID`); depot ids 1..m in county-FIPS order | HIFLD |
| Supply | total supply = round(**ρ** × total demand), split across depots **in proportion to beds** with largest-remainder rounding so the parts add up exactly. Default **ρ = 0.5** | assumption |
| Travel time | straight-line (haversine, Earth radius 6371.0088 km) distance from the county internal point to the hospital, divided by **50 km/h** | assumption |
| Link | depot → site exists if travel time ≤ **deadline**. Default **120 minutes** | assumption |
| Link capacity | the site's demand (never binds) | assumption |
| Sensitivity set | ρ ∈ {0.3, 0.5, 0.9} × deadline ∈ {60, 120, 240} minutes; everything else unchanged | assumption |

`links.csv` keeps the three columns the loader reads; each folder also has
`links_detail.csv` (`depotId,siteId,distance_km,travel_minutes`) so the travel
time of every link can be checked.

### What the script logged (DR-4834)

| Count | Value |
|-------|-------|
| Affected counties (sites) | 51 |
| Counties with missing SVI (given the median urgency) | 0 |
| Hospitals in the affected counties | 337 |
| Not open (dropped) | 4 |
| Open but unknown or placeholder beds (dropped) | 6 |
| Open with known beds but not general acute care (dropped) | 124 |
| &nbsp;&nbsp;of which psychiatric / rehabilitation / long-term care / not available / military / children's / special | 45 / 33 / 18 / 11 / 8 / 6 / 3 |
| Affected counties without a usable hospital | 6 |
| Depots | 45 |
| Total demand | 21,881 kits |
| Total supply (ρ = 0.5) | 10,940 kits |
| Links (deadline 120 min) | 405 |
| Sites with no depot within 120 min | 0 |

Sensitivity set (supply depends only on ρ, links only on the deadline):

| Deadline | Links | Sites with no depot within the deadline |
|----------|-------|-----------------------------------------|
| 60 min | 133 | 3 |
| 120 min | 405 | 0 |
| 240 min | 1,152 | 0 |

| ρ | Total supply |
|---|--------------|
| 0.3 | 6,564 |
| 0.5 | 10,940 |
| 0.9 | 19,693 |

### Limitations of these assumptions

- **Straight-line travel**: real road distances are longer and water (bays,
  the Gulf) is crossed in a straight line. This applies to `links.csv` and
  the sensitivity results; the web app uses Dijkstra on the OpenStreetMap
  road network (section 5) instead.
- **Hospitals as depots, beds as stock**: hospitals stand in for relief
  depots, and bed count is only a proxy for how much a site could hold. Only
  general acute care hospitals are used, so specialised hospitals (e.g. a
  large state psychiatric hospital) no longer take big shares of supply.
- **One depot per county**: the largest hospital only; counties without a
  usable hospital have no depot but are still served from neighbours.
- **Whole-county demand**: every resident counts as affected; there is no
  damage or evacuation data.
- **A1 depot order**: `links.csv` has no travel-time column, so A1 tries a
  county's depots in id order, not nearest first.
