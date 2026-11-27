#!/usr/bin/env python3
#
# SPDX-FileCopyrightText: 2026 Rob Prouse
#
# SPDX-License-Identifier: MIT
"""Generates src/model/locations_data.cpp: every forecast location the app offers.

    python tools/gen_locations.py

Sources (no API keys needed):
  Canada  - the curated list below (points inside Avalanche Canada forecast regions).
  US      - avalanche.org map layer: every forecast zone of every US avalanche center.
  Europe  - EAWS bulletins archived on static.avalanche.report: every micro-region that got a
            bulletin on any of SAMPLE_DATES (mid-season dates, so services that are quiet early
            in the season are still found), named from regions.avalanches.org. For each bulletin
            service the script records which language files it publishes.

Re-run it each season to pick up new zones, regions, services and languages. Takes a few
minutes: it makes several hundred small requests.
"""

import datetime
import json
import sys
import urllib.error
import urllib.request
from pathlib import Path

USER_AGENT = "avalanche-forecast-location-generator/1.0"
EAWS = "https://static.avalanche.report/eaws_bulletins"
US_MAP_LAYER = "https://api.avalanche.org/v2/public/products/map-layer"
US_PRODUCT = "https://api.avalanche.org/v2/public/product?type=forecast&center_id={center}&zone_id={zone}"
REGION_NAMES = "https://regions.avalanches.org/micro-regions_names/en.json"

# Mid-season dates from the last full season, plus today (added at run time).
SAMPLE_DATES = ["2026-01-10", "2026-01-25", "2026-02-10", "2026-02-25", "2026-03-10", "2026-03-25", "2026-04-10"]

# Language files a service may publish next to its plain file: <date>-<service>.<lang>.json
CANDIDATE_LANGUAGES = ["en", "de", "fr", "it", "es", "ca", "oc", "sl", "pl", "sk", "cs", "nb", "sv", "fi", "ro", "is"]

# The language people in the country read; the default when a service offers it.
COUNTRY_LANGUAGE = {
    "AD": "ca", "AT": "de", "CH": "de", "CZ": "cs", "DE": "de", "ES": "es", "FI": "fi", "FR": "fr",
    "GB": "en", "IS": "is", "IT": "it", "NO": "nb", "PL": "pl", "RO": "ro", "SE": "sv", "SI": "sl",
    "SK": "sk", "UA": "uk",
}
# Services whose plain file is untagged and not in the country language.
SERVICE_LANGUAGE = {"ES-CT": "ca"}

# Canada: a curated point inside each forecast region (and a few extra towns). Avalanche Canada
# serves English and French; Quebec defaults to French.
CANADA = [
    ("Banff, AB", 51.1784, -115.5708), ("Bell 2, BC", 56.7500, -129.7900),
    ("Blue River, BC", 52.1072, -119.3014), ("Canmore, AB", 51.1000, -115.4200),
    ("Chic-Chocs, QC", 48.9500, -66.1000), ("Coquihalla, BC", 49.5960, -121.0950),
    ("Corner Brook, NL", 48.9500, -57.9500), ("Crowsnest Pass, AB", 49.6352, -114.4950),
    ("Duffey Lake, BC", 50.4060, -122.4000), ("Elkford, BC", 50.0230, -114.9219),
    ("Fernie, BC", 49.5040, -115.0631), ("Field, BC", 51.3956, -116.4867),
    ("Golden, BC", 51.2500, -117.1000), ("Gros Morne, NL", 49.6000, -57.7500),
    ("Haines Pass, BC", 59.6500, -136.5000), ("Invermere, BC", 50.5065, -116.0291),
    ("Jasper, AB", 52.8737, -118.0814), ("Kananaskis, AB", 50.8000, -115.1500),
    ("Kaslo, BC", 49.9130, -116.9120), ("Kicking Horse, BC", 51.2973, -117.0479),
    ("Kimberley, BC", 49.6697, -115.9776), ("Kootenay Pass, BC", 49.0580, -117.0400),
    ("Lake Louise, AB", 51.4254, -116.1773), ("Manning Park, BC", 49.0646, -120.7846),
    ("McBride, BC", 53.3000, -120.1700), ("Mt Washington, BC", 49.7465, -125.2969),
    ("Nelson, BC", 49.4928, -117.2948), ("North Shore, BC", 49.3960, -123.2040),
    ("Pemberton, BC", 50.3192, -122.8027), ("Pine Pass, BC", 55.4000, -122.6500),
    ("Revelstoke, BC", 50.9981, -118.1957), ("Rogers Pass, BC", 51.3010, -117.5170),
    ("Rossland, BC", 49.0781, -117.8000), ("Silver Star, BC", 50.3597, -119.0606),
    ("Smithers, BC", 54.7824, -127.1686), ("Squamish, BC", 49.8000, -123.0500),
    ("Stewart, BC", 55.9383, -129.9887), ("Sun Peaks, BC", 50.8836, -119.8857),
    ("Terrace, BC", 54.5163, -128.6032), ("Tumbler Ridge, BC", 55.0000, -121.2000),
    ("Waterton, AB", 49.0505, -113.9140), ("Wells, BC", 53.1039, -121.5650),
    ("Whistler, BC", 50.1163, -122.9574), ("White Pass, BC", 59.7000, -135.0500),
]


