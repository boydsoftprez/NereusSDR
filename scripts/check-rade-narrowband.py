#!/usr/bin/env python3
"""Offline V1/V2 microphone comparison on Linux or macOS. No radio or network.

Needs git, c++, FFmpeg, Python 3 with NumPy, a freedv/freedv-backend checkout
containing BACKEND and NereusSDR's built rade library. Example from root

    python3 scripts/check-rade-narrowband.py ../freedv-backend \
        build/third_party/rade/src build/mic-test ../rade_c/wav/mooneer.wav

Feed mono 16-bit WAV files. An 8 kHz recording goes through both test paths.
A 16 kHz recording also supplies the wideband reference before downsampling.
Playback files have no gain normalization. Compare at matched listening levels.
"""
# SPDX-License-Identifier: GPL-3.0-or-later

import argparse
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory
import wave

import numpy as np


BACKEND = "8fbef7e18c557edc48fb78bd56d8be5ae5a97a45"
MODEL_SHA256 = "dc3d275d51bd77bfb31e410d290fceca1433409b7ddca8fbfdea6e3eff61bdc5"
# rade_c src/rade_api.h:82 [@aae32b9]. The 8 kHz microphone threshold
# comes from FreeDV GUI src/freedv_interface.cpp:374-376 [@810f8ae].
SPEECH_RATE, MIC_RATE = 16000, 8000


def build(work, backend, tools):
    # Compile upstream source in a disposable directory, including its BSD-2
    # notices, weights and independent reference vectors. No files installed.
    pipeline = work / "pipeline"
    for name in ("pipeline/RADEFeatureExpander.cpp", "pipeline/RADEFeatureExpander.h",
                 "pipeline/rade_bwe_data.c", "pipeline/rade_bwe_data.h",
                 "pipeline/test/RADEFeatureExpanderTest.cpp",
                 "pipeline/test/rade_bwe_test_vectors.h", "util/freedv_sanitizers.h"):
        target = work / name
        target.parent.mkdir(exist_ok=True, parents=True)
        target.write_bytes(subprocess.check_output(
            ["git", "-C", backend, "show", f"{BACKEND}:src/{name}"]))
    weights = pipeline / "rade_bwe_data.c"
    if hashlib.sha256(weights.read_bytes()).hexdigest() != MODEL_SHA256:
        raise ValueError("Unexpected FreeDV feature predictor weights")
    driver = Path(__file__).resolve().with_suffix(".cpp")
    headers = driver.parents[1] / "third_party/rade/src"
    cxx = [os.environ.get("CXX", "c++"), "-std=c++20", "-O2", "-I", headers, "-I", pipeline]
    model = work / "model.o"
    subprocess.run(cxx + ["-x", "c++", "-c", weights, "-o", model], check=True)
    common = cxx + [pipeline / "RADEFeatureExpander.cpp", model]
    vectors = work / "vectors"
    subprocess.run(common + [pipeline / "test/RADEFeatureExpanderTest.cpp", "-o", vectors], check=True)
    subprocess.run([vectors], check=True)
    tx = work / "tx"
    subprocess.run(common + [driver, "-L", tools, "-lrade", f"-Wl,-rpath,{tools}", "-o", tx],
                   check=True)
    return tx


def resample(pcm, source, target):
    return subprocess.check_output([
        "ffmpeg", "-loglevel", "error", "-f", "s16le", "-ar", str(source), "-ac", "1",
        "-i", "pipe:0", "-ar", str(target), "-f", "s16le", "pipe:1"], input=pcm)


def read(path):
    with wave.open(str(path), "rb") as stream:
        if stream.getsampwidth() != 2 or stream.getnchannels() != 1:
            raise ValueError(f"{path} must be 16-bit mono PCM")
        return stream.getframerate(), stream.readframes(stream.getnframes())


