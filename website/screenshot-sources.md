# Release-preview screenshots

Unmodified native simulator/test-render captures with simulated station data. No mockup-board images.

Recaptured on 21 October 2026 in the workspace look, at the original sizes, from branch `claude/ios-workspace-look` at `4ff934ec0`. Panadapter, receive and landscape were recaptured again on 22 October 2026 at `45c52b2dd`, after the final review's fixes. All four were recaptured once more on 22 October 2026 after the 7 and 10 radii (W11): landscape, receive and transmit at `e20d70b38` on an iPhone 17 simulator, panadapter at `d3207d2bb` on an iPhone 18 Pro Max simulator.

## iphone-panadapter.png

/Users/j.j.boyd/NereusSDR-crew/2026-10-21-phone-workspace-look-plan/followup-c-shots/fc-shots-iphone18pm/fix-band-markers-dark.png

SeveralDevicesScreenTests, iPhone 18 Pro Max simulator

SHA-256: `c28f97882b448d87fa99c1cda52727047c54b32fa9b776a0b2c55467bfa6d595`

## iphone-receive.png

/Users/j.j.boyd/NereusSDR-crew/2026-10-21-phone-workspace-look-plan/followup-c-shots/fc-shots-iphone17/upright-rx-panel.png

MainScreenShotTests, iPhone 17 simulator

SHA-256: `9fbc83502c20fe54c8bc1c06e6f83f79c9d7f0289b0e22ba605de4e1b1906bcd`

## iphone-transmit.png

/Users/j.j.boyd/NereusSDR-crew/2026-10-21-phone-workspace-look-plan/followup-c-shots/fc-shots-iphone17/native-txpanel-portrait-dark.png

TxPanelApprovedShotTests, iPhone 17 simulator

SHA-256: `ff67289412306367355236ed30ca5ce5dd80399ed8a0334be1e16dd82c6d7cc6`

## iphone-landscape.png

/Users/j.j.boyd/NereusSDR-crew/2026-10-21-phone-workspace-look-plan/followup-c-shots/fc-shots-iphone17/sideways.png

MainScreenShotTests, iPhone 17 simulator

SHA-256: `eb47f9538d9f5ae183442861ef1b1b391710146deeca11f355d20bef52bf07ca`

## desktop-rx-eq-spectrum.png

The receive equalizer shows a flat ten-band curve with Spectrum selected.
The fixture has no incoming audio. The image matches the
[manual original](../docs/manual/images/desktop-rx-eq-spectrum-original.png) byte for byte.

The desktop fixture used `look-dialog-release-rx-eq` on 12 December 2026 at `a896bbba8258483be31461f5045bb1437edbfbec`,
with [capture details in the manual](../docs/manual/images/README.md#desktop-dialogs-12-december-2026).
The original PNG is 2000 × 1440 pixels. Its SHA-256 is
`3d099138f5895023e3c225b28d70218fb414eced90c52a10e79fef1919361da4`.

## iphone-roundtable.png

Captured 12 December 2026 on an iPhone 17e simulator with iOS 27.2, portrait
1170 × 2532. The [phone fixture](../docs/manual/images/README.md#mobile-roundtable-12-december-2026) used
`cb81fe1597d33cc6d891ec076d06896374da04f0` plus the waterfall edge change.
`RoundtableUITests.testOneSheetTogglesAndBackStaysOnYourOwn`
saved `roundtable-ui-one-sheet-viewed.png` via `XCUIScreen.main.screenshot()`.
The native app used simulated stations without a Core or live waterfall. The
gallery file matches the [manual original](../docs/manual/images/iphone-roundtable-viewed-original.png)
byte for byte. The hero still uses the panadapter capture above.

Its SHA-256 is `7c147594df612949de70d671db5baa1d598b57c3900482b6bba280b85d8ea51a`.

## desktop-pa-gain.webp, desktop-watt-meter.webp, desktop-cw-peak-filter.webp

Made on 25 December 2026 by the program's test renderer while 2026.12.3 was
being built, in the black look, with sample data. No real station names or
addresses. The first two are cropped from the full page, the third is the whole
capture. The sources are in the release working folder
`NereusSDR-crew/release-2026-12-3-fixes/`, outside the repository. Take them
again from the final build if these screens change.

| Picture | Source | Crop (left, top, right, bottom) | Source SHA-256 |
| --- | --- | --- | --- |
| desktop-pa-gain.webp | `task-14-shots/pa-gain-finished.png` | 208, 182, 802, 478 | `1e9d034b6849aaf8e51d50b72386b32c2088ae54eb9ec78285ea98ba4d5bddc3` |
| desktop-watt-meter.webp | `task-21-shots/watt-meter-anvelina.png` | 213, 372, 877, 602 | `a7b8509c4f84dd8f9e284b1a1e1be90294db80936acf843fde804a57c9a0825c` |
| desktop-cw-peak-filter.webp | `task-20-shots/flag-cw-apf-local.png` | none | `38c682c795aaa11b4e8d76e1d581781d2897314a9f4660c55453bf52333bc16d` |
