# Transverter mockup: where each piece comes from

The mockup is [`transverters.html`](transverters.html). Open it in a browser from this folder (it
loads `img/`). "Mark new parts" in its top bar outlines new parts (dashed) and moved real parts
(dotted).

## Captures

- Tool: `nereus_visual_preview --workspace-preview --size 1512x869 --dpr 2 --profile mac-1512x869@2`,
  with a scratch test home, never a live settings file.
- Build: `25f72b44c` (this branch with main merged in, December 22), plus the `menu-band-stack` preview
  scene. Exception: `mb-menus` is from October 25; its GEN row was checked against today's menu.
- Fixture: the preview's ANAN-G2. OZ1CT runs a 7000DLE; the screens these pieces come from are the
  same on both.
- Main window: scenes `look-two-band` and `menu-band-stack`, 1512 x 869 logical. Setup: the 59 `look-dialog-setup-*`
  scenes, 900 x 650 logical.
- Images are lossless WebP, pixel-identical to the PNG captures.

Kinds: **Real** is a capture shown as captured. **Moved** is a real capture cut and placed
elsewhere. **New** is drawn, only where nothing exists yet, in that component's conventions.

## Main window

| Piece | Kind | Source |
|---|---|---|
| Window, pans, waterfalls, right panel, status bar | Real | `look-two-band`; with the Band Stack panel open, `band-stack` |
| Slice flags (header, frequency box, S-meter, tab row) | Moved | The real flags, cut and moved down by one line to make room for the IF line |
| Transverter tag ("144H") | New | Sits after the TX badge in the SPLIT badge's place and geometry (`VfoWidget`: 36 x 18, radius 3, bold 10 px, header spacing 2), in the workspace amber role (`kBadgeWarnBg`, `kAmberBorder`, `kAmberText`). Dashed outline when receive only |
| IF line ("IF 28.120000 MHz · Jack XVTR IN") | New | The flag's access-line convention (`color: #c8d8e8; font-size: 10px`) |
| Receive antenna button on a transverter | New | Real position and font; shows the jack in `kTextInactive` (the real disabled-button grey), tooltip "Set by 144H in Setup" |
| Receive antenna button on HF | Real | The real button in its `#4488ff`; clicking opens the real antenna menu (`rx-ant-popup` capture), and the check mark moves to the slice's pick |
| Frequency digits | New | The flag's own font (Menlo bold 24 px, `#00e5ff`), checked against the captured digits. Above 1 GHz the real `VfoWidget::updateFreqLabel` format ("1297.000.000") |
| Mode "USB" on the flag, status bar and RX applet | Moved | The real "USB" glyphs from slice B's flag |
| "Not receiving" line | New | The flag's existing amber notice convention (`m_outputNotice`: `kAmberText`, 10 px, word wrap). The flag's background and borders extend to hold it |
| Pan scale labels | New | Redrawn at the captured pitch (25 kHz lines, two decimals and five ticks to a label, as `drawFreqScale` gives at that step, `#dcdce1`), slice line over them as captured |
| Band-plan strip | New | Blank: the captured ARRL plan has nothing above 54 MHz (`drawBandPlan` draws the selected plan at the pan's frequency; RAC Canada would show 2 m segments) |
| Pan toolbar | Moved | Real buttons placed one by one from the capture geometry. VAX and ATT are the real +TNF button relabelled (bold 11 px), because the old strip shows through the originals |
| BAND flyout | Real | `look-menu-pan-flyout-band--popup` and the active BAND button (`flyout-toolbar-active`) |
| Transverter row in the flyout | New | The flyout's own 48 x 26 buttons on its 50 x 28 pitch, after WWV |
| TX badges and pan TX chips | Moved | The real lit and unlit badges and the red TX chip, swapped when the transmit slice changes |
| TX applet | Real | `tx-applet`, from the TX Processing layout |
| Disabled MOX, TUNE, VOX, 2-Tone | New | The real disabled-button look (the SWR Prot button), with the reason on hover |
| Toast messages | Mockup only | They stand in for what the real app would do off screen (for example where a removed transverter's slice goes) |
| Filter label in the status bar | New | `AlexController`'s own text and rule, for the bands the first receiver hears |
| Band item in the status bar | New | The real item's font and colors, with the transverter's name |
| Band Stack panel | Real, list New | The panel, title and close button are the capture. The list is drawn to `BandStackRowList.cpp`'s sizes and colors so it can change; the transverter sections are new |
| Right-click list on a band button | New | `BandStackPopup.cpp`'s sizes and colors, checked against the `band-stack-popup` capture |
| Band zoom | New | Spectrum and waterfall noise are tiles of the capture; the span follows `BandPlanManager::bandView` and the labels `scaleFreqStepHz` |
| Previous band, Next band | Mockup only | Stand in for the band keys |
| Left as captured | Real | S-meter readings, waterfall and spectrum content |

## Menu bar: Band

| Piece | Kind | Source |
|---|---|---|
| Menu bar, Band menu, HF submenu | Real | `mb-topstrip`, `look-menubar-band--popup`, `look-menubar-band--sub-hf--popup`; HF, GEN and WWV rows act on the active slice |
| Transverters row | New | The real menu-row style (13 px, highlight `#2f5f92`); the popup widens to fit it. It takes the place of the hidden "&VHF" submenu (`MainWindow.cpp:16537-16541`) |
| Transverters submenu | New | The real HF submenu's metrics; disabled entries in `kTextInactive` |

## Setup

| Piece | Kind | Source |
|---|---|---|
| Setup tree | Real | Stitched from the 59 Setup captures: 72 rows, 42 device px each, scrolling by whole rows as the real tree does. Every leaf opens its page with its own captured selected row. The scroll bar is drawn to the captured thumb (10 x 266, radius 5, `#2c2c31`) |
| Collapsed category arrow | Moved | The captured branch arrow, turned to point right. Clicking a category collapses or expands it (the real tree also selects the row on a single click; the mockup does not) |
| Every page other than Hardware Config and PA Gain | Real | Its own `look-dialog-setup-<page>` capture. Clicks on it show a note that transverters do not change it |
| Hardware Config tabs: Radio Info, Antenna / ALEX, OC Outputs, Calibration | Real | `hw-radio-info`, `hw-antenna`, `hw-oc-hf`, `hw-calibration` |
| Transverters tab | New | The real tab colors and size, between OC Outputs and Calibration (where the hidden XVTR tab sits). Calibration moves right |
| Transverters page | New | Built from the Setup widgets on the captured pages: group titles over boxes, spin boxes, combos, check boxes, radio buttons, 13 px labels, help text (`#909096`), the amber note color |
| Antenna Control | Moved | Real grids. The XVTR rows go (the rest moves up), the RX columns sit on a tighter pitch, and a new Transverters column (New) names the transverters that use each row |
| Antenna / ALEX subtabs Alex-1 and Alex-2 Filters | Real | `hw-alex1`, `hw-alex2` |
| OC Outputs HF and SWL subtabs | Real | `hw-oc-hf`, `hw-oc-hf-scrolled`, `hw-oc-swl` |
| OC Outputs > Transverters subtab | New | Built from the real SWL subtab (same grid and reset button), one row per transverter, then the real TX pin action box from the HF subtab for the transverter group |
| PA Gain | Moved | Real table (`pa-gain`, `pa-gain-scrolled`). The XVTR row goes; one row per used transverter follows WWV with no header, made from real rows. A receive-only transverter shows "receive only" in place of its gain |
| Transverters subtab titles | New | Copy the real SWL subtab's title pattern, colon included (`OcOutputsSwlTab.cpp`) |

## Diversity

| Piece | Kind | Source |
|---|---|---|
| Diversity window | Real | `look-dialog-diversity` |
| Disabled on a transverter that uses the RX2 jack | New | Everything but Close greyed, with the reason in the window's own status line |

## Not covered

- Pages' own controls (other than on the transverter pages) are pictures; they do not respond.
- Subtabs inside unrelated pages (Your Cores, NR/ANF, 4O3A, RF-Kit) show their first subtab only.
- Waterfalls and spectra are static.