def render(tx, mode, condition, pcm, output):
    result = subprocess.run([tx, mode, condition], input=pcm, capture_output=True)
    log = result.stderr.decode()
    if result.returncode:
        raise RuntimeError(log)
    air = int(re.search(r"^air (\d+)$", log, re.MULTILINE)[1])
    ends = re.findall(r"^end (\d+)$", log, re.MULTILINE)
    locks = re.findall(r"^lock (\d+)$", log, re.MULTILINE)
    detail = f"EOO {','.join(ends)} lock {','.join(locks)}"
    if mode == "V2":
        changes = re.search(r"^parity (\d+)$", log, re.MULTILINE)[1]
        detail += f" parity changes {changes}"
    decoded = np.frombuffer(result.stdout, dtype="<f4").astype(float)
    if not np.all(np.isfinite(decoded)) or not np.any(decoded):
        raise ValueError(f"Invalid decoded signal for {output}")
    rate = SPEECH_RATE
    with wave.open(str(output), "wb") as stream:
        stream.setparams((1, 2, rate, 0, "NONE", "NONE"))
        stream.writeframes(np.clip(np.rint(decoded * 32768), -32768, 32767).astype("<i2").tobytes())
    # Relative high-band energy is a diagnostic only. Listening is needed to
    # tell reconstructed consonants from unwanted noise or distortion.
    power = abs(np.fft.rfft(decoded * np.hanning(len(decoded)))) ** 2
    bins = np.fft.rfftfreq(len(decoded), 1 / rate)
    high = 10 * np.log10(power[bins >= MIC_RATE / 2].sum() / power.sum())
    rms = 20 * np.log10(np.sqrt(np.mean(decoded ** 2)))
    print(f"{output.name}  {len(decoded)/rate:.2f}s  RMS {rms:.1f} dBFS  "
          f"4–8 kHz share {high:.1f} dB  {detail}")
    # Require equal transmission lengths. The V2 waveform changes with
    # speech, and lock can differ (rade_c src/rade_rx_v2.c:590-631 [@aae32b9]).
    # Report the resulting difference in decoded time instead of masking it.
    return air, len(decoded), len(ends)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("backend", type=Path)
    parser.add_argument("tools", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("inputs", nargs="+", type=Path)
    args = parser.parse_args()
    if sys.byteorder != "little":
        parser.error("This bench expects little-endian PCM")
    args.output.mkdir(parents=True, exist_ok=True)
    tools = args.tools.resolve()
    unexpected = []
    with TemporaryDirectory() as tmp:
        tx = build(Path(tmp), args.backend, tools)
        for path in args.inputs:
            rate, pcm = read(path)
            if rate not in (MIC_RATE, SPEECH_RATE) or len(pcm) < rate * 2:
                parser.error(f"{path} must contain at least one second at 8 or 16 kHz")
            # Use a whole number of 120 ms intervals so both modems receive
            # complete frames. See rade_c src/rade_tx.c:102-104, src/rade_tx_v2.c:65-67
            # and src/rade_speech.h:80-86 [@aae32b9].
            interval = 2 * rate * 120 // 1000
            pcm = pcm[:len(pcm) // interval * interval]
            mic = resample(pcm, rate, MIC_RATE) if rate == SPEECH_RATE else pcm
            narrow = resample(mic, MIC_RATE, SPEECH_RATE)
            if len(narrow) != len(pcm) * SPEECH_RATE // rate:
                raise ValueError("Resampling changed the clip duration")
            for mode in ("V1", "V2"):
                lengths = {}
                cases = [("plain", narrow), ("predict", narrow)]
                if rate == SPEECH_RATE:
                    cases.append(("reference", pcm))
                for label, audio in cases:
                    out = args.output.resolve() / f"{path.stem}-{mode}-{label}.wav"
                    condition = "predict" if label == "predict" else "plain"
                    lengths[label] = render(tx, mode, condition, audio, out)
                    if lengths[label][2] != 1:
                        unexpected.append(out.name)
                if len({pair[0] for pair in lengths.values()}) != 1:
                    raise ValueError(f"Unequal TX lengths for {path} {mode} {lengths}")
                delta = lengths["predict"][1] - lengths["plain"][1]
                print(f"{path.stem} {mode} decoded duration change {1000 * delta / SPEECH_RATE:+.0f} ms")
    if unexpected:
        sys.exit("Expected one end marker per over. Inspect " + ", ".join(unexpected))


if __name__ == "__main__":
    main()
