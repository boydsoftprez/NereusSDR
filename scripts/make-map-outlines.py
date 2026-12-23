#!/usr/bin/env python3
"""Make resources/maps/land.json and states.json from Natural Earth.

Natural Earth (https://www.naturalearthdata.com) is in the public domain. The
two archives come from https://naciscdn.org/naturalearth/110m/:

  physical/ne_110m_land.zip                       version 4.1.0
  cultural/ne_110m_admin_1_states_provinces.zip   version 5.1.1

Each output is a JSON array of rings, and a ring an array of [longitude,
latitude] in degrees, + east and + north, to 2 decimals. A ring ends where it
starts. The desktop and the iPhone app read the same two files.

Usage:
  python3 scripts/make-map-outlines.py LAND_ZIP STATES_ZIP [--out DIR]

Needs nothing but Python. An archive that is not the one below is refused.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import struct
import sys
import zipfile
from pathlib import Path

SHA256 = {
    "ne_110m_land": "1926c621afd6ac67c3f36639bb1236134a48d82226dc675d3e3df53d02d2a3de",
    "ne_110m_admin_1_states_provinces": "82f8e4db91152e98884c00704de31be618d8bd8c84dade2123e72e948d74e195",
}
LIMIT_BYTES = 400_000
POLYGON = 5


def rings(shp: bytes) -> list[list[list[float]]]:
    """The rings of a polygon shapefile (ESRI Shapefile Technical Description, 1998)."""
    if struct.unpack(">i", shp[:4])[0] != 9994 or struct.unpack("<i", shp[32:36])[0] != POLYGON:
        raise ValueError("not a polygon shapefile")
    out = []
    at = 100
    while at < len(shp):
        length = struct.unpack(">i", shp[at + 4:at + 8])[0] * 2
        body = shp[at + 8:at + 8 + length]
        at += 8 + length
        if struct.unpack("<i", body[:4])[0] != POLYGON:
            continue
        parts, points = struct.unpack("<2i", body[36:44])
        starts = list(struct.unpack(f"<{parts}i", body[44:44 + 4 * parts])) + [points]
        numbers = struct.unpack(f"<{2 * points}d", body[44 + 4 * parts:44 + 4 * parts + 16 * points])
        for first, last in zip(starts, starts[1:]):
            ring: list[list[float]] = []
            for i in range(first, last):
                point = [round(numbers[2 * i], 2) + 0.0, round(numbers[2 * i + 1], 2) + 0.0]
                if not ring or ring[-1] != point:
                    ring.append(point)
            if len(ring) >= 4:
                out.append(ring)
    return out


def read(archive: Path, name: str) -> list[list[list[float]]]:
    data = archive.read_bytes()
    if hashlib.sha256(data).hexdigest() != SHA256[name]:
        raise ValueError(f"{archive} is not the {name} archive this was written for")
    with zipfile.ZipFile(archive) as files:
        return rings(files.read(name + ".shp"))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("land", type=Path)
    parser.add_argument("states", type=Path)
    parser.add_argument("--out", type=Path, default=Path(__file__).resolve().parent.parent / "resources" / "maps")
    args = parser.parse_args()
    try:
        made = {"land.json": read(args.land, "ne_110m_land"),
                "states.json": read(args.states, "ne_110m_admin_1_states_provinces")}
    except (OSError, ValueError, KeyError) as problem:
        print(problem, file=sys.stderr)
        return 1
    texts = {name: json.dumps(found, separators=(",", ":")) + "\n" for name, found in made.items()}
    total = sum(len(text) for text in texts.values())
    if total >= LIMIT_BYTES:
        print(f"{total} bytes is more than the {LIMIT_BYTES} the app may carry", file=sys.stderr)
        return 1
    args.out.mkdir(parents=True, exist_ok=True)
    for name, text in texts.items():
        (args.out / name).write_bytes(text.encode("ascii"))
        print(f"{name}: {len(made[name])} rings, {sum(map(len, made[name]))} points, {len(text)} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
