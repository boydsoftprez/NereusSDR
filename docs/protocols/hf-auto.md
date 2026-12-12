# Palstar HF-AUTO read-only preview

This is an experimental meter for comparing captured reports with the physical display. The current evidence is synthetic. Keep the hardware display as the reference. The reader never sends a command, tunes the radio, chooses an antenna or adjusts drive.

## Evidence and limits

- The [hexnoctal serial observations](https://github.com/hexnoctal/hf-auto-tuner/blob/cdbca199d51b4e9ac0a2caf1894c042e5d29421a/rs232.py#L13-L46) and [WB0Z format notes](https://github.com/gauthig/wb0z-ShackControl/blob/bce682936302d53508a8ae36fc2105f498df1955/server/services/tuner.js#L5-L25) agree on 4800 baud, eight data bits, no parity, two stop bits and continuous 12-byte status frames. Byte 0 is 0x77. The sum including the checksum must be zero modulo 256. After damage, the NereusSDR reader checks subsequent header candidates, including a header inside the discarded candidate. A fresh frame must arrive within two seconds or the readings clear.
- [hexnoctal field observations](https://github.com/hexnoctal/hf-auto-tuner/blob/cdbca199d51b4e9ac0a2caf1894c042e5d29421a/tuner.py#L12-L43) and [WB0Z's operating fields](https://github.com/gauthig/wb0z-ShackControl/blob/bce682936302d53508a8ae36fc2105f498df1955/server/services/tuner.js#L169-L197) support mode in byte 1, frequency in kHz in bytes 2 and 3, high byte first, and antenna in bits 2 and 3 of byte 5. Reported frequency and antenna may persist after RF ends. These values describe the tuner display.
- For AUTO and MANUAL only, show the power in byte 8 when the low five bits of byte 7 are clear. The independent readers disagree on the other cases, so the preview leaves those readings blank. Likewise show SWR from bytes 9 and 10 in hundredths only if the high byte is at most 3, the ratio is at least 1 and the power is known and positive. High-bit flags, counts above 255 W, component positions, held or peak selection and firmware-specific scaling need matched device captures.
- The [Palstar manual, Bypass mode](https://www.palstar.com/en/product-manuals/manual_hf-auto.pdf#page=5) cautions about power and SWR accuracy in bypass. The [firmware history](https://www.palstar.com/en/hf-auto_firmware-rev.php) describes serial changes and a retained SWR display. Bypass, startup, setup and unknown modes clear operating values. The UI reports the age of the serial frame, which is independent of the age of any retained value on the tuner.

No third-party source code was imported. The reader, replay format and tests are native NereusSDR code.

## Capture format

A .hfa file begins with the ASCII line `Nereus-HF-AUTO-1`. Each subsequent line contains elapsed milliseconds since recording began, one space and the received bytes in hexadecimal, ending in LF. The file preserves incoming serial chunks including incomplete frames, invalid checksums and gaps. Recording finishes at 10 minutes or 1 MiB, whichever comes first. Treat recordings as private since they contain the bytes received from the selected port.

### Synthetic fixture

Save this as a plain text .hfa file or use the meter's built-in demo. These are invented test values from the documented frame format.

```
Nereus-HF-AUTO-1
0 7701376400
60 0400802a007ec1
1000 77013764000400802a007ec1
1500 77013764000400802a007e00
4500 77021b8a000800805a00a060
6000 77031b8a000800806400bc39
7500 770137640004008000000069
```

Expect AUTO at 14.180 MHz, antenna 1, 42 W and SWR 1.26. A checksum failure does not refresh the reading. The bars clear at three seconds. At 4.5 seconds MANUAL reports 7.050 MHz, antenna 2, 90 W and SWR 1.60. Bypass blanks both readings. The last AUTO frame reports 0 W with no SWR. The preview clears two seconds later.
