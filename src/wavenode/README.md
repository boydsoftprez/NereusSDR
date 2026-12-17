# WaveNode 2026.12.11 (WD5Y)

Independent WaveNode WN-2 monitor. Own executable, settings and installer;
it does not link, launch or require NereusSDR.

- Direct WN-2 USB via FTDI D2XX (COM fallback), 64-byte status packets,
  14-byte control packets and 1050-byte fast frames.
- Container-style panel: cross-needle power/SWR meters, four temperature
  readouts, DC/band/status, amp buttons and Output Spectrum.
- Two faces, chosen from the header: **Modern** (the WaveNode 2026.12.11
  arrangement) and **Classic** (the Nereus container arrangement). Each keeps
  its own saved item layout.
- Both faces carry the same buttons: the four amp switches (Amp, Stby/Rdy,
  Lo/Hi Pwr, Pwr), Hold, Peak/Avg, SWR Protect and SWR Reset, plus the
  Output Spectrum toggle.
- Output Spectrum reports **Shdr** (worst out-of-band shoulder, dBc) for
  voice/CW/AM and **IMD3** when a proper two-tone pair is present.
- Edit mode: move/resize items (saved); right-click a gauge for sensor, title,
  auto/fixed full scale.
- Settings: HKCU\Software\WD5Y\WaveNode

## Build (Windows, Qt 6.12)

    cmake -S . -B build -G "Visual Studio 18 2026" -A x64 ^
      -DCMAKE_PREFIX_PATH=C:/Qt/6.12.0/msvc2022_64
    cmake --build build --config Release --target WaveNode

Deploy Qt beside the exe:

    C:/Qt/6.12.0/msvc2022_64/bin/windeployqt.exe --release --no-translations ^
      build/Release/WaveNode.exe

The same source remains in the wd5y tree under src/wavenode as an optional
target (`-DNEREUS_BUILD_WAVENODE=ON`), but it is off by default and is not part
of the Nereus build or installer.
