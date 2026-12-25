#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Write awards.adi and awards-expected.json beside this file.

Sixty-two invented contacts, and what each of them counts for. The right-hand half
of every row below was worked out by hand from the awards' published rules and
the country file, and says why. This script only copies it and adds it up. It
knows nothing of how a program finds the answers, and no program's output was
used. Callsigns have suffixes that are Q signals, which are not given out.

    python3 tests/data/logbook/make_awards_log.py           write both files
    python3 tests/data/logbook/make_awards_log.py --check   fail if either differs
"""

import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
AWARDS = ["dxcc", "states", "cqZones", "continents", "grids", "wpx", "iota", "counties", "parks", "summits"]
STRICT = {"dxcc", "states", "cqZones"}  # Only LoTW and cards confirm these.
CONFIRMED_BY = {"L": ("LOTW_QSL_RCVD", "Y"), "C": ("QSL_RCVD", "Y"), "E": ("EQSL_QSL_RCVD", "Y"),
                "Q": ("APP_QRZLOG_STATUS", "C")}
ALSO = {award: "LCEQ" for award in AWARDS if award not in STRICT}
ALSO["continents"] = "LCE"  # eQSL confirms it, QRZ does not.
NAMES = {"L": "lotw", "C": "card", "E": "eqsl", "Q": "qrz"}
MODES = {"SSB": "PHONE", "FM": "PHONE", "CW": "CW", "FT8": "DATA", "RTTY": "DATA"}


def usa(state="", zone=5, entity="K", continent="NA", **more):
    return dict(dxcc=entity, states=state, cqZones=str(zone), continents=continent, **more)


def dx(entity, zone, continent, **more):
    return dict(dxcc=entity, cqZones=str(zone), continents=continent, **more)


# callsign, band, mode, confirmed by, fields in the file, what it counts for, why
ROWS = [
    ("W1QRA", "20m", "SSB", "L", {"GRIDSQUARE": "FN42AM", "STATE": "MA", "CNTY": "MA,Middlesex"},
     usa("MA", grids="FN42", wpx="W1", counties="MA,MIDDLESEX"), "LoTW confirms it for every award."),
    ("W1QRB", "40m", "CW", "C", {"GRIDSQUARE": "FN42", "STATE": "MA", "CNTY": "MA,Essex"},
     usa("MA", grids="FN42", wpx="W1", counties="MA,ESSEX"),
     "Massachusetts again on a second band: still one state. A card confirms it for every award."),
    ("K4QRC", "20m", "FT8", "E", {"GRIDSQUARE": "EM73", "STATE": "GA", "CNTY": "GA,Fulton"},
     usa("GA", grids="EM73", wpx="K4", counties="GA,FULTON"),
     "eQSL only: Georgia is worked and not confirmed, while the grid, prefix, county and continent are."),
    ("N5QRD", "15m", "CW", "Q", {"GRIDSQUARE": "EM12", "STATE": "TX", "CQZ": "4", "CNTY": "TX,Dallas"},
     usa("TX", 4, grids="EM12", wpx="N5", counties="TX,DALLAS"),
     "QRZ only: Texas, zone 4 and the continent are not confirmed by it, the others are."),
    ("W6QRE", "10m", "SSB", "C", {"GRIDSQUARE": "DM04", "STATE": "CA", "CQZ": "3", "CNTY": "CA,Los Angeles"},
     usa("CA", 3, grids="DM04", wpx="W6", counties="CA,LOS ANGELES"), "Paper only: confirmed for every award."),
    ("K7QRF", "20m", "SSB", "", {"GRIDSQUARE": "CN87", "STATE": "WA", "CQZ": "3"},
     usa("WA", 3, grids="CN87", wpx="K7"), "Not confirmed by anyone. No county in the record."),
    ("KL7QRG", "20m", "SSB", "L", {"GRIDSQUARE": "BP51", "STATE": "AK"},
     usa("AK", 1, "KL", grids="BP51", wpx="KL7"), "Alaska is a DXCC entity of its own and one of the 50 states. CQ zone 1."),
    ("KH6QRH", "15m", "SSB", "C", {"GRIDSQUARE": "BL11", "STATE": "HI", "IOTA": "OC-019"},
     usa("HI", 31, "KH6", "OC", grids="BL11", wpx="KH6", iota="OC-019"),
     "Hawaii is a DXCC entity of its own, in Oceania, and one of the 50 states. CQ zone 31."),
    ("W3QRI", "40m", "SSB", "L", {"GRIDSQUARE": "FM18", "STATE": "DC"},
     usa("MD", grids="FM18", wpx="W3"), "The ARRL lets the District of Columbia count as Maryland."),
    ("W3QRJ", "20m", "CW", "", {"GRIDSQUARE": "FM19", "STATE": "MD"},
     usa("MD", grids="FM19", wpx="W3"), "Maryland on 20 m is not confirmed. Line 9 confirms it on 40 m."),
    ("W1QRK/7", "20m", "CW", "L", {"GRIDSQUARE": "DM33", "STATE": "AZ", "CQZ": "3"},
     usa("AZ", 3, grids="DM33", wpx="W7"), "Portable in call area 7, which is then the prefix: W7."),
    ("W1QRL/P", "40m", "CW", "C", {"GRIDSQUARE": "FN43", "STATE": "NH", "SOTA_REF": "W1/ZZ-901"},
     usa("NH", grids="FN43", wpx="W1", summits="W1/ZZ-901"), "/P is no prefix, so W1 stands. A summit."),
    ("W2QRM/MM", "20m", "SSB", "L", {}, dict(wpx="W2"),
     "At sea it is in no country, state, zone or continent. /MM is no prefix, so W2 counts for WPX."),
    ("W4QRN", "6m", "FT8", "L", {"GRIDSQUARE": "EM85", "VUCC_GRIDS": "EM85,EM95", "STATE": "NC"},
     usa("NC", grids=["EM85", "EM95"], wpx="W4"), "On the line between two squares: one contact counts for both, each once."),
    ("K4QRO", "6m", "FT8", "", {"VUCC_GRIDS": "EM86,EM96", "STATE": "TN"},
     usa("TN", grids=["EM86", "EM96"], wpx="K4"), "Two squares with no GRIDSQUARE beside them."),
    ("W8QRQ", "80m", "SSB", "L", {"GRIDSQUARE": "EN80", "STATE": "OH", "CQZ": "4"},
     usa("OH", 4, grids="EN80", wpx="W8"), "Ohio. The record says zone 4, which goes before the country's own zone 5."),
    ("W9QRR", "80m", "CW", "", {"GRIDSQUARE": "EN52", "STATE": "IL", "CQZ": "4"},
     usa("IL", 4, grids="EN52", wpx="W9"), "Illinois, not confirmed."),
    ("W0QRS", "40m", "FT8", "E", {"GRIDSQUARE": "DM79", "STATE": "CO", "CQZ": "4", "SIG": "POTA", "SIG_INFO": "US-9901"},
     usa("CO", 4, grids="DM79", wpx="W0", parks="US-9901"), "A park, confirmed by eQSL. Colorado is not."),
    ("DL1QRT", "20m", "SSB", "L", {"GRIDSQUARE": "JO62"}, dx("DL", 14, "EU", grids="JO62", wpx="DL1"), "Germany."),
    ("DL1QRU", "40m", "CW", "C", {"GRIDSQUARE": "JO62"}, dx("DL", 14, "EU", grids="JO62", wpx="DL1"),
     "The same country, square and prefix on a second band."),
    ("DL2020QRV", "20m", "FT8", "", {"GRIDSQUARE": "JO31"}, dx("DL", 14, "EU", grids="JO31", wpx="DL2020"),
     "Every digit up to the end of the first number belongs to the prefix: DL2020."),
    ("GM3QRW", "20m", "SSB", "C", {"GRIDSQUARE": "IO85"}, dx("GM", 14, "EU", grids="IO85", wpx="GM3"), "Scotland."),
    ("IT9QSA", "20m", "CW", "L", {"GRIDSQUARE": "JM68", "IOTA": "EU-025"},
     dx("I", 15, "EU", grids="JM68", wpx="IT9", iota="EU-025"),
     "Sicily is an entity of the Worked All Europe award only. For DXCC it is Italy."),
    ("I2QSB", "40m", "SSB", "", {"GRIDSQUARE": "JN45"}, dx("I", 15, "EU", grids="JN45", wpx="I2"),
     "Italy again. Confirmed by line 23, but not on 40 m."),
    ("IG9QSC", "15m", "SSB", "E", {"GRIDSQUARE": "JM65", "IOTA": "AF-019"},
     dx("I", 33, "AF", grids="JM65", wpx="IG9", iota="AF-019"),
     "African Italy is Italy for DXCC, but the place is in Africa and in zone 33."),
    ("TA1QSD", "20m", "FT8", "Q", {"GRIDSQUARE": "KN41"}, dx("TA", 20, "EU", grids="KN41", wpx="TA1"),
     "European Turkey is Turkey for DXCC, and in Europe."),
    ("LX2/W1QSE", "20m", "SSB", "L", {"GRIDSQUARE": "JN39"}, dx("LX", 14, "EU", grids="JN39", wpx="LX2"),
     "Portable in Luxembourg: the country and the prefix are those in front."),
    ("PA/N8QSF", "40m", "SSB", "C", {"GRIDSQUARE": "JO22"}, dx("PA", 14, "EU", grids="JO22", wpx="PA0"),
     "A portable prefix without a number gets a zero after its second letter: PA0."),
    ("W1QSG/KH6", "10m", "SSB", "", {"GRIDSQUARE": "BL01", "STATE": "HI"},
     usa("HI", 31, "KH6", "OC", grids="BL01", wpx="KH6"), "Portable in Hawaii, with the place behind."),
    ("F/DL1QSH", "17m", "CW", "", {"GRIDSQUARE": "JN18"}, dx("F", 14, "EU", grids="JN18", wpx="F0"),
     "France. A prefix of one letter gets its zero after that letter."),
    ("VE3QSI", "20m", "FT8", "L", {"GRIDSQUARE": "FN03", "STATE": "ON", "CQZ": "4"},
     dx("VE", 4, "NA", grids="FN03", wpx="VE3"), "Ontario is a province, not one of the 50 states."),
    ("VE7QSJ", "10m", "SSB", "", {"GRIDSQUARE": "CN89", "STATE": "BC", "CQZ": "3"},
     dx("VE", 3, "NA", grids="CN89", wpx="VE7"), "British Columbia is no state either."),
    ("JA1QSK", "20m", "CW", "L", {"GRIDSQUARE": "PM95"}, dx("JA", 25, "AS", grids="PM95", wpx="JA1"), "Japan."),
    ("JA1QSM", "15m", "FT8", "E", {"GRIDSQUARE": "PM96"}, dx("JA", 25, "AS", grids="PM96", wpx="JA1"),
     "Japan on 15 m by eQSL only."),
    ("VK2QSN", "20m", "SSB", "C", {"GRIDSQUARE": "QF56"}, dx("VK", 30, "OC", grids="QF56", wpx="VK2"), "Australia."),
    ("ZL2QSO", "40m", "CW", "", {"GRIDSQUARE": "RE78"}, dx("ZL", 32, "OC", grids="RE78", wpx="ZL2"), "New Zealand."),
    ("PY2QST", "15m", "SSB", "L", {"GRIDSQUARE": "GG66"}, dx("PY", 11, "SA", grids="GG66", wpx="PY2"), "Brazil."),
    ("LU4QSU", "10m", "CW", "", {"GRIDSQUARE": "GF05"}, dx("LU", 13, "SA", grids="GF05", wpx="LU4"), "Argentina."),
    ("ZS6QSV", "20m", "SSB", "Q", {"GRIDSQUARE": "KG33"}, dx("ZS", 38, "AF", grids="KG33", wpx="ZS6"),
     "South Africa by QRZ only: the grid and the prefix are confirmed, the continent, country and zone are not."),
    ("EA8QSW", "15m", "CW", "L", {"GRIDSQUARE": "IL18", "IOTA": "AF-004"},
     dx("EA8", 33, "AF", grids="IL18", wpx="EA8", iota="AF-004"), "The Canary Islands, which are in Africa."),
    ("EA1QSX/8", "20m", "SSB", "C", {}, dx("EA8", 33, "AF", wpx="EA8"),
     "Portable in Spanish call area 8, which is the Canary Islands."),
    ("OH2QSY", "80m", "CW", "", {"GRIDSQUARE": "KP20"}, dx("OH", 15, "EU", grids="KP20", wpx="OH2"), "Finland."),
    ("OH0QSZ", "20m", "SSB", "C", {"GRIDSQUARE": "JP90", "IOTA": "EU-002"},
     dx("OH0", 15, "EU", grids="JP90", wpx="OH0", iota="EU-002"), "The Aland Islands are not Finland for DXCC."),
    ("UA9QTA", "20m", "CW", "L", {"GRIDSQUARE": "NO14", "CQZ": "18"}, dx("UA9", 18, "AS", grids="NO14", wpx="UA9"),
     "Asiatic Russia. The record's zone 18 goes before the country's 17."),
    ("9A1QTB", "20m", "FT8", "", {"GRIDSQUARE": "JN75"}, dx("9A", 15, "EU", grids="JN75", wpx="9A1"),
     "Croatia. A digit in front is part of the prefix: 9A1."),
    ("K5QTC", "20m", "SSB", "L", {"GRIDSQUARE": "EM34", "STATE": "AR", "CQZ": "4", "SIG": "POTA", "SIG_INFO": "US-9902,US-9903"},
     usa("AR", 4, grids="EM34", wpx="K5", parks=["US-9902", "US-9903"]), "Two parks at once: each counts."),
    ("K5QTD", "40m", "SSB", "C", {"GRIDSQUARE": "EM34", "STATE": "AR", "CQZ": "4", "SIG": "POTA", "SIG_INFO": "US-9902"},
     usa("AR", 4, grids="EM34", wpx="K5", parks="US-9902"), "One of those parks on a second band."),
    ("VE3QTE", "40m", "CW", "", {"GRIDSQUARE": "FN03", "STATE": "ON", "CQZ": "4", "SIG": "POTA", "SIG_INFO": "CA-9901"},
     dx("VE", 4, "NA", grids="FN03", wpx="VE3", parks="CA-9901"), "A park in Canada."),
    ("HB9QTF/P", "40m", "CW", "", {"GRIDSQUARE": "JN47", "SOTA_REF": "HB/ZZ-902"},
     dx("HB", 14, "EU", grids="JN47", wpx="HB9", summits="HB/ZZ-902"), "Switzerland, on a summit."),
    ("GW4QTG", "20m", "SSB", "L", {"GRIDSQUARE": "IO82", "SOTA_REF": "GW/ZZ-903"},
     dx("GW", 14, "EU", grids="IO82", wpx="GW4", summits="GW/ZZ-903"), "Wales, on a summit."),
    ("GW3QTH", "40m", "CW", "E", {"GRIDSQUARE": "IO82", "SOTA_REF": "GW/ZZ-903"},
     dx("GW", 14, "EU", grids="IO82", wpx="GW3", summits="GW/ZZ-903"), "The same summit, another station and band."),
    ("N8QTI", "12m", "SSB", "L", {"GRIDSQUARE": "EN82", "STATE": "MI", "CQZ": "4"},
     usa("MI", 4, grids="EN82", wpx="N8"), "Michigan."),
    ("K1QTJ", "30m", "CW", "L", {"GRIDSQUARE": "FN54", "STATE": "ME", "CNTY": "ME,Penobscot"}, None,
     "Deleted by the operator. It counts for nothing, so Maine, FN54 and prefix K1 are not worked."),
    ("KP4QTK", "20m", "SSB", "L", {"GRIDSQUARE": "FK68", "STATE": "PR", "IOTA": "NA-099"},
     dx("KP4", 8, "NA", grids="FK68", wpx="KP4", iota="NA-099"), "Puerto Rico is a DXCC entity and not one of the 50 states."),
    ("W6QTL", "20m", "FT8", "L", {"GRIDSQUARE": "DM04", "STATE": "CA", "CQZ": "3", "CNTY": "CA,Los Angeles"},
     usa("CA", 3, grids="DM04", wpx="W6", counties="CA,LOS ANGELES"), "California and Los Angeles County on a second band."),
    ("XE1QTM", "20m", "CW", "", {"GRIDSQUARE": "EK09"}, dx("XE", 6, "NA", grids="EK09", wpx="XE1"), "Mexico."),
    ("K6QTN", "40m", "SSB", "", {"GRIDSQUARE": "DM13", "STATE": "CA", "CQZ": "3", "CNTY": "Orange", "IOTA": "NA-66"},
     usa("CA", 3, grids="DM13", wpx="K6"),
     "A county without its state and an island number with two digits: neither can be counted."),
    ("VU2QTO", "15m", "CW", "", {"GRIDSQUARE": "MK82", "LOTW_QSL_RCVD": "R", "QSL_RCVD": "N"},
     dx("VU", 22, "AS", grids="MK82", wpx="VU2"), "Asked for on LoTW and not received: not confirmed."),
    ("4X4QTQ", "20m", "RTTY", "L", {"GRIDSQUARE": "KM72", "LOTW_QSL_RCVD": "V"},
     dx("4X", 20, "AS", grids="KM72", wpx="4X4"), "V means that the award itself has checked it, so it is confirmed."),
    ("7X2QTR", "40m", "SSB", "C", {"GRIDSQUARE": "jm16", "IOTA": "af-094"},
     dx("7X", 33, "AF", grids="JM16", wpx="7X2", iota="AF-094"), "Small letters in the file mean the same."),
    ("W7QTS", "60m", "CW", "L", {"GRIDSQUARE": "DN40", "STATE": "UT", "CQZ": "3", "CNTY": "UT,Salt Lake"},
     dict(cqZones="3", continents="NA", grids="DN40", wpx="W7", counties="UT,SALT LAKE"),
     "The ARRL counts 60 meters for neither DXCC nor Worked All States, so Utah is still needed. Other awards take it."),
    ("OY1QTT", "60m", "CW", "C", {"GRIDSQUARE": "IP62", "IOTA": "EU-018"},
     dict(cqZones="14", continents="EU", grids="IP62", wpx="OY1", iota="EU-018"),
     "The Faroe Islands on 60 meters only: worked, and still needed for DXCC."),
]

# From the CQ WPX rules and their questions and answers.
PREFIXES = [
    ("N8ABC", "N8", "The first letters and number."), ("WB2ABC", "WB2", "Two letters and a number."),
    ("DL2020ABC", "DL2020", "All digits of the first number."), ("9A1A", "9A1", "A digit in front."),
    ("LX2/W1AAA", "LX2", "The portable prefix counts."), ("W1AAA/7", "W7", "Another call area."),
    ("RAEM", "RA0", "No number: a zero after the first two letters."),
    ("PA/N8AAA", "PA0", "A portable prefix with no number: a zero after its second letter."),
    ("KL7RA/WK9", "WK9", "Example in the rules' questions."), ("OE/K5ZD", "OE0", "Example in the rules' questions."),
    ("OL25LP", "OL25", "Example in the rules' questions."), ("DR2006Q", "DR2006", "Example in the rules' questions."),
    ("9A800VZ", "9A800", "Example in the rules' questions."), ("LY1000CW", "LY1000", "Example in the rules' questions."),
    ("XEFTJW", "XE0", "Example in the rules."), ("N8ABC/P", "N8", "/P does not count."),
    ("N8ABC/MM", "N8", "Nor does maritime mobile."), ("N8ABC/M", "N8", "Nor does mobile."),
    ("LX2/W1AAA/P", "LX2", "Both at once."), ("3DA0XYZ", "3DA0", "A digit and two letters in front of the number."),
    ("VP2M/W1AAA", "VP2", "The portable part has letters after its number."), ("8J1H70T", "8J1", "Only the first number."),
    ("n8abc", "N8", "Small letters mean the same."), ("", "", "Nothing."), ("ABC", "AB0", "No number."), ("/P", "", "No callsign."),
]
FIFTY = ("AL AK AZ AR CA CO CT DE FL GA HI ID IL IN IA KS KY LA ME MD MA MI MN MS MO MT NE NV NH NJ NM NY NC ND OH OK "
         "OR PA RI SC SD TN TX UT VT VA WA WV WI WY").split()
ENTRIES = {"states": FIFTY, "cqZones": [str(n) for n in range(1, 41)], "continents": ["NA", "SA", "EU", "AF", "AS", "OC"]}
RULES = {
    "dxcc": "Entities of the DXCC list. LoTW and cards confirm. 60 meters does not count (section I, rule 6). https://www.arrl.org/dxcc",
    "states": "The 50 states; the District of Columbia counts as Maryland. LoTW and cards confirm. 60 meters does not count (rules 3 and 9). https://www.arrl.org/was",
    "cqZones": "The 40 CQ zones. LoTW and cards confirm.",
    "continents": "The six continents of Worked All Continents. LoTW, cards and eQSL confirm. https://www.wia.org.au/members/wiadxawards/wac/",
    "grids": "Squares of four characters. A contact on a line or corner counts for each square in VUCC_GRIDS. https://www.arrl.org/vucc",
    "wpx": "Prefixes as in section V.C of https://cqwpx.com/rules.htm and in https://cqwpx.com/rules_faq.htm",
    "iota": "Island groups, as two letters, a dash and three digits.",
    "counties": "Counties of the 50 states, as the state, a comma and the name in capital letters. https://qsl.net/w4ydy/MARAC-USACA-Award-Rules.pdf",
    "parks": "Parks of the station that was worked. Two parks at once are two.",
    "summits": "Summits of the station that was worked.",
}


def field(name, value):
    return "<%s:%d>%s " % (name, len(value.encode("utf-8")), value)


def listed(value):
    return value if isinstance(value, list) else [value] if value else []


def confirms(award, by):
    return any(one in by for one in ALSO.get(award, "LC"))


def record(number, row):
    call, band, mode, by, fields, _, _ = row
    out = field("CALL", call) + field("QSO_DATE", "2026%02d%02d" % (1 + (number - 1) // 28, 1 + (number - 1) % 28))
    out += field("TIME_ON", "%02d%02d00" % (number % 24, number % 60)) + field("BAND", band) + field("MODE", mode)
    every = dict(CONFIRMED_BY[one] for one in by)
    every.update(fields)
    return out + "".join(field(name, value) for name, value in every.items()) + "<EOR>"


def add(tally, confirmed):
    tally["contacts"] += 1
    tally["confirmed"] += 1 if confirmed else 0


def awards():
    out = {}
    for award in AWARDS:
        entries = {}
        for call, band, mode, by, _, counts, _ in ROWS:
            for key in listed((counts or {}).get(award)):
                entry = entries.setdefault(key, {"contacts": 0, "confirmed": 0, "byBand": {}, "byModeGroup": {}})
                yes = confirms(award, by)
                add(entry, yes)
                add(entry["byBand"].setdefault(band, {"contacts": 0, "confirmed": 0}), yes)
                add(entry["byModeGroup"].setdefault(MODES[mode], {"contacts": 0, "confirmed": 0}), yes)

        def totals(which):
            total = {}
            for entry in entries.values():
                for name, tally in entry[which].items():
                    one = total.setdefault(name, {"worked": 0, "confirmed": 0})
                    one["worked"] += 1
                    one["confirmed"] += 1 if tally["confirmed"] else 0
            return total

        out[award] = {"worked": len(entries), "confirmed": sum(1 for one in entries.values() if one["confirmed"]),
                      "byBand": totals("byBand"), "byModeGroup": totals("byModeGroup"), "entries": entries}
    return out


def needed(result, award, band="", group=""):
    """Everything an award asks for that is not confirmed there. Where nobody can
    list what an award asks for, only what was worked there and not confirmed."""
    entries = result[award]["entries"]

    def tally(key):
        found = [r for r in ROWS if key in listed((r[5] or {}).get(award)) and band in ("", r[1]) and group in ("", MODES[r[2]])]
        return len(found), any(confirms(award, r[3]) for r in found)

    names = ENTRIES.get(award) or sorted(entries)
    keys = [key for key in names if not tally(key)[1] and (award in ENTRIES or tally(key)[0])]
    return {"award": award, "band": band, "modeGroup": group, "entries": keys}


def files():
    adif = "Invented contacts for tests. Nobody here is real. Written by make_awards_log.py.\n<ADIF_VER:5>3.1.4 <EOH>\n"
    adif += "".join(record(number, row) + "\n" for number, row in enumerate(ROWS, 1))
    result = awards()
    lines = []
    for number, (call, band, mode, by, _, counts, why) in enumerate(ROWS, 1):
        lines.append({"line": number, "call": call, "band": band, "modeGroup": MODES[mode], "confirmedBy": [NAMES[one] for one in by],
                      "deleted": counts is None, "counts": {k: listed(v) for k, v in (counts or {}).items() if v}, "why": why})
    expected = {
        "about": "What the contacts of awards.adi count for, worked out by hand. `line` is the contact's place in that file, "
                 "from 1. Contacts marked deleted are deleted before counting. Written by make_awards_log.py.",
        "rules": RULES,
        "confirmedBy": {award: [NAMES[one] for one in ALSO.get(award, "LC")] for award in AWARDS},
        "lines": lines,
        "awards": result,
        "needed": [needed(result, "states"), needed(result, "states", "20m"), needed(result, "states", "40m", "CW"),
                   needed(result, "cqZones", "20m"), needed(result, "continents", "15m"), needed(result, "continents", "160m"),
                   needed(result, "grids", "40m"), needed(result, "wpx"), needed(result, "parks"), needed(result, "summits", "40m")],
        "prefixes": [{"call": call, "prefix": prefix, "why": why} for call, prefix, why in PREFIXES],
    }
    return {"awards.adi": adif, "awards-expected.json": json.dumps(expected, indent=1, ensure_ascii=False) + "\n"}


def main():
    assert len(ROWS) == 62
    bad = []
    for name, text in files().items():
        path = HERE / name
        if "--check" in sys.argv:
            if not path.exists() or path.read_bytes() != text.encode("utf-8"):
                bad.append(name)
        else:
            path.write_bytes(text.encode("utf-8"))
    if bad:
        print("out of date: " + ", ".join(bad))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
