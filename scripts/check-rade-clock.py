#!/usr/bin/env python3
"""Compare V2 timing recovery on a local 16 kHz mono speech WAV, offline."""
# SPDX-License-Identifier: GPL-3.0-or-later

import argparse
from array import array
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory
import wave


def read_pcm(path, rate):
    with wave.open(str(path), "rb") as src:
        if (src.getnchannels(), src.getsampwidth(), src.getframerate()) != (1, 2, rate):
            raise ValueError(f"{path} must be mono 16-bit PCM at {rate} Hz")
        samples = array("h", src.readframes(src.getnframes()))
    if sys.byteorder == "big":
        samples.byteswap()
    if not any(samples):
        raise ValueError(f"{path} has no audio")
    return samples


def write_pcm(path, samples, rate):
    if sys.byteorder == "big":
        samples = samples[:]
        samples.byteswap()
    with wave.open(str(path), "wb") as dst:
        dst.setparams((1, 2, rate, 0, "NONE", "NONE"))
        dst.writeframes(samples.tobytes())


def stretch(samples, ppm):
    # Linear interpolation on the modem audio only. Keep the WAV header at
    # 8 kHz so the receiver sees an independent sample clock.
    ratio = 1 + ppm / 1_000_000
    output = array("h")
    for i in range(int((len(samples) - 1) * ratio)):
        pos = i / ratio
        j = int(pos)
        output.append(round(samples[j] + (samples[j + 1] - samples[j]) * (pos - j)))
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tools", type=Path, help="directory containing rade_tx_wav and rade_rx_wav")
    parser.add_argument("speech", type=Path, help="16 kHz mono speech, repeated to 63 seconds")
    args = parser.parse_args()
    voice = read_pcm(args.speech, 16000)
    frames = 63 * 16000
    with TemporaryDirectory() as tmp:
        work = Path(tmp)
        write_pcm(work / "voice.wav", (voice * (frames // len(voice) + 1))[:frames], 16000)
        subprocess.run([args.tools / "rade_tx_wav", "--v2", "-v", "0",
                        work / "voice.wav", work / "air.wav"], check=True)
        air = read_pcm(work / "air.wav", 8000)
        air.extend([0] * 8000)
        print("ppm   loop   valid   EOO   decoded seconds")
        for ppm in (-250, -200, -125, 0, 125, 200, 250):
            write_pcm(work / "drift.wav", stretch(air, ppm), 8000)
            for loop, flags in (("IIR", ["--timing_iir"]), ("PI", [])):
                result = subprocess.run([args.tools / "rade_rx_wav", "--v2", *flags,
                                         work / "drift.wav", work / "decoded.wav"],
                                        capture_output=True, text=True, check=True)
                log = result.stderr + result.stdout
                valid = re.search(r"Input OFDM symbols:.*?valid:\s*(\d+)", log)
                if not valid:
                    raise RuntimeError(log[-1000:])
                end = "yes" if "End-of-over at" in log else "no"
                duration = len(read_pcm(work / "decoded.wav", 16000)) / 16000
                print(f"{ppm:+4}   {loop:3}   {valid[1]:>5}   {end:3}   {duration:.2f}", flush=True)


if __name__ == "__main__":
    main()
