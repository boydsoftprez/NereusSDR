# no-port-check: NereusSDR-original.
"""The exact digital voice mode, `voice` (wire spec 5.2, 5.3.2 and 6.8):
from a station's presence to its row, its band-list entry and the turn it
talks in; what is out of form counts as not sent; and stations and readers
that know nothing of it share a room with those that do."""

from __future__ import annotations

from typing import Any, Dict, List, Optional

import pytest

from inproc import Harness, live, presence, reading, slice_
from nereus_roundtable import protocol

HZ = 14236000
ROOM = f"fdvu-{HZ}"
NOT_SENT = ["", "norav2", "NORA V2", "ABCDEFGHIJ123", "NORAV2\n", "\u00c9", 7, 1.5, True, None, [], {"a": 1}]


@pytest.fixture
def h():
    harness = Harness()
    yield harness
    harness.close()


def voiced(voice: Any, slice_id: int = 0, hz: int = HZ, mode: str = "FDVU", keyed: bool = False) -> Dict[str, Any]:
    return dict(slice_(slice_id, hz, mode, keyed), voice=voice)


def join(h: Harness, callsign: str, slice: Dict[str, Any], address: str, frequency: Optional[int] = None):
    s = h.sign_in(address=address, frequency_version=frequency)
    s.send(presence(callsign, "EM73", [slice]))
    return s


def rows(packets: List[Dict[str, Any]]) -> Dict[str, Dict[str, Any]]:
    return {m["callsign"]: m for p in packets if p["type"] in ("room", "delta") for m in p["members"]}


def test_rade_and_the_three_modes_share_one_group_with_their_names(h):
    sent = {"K4ABC": "RADEV1", "W4XYZ": "RADEV2", "N4QQQ": "NORAV2", "W1AW": "PACEV1", "G4ABC": "MONDRIAN1"}
    for i, (call, voice) in enumerate(sent.items()):
        join(h, call, voiced(voice, hz=HZ + 100 * i), f"192.0.2.{i + 1}")
    join(h, "KG4VCF", slice_(0, HZ, "FDVU"), "192.0.2.9")
    h.advance(10000)
    reader = live(h, "192.0.2.20")
    reader.send({"type": "watch", "room": ROOM})
    got = rows(reader.take())
    assert {call: row.get("voice") for call, row in got.items()} == dict(sent, KG4VCF=None)
    # Left out, never null.
    assert "voice" not in got["KG4VCF"]


def test_a_change_of_voice_alone_reaches_everyone_as_a_delta(h):
    # `old` is a station that sends no voice and has asked for no extension.
    a = join(h, "K4ABC", voiced("RADEV1"), "192.0.2.1")
    old = join(h, "W4XYZ", slice_(0, HZ, "FDVU"), "192.0.2.2")
    h.advance(10000)
    reader = live(h, "192.0.2.20")
    reader.send({"type": "watch", "room": ROOM})
    view = live(h, "192.0.2.21")
    view.send({"type": "watchBand", "band": "all", "frequencyVersion": 1})
    view.send({"type": "watchAt", "hz": HZ, "family": "fdvu"})
    for conn in (a, old, reader, view):
        conn.take()

    for voice in ("NORAV2", None, "RADEV2"):
        a.send(presence("K4ABC", "EM73", [slice_(0, HZ, "FDVU") if voice is None else voiced(voice)]))
        for conn in (a, old, reader):
            deltas = [p for p in conn.take() if p["type"] == "delta"]
            assert len(deltas) == 1 and deltas[0]["left"] == [] and deltas[0]["turns"] == []
            assert [(m["callsign"], m.get("voice")) for m in deltas[0]["members"]] == [("K4ABC", voice)]
        packets = view.take()
        deltas = [p for p in packets if p["type"] == "delta"]
        assert [(m["callsign"], m.get("voice")) for m in deltas[0]["members"]] == [("K4ABC", voice)]
        # The band list's exact stations change at once too.
        stations = [s for p in packets if p["type"] == "roomsDelta" for r in p["change"] for s in r["stations"]]
        assert {s["callsign"]: s.get("voice") for s in stations} == {"K4ABC": voice, "W4XYZ": None}
        h.advance(1000)


