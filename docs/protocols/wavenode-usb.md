# WaveNode power meter over USB, read only

NereusSDR reads a WaveNode WN-2 class meter straight from its USB port. It
never sends anything to the meter. The reader was written from WaveNode's own
published documents. **It has not been tried on a real meter on any
platform.** The section "To confirm on a real meter" lists what that has to
settle.

## Use the meter

1. Plug the meter into the computer that will read it. This can be the
   computer in front of you or the one that runs the Core.
2. Open **Tools > WaveNode…**. In a window onto a remote Core, choose **Core**
   or **This computer**.
3. Pick the meter by its serial number. It stays **Off** until you do, and the
   choice is kept.
4. Choose the same meter at the top of the panel, and the sensor number.

The WaveNode panel in a container, the RF Power comparison and any meter bound
to `fwdpwr1` to `fwdpwr4`, `refpwr1` to `refpwr4` or `swr1` to `swr4` use the
same reading. A meter plugged into the Core shows in every paired window.

**Capture…** saves what the meter sends for up to 10 minutes or 1 MiB, on the
computer the meter is plugged into. **Replay…** plays a capture back in that
window only. A replay is never sent to another device.

A program that has the meter open, such as WaveNode's own, keeps NereusSDR out,
and the other way round.

| Platform | Needs |
| --- | --- |
| Windows | FTDI's D2XX driver, which comes with WaveNode's program |
| macOS | Nothing extra. A serial driver holding the meter gives a message |
| Linux desktop | The access rule in `packaging/linux/60-nereussdr-controllers.rules` |
| Linux Core | Access to the USB device for the service account, as the comments in `nereusd.service` describe |

## Sources

- **[Format]** WaveNode, [Description of WaveNode USB Data Format, Rev. 3,
  3_20_2025](https://wavenodedevelop.com/wp-content/uploads/2025/03/USB_interface_rev_3-1.pdf)
- **[Table]** WaveNode, [POWER_CAL_3, sensor calibration for customers using
  WaveNode sensors with their own interface](https://wavenodedevelop.com/wp-content/uploads/2017/12/power_cal_3.pdf)
- **[Technote]** WaveNode Technote 101, Rev. 3/15/2019, from its
  [document page](https://wavenodedevelop.com/support/documents/)
- **[WD5Y]** measured by Joe Torrey (WD5Y): USB ID `0403:B028`, 115200 baud,
  8 data bits, no parity, 1 stop bit

No source code was read or used, from WaveNode or anyone else.

## The packet

The meter sends about five of these a second [Format], without being asked
[Format, Note 5]. Fast samples for a scope can come between them (`AA FF 55` to
`77`); NereusSDR skips those.

| Bytes | Meaning | Used |
| --- | --- | --- |
| 0 | Always `01` | Start of the packet |
| 1 to 16 | Average counts: forward then reflected, sensors 1 to 4 | Forward and reflected watts, SWR |
| 17 to 32 | Peak counts, same order | Forward peak watts |
| 33 to 44 | DC voltage, DC current, four analog inputs | No, no scale is published |
| 45 to 51 | Unused, logic inputs, SWR trip level | No |
| 52 | Sensor types, two bits each, sensor 1 in the lowest | Which scale |
| 53 to 55 | Firmware revision, trip and reset state | No |
| 56 | Packet number, 0 to 255 and round again | Counts missed packets |
| 57 to 60 | Channel, unused, firmware, USB count | No |
| 61, 62 | Always `FF F0` | End of the packet |

Each reading is 12 bits: the low 8 bits, then the high 4 [Format, Note 7].

### What we had to interpret

The published table has rows out of line and numbers that overlap. This is how
each unclear place was read:

1. **Bytes 1 to 32.** The allowed values swap between rows: a low byte is
   sometimes given as `00` to `0F` and a high byte as `00` to `FF`. Note 7 says
   low 8 bits first and high 4 bits second, so every odd byte is a low byte and
   every even byte a high one. A high byte above `0F` marks the packet as
   damaged.
2. **Bytes 53 to 60.** The text beside these rows is shifted. Only byte 56 is
   used. The table puts "Data Packet Number" beside 56, and Note 2 says byte 56
   counts up with each packet.
3. **Byte 60** is also called a USB count. It is not used.
4. **Bytes 61 and 62.** Note 1 confirms them as the fixed end marks.
5. **Length.** The table ends at byte 62, which is 63 bytes. Notes 2, 7 and 10
   say 64. The reader needs the 63 described bytes and accepts one more after
   them, or none.
6. **Byte 52.** The bit pictures put sensor 4 in the two highest bits and
   sensor 1 in the two lowest. `00` is HF-1 or UHF-1, `01` 8KW, `10` LP-1 and
   `11` other.

### Finding packets

A packet starts at an `01` with `FF F0` at 61 and 62 and no high byte above
`0F`. Anything else is skipped one byte at a time. A damaged packet right where
the next one was due clears the reading at once. Where fast samples come in
between, a damaged packet cannot be told from samples, so it is counted as
missed and the reading clears after 2 seconds without a good one. Unplugging
clears it at once. A cleared reading shows "no reading", never 0 W or SWR 1.0.

## Watts and SWR

The meter's converter takes 0 to 3.6 V [Technote] and gives 12 bits [Format].
[Table] lists watts against that voltage. The rows follow

```
volts = count / 4095 x 3.6
watts = 200 x volts x volts          HF-1 and UHF-1
        4 times that                 8KW
        1/40 of that                 LP-1
```

Against all 35 rows above zero the formula is off by at most 0.8 %, at 1 W,
which is the rounding of the table's own voltages. With the nearest whole count
the most is 1.4 %, also at 1 W, and under 0.3 % from 100 W up.

```
r = sqrt(reflected / forward)
SWR = (1 + r) / (1 - r)
```

This gives the table's own SWR column to its three decimals. SWR has no reading
below the table's first row: 1 W on an HF-1 or UHF-1, 4 W on an 8KW and
0.025 W on an LP-1.

A sensor of type "other" has no published scale, so it shows "No scale for this
sensor" and no number.

## To confirm on a real meter

1. **The 3.6 V full scale and the step from counts to volts.** These come from
   two documents that were never written to be used together. Compare the watts
   with a power you know, at a low and a high level. Until then the panel says
   the watts have not been checked.
2. The USB ID, and 115200 baud 8N1.
3. That packets arrive with nothing sent to the meter.
4. Packet length 63 or 64, and byte 56 counting up by one.
5. The sensor type bits for the sensors in use.
6. That unplugging clears the reading and plugging in brings it back.

## Capture format

A `.wvn` file begins with the line `Nereus-WAVENODE-1`. Each line after it is
the milliseconds since the start, one space, and the bytes received in
hexadecimal. It is the format the [HF-Auto capture](hf-auto.md#capture-format)
uses, with another first line.
