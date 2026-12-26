# Upgrading to NereusSDR 2026.12.0

Use this note when updating a station from 2026.11.1. It lists what changes
when you first connect and where to find the new settings. If you are coming
from an earlier release, read the
[2026.11.0 note](upgrading-to-2026.11.0.md) first. For a walk-through of the
new recording features, see
[Recordings, the voice keyer and the Digital Spectrum Recorder](recordings-and-spectrum-recorder.md).

## Before you update

Keep a backup of your settings and microphone profiles before first launch.
Close the console normally so your current edits are saved. Let the new
version carry your existing settings forward; do not copy an older backup over
newer edits.

## Update the Core and the desktop together

The Core owns the radio and now makes and keeps every recording. The console
runs where you operate. Update both at the same time.

The iPhone and iPad app updates separately. Desktop and Core packages do not
update it. Its recording controls, voice keyer and time strip need a
2026.12.0 Core.

A window or phone connected to an older Core still connects. It shows every
recording control grayed, with **This Core needs an update for recordings.**
Update the Core to use them.

## The Digital Spectrum Recorder uses disk space

The Digital Spectrum Recorder keeps the band on the Core's disk in a loop, so
you can go back in time on the pan. It is always erasing the oldest part to
make room. On the Core it uses up to 10 GB at first, on the Core's own disk.

- **A Core whose only disk is an SD card** keeps the recorder off. Setup says
  why in red. To use it, connect a USB SSD or NVMe drive; a thumb drive is not
  enough.
- **A desktop window running its own radio** (not through a Core) starts with
  the recorder off.
- **How far back it reaches** depends on the size limit and the sample rate:
  about 2.8, 5.5, 11 and 22 GB an hour per receiver at 192, 384, 768 and
  1536 kHz.

To turn it on or off, choose the disk or change the size limit, open
**File > Settings... > Cores > Digital Spectrum Recorder**. On the phone or
iPad it is **Setup > Digital Spectrum Recorder**. The page also shows how many
hours the limit holds, a bar of what is in use, and **Erase what is kept now**,
which asks first and cannot be undone.

<figure class="screen"><a href="/assets/img/guides/2026-12-settings-dsr.png" aria-label="Open the full Digital Spectrum Recorder settings screenshot"><img src="/assets/img/guides/2026-12-settings-dsr.png" alt="The Digital Spectrum Recorder page under File, Settings, Cores: the Keep the waterfall and sound so you can rewind switch with its status, the disk, a 10 GB size limit with how long it holds, a bar of what is recording now, erased next and kept, saved stretches, and the Erase what is kept now button" loading="lazy"></a><figcaption><b>Digital Spectrum Recorder settings</b><span>File > Settings... > Cores > Digital Spectrum Recorder sets the disk and how much it keeps.</span></figcaption></figure>

## Recordings: MP3 or WAV

Recordings are saved as MP3 at first. MP3 files are made with the LAME encoder
on the Core. A Core without LAME offers WAV only and says so. If MP3 fails for
any reason, the recording is kept as WAV and the notice under the flag reads
**Kept as WAV: the MP3 encoder failed**.

Recording settings are at **File > Settings... > Cores > Recordings** on the
desktop, and **Setup > Recording settings** on the phone or iPad. They belong
to the Core, so every device sees the same. Recording a contact starts only
when you press **Record**, unless you turn on **Start recording by itself when
I transmit**, which is off at first.

## QRZ lookup stays off until you sign in

The new QRZ lookup panel shows a station's record once you sign in with your
own QRZ username and password. The record needs a QRZ XML Logbook Data
subscription. Until you sign in, **Lookup on QRZ** in the spot and panadapter
menus opens the call's page in your browser instead.

**Remember password** and **Stay logged in** are both off at first. When you
turn them on, the password and QRZ's session key are saved unencrypted in the
settings file on this computer, and the panel says so.

## The receive leveler starts off

The new receive leveler (**RXL**) evens out how loud each station sounds on a
voice net. It ships off, so nothing changes in your receive audio until you
turn it on with **RXL** on the flag's **DSP** tab. Each receiver keeps its own
setting.

## What else you will notice

- **Roundtable controls panel.** Your workspace gets the new **Roundtable
  controls** panel by itself, directly under Roundtable. **Start** and
  **Stop** turn Roundtable on and off, and **Hide your status** hides your
  station.
- **Roundtable strip.** While Roundtable is on, each pan has a thin strip
  between the frequency scale and the waterfall that holds the readings.
- **A slimmer frequency row.** The frequency numbers under the spectrum are in
  a smaller row, in white-gray instead of bold yellow. If you never chose a
  color, the old yellow is cleared once. A color you chose is kept.
- **A splash at launch.** A splash shows the step it is on and a progress bar.
  The main window appears when it is ready.
- **The VOICE button.** A new **VOICE** button sits beside TUNE and MOX for the
  voice keyer. To take it off this device's main screen, turn off **Show the
  VOICE button beside TUNE and MOX** in **File > Settings... > Cores >
  Recordings**.
- **TX profile import.** In a remote window, importing a TX profile needs a
  2026.12.0 Core. Exporting works with older ones.

## Reporting

Report problems on [GitHub](https://github.com/boydsoftprez/NereusSDR/issues)
or on [Discord](https://discord.gg/xGGQedbFjB). Include the installed version,
operating system, radio model and firmware, and whether you use a local or
remote Core.
