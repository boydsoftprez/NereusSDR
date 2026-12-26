#!/usr/bin/env python3
# NereusSDR for iOS: copies a result bundle's exported pictures out under the names their tests gave them
# SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
"""Usage: name-pictures.py <exported attachments> <folder to fill>

The first is what `xcrun xcresulttool export attachments` wrote: files named
by id, and manifest.json with each test's own name for its attachments. A
name kept twice gets a number; anything that is not a picture is left.
"""

import json
import pathlib
import re
import shutil
import sys


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    source, target = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    target.mkdir(parents=True, exist_ok=True)
    kept = 0
    for test in json.loads((source / "manifest.json").read_text(encoding="utf-8")):
        for item in test.get("attachments", []):
            file = source / item["exportedFileName"]
            if file.suffix.lower() not in (".png", ".jpg", ".jpeg", ".heic") or not file.is_file():
                continue
            # "ipad-setup_0_<uuid>.png": the name, then the bundle's own ending.
            name = pathlib.Path(item.get("suggestedHumanReadableName") or file.name).stem
            name = re.sub(r"_\d+_[0-9A-Fa-f-]{36}$", "", name)
            name = re.sub(r"[^A-Za-z0-9._-]+", "-", name).strip("-") or "picture"
            copy, number = target / (name + file.suffix), 1
            while copy.exists():
                number += 1
                copy = target / f"{name}-{number}{file.suffix}"
            shutil.copyfile(file, copy)
            kept += 1
    print(f"{kept} pictures in {target}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
