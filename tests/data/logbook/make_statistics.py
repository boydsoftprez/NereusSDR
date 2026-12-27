#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Write statistics-expected.json beside this file.

What the statistics of invented.adi must be, worked out here from the file
itself and with nothing taken from the program. Any version of NereusSDR can be
checked against it.

    python3 tests/data/logbook/make_statistics.py           write the file
    python3 tests/data/logbook/make_statistics.py --check   fail if it differs

Times are UTC. Distances are in miles, between the middles of the grid squares,
from the contact's own MY_GRIDSQUARE and from HOME where it has none.
"""

import json
import math
import re
import sys
from collections import Counter
from pathlib import Path

HERE = Path(__file__).resolve().parent
HOME = "EM85AA"
EARTH_KM = 6371.0088
KM_PER_MILE = 1.609344
EDGES = [0, 500, 1000, 2500, 5000, 7500, 10000]
# The DXCC country of each prefix in the file, by the name the logbook uses.
COUNTRIES = {
    "W1": "United States", "K4": "United States", "N5": "United States", "W6": "United States",
    "K7": "United States", "W9": "United States", "VE3": "Canada", "VE7": "Canada",
    "DL1": "Fed. Rep. of Germany", "G4": "England", "GM3": "Scotland", "F5": "France", "I2": "Italy",
    "IT9": "Italy", "EA8": "Canary Islands", "OH2": "Finland", "SP5": "Poland", "UR5": "Ukraine",
    "JA1": "Japan", "VK2": "Australia", "ZL2": "New Zealand", "PY2": "Brazil", "LU4": "Argentina",
    "ZS6": "South Africa", "KH6": "Hawaii",
}
PHONE = {"SSB", "FM", "AM"}


def contacts():
    data = (HERE / "invented.adi").read_bytes().split(b"<EOH>", 1)[1]
    out, fields, at = [], {}, 0
    tag = re.compile(rb"<([A-Za-z_]+)(?::(\d+))?>")
    while True:
        found = tag.search(data, at)
        if not found:
            return out
        name, size = found.group(1).decode().upper(), int(found.group(2) or 0)
        at = found.end() + size
        if name == "EOR":
            out.append(fields)
            fields = {}
        else:
            fields[name] = data[found.end():at].decode("utf-8")


def middle(grid):
    lon, lat = [(ord(c) - ord("A")) for c in grid[:2].upper()]
    lon, lat = lon * 20 - 180 + int(grid[2]) * 2, lat * 10 - 90 + int(grid[3])
    a, b = [(ord(c) - ord("A") + 0.5) for c in grid[4:6].upper()]
    return math.radians(lat + b / 24), math.radians(lon + a / 12)


def miles(home, grid):
    # The angle between two points, by the cosine rule.
    (lat1, lon1), (lat2, lon2) = middle(home), middle(grid)
    cosine = math.sin(lat1) * math.sin(lat2) + math.cos(lat1) * math.cos(lat2) * math.cos(lon2 - lon1)
    return math.acos(max(-1.0, min(1.0, cosine))) * EARTH_KM / KM_PER_MILE


def build():
    log = contacts()
    for c in log:
        c["day"] = "%s-%s-%s" % (c["QSO_DATE"][:4], c["QSO_DATE"][4:6], c["QSO_DATE"][6:])
        c["hour"] = str(int(c["TIME_ON"][:2]))
        c["group"] = "CW" if c["MODE"] == "CW" else "PHONE" if c["MODE"] in PHONE else "DATA"
        c["country"] = COUNTRIES[c["CALL"][: c["CALL"].index("Q")]]
        c["confirmed"] = c.get("LOTW_QSL_RCVD") == "Y" or c.get("QSL_RCVD") == "Y"
        c["miles"] = miles(c.get("MY_GRIDSQUARE", HOME), c["GRIDSQUARE"]) if "GRIDSQUARE" in c else None

    def count(name, some=log):
        return dict(sorted(Counter(c[name] for c in some).items()))

    def farthest(some):
        # The newest contact with the farthest square.
        far = max((c for c in some if c["miles"] is not None),
                  key=lambda c: (round(c["miles"], 3), c["day"], c["TIME_ON"]))
        return {"callsign": far["CALL"], "day": far["day"], "miles": round(far["miles"], 1)}

    bands = sorted({c["BAND"] for c in log}, key=lambda b: -int(b[:-1]))
    distances = []
    for low, high in zip(EDGES, EDGES[1:] + [None]):
        many = sum(1 for c in log if c["miles"] is not None and c["miles"] >= low and (high is None or c["miles"] < high))
        distances.append({"atLeast": low, "below": high, "contacts": many})
    best = max(sorted(count("day").items()), key=lambda day: day[1])
    expected = {
        "home": HOME,
        "contacts": len(log),
        "confirmed": sum(c["confirmed"] for c in log),
        "stations": len({c["CALL"] for c in log}),
        "gridSquares": len({c["GRIDSQUARE"][:4] for c in log if "GRIDSQUARE" in c}),
        "bestDay": {"day": best[0], "contacts": best[1]},
        "hours": dict(sorted(count("hour").items(), key=lambda hour: int(hour[0]))),
        "bands": {b: {"contacts": sum(c["BAND"] == b for c in log),
                      "confirmed": sum(c["BAND"] == b and c["confirmed"] for c in log)} for b in bands},
        "hoursOnBands": {b: dict(sorted(count("hour", [c for c in log if c["BAND"] == b]).items(), key=lambda h: int(h[0])))
                         for b in bands},
        "days": count("day"),
        "years": {y: {b: n for b in bands for n in [sum(c["day"][:4] == y and c["BAND"] == b for c in log)] if n}
                  for y in sorted({c["day"][:4] for c in log})},
        "modes": count("group"),
        "countries": count("country"),
        "miles": distances,
        "noDistance": sum(c["miles"] is None for c in log),
        "farthest": farthest(log),
        "farthestOnBands": {b: farthest([c for c in log if c["BAND"] == b]) for b in bands},
    }
    return (json.dumps(expected, ensure_ascii=False, indent=2) + "\n").encode("utf-8")


def main():
    path, data = HERE / "statistics-expected.json", build()
    if "--check" in sys.argv[1:]:
        if not path.exists() or path.read_bytes() != data:
            print("%s is not what this script writes" % path.name)
            return 1
    else:
        path.write_bytes(data)
    return 0


if __name__ == "__main__":
    sys.exit(main())
