#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Write invented.adi and identity-cases.json beside this file.

Every contact is invented. Each callsign has a real prefix, so its country can
be worked out, and a suffix from QRA to QUZ. Those are Q signals, which are not
given out as callsign suffixes, so no callsign here should belong to anyone. Names,
places and comments are made up.

    python3 tests/data/logbook/make_invented_log.py           write both files
    python3 tests/data/logbook/make_invented_log.py --check   fail if either differs
    python3 tests/data/logbook/make_invented_log.py --contacts 100000 --out large.adi
                                                              write only a log of that size, for logbook_bench

The output is the same on every run. The identities are computed here by Python's
own uuid module, so they check the C++ and Swift versions independently.
"""

import argparse
import json
import sys
import uuid
from datetime import datetime, timedelta
from pathlib import Path

HERE = Path(__file__).resolve().parent
NAMESPACE = uuid.UUID("7a0c3a0e-6f0b-5d1c-9b1e-4e6572657573")
COUNT = 200

# prefix with its digit, country as other loggers write it, grid field and square, state
PLACES = [
    ("W1", "United States", "FN42", "MA"), ("K4", "United States", "EM73", "GA"),
    ("N5", "United States", "EM12", "TX"), ("W6", "United States", "DM04", "CA"),
    ("K7", "United States", "CN87", "WA"), ("W9", "United States", "EN52", "IL"),
    ("VE3", "Canada", "FN03", "ON"), ("VE7", "Canada", "CN89", "BC"),
    ("DL1", "Fed. Rep. of Germany", "JO62", ""), ("G4", "England", "IO91", ""),
    ("GM3", "Scotland", "IO85", ""), ("F5", "France", "JN18", ""),
    ("I2", "Italy", "JN45", ""), ("IT9", "Sicily", "JM68", ""),
    ("EA8", "Canary Islands", "IL18", ""), ("OH2", "Finland", "KP20", ""),
    ("SP5", "Poland", "KO02", ""), ("UR5", "Ukraine", "KO50", ""),
    ("JA1", "Japan", "PM95", ""), ("VK2", "Australia", "QF56", ""),
    ("ZL2", "New Zealand", "RE78", ""), ("PY2", "Brazil", "GG66", ""),
    ("LU4", "Argentina", "GF05", ""), ("ZS6", "South Africa", "KG33", ""),
    ("KH6", "Hawaii", "BL11", "HI"),
]
# band, phone, CW and FT8 frequencies in MHz
BANDS = [
    ("80m", "3.790000", "3.512000", "3.573000"), ("40m", "7.185000", "7.012000", "7.074000"),
    ("20m", "14.225000", "14.021500", "14.074000"), ("15m", "21.295000", "21.021000", "21.074000"),
    ("10m", "28.485000", "28.015000", "28.074000"), ("6m", "50.135000", "50.090000", "50.313000"),
]
NAMES = ["Alma", "Bruno", "Celia", "Dov", "Enid", "Felix", "Greta", "Hugo"]
TOWNS = ["Sampletown", "Testville", "Mockford", "Placeholder Bay", "Example Hill"]
OTHER_SCRIPTS = [
    ("Мария", "Примерск"), ("さくら", "見本町"), ("Ελένη", "Δοκιμή"), ("نور", "مدينة تجريبية"),
    ("Jürgen", "Musterstädtchen"), ("Łucja", "Przykładów"), ("민준", "견본시"), ("小明", "示例镇"),
]
START = datetime(2021, 1, 9, 14, 3, 20)
# A log of any other size runs from here to the end of 2026, whatever its size.
LARGE_START = datetime(2002, 1, 9, 14, 3, 20)
LARGE_SECONDS = int((datetime(2026, 12, 20) - LARGE_START).total_seconds())


def field(name, value):
    """One ADIF field. The length counts bytes."""
    return "<%s:%d>%s " % (name, len(value.encode("utf-8")), value)


def contact(n):
    prefix, country, square, state = PLACES[n % len(PLACES)]
    call = "%sQ%s%s" % (prefix, "RSTU"[n % 4], chr(ord("A") + (n * 7) % 26))
    when = START + timedelta(days=9 * n, minutes=37 * n, seconds=13 * n)
    band, phone, cw, digital = BANDS[(n * 5 + n // 6) % len(BANDS)]
    kind = n % 5
    mode, submode, freq, report = {
        0: ("SSB", "LSB" if band in ("80m", "40m") else "USB", phone, "59"),
        1: ("CW", "", cw, "599"),
        2: ("FT8", "", digital, "-10"),
        3: ("MFSK", "FT4", digital, "-07"),
        4: ("FM" if band in ("10m", "6m") else "SSB", "", phone, "59"),
    }[kind]
    name, town = NAMES[n % len(NAMES)], TOWNS[n % len(TOWNS)]
    if n % 12 == 5:
        name, town = OTHER_SCRIPTS[(n // 12) % len(OTHER_SCRIPTS)]

    fields = [("CALL", call), ("QSO_DATE", when.strftime("%Y%m%d")), ("TIME_ON", when.strftime("%H%M%S"))]
    if n != 17:  # one contact was logged with no frequency
        fields.append(("FREQ", freq))
    fields += [("BAND", band), ("MODE", mode)]
    if submode:
        fields.append(("SUBMODE", submode))
    fields += [("RST_SENT", report), ("RST_RCVD", report)]
    if n % 9 != 4:
        fields.append(("GRIDSQUARE", square + "%s%s" % ("ABCDEF"[n % 6], "MNOPQR"[n % 6])))
    fields.append(("MY_GRIDSQUARE", "EM85AA"))
    if n % 25 == 3:
        fields.append(("SOTA_REF", "W4C/TT-%03d" % (900 + n % 100)))
    if n % 20 == 6:
        fields += [("SIG", "POTA"), ("SIG_INFO", "US-99%03d" % n)]
    if n % 40 == 9:
        fields += [("SIG", "WWFF"), ("SIG_INFO", "KFF-99%02d" % (n % 100))]
    fields += [("NAME", name), ("QTH", town)]
    if n % 3 != 1:
        fields.append(("COUNTRY", country))
    if n % 4 == 0:
        fields.append(("COMMENT", "Invented contact %d" % (n + 1)))
    if n % 2 == 0:
        fields.append(("TX_PWR", "100"))
    if state:
        fields.append(("STATE", state))
    if n % 6 == 0:
        fields.append(("LOTW_QSL_RCVD", "Y"))
    if n % 10 == 2:
        fields.append(("QSL_RCVD", "Y"))
    if n % 14 == 7:
        fields.append(("EQSL_QSL_RCVD", "Y"))
    if n % 30 == 11:
        fields += [("CONTEST_ID", "CQ-WW-SSB"), ("SRX", "14"), ("STX", str(n))]
    if n % 8 == 3:  # fields no version of this program has ever known
        fields += [("APP_INVENTEDLOG_SHELF", "row %d <top>" % n), ("APP_INVENTEDLOG_EMPTY", "")]
    return fields


def large(n, count):
    """Contact n of a large log: the same mixture, by ten times as many stations and closer together."""
    fields = dict(contact(n))
    prefix = PLACES[n % len(PLACES)][0]
    fields["CALL"] = "%s%d%s" % (prefix[:-1], (n // 104) % 10, contact(n)[0][1][len(prefix):])
    when = LARGE_START + timedelta(seconds=n * LARGE_SECONDS // count)
    fields["QSO_DATE"], fields["TIME_ON"] = when.strftime("%Y%m%d"), when.strftime("%H%M%S")
    if fields.get("SIG") == "POTA":
        fields["SIG_INFO"] = "US-99%03d" % (n % 1000)
    return list(fields.items())


def contacts():
    out = [contact(n) for n in range(COUNT)]
    # Two contacts that differ by one character of the comment and nothing else.
    twin = [f for f in out[120] if f[0] != "COMMENT"]
    out[120] = twin + [("COMMENT", "Invented twin A")]
    out[121] = twin + [("COMMENT", "Invented twin B")]
    return out


def record(fields):
    return "".join(field(name, value) for name, value in fields) + "<EOR>"


HEADER = "Invented contacts for tests. Nobody here is real.\n<ADIF_VER:5>3.1.4 <EOH>\n"


def build():
    records = [record(c) for c in contacts()]
    adi = (HEADER + "\n".join(records) + "\n").encode("utf-8")
    cases = []
    chosen = [
        ("a plain contact", records[0]),
        ("no frequency", records[17]),
        ("Cyrillic name", records[5]),
        ("Arabic name", records[41]),
        ("Japanese name", records[17 + 12 * 8]),
        ("unknown fields, one of them empty", records[3]),
        ("twin A", records[120]),
        ("twin B", records[121]),
        ("lower case tags and no space before the end", "<call:6>K1QRAA<qso_date:8>20240229<time_on:4>2359<eor>"),
        ("line breaks inside a comment", record([("CALL", "G4QSZ"), ("QSO_DATE", "20250101"), ("TIME_ON", "000000"),
                                                 ("COMMENT", "first line\r\nsecond line")])),
    ]
    for why, adif in chosen:
        uid = uuid.uuid5(NAMESPACE, adif)
        cases.append({"why": why, "adif": adif, "uid": str(uid)})
    identity = {"namespace": str(NAMESPACE), "cases": cases}
    text = json.dumps(identity, ensure_ascii=False, indent=2) + "\n"
    return {"invented.adi": adi, "identity-cases.json": text.encode("utf-8")}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--contacts", type=int)
    parser.add_argument("--out", type=Path)
    asked = parser.parse_args()
    if (asked.contacts is None) != (asked.out is None):
        parser.error("--contacts and --out go together")
    if asked.contacts is not None:
        with open(asked.out, "wb") as out:
            out.write(HEADER.encode("utf-8"))
            for n in range(asked.contacts):
                out.write((record(large(n, asked.contacts)) + "\n").encode("utf-8"))
        return 0
    wrong = 0
    for name, data in build().items():
        path = HERE / name
        if asked.check:
            if not path.exists() or path.read_bytes() != data:
                print("%s is not what this script writes" % name)
                wrong = 1
        else:
            path.write_bytes(data)
    return wrong


if __name__ == "__main__":
    sys.exit(main())
