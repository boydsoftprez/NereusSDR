# Palstar HF-AUTO read-only meter

The meter reads serial status from a local HF-Auto or a paired Core. We have tested simulated reports and serial capture and replay. Verify readings against the tuner display before relying on them. The reader never sends a command, tunes the radio, chooses an antenna or adjusts drive.

## Use the meter

Open **Tools → HF-Auto**. **Demo** plays a synthetic stream in under ten seconds without opening a serial port. **Replay…** opens a local `.hfa` recording. Add **HF-Auto** to a container to show the same input alongside the other meters. The container preview stays inactive.

For hardware connected to this computer, use **Refresh**, choose **This computer** and the exact HF-Auto port, then **Start**. No port opens by default. Selecting the wrong device could record unrelated traffic. Only choose a dedicated serial port that is free of other applications. **Capture…** records that local input and **Finish capture** saves it. Closing the dialog finishes an active recording but leaves the input selected for meters. **Stop** releases the port and clears the readings. Restart the input manually after disconnecting. The selection does not survive application exit.

A desktop can monitor a directly attached tuner even while using a remote radio. A **Core** source is a separate option. To share the tuner's display with paired devices, the Core owner sets `NEREUS_HF_AUTO_PORT` in the `nereusd` service environment to the exact Qt port name, such as `ttyUSB0` on Linux, without `/dev/`. This takes effect at daemon startup. Use the service account's normal serial access. Remove the variable and restart the daemon to disable sharing. Plan any restart while the station is idle. A failed open leaves the input unavailable and logs a warning. After a disconnect, correct the port and restart the daemon before reconnecting the desktop.

Only a paired client declaring `hfAuto` version 1 can request a Core report. A visible meter requests one frame at a time. The Core returns only the last checksum-valid frame and its age, or an empty result if stale. The desktop includes the round-trip delay in its freshness check. An older Core, a token session, or a Core without a configured serial input offers no reading. A client cannot choose the Core's port or record on the Core. Demo data, replay files and local desktop serial traffic are never served to other clients.

### Device validation

1. Record the platform, NereusSDR build, tuner firmware and the physical serial connection. Compare the meter and a short capture against the tuner display with timestamps. No transmission, tuning or mode change is needed for this initial check.
2. Confirm the source and frame age. Record whether frequency, antenna and operating mode match the device. Note any retained values or checksum warnings. A blank power or SWR field means the reader cannot confidently interpret it.
3. Finish and stop. Replay the recording locally, compare the same timestamps, and check that the display clears after the last report. Keep the capture private and review it before sharing. Positive power, SWR and firmware-dependent behavior still need matched hardware observations before relying on those readings.

## Evidence and limits

- The [hexnoctal serial observations](https://github.com/hexnoctal/hf-auto-tuner/blob/cdbca199d51b4e9ac0a2caf1894c042e5d29421a/rs232.py#L13-L46) and [WB0Z format notes](https://github.com/gauthig/wb0z-ShackControl/blob/bce682936302d53508a8ae36fc2105f498df1955/server/services/tuner.js#L5-L25) agree on 4800 baud, eight data bits, no parity, two stop bits and continuous 12-byte status frames. Byte 0 is 0x77. The sum including the checksum must be zero modulo 256. After damage, the NereusSDR reader checks subsequent header candidates, including a header inside the discarded candidate. A fresh frame must arrive within two seconds or the readings clear.
- [hexnoctal field observations](https://github.com/hexnoctal/hf-auto-tuner/blob/cdbca199d51b4e9ac0a2caf1894c042e5d29421a/tuner.py#L12-L43) and [WB0Z's operating fields](https://github.com/gauthig/wb0z-ShackControl/blob/bce682936302d53508a8ae36fc2105f498df1955/server/services/tuner.js#L169-L197) support mode in byte 1, frequency in kHz in bytes 2 and 3, high byte first, and antenna in bits 2 and 3 of byte 5. Reported frequency and antenna may persist after RF ends. These values describe the tuner display.
- For AUTO and MANUAL only, show the power in byte 8 when the low five bits of byte 7 are clear. [WB0Z’s earlier observations](https://github.com/gauthig/wb0z-ShackControl/blob/fb73ffe0b41ea32cc733455c39b8b30929c53b8c/server/services/tuner.js#L17-L21) place byte 7 near `0x13` at 5 W. The [later interpretation](https://github.com/gauthig/wb0z-ShackControl/blob/bce682936302d53508a8ae36fc2105f498df1955/server/services/tuner.js#L172-L196) would give at least 4,864 W for that byte. A missing reading can therefore occur even at low power. The same earlier observations show status bits in byte 9. Likewise show SWR from bytes 9 and 10 in hundredths only if the high byte is at most 3, the ratio is at least 1 and the power is known and positive. High-bit flags, counts above 255 W, component positions, held or peak selection and firmware-specific scaling need matched device captures.
- The [Palstar manual, Bypass mode](https://www.palstar.com/en/product-manuals/manual_hf-auto.pdf#page=5) cautions about power and SWR accuracy in bypass. The [firmware history](https://www.palstar.com/en/hf-auto_firmware-rev.php) describes separate options to retain peak power and SWR after RF stops in V1.29. Bypass, startup, setup and unknown modes clear operating values. The UI reports the age of the serial frame, which is independent of the age of any retained value on the tuner.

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

Expect AUTO at 14.180 MHz, antenna 1, 42 W and SWR 1.26. A checksum failure does not refresh the reading. The bars clear at three seconds. At 4.5 seconds MANUAL reports 7.050 MHz, antenna 2, 90 W and SWR 1.60. Bypass blanks both readings. The last AUTO frame reports 0 W with no SWR. The meter clears two seconds later.
