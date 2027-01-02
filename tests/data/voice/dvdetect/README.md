# The example recording

`signals.wav`: 16 bit, 8000 Hz, one channel. Made by a computer, not off the air. The callsign in it is the author's.

| From | What | SNR in 3 kHz | Off tune |
|---|---|---|---|
| 6 s | RADE V1 | 12 dB | +8 Hz |
| 18 s | RADE V2 | 10 dB | −15 Hz |
| 30 s | NORA V1 | 6 dB | +22 Hz |
| 42 s | NORA V2 | 6 dB | −9 Hz |
| 54 s | Mondrian | 10 dB | +31 Hz |
| 66 s | PACE | 3 dB | +12 Hz |
| 78 s | an SSB voice | 14 dB | |
| 90 s | six FT8-like signals | 8 dB | |

Each lasts 6 seconds. `expected.txt` is what `detect` says about it; `make test` in `c/` compares the two.

## The voices

| | From |
|---|---|
| RADE V1, NORA V1, Mondrian, SSB | LibriSpeech train-clean-360, speaker 7832, 7832-114468-0000 |
| RADE V2, NORA V2, PACE | FLEURS, ja_jp, 18091133708988275999 |

Both are [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). They were trimmed and set to an even loudness, sent through each mode's transmitter, and noise was added.
