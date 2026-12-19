#!/usr/bin/env python3
"""Render an offline listening board from check-rade-tx and check-rade-narrowband outputs."""
# SPDX-License-Identifier: GPL-3.0-or-later
import argparse
from array import array
import json
import math
from pathlib import Path
import subprocess
import sys
import wave


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('renderer', type=Path, help='compiled check-rade-rx executable')
    parser.add_argument('tx', type=Path)
    parser.add_argument('narrowband', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('speakers', nargs='+')
    args = parser.parse_args()
    if sys.byteorder != 'little':
        parser.error('PCM renderer needs a little endian host')
    out = args.output
    out.mkdir(parents=True, exist_ok=True)
    tracks = {}
    for speaker in args.speakers:
        if not speaker.replace('_', '').isalnum():
            parser.error('Use alphanumeric recording stems with optional underscores')
        for mode in ('V1', 'V2'):
            for setting in ('k1', 'limiter', 'leveler', 'plain', 'predict', 'reference'):
                source = (args.tx / f'{speaker}-{setting}-{mode}.wav'
                          if setting in ('k1', 'limiter', 'leveler')
                          else args.narrowband / f'{speaker}-{mode}-{setting}.wav')
                with wave.open(str(source)) as src:
                    if src.getparams()[:3] != (1, 2, 16000):
                        raise ValueError(source)
                    pcm = src.readframes(src.getnframes())
                for rx in ('normal', 'expand'):
                    name = f'{speaker}-{mode}-{setting}-{rx}'
                    rendered = subprocess.run([args.renderer, rx], input=pcm, stdout=subprocess.PIPE,
                                              check=True, timeout=30).stdout
                    data = array('h', rendered)
                    if len(rendered) != len(pcm) * 3 or not any(data):
                        raise ValueError(name)
                    rms = math.sqrt(sum(x*x for x in data) / len(data)) / 32768
                    with wave.open(str(out / (name + '.wav')), 'wb') as dst:
                        dst.setparams((1, 2, 48000, 0, 'NONE', 'NONE'))
                        dst.writeframes(rendered)
                    tracks[name] = round(20*math.log10(rms), 3)
        print('Rendered', speaker, flush=True)
    page = Path(__file__).with_suffix('.html').read_text(encoding='utf8')
    (out/'index.html').write_text(page.replace('/*TRACKS*/{}',json.dumps(tracks))
                                  .replace('/*SPEAKERS*/[]',json.dumps(args.speakers)), encoding='utf8')


if __name__ == '__main__':
    main()
