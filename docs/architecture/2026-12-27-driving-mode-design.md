# Driving Mode on the iPhone and iPad: design

**Date:** 2026-12-27
**Author:** J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code
**Status:** Approved by JJ on 2026-12-27. The decisions in section 3 are his, made that day against the mockup. The calls in section 13 were listed for his veto and stand.
**Plan:** [2026-12-27-driving-mode-plan.md](2026-12-27-driving-mode-plan.md)
**Base:** `origin/main` at `c369046cb`. Every `file:line` below is on that tree unless it says PR 943, which means [boydsoftprez/NereusSDR#943](https://github.com/boydsoftprez/NereusSDR/pull/943) at `af0a2d7ae`.
**Applies to:** the iPhone and iPad app under `ios/`. The desktop, the Core and the station link do not change.
**Mockup:** [2026-12-27-driving-mode-mockup.html](2026-12-27-driving-mode-mockup.html). Open it in a browser. Its top buttons turn the phone sideways, show the iPad, put another device on the air and drop the link. Section 12 lists where the app differs from it.

---

## 1. Goal

Let someone operate from the phone while their attention is on the road. One page has a few large controls that are easy to hit and hard to get wrong: the frequency, a signal meter, a small band view, tuning, band, volume and PTT. Everything else is one tap away or on another tab.

It sits behind a switch, **Driving Mode**, that is off until someone turns it on. With the switch off the app is the same as today.

The starting point is PR 943 by Brian (funsutton), which adds a Driving tab with ten rows of large controls and a PTT. Those rows are kept, as this page's Settings.

## 2. Non-goals

- No change to what any radio setting does. Every control writes through the model the app already uses for it.
- No change to the Panadapter, Modes, Tools, Radio or Setup tabs, except the switch and the two haptic rows in section 9.
- No warning, prompt or extra confirmation around transmit.

## 3. Decisions

| # | Decision | Ruled by JJ, 2026-12-27 | Rejected |
| --- | --- | --- | --- |
| DM1 | **It is behind a switch** in Setup, General, Navigation. The switch is named "Driving Mode" and the tab "Driving". | "at a minimum, I wanna put it behind a switch"; "gate this mood on the settings screen". The names were recommended, and he then had the mockup updated with them. | Always on, as PR 943 has it; the name "Mobile". |
| DM2 | **The page is for operating while driving:** larger buttons, less to mess up. | "operating while distracted driving ie larger buttons less to mess up on the screen" | A page of settings with PTT under it, as PR 943 has it. |
| DM3 | **It has a real S-meter** and a small band view with a spectrum over a waterfall. | "We need an s meter"; "one represents real time and the other represents historical" | A signal number alone. |
| DM4 | **The band view stays small all the time.** | "lock in the small strip" | Growing when touched, which covers mute, band and volume; hiding until tuning. |
| DM5 | **Dragging the band view tunes, with the wheel's haptics.** | "bring the haptics into that as well" | Haptics on the wheel only. |
| DM6 | **A tap on the band view lands on the slice's nearest step.** | "yes, land on the nearest step" | Jumping to the nearest station. |
| DM7 | **A tap on the frequency brings up a tuning wheel** with a large rolling readout and haptics, moving by the set step. | "bring forward our slider dial and its haptics" | Arrows and dragging only. |
| DM8 | **A tap on the slice letter opens a large page to switch slices.** Each tile has the letter in its color, the frequency, the band and the mode, in large text and without pictures. | "quick large format friendly way to switch"; "take the pictures off and make the text bigger" | A live band picture on each tile. |
| DM9 | **PTT always transmits on the slice in view.** | "yes, PTT should always follow the slice I'm looking at" | Transmitting on the transmit slice, whichever is in view. |
| DM10 | **The Settings page puts noise, RX width and RF power on top, large.** The other seven rows sit below. | "yes your recommendations" | Ten equal rows. |
| DM11 | **A lock blocks everything except PTT, volume and mute.** Holding a button unlocks it. | "a lock that locks input except ptt"; "keep volume and mute working" | Leaving PTT as the only live control. |
| DM12 | **No seek.** The tune arrows always move by the step. | "No seek" | Arrows that jump to the next strong signal. |
| DM13 | **No spoken frequency.** | "No spoken" | Speaking the frequency after tuning. |
| DM14 | **PTT from a headset or steering wheel button is on hold.** | "I like it but hold on that" | Building it with this page. |
| DM15 | **The slice button is two buttons.** The letter opens the slices, the mode opens a page of every mode the Core offers. The six large buttons and PTT keep their sizes and places. | "Needs a mode button for driving mode" (2026-12-28); he then approved the mockup. | A mode that shows on the slice button and changes only on other tabs. |

## 4. What exists today

- **PR 943** adds the tab, its steering wheel glyph, ten rows and a rectangular PTT. It has no switch, meter bar, band view, tuning, band, volume or slice control. Its rows use the Modes tab's and TX panel's own models, so a change shows in both places. It also stops the hidden page's PTT from taking touches, and counts the tab for "Keep screen on".
- **Three fixes for PR 943** exist on a local branch and have never been built or tested: a drag on a level ends where the finger lifts, a touch taken away sends nothing more, and RF power and tune power keep the band's limits.
- **The tab bar** draws every case of `AppTab` (`ios/NereusApp/App/TabBar.swift`), and the root keeps every tab's screen alive behind the one showing (`App/RootView.swift:196-215`).
- **Making a slice active does not move transmit.** Only `tx.setTxSlice` does (`Band/BandSlicesModel.swift:1099-1127`). The Core refuses it while nobody holds transmit ("Take transmit on this device first.", link document, `verbs-tx-set-tx-slice`).
- **`tx.key` names no slice** (link document, the verb table). It keys the transmit slice.
- **The transmit badge moves at the touch,** before the Core answers (`BandSlicesModel.swift:1141-1145`), so `txSlice` on the phone is not proof that transmit moved.
- **The dial** keeps a slice's offset from a whole step (7.236.400 goes to 7.237.400 at 1 kHz) and bumps on each whole kilohertz (`ios/NereusKit/Sources/NereusBand/DialModel.swift`).
- **"Snap tap-to-tune to step" is off by default** (`App/PhoneSettings.swift:111`), so a tap on the Panadapter lands exactly where the finger was unless the operator turned it on.
- **Mute** silences this phone only, and the Core then sends it no sound (`App/AppModel.swift:530-539`). **Volume** is the slice's AF gain at the Core (`Main/RxPanelModel.swift:336`).

## 5. The road page

Top to bottom, upright:

| Part | What it shows and does |
| --- | --- |
| Top row | The slice button (letter in its color, arrow), the mode button (mode, arrow), the link dot, the lock and Settings. Both buttons are 44 points high. A long mode name gets smaller type; the rest of the row keeps its size. |
| Frequency | As large as fits. A tap opens the wheel (section 6.2). |
| S-meter | A bar from S1 to +60 with a peak marker, and the reading in words. S-units are shown whole, whatever "Show decimal point in readouts" says; dBm and uV follow that setting. |
| Band view | About 50 kHz of spectrum over its waterfall, with the slice's frequency on a fixed center line in the slice's color and its passband shaded. |
| Six buttons | Tune down, band, tune up. Volume down, mute, volume up. |
| PTT | The rest of the height: "PTT", and "Tap · slice A". |

**Sideways,** PTT fills the right edge from top to bottom, the meter sits beside the frequency and the six buttons are one row. **On an iPad** the same page is scaled up. Nothing scrolls on the road page at any size the app supports, down to an iPhone SE.

**While this phone transmits,** by PTT, VOX, CW or a voice message:
- The meter becomes transmit power, with SWR beside it.
- PTT turns full red with TX and the clock, which counts from when this phone went on the air.
- The TX pill with Stop takes the place of the link dot, lock and Settings. Stop and a tap on PTT both end the transmission. After either, VOX stays on.
- Tuning, the band view, band, mode and slice are grayed. Volume and mute still work.

**The band view's picture:**
- The page takes the display subscription the band already has for the pan that holds the slice in view, and asks it for a 50 kHz view centered on the slice. It opens no second one.
- That ask never replaces the Panadapter's saved zoom (`BandModel.requestView(_:byHand:)` with `byHand` false).
- Leaving the page puts back the view the Panadapter had, unless the slice moved out of it or CTUN is off. Then the slice is in the middle at that view's width.
- The page's 50 kHz never reaches the band stack. A band change on the page sends the Panadapter's own view to be saved with the spot it leaves, and a saved spot that brings a view of its own changes what the Panadapter gets back. The page keeps its 50 kHz centered on the slice.
- When the phone's data mode or the Core sends no display, the band view says so in its own space. A tap on it then does nothing, as there is nothing to aim at. A drag still tunes, and everything else on the page still works.

## 6. Tuning

One rule for the whole page: **every way of tuning lands on a whole multiple of the slice's step.** From 7.236.400 at 1 kHz, up goes to 7.237.000 and down goes to 7.236.000.

### 6.1 Arrows and the band view

- **Arrows:** one step a press. Holding one repeats after 0.5 s, then every 0.13 s.
- **Drag on the band view:** the band moves with the finger, so dragging left tunes up. The frequency changes by the distance dragged and rounds to the step.
- **Tap on the band view:** tunes to the step nearest the finger. With no band picture it does nothing.
- The Panadapter's Touch settings (drag, tap, snap and the double tap) do not apply here.

### 6.2 The wheel

- It takes the place of the six buttons. PTT, the meter and the band view stay where they are.
- The frequency's digits roll in cyan as the wheel turns, with the digits below the step dimmed.
- The wheel is marked with frequencies. Notches are 24 points apart, twice the app's thumbwheel. Rolling left tunes up, unless "Reverse dial direction" is on.
- It coasts when flicked, for at most about 15 steps: the app's coasting with a top speed of 7 radians a second in place of 40.
- "Step" opens a page of the Core's steps as large buttons. "Done", or a second tap on the frequency, closes the wheel. It also closes after 4 seconds without a touch, and when this phone keys.

### 6.3 Haptics

- A light tick on each step and a firm bump on each tenth step, for the wheel and for a drag on the band view.
- One firm bump when a tap on the band view tunes, and one when the lock goes on or off.
- They follow the app's two dial haptic switches (section 9) and its limit on how often a tick may play.

## 7. Band, mode, volume and slices

### 7.1 Band

"Band" opens a page of large buttons, one for each band the Core offers, with the current one lit. Another band opens through the Core as it does from the Panadapter's band grid, and the page closes. The lit band only closes the page.

### 7.2 Volume and mute

- Volume moves the slice's AF gain by 5 a press, and repeats while held. On a slice this phone only listens to, it moves this phone's own level for it.
- Mute silences this phone only. The button turns amber and reads "Muted, Tap to hear".
- Volume up while muted also unmutes. Volume down does not.

### 7.3 Slices

- The slice page lists the slices this phone controls, with the one in view lit. It scrolls if a radio runs more slices than fit.
- A tap makes that slice active and closes the page. Transmit does not move until PTT.
- "New slice" is shown until the radio's own slice limit. It adds a slice, puts it in view and opens the band page so the operator can pick its band.
- At the limit "New slice" stays in place, grayed, with the app's words for the limit.

### 7.4 Mode

- The mode button opens "Mode", a page like Band's: one large button for each mode the Core offers, in the Core's order, with the slice's lit. The 14 usual modes fit an iPhone without scrolling, upright and sideways. The two experimental RADE2 modes carry the Modes tab's asterisk.
- A tap changes the mode of the slice in view, of no other slice, and closes the page. The lit mode only closes the page. Transmit does not move.
- The button is grayed when the slice button is, and also with no slice in view, where it reads "--", or when this phone only listens to the slice. If this phone goes on the air with the page open, it closes to the road page.
- If the Core refuses the mode, the page the pick returns to shows the Core's words.

## 8. PTT

The whole rectangle is the button. One tap keys and a second unkeys. A touch that moves more than 10 points is a swipe and does nothing.

A tap is read in this order, and the first line that applies is the one that happens:

| When | What the tap does |
| --- | --- |
| This phone is transmitting | Unkeys. Always, whatever slice is in view and whether or not the page is locked. A voice message of this phone's stops with the same tap. |
| Transmit is on its way to a slice from an earlier tap | Cancels it. Nothing keys. |
| This phone's voice message waits to repeat, and the radio is off the air | Stops the message. Nothing keys, as today. |
| The slice in view is one this phone only listens to, or there is none | Nothing keys. The page says who controls the slice, or that there is none. |
| Another device holds transmit | The app's question about taking transmit. Taking it moves transmit to the slice in view and never keys. The next tap keys. |
| This phone holds transmit, on the slice in view | Keys. |
| This phone holds transmit, on another slice | Moves transmit to the slice in view, then keys. |
| Nobody holds transmit | Takes it (`tx.take`), moves it to the slice in view if it is on another, then keys. |

Rules for the last two lines, where transmit may have to move before it keys:

- **Keying waits for the Core's accepted answer** to the take and to `tx.setTxSlice`. The phone's own transmit badge is not an answer (section 4).
- **It all happens within 2 seconds of the tap, or nothing keys.** The page then says "Transmit did not move to slice B. Tap PTT to try again." An answer that comes later never keys.
- **Anything that changes what the tap meant cancels it:** another slice in view, another tab, the app leaving the screen, the link dropping, or another device taking transmit.
- While it waits, PTT reads "Moving to slice B" and the slice and mode buttons are grayed.
- **A refusal never keys.** The page shows the Core's words, with its Take transmit button where the Core offers one.

Transmit stays on that slice afterward. Leaving the Driving tab does not move it back.

### 8.1 PTT as VOX's button

Asked for by Brian (W4KZO), 2026-12-29: a long press turns PTT into a VOX on/off button, and another turns it back, "in a similar way to the lock button".

- **The hold** is the lock's: 0.8 s, the button fills, a firm bump. The finger may drift on the button; off it, or lifted early, it has let go. A lift after a whole hold is not a tap.
- **Switching never turns VOX on.** Going back to PTT turns it off, so the radio never keys by a voice while the button says PTT.
- **A tap turns VOX on or off.** On goes through the table above, with its 2 second limit and its cancel rules, and arms VOX where PTT would key. It is also refused in CW and without this phone's microphone line, with the app's present words. Off always goes, and overtakes an arm still waiting for the microphone.
- **On the air every press is a tap,** however long: as PTT it unkeys and leaves VOX as it was, as VOX's button it also turns VOX off. A hold does nothing there, nor while transmit moves, nor on a locked page.
- **How long is a hold:** the touch's own times decide at the lift, not only a timer. An app that was busy heard of the lift before its timer ran, and a 1.2 s hold keyed as a tap (seen in the simulator).
- **The button says so:** "Hold for VOX", or "Hold for PTT", in small type under its words, hidden while a hold does nothing (Brian, on trying it in the simulator).
- **The face:** "VOX" with "Off · tap" on the plain button face; "On · slice A" in amber, naming the slice VOX keys, which another slice in view does not change; PTT's own red, waiting and other-device looks otherwise. Another device's VOX does not show as on here.
- It is PTT when the app starts, and stays VOX's button through another tab, as the lock stays on. The Settings page's PTT is the same button.

## 9. Setup

**The switch** is the first row of Setup, General, Navigation, under the heading "Driving":

> **Driving Mode**
> Adds a Driving tab with a few large controls and PTT, for use on the road

- It is kept on this device and is off by default. It is not sent to the Core or to other devices.
- **Off:** no Driving tab. The tab bar has its five tabs at their present size, and the page is not built at all.
- **On:** the Driving tab stands second, after Panadapter. The iPad's tabs narrow from 132 to 116 points so six fit its narrowest screen.
- If the app was last on the Driving tab and the switch is now off, it opens on Panadapter.
- "Keep screen on" counts the Driving tab as it counts the Panadapter.

**The dial haptic rows** on the same page are grayed today while the tuning dial is Off. They and "Reverse dial direction" are also live while Driving Mode is on. The line under them then says "On the Driving page the firmer bump is on every tenth step.", after the line about the step when a dial is chosen and by itself when the dial is Off.

## 10. The Settings page and the lock

### 10.1 Settings

The slice button, mode button and link dot stay at the top, with "Done" at the right. The slice and mode pages opened from here close back to Settings. PTT stays at the foot, or at the side when sideways.

| Row | − and + | Beside it |
| --- | --- | --- |
| **Noise** (large) | | NB, NR with its list, ANF, SNB |
| **RX width** (large) | The next filter preset | |
| **RF Power** (large) | A twentieth of the range, up to the band's limit | |
| Step | The Core's next step | |
| AGC-T | 5 | AUTO |
| Mic gain | 1 dB | |
| Tune Power | A twentieth of the range, up to the band's limit | |
| TX width | The high edge by 100 Hz | = RX |
| VOX | 2 dB | The VOX button is the row's label |
| Anti-VOX | 2 dB | The Anti-VOX button is the row's label |

- The large rows are 71 points tall upright and the others 44. All ten fit an iPhone with a 402 by 874 point screen without scrolling. Smaller screens scroll. Sideways and on an iPad they stand in two columns.
- The rows behave as PR 943 built them, with the three fixes in section 4. A level can also be dragged, and a tap on its bar does nothing.
- A grayed row gives its reason, as in PR 943.

### 10.2 The lock

- The padlock beside Settings turns it on with one tap. The wheel closes if it is open.
- **Blocked:** tuning, the wheel, the band view, band, mode, slice, Settings and the tab bar. They are grayed. The frequency, meter and band view keep showing at full brightness.
- **Not blocked:** PTT, volume, mute, the TX pill's Stop, and any question or notice that a PTT tap brings up.
- The padlock and Settings give way to an amber "Hold to unlock" button. Holding it for 0.8 s unlocks, and it fills as it is held. Letting go early leaves the page locked.
- A tap on something blocked shakes that button.
- The lock lives on this page only. It is not the slice's own lock, and the Core does not know about it.
- It stays on when the screen sleeps, the operator uses another app or the link drops. It is off when the app starts.
- If something outside the page opens another tab, that tab works as usual, and the Driving page is still locked on return.

## 11. Architecture

Everything is in the phone app. Existing models do the work; the new pieces are small and testable without a screen.

| Piece | What it does | Depends on |
| --- | --- | --- |
| `PhoneSettings.drivingMode` | The switch, under `phone.driving.enabled`. | `UserDefaults` |
| `AppTab.shown(drivingMode:)` | The tabs to draw, in order. The tab bar and root use it in place of `allCases`. | The switch |
| `DrivingModel` | What the page is showing (road, settings, wheel, band, modes, slices, steps), the lock, and the wheel's timer. | A clock the tests supply |
| `DrivingTuning` | Turns arrows, drags, taps and wheel notches into whole-step frequencies and haptic events. | `BandSlicesModel`, `DialHaptics` |
| `DrivingTransmit` | Section 8's table: one tap in, then unkey, key, move and key, ask, or a reason. | `TransmitModel`, `TransmitTakeModel`, `BandSlicesModel` |
| `DrivingBand` | The small spectrum and waterfall, and lending the pan's view to the page and giving it back. | `BandModel`, `BandSubscriber` |
| The page's views | The road page, wheel, band, mode, slice and Settings pages. | The models above; PR 943's rows |

Changes to existing pieces:

- `BandSlicesModel.sendTransmitSlice` gains an answer for its caller: accepted, refused with the Core's words, or not reached. Its present callers are unchanged.
- `DialModel` gains two options, off by default: land on whole steps, and bump every tenth step. The three dials on the Panadapter keep today's behavior.
- `DialFeel` gains a second preset for the page's wheel (section 6.2).
- `PttTapSurface` takes the whole rectangle, as in PR 943.

**Errors.** A refused write shows the Core's words on the page and puts the Core's value back, as elsewhere in the app.

| Situation | What the page does |
| --- | --- |
| Link lost | "Lost" beside the link dot, "--" on the meter, PTT reads "No link", and every radio control is grayed. The page stays up while the app keeps it there. |
| A listened slice in view | Tuning, band, mode and the receive rows are grayed with who controls it. |
| The slice's own lock is on | Tuning is grayed with "Slice A is locked." |
| A Core that lists no steps or bands | That control is grayed with "Needs a newer Core". |
| A Core that offers no modes | The mode page says "Needs a newer Core" and has nothing to tap. |
| A Core without remote transmit | PTT is dimmed, and a tap says why, as today. |

**Accessibility.** Every control has a spoken name and value. The wheel and the band view can be adjusted by VoiceOver, one step at a time. VoiceOver unlocks with one action in place of the hold. Reduce Motion stops the rolling digits and the shake.

## 12. Where the app differs from the mockup

- The mockup clicks and, where a browser allows it, buzzes. The app uses the phone's haptics.
- The mockup's bands, modes, steps, filter widths, noise reductions and ranges are examples. The app uses the Core's.
- The mockup stops at four slices and gives a new one a band by itself. The app follows the radio's limit and opens the band page (section 7.3).
- The mockup starts with the switch on, so its page can be seen. The app starts with it off.
- The mockup has no "Moving to slice B" state, because its transmit moves at once.
- The mockup shows long mode names in one smaller size. The app uses the largest that fits. Where "Lost" or "Offline" stands beside a long name on the narrowest phone, the mode button leaves out its arrow.

## 13. Settled calls, listed for veto

Shown in the mockup or said in the discussion, with no objection:

1. The switch is off by default.
2. The six buttons are tune down, band, tune up, volume down, mute and volume up.
3. Tuning, band, mode and slice are grayed while transmitting.
4. Mute is this phone's only, volume belongs to the slice, and volume up unmutes.
5. Transmit moves when PTT is pressed, not when the slice is switched, and stays there.
6. When another device holds transmit the app asks before taking it, as it does today.
7. The wheel's notches are twice as wide, it coasts about 15 steps, and the firm bump is on every tenth step.
8. Only slices this phone controls are listed.
9. The lock stays on through sleep and app switching, and is off when the app starts.

Settled while writing this:

10. A tap that has to move transmit keys within 2 seconds or not at all (section 8).
11. Every way of tuning on this page lands on whole steps (section 6), whatever "Snap tap-to-tune to step" says on the Navigation page.
12. "New slice" opens the band page, so the operator picks the band (section 7.3).
13. Tapping the band you are already on closes the page. On the Panadapter it steps through that band's saved frequencies.
14. The two dial haptic switches and the direction switch apply here (section 9).
15. Volume moves by 5.

## 14. Requirements and verification

Numbered after R-IOS-61 in the table of [2026-09-23-iphone-app-design.md](2026-09-23-iphone-app-design.md). "Software" is the app's unit tests, "Integration" its picture and UI tests and a real Core, and "Device" JJ's phone.

| ID | Requirement | Evidence |
| --- | --- | --- |
| R-IOS-62 | The switch (DM1, section 9): off by default, kept on the device; five tabs and no Driving page when off, six when on; the saved tab falls back to Panadapter. | Software: the tab list and the saved tab for both settings. Integration: pictures of the tab bar with the switch off match today's; a UI test turns it on and off. |
| R-IOS-63 | The road page (DM2 to DM4, section 5): every part at every size without scrolling; the transmit state; the band view's 50 kHz view lent and given back. | Software: the view asked for and restored, and the saved zoom unchanged. Integration: pictures on the iPhone SE, an iPhone upright and sideways, and an iPad, compared with the mockup; the band view against a real Core. Device: readable at arm's length in a mount, parked. |
| R-IOS-64 | Tuning (DM5 to DM7, DM12, section 6): arrows, drag, tap and wheel land on whole steps; repeat, coast, close and haptic rules. | Software: frequencies and haptic events for each input at several steps, in both directions, from an offset frequency; the Panadapter's three dials unchanged. Device: the feel of the wheel and the drag. |
| R-IOS-65 | Band, mode, volume, mute and slices (DM8, DM15, section 7). | Software: each write, the mode's for the slice in view alone, the slice limit, and mute with volume up. Integration: a UI test of each page. |
| R-IOS-66 | PTT (DM9, section 8): every line of the table, the 2 second limit, and every cancel rule. A tap never keys a slice other than the one in view. | Software: each line against `FakeStation`, including a late answer, a refusal, a second tap, a slice change and a lost link while transmit moves, with no `tx.key` sent in any of them. Integration: a UI test of the whole-rectangle button and a swipe. Device: JJ's phone and radio into a dummy load, with two slices on different bands, and with another device holding transmit. |
| R-IOS-67 | The Settings page (DM10, section 10.1): the ten rows in their order and sizes, with PR 943's behavior and the three fixes. | Software: PR 943's tests and the fixes' tests. Integration: pictures upright, sideways and on the iPad. |
| R-IOS-68 | The lock (DM11, section 10.2): what it blocks and what it does not, the 0.8 s hold, and when it stays on. | Software: every control's state while locked. Integration: a UI test that pokes each blocked control, then keys and unkeys while locked. Device: poked in the mount, parked. |
| R-IOS-69 | PTT as VOX's button (section 8.1): the hold, a tap on and off, VOX off on the way back, and no switch on the air or locked. | Software: each rule against `FakeStation`, with no `tx.key` sent and VOX written only by a tap or the way back. Integration: a UI test of the hold under a real finger. Device: a phone and radio into a dummy load. |

A build with the switch off is also compared with the build before it on JJ's phone: same tabs, same Panadapter.

## 15. Delivery

- The work starts from Brian's commits in PR 943, so they keep his name, on a branch in this repository. His own branch is not touched. What is said on PR 943, and when, is JJ's decision.
- The three fixes in section 4 are built and tested as part of this work.
- PR 943's changes to the user manual, the change log and the phone design document are rewritten for this design. The phone design document gains DM1 to DM15 and R-IOS-62 to R-IOS-68.
- The band view is built first and tried against a real Core, because it is the only part the app has nothing like today: a second, smaller picture from a pan whose own tab is hidden. If the band's subscription cannot serve it as section 5 says, the work stops there and the finding goes to JJ.
- It ships as one piece. The switch is not a way to ship a half-built page.

## 16. Out of scope

- PTT from a headset, a Bluetooth button or the steering wheel (DM14). It is R-IOS-15 in the phone design and stays there.
- Seek, station-finding and spoken frequency (DM12, DM13).
- CarPlay, the lock screen and widgets.
- A recorded CQ button on this page.
- The desktop and the Core.