def fetch(url, cache={}):
    if url in cache:
        return cache[url]
    request = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    try:
        with urllib.request.urlopen(request, timeout=60) as response:
            body = response.read()
    except urllib.error.HTTPError as error:
        if error.code in (403, 404):
            body = None
        else:
            raise
    cache[url] = body
    return body


def fetch_json(url):
    body = fetch(url)
    return json.loads(body) if body else None


def c_string(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def canada_locations():
    return [
        {"country": "CA", "provider": "avcan", "service": "", "region": "", "name": name,
         "lat": lat, "lon": lon, "languages": "fr,en" if name.endswith(", QC") else "en,fr"}
        for name, lat, lon in CANADA
    ]


def us_locations():
    layer = fetch_json(US_MAP_LAYER)
    locations = []
    for feature in layer["features"]:
        properties = feature["properties"]
        center = properties["center_id"]
        state = properties.get("state") or ""
        zones = [(feature["id"], properties["name"].strip())]
        if zones[0][1] == f"{center} zone":
            # CAIC maps groups of zones that share a forecast (regrouped as conditions change).
            # List the named zones inside the group instead; each can be queried on its own.
            # A name covering several zone ids keeps the lowest id.
            product = fetch_json(US_PRODUCT.format(center=center, zone=feature["id"]))
            zones = sorted((zone["id"], zone["name"].strip()) for zone in product.get("forecast_zone") or [])
        for zone_id, name in zones:
            if state:
                name += ", " + state
            locations.append({"country": "US", "provider": "avorg", "service": center,
                              "region": str(zone_id), "name": name, "lat": 0, "lon": 0, "languages": "en"})
    # One entry per name within a center (CAIC zone pieces, and a zone listed by two groups).
    unique = {}
    for location in locations:
        key = (location["service"], location["name"])
        if key not in unique or int(location["region"]) < int(unique[key]["region"]):
            unique[key] = location
    return list(unique.values())


def service_for(region_id, date):
    """Longest prefix of the region id that has a bulletin file on that date, e.g.
    AT-07-14 -> AT-07, IT-32-BZ-05-03 -> IT-32-BZ, CH-4115 -> CH."""
    parts = region_id.split("-")
    for length in range(len(parts) - 1, 0, -1):
        candidate = "-".join(parts[:length])
        if fetch(f"{EAWS}/{date}/{date}-{candidate}.json"):
            return candidate
    return None


def plain_language(service, date):
    data = fetch_json(f"{EAWS}/{date}/{date}-{service}.json")
    tagged = None
    for bulletin in (data or {}).get("bulletins", []):
        tagged = bulletin.get("lang") or tagged
    if tagged:
        return tagged
    return SERVICE_LANGUAGE.get(service) or COUNTRY_LANGUAGE.get(service.split("-")[0], "en")


def europe_locations():
    names = fetch_json(REGION_NAMES)
    regions = {}  # region id -> date it had a bulletin
    for date in SAMPLE_DATES:
        ratings = fetch_json(f"{EAWS}/{date}/{date}.ratings.json")
        if not ratings:
            print(f"  no ratings for {date}", file=sys.stderr)
            continue
        for key in ratings.get("maxDangerRatings", {}):
            regions.setdefault(key.split(":")[0], date)
    print(f"  {len(regions)} European regions with bulletins", file=sys.stderr)

    services = {}  # service -> date seen
    region_service = {}
    for region_id, date in sorted(regions.items()):
        # Always probe longest-first: ES-CT-L-01 belongs to ES-CT-L, not ES-CT.
        service = service_for(region_id, date)
        if service is None:
            print(f"  no bulletin service found for {region_id}", file=sys.stderr)
            continue
        services.setdefault(service, date)
        region_service[region_id] = service

    service_languages = {}
    for service, date in sorted(services.items()):
        country = service.split("-")[0]
        found = [lang for lang in CANDIDATE_LANGUAGES if fetch(f"{EAWS}/{date}/{date}-{service}.{lang}.json")]
        plain = plain_language(service, date)
        available = list(dict.fromkeys(found + [plain]))
        preferred = SERVICE_LANGUAGE.get(service) or COUNTRY_LANGUAGE.get(country, "en")
        # The country's language when offered, else English (e.g. Slovenia, Poland), else the plain file's.
        default = preferred if preferred in available else ("en" if "en" in available else plain)
        ordered = [default] + [lang for lang in available if lang != default]
        service_languages[service] = ",".join(ordered)
        print(f"  {service}: {service_languages[service]}", file=sys.stderr)

    locations = []
    for region_id, service in region_service.items():
        country = region_id.split("-")[0]
        name = (names or {}).get(region_id) or region_id
        locations.append({"country": country, "provider": "eaws", "service": service, "region": region_id,
                          "name": name.strip(), "lat": 0, "lon": 0, "languages": service_languages[service]})

    # Same name twice in one country (different services or old/new ids): add the id.
    seen = {}
    for location in locations:
        seen.setdefault((location["country"], location["name"]), []).append(location)
    for duplicates in seen.values():
        if len(duplicates) > 1:
            for location in duplicates:
                location["name"] += f" ({location['region']})"
    return locations


def main():
    root = Path(__file__).resolve().parent.parent
    today = datetime.date.today().isoformat()
    if today not in SAMPLE_DATES:
        SAMPLE_DATES.append(today)

    print("Canada...", file=sys.stderr)
    locations = canada_locations()
    print("United States...", file=sys.stderr)
    locations += us_locations()
    print("Europe...", file=sys.stderr)
    locations += europe_locations()
    locations.sort(key=lambda l: (l["country"], l["name"].casefold()))

    lines = [
        "/*",
        " * SPDX-FileCopyrightText: 2026 Rob Prouse",
        " *",
        " * SPDX-License-Identifier: MIT",
        " *",
        " * GENERATED by tools/gen_locations.py - do not edit by hand; re-run the script instead.",
        f" * {len(locations)} locations, generated {today}.",
        " */",
        "",
        '#include "locations.h"',
        "",
        "namespace model {",
        "",
        "const std::vector<LocationEntry>& location_table() {",
        "    // country, provider, service, region, name, latitude, longitude, languages (default first)",
        "    static const std::vector<LocationEntry> kTable = {",
    ]
    for l in locations:
        lines.append(
            f"        {{{c_string(l['country'])}, {c_string(l['provider'])}, {c_string(l['service'])}, "
            f"{c_string(l['region'])}, {c_string(l['name'])}, {l['lat']:.4f}, {l['lon']:.4f}, "
            f"{c_string(l['languages'])}}},")
    lines += ["    };", "    return kTable;", "}", "", "} // namespace model", ""]

    out = root / "src" / "model" / "locations_data.cpp"
    out.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    counts = {}
    for l in locations:
        counts[l["country"]] = counts.get(l["country"], 0) + 1
    print(f"Wrote {out} ({len(locations)} locations): {counts}", file=sys.stderr)


if __name__ == "__main__":
    main()