@pytest.mark.parametrize("value", NOT_SENT, ids=[repr(v) for v in NOT_SENT])
def test_out_of_form_counts_as_not_sent_and_costs_nothing(h, value):
    a = join(h, "K4ABC", voiced(value), "192.0.2.1")
    h.advance(10000)
    got = a.take()
    assert not [p for p in got if p["type"] == "error"]
    assert "voice" not in rows(got)["K4ABC"]
    # A good value, then this one: the old name does not stay.
    a.send(presence("K4ABC", "EM73", [voiced("NORAV2")]))
    assert rows(a.take())["K4ABC"]["voice"] == "NORAV2"
    h.advance(1000)
    a.send(presence("K4ABC", "EM73", [voiced(value)]))
    got = a.take()
    assert [p["type"] for p in got] == ["delta"] and "voice" not in rows(got)["K4ABC"]


def open_talkers(packets: List[Dict[str, Any]]) -> List[Any]:
    turns = [t for p in packets if p["type"] == "delta" for t in p["turns"] if t["end"] is None]
    return [(t["callsign"], t.get("voice")) for t in turns[-1]["talkers"]]


def test_the_talker_carries_the_mode_it_is_keyed_in(h):
    a = join(h, "K4ABC", voiced("NORAV2"), "192.0.2.1")
    b = join(h, "W4XYZ", voiced("RADEV1"), "192.0.2.2")
    h.advance(10000)
    b.take()
    a.send(presence("K4ABC", "EM73", [voiced("NORAV2", keyed=True)]))
    assert open_talkers(b.take()) == [("K4ABC", "NORAV2")]
    h.advance(1000)
    a.send(presence("K4ABC", "EM73", [voiced("NORAV2")]))
    b.take()
    # Keyed again within 3 s in another mode: one turn, now in that mode.
    h.advance(1000)
    a.send(presence("K4ABC", "EM73", [voiced("PACEV1", keyed=True)]))
    assert open_talkers(b.take()) == [("K4ABC", "PACEV1")]
    # A double names each one's own.
    h.advance(1000)
    b.send(presence("W4XYZ", "EM73", [voiced("RADEV1", keyed=True)]))
    assert open_talkers(a.take()) == [("K4ABC", "PACEV1"), ("W4XYZ", "RADEV1")]
    # Changing mode after the turn ended does not rewrite it.
    h.advance(1000)
    a.send(presence("K4ABC", "EM73", [voiced("MONDRIAN1")]))
    room = h.service.book.live(ROOM)
    ended = room.earlier_turns()[-1]
    assert [e["voice"] for e in ended.endpoints] == ["PACEV1"]
    stored = {t["id"]: t["endpoints"] for t in h.store.turns_of(room.opening_id)}
    assert '"voice":"PACEV1"' in stored[ended.id] and "NORAV2" not in stored[ended.id]


def test_a_retained_reading_shows_the_mode_its_station_is_in_now(h):
    a = join(h, "K4ABC", voiced("NORAV2", keyed=True), "192.0.2.1")
    b = join(h, "W4XYZ", voiced("RADEV1"), "192.0.2.2")
    h.advance(10000)
    view = live(h, "192.0.2.21")
    view.send({"type": "watchBand", "band": "all", "frequencyVersion": 1})
    b.send(reading(0, -81, h.clock.wall_ms()))
    view.send({"type": "watchAt", "hz": HZ, "family": "fdvu"})
    assert rows(view.take())["W4XYZ"]["voice"] == "RADEV1"
    for voice in ("NORAV2", "bad"):
        b.send(presence("W4XYZ", "EM73", [voiced(voice)]))
        row = rows(view.take())["W4XYZ"]
        assert row["reading"] is not None
        assert row.get("voice") == (voice if voice == "NORAV2" else None)
        h.advance(1000)


def test_a_presence_with_voice_on_every_slice_fits_the_inbound_cap():
    """The longest a presence can be with every listed key at its longest,
    keys in the usual order and written compactly."""
    slices = [
        {"id": 255 - i, "hz": protocol.MAX_HZ, "mode": "FDVU", "voice": "ABCDEFGHIJ12", "filterHz": 1000000, "keyed": False}
        for i in range(protocol.MAX_SLICES)
    ]
    text = protocol.encode(presence("ABCDEFGHIJKLMN12", "EM73tu", slices, False))
    assert protocol.decode(text)["slices"] == slices
    assert len(text.encode()) == 484 < protocol.MAX_INBOUND_BYTES
