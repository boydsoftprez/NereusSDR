#!/usr/bin/env python3
"""Compare Nereus K1, limiter only, and loudness leveler with limiter offline.

Requires a C++20 compiler, FFmpeg and the built
rade_tx_wav and rade_rx_wav tools. Run from the repository root, e.g.

    python3 scripts/check-rade-tx.py build/third_party/rade/src build/tx \
        ../rade_c/wav/mooneer.wav

Feed mono speech. Each input yields nine 16 kHz mono PCM files, three at
the encoder input and six decoded through V1 and V2. Playback gain is
unaltered. The impulse test isolates the mic filter delay from keying
logic. The source recording and an ideal channel are shared across
settings. No radio, microphone or playback device is opened.
"""
# SPDX-License-Identifier: GPL-3.0-or-later

import argparse
from array import array
import math
import os
from pathlib import Path
import shlex
import subprocess
import sys
from tempfile import TemporaryDirectory
import wave


def build(work):
    source = Path(__file__).resolve().with_suffix(".cpp")
    root = source.parents[1]
    exe = work / "replay"
    compiler = shlex.split(os.environ.get("CXX", "c++"))
    subprocess.run([*compiler, "-std=c++20", "-O2", "-I", root / "src",
                    "-I", root / "third_party/r8brain", source,
                    root / "src/core/RadeTxConditioner.cpp",
                    root / "src/core/audio/RadeTxFilters.cpp",
                    "-o", exe], check=True)
    return exe


def write(path, rate, pcm):
    with wave.open(str(path), "wb") as f:
        f.setparams((1, 2, rate, 0, "NONE", "NONE"))
        f.writeframes(pcm)


def read(path, rate):
    with wave.open(str(path), "rb") as f:
        if (f.getframerate(), f.getnchannels(), f.getsampwidth()) != (rate, 1, 2):
            raise ValueError(f"Unexpected audio format in {path}")
        return f.readframes(f.getnframes())


def stats(path):
    data = array("h", read(path, 16000))
    if not any(data):
        raise ValueError(f"No speech samples in {path}")
    rms = math.sqrt(sum(x * x for x in data) / len(data))
    # rade_rx_wav.c:466-468 clamps both polarities at 32767. Count
    # full-scale samples separately from input conversion clipping.
    rails = sum(abs(x) >= 32767 for x in data)
    print(f"{path.name}  {len(data)/16000:.3f}s  RMS {20*math.log10(rms/32768):.1f} dBFS"
          f"  peak {20*math.log10(max(map(abs, data))/32768):.1f} dBFS  full scale {rails}", end="  ")


def compare(exe, tools, out, source):
    raw = subprocess.check_output(["ffmpeg", "-loglevel", "error", "-i", source,
                                   "-ar", "48000", "-ac", "1", "-f", "f32le", "pipe:1"])
    # Feed a silent tail through the actual filters to drain delay. Pad the
    # final 64-frame worker block, then retain 100 ms beyond original speech.
    raw += bytes((-len(raw)) % (64 * 4))
    keep = (len(raw) // 12 + 1600) * 2
    raw += bytes(48000 * 4 // 2)
    for setting in ("k1", "limiter", "leveler"):
        prefix = f"{source.stem}-{setting}"
        mic = out / f"{prefix}-mic.wav"
        rendered = subprocess.run([exe, setting], input=raw, capture_output=True, check=True)
        if len(rendered.stdout) < keep:
            raise RuntimeError(f"Short output from the mic resampler for {mic}")
        write(mic, 16000, rendered.stdout[:keep])
        stats(mic)
        print(rendered.stderr.decode().strip())
        for version, flags in (("V1", []), ("V2", ["--v2"])):
            air = exe.parent / "air.wav"
            decoded = out / f"{prefix}-{version}.wav"
            subprocess.run([tools / "rade_tx_wav", *flags, "-v", "0", mic, air],
                           capture_output=True, check=True)
            write(air, 8000, read(air, 8000) + bytes(2 * 8000))
            result = subprocess.run([tools / "rade_rx_wav", *flags, air, decoded],
                                    capture_output=True, check=True)
            ends = (result.stderr + result.stdout).count(b"End-of-over at")
            stats(decoded)
            print(f"end markers {ends}")
            if ends != 1:
                raise RuntimeError(f"Expected one end marker in {decoded}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tools", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("speech", type=Path, nargs="+")
    args = parser.parse_args()
    if sys.byteorder != "little":
        parser.error("The replay driver needs a little-endian machine")
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory() as tmp:
        exe = build(Path(tmp))
        subprocess.run([exe, "edges"], check=True)
        for source in args.speech:
            compare(exe, args.tools, args.output, source)


if __name__ == "__main__":
    main()
