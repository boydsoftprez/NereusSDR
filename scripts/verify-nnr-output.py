#!/usr/bin/env python3
"""Check exact NNR output across two builds on the same machine.

Pass two nereus-nnr-bench binaries built with the same toolchain and FFTW.
The benchmark forces the bundled weights and generates deterministic input. Both builds
need the benchmark's FFTW wisdom import and export options.
"""
import argparse
import array
import hashlib
import math
from pathlib import Path
import subprocess
import tempfile


def render(executable, slot, seconds, path, wisdom_option, wisdom):
    subprocess.run([str(executable), "--seconds", str(seconds), "--slot", str(slot),
                    "--dump", str(path), wisdom_option, str(wisdom)],
                   check=True, stdout=subprocess.DEVNULL)
    data = path.read_bytes()
    samples = array.array("d", data)
    # tools/nereus-nnr-bench.c rounds 48 kHz input up to whole 4096-sample blocks.
    expected = ((seconds * 48000 + 4095) // 4096) * 4096
    if len(samples) != expected or not all(map(math.isfinite, samples)) or not any(samples):
        raise SystemExit(f"{executable} slot {slot} returned invalid or silent audio")
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--seconds", type=int, default=6)
    args = parser.parse_args()
    if args.seconds < 2:
        parser.error("Allow at least two seconds per model for warm-up and measurement.")
    with tempfile.TemporaryDirectory() as tmp:
        for slot in range(4):
            a = Path(tmp) / "reference.raw"
            b = Path(tmp) / "candidate.raw"
            wisdom = Path(tmp) / f"slot{slot}.wisdom"
            ref = render(args.reference.resolve(), slot, args.seconds, a, "--wisdom-out", wisdom)
            test = render(args.candidate.resolve(), slot, args.seconds, b, "--wisdom-in", wisdom)
            if test != ref:
                subprocess.run([str(args.candidate.resolve()), "--compare", str(a), str(b)],
                               check=True)
                raise SystemExit(f"Slot {slot} output differs")
            print(f"Slot {slot} identical  {hashlib.sha256(ref).hexdigest()}", flush=True)


if __name__ == "__main__":
    main()
