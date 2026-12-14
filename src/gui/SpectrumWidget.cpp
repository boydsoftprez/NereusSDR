// =================================================================
// src/gui/SpectrumWidget.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/display.cs, original licence from Thetis source is included below
//   Project Files/Source/Console/console.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-13 - roundtableInspectorSpot lines the inspector up by the width
//                it is drawn at. Brian Sutton (W4KZO), AI-assisted via Claude
//                Code / Opus 5.5.
//   2026-12-12 - Keep the clicked fold's rooms through inspector relayout.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - Round the visual notch depth before subtraction.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - #864. Retire pending local rows on a diversity switch.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-06 - Band plan edges: cyan dashed lines at the selected plan's
//                outer edges, with their own View switch (off by default),
//                saved as "True"/"False" like the band edge switch.
//                DH1KLM, AI-assisted via OpenAI Codex; default and storage
//                by J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-05 - Issue #813: a local pan reduces at its engine's display
//                decimation (ReducerConfig::decimation): ceil(width / N)
//                columns over the same span, N pixels wide on the
//                waterfall and one point each joined by lines on the trace
//                (the pipeline's joinColumns), as Thetis draws them
//                (display.cs:1139-1141, 5241-5242, 5376-5377, 7582-7590
//                [v2.10.3.14]). The extended view stays at one column per
//                pixel.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-02 - The dynamic overlay's painter ends before its texture
//                upload is described, so the upload shares the image
//                instead of deep-copying it every frame (about 15% of the
//                screen thread in a stack sample of the combined build).
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-02 - A waterfall tick waits for the frames that arrived before
//                it to come back from the reduction thread
//                (flushDeferredWaterfallTicks), so the rows of a
//                screen-thread stall are the stall's own frames instead of
//                the last row from before it repeated. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-11-30: Lookup on QRZ asks the window's QRZ container
//               (setQrzLookup); without one it opens the call's QRZ page.
//               Brian Sutton (W4KZO), AI-assisted via xAI Grok. History
//               line added in review by J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code (Opus 5.5).
//   2026-11-30 - Rewound, the past spectrum goes through the pan's own
//                spectrum averaging (the live plane's settings, its own
//                average, fresh on entering, leaving or a jump in time)
//                and the visual notch, and an answer is drawn on the next
//                display tick like a live frame (JJ: playback "jittery",
//                "ignoring the display settings"). J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-11-30 - Rewind asks the Core for the row just below the rows
//                shown too, which the GPU blend weighs into the bottom
//                line; a change of your line's font alone repaints the
//                tag child again. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-11-30 - The waterfall ring holds kWaterfallRingMarginRows rows
//                below the rows shown, so a picture held back after a
//                stall shows real older rows at its bottom edge, on the
//                GPU and in drawWaterfall, instead of the oldest row
//                repeated. Everything that counts rows shown reads
//                m_wfVisibleRows. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-11-27 - Frames waiting for the reduction thread go to it as one
//                job and are drawn in order when it returns; a backlog
//                over 8 frames is logged once. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-11-26 - The spectrum's per-frame reduction (detector, averaging,
//                replan fade, visual notch, extended wings' composition,
//                the waterfall row's median for NB Blank) runs on the pan's
//                own reduction thread (submitSpectrumLinear,
//                PanSpectrumPipeline); the screen thread takes the settings
//                and draws the reduced rows (screen-thread plan, D7).
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-27 J.J. Boyd / KG4VCF : after a screen-thread stall the local
//                 waterfall catches up over the next frames, at most two
//                 rows a frame and twice the row rate while more than a row
//                 behind, snapping beyond 0.5 s, instead of jumping every
//                 queued row at once; GPU glide and the QPainter path alike
//                 (WaterfallCatchUp, waterfallCatchUpRows) (screen-thread
//                 plan, D9). AI-assisted via Anthropic Claude Code.
//   2026-11-27 J.J. Boyd / KG4VCF : the Roundtable tag child is hidden
//                 while it has nothing to show, and a change repaints only
//                 the tags that moved or changed, old and new places; an
//                 overlay change that moves no tag repaints nothing
//                 (refreshRoundtableTagLayer lays the tags out without
//                 painting, layoutAndDrawRoundtableTags) (screen-thread plan,
//                 D6). AI-assisted via Anthropic Claude Code.
//   2026-11-27 J.J. Boyd / KG4VCF : the waterfall timestamp's 1 s tick does
//                 nothing while the pan is hidden; showEvent brings the
//                 stamp up to date (screen-thread plan, D8). AI-assisted via
//                 Anthropic Claude Code.
//   2026-11-27 J.J. Boyd / KG4VCF : resizing no longer freezes the
//                 spectrum. The waterfall and the two GPU overlays are
//                 shown from pixel buffers kept in 256 px buckets
//                 (BucketedImage), are no longer memory-locked, and a size
//                 that needs a new buffer waits until 150 ms after the last
//                 resize (m_resizeSettleTimer) with the previous textures
//                 drawn scaled (screen-thread plan, D7). AI-assisted via
//                 Anthropic Claude Code.
//   2026-11-27 J.J. Boyd / KG4VCF : the GPU pass draws each flag's S-meter
//                 bar with the flag's panel under it, after the overlays
//                 (the level bar layer, refreshLevelBarSurfaces), so a
//                 level step repaints no raster widget (screen-thread plan,
//                 D6). AI-assisted via Anthropic Claude Code.
//   2026-11-17: The frequency row slimmed to 16 px with short ticks along
//                 its top edge; its numbers plain weight, and the grid text
//                 colour defaults to the workspace's bright white-grey
//                 instead of yellow; the LIVE button fits the slim row.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-18 J.J. Boyd / KG4VCF : Roundtable holds still (JJ: "roundtable
//                 jumps around the screen"): your line is placed outside
//                 paint (roundtableStripLineNow) and keeps its side while
//                 only data changes; a new line re-places the open details
//                 at once, not after the paint; a tag is as wide as the
//                 widest callsign of its stations, not its current talker's.
//                 AI-assisted via Anthropic Claude Code.
//   2026-11-16 J.J. Boyd / KG4VCF : rewind plays on release (JJ's design
//                 change): letting go of the picture in the past plays the
//                 pan's slice from the top row at its own frequency; a
//                 click in the past tunes as a live click does, and plays
//                 from the top row when the slice is not playing yet; why
//                 it cannot play shows on the waterfall. AI-assisted via
//                 Anthropic Claude Code.
//   2026-11-16 J.J. Boyd / KG4VCF : rewound, the past spectrum is asked
//                 for on the paint timer's tick, at the display's frame
//                 rate, for the moment playing; an answer that comes late
//                 asks again at once. AI-assisted via Anthropic Claude Code.
//   2026-11-16 J.J. Boyd / KG4VCF : SAVE above the hours map, its yellow
//                 bracket and the save box (recording plan Task 25).
//                 AI-assisted via Anthropic Claude Code.
//   2026-11-16 J.J. Boyd / KG4VCF : rewind on the waterfall (recording plan
//                 Task 24): the strip reaches past this window's history
//                 into the Core's rows, a past click rewinds the slice, PAST,
//                 the hours map, a typed time, the drawing dim and your
//                 transmit rows marked. AI-assisted via Anthropic Claude Code.
//   2026-11-16: Review fixes: details opened upward stand past the flag, clear
//                 of the divider, opaque; the strip is left out over a
//                 waterfall share under 58 px; a flag hanging into the strip
//                 sends your line to the dial's other side and keeps tags
//                 clear; the strip's scale column takes its presses; your own
//                 tag stays while its details are open; the zoom row follows
//                 the waterfall top (waterfallTopChanged); pausing re-places
//                 the details. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-11-16: The details stand over the waterfall: roundtableInspectorSpot
//                 gives the waterfall, the spectrum and the left edge to line up
//                 with; the divider and your line moving re-place them.
//                 roundtableControlRects is gone. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-11-16: Your frequency's line and the tags in the Roundtable strip,
//                 each tag one line, kept clear only of the line; nothing
//                 Roundtable on the spectrum any more (the card, its tick and
//                 the tags' ticks are gone). The strip's background spans the
//                 whole width (roundtableStripChrome). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-11-16: The Roundtable strip between the frequency scale and the
//                 waterfall: its row in spectrumLayout (out of the waterfall
//                 only), its background in both paint paths, presses, hover and
//                 wheel in it consumed, LIVE anchored to the scale row, and the
//                 waterfall image rebuild shared by resize and the strip
//                 (rebuildWaterfallImage). J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-11-15: A right-click goes to the pan through panContextMenuRequested
//               only when the pan detached this spectrum into its own window,
//               not whenever the spectrum has no parent.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-09: On Intel macOS the detached spectrum window presents
//               without waiting for the panel. The layer was still vsynced,
//               so a timer that drifted a millisecond waited another
//               refresh and the row clock stepped.
//   2026-11-09: On Intel macOS the spectrum is its own frameless window.
//               Flushing it on the texture-only path still left the next
//               sync copying the main window's backing store, and that copy
//               stepped the waterfall. A separate window flushes only itself.
//   2026-11-09: On Intel macOS the meters stay QWidget. Each QRhiWidget is
//               its own Metal swapchain, and Qt waits for every other
//               swapchain before the spectrum can present. A screen of
//               meter swapchains held the waterfall row clock. Skipping the
//               3D ridge outline did not change that, so the lines draw
//               again. The spectrum stays the one Metal surface.
//   2026-11-09: On Intel macOS the spectrum color buffer is logical pixels.
//               A device-pixel frame on the scaled Retina framebuffer stayed
//               open longer than a waterfall row, and the next paint blocked
//               in Metal until it finished, so the row queue dropped the
//               rows that wait. The window scales the smaller texture.
//   2026-11-06 J.J. Boyd / KG4VCF : the band stack overlay, ticks in both
//                 paint paths, their click, hover and right-click (band stack
//                 plan Task 11). AI-assisted via Anthropic Claude Code.
//   2026-11-04: The one inspector's routing (overlay design D21, D25, D27, D34, D36,
//               D37): a frequency tag or card asks to toggle, a fold asks for its list,
//               a right-click asks for the short menu before the pan's own menus, the
//               open inspector hides the card and keeps tags clear, and the band no
//               longer ends a view. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-03: Preserve clock stacking and split geometry; keep tag-only refreshes out of static overlays.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-11-03: The live Roundtable card and the new tags, drawn on both paths
//                 from the card model; the text-row card is gone. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-02: Schedule CPU tag repaints when no GPU child exists.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-11-01: The waterfall clock is a child label. Ticking the second
//               no longer rebuilds the static overlay. Brian Sutton (W4KZO).
//   2026-11-01: Roundtable tags paint in a child widget so a signal report
//               does not rebuild or upload a spectrum overlay.
//               Brian Sutton (W4KZO).
//   2026-10-30: Approved frequency-first Roundtable desktop surfaces.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-25  J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 the GPU overlay pipeline composites its premultiplied
//                 textures with a source factor of One, not SrcAlpha
//                 (overlayTargetBlend), so translucent overlay drawing
//                 such as the hidden Roundtable tags matches the CPU path;
//                 AetherSDR fixed the same at af68d3df.
//   2026-10-25  J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 while you are hidden the room tags show dimmed
//                 (RoundtableTagDisplay::Dimmed), JJ's answer of
//                 2026-10-25.
//   2026-10-24  J.J. Boyd (KG4VCF), AI-assisted via Claude Code: a move,
//                 resize, show or hide of the pan's toolbar draws the room
//                 tags again, in the GPU path too (Roundtable plan
//                 Task 15).
//   2026-10-24  J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 the Roundtable room tags along the foot of the spectrum,
//                 drawn in both paint paths, a tag click and the +N fold
//                 list (Roundtable plan Task 14).
//   2026-10-25  J.J. Boyd (KG4VCF), Claude Code: the waterfall's
//                 correction marks take the workspace ok and warn status
//                 colors; the classic look draws the same ink as before.
//   2026-10-26: CW transmit, every passband drawer (the pan's passband
//                 and filter edges, peak blobs, the passband peak, the
//                 waterfall band, the 3D shadow bands, own, other and
//                 foreign slice markers) and the filter-edge grab draw from
//                 the passband origin, the dial plus the CW receive shift
//                 (R-CW-24, R-CW-45). The VFO line and TX marker stay on
//                 the dial. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-10-23  J.J. Boyd (KG4VCF), AI-assisted via Claude Code: a
//                 remote pan's warm-up holds for an NSDC v2 frame whose
//                 trace was carried (traceCarried) and keeps the start's
//                 share of the last fresh trace; a pan whose floor has no
//                 estimate holds for one in any averaging mode.
//   2026-10-23  J.J. Boyd (KG4VCF), AI-assisted via Claude Code: the
//                 pan's noise floor measures the trace's average with its
//                 starting value taken out while it warms up, and not the
//                 extended view's wing pixels that hold no data or whose
//                 average still holds a placeholder. A remote pan takes the
//                 Core's starting value out of a new picture's trace at Log
//                 Recursive, or holds its estimate until the Core's average
//                 is warm (noteRemoteTraceWarmUp). A same or moved picture
//                 during that warm-up holds rather than takes the start out;
//                 the grid follow and the 3D floor wait for an estimate; and
//                 the noise floor's fast attack runs again from the end of
//                 a hold for what its minimum had left when it began.
//                 NF-AGC's run level takes nothing from rows before the
//                 floor has an estimate (noiseFloorSeeded).
//   2026-10-23  J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 a loaded waterfall timestamp starts its one-second
//                 ticker; a flag that resizes, moves, shows or hides marks
//                 the overlay (its marker triangle hangs off the flag), as
//                 does a new flag; a pointer move marks it while the cursor
//                 readout shows. An accepted or invalidated IMD frame no
//                 longer marks it: the GPU path rebuilds it every frame
//                 while the IMD display is shown.
//   2026-10-22  J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 the static overlay is no longer rebuilt and uploaded on
//                 every frame. An accepted IMD frame, or an IMD
//                 invalidation, marks it only when the IMD markers it draws
//                 change or go; the inputs that leaned on the per-frame
//                 rebuild mark it themselves (sample rate, DDC center in the
//                 extended view, local FFT size under the normalization or
//                 the Hz/bin readout, a pan turning remote, the waterfall
//                 row period, the pointer leaving, the front slice, a
//                 removed flag, the dBm strip arrows, a replaced history)
//                 and the FPS readout counts frames outside the rebuild.
//   2026-10-22  The GPU trace and its peak hold sit on their grid: the dBm
//                 floor is the top of the band plan strip and the 1 Hz
//                 normalization is added, as dbmToYf() does for the grid.
//                 Ported from Longpath (Martin Fischer,
//                 OE5SOS; PR 100, c3ce95bf, src/gui/SpectrumWidget.cpp
//                 [@383f058]) by J.J. Boyd (KG4VCF), with AI-assisted
//                 transformation via Claude Code.
//   2026-10-22  J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code
//                 (Claude Opus 5.5): NB Blank judges a row by the median
//                 of its bins against the median of accepted rows, blanks
//                 at most two rows in a row and lets only accepted rows
//                 into the baseline (WaterfallImpulseBlanker), so a loud
//                 SSB station no longer freezes the waterfall; the rows it
//                 replaces are counted (waterfallRowsBlanked). The 1.05
//                 cap on a burst row's share of the baseline is gone.
//   2026-10-22  J.J. Boyd (KG4VCF), AI-assisted via Claude Code: a live
//                 trace of a remote pan's row clock (starves, re-anchors,
//                 two-row puts, paint gaps and a 10 s summary), gated on
//                 NEREUS_TRACE_REMOTE_ROWS=1; diagnostics only. Its list of
//                 put lateness grows only while the row clock runs.
//   2026-10-21  J.J. Boyd (KG4VCF), AI-assisted via Claude Code: a remote
//                 pan's rows go in by a steady row clock read on every
//                 frame, and its glide follows that clock instead of when a
//                 row reached the main thread. Rows handed over early carry
//                 their due time and go in on a grid locked to the due
//                 times; an early frame row's IMD acceptance tags the
//                 history row it wrote. The row queue holds a full hold's
//                 rows; a drawn frame takes at most two rows across the
//                 ticker's pump and its own; while the transmit view owns
//                 the waterfall only rows already due are dropped, and an
//                 early row is remembered for its IMD acceptance whatever
//                 the eligibility when it went in.
//   2026-10-21  J.J. Boyd (KG4VCF), AI-assisted via Claude Code: a remote
//                 pan's waterfall ticker, scroll glide and time scale run
//                 at the Core's row period (framesPerLine frames at its
//                 frame rate), not the pan's update period, which the
//                 request rounds up to whole frames.
//   2026-10-21  J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code
//                 (Claude Opus 5.5): the center line wins within its strip;
//                 a drag tunes by its pixel travel from the press; a drag
//                 moves the receiver grabbed, through its flag; a wheel
//                 event with no step reaches the parent.
//   2026-10-18  J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code
//                 (Claude Opus 5.5): every receiver this pan shows can be
//                 grabbed (AetherSDR's 8 px edge zones with a 6 px body,
//                 an 8 px strip either side of the center line); a press
//                 on another receiver selects it and the drag tunes it;
//                 drags keep the grab offset; flag drags tune through the
//                 pan; the wheel steps through WheelStepAccumulator.
//   2026-10-16  J.J. Boyd (KG4VCF), AI-assisted via Claude Code: the
//                 frequency-scale label counter counts only labels drawn,
//                 after the narrow-layout skip.
//   2026-10-13  J.J. Boyd (KG4VCF), OpenAI Codex: cached IMD acceptance
//                 on finalized local/remote receiver planes and invalidation.
//   2026-10-13 — J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//                 Repair Nereus visible-pixel IMD mapping and GPU gate-off
//                 invalidation; preserve the existing detection/EMA math.
//   2026-10-13  J.J. Boyd (KG4VCF), OpenAI Codex: place shared TX
//                 pixels at their RF coordinates when the view is wider
//                 than the governing analyzer's source frame.
//   2026-10-12: Refresh CTUN container state on mirrored pan changes without
//               a new pin request. J.J. Boyd / KG4VCF, AI-assisted via Codex.
//
//   2026-10-12  J.J. Boyd / KG4VCF. The grid's noise-floor tracking holds
//                 dB Min a grid step under dB Max (applyGridFollow), the
//                 limit Thetis's udDisplayGridMin_ValueChanged applies
//                 (setup.cs); a floor at or above dB Max no longer leaves
//                 a zero or negative range. AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-12 - Share the nine Appearance colors and RX Custom definition,
//                 retaining per-pan picture colors and independent TX.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-12 - Share the computer TX scale without stale inactive saves;
//                 preserve non-Manual waterfall modes in Smooth Defaults.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-12 - Apply approved effective trims, runtime level refresh and
//                 stored-step Track floor bounds without endpoint writes.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-12 - Query closed-pan ship defaults through the shared inventory.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-12 - Persist each pan's requested Clarity choice; expose pure
//                 current values and page-scoped picture reset.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-12  J.J. Boyd (KG4VCF). Display rebuild: normalization,
//                 markers and Track floor choices use sparse per-pan
//                 persistence and live setting announcements. Existing
//                 renderer defaults/ranges retained. AI-assisted via
//                 OpenAI Codex.
//   2026-10-11  J.J. Boyd (KG4VCF). flagsRaised() also follows a flag that
//                 raises its floating buttons outside a placement pass
//                 (VfoWidget::floatingButtonsRaised). AI-assisted
//                 implementation via Anthropic Claude Code.
//   2026-10-11  J.J. Boyd (KG4VCF). flagsRaised(), emitted after every
//                 raise of the flags, so an open overlay flyout stays above
//                 them (the flag covered the open Display pill and took its
//                 clicks). AI-assisted implementation via Anthropic Claude
//                 Code.
//   2026-10-11  J.J. Boyd (KG4VCF). Follow-up wave F6: a frame computed
//                 before the FFT input purge does not end the waterfall's
//                 hold after a key edge. AI-assisted implementation via
//                 Anthropic Claude Code.
//   2026-10-10  J.J. Boyd (KG4VCF). Follow-up wave F3: setDisplayKeyed()
//                 says displayKeyedChanged() on each edge. AI-assisted
//                 transformation via Anthropic Claude Code.
//   2026-10-10  J.J. Boyd (KG4VCF). Follow-up wave F1: NB Blank's
//                 threshold is in dB (1 to 20, default 6), a NereusSDR
//                 design, under the new key WaterfallBlankingThresholdDb.
//                 AetherSDR's factor of raw tile intensity is not carried
//                 over and its key is no longer read. The ring, the
//                 replacement row and the transmit freeze stay as ported
//                 from AetherSDR. AI-assisted transformation via Anthropic
//                 Claude Code.
//   2026-10-10  J.J. Boyd (KG4VCF). Display pill plan Task 19: the
//                 right-click menu is trimmed to the dB range, CTUN, Add
//                 notch here and a line that opens the Display pill
//                 (displayPillRequested); its Ref Level and Dyn Range ask
//                 for a range (bandRangeRequested) that the band store
//                 takes. AI-assisted transformation via Anthropic Claude
//                 Code.
//   2026-10-10  J.J. Boyd (KG4VCF). Display pill plan Task 15: a pan a Core
//                 feeds takes its hold length from the Core's FFT shape (the
//                 granted size, the context's source rate and
//                 setRemoteDecimation()). AI-assisted transformation via
//                 Anthropic Claude Code.
//   2026-10-10  J.J. Boyd (KG4VCF). Display pill plan Task 13: the window's
//                 key edges on every pan. setDisplayKeyed() saves the
//                 waterfall AGC run level for the band and freezes the
//                 follower on a key, and on the un-key restores the band's
//                 level (Thetis's restart floor with none,
//                 display.cs:2810-2820 [v2.10.3.15]), starts the hold and
//                 the noise-floor fast attack with the hold as its minimum.
//                 setLocalFftShape() and moxHoldLengthMs() give the hold
//                 its length. AI-assisted transformation via Anthropic
//                 Claude Code.
//   2026-10-10  J.J. Boyd (KG4VCF). Display pill plan Task 12: Clarity's
//                 drawn noise floor moves toward its target on every
//                 waterfall row by Thetis's 0.6 / 0.4 row blend
//                 (display.cs:7662-7666 [v2.10.3.15]);
//                 setClarityFloorTargetDbm() sets the target and
//                 setClarityFloorDbm() stays the immediate form.
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-10-10  J.J. Boyd (KG4VCF). Display pill plan Task 8: Cal Offset
//                 as its own term. The station's receive offset
//                 (setStationCalOffsetDb, pushed with every frame, never
//                 saved) and the operator's Cal Offset (setDbmCalOffset,
//                 DisplayCalOffset) were one member, so the per-frame push
//                 erased the operator's value and the save stored the
//                 station's. displayCalOffsetDb() adds the two.
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-10  J.J. Boyd (KG4VCF). Display pill plan Task 5: two
//                 AetherSDR ports, each per pan. The trace line takes a
//                 colour of its own on the QPainter and GPU paths
//                 (AetherSDR src/gui/SpectrumWidget.cpp:4135-4141,
//                 14404-14407 [@1e0718ad]) and until one is chosen
//                 follows the fill colour; the GPU fill's lower edge is
//                 the fill colour darkened (:14379) instead of a fixed
//                 blue. A background behind the 2D spectrum: a fill
//                 colour and a picture over it at a set opacity
//                 (:11099-11125, 14790-14804), on the GPU as a layer of
//                 its own drawn before the trace (:12465-12477,
//                 13621-13647, 14452-14465). Attribution block below.
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-10-10  J.J. Boyd (KG4VCF). Display pill plan Task 17: the
//                 waterfall NF-AGC offset is kept in 0.1 dB steps
//                 (setWaterfallAGCOffsetTenthsDb); the whole-dB setter
//                 and getter stay for Setup and the Core. AI-assisted
//                 implementation via Anthropic Claude Code.
//   2026-10-10  J.J. Boyd (KG4VCF). Display pill plan Task 4: three
//                 AetherSDR ports, each per pan. NB Blank replaces a
//                 waterfall row whose mean power jumps over a rolling
//                 baseline with the last good row (AetherSDR
//                 src/gui/SpectrumWidget.cpp:8426-8468, 4672-4691
//                 [@1e0718ad]; the row mean is taken on linear power
//                 because rows here are dBm). A fixed grid spacing for
//                 the grid and the scale (:3030-3036, 15054-15072,
//                 17021-17039) with Auto left as it was. The frequency
//                 scale's text size, with a strip that grows to fit
//                 (:3037-3044, 16989-16996). Attribution block below.
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-10-10  J.J. Boyd (KG4VCF). Display pill plan Task 3: waterfall
//                 levels under Clarity. Black Level and Color Gain place
//                 the colour range against Clarity's noise floor (up =
//                 blacker; the 0.5 dB Black step and the 80 - 0.7 x Gain
//                 span from AetherSDR src/gui/SpectrumWidget.cpp:11593,
//                 11928 [@1e0718ad], through core/spectrum/ClarityLevels.h)
//                 and do nothing while Clarity is off. One function,
//                 effectiveWaterfallLevels(), serves dbmToRgb and
//                 traceWaterfallState. AI-assisted transformation via
//                 Anthropic Claude Code.
//   2026-10-12  J.J. Boyd / KG4VCF. resizeEvent refills the new live
//                 waterfall image from the history at once, so the
//                 waterfall stays lit while a dock edge is dragged.
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-11  J.J. Boyd / KG4VCF. A row arriving while a resize is still
//                 settling no longer rescales the whole waterfall history;
//                 it is resampled into the history's current width and the
//                 debounce rescales once (jerky dock edge drag). The same
//                 when paused in scrollback: the viewport rebuild reads the
//                 history at its own width (historyResizeSettling()).
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-11  J.J. Boyd / KG4VCF. R-DISP-RETUNE (third wave): the Core's
//                 word (coreCarriedOn) decides whether a context continues
//                 the picture shown; the pan's own moved-picture rule and
//                 the span asked are gone. AI-assisted via Anthropic Claude
//                 Code.
//   2026-10-11  J.J. Boyd / KG4VCF. R-DISP-RETUNE: setRemoteSpectrumContext
//                 tells a picture moved in frequency (a retune, a pan drag)
//                 from a new picture. AI-assisted via Anthropic Claude Code.
//   2026-10-11  J.J. Boyd / KG4VCF. The GPU waterfall blends four rows as it
//                 glides (waterfall.frag, ported from AetherSDR) where it
//                 mixed two, so its grain no longer pulses once per row;
//                 the glide can be held at a set point for a native test.
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-11  J.J. Boyd / KG4VCF. The GPU waterfall no longer draws across
//                 its ring's seam (the bottom line flashed each new row),
//                 its glide rests while the waterfall is paused, and a
//                 ring's worth of rows arriving with no frame drawn sends
//                 the whole texture. AI-assisted via Anthropic Claude Code.
//   2026-10-10  J.J. Boyd / KG4VCF. R-DISP-HOLD: setRemoteSpectrumContext
//                 keeps the painted frame, peak hold, blobs and waterfall
//                 rows when the context is for the picture already shown.
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-11  J.J. Boyd / KG4VCF. setDbGridStep(): the horizontal dB
//                 grid lines are Setup's dB Step apart (drawGrid chose 10
//                 or 5 dB itself). AI-assisted via Anthropic Claude Code.
//   2026-10-09  J.J. Boyd / KG4VCF. The GPU dynamic overlay clears and
//                 uploads every row an earlier frame may have left (a
//                 created texture, a taller spectrum band) with the band,
//                 so stale noise-floor lines no longer show over the
//                 frequency scale and waterfall after the spectrum gets
//                 shorter. AI-assisted via Anthropic Claude Code.
//   2026-10-08  J.J. Boyd / KG4VCF. Receiver flags that fold are placed
//                 again when they fold or open, and the pan reports where
//                 its flags show (receiverFlagRegion) so its corner badges
//                 stay under them. AI-assisted via Anthropic Claude Code.
//   2026-10-08  J.J. Boyd / KG4VCF. Rotor control plan Task 8: "Turn beam
//                 to CALL (330°)" under "Tune to CALL" in the spot menu
//                 (greyed with the reason with no rotor or no bearing), the
//                 menu moved into buildSpotContextMenu, and spotTuned from
//                 every spot tune for auto-turn. AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-05  J.J. Boyd / KG4VCF. Refresh slice flags and floating
//                 controls when the RF view changes, including accepted
//                 remote crops on GPU. AI-assisted via OpenAI Codex.
//   2026-10-04  J.J. Boyd / KG4VCF. Opt-in numeric actual-row diagnostics
//                 with applied extras provenance, bounded to one log per
//                 widget per 500 ms. AI-assisted via OpenAI Codex.
//   2026-10-04  J.J. Boyd / KG4VCF. Keep 2D TX history aligned on the
//                 restored RX frequency axis using each row's capture
//                 window. Original history pixels stay intact.
//                 AI-assisted via OpenAI Codex.
//   2026-10-01  J.J. Boyd / KG4VCF. Opt-in numeric RX history diagnostics.
//                 AI-assisted via OpenAI Codex.
//   2026-10-02 J.J. Boyd / KG4VCF : issues #141/#147: CPU paint, GPU
//                 paint and interaction use the existing GPU panel layout;
//                 divider drag reserves the same chrome height.
//                 AI-assisted via OpenAI Codex.
//   2026-09-30 J.J. Boyd / KG4VCF : GUI memory leak: renderGpuFrame writes
//                 the 2D trace's line, fill and peak vertex buffers only in
//                 a frame that binds them. A 3D pan (and a 2D pan with pan
//                 fill off, for the fill) wrote them every frame unbound,
//                 and Qt's Metal backend kept every write pending: 23 GB in
//                 2.5 hours. AI-assisted via Anthropic Claude Code.
//   2026-09-30 J.J. Boyd / KG4VCF : desktop listening fix 3: the edge
//                 arrow is drawn by drawOffScreenArrow, for the pan's VFO
//                 and, one row each, for a slice shown here only as its
//                 flag (setEdgeMarkedSlice). AI-assisted via Anthropic
//                 Claude Code.
//   2026-09-30 J.J. Boyd / KG4VCF : desktop listening lane review: a
//                 marker's click says who controls the slice and offers
//                 Take control, in the listener words; nobody's slice says
//                 so. AI-assisted via Anthropic Claude Code.
//   2026-09-30 J.J. Boyd / KG4VCF : Level Cal fix wave: while the level
//                 calibration holds the grid's noise floor follow off, the
//                 saved value stays the user's (setGridFollowSaveHold).
//                 AI-assisted via Anthropic Claude Code.
//   2026-09-29 J.J. Boyd / KG4VCF : a remote window's waterfall AGC and
//                 NF-AGC colour against the Core's levels (display extras)
//                 when the Core offers them. AI-assisted via Anthropic
//                 Claude Code.
//   2026-09-28 J.J. Boyd / KG4VCF : the grid's noise-floor tracking follows
//                 the pan's own display noise floor every 500 ms, as Thetis
//                 tmrAutoAGC does, so it works with Clarity off and in a
//                 remote window; a pan Clarity feeds keeps Clarity's grid.
//                 AI-assisted via Anthropic Claude Code.
//   2026-09-28 J.J. Boyd / KG4VCF : settings stored once for every pan
//                 (overlays, normalize, peak value, grid noise-floor
//                 tracking, band plan size) reach every pan when one
//                 changes (shareWithOtherPans). AI-assisted via Anthropic
//                 Claude Code.
//   2026-09-28 J.J. Boyd / KG4VCF : setAverageMode routes to the split
//                 spectrum averaging the renderer reads (Reset to Smooth
//                 Defaults). AI-assisted via Anthropic Claude Code.
//   2026-09-28 J.J. Boyd / KG4VCF : the 1 Hz normalise applies only
//                 with the Average, Sample and RMS spectrum detectors
//                 (normalizeActive). AI-assisted via Anthropic Claude Code.
//   2026-09-28 J.J. Boyd / KG4VCF : persist the local trace/fill colour
//                 per pan and let per-pan appearance colours inherit pan 0
//                 until overridden. AI-assisted via OpenAI Codex.
//   2026-09-27 J.J. Boyd / KG4VCF : local receive waterfall rows use
//                 RX1Offset before colour and level tracking, matching
//                 Core-calibrated remote rows. AI-assisted via OpenAI Codex.
//   2026-09-26 J.J. Boyd / KG4VCF : other devices' slices drawn as markers
//                 (drawForeignMarkers), their label's click says whose
//                 they are (iPhone app plan Task 78, R-IOS-02, R-IOS-30).
//                 AI-assisted via Anthropic Claude Code.
//   2026-09-25 J.J. Boyd / KG4VCF : the band-plan strip's lowest-licence-
//                 class rule moved unchanged to lowestLicenceClass() in
//                 models/BandPlan.h, which the station catalogue also
//                 calls (R-IOS-27, R-IOS-11). AI-assisted via Anthropic
//                 Claude Code.
//   2026-09-24 J.J. Boyd / KG4VCF : processNoiseFloor, the fast-attack
//                 setter, the waterfall level composition, the normalise
//                 shift, the averaging constant, the calibration range and
//                 the peak-blob passband moved unchanged to
//                 core/spectrum/DisplayFollowers, and PeakBlobDetector and
//                 ActivePeakHoldTrace to core/spectrum (iPhone app Task 20,
//                 R-IOS-27). AI-assisted via Anthropic Claude Code.
//   2026-09-24 J.J. Boyd / KG4VCF : the waterfall palettes' gradient stops
//                 and wfSchemeStops() moved unchanged to
//                 core/spectrum/WaterfallPalettes.cpp (iPhone app Task 19,
//                 R-IOS-06). AI-assisted via Anthropic Claude Code.
//   2026-09-24 J.J. Boyd / KG4VCF : setPeakHoldEnabled emits
//                 peakHoldEnabledChanged (R-R3-49, R-R3-21). AI-assisted via
//                 Anthropic Claude Code.
//   2026-09-22 J.J. Boyd / KG4VCF — adapt AetherSDR prepareForShutdown()
//                 [@0dea0dd7]; native child teardown only, preserving the
//                 standalone QRhi owner's lifetime (OpenAI Codex).
//   2026-09-22 J.J. Boyd / KG4VCF — share wing reference with Core (OpenAI Codex).
//   2026-09-26 J.J. Boyd / KG4VCF - R-R3-01 / R-R3-08 / R-R3-12 (parity
//                 Task 17): a remote pan's bin width, normalise shift and
//                 Hz/bin readout follow the Core's granted FFT size, and its
//                 peak hold, blob and noise floor decay follow the frame
//                 rate the Core sends. AI-assisted via Anthropic Claude Code.
//   2026-09-26 J.J. Boyd / KG4VCF - R-R3-49 / R-R3-12 (parity Task 29): the
//                 GPU path draws no stale receive trace while the MOX overlay
//                 is on without transmit pixels (drawsSpectrumTrace).
//                 AI-assisted via Anthropic Claude Code.
//   2026-09-26 J.J. Boyd / KG4VCF - R-R3-49 (parity Tasks 27-29 fix wave):
//                 a remote pan's rise and fall retire the other axis's trace,
//                 so the GPU path cannot redraw it under the new axis before
//                 a frame for it lands. AI-assisted via Anthropic Claude Code.
//   2026-09-26 J.J. Boyd / KG4VCF - R-R3-21 / R-R3-08: a remote pan's
//                 waterfall rows queue for the ticker (one a tick, two while
//                 more than two wait) with the RF window they were captured
//                 at, instead of one pending row. AI-assisted via Anthropic
//                 Claude Code.
//   2026-09-27 J.J. Boyd / KG4VCF - A11 / R-R3-49 (parity Task 31): display
//                 duplex (DUP), off by default as Thetis. Keyed with it on,
//                 the pan keeps the receive span and bins under the transmit
//                 grid and waterfall levels, the TX filter sits against the
//                 receive span without XIT, the receive trace takes the
//                 transmit calibration (RX1Offset), and a change while keyed
//                 swaps the view and resets the blob maxima and active peaks.
//                 AI-assisted via Anthropic Claude Code.
//   2026-09-28 J.J. Boyd / KG4VCF - parity ruling C13: the performance
//                 overlay's lines come from perfOverlayLines(), which in a
//                 remote window adds the Core's drops after this computer's
//                 counters, each group headed. AI-assisted via Anthropic
//                 Claude Code.
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//                 Structural pattern follows AetherSDR (ten9876/AetherSDR,
//                 GPLv3).
//   2026-10-01: Completed attribution for per-slice marker colors
//                 and selected-last paint order
//                 by J.J. Boyd (KG4VCF), with AI assistance via
//                 OpenAI Codex. Port introduced 2026-09-23.
//                 Source: AetherSDR src/gui/SpectrumWidget.cpp [@9f81dc00].
//                 Upstream has no per-file copyright header.
//                 Copyright (C) 2024-2026 Jeremy (KK7GWY) and
//                 AetherSDR contributors. GPLv3; project source:
//                 https://github.com/ten9876/AetherSDR
//   2026-10-08 J.J. Boyd / KG4VCF - workspace preview data colours:
//                 the spectrum, waterfall and DSS default backgrounds
//                 read WorkspacePreview::dataBackground() (navy until a
//                 choice is made). AI-assisted via Anthropic Claude Code.
//   2026-10-09 - Spot list and spot display changes mark the GPU path's
//                 static overlay dirty, as AetherSDR [@1e0718ad] does, so
//                 the spot labels follow them. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-12: C-Tune switch held: applyRemoteCtunState takes the reason
//                 the receiver's C-Tune setting is not this window's to
//                 change, hands it to the pan menu, and setCtunEnabled then
//                 changes neither the pan nor its saved setting. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-22  J.J. Boyd (KG4VCF): right-click and drop-down menus are
//               no longer built on the stack; ScopedChildWidget (ported
//               from Longpath) frees each once, so a parent that dies
//               while its menu is open no longer frees it twice. With
//               AI-assisted transformation via Claude Code.
// =================================================================

// =================================================================
// Source attribution (AetherSDR, GPLv3):
//
//   Copyright (C) 2024-2026  Jeremy (KK7GWY) / AetherSDR contributors,
//       per https://github.com/ten9876/AetherSDR (GPLv3; see LICENSE
//       and About dialog for the live contributor list)
//
//   This file carries ports and structural derivatives of AetherSDR
//   source. AetherSDR is licensed under the GNU General Public License
//   v3. NereusSDR is also GPLv3. Attribution follows GPLv3 §5
//   requirements. AetherSDR has no per-file license header; its project
//   LICENSE applies.
//
//   Ported at 1e0718ad from src/gui/SpectrumWidget.cpp (with
//   src/gui/SpectrumOverlayMenu.cpp for ranges): the NB waterfall
//   blanker, the frequency grid spacing and the frequency scale text
//   size (Modification history above, 2026-10-10, Task 4); the separate
//   trace colour and the spectrum background (2026-10-10, Task 5). Each
//   ported block carries its own "From AetherSDR" cite. The 3D
//   stacked-trace port has its own block below.
// =================================================================

// =================================================================
// Source attribution for 3D stacked-trace spectrum (AetherSDR, GPLv3):
//   Project lead: Jeremy (KK7GWY) / AetherSDR contributors
//   https://github.com/ten9876/AetherSDR
//   Upstream files at 1872028c: src/gui/SpectrumWidget.cpp,
//   src/gui/DssRenderer.cpp, resources/shaders/dss_mesh.vert, and
//   resources/shaders/dss_mesh.frag. AetherSDR has no per-file license
//   header; its project LICENSE is GPLv3.
//
// Modification history (3D stacked-trace port, NereusSDR):
//   2026-10-02 - Integrated the display bindings and speed fold with
//                landed remote capture, RX/TX and marker paths for
//                NereusSDR by J.J. Boyd (KG4VCF), with AI-assisted
//                integration via OpenAI Codex.
//   2026-08-08 - Adapted the AetherSDR 3D renderer and GPU upload path
//                for NereusSDR by J.J. Boyd (KG4VCF), with AI-assisted
//                transformation via Anthropic Claude Code. The 3D Speed
//                row divider and peak-hold fold are NereusSDR additions.
//   2026-10-01 - Corrected frame-fold and skipped-paint GPU uploads for
//                NereusSDR by J.J. Boyd (KG4VCF), with AI-assisted
//                implementation via OpenAI Codex.
// =================================================================

//=================================================================
// display.cs
//=================================================================
// Thetis is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2009  FlexRadio Systems
// Copyright (C) 2010-2020  Doug Wigley (W5WC)
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//
// You may contact us via email at: sales@flex-radio.com.
// Paper mail may be sent to: 
//    FlexRadio Systems
//    8900 Marybank Dr.
//    Austin, TX 78750
//    USA
//
//=================================================================
// Waterfall AGC Modifications Copyright (C) 2013 Phil Harman (VK6APH)
// Transitions to directX and continual modifications Copyright (C) 2020-2025 Richard Samphire (MW0LGE)
//=================================================================
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

//=================================================================
// console.cs
//=================================================================
// Thetis is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2009  FlexRadio Systems 
// Copyright (C) 2010-2020  Doug Wigley
// Credit is given to Sizenko Alexander of Style-7 (http://www.styleseven.com/) for the Digital-7 font.
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//
// You may contact us via email at: sales@flex-radio.com.
// Paper mail may be sent to: 
//    FlexRadio Systems
//    8900 Marybank Dr.
//    Austin, TX 78750
//    USA
//
//=================================================================
// Modifications to support the Behringer Midi controllers
// by Chris Codella, W2PA, May 2017.  Indicated by //-W2PA comment lines. 
// Modifications for using the new database import function.  W2PA, 29 May 2017
// Support QSK, possible with Protocol-2 firmware v1.7 (Orion-MkI and Orion-MkII), and later.  W2PA, 5 April 2019 
// Modfied heavily - Copyright (C) 2019-2026 Richard Samphire (MW0LGE)
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

// Migrated to VS2026 - 18/12/25 MW0LGE v2.10.3.12

// Modification history (NereusSDR):
//   2026-10-12 - Apply the approved workspace-only 11 px text minimum.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-26 - A web image item's picture can be this pan's spectrum
//                 background (setBackgroundImageOverride). J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.

#include "SpectrumWidget.h"
#include "gui/ScopedChildWidget.h"
#include "gui/PureSignalViewStyle.h"
#include "gui/styles/WorkspacePalette.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/PanadapterStack.h"
#include "gui/RemoteDisplayPresenter.h"

#include <tuple>
#include "core/session/media/SpectrumEndpoint.h"
#include "SpectrumOverlayMenu.h"
#include "core/StationRotorController.h"  // rotor control plan Task 8: noRotorReason
#include "core/WidebandFftEngine.h"
#include "core/spectrum/WidebandDisplayReference.h"
#include "core/spectrum/ClarityLevels.h"
#include "core/spectrum/MoxDisplayHold.h"
#include "core/session/media/DssWideRow.h"
#include "core/spectrum/SpectrumDetector.h"
#include "ImdOverlay.h"
#include <QFontMetrics>
#include "gui/DssMeshGeometry.h"
#include "gui/SpectrumTraceFramePlan.h"
#include "gui/SpectrumTraceRibbon.h"
#include "core/ControlRanges.h"
#include "StyleConstants.h"
#include "spectrum/WaterfallTicker.h"
#include "widgets/VfoWidget.h"
#include "ColorSwatchButton.h"
#include "widgets/GradientPickerWidget.h"
#include "core/AppSettings.h"
#include "core/settings/PanDisplayKeys.h"
#include "core/audio/RealtimeAudioPriority.h"
#include "core/LogCategories.h"   // Phase 3M-4 bench-fix Round 2: lcSpectrum
#include "dbm_strip_math.h"
#include "popup_placement.h"
#include "models/BandPlanManager.h"
#include "models/Band.h"
#include "models/DisplaySettingsModel.h"
#include "models/NotchModel.h"
#include "models/RoundtableModel.h"

#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QEvent>
#include <QDesktopServices>
#include <QScopedValueRollback>
#include <QGuiApplication>
#include <QAction>
#include <QFrame>
#include <QHoverEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStyle>
#include <QTimer>
#include <QRegularExpression>
#include <QVBoxLayout>
#include <QPropertyAnimation>
#include <QScreen>
#include <QSignalBlocker>
#include <QToolTip>
#include <QUrl>

#include <QDateTime>
#include <QElapsedTimer>
#include <QTimeZone>

#include "core/MemoryLock.h"
#include "gui/recordings/DsrHoursMap.h"
#include "gui/recordings/DsrSaveBox.h"
#include "core/MemoryPressure.h"
#include "core/PerfMonitor.h"
#include <QMap>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QShowEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QFile>
// Pre-existing CPU-build gap (predates the 3DSS port): m_waterfallTickerThread
// calls QThread::start()/quit()/wait() and connects &QThread::started /
// &QThread::finished, all needing the complete type. The GPU build got this
// transitively through <rhi/qrhi.h>'s Qt-private includes; CPU-only never
// pulled it in, so <QThread> was only ever forward-declared and the build
// failed with -DNEREUS_GPU_SPECTRUM=OFF. Caught while verifying that
// configuration for this fix wave.
#include <QThread>

#ifdef NEREUS_GPU_SPECTRUM
#include <rhi/qshader.h>
#endif

#include <algorithm>
#include <vector>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace NereusSDR {

// Visual-equality helper for the spot-marker repaint guard.  Drops a
// redundant overlay repaint whenever a spot-client poll lands on an
// unchanged set (frequent in steady state — DX cluster + WSJT-X +
// FreeDV Reporter all repeat the same active station entries every
// few seconds, and the drawSpotMarkers path is the most expensive
// item on the overlay canvas).
//
// From AetherSDR src/gui/SpectrumWidget.cpp [@a173272d] PR #2474
// ("Avoid unchanged spot overlay repaints").  Same comparison fields
// (callsign / freqMhz / color / dxccColor / source) — non-visual
// fields like spotterCallsign / comment / timestampMs intentionally
// excluded so a comment-only update does not force a repaint.
static bool spotMarkersVisuallyEqual(const QVector<SpectrumWidget::SpotMarker>& lhs,
                                     const QVector<SpectrumWidget::SpotMarker>& rhs)
{
    constexpr double kFrequencyEpsilonMhz = 1.0e-6;

    if (lhs.size() != rhs.size()) {
        return false;
    }
    for (qsizetype i = 0; i < lhs.size(); ++i) {
        const SpectrumWidget::SpotMarker& a = lhs.at(i);
        const SpectrumWidget::SpotMarker& b = rhs.at(i);
        if (a.callsign != b.callsign
            || std::abs(a.freqMhz - b.freqMhz) > kFrequencyEpsilonMhz
            || a.color != b.color
            || a.dxccColor != b.dxccColor
            || a.source != b.source) {
            return false;
        }
    }
    return true;
}

// The waterfall palettes' gradient stops and wfSchemeStops() moved to
// core/spectrum/WaterfallPalettes.cpp (iPhone app Task 19), which the Core's
// catalogue reads too.

// Interpolate a 0..1 position across a scheme's gradient stops. Extracted
// from dbmToRgb()'s inline loop so the 3DSS palette can share the stops
// without inheriting the waterfall gain / black-level window applied above
// it. Behaviour is unchanged for dbmToRgb.
QRgb interpolateWfGradient(float t, const WfGradientStop* stops, int count)
{
    const float adjusted = qBound(0.0f, t, 1.0f);
    // Find the two surrounding stops and interpolate
    for (int i = 0; i < count - 1; ++i) {
        if (adjusted <= stops[i + 1].pos) {
            const float f = (adjusted - stops[i].pos)
                          / (stops[i + 1].pos - stops[i].pos);
            const int r = static_cast<int>(
                stops[i].r + f * (stops[i + 1].r - stops[i].r));
            const int g = static_cast<int>(
                stops[i].g + f * (stops[i + 1].g - stops[i].g));
            const int b = static_cast<int>(
                stops[i].b + f * (stops[i + 1].b - stops[i].b));
            return qRgb(r, g, b);
        }
    }
    return qRgb(stops[count - 1].r, stops[count - 1].g, stops[count - 1].b);
}

// ---- SpectrumWidget ----

// Every SpectrumWidget, for the settings every pan shares (Spectrum Peaks:
// reloadSpectrumPeaksSettingsOnAllPans; the rest: shareWithOtherPans).
// GUI thread only.
namespace {
std::vector<SpectrumWidget*>& spectrumPeaksPans()
{
    static std::vector<SpectrumWidget*> pans;
    return pans;
}
} // namespace

SpectrumWidget::SpectrumWidget(QWidget* parent)
    : SpectrumBaseClass(parent)
{
    spectrumPeaksPans().push_back(this);
    setMinimumSize(400, 200);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAutoFillBackground(false);

#ifdef NEREUS_GPU_SPECTRUM
    // Platform-specific QRhi backend selection.
    // Order matters: setApi() first, then WA_NativeWindow, then setMouseTracking().
    // WA_NativeWindow creates a dedicated native surface (NSView on macOS, HWND on
    // Windows); setMouseTracking() must come AFTER so tracking is configured on
    // the final native surface.
#ifdef Q_OS_MAC
    setApi(QRhiWidget::Api::Metal);
    // Was a bare setAttribute(Qt::WA_NativeWindow) here. The pair now goes
    // through the helper so the float/dock path can re-assert both together
    // after it re-realizes the native window; see the header.
    applyNativeWindowIsolationPolicy();
    setAttribute(Qt::WA_Hover);  // Ensure HoverMove events are delivered
#elif defined(Q_OS_WIN)
    setApi(QRhiWidget::Api::Direct3D11);
    setAttribute(Qt::WA_NativeWindow);
#endif
    // 2026-05-26 KG4VCF perf polish: SpectrumWidget paints every pixel
    // of its rect every frame (GPU clears + draws spectrum + waterfall
    // + overlay + dynamic overlay; CPU fallback also paints full area).
    // Tell Qt to skip its default pre-paint alpha-channel clear --
    // small per-paint win, no visual difference.
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAttribute(Qt::WA_NoSystemBackground);
#else
    // CPU fallback: dark background
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, WorkspacePreview::dataBackground(QColor(0x0f, 0x0f, 0x1a), "app-bg"));
    setPalette(pal);
#endif

    setCursor(Qt::CrossCursor);
    setMouseTracking(true);

    // QRhiWidget on macOS Metal does not deliver mouseMoveEvent without button press.
    // Workaround: a transparent QWidget overlay that receives mouse tracking events
    // and forwards them. The overlay sits on top of the QRhiWidget, passes through
    // all clicks and drags, but captures hover movement.
    // Note: QRhiWidget with WA_NativeWindow on macOS does not support child widget
    // overlays or mouse tracking without button press. Zoom control is handled via
    // the frequency scale bar inside the QRhiWidget's own mouse press/drag events
    // (which DO work when a button is pressed).

    // Timer-driven display repaint decouples paint rate from FFT data
    // arrival, so the displayed frames are evenly spaced regardless of
    // I/Q buffer fill timing.  Default 30 fps matches the FFT engine's
    // default output rate (FFTEngine::setOutputFps(30) in MainWindow),
    // so each paint pulls exactly one fresh waterfall row in steady
    // state.  setDisplayFps() lets Setup -> Display drive this to
    // anything in [1, 60] and the persisted DisplaySpectrumFps key
    // restores it across launches.
    static constexpr int kDefaultDisplayFps = 30;
    m_displayTimer.setInterval(1000 / kDefaultDisplayFps); // 33 ms
    m_displayTimer.setTimerType(Qt::PreciseTimer);  // sub-ms accuracy
    m_displayTimer.setSingleShot(false);
    connect(&m_displayTimer, &QTimer::timeout, this, [this]() {
        checkImdFreshness(QDateTime::currentMSecsSinceEpoch());
        // Rewound: the past spectrum moves at the display's frame rate,
        // as the live one does.
        if (m_dsrRewound) {
            askDsrPastSpectrum();
        }
        // 2026-05-25 KG4VCF Option B revisit: the original Option B drop
        // of this gate ("always repaint at display cadence") looked great
        // on a healthy system but pegged a CPU core under macOS low-power
        // mode + high system load (load average ~8, 99% on one core)
        // because every display tick unconditionally pumped the GPU
        // pipeline.  Restore the gate; the sub-row interpolation still
        // helps because paint timing within a push period varies, so
        // effectiveRow varies sample-to-sample even with the gate in.
        // Trade-off: animation cadence is tied to FFT-arrival cadence
        // (not display cadence), but FFT arrival drives push too, so the
        // two stay locked in steady state.
        if (m_hasNewSpectrum) {
            m_hasNewSpectrum = false;
            update();
        }

        // 3DSS: advance the continuous scroll-progress accumulator from
        // wall clock between DSS row pushes (see m_dssScrollProgressRows'
        // header comment). Gated on Mode3D to match the "no wasted 2D
        // work" shape the rest of the 3DSS pipeline already follows
        // (rebuildDssMeshIfNeeded/uploadDssPaletteLut/uploadDssHeightRows
        // in renderGpuFrame()); m_dssLastTickMs resets to 0 on leaving 3D
        // so a stale multi-second gap can never appear as one giant jump
        // when 3D is re-entered.
        if (m_spectrumRenderMode == SpectrumRenderMode::Mode3D) {
            const qint64 nowTickMs = QDateTime::currentMSecsSinceEpoch();
            if (m_dssLastTickMs > 0) {
                // Task 24: the increment is factored out into
                // dssScrollIncrement() so it can scale by
                // effectiveDssRowDivider() -- with divider N the glide now
                // takes N waterfall ticks (not one) to reach a pushed row,
                // matching accumulateDssRow()'s fold.
                const int deltaMs =
                    static_cast<int>(nowTickMs - m_dssLastTickMs);
                m_dssScrollProgressRows = qBound(0.0f,
                    m_dssScrollProgressRows + dssScrollIncrement(deltaMs), 1.0f);
            }
            m_dssLastTickMs = nowTickMs;
        } else {
            m_dssLastTickMs = 0;
        }
    });
    m_displayTimer.start();

    // 2026-05-25 KG4VCF bench fix: timer-driven waterfall row push.
    // Bench symptom: "waterfall scroll still appears to jitter,
    // occasional stutter".  Root cause: pushWaterfallRow was called
    // directly from updateSpectrumLinear at FFT-arrival timing.
    // Network-burst UDP delivery clusters multiple FFTs into a few ms
    // followed by a gap; the previous rate-limit-by-drop in
    // pushWaterfallRow coalesced the burst into one push, then left
    // a visible gap until the next FFT arrived.  Move the push to a
    // dedicated QTimer so the texture write happens at strictly
    // m_wfUpdatePeriodMs cadence regardless of FFT arrival pattern.
    // 2026-05-25 KG4VCF bench fix #3: PreciseTimer (vs Qt's default
    // CoarseTimer with 5% drift) keeps the push cadence within ~1 ms
    // of nominal.  CoarseTimer's ~5% slop on a 33 ms interval
    // accumulates ~50 ms = one missed frame per second, which matches
    // the operator's report of a ~1 Hz scroll hitch.
    // 2026-05-25 KG4VCF bench fix #4 (Option A): WaterfallTicker on a
    // dedicated worker thread.  The QTimer used to live here on the
    // main thread (PreciseTimer + always-push + correctly-synced cadence
    // were already in place from fixes #1-#3), but any momentary main-
    // thread block (focus event, layout pass, system notification)
    // could still delay the tick firing.  Move the timer onto its own
    // QThread so the tick fires regardless of main-thread state; the
    // queued signal then lands in the main thread's event loop and the
    // pushWaterfallRow callback runs ASAP -- if main is busy, the queued
    // ticks accumulate and drain in a burst, which the eye reads as
    // continuous scroll instead of the long-pause-then-jump pattern.
    m_waterfallTickerThread = new QThread(this);
    m_waterfallTickerThread->setObjectName(QStringLiteral("WaterfallTickerThread"));
    m_waterfallTicker = new WaterfallTicker();  // no parent -- moved to thread
    // moveToWorkerThread() moves m_timer (a value member, hence not a
    // QObject child) along with *this. moveToThread() alone strands
    // m_timer on main, which then refuses start() from the worker.
    m_waterfallTicker->moveToWorkerThread(m_waterfallTickerThread);
    connect(m_waterfallTickerThread, &QThread::finished,
            m_waterfallTicker, &QObject::deleteLater);
    // Elevate the ticker thread to USER_INTERACTIVE QoS so its event
    // loop (which carries the PreciseTimer) sits in the same scheduling
    // class as the GUI + DSP threads and is consistently preferred over
    // compile workers (DEFAULT QoS) under heavy build load.  Earlier
    // revisions used USER_INITIATED here; 2026-05-26 KG4VCF bench
    // showed that tier still let the ticker get preempted by ninja
    // workers, producing visible waterfall stutter on build kickoff.
    connect(m_waterfallTickerThread, &QThread::started,
            m_waterfallTicker,
            []() { NereusSDR::elevateLatencyCriticalThreadPriority(); });
    // Queued connection (default for cross-thread): tick fires on the
    // ticker thread, slot runs on the main thread when the event loop
    // is free.  See WaterfallTicker.h for the cadence-isolation rationale.
    connect(m_waterfallTicker, &WaterfallTicker::tick, this, [this]() {
        if (m_waterfallTickerPausedForTest) {
            return;
        }
        // A remote pan's rows go in by its row clock, read on every frame
        // (paintEvent) and here, so they keep going in while the pan is
        // not drawing. When this tick lands does not set when a row does.
        if (m_remoteSpectrum && m_remoteRowClock.running()) {
            pumpRemoteWaterfallOnTick();
            return;
        }
        onWaterfallTick();
    }, Qt::QueuedConnection);
    m_remoteRowSteadyClock.start();
    // Read once: a remote pan's row clock trace (diagnostics only).
    m_traceRemoteRows = qEnvironmentVariableIntValue("NEREUS_TRACE_REMOTE_ROWS") == 1;
    if (m_traceRemoteRows) {
        m_remoteRowClock.setObserver([this](const RemoteWaterfallRowClock::Event& event) {
            onRemoteRowClockEvent(event);
        });
    }
    m_waterfallTickerThread->start();
    applyWaterfallTickerPeriod();
    m_waterfallTicker->start();

    // Sub-epic E: debounce timer for waterfall history re-allocation
    // From AetherSDR SpectrumWidget.cpp:158-168 [@2bb3b5c]
    // (debounce timer added by unmerged AetherSDR PR #1478 — see plan §authoring-time #2)
    m_historyResizeTimer = new QTimer(this);
    m_historyResizeTimer->setSingleShot(true);
    m_historyResizeTimer->setInterval(250);
    connect(m_historyResizeTimer, &QTimer::timeout, this, [this]() {
        ensureWaterfallHistory();
        if (m_wfHistoryRowCount > 0) {
            rebuildWaterfallViewport();
        }
    });

    // Screen-thread plan (D7): a resize that needs a new image buffer
    // waits until the resizing rests. NereusSDR-original.
    m_resizeSettleTimer = new QTimer(this);
    m_resizeSettleTimer->setSingleShot(true);
    m_resizeSettleTimer->setInterval(kResizeSettleMs);
    connect(m_resizeSettleTimer, &QTimer::timeout, this, [this]() {
        rebuildWaterfallImage();
        update();
    });

    // 2026-05-26 KG4VCF perf instrumentation: 1 Hz poll that updates
    // PerfMonitor's memory-pressure sample and forces the overlay
    // texture to rebuild so the perf overlay (drawn into m_overlayStatic)
    // refreshes with the current stats.  Started only when the perf
    // overlay is toggled on (setShowPerfOverlay).
    m_perfPollTimer = new QTimer(this);
    m_perfPollTimer->setInterval(1000);
    connect(m_perfPollTimer, &QTimer::timeout, this, [this]() {
        const auto sample = pollMemoryPressure();
        PerfMonitor::instance().setMemoryStats(
            sample.compressing, sample.footprintMb);
        // 2026-05-26 KG4VCF: snapshot + cache + log a single line per
        // second so the operator (and anyone reading the launch log)
        // can grep "perf:" for ground-truth numbers without staring at
        // the overlay.  snapshotAndClearDeltas consumes the deltas
        // here; the overlay paint reads via lastSnapshot() to avoid
        // double-clearing.
        const auto s = PerfMonitor::instance().snapshotAndClearDeltas();
        const auto ml = memoryLockStats();
        qInfo().noquote() << QString(
            "perf: paint %1/%2 ms gap %3/%4 ms fft %5/%6 ms ovly %7/%8 ms"
            " audio_fill %9/%10 ms underruns %11 (+%12/s) udp %13 (+%14/s)"
            " tx_iq_under %15 (+%16/s)"
            " mem %17 MB%18 mlock %19 regions / %20 MB")
            .arg(s.paintMsAvg, 0, 'f', 1).arg(s.paintMsMax, 0, 'f', 1)
            .arg(s.gapMsAvg,   0, 'f', 1).arg(s.gapMsMax,   0, 'f', 1)
            .arg(s.fftMsAvg,   0, 'f', 1).arg(s.fftMsMax,   0, 'f', 1)
            .arg(s.ovlyMsAvg,  0, 'f', 1).arg(s.ovlyMsMax,  0, 'f', 1)
            .arg(s.audioFillAvgMs, 0, 'f', 1)
            .arg(s.audioFillMinMs, 0, 'f', 1)
            .arg(s.audioUnderrunsTotal).arg(s.audioUnderrunsDelta)
            .arg(s.udpDropsTotal).arg(s.udpDropsDelta)
            .arg(s.txIqUnderrunsTotal).arg(s.txIqUnderrunsDelta)
            .arg(s.memFootprintMb, 0, 'f', 0)
            .arg(s.memCompressing ? QStringLiteral(" COMPRESSING")
                                  : QString{})
            .arg(ml.regionsLocked)
            .arg(ml.bytesLocked / (1024.0 * 1024.0), 0, 'f', 1);
        markOverlayDirty();
        update();
    });
    // Restore persisted toggle (default off).  setShowPerfOverlay
    // handles the timer-start side effect.
    {
        const bool persisted =
            AppSettings::instance()
                .value(QStringLiteral("ShowPerfOverlay"),
                       QStringLiteral("False")).toString()
            == QStringLiteral("True");
        if (persisted) {
            setShowPerfOverlay(true);
        }
    }

    // Phase 3Q-8: child label for the disconnect overlay. Composites in both
    // CPU and GPU paint paths (QRhi early-returns from paintEvent so a QPainter
    // overlay there would crash; a child QWidget gets stacked by Qt instead).
    m_disconnectLabel = new QLabel(QStringLiteral("DISCONNECTED"), this);
    m_disconnectLabel->setAlignment(Qt::AlignCenter);
    m_disconnectLabel->setStyleSheet(QStringLiteral(
        "QLabel { background-color: rgba(10, 12, 20, 200);"
        " color: #c14848; font-size: 36pt; font-weight: bold;"
        " letter-spacing: 8px; }"));
    m_disconnectLabel->hide();
    m_disconnectLabel->installEventFilter(this);

#ifdef NEREUS_GPU_SPECTRUM
    // Tags sit in their own widget. QRhiWidget::paintEvent cannot draw
    // them, and baking them into an overlay texture uploads the spectrum
    // band on every report. The child repaints by itself.
    class RoundtableTagLayer : public QWidget {
    public:
        explicit RoundtableTagLayer(SpectrumWidget* spectrum)
            : QWidget(spectrum), m_spectrum(spectrum)
        {
            setAttribute(Qt::WA_TransparentForMouseEvents, true);
            setAttribute(Qt::WA_NoSystemBackground, true);
            setAttribute(Qt::WA_TranslucentBackground, true);
            setAutoFillBackground(false);
            setFocusPolicy(Qt::NoFocus);
            QPalette pal = palette();
            pal.setColor(QPalette::Window, Qt::transparent);
            setPalette(pal);
        }

    protected:
        void paintEvent(QPaintEvent*) override
        {
            QPainter painter(this);
            m_spectrum->paintRoundtableTags(painter);
        }

    private:
        SpectrumWidget* m_spectrum;
    };
    m_roundtableTagLayer = new RoundtableTagLayer(this);
    m_roundtableTagLayer->setGeometry(0, 0, width(), height());
    // Shown only while it has tags or your line to draw (refreshRoundtableTagLayer):
    // a visible translucent child makes every GPU frame copy the window under it.
    m_roundtableTagLayer->hide();
#endif

    m_wfTimestampLabel = new QLabel(this);
    m_wfTimestampLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    m_wfTimestampLabel->setAttribute(Qt::WA_NoSystemBackground, true);
    m_wfTimestampLabel->setAutoFillBackground(false);
    m_wfTimestampLabel->setStyleSheet(QStringLiteral(
        "QLabel { background: transparent; color: rgb(200, 220, 255); }"));
    m_wfTimestampLabel->hide();
    // Above the parent surface, below every sibling overlay. A clock tick
    // must never overtake a flag, open flyout or disconnect banner.
    m_wfTimestampLabel->lower();

    // Phase 3M-4 Task 12 — two-tone IMD overlay analytical core.
    // Presenter-owned helper; the pointer is a non-owning legacy alias.
    m_imdOverlay = &m_imdPresenter.m_overlay;

    // 3D Stacked-Trace Spectrum Plan Task 18: create and bind this
    // widget's DisplaySettingsModel last, after every other member is
    // initialised. m_panIndex is already known here (its in-class
    // initializer runs before this constructor body, and no earlier
    // statement above changes it), so the model starts scoped to
    // whatever pan this widget currently claims; a caller that later
    // calls setPanIndex() re-scopes both together.
    m_displaySettings = new DisplaySettingsModel(this);
    m_displaySettings->setPanIndex(m_panIndex);
    bindDisplaySettings();
    loadTransmitDisplayScale(false);
    loadSharedAppearanceSettings(false);
    loadSharedWaterfallGradients(false);
    loadSharedTransmitWaterfallSettings(false);
    m_announcedEffectiveWaterfallLevels = effectiveWaterfallLevels();
}

SpectrumWidget::~SpectrumWidget()
{
    // Screen-thread plan Task 15: the reduction thread stops (after the
    // frame it is reducing, if any) before anything it reports to goes.
    m_reductionThread.reset();
    auto& pans = spectrumPeaksPans();
    pans.erase(std::remove(pans.begin(), pans.end(), this), pans.end());
    prepareForShutdown();
    // 2026-05-25 KG4VCF bench fix #4: shut down the waterfall ticker
    // thread cleanly so its QTimer + event loop are torn down before
    // m_waterfallTicker is deleted (which happens via the finished ->
    // deleteLater wire).
    if (m_waterfallTicker) {
        m_waterfallTicker->stop();
    }
    if (m_waterfallTickerThread != nullptr) {
        m_waterfallTickerThread->quit();
        m_waterfallTickerThread->wait(2000);
    }
}

// ---- Settings persistence ----
// Per-pan keys go through core/settings/PanDisplayKeys: the bare key
// ("DisplayWfOpacity") is the Setup default every pan shows, and
// "DisplayWfOpacity_<N>" is pan N's own override, pan 0 included. An
// override is written only when it differs from what the pan would
// inherit. Before the display pill plan (Task 1) pan 0 wrote the bare key
// itself and the others fell back to it; an install from then loads the
// same values now, because the bare key it left behind is the default.
namespace {

// The PureSignal two-tone inspector and guide keys are not display pill
// keys and keep the layout they were saved with: the bare key for pan 0,
// "<base>_<N>" for pan N.
QString imdPresentationKey(const QString& base, int panIndex)
{
    if (panIndex == 0) {
        return base;
    }
    return QStringLiteral("%1_%2").arg(base).arg(panIndex);
}

// Ship defaults of the per-pan keys this widget persists itself (the
// DisplaySettingsModel keeps its own fourteen). Each is the default
// loadSettings() falls back to for that key. visitPerPanSettings() hands
// them to PanDisplayKeys::writeSparse() so a pan still showing the ship
// default writes no key, and resetPanDisplayOverrides() restores the ones
// loadSettings() would otherwise leave at whatever the member holds.
// tst_pan_display_settings_inherit's "an untouched widget saves nothing"
// case fails if one of these drifts from loadSettings() or the header.
constexpr float  kPanDefaultBandwidthHz          = 192000.0f;
constexpr float  kPanDefaultWfHighLevel          = -62.0f;
constexpr float  kPanDefaultWfLowLevel           = -122.0f;
constexpr bool   kPanDefaultCtunEnabled          = true;
constexpr int    kPanDefaultSpectrumAverageMs    = 30;
constexpr int    kPanDefaultWaterfallAverageMs   = 120;
constexpr int    kPanDefaultPeakHoldResetMs      = 2000;
// From Thetis setup.designer.cs:53039-53043 [v2.10.3.15] (udDisplayLineWidth
// Value 1.0), through ControlRanges::kDisplayLineWidthDefaultPx.
constexpr float  kPanDefaultLineWidth            =
    static_cast<float>(ControlRanges::kDisplayLineWidthDefaultPx);
constexpr float  kPanDefaultCalOffset            = 0.0f;
constexpr bool   kPanDefaultPeakHoldEnabled      = false;
constexpr bool   kPanDefaultGradientEnabled      = false;
constexpr bool   kPanDefaultWfAgc                = true;
constexpr bool   kPanDefaultClarityEnabled       = true;
// Approved live reference levels(), non-Clarity trims and final RX gap.
// docs/architecture/2026-10-12-display-rebuild-reference/display-pill-live.html:557-573.
constexpr float kWaterfallHighTrimDbPerGainStep = 0.3f;
constexpr float kEffectiveWaterfallGapDb = 5.0f;
constexpr bool   kPanDefaultWfNfAgc              = false;
constexpr int    kPanDefaultWfNfAgcOffsetDb      = 0;
// Display pill plan Task 17 (design S7): the NF-AGC offset is kept in
// tenths of a dB.
constexpr int    kWfNfAgcOffsetTenthsPerDb       = 10;
constexpr bool   kPanDefaultWfStopOnTx           = false;
constexpr int    kPanDefaultWfOpacity            = 100;
constexpr int    kPanDefaultWfUpdatePeriodMs     = 30;
constexpr int    kPanDefaultTxWfLowLevel         = -70;
constexpr int    kPanDefaultTxWfHighLevel        = 30;
constexpr bool   kPanDefaultWfUseSpectrumMinMax  = false;
constexpr bool   kPanDefaultShowRxFilterOnWf     = false;
constexpr bool   kPanDefaultShowTxFilterOnRxWf   = true;
constexpr bool   kPanDefaultDrawTxFilter         = true;
constexpr bool   kPanDefaultShowRxZeroLine       = false;
constexpr bool   kPanDefaultShowTxZeroLine       = false;
constexpr bool   kPanDefaultGridEnabled          = true;
constexpr bool   kPanDefaultShowZeroLine         = false;
constexpr bool   kPanDefaultShowFps              = false;
constexpr bool   kPanDefaultShowCursorFreq       = true;
constexpr bool   kPanDefaultDbmScaleVisible      = true;
// Display pill plan Task 4.
// From AetherSDR src/gui/SpectrumWidget.h:1772 [@1e0718ad] (off).
constexpr bool   kPanDefaultWfBlankingEnabled    = false;
// NereusSDR design (follow-up wave F1): the NB Blank threshold is how many
// dB a row's level must be above the baseline to be replaced (the level is
// the row's median in dB since 2026-10-22, WaterfallImpulseBlanker). 1 to
// 20 dB in 1 dB steps, 6 dB unless set. AetherSDR's control (5 to 95,
// default 15, src/gui/SpectrumOverlayMenu.cpp:1600 [@1e0718ad]) is a
// factor of raw tile intensity and is not carried over; see
// blankWaterfallRow.
constexpr int    kPanDefaultWfBlankingThresholdDb = 6;
constexpr int    kWfBlankingThresholdDbMin        = 1;
constexpr int    kWfBlankingThresholdDbMax        = 20;
// The rows of history needed before a row can be called a burst (AetherSDR
// src/gui/SpectrumWidget.cpp:8449 [@1e0718ad]) are
// WaterfallImpulseBlanker::kMinRows. AetherSDR's cap on what a burst row
// adds to the baseline (1.05x, :8460) is not kept: only accepted rows enter
// the baseline now, and a lasting rise is let through after two rows.
// From AetherSDR src/gui/SpectrumWidget.h:1426 [@1e0718ad] (0 = Auto).
constexpr int    kPanDefaultFreqGridSpacingHz    = 0;
// From AetherSDR src/gui/SpectrumWidget.cpp:3038 [@1e0718ad] (8 to 14).
// NereusSDR, based on AetherSDR: the default is the 10 px this widget's
// scale text always was, where AetherSDR's is 8 pt.
constexpr int    kPanDefaultFreqScaleFontPx      = 10;
constexpr int    kFreqScaleFontPxMin             = 8;
constexpr int    kFreqScaleFontPxMax             = 14;
// Display pill plan Task 5: the spectrum background.
// NereusSDR: off until the operator turns it on (no picture ships).
constexpr bool   kPanDefaultBackgroundEnabled    = false;
// From AetherSDR src/gui/SpectrumWidget.h:1731 [@1e0718ad] (80) and
// :437 [@1e0718ad] (0 to 100).
constexpr int    kPanDefaultBackgroundOpacity    = 80;
constexpr int    kBackgroundOpacityMin           = 0;
constexpr int    kBackgroundOpacityMax           = 100;
// From AetherSDR src/gui/SpectrumWidget.cpp:14379 [@1e0718ad]
//   const QColor dk = m_fftFillColor.darker(300);
// QColor::darker's factor for the GPU fill's lower edge.
constexpr int    kFillBaseDarkerFactor           = 300;

bool isFreqGridSpacing(int hz)
{
    if (hz == 0) {
        return true;
    }
    for (const int allowed : SpectrumWidget::kFreqGridSpacingsHz) {
        if (allowed == hz) {
            return true;
        }
    }
    return false;
}
constexpr float  kPanDefaultTxGridRefLevel       = 20.0f;   // m_txRefLevel
constexpr float  kPanDefaultTxGridDynamicRange   = 100.0f;  // m_txDynamicRange
constexpr double kPanDefaultTxViewBandwidthHz    = 8000.0;  // m_txViewBandwidthHz
const QColor kPanDefaultTxWfLowColor{Qt::black};
const QColor kPanDefaultFillColor{0x00, 0xe5, 0xff};
// Existing renderer seeds from SpectrumWidget.h, reused for per-pan reset.
const QColor kPanDefaultNoiseFloorColor{0xFF, 0x40, 0xFF};
const QColor kPanDefaultNoiseFloorTextColor{Qt::yellow};
const QColor kPanDefaultNoiseFloorFastColor{0xC8, 0xC8, 0xC8};
const QColor kPanDefaultPeakValueColor{0x1E, 0x90, 0xFF};
// Existing Spectrum Peaks load defaults, reused by per-pan persistence.
constexpr int kPanDefaultActivePeakHoldDurationMs = 2000;
constexpr double kPanDefaultActivePeakHoldDropDbPerSec = 6.0;
constexpr int kPanDefaultPeakBlobsCount = 3;
constexpr int kPanDefaultPeakBlobsHoldMs = 500;
constexpr double kPanDefaultPeakBlobsFallDbPerSec = 6.0;
const QColor kPanDefaultActivePeakHoldColor{0xFF, 0xD7, 0x00, 0xFF};
const QColor kPanDefaultPeakBlobColor{0xFF, 0x45, 0x00, 0xFF};
const QColor kPanDefaultPeakBlobTextColor{0x7F, 0xFF, 0x00, 0xFF};

// From AetherSDR src/gui/SpectrumWidget.h:1736 [@1e0718ad]
const QColor kPanDefaultBackgroundColor{0x0a, 0x0a, 0x14};
const QColor kPanDefaultGridColor{255, 255, 255, 40};
const QColor kPanDefaultGridFineColor{255, 255, 255, 20};
const QColor kPanDefaultHGridColor{255, 255, 255, 40};
// NereusSDR differs here by the maintainer's design choice (2026-11-17):
// the workspace's bright white-grey text, not Thetis's yellow
// (display.cs:2003 grid_text_color, AetherSDR's {255, 255, 0}). A stored
// yellow from before is forgotten once at startup, see
// AppSettings::forgetOldDefaultGridTextColor().
const QColor kPanDefaultGridTextColor = QColor::fromString(Workspace::kTextPrimary);
const QColor kPanDefaultRxZeroLineColor{255, 0, 0};
const QColor kPanDefaultTxZeroLineColor{255, 184, 0};
const QColor kPanDefaultBandEdgeColor{255, 0, 0};
const QColor kPanDefaultTxFilterColor{255, 120, 60, 46};
const QColor kPanDefaultRxFilterColor{0x00, 0xb4, 0xd8, 80};
const QColor kPanDefaultTnfFilterColor{255, 80, 80, 80};
const QColor kPanDefaultSubRxFilterColor{180, 0, 220, 80};

QString panBoolText(bool value)
{
    return value ? QStringLiteral("True") : QStringLiteral("False");
}

QString panFloatText(float value)
{
    return QString::number(static_cast<double>(value));
}

QString panColorText(const QColor& c)
{
    return c.name(QColor::HexArgb);
}

} // namespace

// 3D Stacked-Trace Spectrum Plan Task 18: forwards to m_displaySettings
// so the owned model's per-pan keys always track this widget's own. The
// guard is defensive only -- by the time any external caller can reach
// this method the constructor has already run to completion and
// m_displaySettings is never null again after that -- but costs nothing
// to keep honest.
void SpectrumWidget::setPanIndex(int idx)
{
    m_panIndex = idx;
    if (m_displaySettings) {
        m_displaySettings->setPanIndex(idx);
    }
}

// Display pill plan Task 2. While a load is running no pan announces a
// display change: a load assigns values, it does not change them one at a
// time, and the two setters it does call (peak hold, the peak value
// readout) reach the other pans through shareWithOtherPans(). One count for
// every pan, GUI thread only, like the pans themselves.
namespace {
int& displayAnnounceHoldDepth()
{
    static int depth = 0;
    return depth;
}

class DisplayAnnounceHold
{
public:
    DisplayAnnounceHold()  { ++displayAnnounceHoldDepth(); }
    ~DisplayAnnounceHold() { --displayAnnounceHoldDepth(); }
    DisplayAnnounceHold(const DisplayAnnounceHold&) = delete;
    DisplayAnnounceHold& operator=(const DisplayAnnounceHold&) = delete;
};
} // namespace

void SpectrumWidget::announceDisplaySetting(const QString& keyBase)
{
    if (displayAnnounceHoldDepth() > 0) {
        return;
    }
    emit displaySettingChanged(keyBase);
}

void SpectrumWidget::announceEffectiveWaterfallLevels()
{
    const std::pair<float, float> levels = effectiveWaterfallLevels();
    if (!std::isfinite(levels.first) || !std::isfinite(levels.second)) { return; }
    if (m_announcedEffectiveWaterfallLevels
        && std::abs(m_announcedEffectiveWaterfallLevels->first - levels.first) < 1e-6f
        && std::abs(m_announcedEffectiveWaterfallLevels->second - levels.second) < 1e-6f) {
        return;
    }
    m_announcedEffectiveWaterfallLevels = levels;
    // Runtime-only pseudo-key: no inventory entry, save or measurement.
    announceDisplaySetting(QStringLiteral("DisplayWfEffectiveLevels"));
}

void SpectrumWidget::loadSettings()
{
    // Task 2: nothing is announced from here (see DisplayAnnounceHold).
    const DisplayAnnounceHold announceHold;
    const QScopedValueRollback<bool> loadingTransmit(m_loadingTransmitDisplayScale, true);

    auto& s = AppSettings::instance();

    // A pan that has never been configured looks like the Setup default.
    //
    // Display pill plan Task 1: what an untouched pan follows is now the
    // Setup default in the bare key, not "pan 0". The two were the same
    // thing before (pan 0 wrote the bare key), and still are for a value
    // pan 0 has not overridden. The history below is why the fallback is
    // taken at read time; it reads "pan 0" where it now means the default.
    //
    // Bench report 2026-07-30 (JJ, KG4VCF): the second and later pans did
    // not honour the display settings. Two separate causes; this is the
    // second. Setup was pushing to one widget (fixed in MainWindow), and
    // separately a pan opening for the first time had no keys of its own, so
    // every read fell through to the hardcoded ship defaults and the new pan
    // came up looking nothing like the one beside it.
    //
    // Inheriting is done at read time rather than by copying pan 0's keys
    // into the new pan's namespace. Copying would make the new pan's
    // settings independent immediately, freezing whatever pan 0 happened to
    // look like at that instant; the fallback instead means an untouched pan
    // keeps following pan 0, and stops the moment the operator gives it a
    // value of its own, because that write creates the per-pan key which
    // then wins. "Follow pan 1 until you say otherwise", which is the model
    // chosen on 2026-07-30, expressed in one place.
    //
    m_imdInspectorVisible = s.value(imdPresentationKey(QStringLiteral("PureSignalImdInspectorVisible"), m_panIndex), QStringLiteral("False")).toString() == QStringLiteral("True");
    m_imdGuidesVisible = s.value(imdPresentationKey(QStringLiteral("PureSignalImdGuidesVisible"), m_panIndex), QStringLiteral("True")).toString() == QStringLiteral("True");
    emit imdPresentationChanged();
    // Pan 0 is a pan like any other here: its own key is "<base>_0" and it
    // falls back to the bare key the same way.
    auto rawValue = [&](const QString& key) -> QString {
        return PanDisplayKeys::read(key, m_panIndex, QString()).toString();
    };

    auto readFloat = [&](const QString& key, float def) -> float {
        QString val = rawValue(key);
        if (val.isEmpty()) { return def; }
        bool ok = false;
        float v = val.toFloat(&ok);
        return ok ? v : def;
    };
    auto readInt = [&](const QString& key, int def) -> int {
        QString val = rawValue(key);
        if (val.isEmpty()) { return def; }
        bool ok = false;
        int v = val.toInt(&ok);
        return ok ? v : def;
    };
    auto readBool = [&](const QString& key, bool def) -> bool {
        const QString val = rawValue(key);
        if (val.isEmpty()) { return def; }
        return val == QStringLiteral("True");
    };

    // Note for anyone adding a setting here: keys read through rawValue
    // (PanDisplayKeys::read) are per pan and inherit the Setup default.
    // Every one of them must also be in visitPerPanSettings(), which is
    // what saves it and what a reset clears. Keys read
    // straight off AppSettings (Active Peak Hold, Peak Blobs) are global and
    // every pan already sees the same value, which is deliberate and matches
    // Thetis keeping some display settings global while splitting others
    // per receiver (SpectrumGridMax vs RX2SpectrumGridMax, display.cs:1750
    // and :1855 [v2.10.3.15]). Pick which one a new setting is; do not read
    // a per-pan key without going through rawValue, or that setting will
    // silently stop inheriting.

    // 3D Stacked-Trace Spectrum Plan Task 23: DisplaySettingsModel is now
    // the persister for its own fourteen fields (Colour Scheme, Colour
    // Gain, Black Level, Ref Level, Dyn Range, Fill Alpha, Fill trace,
    // Spectrum mode, 3D Gain, 3D Span, 3D Angle, 3D Speed, 3D Slice
    // Shadow, split fraction) -- this function no longer reads any of
    // their AppSettings keys itself. Load the model once, up front, with
    // its own signals blocked: DisplaySettingsModel::load() calls its own
    // setters, which -- through bindDisplaySettings()'s model-to-widget
    // connections -- would otherwise fire straight back into this
    // widget's OWN appliers (setRefLevel(), setWfColorGain(), ...) for
    // every seeded value that differs from the model's just-constructed
    // ship default. Each of those appliers calls update() and
    // scheduleSettingsSave() and increments m_displaySettingsApplyCount,
    // none of which loadSettings() is allowed to do (see
    // displaySettingsApplyCountForTest()'s "no apply during load"
    // contract). Blocking the model's signals lets its own members settle
    // silently; every read of the fourteen below this point copies the
    // model's freshly loaded getter straight into this widget's member,
    // never through this widget's own setters. 3D Floor is excluded from
    // the model's load() (see DisplaySettingsModel.h's file header) and
    // stays out of this function exactly as before Task 23.
    {
        const QSignalBlocker blocker(m_displaySettings);
        m_displaySettings->load();
    }

    // Ship defaults — calibrated 2026-04-30 against a live ANAN-G2 with
    // a typical residential noise floor (-115 to -120 dBm in the
    // amateur HF bands). Earlier defaults ran 12 dB hotter (Grid -36 /
    // -104, Wf -50 / -110, Wf black 98) and gave a noisy first-launch
    // experience — band noise jammed the bottom of the panadapter and
    // lit up the waterfall floor. Shifting the entire reference plane
    // down 12 dB gives a clean "noise sits low" first impression.
    // Dynamic range (68 dB grid, 60 dB waterfall) is unchanged. Now
    // sourced from the model (Task 23), which carries the identical
    // defaults (DisplaySettingsModel.h's m_refLevel/m_dynamicRange
    // in-class initializers).
    //
    // Display pill plan Task 9: the model no longer loads these two. The
    // receive range is the band store's (PanadapterModel through PanModels,
    // setReceiveDbmRange()), and DisplayGridMax / DisplayGridMin, bare or
    // with a pan suffix, are not read or written here any more. A new
    // widget keeps its in-class range (the same -48 / 68 the model starts
    // with) until the band store sets one; a reload leaves the live range
    // alone.
    m_spectrumFrac   = m_displaySettings->spectrumFrac();

    // Phase 3G-12: persist the spectrum zoom level (visible bandwidth)
    // across app restarts. Center frequency is persisted indirectly via
    // SliceModel (slice frequency), so only bandwidth needs its own key.
    // Default 192000 Hz = 192 kHz matches the P1 base sample rate.
    m_bandwidthHz    = static_cast<double>(
                          readFloat(QStringLiteral("DisplayBandwidth"), 192000.0f));
    m_wfColorGain    = m_displaySettings->wfColorGain();   // Task 23: was readInt(DisplayWfColorGain)
    m_wfBlackLevel   = m_displaySettings->wfBlackLevel();  // Task 23: was readInt(DisplayWfBlackLevel)
    m_wfHighThreshold = readFloat(QStringLiteral("DisplayWfHighLevel"), -62.0f);
    m_wfLowThreshold = readFloat(QStringLiteral("DisplayWfLowLevel"), -122.0f);
    // Seed render-active mirror from persistent user values — matches
    // Thetis's per-render local seed at display.cs:6575/6590
    // [v2.10.3.13]. AGC / NF-AGC / Clarity will override these at
    // composeWaterfallActiveThresholds() time; the persistent fields
    // above stay untouched (issue #230 fix).
    m_wfActiveHighThreshold = m_wfHighThreshold;
    m_wfActiveLowThreshold  = m_wfLowThreshold;
    m_fillAlpha      = m_displaySettings->fillAlpha();     // Task 23: was readFloat(DisplayFftFillAlpha)
    m_panFill        = m_displaySettings->panFill();       // Task 23: was readBool(DisplayPanFill)

    m_ctunEnabled    = readBool(QStringLiteral("DisplayCtunEnabled"), true);
    m_ctunPreference = m_ctunEnabled;

    // Task 23: was readInt(DisplayWfColorScheme) + qBound(0, ..., Count-1);
    // the model's own setWfColorScheme() clamps to the identical [0,7]
    // range (WfColorScheme::Count == 8).
    m_wfColorScheme = static_cast<WfColorScheme>(m_displaySettings->wfColorScheme());

    // Phase 3G-8 commit 3: spectrum renderer state.
    // DisplayAverageMode + DisplayAverageAlpha are retired keys (v0.3.0
    // migration removes the mode key; the alpha key is retired by the
    // schema-v4 migration below — alphas now derive from per-side ms time
    // constants via the Thetis α = exp(-1/(fps×τ)) formula).
    const int avgRaw = readInt(QStringLiteral("DisplayAverageMode"),
                               static_cast<int>(AverageMode::Logarithmic));
    m_averageMode = static_cast<AverageMode>(qBound(0, avgRaw,
                          static_cast<int>(AverageMode::Count) - 1));

    // Per-side averaging time constants. Defaults match Thetis (setup.cs
    // udDisplayAVGTime = 30 ms, udDisplayAVTimeWF = 120 ms). Range matches
    // Thetis: 1..9999 ms (clampAverageTimeMs).
    m_spectrumAverageTimeMs = clampAverageTimeMs(
        readInt(QStringLiteral("DisplaySpectrumAverageTimeMs"), 30));
    m_waterfallAverageTimeMs = clampAverageTimeMs(
        readInt(QStringLiteral("DisplayWaterfallAverageTimeMs"), 120));
    recomputeAverageAlphas();

    // Task 2.1: Detector + Averaging split. New keys alongside legacy.
    // Ported from Thetis specHPSDR.cs:302-415 [v2.10.3.13].
    // RX1 scope dropped — pan-agnostic naming per design Section 1B.
    {
        const int detRaw = readInt(QStringLiteral("DisplaySpectrumDetector"),
                                   static_cast<int>(SpectrumDetector::Peak));
        m_spectrumDetector = static_cast<SpectrumDetector>(
            qBound(0, detRaw, static_cast<int>(SpectrumDetector::Count) - 1));

        const int avgNewRaw = readInt(QStringLiteral("DisplaySpectrumAveraging"),
                                      static_cast<int>(SpectrumAveraging::LogRecursive));
        m_spectrumAveraging = static_cast<SpectrumAveraging>(
            qBound(0, avgNewRaw, static_cast<int>(SpectrumAveraging::Count) - 1));

        const int wfDetRaw = readInt(QStringLiteral("DisplayWaterfallDetector"),
                                     static_cast<int>(SpectrumDetector::Peak));
        m_waterfallDetector = static_cast<SpectrumDetector>(
            qBound(0, wfDetRaw, static_cast<int>(SpectrumDetector::Count) - 1));

        const int wfAvgNewRaw = readInt(QStringLiteral("DisplayWaterfallAveraging"),
                                        static_cast<int>(SpectrumAveraging::None));
        m_waterfallAveraging = static_cast<SpectrumAveraging>(
            qBound(0, wfAvgNewRaw, static_cast<int>(SpectrumAveraging::Count) - 1));
    }
    // DisplayPeakHoldDelayMs is a retired key (v0.3.0 migration removes it).
    // The legacy static peak hold uses DisplayPeakHoldResetMs (renamed to avoid
    // collision with the retired key and with DisplayActivePeakHoldDurationMs
    // which belongs to the new ActivePeakHold system introduced in Task 2.5).
    m_peakHoldDelayMs  = readInt(QStringLiteral("DisplayPeakHoldResetMs"), 2000);
    // A stored width is held to 0.1 to 5 px and to a tenth of a pixel, the
    // range the pill and Setup offer (ControlRanges::kDisplayLineWidth*).
    m_lineWidth        = static_cast<float>(ControlRanges::displayLineWidthPx(
        ControlRanges::displayLineWidthTenths(
            readFloat(QStringLiteral("DisplayLineWidth"), kPanDefaultLineWidth))));
    m_dbmCalOffset     = readFloat(QStringLiteral("DisplayCalOffset"), 0.0f);
    const bool peakOn = readBool(QStringLiteral("DisplayPeakHoldEnabled"), false);
    const bool gradOn = readBool(QStringLiteral("DisplayGradientEnabled"), false);
    m_gradientEnabled = gradOn;
    // Delay the peak hold enable path until the timer infra is ready.
    if (peakOn) {
        setPeakHoldEnabled(true);
    }

    // Approved rebuild: these existing picture controls now read each
    // pan's override before the bare master. Historical scope follows.
    // Tasks 2.5 / 2.6 — Active Peak Hold + Peak Blobs persisted state.
    // SpectrumPeaksPage owns the UI but the renderer needs the persisted
    // values at app-start time. The keys are global (one set for every
    // pan), so the same load also serves every pan's live reload.
    loadSpectrumPeaksSettings();
    m_dbGridStep = qBound(kMinDbGridStep,
        readInt(QStringLiteral("DisplayGridStep"), kDefaultDbGridStep), kMaxDbGridStep);

    // Phase 3G-8 commit 4: waterfall renderer state.
    m_wfAgcEnabled = readBool(QStringLiteral("DisplayWfAgc"), true);
    m_clarityEnabled = readBool(QStringLiteral("ClarityEnabled"), kPanDefaultClarityEnabled);
    // Task 2.8: NF-AGC settings (DisplayWfReverseScroll key intentionally not
    // read here — W5 removed; key migration handled in Task 5.1).
    m_wfNfAgcEnabled = readBool(QStringLiteral("WaterfallNFAGCEnabled"), false);
    // Rulings wave R6: the offset is whole dB. A fraction stored by an
    // earlier build of this branch ("-3.5", from the pill's 0.1 dB steps)
    // is rounded to the nearest dB as it is read.
    m_wfNfAgcOffsetTenthsDb = std::clamp(
        qRound(readFloat(QStringLiteral("WaterfallAGCOffsetDb"),
                         static_cast<float>(kPanDefaultWfNfAgcOffsetDb)))
            * kWfNfAgcOffsetTenthsPerDb,
        WaterfallLevelFollower::kNoiseFloorAgcOffsetMinDb * kWfNfAgcOffsetTenthsPerDb,
        WaterfallLevelFollower::kNoiseFloorAgcOffsetMaxDb * kWfNfAgcOffsetTenthsPerDb);
    m_wfStopOnTx = readBool(QStringLiteral("WaterfallStopOnTx"), false);
    // Display pill plan Task 4: NB Blank.
    // From AetherSDR src/gui/SpectrumWidget.cpp:2401-2405 [@1e0718ad]
    // NereusSDR design (follow-up wave F1): the threshold is in dB under
    // its own key, WaterfallBlankingThresholdDb. The factor's key
    // (WaterfallBlankingThreshold) is not read: a stored 15 or 1.15 was a
    // factor of intensity and must not be taken as dB.
    // NB Waterfall Blanker (#277)
    m_wfBlankerEnabled = readBool(QStringLiteral("WaterfallBlankingEnabled"),
                                  kPanDefaultWfBlankingEnabled);
    m_wfBlankerThresholdDb = std::clamp(
        readInt(QStringLiteral("WaterfallBlankingThresholdDb"),
                kPanDefaultWfBlankingThresholdDb),
        kWfBlankingThresholdDbMin, kWfBlankingThresholdDbMax);
    resetWaterfallBlanker();
    m_wfOpacity          = readInt(QStringLiteral("DisplayWfOpacity"), 100);
    m_wfUpdatePeriodMs   = readInt(QStringLiteral("DisplayWfUpdatePeriodMs"), 30);

    // 3M-5b: TX waterfall colormap settings.
    // From Thetis Display.cs:1911-1937 [v2.10.3.13+501e3f51] — TXWFAmpMin / TXWFAmpMax defaults.
    // From Thetis setup.cs:33314-33322 [v2.10.3.13+501e3f51] — comboColorPalette_tx default.
    // From Thetis Display.cs:2516-2521 [v2.10.3.13+501e3f51] — waterfall_low_color_tx default Black.
    loadSharedTransmitWaterfallSettings(true);
    // 3M-5c: Custom gradient encoded text (default empty -> picker reverts
    // to Thetis-verbatim 8-stop grayscale on first show; the cached
    // m_txCustomLut stays invalid until the user picks Custom palette and
    // mutates the gradient at least once).
        // Rebuild cached LUT from persisted encoded text. Same Thetis
        // setup.cs:33314-33322 [v2.10.3.13+501e3f51] consumer pattern as
        // setTxWfGradient() but invoked at load time so the very first
        // MOX paint after launch already has the cached 101-color LUT.
    loadSharedWaterfallGradients(true);

    // Sub-epic E: scrollback depth (default 20 min, range 60s..20min).
    m_waterfallHistoryMs = PanDisplayKeys::read(
        QStringLiteral("DisplayWaterfallHistoryMs"), m_panIndex,
        QString::number(static_cast<qint64>(kDefaultWaterfallHistoryMs))
    ).toLongLong();
    m_wfUseSpectrumMinMax = readBool(QStringLiteral("DisplayWfUseSpectrumMinMax"), false);
    const int wfAvgRaw = readInt(QStringLiteral("DisplayWfAverageMode"),
                                 static_cast<int>(AverageMode::None));
    m_wfAverageMode = static_cast<AverageMode>(qBound(0, wfAvgRaw,
                          static_cast<int>(AverageMode::Count) - 1));
    const int tsPosRaw = readInt(QStringLiteral("DisplayWfTimestampPos"),
                                 static_cast<int>(TimestampPosition::None));
    m_wfTimestampPos = static_cast<TimestampPosition>(qBound(0, tsPosRaw,
                           static_cast<int>(TimestampPosition::Count) - 1));
    // The clock is drawn into the static overlay, which only its ticker
    // refreshes; a timestamp loaded on must start it, as the setter does.
    syncWfTimestampTicker();
    const int tsModeRaw = readInt(QStringLiteral("DisplayWfTimestampMode"),
                                  static_cast<int>(TimestampMode::UTC));
    m_wfTimestampMode = static_cast<TimestampMode>(qBound(0, tsModeRaw,
                            static_cast<int>(TimestampMode::Count) - 1));
    m_showRxFilterOnWaterfall = readBool(QStringLiteral("DisplayShowRxFilterOnWaterfall"), false);
    // Default True — same rationale as DisplayDrawTxFilter above: the TX
    // overlay should be visible during MOX out of the box.  The waterfall
    // column is independently MOX-gated at the call site.
    m_showTxFilterOnRxWaterfall = readBool(QStringLiteral("DisplayShowTxFilterOnRxWaterfall"), true);
    // Plan 4 D9 (Cluster E): persist DrawTXFilter flag.
    // From Thetis display.cs:2481 [v2.10.3.13]: DrawTXFilter property.
    // Until the Setup → Display TX Display page has a wired checkbox,
    // the user can set this in AppSettings XML directly.
    // Default True: pairs with the MOX-gated TX overlay paint at the call
    // sites (m_txFilterVisible && m_moxOverlay).  Without this, MOX flips
    // m_moxOverlay true, the RX cyan correctly hides, but the TX orange
    // never paints — the panadapter goes "clear" during TX/TUNE.
    m_txFilterVisible = readBool(QStringLiteral("DisplayDrawTxFilter"), true);
    m_showRxZeroLineOnWaterfall = readBool(QStringLiteral("DisplayShowRxZeroLine"), false);
    m_showTxZeroLineOnWaterfall = readBool(QStringLiteral("DisplayShowTxZeroLine"), false);

    // Phase 3G-8 commit 5: grid / scales state.
    m_gridEnabled = readBool(QStringLiteral("DisplayGridEnabled"), true);
    m_showZeroLine = readBool(QStringLiteral("DisplayShowZeroLine"), false);
    m_showFps = readBool(QStringLiteral("DisplayShowFps"), false);
    // B8 Task 21: cursor frequency readout persists across restarts.
    m_showCursorFreq = readBool(QStringLiteral("DisplayShowCursorFreq"), true);
    m_dbmScaleVisible = readBool(QStringLiteral("DisplayDbmScaleVisible"), true);

    // Transmit grid. Bounded on load so a value that cannot have come from a
    // deliberate drag heals to the Thetis seed instead of persisting: an
    // unusable transmit grid is self-trapping, because the strip the
    // operator would drag to fix it is the thing that stopped drawing.
    //
    // Approved one-computer TX scale supersedes the historical per-pan
    // workaround below. Read the valid historic bare pair and retire the
    // pill numbered keys, including pans not open. TX view bandwidth stays
    // a pan view preference.
    // Per pan, through rawValue, like every other key in this function. These
    // three shipped as bare global keys, which every pan then read AND wrote
    // while holding its own member: a pan that never transmitted would carry
    // the value it loaded at startup and put it back on its next save,
    // silently reverting a transmit-grid drag made on the pan that did.
    {
        // Bounds are the DRAG's bounds, not a second opinion about them.
        //
        // They were [-160, +20] while the drag handler clamped to Thetis's
        // [-200, +200]. The +20 half was the worse end: it is exactly the
        // transmit grid's default reference level, so an operator who dragged
        // the pinned scale UP to fix it saved a value the loader then threw
        // away, and the next launch came back to the same pinned grid with no
        // sign anything had happened. Found by Codex on PR #317.
        loadTransmitDisplayScale(true);

        bool okBw = false;
        const double bw =
            rawValue(QStringLiteral("DisplayTxViewBandwidth")).toDouble(&okBw);
        // Wide enough to see, narrow enough to be a transmit view.
        if (okBw && bw >= 1000.0 && bw <= 500000.0) { m_txViewBandwidthHz = bw; }
    }
    // The receive store mirrors whatever the live pair loaded above, since
    // the widget always comes up in receive. Not on a reload while keyed
    // (resetPanDisplayOverrides()): the live pair is the transmit grid
    // then, and nothing reloads the receive range (Task 9: it is the band
    // store's), so the receive store keeps what it holds.
    if (!m_moxOverlay) {
        m_rxRefLevel     = m_refLevel;
        m_rxDynamicRange = m_dynamicRange;
    }
    m_bandPlanFontSize = s.value(QStringLiteral("BandPlanFontSize"),
                                 QStringLiteral("6")).toInt();
    const int alignRaw = readInt(QStringLiteral("DisplayFreqLabelAlign"),
                                 static_cast<int>(FreqLabelAlign::Center));
    m_freqLabelAlign = static_cast<FreqLabelAlign>(qBound(0, alignRaw,
                           static_cast<int>(FreqLabelAlign::Count) - 1));
    // Display pill plan Task 4: grid spacing and scale text size.
    // From AetherSDR src/gui/SpectrumWidget.cpp:2415-2417 [@1e0718ad]
    // A stored spacing that is not one of the choices reads as Auto.
    {
        const int spacingHz = readInt(QStringLiteral("DisplayFreqGridSpacing"),
                                      kPanDefaultFreqGridSpacingHz);
        m_freqGridSpacingHz = isFreqGridSpacing(spacingHz)
                                  ? spacingHz : kPanDefaultFreqGridSpacingHz;
    }
    m_freqScaleFontPx = std::clamp(
        readInt(QStringLiteral("DisplayFreqScaleFontPx"), kPanDefaultFreqScaleFontPx),
        kFreqScaleFontPxMin, kFreqScaleFontPxMax);
    m_freqLabelCache.clear();

    auto readColor = [&](const QString& key, const QColor& def) -> QColor {
        const QString hex = rawValue(key);
        if (hex.isEmpty()) { return def; }
        QColor c = QColor::fromString(hex);
        return c.isValid() ? c : def;
    };
    m_fillColor = readColor(QStringLiteral("DisplayFillColor"), m_fillColor);
    // Display pill plan Task 5: the trace colour and the background.
    // From AetherSDR src/gui/SpectrumWidget.cpp:2387-2392 [@1e0718ad]
    // Trace line color is independent of the fill (#4239). Default matches the
    // legacy look where the line was drawn in the fill color (cyan).
    // NereusSDR, based on AetherSDR: with no colour stored the trace has
    // none of its own and is drawn in the fill colour, whatever that is.
    m_traceColor = readColor(QStringLiteral("DisplayTraceColor"), QColor());
    // From AetherSDR src/gui/SpectrumWidget.cpp:2453-2463 [@1e0718ad]
    // NereusSDR, based on AetherSDR: no bundled default picture and no
    // "none" path; on/off is its own key.
    m_bgEnabled = readBool(QStringLiteral("DisplayBackgroundEnabled"),
                           kPanDefaultBackgroundEnabled);
    m_bgOpacity = std::clamp(
        readInt(QStringLiteral("DisplayBackgroundOpacity"), kPanDefaultBackgroundOpacity),
        kBackgroundOpacityMin, kBackgroundOpacityMax);
    m_bgFillColor = readColor(QStringLiteral("DisplayBackgroundColor"),
                              kPanDefaultBackgroundColor);
    m_bgFillColor.setAlpha(255);
    m_bgImagePath = rawValue(QStringLiteral("DisplayBackgroundImage"));
    reloadBackgroundImage();
#ifdef NEREUS_GPU_SPECTRUM
    m_bgLayerDirty = true;
#endif
    // Plan 4 D9c-1: old single key "DisplayZeroLineColor" dropped (branch not
    // yet on main — no migration burden).  Load the split RX/TX keys.
    // Plan 4 D9b (Cluster F): TX / RX filter overlay colors.
    loadSharedAppearanceSettings(true);

    // Plan 4 D9c-4: TNF + SubRX scaffolding colors.
    m_tnfFilterColor   = readColor(QStringLiteral("DisplayTnfFilterColor"),   m_tnfFilterColor);
    m_subRxFilterColor = readColor(QStringLiteral("DisplaySubRxFilterColor"), m_subRxFilterColor);

    // Task 2.3: spectrum text overlay settings.
    // (DisplayShowMHzOnCursor key retired in 2026-05 — cursor is now
    // always MHz-formatted; visibility is handled by m_showCursorFreq /
    // DisplayShowCursorFreq below.)
    // From Thetis setup.cs:7061 [v2.10.3.13] lblDisplayBinWidth.
    m_showBinWidth = readBool(QStringLiteral("DisplayShowBinWidth"), false);
    // From Thetis display.cs:2304 [v2.10.3.13] m_bShowNoiseFloorDBM.
    m_showNoiseFloor = readBool(QStringLiteral("DisplayShowNoiseFloor"), false);
    {
        const int nfPos = readInt(QStringLiteral("DisplayShowNoiseFloorPosition"), 2);
        m_noiseFloorPosition = static_cast<OverlayPosition>(
            qBound(0, nfPos, static_cast<int>(OverlayPosition::BottomRight)));
    }
    // NF render parameters — From Thetis display.cs:2310-2337 + 5763 [v2.10.3.13].
    // Persisted format matches the rest of the codebase: c.name(HexArgb)
    // → "#AARRGGBB" via QColor::fromString round-trip.  The earlier
    // ColorSwatchButton::colorFromHex helper used a "#RRGGBBAA"
    // rearrangement that misinterpreted Thetis-red ("#FFFF0000" =
    // alpha=FF, R=FF, G=00, B=00) as transparent yellow (R=FF, G=FF,
    // B=00, alpha=00) — leaving the line invisible.  Stay on the
    // codebase-standard HexArgb format for consistency.
    auto readNfColor = [&rawValue](const QString& key, const QColor& def) -> QColor {
        const QString hex = rawValue(key);
        if (hex.isEmpty()) { return def; }
        const QColor c = QColor::fromString(hex);
        // Reject zero-alpha colours (a previous format mismatch persisted
        // these and they render invisible).  Fallback to the default.
        if (!c.isValid() || c.alpha() == 0) { return def; }
        return c;
    };
    {
        m_noiseFloorColor     = readNfColor(
            QStringLiteral("DisplayNoiseFloorColor"),     kPanDefaultNoiseFloorColor);
        m_noiseFloorTextColor = readNfColor(
            QStringLiteral("DisplayNoiseFloorTextColor"), kPanDefaultNoiseFloorTextColor);
        m_noiseFloorFastColor = readNfColor(
            QStringLiteral("DisplayNoiseFloorFastColor"), kPanDefaultNoiseFloorFastColor);
        m_noiseFloorLineWidth = qBound(1.0f,
            readFloat(QStringLiteral("DisplayNoiseFloorLineWidth"), 1.0f),
            5.0f);
        m_nfShiftDbm = qBound(-12.0f,
            readFloat(QStringLiteral("DisplayNoiseFloorShiftDb"), 0.0f),
            12.0f);
    }
    // From Thetis specHPSDR.cs:325 [v2.10.3.13] NormOneHzPan.
    m_dispNormalize = readBool(QStringLiteral("DisplayDispNormalize"), false);
    // From Thetis console.cs:20073 [v2.10.3.13] peak_text_delay=500.
    // Upstream tags preserved: //MW0LGE (from cited console.cs:20070) [v2.10.3.15]
    m_showPeakValueOverlay = readBool(QStringLiteral("DisplayShowPeakValueOverlay"), false);
    {
        const int pvPos = readInt(QStringLiteral("DisplayPeakValuePosition"), 1);
        m_peakValuePosition = static_cast<OverlayPosition>(
            qBound(0, pvPos, static_cast<int>(OverlayPosition::BottomRight)));
    }
    m_peakTextDelayMs = readInt(QStringLiteral("DisplayPeakTextDelayMs"), 500);
    m_peakTextDelayMs = qBound(50, m_peakTextDelayMs, 10000);
    // From Thetis console.cs:20278 [v2.10.3.13] Color.DodgerBlue (#1E90FF).
    {
        m_peakValueColor = kPanDefaultPeakValueColor;
        const QString pvHex = rawValue(QStringLiteral("DisplayPeakValueColor"));
        if (!pvHex.isEmpty()) {
            QColor c = QColor::fromString(pvHex);
            if (c.isValid()) { m_peakValueColor = c; }
        }
    }
    // If ShowPeakValueOverlay was persisted as on, restart the timer now.
    if (m_showPeakValueOverlay) {
        setShowPeakValueOverlay(false); // ensure clean start
        setShowPeakValueOverlay(true);
    }

    // Task 2.9: NF-aware grid settings.
    // From Thetis setup.cs:24202-24213 [v2.10.3.13] chkAdjustGridMinToNFRX1.
    // RX1 scope dropped; NereusSDR applies as global panadapter default.
    m_adjustGridMinToNF = readBool(QStringLiteral("DisplayAdjustGridMinToNoiseFloor"), false);
    m_nfOffsetGridFollow = readInt(QStringLiteral("DisplayNFOffsetGridFollow"), 0);
    m_nfOffsetGridFollow = qBound(-60, m_nfOffsetGridFollow, 60);
    m_maintainNFAdjustDelta = readBool(QStringLiteral("DisplayMaintainNFAdjustDelta"), false);
    if (gridFollowSaveHold().has_value()) {
        if (!m_gridFollowSaveHold.has_value()) {
            m_gridFollowSaveHold = m_adjustGridMinToNF;
        }
        m_adjustGridMinToNF = false;
    }
    updateGridFollowTimer();

    // 3D Stacked-Trace Spectrum Plan Task 14 (Task 24 added the seventh,
    // Display3DSpeed; Task 23 moved all seven's persistence onto the
    // model, already loaded above). 3D Floor is deliberately NOT here --
    // it is per band on PanadapterModel (see the class-header comment on
    // setDssFloorDepth()/dssFloorDepth() above); the live m_dssFloorDepth
    // mirror keeps whatever value the band-change push last set until the
    // next one arrives.
    {
        // Direct assignment, not setSpectrumRenderMode(mode): that setter's
        // ring-clear-on-leaving-3D (m_dss.clear()/m_dssRowsPushed=0),
        // markOverlayDirty()/update(), and spectrumRenderModeChanged signal
        // all assume a LIVE transition an observer might care about.
        // loadSettings() runs once at construction, before this widget has
        // painted a frame or wired any observer to that signal, so skipping
        // them here is inert today. It will stop being inert once Phase 3F
        // (multi-panadapter) can call loadSettings() again on an
        // already-live widget to re-home it onto a different pan's
        // persisted config -- migrating a 3D pan's widget onto a 2D pan's
        // settings would then leave a stale ring behind and never notify
        // whatever had been listening for the mode change. Route through
        // setSpectrumRenderMode() once that reuse path exists. Task 23:
        // the value now comes from the model (loaded, signal-blocked,
        // above), not a fresh readInt() -- the model's own
        // setSpectrumRenderMode() clamps to the identical Mode2D/Mode3D
        // range.
        m_spectrumRenderMode =
            static_cast<SpectrumRenderMode>(m_displaySettings->spectrumRenderMode());
    }
    // Task 23: were qBound(0, readInt(...), 100) / qBound(0, readInt(...), 10)
    // -- the model's own setters clamp each field to the identical range.
    m_dssGain          = m_displaySettings->dssGain();
    m_dssRowSpan       = m_displaySettings->dssRowSpan();
    m_dssAngle         = m_displaySettings->dssAngle();
    m_dssRowDivider    = m_displaySettings->dssRowDivider();
    m_threeDSliceDepth = m_displaySettings->threeDSliceDepth();

    recomputeExtendedMode();
    m_announcedEffectiveWaterfallLevels = effectiveWaterfallLevels();
}

void SpectrumWidget::saveSettings()
{
    auto& s = AppSettings::instance();

    // 3D Stacked-Trace Spectrum Plan Task 23: DisplaySettingsModel is now
    // the persister for its own fourteen fields (Colour Scheme,
    // Colour Gain, Black Level, Ref Level, Dyn Range, Fill Alpha, Fill
    // trace, Spectrum mode, 3D Gain, 3D Span, 3D Angle, 3D Speed, 3D
    // Slice Shadow, split fraction). The receive snapshot below preserves
    // the native keyed-save protection. syncDisplaySettingsFromWidget()
    // pushes this widget's current values into the model one more time
    // first (every write site already pushes on change, so this is
    // normally a no-op; not relied upon to be, since a caller could in
    // principle reach saveSettings() directly), then the model's own
    // save() writes its fourteen keys under this widget's panIndex(). 3D
    // Floor is excluded from both, exactly as before Task 23: it
    // persists per band on PanadapterModel (see the class-header comment
    // on setDssFloorDepth()/dssFloorDepth()).
    syncDisplaySettingsFromWidget();

    // Display pill plan Task 9: the receive range is not saved from here.
    // It is the band store's (DisplayGridMax_<band> / DisplayGridMin_<band>,
    // PanadapterModel), so no save, keyed or not, can put a transmit grid
    // or a noise-floor-followed range into it.
    m_displaySettings->save();

    // Display pill plan Task 1: this widget's own per-pan keys. Each goes
    // to this pan's own key (<base>_<pan>, pan 0 included) and only when
    // the pan already has that key or the value differs from what it would
    // inherit. The bare key is the Setup default; no pan writes it.
    visitPerPanSettings([this](const QString& base, const QString& value,
                               const QString& fallback) {
        PanDisplayKeys::writeSparse(base, m_panIndex, value, fallback);
    });

    s.setValue(QStringLiteral("BandPlanFontSize"),
               QString::number(m_bandPlanFontSize));

    // 3D Stacked-Trace Spectrum Plan Task 14 (Task 24 added the seventh,
    // Display3DSpeed): six of the seven 3D controls -- Spectrum render
    // mode, 3D Gain, 3D Span, 3D Angle, 3D Speed and 3D Slice Shadow --
    // are six of the model's fourteen, already written above by
    // m_displaySettings->save(). 3D Floor is the seventh and the
    // exception: it is deliberately excluded from both, persisting per
    // band on PanadapterModel instead (see the class-header comment on
    // setDssFloorDepth()/dssFloorDepth()), so no Display3DFloorDepth key
    // is written from here.
}

// The one list of the per-pan keys this widget persists itself: each key's
// base name, the value a save stores for it and the ship default
// loadSettings() falls back to, both formatted the way the key is stored.
// saveSettings() and perPanDisplayKeyBases() both walk it, so what a reset
// clears is exactly what a save can write. A per-pan key added to
// loadSettings() belongs here too.
void SpectrumWidget::visitSharedTransmitWaterfallSettings(const SpectrumWidget* source,
                                                         const SharedTxWfVisitor& visit)
{
    // Accepted display-pill-live.html:400-407 (CP, this computer).
    // 3M-5b: TX waterfall colormap settings.
    // From Thetis Display.cs:1911-1937 [v2.10.3.13+501e3f51] — TXWFAmpMin / TXWFAmpMax.
    const QString lowDefault = QString::number(kPanDefaultTxWfLowLevel);
    visit(QStringLiteral("DisplayTxWfLowLevel"), source ? QString::number(source->m_txWfLowLevel) : lowDefault,
          lowDefault, [](SpectrumWidget& pan, const QString& text) { pan.m_txWfLowLevel = text.toInt(); });
    const QString highDefault = QString::number(kPanDefaultTxWfHighLevel);
    visit(QStringLiteral("DisplayTxWfHighLevel"), source ? QString::number(source->m_txWfHighLevel) : highDefault,
          highDefault, [](SpectrumWidget& pan, const QString& text) { pan.m_txWfHighLevel = text.toInt(); });
    // From Thetis setup.cs:33314-33322 [v2.10.3.13+501e3f51] — comboColorPalette_tx.
    const QString paletteDefault = QString::number(static_cast<int>(WfColorScheme::Enhanced));
    visit(QStringLiteral("DisplayTxWfPalette"), source ? QString::number(static_cast<int>(source->m_txWfPalette)) : paletteDefault,
          paletteDefault, [](SpectrumWidget& pan, const QString& text) {
              pan.m_txWfPalette = static_cast<WfColorScheme>(qBound(0, text.toInt(), static_cast<int>(WfColorScheme::Count) - 1));
          });
    // From Thetis Display.cs:2516-2521 [v2.10.3.13+501e3f51] — waterfall_low_color_tx.
    const QString colorDefault = kPanDefaultTxWfLowColor.name(QColor::HexArgb).toUpper();
    visit(QStringLiteral("DisplayTxWfLowColor"), source ? source->m_txWfLowColor.name(QColor::HexArgb).toUpper() : colorDefault,
          colorDefault, [](SpectrumWidget& pan, const QString& text) {
              const QColor color = QColor::fromString(text);
              pan.m_txWfLowColor = color.isValid() ? color : kPanDefaultTxWfLowColor;
          });
}

void SpectrumWidget::loadSharedTransmitWaterfallSettings(bool retirePanKeys)
{
    auto& settings = AppSettings::instance();
    visitSharedTransmitWaterfallSettings(nullptr, [&](const QString& base, const QString&,
                                                     const QString& fallback, const SharedTxWfApply& apply) {
        const QString stored = settings.value(base).toString();
        apply(*this, stored.isEmpty() ? fallback : stored);
        if (!retirePanKeys) { return; }
        const QString prefix = base + QLatin1Char('_');
        const QStringList keys = settings.allKeys();
        for (const QString& key : keys) {
            if (!key.startsWith(prefix)) { continue; }
            bool isIndex = false;
            const int index = QStringView(key).mid(prefix.size()).toInt(&isIndex);
            if (isIndex && index >= 0 && key == PanDisplayKeys::panKey(base, index)) {
                PanDisplayKeys::writeDefault(base, stored.isEmpty() ? fallback : stored);
                break;
            }
        }
    });
}

void SpectrumWidget::setSharedTransmitWaterfallValue(const QString& base, const QString& value)
{
    if (PanDisplayKeys::valuesEqual(perPanDisplayValue(base), value)) { return; }
    SharedTxWfApply applyValue;
    visitSharedTransmitWaterfallSettings(nullptr, [&](const QString& key, const QString&,
                                                     const QString&, const SharedTxWfApply& apply) {
        if (key == base) { applyValue = apply; }
    });
    if (!applyValue) { return; }
    static quint64 revision = 0;
    const quint64 thisRevision = ++revision;
    const QPointer<SpectrumWidget> sourceGuard(this);
    scheduleSettingsSave();
    PanDisplayKeys::writeDefault(base, value);
    if (revision != thisRevision || !sourceGuard) { return; }
    std::vector<QPointer<SpectrumWidget>> pans;
    for (SpectrumWidget* pan : spectrumPeaksPans()) { pans.emplace_back(pan); }
    // Every recipient cache is current before legacy or generic listeners
    // can save a different pan, just as the shared TX scale/definition are.
    for (const QPointer<SpectrumWidget>& pan : pans) {
        if (pan) { applyValue(*pan, value); }
    }
    for (const QPointer<SpectrumWidget>& pan : pans) {
        if (revision != thisRevision) { return; }
        if (!pan) { continue; }
        pan->update();
        emit pan->txWfSettingsChanged();
        if (revision != thisRevision) { return; }
        if (!pan) { continue; }
        pan->announceDisplaySetting(base);
        if (revision != thisRevision) { return; }
        if (pan) { pan->announceEffectiveWaterfallLevels(); }
    }
}

void SpectrumWidget::visitSharedAppearanceSettings(const SharedAppearanceVisitor& visit)
{
    visit(QStringLiteral("DisplayGridColor"), &SpectrumWidget::m_gridColor, kPanDefaultGridColor);
    visit(QStringLiteral("DisplayGridFineColor"), &SpectrumWidget::m_gridFineColor, kPanDefaultGridFineColor);
    visit(QStringLiteral("DisplayHGridColor"), &SpectrumWidget::m_hGridColor, kPanDefaultHGridColor);
    visit(QStringLiteral("DisplayGridTextColor"), &SpectrumWidget::m_gridTextColor, kPanDefaultGridTextColor);
    // Plan 4 D9c-1: split zero-line color — write RX + TX keys.
    visit(QStringLiteral("DisplayRxZeroLineColor"), &SpectrumWidget::m_rxZeroLineColor, kPanDefaultRxZeroLineColor);
    visit(QStringLiteral("DisplayTxZeroLineColor"), &SpectrumWidget::m_txZeroLineColor, kPanDefaultTxZeroLineColor);
    visit(QStringLiteral("DisplayBandEdgeColor"), &SpectrumWidget::m_bandEdgeColor, kPanDefaultBandEdgeColor);
    // Plan 4 D9b (Cluster F): TX / RX filter overlay colors.
    visit(QStringLiteral("DisplayTxFilterColor"), &SpectrumWidget::m_txFilterColor, kPanDefaultTxFilterColor);
    visit(QStringLiteral("DisplayRxFilterColor"), &SpectrumWidget::m_rxFilterColor, kPanDefaultRxFilterColor);
}

void SpectrumWidget::loadSharedAppearanceSettings(bool retirePanKeys)
{
    auto& settings = AppSettings::instance();
    visitSharedAppearanceSettings([&](const QString& base, QColor SpectrumWidget::*member,
                                      const QColor& fallback) {
        const QColor stored = QColor::fromString(settings.value(base).toString());
        this->*member = stored.isValid() ? stored : fallback;
        if (!retirePanKeys) { return; }
        const QString prefix = base + QLatin1Char('_');
        const QStringList keys = settings.allKeys();
        for (const QString& key : keys) {
            if (!key.startsWith(prefix)) { continue; }
            bool isIndex = false;
            const int index = QStringView(key).mid(prefix.size()).toInt(&isIndex);
            if (isIndex && index >= 0 && key == PanDisplayKeys::panKey(base, index)) {
                PanDisplayKeys::writeDefault(base, panColorText(this->*member));
                break;
            }
        }
    });
}

void SpectrumWidget::setSharedAppearanceColor(const QString& base, const QColor& color,
                                             QColor SpectrumWidget::*member)
{
    if (!color.isValid() || this->*member == color) { return; }
    static quint64 revision = 0;
    const quint64 thisRevision = ++revision;
    const QPointer<SpectrumWidget> sourceGuard(this);
    scheduleSettingsSave();
    PanDisplayKeys::writeDefault(base, panColorText(color));
    if (revision != thisRevision || !sourceGuard) { return; }
    std::vector<QPointer<SpectrumWidget>> pans;
    for (SpectrumWidget* pan : spectrumPeaksPans()) { pans.emplace_back(pan); }
    // Update all caches before listeners can save another pan's picture.
    for (const QPointer<SpectrumWidget>& pan : pans) {
        if (pan) { pan.data()->*member = color; }
    }
    for (const QPointer<SpectrumWidget>& pan : pans) {
        if (revision != thisRevision) { return; }
        if (!pan) { continue; }
        pan->markOverlayDirty();
        pan->update();
        pan->announceDisplaySetting(base);
    }
}

void SpectrumWidget::visitPerPanSettings(const PerPanSettingVisitor& visit) const
{
    visitPerPanSettings(this, visit);
}

void SpectrumWidget::visitPerPanSettings(const SpectrumWidget* source,
                                        const PerPanSettingVisitor& visit)
{
    // A closed pan needs only the fallback. Value closures are evaluated
    // exclusively for a live source, so this same inventory serves pure
    // default queries without constructing a widget or touching its state.
    auto writeText = [&](const QString& key, const auto& value, const QString& def) {
        visit(key, source ? value() : def, def);
    };
    auto writeFloat = [&](const QString& key, const auto& value, float def) {
        writeText(key, [&] { return panFloatText(value()); }, panFloatText(def));
    };
    auto writeInt = [&](const QString& key, const auto& value, int def) {
        writeText(key, [&] { return QString::number(value()); }, QString::number(def));
    };
    auto writeBool = [&](const QString& key, const auto& value, bool def) {
        writeText(key, [&] { return panBoolText(value()); }, panBoolText(def));
    };
    auto writeDouble = [&](const QString& key, const auto& value, double def) {
        writeText(key, [&] { return QString::number(value(), 'g', 15); },
                  QString::number(def, 'g', 15));
    };

    // The RECEIVE span, for the same reason as the grid above. While keyed
    // m_bandwidthHz is the TRANSMIT span, so a save landing mid-transmission
    // wrote the transmit zoom into the receive key and the next launch came
    // up with the receive pan at a transmit width. The 500 ms debounce makes
    // that easy to hit: any dBm-strip release or setting change while keyed
    // is enough. Found by Codex on PR #317, alongside the grid half of it
    // that this branch had already fixed and this line had been left out of.
    // ("The grid above" is the receive snapshot saveSettings() hands the
    // model before it walks this list.)
    // Phase 3G-12
    writeFloat(QStringLiteral("DisplayBandwidth"), [&] {
        return static_cast<float>(source->m_txSpanLoaded ? source->m_rxViewBandwidthHz
                                                        : source->m_bandwidthHz);
    }, kPanDefaultBandwidthHz);
    writeFloat(QStringLiteral("DisplayWfHighLevel"), [&] { return source->m_wfHighThreshold; }, kPanDefaultWfHighLevel);
    writeFloat(QStringLiteral("DisplayWfLowLevel"), [&] { return source->m_wfLowThreshold; }, kPanDefaultWfLowLevel);
    writeBool(QStringLiteral("DisplayCtunEnabled"), [&] { return source->m_ctunPreference; }, kPanDefaultCtunEnabled);

    // Phase 3G-8 commit 3: spectrum renderer state.
    // DisplayAverageMode + DisplayAverageAlpha are retired keys (v0.3.0
    // and schema-v4 migrations remove them). Canonical save is the Detector +
    // Averaging split keys + the per-side averaging time constants below.
    writeInt(QStringLiteral("DisplaySpectrumAverageTimeMs"), [&] { return source->m_spectrumAverageTimeMs; },
             kPanDefaultSpectrumAverageMs);
    writeInt(QStringLiteral("DisplayWaterfallAverageTimeMs"), [&] { return source->m_waterfallAverageTimeMs; },
             kPanDefaultWaterfallAverageMs);

    // Task 2.1: Detector + Averaging split keys.
    writeInt(QStringLiteral("DisplaySpectrumDetector"), [&] { return static_cast<int>(source->m_spectrumDetector); },
             static_cast<int>(SpectrumDetector::Peak));
    writeInt(QStringLiteral("DisplaySpectrumAveraging"), [&] { return static_cast<int>(source->m_spectrumAveraging); },
             static_cast<int>(SpectrumAveraging::LogRecursive));
    writeInt(QStringLiteral("DisplayWaterfallDetector"), [&] { return static_cast<int>(source->m_waterfallDetector); },
             static_cast<int>(SpectrumDetector::Peak));
    writeInt(QStringLiteral("DisplayWaterfallAveraging"), [&] { return static_cast<int>(source->m_waterfallAveraging); },
             static_cast<int>(SpectrumAveraging::None));
    writeInt(QStringLiteral("DisplayPeakHoldResetMs"), [&] { return source->m_peakHoldDelayMs; }, // renamed from retired DisplayPeakHoldDelayMs
             kPanDefaultPeakHoldResetMs);
    writeFloat(QStringLiteral("DisplayLineWidth"), [&] { return source->m_lineWidth; }, kPanDefaultLineWidth);
    writeFloat(QStringLiteral("DisplayCalOffset"), [&] { return source->m_dbmCalOffset; }, kPanDefaultCalOffset);
    writeBool(QStringLiteral("DisplayPeakHoldEnabled"), [&] { return source->m_peakHoldEnabled; },
              kPanDefaultPeakHoldEnabled);
    writeBool(QStringLiteral("DisplayGradientEnabled"), [&] { return source->m_gradientEnabled; },
              kPanDefaultGradientEnabled);
    // From Thetis specHPSDR.cs:325 [v2.10.3.13] NormOneHzPan.
    writeBool(QStringLiteral("DisplayDispNormalize"), [&] { return source->m_dispNormalize; }, false);

    // Task 2.3: spectrum text overlay keys.
    // (DisplayShowMHzOnCursor save retired — cursor format is always MHz now.)
    writeBool(QStringLiteral("DisplayShowBinWidth"), [&] { return source->m_showBinWidth; }, false);
    // From Thetis display.cs:2304 [v2.10.3.13] m_bShowNoiseFloorDBM.
    writeBool(QStringLiteral("DisplayShowNoiseFloor"), [&] { return source->m_showNoiseFloor; }, false);
    writeInt(QStringLiteral("DisplayShowNoiseFloorPosition"), [&] { return static_cast<int>(source->m_noiseFloorPosition); }, 2);
    // HexArgb format ("#AARRGGBB") matches the rest of SpectrumWidget's
    // colour persistence (m_bandEdgeColor, m_gridColor, etc.) so the file
    // stays internally consistent.
    writeText(QStringLiteral("DisplayNoiseFloorColor"), [&] { return panColorText(source->m_noiseFloorColor); },
          panColorText(kPanDefaultNoiseFloorColor));
    writeText(QStringLiteral("DisplayNoiseFloorTextColor"), [&] { return panColorText(source->m_noiseFloorTextColor); },
          panColorText(kPanDefaultNoiseFloorTextColor));
    writeText(QStringLiteral("DisplayNoiseFloorFastColor"), [&] { return panColorText(source->m_noiseFloorFastColor); },
          panColorText(kPanDefaultNoiseFloorFastColor));
    writeFloat(QStringLiteral("DisplayNoiseFloorLineWidth"), [&] { return source->m_noiseFloorLineWidth; }, 1.0f);
    writeFloat(QStringLiteral("DisplayNoiseFloorShiftDb"), [&] { return source->m_nfShiftDbm; }, 0.0f);
    // From Thetis console.cs:20073 [v2.10.3.13] peak_text_delay=500.
    // Upstream tags preserved: //MW0LGE (from cited console.cs:20070) [v2.10.3.15]
    writeBool(QStringLiteral("DisplayShowPeakValueOverlay"), [&] { return source->m_showPeakValueOverlay; }, false);
    writeInt(QStringLiteral("DisplayPeakValuePosition"), [&] { return static_cast<int>(source->m_peakValuePosition); }, 1);
    writeInt(QStringLiteral("DisplayPeakTextDelayMs"), [&] { return source->m_peakTextDelayMs; }, 500);
    // From Thetis console.cs:20278 [v2.10.3.13] Color.DodgerBlue.
    writeText(QStringLiteral("DisplayPeakValueColor"), [&] { return panColorText(source->m_peakValueColor); },
          panColorText(kPanDefaultPeakValueColor));

    // Task 2.9: NF-aware grid settings.
    // From Thetis setup.cs:24202-24213 [v2.10.3.13] chkAdjustGridMinToNFRX1.
    // RX1 scope dropped; NereusSDR applies as global panadapter default.
    // The rebuild retains that master with separate per-pan overrides.
    // Level Cal: the user's value while the level calibration holds the
    // follow off (setGridFollowSaveHold).
    const bool followToSave = source
        ? source->m_gridFollowSaveHold.value_or(source->m_adjustGridMinToNF) : false;
    writeBool(QStringLiteral("DisplayAdjustGridMinToNoiseFloor"), [&] { return followToSave; }, false);
    writeInt(QStringLiteral("DisplayNFOffsetGridFollow"), [&] { return source->m_nfOffsetGridFollow; }, 0);
    writeBool(QStringLiteral("DisplayMaintainNFAdjustDelta"), [&] { return source->m_maintainNFAdjustDelta; }, false);

    // Phase 3G-8 commit 4: waterfall renderer state.
    writeBool(QStringLiteral("DisplayWfAgc"), [&] { return source->m_wfAgcEnabled; }, kPanDefaultWfAgc);
    writeBool(QStringLiteral("ClarityEnabled"), [&] { return source->m_clarityEnabled; }, kPanDefaultClarityEnabled);
    // Task 2.8: NF-AGC + Stop-on-TX (DisplayWfReverseScroll intentionally not
    // written; W5 removed — key migration in Task 5.1).
    writeBool(QStringLiteral("WaterfallNFAGCEnabled"), [&] { return source->m_wfNfAgcEnabled; }, kPanDefaultWfNfAgc);
    // Display pill plan Task 17: a number of dB to 0.1 ("-3.5"); a whole
    // offset is written as it always was ("-3").
    writeFloat(QStringLiteral("WaterfallAGCOffsetDb"), [&] { return static_cast<float>(source->m_wfNfAgcOffsetTenthsDb)
                   / static_cast<float>(kWfNfAgcOffsetTenthsPerDb); },
               static_cast<float>(kPanDefaultWfNfAgcOffsetDb));
    writeBool(QStringLiteral("WaterfallStopOnTx"), [&] { return source->m_wfStopOnTx; }, kPanDefaultWfStopOnTx);
    // Display pill plan Task 4: NB Blank. The on/off key name is from
    // AetherSDR src/gui/SpectrumWidget.cpp:4676 [@1e0718ad]; the threshold
    // key is NereusSDR's (dB, follow-up wave F1).
    writeBool(QStringLiteral("WaterfallBlankingEnabled"), [&] { return source->m_wfBlankerEnabled; },
              kPanDefaultWfBlankingEnabled);
    writeInt(QStringLiteral("WaterfallBlankingThresholdDb"), [&] { return source->m_wfBlankerThresholdDb; },
             kPanDefaultWfBlankingThresholdDb);
    writeInt(QStringLiteral("DisplayWfOpacity"), [&] { return source->m_wfOpacity; }, kPanDefaultWfOpacity);
    writeInt(QStringLiteral("DisplayWfUpdatePeriodMs"), [&] { return source->m_wfUpdatePeriodMs; },
             kPanDefaultWfUpdatePeriodMs);

    // Accepted HTML:400-407: TX waterfall levels and colors are this
    // computer's settings, outside the per-pan picture inventory.
    // Custom gradient (3M-5c placeholder).
    // RX and TX Custom definitions are shared computer choices, outside
    // the per-pan palette/levels inventory.

    writeText(QStringLiteral("DisplayWaterfallHistoryMs"), [&] { return QString::number(source->m_waterfallHistoryMs); },
          QString::number(static_cast<qint64>(kDefaultWaterfallHistoryMs)));
    writeBool(QStringLiteral("DisplayWfUseSpectrumMinMax"), [&] { return source->m_wfUseSpectrumMinMax; },
              kPanDefaultWfUseSpectrumMinMax);
    writeInt(QStringLiteral("DisplayWfAverageMode"), [&] { return static_cast<int>(source->m_wfAverageMode); },
             static_cast<int>(AverageMode::None));
    writeInt(QStringLiteral("DisplayWfTimestampPos"), [&] { return static_cast<int>(source->m_wfTimestampPos); },
             static_cast<int>(TimestampPosition::None));
    writeInt(QStringLiteral("DisplayWfTimestampMode"), [&] { return static_cast<int>(source->m_wfTimestampMode); },
             static_cast<int>(TimestampMode::UTC));
    writeBool(QStringLiteral("DisplayShowRxFilterOnWaterfall"), [&] { return source->m_showRxFilterOnWaterfall; },
              kPanDefaultShowRxFilterOnWf);
    writeBool(QStringLiteral("DisplayShowTxFilterOnRxWaterfall"), [&] { return source->m_showTxFilterOnRxWaterfall; },
              kPanDefaultShowTxFilterOnRxWf);
    // Plan 4 D9 (Cluster E): persist DrawTXFilter flag.
    writeBool(QStringLiteral("DisplayDrawTxFilter"), [&] { return source->m_txFilterVisible; },
              kPanDefaultDrawTxFilter);
    writeBool(QStringLiteral("DisplayShowRxZeroLine"), [&] { return source->m_showRxZeroLineOnWaterfall; },
              kPanDefaultShowRxZeroLine);
    writeBool(QStringLiteral("DisplayShowTxZeroLine"), [&] { return source->m_showTxZeroLineOnWaterfall; },
              kPanDefaultShowTxZeroLine);

    // Phase 3G-8 commit 5: grid / scales state.
    writeBool(QStringLiteral("DisplayGridEnabled"), [&] { return source->m_gridEnabled; }, kPanDefaultGridEnabled);
    writeBool(QStringLiteral("DisplayShowZeroLine"), [&] { return source->m_showZeroLine; }, kPanDefaultShowZeroLine);
    writeBool(QStringLiteral("DisplayShowFps"), [&] { return source->m_showFps; }, kPanDefaultShowFps);
    writeBool(QStringLiteral("DisplayShowCursorFreq"), [&] { return source->m_showCursorFreq; },
              kPanDefaultShowCursorFreq);
    writeBool(QStringLiteral("DisplayDbmScaleVisible"), [&] { return source->m_dbmScaleVisible; },
              kPanDefaultDbmScaleVisible);
    // Transmit grid persists independently of receive. While transmitting the
    // LIVE pair is the transmit one, so read the store that is not currently
    // live rather than the member directly.
    //
    // Per pan, matching the load side. A bare key here made every pan a
    // writer of one shared value, so the last pan to save won and the
    // transmitting pan's drag was the thing most likely to be overwritten.
    // The approved one-computer TX pair now lives outside this inventory;
    // only a deliberate TX scale change writes its shared keys.
    writeText(QStringLiteral("DisplayTxViewBandwidth"), [&] { return QString::number(source->m_txSpanLoaded ? source->m_bandwidthHz : source->m_txViewBandwidthHz); },
          QString::number(kPanDefaultTxViewBandwidthHz));
    writeInt(QStringLiteral("DisplayFreqLabelAlign"), [&] { return static_cast<int>(source->m_freqLabelAlign); },
             static_cast<int>(FreqLabelAlign::Center));
    // Display pill plan Task 4. DisplayFreqGridSpacing is AetherSDR's key
    // name (src/gui/SpectrumWidget.cpp:3033 [@1e0718ad]) holding Hz here;
    // the text size is in pixels, so it is not AetherSDR's
    // DisplayFreqScaleFontPt.
    writeInt(QStringLiteral("DisplayFreqGridSpacing"), [&] { return source->m_freqGridSpacingHz; },
             kPanDefaultFreqGridSpacingHz);
    writeInt(QStringLiteral("DisplayFreqScaleFontPx"), [&] { return source->m_freqScaleFontPx; },
             kPanDefaultFreqScaleFontPx);

    auto writeColor = [&](const QString& key, const auto& value, const QColor& def) {
        writeText(key, [&] { return panColorText(value()); }, panColorText(def));
    };
    writeColor(QStringLiteral("DisplayFillColor"), [&] { return source->m_fillColor; }, kPanDefaultFillColor);
    // Display pill plan Task 5. An unchosen trace colour is stored as
    // nothing, so the trace keeps following the fill colour.
    writeText(QStringLiteral("DisplayTraceColor"), [&] { return source->m_traceColor.isValid() ? panColorText(source->m_traceColor) : QString(); }, QString());
    writeBool(QStringLiteral("DisplayBackgroundEnabled"), [&] { return source->m_bgEnabled; },
              kPanDefaultBackgroundEnabled);
    writeText(QStringLiteral("DisplayBackgroundImage"), [&] { return source->m_bgImagePath; }, QString());
    writeInt(QStringLiteral("DisplayBackgroundOpacity"), [&] { return source->m_bgOpacity; },
             kPanDefaultBackgroundOpacity);
    writeColor(QStringLiteral("DisplayBackgroundColor"), [&] { return source->m_bgFillColor; },
               kPanDefaultBackgroundColor);
    // The nine Appearance colors are shared, outside per-pan save/reset.
    // Plan 4 D9c-4: TNF + SubRX scaffolding colors.
    writeColor(QStringLiteral("DisplayTnfFilterColor"), [&] { return source->m_tnfFilterColor; },
               kPanDefaultTnfFilterColor);
    writeColor(QStringLiteral("DisplaySubRxFilterColor"), [&] { return source->m_subRxFilterColor; },
               kPanDefaultSubRxFilterColor);

    // Existing Spectrum Peaks defaults and RGBA format. These keys keep
    // their ColorSwatchButton format; other picture colors remain HexArgb.
    writeBool(QStringLiteral("DisplayActivePeakHoldEnabled"), [&] {
        return source->m_activePeakHold.enabled();
    }, false);
    writeInt(QStringLiteral("DisplayActivePeakHoldDurationMs"), [&] {
        return source->m_activePeakHold.durationMs();
    }, kPanDefaultActivePeakHoldDurationMs);
    writeDouble(QStringLiteral("DisplayActivePeakHoldDropDbPerSec"), [&] {
        return source->m_activePeakHold.dropDbPerSec();
    }, kPanDefaultActivePeakHoldDropDbPerSec);
    writeBool(QStringLiteral("DisplayActivePeakHoldFill"), [&] { return source->m_activePeakHold.fill(); }, false);
    writeBool(QStringLiteral("DisplayActivePeakHoldOnTx"), [&] { return source->m_activePeakHold.onTx(); }, false);
    writeText(QStringLiteral("DisplayActivePeakHoldColor"), [&] {
        return ColorSwatchButton::colorToHex(source->m_activePeakHoldColor);
    }, ColorSwatchButton::colorToHex(kPanDefaultActivePeakHoldColor));
    // Peak Blobs — NereusSDR ships disabled by default (deviation from
    // Thetis Display.cs:4395 [v2.10.3.13] m_bPeakBlobMaximums = true).
    writeBool(QStringLiteral("DisplayPeakBlobsEnabled"), [&] { return source->m_peakBlobs.enabled(); }, false);
    writeInt(QStringLiteral("DisplayPeakBlobsCount"), [&] {
        return source->m_peakBlobs.count();
    }, kPanDefaultPeakBlobsCount);
    writeBool(QStringLiteral("DisplayPeakBlobsInsideFilterOnly"), [&] { return source->m_peakBlobs.insideOnly(); }, false);
    writeBool(QStringLiteral("DisplayPeakBlobsHoldEnabled"), [&] { return source->m_peakBlobs.holdEnabled(); }, false);
    writeInt(QStringLiteral("DisplayPeakBlobsHoldMs"), [&] {
        return source->m_peakBlobs.holdMs();
    }, kPanDefaultPeakBlobsHoldMs);
    writeBool(QStringLiteral("DisplayPeakBlobsHoldDrop"), [&] { return source->m_peakBlobs.holdDrop(); }, false);
    writeDouble(QStringLiteral("DisplayPeakBlobsFallDbPerSec"), [&] {
        return source->m_peakBlobs.fallDbPerSec();
    }, kPanDefaultPeakBlobsFallDbPerSec);
    writeText(QStringLiteral("DisplayPeakBlobColor"), [&] {
        return ColorSwatchButton::colorToHex(source->m_peakBlobColor);
    }, ColorSwatchButton::colorToHex(kPanDefaultPeakBlobColor));
    writeText(QStringLiteral("DisplayPeakBlobTextColor"), [&] {
        return ColorSwatchButton::colorToHex(source->m_peakBlobTextColor);
    }, ColorSwatchButton::colorToHex(kPanDefaultPeakBlobTextColor));
    // From Thetis setup.cs:7920-7923 [v2.10.3.15]: SpectrumGridStep.
    writeInt(QStringLiteral("DisplayGridStep"), [&] { return source->m_dbGridStep; }, kDefaultDbGridStep);
}

QStringList SpectrumWidget::perPanDisplayKeyBases() const
{
    QStringList bases = m_displaySettings->perPanKeyBases();
    visitPerPanSettings([&bases](const QString& base, const QString&, const QString&) {
        bases.append(base);
    });
    return bases;
}

QString SpectrumWidget::perPanShipDefault(const QString& wanted) const
{
    return perPanShipDefaultForClosedPan(wanted);
}

QString SpectrumWidget::perPanShipDefaultForClosedPan(const QString& wanted)
{
    QString found = DisplaySettingsModel::perPanShipDefaultForClosedPan(wanted);
    visitPerPanSettings(nullptr, [&found, &wanted](const QString& base, const QString&,
                                                  const QString& fallback) {
        if (base == wanted) { found = fallback; }
    });
    visitSharedAppearanceSettings([&](const QString& base, QColor SpectrumWidget::*,
                                      const QColor& fallback) {
        if (base == wanted) { found = panColorText(fallback); }
    });
    visitSharedTransmitWaterfallSettings(nullptr, [&](const QString& base, const QString&,
                                                     const QString& fallback, const SharedTxWfApply&) {
        if (base == wanted) { found = fallback; }
    });
    return found;
}

QString SpectrumWidget::perPanDisplayValue(const QString& wanted) const
{
    QString found = m_displaySettings->perPanValue(wanted);
    visitPerPanSettings([&found, &wanted](const QString& base, const QString& value,
                                         const QString&) {
        if (base == wanted) { found = value; }
    });
    visitSharedAppearanceSettings([&](const QString& base, QColor SpectrumWidget::*member,
                                      const QColor&) {
        if (base == wanted) { found = panColorText(this->*member); }
    });
    visitSharedTransmitWaterfallSettings(this, [&](const QString& base, const QString& value,
                                                  const QString&, const SharedTxWfApply&) {
        if (base == wanted) { found = value; }
    });
    return found;
}

// What "Reset this pan" clears: the pan's appearance. The pan's view is
// not appearance and stays where the operator put it: the zoom
// (DisplayBandwidth), the transmit view span (DisplayTxViewBandwidth) and
// the CTUN preference (DisplayCtunEnabled). Spec R-DSP-09, "that pan's own
// appearance keys".
QStringList SpectrumWidget::resettablePanDisplayKeyBases() const
{
    QStringList bases = perPanDisplayKeyBases();
    for (const QString& view : { QStringLiteral("DisplayBandwidth"),
                                 QStringLiteral("DisplayTxViewBandwidth"),
                                 QStringLiteral("DisplayCtunEnabled") }) {
        bases.removeAll(view);
    }
    return bases;
}

// One of this widget's own per-pan keys, written at once by a setter that
// does not wait for the coalesced save. Sparse like every other write. The
// fallback comes from the same list a save uses, so the two cannot differ.
void SpectrumWidget::writePerPanSettingNow(const QString& wanted)
{
    visitPerPanSettings([this, &wanted](const QString& base, const QString& value,
                                        const QString& fallback) {
        if (base == wanted) {
            PanDisplayKeys::writeSparse(base, m_panIndex, value, fallback);
        }
    });
}

// What saveSettings() would store for one per-pan key, stored now, while a
// coalesced save is waiting. The model holds fourteen of the per-pan keys
// and saves them together (all sparse, so a key the pan inherits stays
// unwritten); the rest are this widget's own.
void SpectrumWidget::storePendingPerPanSetting(const QString& base)
{
    if (!m_settingsSaveScheduled) {
        return;
    }
    if (m_displaySettings->perPanKeyBases().contains(base)) {
        syncDisplaySettingsFromWidget();
        m_displaySettings->save();
        return;
    }
    writePerPanSettingNow(base);
}

void SpectrumWidget::scheduleSettingsSave()
{
    if (m_settingsSaveScheduled) {
        return;
    }
    m_settingsSaveScheduled = true;
    // A single-shot timer cannot be recalled, so a cancelled save is one
    // whose generation has moved on by the time it fires.
    const quint64 generation = m_settingsSaveGeneration;
    QTimer::singleShot(500, this, [this, generation]() {
        if (generation != m_settingsSaveGeneration) {
            return;
        }
        m_settingsSaveScheduled = false;
        saveSettings();
        AppSettings::instance().save();
    });
}

void SpectrumWidget::cancelScheduledSettingsSave()
{
    ++m_settingsSaveGeneration;
    m_settingsSaveScheduled = false;
}

// Display pill plan Task 1. Drops every appearance override this pan holds
// (resettablePanDisplayKeyBases()), then puts the LIVE widget back on what
// it now inherits. The pan's zoom, transmit view span and CTUN preference
// are its view, not its look: their keys and live values are left alone.
//
// loadSettings() was written to run once, before the first frame: it
// assigns members directly and leaves timers, caches and averaging state
// to be built later by whoever starts them. On a widget that is already
// drawing those exist, so each value whose setter does more than store it
// is handled here the way that setter would: either by handing the loaded
// value to the setter itself (after putting the old value back, so the
// setter sees a change), or by doing the setter's rebuild directly.
void SpectrumWidget::resetPanDisplayOverrides()
{
    resetPanDisplayOverridesImpl(resettablePanDisplayKeyBases());
}

void SpectrumWidget::resetPanDisplayOverridesForKeys(const QStringList& requested)
{
    const QStringList resettable = resettablePanDisplayKeyBases();
    QStringList bases;
    for (const QString& base : requested) {
        if (resettable.contains(base) && !bases.contains(base)) { bases.append(base); }
    }
    if (bases.isEmpty()) { return; }
    // A page reset must retain edits awaiting the coalesced save on every
    // other page. Persist before dropping only the selected overrides.
    if (m_settingsSaveScheduled) { saveSettings(); }
    resetPanDisplayOverridesImpl(bases);
}

void SpectrumWidget::resetPanDisplayOverridesImpl(const QStringList& bases)
{
    // Task 2: the reload announces itself once, with panDisplayReset() at
    // the end, not once per setter it happens to go through. Released
    // before that signal so a listener that sets something from it is heard.
    std::optional<DisplayAnnounceHold> announceHold;
    announceHold.emplace();

    // A save already waiting would write the values being discarded. With
    // sparse writes it would only recreate a key for a value that still
    // differs after the reload, but it has no business running at all.
    cancelScheduledSettingsSave();

    PanDisplayKeys::clearPan(m_panIndex, bases);

    // The view. loadSettings() below re-reads these from their keys, which
    // may be behind the live values (the save that was waiting is the one
    // just cancelled), so they are put back after it.
    const double oldBandwidthHz       = m_bandwidthHz;
    const double oldRxViewBandwidthHz = m_rxViewBandwidthHz;
    const double oldTxViewBandwidthHz = m_txViewBandwidthHz;
    const bool   oldCtunEnabled       = m_ctunEnabled;
    const bool   oldCtunPreference    = m_ctunPreference;
    const SpectrumRenderMode oldRenderMode = m_spectrumRenderMode;
    const TimestampPosition  oldTimestampPos = m_wfTimestampPos;
    const bool   oldWfAgc         = m_wfAgcEnabled;
    const int    oldWfPeriodMs    = m_wfUpdatePeriodMs;
    const qint64 oldHistoryMs     = m_waterfallHistoryMs;
    const bool   oldShowFps       = m_showFps;

    // loadSettings() keeps whatever these members hold when a key is absent
    // (its default for them is the member itself), which on a fresh widget
    // is the ship default and on this one is the override just cleared.
    // The shared TX scale is reloaded, never reset by a pan picture reset.
    m_fillColor         = kPanDefaultFillColor;
    m_gridColor         = kPanDefaultGridColor;
    m_gridFineColor     = kPanDefaultGridFineColor;
    m_hGridColor        = kPanDefaultHGridColor;
    m_gridTextColor     = kPanDefaultGridTextColor;
    m_rxZeroLineColor   = kPanDefaultRxZeroLineColor;
    m_txZeroLineColor   = kPanDefaultTxZeroLineColor;
    m_bandEdgeColor     = kPanDefaultBandEdgeColor;
    m_txFilterColor     = kPanDefaultTxFilterColor;
    m_rxFilterColor     = kPanDefaultRxFilterColor;
    m_tnfFilterColor    = kPanDefaultTnfFilterColor;
    m_subRxFilterColor  = kPanDefaultSubRxFilterColor;

    // Reloads the DisplaySettingsModel too (signals blocked, as at start).
    loadSettings();

    // The grid. loadSettings() put the RECEIVE grid in the live pair and in
    // the receive store, as it does at start when the widget is in receive.
    // While keyed the live pair is the transmit grid.
    if (m_moxOverlay) {
        m_refLevel     = m_txRefLevel;
        m_dynamicRange = m_txDynamicRange;
    }

    // The view stays as the operator left it, live and stored.
    m_bandwidthHz       = oldBandwidthHz;
    m_rxViewBandwidthHz = oldRxViewBandwidthHz;
    m_txViewBandwidthHz = oldTxViewBandwidthHz;
    m_ctunEnabled       = oldCtunEnabled;
    m_ctunPreference    = oldCtunPreference;

    // 2D / 3D: setSpectrumRenderMode() drops the 3D ring on the way out.
    {
        const SpectrumRenderMode loadedMode = m_spectrumRenderMode;
        m_spectrumRenderMode = oldRenderMode;
        setSpectrumRenderMode(static_cast<int>(loadedMode));
    }
    m_dss.invalidate();   // 3D gain and angle are baked into the mesh

    // Waterfall timestamp: its setter owns the one-second overlay ticker.
    {
        const TimestampPosition loadedPos = m_wfTimestampPos;
        m_wfTimestampPos = oldTimestampPos;
        setWfTimestampPosition(loadedPos);
    }

    // Peak hold: loadSettings() only ever turns it on.
    if (PanDisplayKeys::read(QStringLiteral("DisplayPeakHoldEnabled"), m_panIndex,
                             panBoolText(kPanDefaultPeakHoldEnabled)).toString()
            != QStringLiteral("True")) {
        setPeakHoldEnabled(false);
    }
    if (m_peakHoldDecayTimer && m_peakHoldDecayTimer->isActive()) {
        m_peakHoldDecayTimer->start(m_peakHoldDelayMs);
    }

    // Averaging and detector: a new mode must not inherit the old one's
    // running state (as setSpectrumAveraging() / setWaterfallAveraging() /
    // setWfAverageMode() do).
    requestSpectrumAveragingClear();
    requestWaterfallAveragingClear();

    // Waterfall AGC (as setWfAgcEnabled() does on a change).
    if (m_wfAgcEnabled != oldWfAgc) {
        m_wfLevels.resetAgc();
        m_coreWfLevels.reset();
        m_wfExtrasDiagnostics.reset();
    }

    // Waterfall rate and scrollback depth (as setWfUpdatePeriodMs() and
    // setWaterfallHistoryMs() do).
    if (m_wfUpdatePeriodMs != oldWfPeriodMs && m_waterfallTicker) {
        applyWaterfallTickerPeriod();
    }
    if ((m_wfUpdatePeriodMs != oldWfPeriodMs || m_waterfallHistoryMs != oldHistoryMs)
        && m_historyResizeTimer) {
        m_historyResizeTimer->start();
    }

    if (m_showFps != oldShowFps) {
        m_fpsFrameCount = 0;
        m_fpsLastUpdateMs = 0;
        m_fpsDisplayValue = 0.0f;
    }

    // The model follows the live pair (the transmit grid while keyed).
    syncDisplaySettingsFromWidget();

    markOverlayDirty();
    update();

    // The setters above scheduled a save. No appearance value differs from
    // what the pan inherits now, so it would write none; drop it rather
    // than rely on that. The view is stored here instead, so a zoom or CTUN
    // change that was still waiting for the cancelled save is not lost.
    cancelScheduledSettingsSave();
    writePerPanSettingNow(QStringLiteral("DisplayBandwidth"));
    writePerPanSettingNow(QStringLiteral("DisplayTxViewBandwidth"));
    writePerPanSettingNow(QStringLiteral("DisplayCtunEnabled"));

    announceHold.reset();
    emit txWfSettingsChanged();
    emit panDisplayReset();
}

void SpectrumWidget::updateSpectrumFromTxPixels(int receiverId,
                                                const QVector<float>& binsDbm)
{
    Q_UNUSED(receiverId);
    invalidateImdMeasurement(); // Digital TX siphon is before IQ correction and PA.
    if (binsDbm.isEmpty()) { return; }

    const int displayWidth = qMax(width() - effectiveStripW(), 800);

    // Same window slice the trace path uses, so the transmit trace and the
    // transmit waterfall agree about the X axis.
    auto [firstBin, lastBin] = visibleBinRange(binsDbm.size());
    QVector<float> projected;
    const QVector<float>* sourcePixels = &binsDbm;
    if (showsTransmitView() && m_txSampleRateHz > 0.0 && m_txCenterHz != 0.0
        && (m_centerHz - m_bandwidthHz / 2.0 < m_txCenterHz - m_txSampleRateHz / 2.0
            || m_centerHz + m_bandwidthHz / 2.0 > m_txCenterHz + m_txSampleRateHz / 2.0)) {
        // A shared analyzer can cover less than this window. Clamping its
        // input range and stretching it across the window changes RF
        // coordinates; retain uncovered space with the capture's own floor.
        projected = reprojectedToView(binsDbm, m_txCenterHz, m_txSampleRateHz);
        sourcePixels = &projected;
        firstBin = 0;
        lastBin = projected.size() - 1;
    }
    const int sliceCount = lastBin - firstBin + 1;
    if (sliceCount <= 0) { return; }

    if (m_renderedPixels.size() != displayWidth) {
        m_renderedPixels.resize(displayWidth);
    }

    // Straight resample, deliberately NOT a detector. WDSP already reduced
    // bins to pixels using the TX Display detector and averaging; running a
    // second detector here is the defect this method exists to remove. With
    // the analyzer clipped to the display window, n_pix and displayWidth are
    // within a few percent of each other, so this is close to 1:1 and there
    // is nothing left to decimate.
    const double step = static_cast<double>(sliceCount)
                      / static_cast<double>(displayWidth);
    for (int x = 0; x < displayWidth; ++x) {
        const double src = static_cast<double>(firstBin) + step * x;
        const int    i0  = static_cast<int>(src);
        const int    i1  = qMin(i0 + 1, lastBin);
        const double f   = src - static_cast<double>(i0);
        const float  a   = (*sourcePixels)[qBound(firstBin, i0, lastBin)];
        const float  b   = (*sourcePixels)[qBound(firstBin, i1, lastBin)];
        m_renderedPixels[x] = static_cast<float>(a + (b - a) * f);
    }

    m_hasNewSpectrum = true;
    emit spectrumFrameRendered();
    update();
}

void SpectrumWidget::invalidateRemoteSpectrumFrame()
{
    invalidateImdMeasurement();
    m_hasImdRemoteFrame = false;
    traceRxHistoryEvent(RxHistoryEvent::FrameRenewal);
    if (!m_remoteSpectrum) {
        // A remote pan's frames carry the Core's calibration, so the grid
        // and dBm scale drop this pan's own (displayCalOffsetDb).
        markOverlayDirty();
    }
    m_remoteSpectrum = true;
    // Screen-thread plan Task 15: local frames still waiting to be reduced
    // are not drawn on a remote pan (finishLocalReduction drops the one
    // being reduced).
    m_localReductionQueue.clear();
    ++m_localReductionGeneration;
    // The dropped frames will not be drawn: no tick waits for them.
    m_localFramesDrawn = m_localFramesSubmitted;
    m_wfDeferredTicks.clear();
    recomputeExtendedMode();
    m_remoteCodec = {};
    m_pxPeakHold.clear();
    // A new context is a reset, as Thetis's centre-frequency change
    // (display.cs:907-921 [v2.10.3.15]: ResetBlobMaximums(1, true);
    // ResetSpectrumPeaks(1);): both empty and wait out the 500 ms display
    // delay before they show again.
    m_activePeakHold.resize(0);
    m_peakBlobs.clearMaximums();
    m_renderedPixels.clear();
    m_undentedPixels.clear();
    m_wfRenderedPixels.clear();
    m_pendingWfPixelsDbm.clear();
    m_pendingWfRowMiddle = {};
    m_pendingWfPixelsDbmDirty = false;
    m_pendingRemoteWide.clear();
    m_lastFullBinsDbm.clear();
    m_hasNewSpectrum = true;
    refreshRemoteTraceProjection();
}

void SpectrumWidget::traceRxHistoryEvent(RxHistoryEvent event, int sourceStream,
                                          quint64 sourceEpoch, QSize nextImageSize,
                                          double oldCentreHz, double oldSpanHz,
                                          double newCentreHz, double newSpanHz) const
{
    if (qEnvironmentVariableIntValue("NEREUS_TRACE_RX_HISTORY") != 1) { return; }
    if (event == RxHistoryEvent::RfReproject
        && oldCentreHz == newCentreHz && oldSpanHz == newSpanHz) { return; }
    if (event == RxHistoryEvent::ViewportRebuild) {
        // Scrollback can rebuild on every frame. Keep its diagnostic sampled;
        // destructive resets and binding/resize changes are always logged.
        constexpr int kViewportTraceIntervalMs = 250;
        if (m_historyTraceViewportClock.isValid()
            && m_historyTraceViewportClock.elapsed() < kViewportTraceIntervalMs) { return; }
        m_historyTraceViewportClock.start();
    }
    const auto numeric = [](double value) { return QString::number(value, 'g', 17); };
    const bool rfChange = oldSpanHz > 0 && newSpanHz > 0;
    const bool captured = m_dss.rowCount() > 0;
    qCInfo(lcSpectrum).nospace().noquote()
        << "RX_HISTORY reason=" << static_cast<int>(event)
        << " pan=" << m_panIndex << " source=" << sourceStream << " epoch=" << sourceEpoch
        << " dssRows=" << m_dss.rowCount() << " pushed=" << m_dssRowsPushed
        << " rowGeneration=" << m_dss.rowGeneration()
        << " historyRows=" << m_wfHistoryRowCount << " historyOffset=" << m_wfHistoryOffsetRows
        << " cursor=" << m_wfWriteRow << " mode=" << static_cast<int>(m_spectrumRenderMode)
        << " widgetW=" << width() << " widgetH=" << height()
        << " liveW=" << m_waterfall.width() << " liveH=" << m_waterfall.height()
        << " historyW=" << m_waterfallHistory.width() << " historyH=" << m_waterfallHistory.height()
        << " nextW=" << nextImageSize.width() << " nextH=" << nextImageSize.height()
        << " oldCentre=" << numeric(rfChange ? oldCentreHz : m_centerHz)
        << " oldSpan=" << numeric(rfChange ? oldSpanHz : m_bandwidthHz)
        << " newCentre=" << numeric(rfChange ? newCentreHz : m_centerHz)
        << " newSpan=" << numeric(rfChange ? newSpanHz : m_bandwidthHz)
        << " capturedCentre=" << numeric(captured ? m_dss.rowCenterMhzAtAge(0) * 1.0e6 : 0.0)
        << " capturedSpan=" << numeric(captured ? m_dss.rowBandwidthMhzAtAge(0) * 1.0e6 : 0.0);
}

void SpectrumWidget::clearRemoteSpectrum()
{
    traceRxHistoryEvent(RxHistoryEvent::RemoteFullClear);
    invalidateRemoteSpectrumFrame();
    m_remoteWidebandAvailable = false;
    m_remoteWidebandActive = false;
    m_remoteWidebandAdcRateHz = 0.0;
    m_remoteFftSize = 0;
    m_remoteFps = 0;
    m_remoteFramesPerLine = 0;
    applyWaterfallTickerPeriod();
    recomputeExtendedMode();
    m_dss.clear();
    m_dssFoldCount = 0;
    m_dssFoldRow.clear();
    m_dssFoldFullBins.clear();
    m_pendingRemoteCapture = {};
    m_dssRowsPushed = 0;
    m_dssScrollProgressRows = 0.0f;
    // R-R3-21: rows not yet drawn go with the history. A renewal
    // (invalidateRemoteSpectrumFrame) keeps them: each carries the RF window
    // it was captured at. So does the last trace.
    m_remoteRowQueue.clear();
    m_remoteTraceCaptured.clear();
    m_renderedPixels.clear();
    m_undentedPixels.clear();
    clearWaterfallHistory();
}

void SpectrumWidget::setRemoteSpectrumContext(const SpectrumEndpointContext& context,
                                               double sourceCentreHz, double sampleRateHz,
                                               int grantedFftSize,
                                               std::optional<bool> coreCarriedOn)
{
    const RemoteSpectrumCapture nextCapture{context, sourceCentreHz, sampleRateHz};
    if (!(nextCapture == m_remoteCapture)) {
        invalidateImdMeasurement();
        m_hasImdRemoteFrame = false;
    }
    // R-DISP-HOLD: a context for the picture this pan already shows (the
    // Core renewed it for a new dBm range or frame rate, and kept its
    // averaged trace) blanks nothing. The codec context is renewed, so
    // frames of the old one are refused and the pan waits for the new
    // keyframe with its last frame, peak hold, blobs and waterfall row in
    // place. The same picture is the same receiver and source geometry, the
    // same view to the Hz, the same sample counts and the same wide row;
    // only then are values the pan holds per pixel still the same pixels.
    //
    // R-DISP-RETUNE: and, where the Core states the picture, one the Core
    // carried on. A context that matches in every number and starts a new
    // picture at the Core (its source restarted, say) is a new picture.
    const SpectrumEndpointContext& shown = m_remoteCapture.context();
    const bool samePicture = m_remoteSpectrum && m_remoteCodec.traceSamples != 0
        && coreCarriedOn.value_or(true)
        && shown.codec.endpointId == context.codec.endpointId
        && shown.codec.traceSamples == context.codec.traceSamples
        && shown.codec.waterfallSamples == context.codec.waterfallSamples
        && shown.codec.wideSamples == context.codec.wideSamples
        && shown.source == context.source
        && shown.exactCentreHz == context.exactCentreHz
        && shown.exactSpanHz == context.exactSpanHz
        && shown.wideCentreHz == context.wideCentreHz
        && shown.wideSpanHz == context.wideSpanHz
        && shown.wideband == context.wideband
        && m_remoteCapture.sourceCentreHz == sourceCentreHz
        && m_remoteCapture.sourceSampleRateHz == sampleRateHz
        && m_remoteFftSize == (grantedFftSize > 0 ? grantedFftSize : 0)
        && qFuzzyCompare(m_centerHz, context.exactCentreHz)
        && qFuzzyCompare(m_bandwidthHz, context.exactSpanHz);
    // R-DISP-RETUNE: the picture shown, carried on at the Core, with
    // something the pan holds per pixel changed: a retune moved the stream
    // center under the pan, or a drag moved the view center. The Core's
    // word decides this and nothing of the pan's does. The pan used to
    // derive a move from the span it had asked for, the window from the
    // spans of its requests and the phone from the span answered to within
    // a bin; three derivations of a rule that is the Core's
    // (SpectrumEndpoint.cpp, movedPlanePicture), each of which could
    // disagree with it. Without the Core's word there is no moved picture.
    const bool movedPicture = !samePicture && coreCarriedOn.value_or(false)
        && m_remoteSpectrum
        && shown.codec.endpointId == context.codec.endpointId;
    m_remoteContextPicture = samePicture ? RemoteContextPicture::Same
        : movedPicture ? RemoteContextPicture::Moved : RemoteContextPicture::New;
    // PR 628 re-review: a new picture may have started the Core's trace
    // average again from its starting value; the same or a moved picture
    // carries on with the average, whose encoder sequence starts again.
    if (m_remoteContextPicture == RemoteContextPicture::New) {
        m_remoteTraceStartShare = 1.0;
        m_remoteTraceTakeStartOut = !m_noiseFloor.seeded();
    } else if (m_remoteTraceStartShare > 0.0) {
        // PR 628 round two: the start's share is carried from the last frame
        // drawn, but the Core may have averaged frames this pan never drew,
        // so the share is only an upper bound and taking it out would put
        // the trace too high. The pan holds until the average is warm.
        m_remoteTraceTakeStartOut = false;
    }
    m_remoteTraceStartShareAtContext = m_remoteTraceStartShare;
    if (samePicture) {
        m_remoteCodec = context.codec;
        m_remoteCapture = {context, sourceCentreHz, sampleRateHz};
        m_remoteFps = context.targetFps > 0 ? context.targetFps : 0;
        m_remoteFramesPerLine = context.framesPerLine > 0 ? context.framesPerLine : 0;
        applyWaterfallTickerPeriod();
        return;
    }
    // R-DISP-RETUNE: a moved picture and a new picture retire the same
    // things here. Of what this empties, the peak hold and the blobs must go
    // for a moved picture too (held per pixel, and every pixel now shows
    // another frequency); the pending waterfall row and wide row were
    // captured at the old window and a row of the new one replaces them; and
    // the drawn trace is put back at once from the last trace the Core sent,
    // at the frequency it was captured at (refreshRemoteTraceProjection,
    // R-R3-21). The waterfall history, the queued rows and the noise floor
    // estimate are not touched by it.
    invalidateRemoteSpectrumFrame();
    const double binWidthBefore = binWidthHz();
    // NereusSDR-original remote wiring: a new codec generation retires live
    // planes, not already-painted history. Core's accepted crop can differ
    // from the requested view by FFT-bin alignment; use the existing local
    // reprojection to keep the 2D rows at their original RF frequencies.
    // 3D rows already retain their own centre/span in DssRenderer.
    if (!qFuzzyCompare(m_centerHz, context.exactCentreHz)
        || !qFuzzyCompare(m_bandwidthHz, context.exactSpanHz)) {
        reprojectWaterfall(m_centerHz, m_bandwidthHz,
                           context.exactCentreHz, context.exactSpanHz);
    }
    m_remoteCodec = context.codec;
    m_remoteCapture = {context, sourceCentreHz, sampleRateHz};
    m_remoteExactCentreHz = context.exactCentreHz;
    m_remoteExactSpanHz = context.exactSpanHz;
    m_remoteWidebandAvailable = context.wideband.available;
    m_remoteWidebandActive = context.wideband.active;
    m_remoteWidebandAdcRateHz = context.wideband.available
        ? context.wideband.adcRateHz : 0.0;
    m_remoteWideCentreHz = context.wideCentreHz;
    m_remoteWideSpanHz = context.wideSpanHz;
    // Parity Task 17: what the Core runs for this pan, not this window's
    // own (idle) engine or display timer.
    m_remoteFftSize = grantedFftSize > 0 ? grantedFftSize : 0;
    m_remoteFps = context.targetFps > 0 ? context.targetFps : 0;
    m_remoteFramesPerLine = context.framesPerLine > 0 ? context.framesPerLine : 0;
    applyWaterfallTickerPeriod();
    setDdcCenterFrequency(sourceCentreHz);
    setSampleRate(sampleRateHz);
    setDisplayWindowPreservingHistory(context.exactCentreHz, context.exactSpanHz);
    recomputeExtendedMode();
    if (!qFuzzyCompare(1.0 + binWidthHz(), 1.0 + binWidthBefore)) {
        // The normalise shift, the dBm scale and the Hz/bin readout move
        // with the bin width.
        markOverlayDirty();
        emit remoteSpectrumGrantChanged();
    }
}

void SpectrumWidget::onWaterfallTick()
{
    // Push on tick, EXCEPT while the TX analyzer owns the waterfall.
    //
    // "Always" was right when this was the only writer. During transmit
    // it is not: pushTxWaterfallRow feeds rows straight in at the
    // analyzer's own frame rate, and this ticker went on re-pushing the
    // last cached RX row alongside them. Two writers at two cadences
    // interleave, which paints the waterfall in horizontal bands of
    // transmit and stale receive. Bench 2026-08-05, and it is the
    // scanline artifact in that report.
    //
    // The cache write is already gated in updateSpectrumLinear, so the
    // contents here are frozen RX data during transmit -- there is
    // nothing worth drawing even if the cadence did line up.
    if (m_txExternalWaterfall) {
        // R-R3-21: receive rows queued meanwhile are superseded by the
        // transmit rows, as the one pending row was; none plays out late.
        m_remoteRowQueue.clear();
        m_remoteRowClock.reset("transmit-view");
        m_wfDeferredTicks.clear();
        return;
    }
    // Core controls remote waterfall cadence. Replaying a cached row
    // would invent new waterfall time during loss or a paused session;
    // R-R3-21: a remote pan draws only the rows its queue holds.
    if (m_remoteSpectrum) {
        m_wfDeferredTicks.clear();
        drainRemoteWaterfallRows();
        return;
    }
    // 2026-12-02: frames that arrived before this tick and are still on the
    // reduction thread are drawn first; the tick writes its row after them
    // (m_wfDeferredTicks in SpectrumWidget.h has the why). A tick with
    // ticks already waiting waits behind them, so rows keep their order.
    if (m_localFramesDrawn < m_localFramesSubmitted || !m_wfDeferredTicks.empty()) {
        if (m_wfDeferredTicks.size() >= kMaxDeferredWaterfallTicks) {
            m_wfDeferredTicks.pop_front();
            writeLocalTickerRow();
        }
        m_wfDeferredTicks.push_back(m_localFramesSubmitted);
        flushDeferredWaterfallTicks();
        return;
    }
    writeLocalTickerRow();
}

void SpectrumWidget::flushDeferredWaterfallTicks()
{
    while (!m_wfDeferredTicks.empty()
           && m_wfDeferredTicks.front() <= m_localFramesDrawn) {
        m_wfDeferredTicks.pop_front();
        // A transmit view or a remote pan since the tick: its rows come
        // from elsewhere, as onWaterfallTick would have found.
        if (m_txExternalWaterfall || m_remoteSpectrum) {
            m_wfDeferredTicks.clear();
            return;
        }
        writeLocalTickerRow();
    }
}

void SpectrumWidget::writeLocalTickerRow()
{
    const bool imdFreshReceiverRow = m_pendingWfPixelsDbmDirty
        && m_imdPresenter.frame().context.sourceEligible;
    const quint64 imdAcceptedOrdinal = m_pendingWfImdAcceptedOrdinal;
    // NereusSDR-original: after a key or un-key edge the cached row is from
    // before the purge, and a long FFT takes seconds to fill again. Drawing
    // it on every tick would paint the same row for that long, so the
    // waterfall adds no rows until the first spectrum after the edge has
    // been cached (setDisplayKeyed marks the cache, updateSpectrumLinear
    // clears the mark).
    // piHPSDR (src/receiver.c:571-582, 596 [@4aa95c5]) and deskHPSDR
    // (src/receiver.c:676-684, 721 [@f3d857c]) draw a waterfall row only
    // when the analyzer has given new pixels. AetherSDR
    // (src/gui/SpectrumWidget.cpp:8250-8266 [@1e0718ad]) adds no rows for
    // 400 ms at the end of a transmission. Thetis draws blank rows instead
    // (display.cs:6487-6511 [v2.10.3.15]), which NereusSDR does not copy
    // because it always purges on the edge (MoxDisplayController::setKeyed).
    if (m_pendingWfPixelsStaleSinceKeyEdge) {
        return;
    }
    m_pendingWfPixelsDbmDirty = false;
    m_pendingWfImdAcceptedOrdinal = 0;
    if (!m_pendingWfPixelsDbm.isEmpty()) {
        // Screen-thread plan (D9): the ticker's rows feed the catch-up
        // (WaterfallCatchUp.h); a burst of them after a stall is shown over
        // the next frames.
        m_wfWritingTickerRow = true;
        pushWaterfallRow(m_pendingWfPixelsDbm, imdFreshReceiverRow,
                         imdAcceptedOrdinal);
        m_wfWritingTickerRow = false;
    }
}

bool SpectrumWidget::updateRemoteSpectrum(const DisplayCodecFrame& frame)
{
    return updateRemoteSpectrum(frame, m_remoteCapture);
}

bool SpectrumWidget::updateRemoteSpectrum(const DisplayCodecFrame& frame,
                                          const RemoteSpectrumCapture& capture,
                                          bool measurementCurrent, bool queueRow)
{
    if (!(capture == m_remoteCapture)) { return false; }
    const auto& context = frame.context;
    if (!m_remoteSpectrum || m_remoteCodec.traceSamples == 0
        || !qFuzzyCompare(m_centerHz, m_remoteExactCentreHz)
        || !qFuzzyCompare(m_bandwidthHz, m_remoteExactSpanHz)
        || context.endpointId != m_remoteCodec.endpointId
        || context.contextGeneration != m_remoteCodec.contextGeneration
        || context.traceSamples != m_remoteCodec.traceSamples
        || context.waterfallSamples != m_remoteCodec.waterfallSamples
        || context.wideSamples != m_remoteCodec.wideSamples
        || context.minDbm != m_remoteCodec.minDbm || context.maxDbm != m_remoteCodec.maxDbm) {
        return false;
    }
    const auto valid = [](const QVector<float>& plane, int count) {
        return plane.size() == count
            && std::all_of(plane.cbegin(), plane.cend(), [](float value) {
                return std::isfinite(value);
            });
    };
    if (!valid(frame.traceDbm, context.traceSamples)
        || !valid(frame.waterfallDbm, context.waterfallSamples)
        || !valid(frame.wideDbm, context.wideSamples)) {
        invalidateImdMeasurement();
        return false;
    }
    m_renderedPixels = frame.traceDbm;
    m_wfRenderedPixels = frame.waterfallDbm;
    // R-R3-21: kept with its window, so a tune reprojects it, not blanks it.
    m_remoteTraceCaptured = frame.traceDbm;
    m_remoteTraceCentreHz = m_remoteExactCentreHz;
    m_remoteTraceSpanHz = m_remoteExactSpanHz;
    if (visualNotchWillDent()) {
        m_undentedPixels = m_renderedPixels;
        applyVisualNotchDent(m_renderedPixels);
        applyVisualNotchDent(m_wfRenderedPixels);
    } else {
        m_undentedPixels.clear();
    }
    noteRemoteTraceWarmUp(frame);
    updateReducedSpectrumOverlays();
    // Only accepted encoder frames advance the measurement; duplicate/old
    // frames, waterfall replay and retained captures never advance its EMA.
    quint64 imdAcceptedOrdinal = 0;
    if (measurementCurrent
        && (!m_hasImdRemoteFrame || frame.encoderSequence > m_imdRemoteFrameSequence)) {
        m_hasImdRemoteFrame = true;
        m_imdRemoteFrameSequence = frame.encoderSequence;
        acceptImdVisibleSpectrum(frame.encoderSequence, !showsTransmitView());
        if (m_imdPresenter.frame().context.sourceEligible) {
            imdAcceptedOrdinal = m_imdAcceptedFrameOrdinal;
        }
    }
    if (imdAcceptedOrdinal > 0 && !queueRow) {
        // Its row was handed over early and may be in already.
        attachImdOrdinalToEarlyRow(frame.encoderSequence, imdAcceptedOrdinal);
    }
    if (frame.waterfallAdvance && queueRow) {
        // R-R3-21: queued, not one overwritten slot, so every row the Core
        // sent is drawn in its own place.
        m_remoteRowQueue.append({m_wfRenderedPixels, frame.wideDbm,
                                 m_remoteExactCentreHz, m_remoteExactSpanHz, capture,
                                 {frame.encoderSequence,
                                  static_cast<int>(RemoteDisplayPresenter::Kind::Frame),
                                  m_wfDiagnosticSliceId, m_wfDiagnosticStreamEpoch},
                                 imdAcceptedOrdinal, remoteRowNowNs(), remoteRowNowNs()});
        trimRemoteRowQueue();
    }
    m_hasNewSpectrum = true;
    emit spectrumFrameRendered();
    return true;
}

bool SpectrumWidget::enqueueRemoteWaterfallRow(const QVector<float>& pixelsDbm,
                                               const QVector<float>& wideDbm,
                                               double centreHz, double spanHz)
{
    SpectrumEndpointContext context = m_remoteCapture.context();
    context.exactCentreHz = centreHz;
    context.exactSpanHz = spanHz;
    return enqueueRemoteWaterfallRow(pixelsDbm, wideDbm,
        RemoteSpectrumCapture{context, m_remoteCapture.sourceCentreHz,
                              m_remoteCapture.sourceSampleRateHz});
}

bool SpectrumWidget::enqueueRemoteWaterfallRow(const QVector<float>& pixelsDbm,
                                               const QVector<float>& wideDbm,
                                               const RemoteSpectrumCapture& capture)
{
    const double centreHz = capture.context().exactCentreHz;
    const double spanHz = capture.context().exactSpanHz;
    const auto finite = [](const QVector<float>& plane) {
        return std::all_of(plane.cbegin(), plane.cend(),
                           [](float value) { return std::isfinite(value); });
    };
    if (!m_remoteSpectrum || pixelsDbm.isEmpty() || spanHz <= 0.0
        || !finite(pixelsDbm) || !finite(wideDbm)) {
        return false;
    }
    QVector<float> pixels = pixelsDbm;
    if (visualNotchWillDent() && qFuzzyCompare(centreHz, m_centerHz)
        && qFuzzyCompare(spanHz, m_bandwidthHz)) {
        applyVisualNotchDent(pixels);
    }
    m_remoteRowQueue.append({std::move(pixels), wideDbm, centreHz, spanHz,
                             capture, {}, 0, remoteRowNowNs(), remoteRowNowNs()});
    trimRemoteRowQueue();
    return true;
}

int SpectrumWidget::remoteRowQueueCap() const
{
    const qint64 periodNs = remoteWaterfallRowPeriodNs();
    if (periodNs <= 0) {
        return kMaxRemoteRowQueue;
    }
    // Rows go over about a hold before they are due: at a 16.67 ms row
    // period a 1.2 s hold has 72 in the queue at once, and a cap of 32
    // dropped the row due soonest until none was left to put in (fix wave
    // finding 1).
    const qint64 holdRows =
        (RemoteDisplayPresenter::kMaxHoldNs + periodNs - 1) / periodNs;
    return kMaxRemoteRowQueue + int(holdRows);
}

void SpectrumWidget::trimRemoteRowQueue()
{
    const int cap = remoteRowQueueCap();
    while (m_remoteRowQueue.size() > cap) {
        m_remoteRowQueue.removeFirst();
        ++m_remoteRowsDropped;
    }
}

bool SpectrumWidget::enqueueRemoteWaterfallRow(const QVector<float>& pixelsDbm,
                                               const QVector<float>& wideDbm,
                                               const RemoteSpectrumCapture& capture,
                                               qint64 dueInNs,
                                               std::optional<quint32> frameEncoderSequence)
{
    if (!enqueueRemoteWaterfallRow(pixelsDbm, wideDbm, capture)) {
        return false;
    }
    // The row the trace path would have queued at the due time, with the
    // same visual-notch dent, handed over now with its due time.
    RemoteWaterfallRow& row = m_remoteRowQueue.last();
    row.dueNs = row.queuedNs + dueInNs;
    row.handedEarly = true;
    if (frameEncoderSequence) {
        row.diagnostics = {frameEncoderSequence,
                           static_cast<int>(RemoteDisplayPresenter::Kind::Frame),
                           m_wfDiagnosticSliceId, m_wfDiagnosticStreamEpoch};
    }
    return true;
}

int SpectrumWidget::forgetEarlyRemoteRows()
{
    const qint64 now = remoteRowNowNs();
    const qsizetype before = m_remoteRowQueue.size();
    m_remoteRowQueue.removeIf([now](const RemoteWaterfallRow& row) {
        return row.handedEarly && row.dueNs > now;
    });
    const int forgotten = int(before - m_remoteRowQueue.size());
    if (forgotten > 0) {
        // As a cleared queue: the next row starts the grid again.
        m_remoteRowClock.reset("forget-early");
    }
    return forgotten;
}

void SpectrumWidget::attachImdOrdinalToEarlyRow(quint32 encoderSequence,
                                                quint64 acceptedOrdinal)
{
    // Not in yet (a row behind its slot): it carries the ordinal in, as a
    // row queued at its due time does.
    for (RemoteWaterfallRow& row : m_remoteRowQueue) {
        if (row.handedEarly && row.diagnostics.encoderSequence == encoderSequence
            && row.diagnostics.presentationKind
                == static_cast<int>(RemoteDisplayPresenter::Kind::Frame)) {
            row.imdAcceptedOrdinal = acceptedOrdinal;
            return;
        }
    }
    // In already, about a row period before its trace was due: the history
    // row it wrote takes the ordinal now, as appendHistoryRow would have.
    for (auto it = m_imdEarlyHistoryRows.begin(); it != m_imdEarlyHistoryRows.end(); ++it) {
        if (it->encoderSequence == encoderSequence) {
            const quint64 rowSequence = it->rowSequence;
            m_imdEarlyHistoryRows.erase(m_imdEarlyHistoryRows.begin(), it + 1);
            recordImdAnnotationForRow(rowSequence, true, acceptedOrdinal);
            return;
        }
    }
}

QVector<float> SpectrumWidget::reprojectedToView(const QVector<float>& pixelsDbm,
                                                 double centreHz, double spanHz) const
{
    // R-R3-21: pixels captured across centreHz +- spanHz / 2, placed on the
    // current axis; where the capture did not reach, its own floor.
    const int n = pixelsDbm.size();
    if (n == 0 || spanHz <= 0.0 || m_bandwidthHz <= 0.0) {
        return pixelsDbm;
    }
    const float floorDbm = *std::min_element(pixelsDbm.cbegin(), pixelsDbm.cend());
    const double oldStartHz = centreHz - spanHz / 2.0;
    const double newStartHz = m_centerHz - m_bandwidthHz / 2.0;
    QVector<float> moved(n, floorDbm);
    for (int x = 0; x < n; ++x) {
        const double hz = newStartHz + (x + 0.5) * m_bandwidthHz / n;
        const double source = (hz - oldStartHz) / spanHz * n;
        if (source >= 0.0 && source < n) {
            moved[x] = pixelsDbm.at(int(source));
        }
    }
    return moved;
}

bool SpectrumWidget::presentRemoteTraceCaptured(const QVector<float>& traceDbm,
                                                double centreHz, double spanHz)
{
    if (!m_remoteSpectrum || showsTransmitView() || traceDbm.isEmpty() || spanHz <= 0.0
        || !std::all_of(traceDbm.cbegin(), traceDbm.cend(),
                        [](float value) { return std::isfinite(value); })) {
        return false;
    }
    invalidateImdMeasurement(); // Retained pixels are not a newly measured frame.
    m_remoteTraceCaptured = traceDbm;
    m_remoteTraceCentreHz = centreHz;
    m_remoteTraceSpanHz = spanHz;
    refreshRemoteTraceProjection();
    return true;
}

void SpectrumWidget::refreshRemoteTraceProjection()
{
    // R-R3-21: a tune, zoom or pan drag never blanks the trace. The last
    // trace the Core sent is drawn at the frequency it was captured at until
    // a frame of the new window presents, which runs an audio delay behind.
    if (!m_remoteSpectrum || showsTransmitView() || m_remoteTraceCaptured.isEmpty()) {
        return;
    }
    const bool sameWindow = qFuzzyCompare(m_remoteTraceCentreHz, m_centerHz)
        && qFuzzyCompare(m_remoteTraceSpanHz, m_bandwidthHz);
    const bool overlaps = m_remoteTraceCentreHz - m_remoteTraceSpanHz / 2.0
            < m_centerHz + m_bandwidthHz / 2.0
        && m_remoteTraceCentreHz + m_remoteTraceSpanHz / 2.0
            > m_centerHz - m_bandwidthHz / 2.0;
    if (!overlaps) {
        // Nothing the Core sent lies in this window: no trace, not an
        // invented flat line.
        m_renderedPixels.clear();
        m_undentedPixels.clear();
        m_hasNewSpectrum = true;
        update();
        return;
    }
    m_renderedPixels = sameWindow ? m_remoteTraceCaptured
        : reprojectedToView(m_remoteTraceCaptured, m_remoteTraceCentreHz, m_remoteTraceSpanHz);
    if (visualNotchWillDent()) {
        m_undentedPixels = m_renderedPixels;
        applyVisualNotchDent(m_renderedPixels);
    } else {
        m_undentedPixels.clear();
    }
    m_hasNewSpectrum = true;
    update();
}

void SpectrumWidget::drainRemoteWaterfallRows()
{
    // One row a tick keeps the Core's cadence; two while more than two wait
    // plays a late burst out over a few ticks instead of all at once.
    putRemoteWaterfallRows(m_remoteRowQueue.size() > 2 ? 2 : int(m_remoteRowQueue.size()));
}

qint64 SpectrumWidget::remoteRowNowNs() const
{
    if (m_remoteRowNowNsForTest) {
        return *m_remoteRowNowNsForTest;
    }
    return m_remoteRowSteadyClock.isValid() ? m_remoteRowSteadyClock.nsecsElapsed() : 0;
}

void SpectrumWidget::pumpRemoteWaterfallOnFrame()
{
    if (m_traceRemoteRows && m_remoteSpectrum && m_remoteRowClock.running()) {
        const qint64 now = remoteRowNowNs();
        RemoteRowTrace& trace = m_remoteRowTrace;
        ++trace.paintPumps;
        if (trace.lastPaintPumpNs >= 0 && now - trace.lastPaintPumpNs > kRemoteRowTracePaintGapNs) {
            ++trace.paintGaps;
            traceRemoteRowEvent(QStringLiteral("PAINT_GAP now=%1 gap=%2 queue=%3 progress=%4")
                .arg(now / 1e6, 0, 'f', 1)
                .arg((now - trace.lastPaintPumpNs) / 1e6, 0, 'f', 1)
                .arg(m_remoteRowQueue.size())
                .arg(double(m_remoteRowClock.progress()), 0, 'f', 3));
        }
        trace.lastPaintPumpNs = now;
    }
    // The ticks since the last drawn frame spent part of this frame's
    // budget: their rows show first on this frame.
    pumpRemoteWaterfallRows(RemoteWaterfallRowClock::kMaxRowsPerFrame - m_remoteRowsByTicks);
    m_remoteRowsByTicks = 0;
    m_remoteBudgetStartNs = remoteRowNowNs();
    m_remoteBudgetStarted = true;
}

void SpectrumWidget::pumpRemoteWaterfallOnTick()
{
    // A fresh budget only when nothing started one for half a row period:
    // the ticker posts its ticks queued and does not coalesce them, so
    // after a main-thread stall they land back to back on one steady
    // time. Half rather than a whole row period: the ticker runs at the
    // row period, and a tick landing a little early would otherwise share
    // the last one's budget and a pan that is not drawing would fall
    // behind.
    const qint64 now = remoteRowNowNs();
    const qint64 freshAfterNs = m_remoteRowClock.periodNs() / 2;
    if (m_traceRemoteRows) {
        ++m_remoteRowTrace.tickPumps;
    }
    if (!m_remoteBudgetStarted || now - m_remoteBudgetStartNs >= freshAfterNs) {
        m_remoteRowsByTicks = 0;
        m_remoteBudgetStartNs = now;
        m_remoteBudgetStarted = true;
    }
    m_remoteRowsByTicks +=
        pumpRemoteWaterfallRows(RemoteWaterfallRowClock::kMaxRowsPerFrame - m_remoteRowsByTicks);
}

int SpectrumWidget::pumpRemoteWaterfallRows(int maxRows)
{
    if (!m_remoteSpectrum || !m_remoteRowClock.running()) {
        return 0;
    }
    const qint64 now = remoteRowNowNs();
    if (m_txExternalWaterfall) {
        // As onWaterfallTick(): receive rows that fall due while the
        // transmit analyzer owns the waterfall are superseded, never drawn,
        // and the grid starts again at the first receive row after. Rows
        // due later stay: handed over after the un-key, they are the rows
        // of the receive that follows (a key forgets the rows handed over
        // before it that were not yet due).
        m_remoteRowQueue.removeIf([now](const RemoteWaterfallRow& row) {
            return row.dueNs <= now;
        });
        m_remoteRowClock.reset("transmit-view");
        return 0;
    }
    const bool wasStarved = m_traceRemoteRows && m_remoteRowClock.starved();
    const int queuedBefore = int(m_remoteRowQueue.size());
    if (m_traceRemoteRows) {
        RemoteRowTrace& trace = m_remoteRowTrace;
        trace.nowNs = now;
        traceRemoteRowWindow(now);
        trace.minQueue = trace.minQueue < 0 ? queuedBefore : std::min(trace.minQueue, queuedBefore);
        trace.maxQueue = std::max(trace.maxQueue, queuedBefore);
    }
    const int rows = m_remoteRowQueue.isEmpty()
        ? m_remoteRowClock.advance(now, 0, now, now, maxRows)
        : m_remoteRowClock.advance(now, int(m_remoteRowQueue.size()),
                                   m_remoteRowQueue.constFirst().dueNs,
                                   m_remoteRowQueue.constFirst().queuedNs, maxRows);
    if (m_traceRemoteRows && rows > 0) {
        RemoteRowTrace& trace = m_remoteRowTrace;
        if (wasStarved) {
            // The rest ends: the row that came, and how long the glide rested.
            const RemoteWaterfallRow& front = m_remoteRowQueue.constFirst();
            traceRemoteRowEvent(QStringLiteral(
                    "STARVE_END now=%1 rest=%2 slot=%3 frontDueMinusNow=%4 frontAge=%5 queue=%6")
                .arg(now / 1e6, 0, 'f', 1)
                .arg(trace.starveStartNs >= 0 ? (now - trace.starveStartNs) / 1e6 : -1.0, 0, 'f', 1)
                .arg(m_remoteRowClock.lastSlotNs() / 1e6, 0, 'f', 1)
                .arg((front.dueNs - now) / 1e6, 0, 'f', 1)
                .arg((now - front.queuedNs) / 1e6, 0, 'f', 1)
                .arg(queuedBefore));
            trace.starveStartNs = -1;
        }
        if (rows >= 2) {
            ++trace.twoRowPuts;
            traceRemoteRowEvent(QStringLiteral("TWO_ROWS now=%1 slot=%2 queue=%3 maxRows=%4")
                .arg(now / 1e6, 0, 'f', 1)
                .arg(m_remoteRowClock.lastSlotNs() / 1e6, 0, 'f', 1)
                .arg(queuedBefore)
                .arg(maxRows));
        }
    }
    putRemoteWaterfallRows(rows);
    return rows;
}

void SpectrumWidget::putRemoteWaterfallRows(int rows)
{
    rows = std::min(rows, int(m_remoteRowQueue.size()));
    for (int i = 0; i < rows; ++i) {
        RemoteWaterfallRow row = m_remoteRowQueue.takeFirst();
        if (m_traceRemoteRows) {
            const qint64 now = remoteRowNowNs();
            ++m_remoteRowTrace.rowsPut;
            // Only while the clock runs: the window that clears this list
            // rolls in pumpRemoteWaterfallRows, past its running() guard.
            if (m_remoteRowClock.running()) {
                m_remoteRowTrace.dueMinusNowMs.append((row.dueNs - now) / 1e6);
            }
            m_remoteRowTrace.lastPutNs = now;
        }
        if (!qFuzzyCompare(row.centreHz, m_centerHz)
            || !qFuzzyCompare(row.spanHz, m_bandwidthHz)) {
            // Captured before a tune or zoom: draw it at the frequency it
            // was captured at, as the painted history was reprojected.
            row.pixelsDbm = reprojectedToView(row.pixelsDbm, row.centreHz, row.spanHz);
            row.wideDbm.clear();
        }
        m_pendingRemoteWide = row.wideDbm;
        m_pendingRemoteCapture = row.capture;
        m_pendingWfRowDiagnostics = row.diagnostics;
        const bool imdFrameRow = row.diagnostics.presentationKind
                == static_cast<int>(RemoteDisplayPresenter::Kind::Frame)
            && row.diagnostics.encoderSequence.has_value()
            && row.capture == m_remoteCapture
            && qFuzzyCompare(row.centreHz, m_centerHz)
            && qFuzzyCompare(row.spanHz, m_bandwidthHz);
        const bool imdRealReceiverRow = imdFrameRow
            && m_imdPresenter.frame().context.sourceEligible;
        const quint64 historyRowsBefore = m_wfNextRowSequence;
        pushWaterfallRow(row.pixelsDbm, imdRealReceiverRow,
                         row.imdAcceptedOrdinal);
        if (row.handedEarly && imdFrameRow && row.imdAcceptedOrdinal == 0
            && m_wfNextRowSequence != historyRowsBefore) {
            // In before its trace was accepted: remembered, so the
            // acceptance can tag this history row. Whether the source is
            // eligible is settled there (the acceptance gives an ordinal
            // only when it is), not here: on the frame where it turns
            // eligible, the row went in before that frame's acceptance.
            m_imdEarlyHistoryRows.push_back({*row.diagnostics.encoderSequence,
                                             m_wfNextRowSequence});
            while (int(m_imdEarlyHistoryRows.size()) > kMaxImdEarlyHistoryRows) {
                m_imdEarlyHistoryRows.pop_front();
            }
        }
        m_pendingRemoteWide.clear();
        m_pendingRemoteCapture = {};
        m_pendingWfRowDiagnostics = {};
        ++m_remoteRowsPushed;
        m_lastRemoteRowPushed = row.pixelsDbm;
    }
}

void SpectrumWidget::traceRemoteRowEvent(const QString& line)
{
    if (m_remoteRowTrace.eventLines >= kRemoteRowTraceEventCap) {
        ++m_remoteRowTrace.eventsSuppressed;
        return;
    }
    ++m_remoteRowTrace.eventLines;
    qCInfo(lcSpectrum).noquote() << "REMOTE_ROWS pan=" + QString::number(m_panIndex) << line;
}

void SpectrumWidget::traceRemoteRowWindow(qint64 nowNs)
{
    RemoteRowTrace& trace = m_remoteRowTrace;
    if (trace.windowStartNs < 0) {
        trace.windowStartNs = nowNs;
        return;
    }
    if (nowNs - trace.windowStartNs < kRemoteRowTraceWindowNs) {
        return;
    }
    QList<double> dues = trace.dueMinusNowMs;
    std::sort(dues.begin(), dues.end());
    const auto ms = [](double value) { return QString::number(value, 'f', 1); };
    const QString dueText = dues.isEmpty()
        ? QStringLiteral("none")
        : ms(dues.constFirst()) + QLatin1Char('/') + ms(dues.at(dues.size() / 2))
            + QLatin1Char('/') + ms(dues.constLast());
    qCInfo(lcSpectrum).noquote()
        << QStringLiteral("REMOTE_ROWS pan=%1 SUMMARY now=%2 window=%3 rowsPut=%4 starved=%5"
                          " reanchors=%6 twoRowPuts=%7 paintPumps=%8 tickPumps=%9")
               .arg(m_panIndex)
               .arg(ms(nowNs / 1e6))
               .arg(ms((nowNs - trace.windowStartNs) / 1e6))
               .arg(trace.rowsPut)
               .arg(trace.starved)
               .arg(trace.reanchors)
               .arg(trace.twoRowPuts)
               .arg(trace.paintPumps)
               .arg(trace.tickPumps)
        << QStringLiteral("paintGaps>25ms=%1 dueMinusNowAtPut(min/med/max)=%2 queue(min/max)=%3/%4"
                          " rate=%5 smoothedErr=%6 period=%7 eventsSuppressed=%8")
               .arg(trace.paintGaps)
               .arg(dueText)
               .arg(trace.minQueue)
               .arg(trace.maxQueue)
               .arg(m_remoteRowClock.rate(), 0, 'f', 5)
               .arg(ms(m_remoteRowClock.smoothedErrorNs() / 1e6))
               .arg(QString::number(m_remoteRowClock.periodNs() / 1e6, 'f', 2))
               .arg(trace.eventsSuppressed);
    // A new window; what spans windows (the last paint, put and starve) stays.
    RemoteRowTrace next;
    next.nowNs = trace.nowNs;
    next.windowStartNs = nowNs;
    next.lastPaintPumpNs = trace.lastPaintPumpNs;
    next.lastPutNs = trace.lastPutNs;
    next.starveStartNs = trace.starveStartNs;
    trace = next;
}

void SpectrumWidget::onRemoteRowClockEvent(const RemoteWaterfallRowClock::Event& event)
{
    RemoteRowTrace& trace = m_remoteRowTrace;
    const qint64 now = trace.nowNs;
    const auto ms = [](double value) { return QString::number(value, 'f', 1); };
    const RemoteWaterfallRowClock& clock = m_remoteRowClock;
    if (event.kind == RemoteWaterfallRowClock::Event::Kind::Starve) {
        ++trace.starved;
        trace.starveStartNs = now;
        const bool hasFront = !m_remoteRowQueue.isEmpty();
        const double period = double(clock.periodNs());
        traceRemoteRowEvent(QStringLiteral(
                "STARVE now=%1 lastSlot=%2 nextSlot=%3 queue=%4 frontDueMinusNow=%5 frontAge=%6"
                " rate=%7 smoothedErr=%8 sinceLastPut=%9")
            .arg(ms(now / 1e6))
            .arg(ms(clock.lastSlotNs() / 1e6))
            .arg(ms((double(clock.lastSlotNs()) + period / clock.rate()) / 1e6))
            .arg(m_remoteRowQueue.size())
            .arg(hasFront ? ms((m_remoteRowQueue.constFirst().dueNs - now) / 1e6)
                          : QStringLiteral("none"))
            .arg(hasFront ? ms((now - m_remoteRowQueue.constFirst().queuedNs) / 1e6)
                          : QStringLiteral("none"))
            .arg(clock.rate(), 0, 'f', 5)
            .arg(ms(clock.smoothedErrorNs() / 1e6))
            .arg(trace.lastPutNs >= 0 ? ms((now - trace.lastPutNs) / 1e6)
                                      : QStringLiteral("none")));
        return;
    }
    using Reason = RemoteWaterfallRowClock::Reason;
    QString reason;
    switch (event.reason) {
    case Reason::FirstRow:         reason = QStringLiteral("first-row"); break;
    case Reason::ErrorBeyondBound: reason = QStringLiteral("error-beyond-bound"); break;
    case Reason::LateRowDueLater:  reason = QStringLiteral("late-row-due-later"); break;
    case Reason::LateRowFarBehind: reason = QStringLiteral("late-row-far-behind"); break;
    case Reason::PeriodChange:     reason = QStringLiteral("period-change"); break;
    case Reason::Reset:
        reason = QStringLiteral("reset:") + QString::fromLatin1(event.cause);
        break;
    }
    if (event.reason != Reason::FirstRow) {
        ++trace.reanchors;
    }
    // Reset and period changes come from outside a pump: take the time now.
    const qint64 at = (event.reason == Reason::Reset || event.reason == Reason::PeriodChange)
        ? remoteRowNowNs() : now;
    const bool hasFront = !m_remoteRowQueue.isEmpty();
    traceRemoteRowEvent(QStringLiteral(
            "REANCHOR now=%1 reason=%2 error=%3 slot=%4 queue=%5 frontDueMinusNow=%6 period=%7")
        .arg(ms(at / 1e6))
        .arg(reason)
        .arg(ms(event.errorNs / 1e6))
        .arg(event.reason == Reason::FirstRow ? ms(event.slotNs / 1e6) : QStringLiteral("none"))
        .arg(m_remoteRowQueue.size())
        .arg(hasFront ? ms((m_remoteRowQueue.constFirst().dueNs - at) / 1e6)
                      : QStringLiteral("none"))
        .arg(QString::number(clock.periodNs() / 1e6, 'f', 2)));
}

qint64 SpectrumWidget::remoteWaterfallRowPeriodNs() const
{
    if (!m_remoteSpectrum || m_remoteFps <= 0 || m_remoteFramesPerLine <= 0) {
        return 0;
    }
    // As RemoteMediaController gives the presenter its row period.
    return qint64(m_remoteFramesPerLine) * 1'000'000'000LL / m_remoteFps;
}

double SpectrumWidget::waterfallRowPeriodMs() const
{
    if (const qint64 rowNs = remoteWaterfallRowPeriodNs(); rowNs > 0) {
        return double(rowNs) / 1'000'000.0;
    }
    return double(std::max(1, m_wfUpdatePeriodMs));
}

double SpectrumWidget::waterfallCatchUpRows(qint64 nowMs)
{
    // A paused or rewound waterfall shows a fixed set of rows, and a remote
    // pan plays a backlog out by its row clock: neither is held back.
    if (!m_wfLive || m_remoteSpectrum) {
        m_wfCatchUp.reset();
        return 0.0;
    }
    if (m_wfCatchUpRowsForTest >= 0) {
        return double(m_wfCatchUpRowsForTest);
    }
    return m_wfCatchUp.advance(nowMs, waterfallRowPeriodMs(),
                               double(m_displayTimer.interval()));
}

void SpectrumWidget::applyWaterfallTickerPeriod()
{
    // The waterfall time scale is labeled at the row period; a remote pan's
    // follows the Core's frame rate and frames per line.
    const double rowPeriodMs = waterfallRowPeriodMs();
    if (rowPeriodMs != m_overlayRowPeriodMs) {
        m_overlayRowPeriodMs = rowPeriodMs;
        markOverlayDirty();
    }
    if (!m_waterfallTicker) {
        return;
    }
    // A remote pan's rows come at the Core's row period: the request asks
    // for ceil(update period x fps / 1000) frames a row, so a 42 ms period
    // at 30 fps gets a row every 66.67 ms. drainRemoteWaterfallRows() takes
    // one row a tick; ticking at the update period found no row on one tick
    // in three and the waterfall moved, moved and paused. Ticking at the
    // row period takes each row in its own tick.
    // The row clock runs at the same period, and stops (0) on a local pan.
    m_remoteRowClock.setPeriodNs(remoteWaterfallRowPeriodNs());
    if (const qint64 rowNs = remoteWaterfallRowPeriodNs(); rowNs > 0) {
        m_waterfallTicker->setUpdatePeriodNs(rowNs);
    } else {
        m_waterfallTicker->setUpdatePeriodMs(m_wfUpdatePeriodMs);
    }
}

qint64 SpectrumWidget::waterfallTickerPeriodNsForTest() const
{
    return m_waterfallTicker ? m_waterfallTicker->updatePeriodNs() : 0;
}

void SpectrumWidget::setDisplayWindowPreservingHistory(double centerHz,
                                                       double bandwidthHz)
{
    if (bandwidthHz <= 0.0) { return; }
    if (qFuzzyCompare(m_centerHz, centerHz)
        && qFuzzyCompare(m_bandwidthHz, bandwidthHz)) {
        return;
    }
    applyViewWindow(centerHz, bandwidthHz);
    rebuildWaterfallViewport();
    update();
}

// 3D Stacked-Trace Spectrum Plan Task 18: wires this widget's owned
// DisplaySettingsModel bidirectionally. Called once from the
// constructor, after m_displaySettings is created.
//
// Model -> widget: all fifteen model xxxChanged signals drive the
// matching widget applier, so a change made anywhere the model is
// reachable (a future popup/Setup/applet binding) lands on the live
// renderer exactly the way a direct widget call already does.
//
// Widget -> model: the seven 3D fields (six from Task 15, plus 3D Speed
// from Task 24) already have their own widget-level xxxChanged signal, so
// those seven connect straight back to the model here. The other eight
// have no per-field widget signal; those
// push through syncDisplaySettingsFromWidget(), called explicitly from
// every one of their write sites instead (see that method and its
// call sites).
// Integration: renderer reflection still emits to controls, but every
// model-to-renderer applier is suppressed while publishing native state.
void SpectrumWidget::bindDisplaySettings()
{
    // ---- Model -> widget (all fifteen) ----
    connect(m_displaySettings, &DisplaySettingsModel::wfColorSchemeChanged,
            this, [this](int v) { if (!m_reflectingDisplaySettings) { setWfColorScheme(static_cast<WfColorScheme>(v)); } });
    connect(m_displaySettings, &DisplaySettingsModel::wfColorGainChanged,
            this, [this](auto v) { if (!m_reflectingDisplaySettings) { setWfColorGain(v); } });
    connect(m_displaySettings, &DisplaySettingsModel::wfBlackLevelChanged,
            this, [this](auto v) { if (!m_reflectingDisplaySettings) { setWfBlackLevel(v); } });
    connect(m_displaySettings, &DisplaySettingsModel::refLevelChanged,
            this, [this](auto v) { if (!m_reflectingDisplaySettings) { setRefLevel(v); } });
    connect(m_displaySettings, &DisplaySettingsModel::dynamicRangeChanged,
            this, [this](auto v) { if (!m_reflectingDisplaySettings) { setDynamicRange(v); } });
    connect(m_displaySettings, &DisplaySettingsModel::fillAlphaChanged,
            this, [this](auto v) { if (!m_reflectingDisplaySettings) { setFillAlpha(v); } });
    connect(m_displaySettings, &DisplaySettingsModel::panFillChanged,
            this, [this](auto v) { if (!m_reflectingDisplaySettings) { setPanFillEnabled(v); } });
    connect(m_displaySettings, &DisplaySettingsModel::spectrumFracChanged,
            this, [this](auto v) { if (!m_reflectingDisplaySettings) { setSpectrumFrac(v); } });
    connect(m_displaySettings, &DisplaySettingsModel::spectrumRenderModeChanged,
            this, [this](auto v) { if (!m_reflectingDisplaySettings) { setSpectrumRenderMode(v); } });
    connect(m_displaySettings, &DisplaySettingsModel::dssFloorDepthChanged,
            this, [this](auto v) { if (!m_reflectingDisplaySettings) { setDssFloorDepth(v); } });
    connect(m_displaySettings, &DisplaySettingsModel::dssGainChanged,
            this, [this](auto v) { if (!m_reflectingDisplaySettings) { setDssGain(v); } });
    connect(m_displaySettings, &DisplaySettingsModel::dssRowSpanChanged,
            this, [this](auto v) { if (!m_reflectingDisplaySettings) { setDssRowSpan(v); } });
    connect(m_displaySettings, &DisplaySettingsModel::dssAngleChanged,
            this, [this](auto v) { if (!m_reflectingDisplaySettings) { setDssAngle(v); } });
    connect(m_displaySettings, &DisplaySettingsModel::dssRowDividerChanged,
            this, [this](auto v) { if (!m_reflectingDisplaySettings) { setDssRowDivider(v); } });
    connect(m_displaySettings, &DisplaySettingsModel::threeDSliceDepthChanged,
            this, [this](auto v) { if (!m_reflectingDisplaySettings) { setThreeDSliceDepth(v); } });

    // ---- Widget -> model (3D seven only; the other eight push explicitly
    //      via syncDisplaySettingsFromWidget()) ----
    connect(this, &SpectrumWidget::spectrumRenderModeChanged,
            m_displaySettings, &DisplaySettingsModel::setSpectrumRenderMode);
    connect(this, &SpectrumWidget::dssFloorDepthChanged,
            m_displaySettings, &DisplaySettingsModel::setDssFloorDepth);
    connect(this, &SpectrumWidget::dssGainChanged,
            m_displaySettings, &DisplaySettingsModel::setDssGain);
    connect(this, &SpectrumWidget::dssRowSpanChanged,
            m_displaySettings, &DisplaySettingsModel::setDssRowSpan);
    connect(this, &SpectrumWidget::dssAngleChanged,
            m_displaySettings, &DisplaySettingsModel::setDssAngle);
    connect(this, &SpectrumWidget::dssRowDividerChanged,
            m_displaySettings, &DisplaySettingsModel::setDssRowDivider);
    connect(this, &SpectrumWidget::threeDSliceDepthChanged,
            m_displaySettings, &DisplaySettingsModel::setThreeDSliceDepth);
}

// Pushes the widget's current value for all fifteen DisplaySettingsModel
// fields into the model -- see bindDisplaySettings()'s comment. Each
// model setter below carries its own equality guard, so calling all
// fifteen unconditionally on every write site is safe: only the field
// that actually changed emits, and any echo back into this widget's own
// applier is absorbed by ITS guard in turn (see the class's
// echo-termination note in DisplaySettingsModel.h).
//
// Task 20 gap fix: the seven 3D fields (spectrumRenderMode, dssFloorDepth,
// dssGain, dssRowSpan, dssAngle, dssRowDivider, threeDSliceDepth) already
// reach the model through their own widget-level xxxChanged signal
// (bindDisplaySettings()'s "Widget -> model" section), so pushing them
// here too is a no-op at every call site except one: loadSettings()
// assigns six of the seven (all but dssFloorDepth) directly, with no
// signal, so without this push the model's six fields would still hold
// ship defaults after a persisted-settings load even though the widget
// itself renders the loaded values. dssFloorDepth is pushed too even
// though loadSettings() never touches it, since this method's contract
// is "whatever the widget currently holds," which dssFloorDepth always
// has a value for (the Task 17 per-band bridge keeps it current).
void SpectrumWidget::syncDisplaySettingsFromWidget()
{
    {
        const QScopedValueRollback<bool> reflecting(m_reflectingDisplaySettings, true);
        m_displaySettings->setWfColorScheme(static_cast<int>(m_wfColorScheme));
        m_displaySettings->setWfColorGain(m_wfColorGain);
        m_displaySettings->setWfBlackLevel(m_wfBlackLevel);
        m_displaySettings->reflectDbmRange(m_refLevel, m_dynamicRange);
        m_displaySettings->setFillAlpha(m_fillAlpha);
        m_displaySettings->setPanFill(m_panFill);
        m_displaySettings->setSpectrumFrac(m_spectrumFrac);
        m_displaySettings->setSpectrumRenderMode(static_cast<int>(m_spectrumRenderMode));
        m_displaySettings->setDssFloorDepth(m_dssFloorDepth);
        m_displaySettings->setDssGain(m_dssGain);
        m_displaySettings->setDssRowSpan(m_dssRowSpan);
        m_displaySettings->setDssAngle(m_dssAngle);
        m_displaySettings->setDssRowDivider(m_dssRowDivider);
        m_displaySettings->setThreeDSliceDepth(m_threeDSliceDepth);
    }
    // Every native grid write site reflects here, including menu, strip and
    // wheel paths. A MOX edge merely selects the already-shared pair, so it
    // does not write; an inactive save cannot publish its cached TX value.
    // A strip drag reflects through every live pan while it moves, but the
    // release path owns the one persistent write for the completed gesture.
    if (m_moxOverlay && !m_loadingTransmitDisplayScale
            && (std::abs(m_refLevel - m_txRefLevel) >= 1e-6f
                || std::abs(m_dynamicRange - m_txDynamicRange) >= 1e-6f)) {
        const bool dragging = m_draggingDbm || m_draggingDbmRange
            || m_draggingDbmRangeZoom;
        applyTransmitDbmRange(m_refLevel - m_dynamicRange, m_refLevel, !dragging);
    }
}

void SpectrumWidget::setFrequencyRange(double centerHz, double bandwidthHz)
{
    const bool bwChanged = !qFuzzyCompare(m_bandwidthHz, bandwidthHz);
    if (bwChanged && m_zoomPreset != ZoomPreset::Band) {
        setZoomPreset(ZoomPreset::None);
    }

    // ── Sub-epic E: detect large shifts (band jumps) for history-clear ─
    // From AetherSDR SpectrumWidget.cpp:1042-1062 [@0cd4559]
    //   adapter: NereusSDR uses Hz throughout; threshold expressed as a
    //   fraction of the new half-bandwidth, same as upstream.
    const double oldCenterHz    = m_centerHz;
    const double oldBandwidthHz = m_bandwidthHz;
    const double newCenterHz    = centerHz;
    const double newBandwidthHz = bandwidthHz;
    const double halfBwHz       = newBandwidthHz / 2.0;
    const bool   largeShift     = bwChanged
        || (halfBwHz > 0.0 && std::abs(newCenterHz - oldCenterHz) > halfBwHz * 0.25);

    if (largeShift && oldBandwidthHz > 0.0 && newBandwidthHz > 0.0) {
        // Reproject the still-live image; the history will be cleared next.
        // From AetherSDR SpectrumWidget.cpp:1051 [@0cd4559]
        reprojectWaterfall(oldCenterHz, oldBandwidthHz, newCenterHz, newBandwidthHz);

        // ── NereusSDR divergence: clear history on largeShift to keep the
        //    rewind window coherent with the current band. See plan
        //    §authoring-time #3.
        clearWaterfallHistory();
    } else if (oldBandwidthHz > 0.0 && newBandwidthHz > 0.0) {
        // Small pan/zoom: reproject only — history survives.
        // From AetherSDR SpectrumWidget.cpp:1093 [@0cd4559]
        reprojectWaterfall(oldCenterHz, oldBandwidthHz, newCenterHz, newBandwidthHz);
    }

    applyViewWindow(centerHz, bandwidthHz);
    updateVfoPositions();
#ifdef NEREUS_GPU_SPECTRUM
    // Band-plan strip depends on m_centerHz/m_bandwidthHz — invalidate the
    // static overlay so the strip repositions correctly on freq/zoom changes.
    markOverlayDirty();
#else
    update();
#endif

    // Phase 3G-12: persist zoom level on every bandwidth change so the
    // visible span survives app restarts. Center frequency is not saved
    // here — it's persisted via SliceModel's own save path.
    if (bwChanged) {
        scheduleSettingsSave();
    }

    // Phase 3F Sub-Epic F Tasks 7-10: auto-derive extendedMode from zoom.
    // When the visible bandwidth exceeds the DDC sample rate (operator
    // zoomed a 192 kHz DDC out to e.g. 5 MHz visible), set extended mode
    // so the wideband ADC stream can fill the wings via the Task 11
    // chain. The "off" direction also fires here when the operator
    // zooms back inside the listenable island.
    recomputeExtendedMode();
}

void SpectrumWidget::setCenterFrequency(double centerHz)
{
    if (!qFuzzyCompare(m_centerHz, centerHz)) {
        // Route through setFrequencyRange so the Sub-epic E reproject +
        // largeShift-clear path runs on center-only band jumps too
        // (e.g. MainWindow band-jump path at MainWindow.cpp:2261).
        setFrequencyRange(centerHz, m_bandwidthHz);
    }
}

void SpectrumWidget::setDdcCenterFrequency(double hz)
{
    if (!qFuzzyCompare(m_ddcCenterHz, hz)) {
        m_ddcCenterHz = hz;
        invalidateImdMeasurement();
        if (m_extendedMode) {
            markOverlayDirty();  // the DDC island bounds move
        }
        update();
        // Notify listeners (MainWindow wires this to refresh MaxBin's
        // slice-offset so its scan window follows the slice when the
        // DDC NCO moves without a slice retune).
        emit ddcCenterFrequencyChanged(hz);
    }
}

void SpectrumWidget::setSampleRate(double hz)
{
    if (!qFuzzyCompare(m_sampleRateHz, hz)) {
        m_sampleRateHz = hz;
        invalidateImdMeasurement();
        // The bin width (normalization shift, Hz/bin readout) and the DDC
        // island bounds follow the sample rate.
        markOverlayDirty();
        update();
        // Phase 3F Sub-Epic F Tasks 7-10: sample-rate change rebases the
        // extended-mode derivation (operator may have e.g. switched a
        // radio from 192 kHz to 384 kHz, shrinking the wing).
        recomputeExtendedMode();
    }
}

// 3M-5d follow-up: setters for TX-side bin-frequency context.  See
// visibleBinRange() for usage.  Both are safe to call at any time;
// the MOX branch in visibleBinRange picks them up only while
// m_moxOverlay is true so RX-only operation is unaffected.
void SpectrumWidget::setTxCenterFrequency(double hz)
{
    if (!qFuzzyCompare(m_txCenterHz + 1.0, hz + 1.0)) {
        m_txCenterHz = hz;
        if (m_moxOverlay) {
            update();
        }
    }
}

void SpectrumWidget::setTxSampleRate(double hz)
{
    if (hz > 0.0 && !qFuzzyCompare(m_txSampleRateHz, hz)) {
        m_txSampleRateHz = hz;
        if (m_moxOverlay) {
            update();
        }
    }
}

// R-CW-24: SliceModel::cwShiftHz() for `mode`: CWU listens one pitch below
// the dial, CWL one above, so the baseband filter (centered on the pitch)
// is drawn around the dial, the carrier.
double SpectrumWidget::cwPassbandOffsetHz(DSPMode mode, int pitchHz)
{
    if (mode == DSPMode::CWU) {
        return -static_cast<double>(pitchHz);
    }
    if (mode == DSPMode::CWL) {
        return static_cast<double>(pitchHz);
    }
    return 0.0;
}

double SpectrumWidget::ownPassbandOriginHz() const
{
    return m_vfoHz + cwPassbandOffsetHz(m_txMode, m_cwPitchHz);
}

void SpectrumWidget::setCwPitchHz(int hz)
{
    if (hz == m_cwPitchHz) {
        return;
    }
    m_cwPitchHz = hz;
#ifdef NEREUS_GPU_SPECTRUM
    markOverlayDirty();
#else
    update();
#endif
}

void SpectrumWidget::setFilterOffset(int lowHz, int highHz)
{
    m_filterLowHz = lowHz;
    m_filterHighHz = highHz;
#ifdef NEREUS_GPU_SPECTRUM
    markOverlayDirty();
#else
    update();
#endif
}

// The accepted TX study's carry-over is the historic bare pair. Pill
// numbered values are discarded; unrelated suffixes remain untouched.
void SpectrumWidget::loadTransmitDisplayScale(bool retirePanKeys)
{
    auto& settings = AppSettings::instance();
    bool okRef = false;
    bool okRange = false;
    const QString refKey = QStringLiteral("DisplayTxGridRefLevel");
    const QString rangeKey = QStringLiteral("DisplayTxGridDynamicRange");
    const float ref = settings.value(refKey).toFloat(&okRef);
    const float range = settings.value(rangeKey).toFloat(&okRange);
    m_txRefLevel = okRef && std::isfinite(ref) && ref >= -200.0f && ref <= 200.0f
        ? ref : kPanDefaultTxGridRefLevel;
    m_txDynamicRange = okRange && std::isfinite(range) && range >= 10.0f && range <= 200.0f
        ? range : kPanDefaultTxGridDynamicRange;
    if (!retirePanKeys) { return; }
    for (const QString& base : {refKey, rangeKey}) {
        const QString prefix = base + QLatin1Char('_');
        const QStringList keys = settings.allKeys();
        for (const QString& key : keys) {
            if (!key.startsWith(prefix)) { continue; }
            bool isIndex = false;
            const int index = QStringView(key).mid(prefix.size()).toInt(&isIndex);
            if (isIndex && index >= 0 && key == PanDisplayKeys::panKey(base, index)) {
                // Reuse the existing master retirement rule for canonical
                // closed-pan keys rather than treating arbitrary suffixes
                // as overrides. A pristine load creates no shared keys.
                PanDisplayKeys::writeDefault(base, QString::number(
                    base == refKey ? m_txRefLevel : m_txDynamicRange));
                break;
            }
        }
    }
}

void SpectrumWidget::setTransmitDbmRange(float minDbm, float maxDbm)
{
    applyTransmitDbmRange(minDbm, maxDbm, true);
}

void SpectrumWidget::applyTransmitDbmRange(float minDbm, float maxDbm, bool persist)
{
    if (!std::isfinite(minDbm) || !std::isfinite(maxDbm)) { return; }
    // Same native storage bounds as the named setters and loader. Setup's
    // Min editor stops at Max - 200; endpoint UI bounds do not authorize a
    // 400 dB stored range. Existing menu/strip handlers retain their limits.
    const float ref = qBound(-200.0f, maxDbm, 200.0f);
    const float range = qBound(10.0f, ref - minDbm, 200.0f);
    // GUI-thread reentrancy fence: a setting listener may apply a newer
    // shared pair. The newer edit owns all subsequent state/announcements.
    static quint64 revision = 0;
    const quint64 thisRevision = ++revision;
    const QPointer<SpectrumWidget> sourceGuard(this);
    if (persist) {
        scheduleSettingsSave();
        PanDisplayKeys::writeDefault(QStringLiteral("DisplayTxGridRefLevel"), QString::number(ref));
        if (revision != thisRevision || !sourceGuard) { return; }
        PanDisplayKeys::writeDefault(QStringLiteral("DisplayTxGridDynamicRange"), QString::number(range));
        if (revision != thisRevision || !sourceGuard) { return; }
    }
    std::vector<QPointer<SpectrumWidget>> pans;
    for (SpectrumWidget* pan : spectrumPeaksPans()) { pans.emplace_back(pan); }
    // Set every cache before calling listeners. No old inactive cache can
    // survive a callback that asks another pan to save.
    for (const QPointer<SpectrumWidget>& pan : pans) {
        if (!pan) { continue; }
        pan->m_txRefLevel = ref;
        pan->m_txDynamicRange = range;
        if (pan->m_moxOverlay) {
            pan->m_refLevel = ref;
            pan->m_dynamicRange = range;
        }
    }
    for (const QPointer<SpectrumWidget>& pan : pans) {
        if (revision != thisRevision) { return; }
        if (!pan) { continue; }
        pan->markOverlayDirty();
        pan->update();
        pan->syncDisplaySettingsFromWidget();
        if (revision != thisRevision) { return; }
        if (!pan) { continue; }
        pan->announceDisplaySetting(QStringLiteral("DisplayTxGridRefLevel"));
        if (revision != thisRevision) { return; }
        if (!pan) { continue; }
        pan->announceDisplaySetting(QStringLiteral("DisplayTxGridDynamicRange"));
        if (revision != thisRevision) { return; }
        if (pan) { pan->announceEffectiveWaterfallLevels(); }
    }
}

void SpectrumWidget::setDbmRange(float minDbm, float maxDbm)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    // Task 2: which end moved, for the announcement at the end. Everything
    // between runs as before whether or not either did; callers lean on
    // this setter to redraw and to bring the model back in step.
    const float oldMaxDbm = m_refLevel;
    const float oldMinDbm = m_refLevel - m_dynamicRange;
    m_refLevel = maxDbm;
    m_dynamicRange = maxDbm - minDbm;
    // Same reason as the drag: the scale is cached chrome, the trace is not.
    markOverlayDirty();
    update();
    // Note: callers that invoke setDbmRange deliberately (Copy button, user drag)
    // schedule their own save. The NF-aware grid onNoiseFloorChanged() avoids
    // scheduling saves because it fires at 500ms cadence.

    // Issue #230 fix: when "Use spectrum min/max" is on, the spectrum
    // grid drives the persistent waterfall thresholds — once per
    // grid change, not per render frame.  Mirrors Thetis
    // setWaterfallGainsIfLinkedToSpectrum at console.cs:9098-9101
    // [v2.10.3.13]:
    //     if (m_bWaterfallUseRX1SpectrumMinMax && rx == 1) {
    //         Display.WaterfallLowThreshold  = SetupForm.DisplayGridMin;
    //         Display.WaterfallHighThreshold = SetupForm.DisplayGridMax;
    //     }
    // Approved Scale mode supersedes those persistent writes: the live
    // grid supplies the effective pair, and Manual's saved pair is kept.
    // Task 18: push, so DisplaySettingsModel follows this widget's
    // ref level / dynamic range regardless of which caller (Copy button,
    // NF-aware grid follow, user drag) reached them via this shared
    // setter rather than the individually-named ones below.
    syncDisplaySettingsFromWidget();
    if (!effectiveGuard) { return; }

    // Same fixed epsilon as setRefLevel() / setDynamicRange() below.
    if (std::abs(oldMaxDbm - maxDbm) >= 1e-6f) {
        announceDisplaySetting(QStringLiteral("DisplayGridMax"));
    }
    if (!effectiveGuard) { return; }
    if (std::abs(oldMinDbm - minDbm) >= 1e-6f) {
        announceDisplaySetting(QStringLiteral("DisplayGridMin"));
    }
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

// Display pill plan Task 9. See the header.
void SpectrumWidget::setReceiveDbmRange(float minDbm, float maxDbm)
{
    if (!m_moxOverlay) {
        setDbmRange(minDbm, maxDbm);
        return;
    }
    m_rxRefLevel     = maxDbm;
    m_rxDynamicRange = maxDbm - minDbm;
}

// Display pill plan Task 19: the right-click menu's three values, read
// from the display model (which follows this widget's live range) and the
// CTUN state. setValues() blocks the menu's signals, so this never emits.
void SpectrumWidget::seedOverlayMenu()
{
    if (!m_overlayMenu) { return; }
    m_overlayMenu->setValues(m_displaySettings->refLevel(),
                             m_displaySettings->dynamicRange(),
                             m_ctunEnabled);
}

// 3D Stacked-Trace Spectrum Plan Task 18: named setters for the two
// fields setDbmRange() above has always written directly. Guards use a
// fixed absolute epsilon rather than qFuzzyCompare's shape: near zero,
// qFuzzyCompare's relative tolerance breaks down, and Fill Alpha
// (guarded the same way as these two) legitimately reaches 0.0 -- the
// same hazard applies to any newly-added float guard.
//
// Bounds are each field's WIDEST existing clamp in this file, not the
// popup slider's narrower [-160,20]/[20,160]: Dyn Range matches
// wheelEvent's dBm-strip-scroll block (qBound(10.0f, ..., 200.0f)); Ref
// Level matches the Task 19 Ctrl-drag gesture a few hundred lines below
// (mouseMoveEvent's m_draggingDbmRange branch, via
// clampDbmRangeForBottom's upstream kMinDisplayDbm/kMaxDisplayDbm =
// -180.0f/80.0f), which is wider than the Shift-scroll block's
// qBound(-160.0f, ..., 20.0f) a few lines below that. Found by running
// tst_dbm_range_drag.cpp against an earlier draft that used -160..20
// here: ctrlDragRange_clampsAtMaximum (which drags refLevel to 60.0f)
// went red, because the model-to-widget round trip this task adds
// narrowed 60.0f back down to 20.0f. Same never-narrower-than-any-
// widget-write-path rule as Dyn Range.
// Integration: native editor bounds are now -200..200; reflection of
// already accepted state bypasses this editing applier entirely.
void SpectrumWidget::setRefLevel(float dBm)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    const float clamped = qBound(-200.0f, dBm, 200.0f);
    if (std::abs(m_refLevel - clamped) < 1e-6f) { return; }
    m_refLevel = clamped;
    markOverlayDirty();
    update();
    scheduleSettingsSave();
    ++m_displaySettingsApplyCount;
    syncDisplaySettingsFromWidget();
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

void SpectrumWidget::setDynamicRange(float dB)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    const float clamped = qBound(10.0f, dB, 200.0f);
    if (std::abs(m_dynamicRange - clamped) < 1e-6f) { return; }
    m_dynamicRange = clamped;
    markOverlayDirty();
    update();
    scheduleSettingsSave();
    ++m_displaySettingsApplyCount;
    syncDisplaySettingsFromWidget();
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

// Clamp matches the divider drag in mouseMoveEvent
// (m_spectrumFrac = std::clamp(frac, 0.10f, 0.90f)).
void SpectrumWidget::setSpectrumFrac(float frac)
{
    const float clamped = qBound(0.10f, frac, 0.90f);
    if (std::abs(m_spectrumFrac - clamped) < 1e-6f) { return; }
    m_spectrumFrac = clamped;
    refreshWfTimestampLabel();
    markOverlayDirty();
    update();
    scheduleSettingsSave();
    ++m_displaySettingsApplyCount;
    syncDisplaySettingsFromWidget();
}

void SpectrumWidget::setWfColorScheme(WfColorScheme scheme)
{
    // Task 18: added -- setWfColorGain/setWfBlackLevel already had this
    // guard, this one did not (verified, not assumed).
    if (m_wfColorScheme == scheme) { return; }
    m_wfColorScheme = scheme;
    scheduleSettingsSave();
    update();
    ++m_displaySettingsApplyCount;
    syncDisplaySettingsFromWidget();
}

void SpectrumWidget::setWfColorGain(int gain)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (m_wfColorGain == gain) { return; }
    m_wfColorGain = gain;
    scheduleSettingsSave();
    update();
    ++m_displaySettingsApplyCount;
    syncDisplaySettingsFromWidget();
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

void SpectrumWidget::setWfBlackLevel(int level)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (m_wfBlackLevel == level) { return; }
    m_wfBlackLevel = level;
    scheduleSettingsSave();
    update();
    ++m_displaySettingsApplyCount;
    syncDisplaySettingsFromWidget();
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

// ---- Phase 3G-8 commit 3 setters ----

void SpectrumWidget::setAverageMode(AverageMode m)
{
    // R-IOS-18: route to the split spectrum averaging, as the header
    // promises, whether or not the legacy mode changes (it is Logarithmic
    // from the first load). The renderer reads only m_spectrumAveraging, so
    // without this Reset to Smooth Defaults' "log-recursive averaging" set
    // nothing.
    switch (m) {
    case AverageMode::None:        setSpectrumAveraging(SpectrumAveraging::None); break;
    case AverageMode::Weighted:    setSpectrumAveraging(SpectrumAveraging::Recursive); break;
    case AverageMode::Logarithmic: setSpectrumAveraging(SpectrumAveraging::LogRecursive); break;
    case AverageMode::TimeWindow:  setSpectrumAveraging(SpectrumAveraging::TimeWindow); break;
    case AverageMode::Count:       break;
    }
    if (m_averageMode == m) {
        return;
    }
    m_averageMode = m;
    // Force a fresh baseline for the new mode so a switch doesn't
    // carry stale averager state forward.  Mirrors WDSP analyzer.c:
    // SetDisplayAverageMode at :1854 [v2.10.3.13] which re-init's the
    // av_sum / av_buff accumulators on mode change.
    requestSpectrumAveragingClear();
    scheduleSettingsSave();
    update();
}

// ---- Task 2.1: Detector + Averaging split setters ----
// Ported from Thetis specHPSDR.cs:302-415 [v2.10.3.13].
// RX1 scope dropped — NereusSDR applies as global panadapter default
// with per-pan override via ContainerSettings dialog (3G-6 pattern).

void SpectrumWidget::setSpectrumDetector(SpectrumDetector d)
{
    if (m_spectrumDetector == d) { return; }
    const bool normalizeWas = normalizeActive();
    m_spectrumDetector = d;
    scheduleSettingsSave();
    // The detector decides whether the 1 Hz normalise applies, and the
    // shift moves the dBm labels the overlay caches.
    if (normalizeActive() != normalizeWas) {
        markOverlayDirty();
    }
    update();
    announceDisplaySetting(QStringLiteral("DisplaySpectrumDetector"));
}

void SpectrumWidget::setSpectrumAveraging(SpectrumAveraging a)
{
    if (m_spectrumAveraging == a) { return; }
    m_spectrumAveraging = a;
    // Reset avenger state so mode change doesn't carry stale history.
    // From WDSP analyzer.c:1854 [v2.10.3.13] SetDisplayAverageMode re-init.
    requestSpectrumAveragingClear();
    resetDsrPastAverage();   // the rewound average too
    scheduleSettingsSave();
    update();
    announceDisplaySetting(QStringLiteral("DisplaySpectrumAveraging"));
}

void SpectrumWidget::setWaterfallDetector(SpectrumDetector d)
{
    if (m_waterfallDetector == d) { return; }
    m_waterfallDetector = d;
    scheduleSettingsSave();
    update();
}

void SpectrumWidget::setWaterfallAveraging(SpectrumAveraging a)
{
    if (m_waterfallAveraging == a) { return; }
    m_waterfallAveraging = a;
    // Reset waterfall avenger state on mode change (analyzer.c:1854 [v2.10.3.13]).
    requestWaterfallAveragingClear();
    scheduleSettingsSave();
    update();
    announceDisplaySetting(QStringLiteral("DisplayWaterfallAveraging"));
}

// Static helper: apply the detector bin-reduction policy.
// Reduces the input FFT bin vector to outputBins display pixels.
// From Thetis specHPSDR.cs DetTypePan / DetTypeWF integer codes [v2.10.3.13]
// mapped to detector descriptions. NereusSDR performs bin reduction in
// software since it owns the FFTW3 spectrum computation (not the WDSP
// analyzer's SetDisplayDetectorMode DLL path).
//
// Thetis detTypePan 0=Peak 1=Rosenfell 2=Average 3=Sample 4=RMS
// From specHPSDR.cs:308  [v2.10.3.13]: SpecHPSDRDLL.SetDisplayDetectorMode(disp,0,value)
void SpectrumWidget::applyDetector(const QVector<float>& input,
                                   QVector<float>& output,
                                   SpectrumDetector mode, int outputBins)
{
    if (input.isEmpty() || outputBins <= 0) {
        output.clear();
        return;
    }
    output.resize(outputBins);
    const int inSize = input.size();
    const float ratio = static_cast<float>(inSize) / outputBins;

    for (int j = 0; j < outputBins; ++j) {
        const int firstIn = static_cast<int>(j * ratio);
        const int lastIn  = static_cast<int>((j + 1) * ratio);
        const int lo = qBound(0, firstIn, inSize - 1);
        const int hi = qBound(lo, lastIn - 1, inSize - 1);

        switch (mode) {
        case SpectrumDetector::Rosenfell: {
            // Alternate max/min bins into successive pixels (Thetis "Rosenfell").
            // Even output pixels take max, odd take min.
            float mn = input[lo], mx = input[lo];
            for (int k = lo + 1; k <= hi; ++k) {
                if (input[k] > mx) { mx = input[k]; }
                if (input[k] < mn) { mn = input[k]; }
            }
            output[j] = (j & 1) ? mn : mx;
            break;
        }
        case SpectrumDetector::Average: {
            float sum = 0.0f;
            for (int k = lo; k <= hi; ++k) { sum += input[k]; }
            output[j] = sum / static_cast<float>(hi - lo + 1);
            break;
        }
        case SpectrumDetector::Sample:
            // Take first bin in the window (Thetis "Sample").
            output[j] = input[lo];
            break;
        case SpectrumDetector::RMS: {
            // Root-mean-square (Pan only — Thetis "RMS").
            float sumSq = 0.0f;
            for (int k = lo; k <= hi; ++k) {
                // Input is in dBm; convert to linear power, square, sum.
                const float lin = std::pow(10.0f, input[k] / 10.0f);
                sumSq += lin * lin;
            }
            const float rms = std::sqrt(sumSq / static_cast<float>(hi - lo + 1));
            output[j] = (rms > 0.0f) ? 10.0f * std::log10(rms) : -200.0f;
            break;
        }
        case SpectrumDetector::Peak:
        default: {
            // Take max bin in window (Thetis "Peak").
            float mx = input[lo];
            for (int k = lo + 1; k <= hi; ++k) {
                if (input[k] > mx) { mx = input[k]; }
            }
            output[j] = mx;
            break;
        }
        }
    }
}

// Note: the previous static applyAveraging() helper (in-place exponential
// smoothing on a dBm bin array) was deleted in this commit.  Frame averaging
// is now performed by SpectrumAvenger (verbatim WDSP analyzer.c:464-554
// [v2.10.3.13] port), which operates on linear-power display pixels and
// converts to dB at the end per av_mode.  See updateSpectrumLinear().

void SpectrumWidget::setAverageAlpha(float alpha)
{
    // DEPRECATED — overrides only the spectrum alpha. Kept for callers not
    // yet migrated to the time-constant API. The next setSpectrumAverageTimeMs
    // / FPS change will recompute and overwrite this value.
    alpha = qBound(0.0f, alpha, 1.0f);
    if (qFuzzyCompare(m_spectrumAverageAlpha, alpha)) {
        return;
    }
    m_spectrumAverageAlpha = alpha;
    scheduleSettingsSave();
}

// From Thetis specHPSDR.cs:351-380 [v2.10.3.13] — AvTau / AvTauWF setters
// compute the per-side back-multiplier α via Math.Exp(-1.0 / (frame_rate * tau)).
// We mirror that exactly: τ in seconds, fps from the live display timer.
void SpectrumWidget::recomputeAverageAlphas()
{
    // Live FPS — derived from the display timer's interval. Fall back to 30
    // when the timer hasn't started yet (loadSettings runs before the timer
    // is armed). This matches the fallback used in updateSpectrum().
    const int intervalMs = m_displayTimer.interval();
    const int fps = (intervalMs > 0) ? qMax(1, 1000 / intervalMs) : 30;

    // The formula moved to core/spectrum/DisplayFollowers (iPhone app
    // Task 20) so the Core computes an app's constant the same way.
    m_spectrumAverageAlpha  = averageAlphaForTimeMs(m_spectrumAverageTimeMs, fps);
    m_waterfallAverageAlpha = averageAlphaForTimeMs(m_waterfallAverageTimeMs, fps);
}

int SpectrumWidget::overlayFrameRate() const
{
    if (m_remoteSpectrum && m_remoteFps > 0) {
        return m_remoteFps;
    }
    const int intervalMs = m_displayTimer.interval();
    return (intervalMs > 0) ? qMax(1, 1000 / intervalMs) : 30;
}

void SpectrumWidget::setSpectrumAverageTimeMs(int ms)
{
    ms = clampAverageTimeMs(ms);
    if (m_spectrumAverageTimeMs == ms) {
        return;
    }
    m_spectrumAverageTimeMs = ms;
    recomputeAverageAlphas();
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplaySpectrumAverageTimeMs"));
}

void SpectrumWidget::setWaterfallAverageTimeMs(int ms)
{
    ms = clampAverageTimeMs(ms);
    if (m_waterfallAverageTimeMs == ms) {
        return;
    }
    m_waterfallAverageTimeMs = ms;
    recomputeAverageAlphas();
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayWaterfallAverageTimeMs"));
}

void SpectrumWidget::setPeakHoldEnabled(bool on)
{
    if (m_peakHoldEnabled == on) {
        return;
    }
    m_peakHoldEnabled = on;
    if (!on) {
        m_pxPeakHold.clear();
        if (m_peakHoldDecayTimer) {
            m_peakHoldDecayTimer->stop();
        }
    } else {
        if (!m_peakHoldDecayTimer) {
            m_peakHoldDecayTimer = new QTimer(this);
            m_peakHoldDecayTimer->setSingleShot(false);
            connect(m_peakHoldDecayTimer, &QTimer::timeout, this, [this]() {
                // Decay: reset peak hold to current rendered pixels so fresh
                // peaks start tracking again from "now".  Pixel-space tracker
                // since the spectrum trace renders from m_renderedPixels.
                if (m_peakHoldEnabled) {
                    m_pxPeakHold = m_renderedPixels;
                    update();
                }
            });
        }
        m_peakHoldDecayTimer->start(m_peakHoldDelayMs);
    }
    scheduleSettingsSave();
    update();
    emit peakHoldEnabledChanged(on);
}

void SpectrumWidget::setPeakHoldDelayMs(int ms)
{
    ms = qBound(100, ms, 60000);
    if (m_peakHoldDelayMs == ms) {
        return;
    }
    m_peakHoldDelayMs = ms;
    if (m_peakHoldDecayTimer && m_peakHoldDecayTimer->isActive()) {
        m_peakHoldDecayTimer->start(ms);
    }
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayPeakHoldResetMs"));
}

// Approved per-pan scope supersedes the historical shared scope below.
// ---- Spectrum Peaks: one set of settings for every pan ----
//
// The Spectrum Peaks keys are stored once, not per pan (SpectrumPeaksPage).
// Every SpectrumWidget registers itself so a Setup change reaches every pan
// at once, not just the one Setup is pointed at.

void SpectrumWidget::loadSpectrumPeaksSettings()
{
    const auto read = [this](const QString& base) {
        return PanDisplayKeys::read(base, m_panIndex, perPanShipDefault(base));
    };
    const auto flag = [&read](const char* key) {
        return read(QString::fromLatin1(key)).toString()
            == QStringLiteral("True");
    };

    // Active Peak Hold
    const bool aphOn = flag("DisplayActivePeakHoldEnabled");
    const int aphDur = read(QStringLiteral("DisplayActivePeakHoldDurationMs")).toInt();
    const double aphDrop = read(QStringLiteral("DisplayActivePeakHoldDropDbPerSec")).toDouble();
    m_activePeakHold.setDurationMs(qBound(100, aphDur, 60000));
    m_activePeakHold.setDropDbPerSec(qBound(0.1, static_cast<double>(aphDrop), 120.0));
    m_activePeakHold.setFill(flag("DisplayActivePeakHoldFill"));
    m_activePeakHold.setOnTx(flag("DisplayActivePeakHoldOnTx"));
    if (aphOn != m_activePeakHold.enabled()) {
        // As setActivePeakHoldEnabled: off empties the trace, on starts it
        // afresh (Thetis display.cs:460-470 [v2.10.3.15]).
        m_activePeakHold.setEnabled(aphOn);
        m_activePeakHold.clear();
    }
    // NereusSDR-original — distinct peak trace colour so it stays visible
    // when the data-line colour is changed (e.g. Smooth Defaults paints
    // the live trace pure white). Default gold (#FFD700FF).
    m_activePeakHoldColor = ColorSwatchButton::colorFromHex(
        read(QStringLiteral("DisplayActivePeakHoldColor")).toString());

    // Peak Blobs — NereusSDR ships disabled by default (deviation from
    // Thetis Display.cs:4395 [v2.10.3.13] m_bPeakBlobMaximums = true).
    const bool blobOn = flag("DisplayPeakBlobsEnabled");
    const int blobCount = read(QStringLiteral("DisplayPeakBlobsCount")).toInt();
    const int blobHoldMs = read(QStringLiteral("DisplayPeakBlobsHoldMs")).toInt();
    const double blobFall = read(QStringLiteral("DisplayPeakBlobsFallDbPerSec")).toDouble();
    m_peakBlobs.setCount(qMax(1, blobCount));
    m_peakBlobs.setInsideFilterOnly(flag("DisplayPeakBlobsInsideFilterOnly"));
    m_peakBlobs.setHoldEnabled(flag("DisplayPeakBlobsHoldEnabled"));
    m_peakBlobs.setHoldMs(blobHoldMs);
    m_peakBlobs.setHoldDrop(flag("DisplayPeakBlobsHoldDrop"));
    m_peakBlobs.setFallDbPerSec(static_cast<double>(blobFall));
    if (blobOn != m_peakBlobs.enabled()) {
        m_peakBlobs.setEnabled(blobOn);
    }

    // Persisted format is "#RRGGBBAA" via ColorSwatchButton::colorToHex;
    // use the matching colorFromHex helper so alpha lands correctly.
    const QColor blobColor = ColorSwatchButton::colorFromHex(
        read(QStringLiteral("DisplayPeakBlobColor")).toString());
    if (blobColor != m_peakBlobColor) {
        m_peakBlobColor = blobColor;
        m_blobMarkerPixmap = QPixmap();   // rebuilt at the next paint
    }
    m_peakBlobTextColor = ColorSwatchButton::colorFromHex(
        read(QStringLiteral("DisplayPeakBlobTextColor")).toString());
}

void SpectrumWidget::reloadSpectrumPeaksSettings()
{
    loadSpectrumPeaksSettings();
    markOverlayDirty();
    update();
}

void SpectrumWidget::reloadSpectrumPeaksSettingsOnAllPans()
{
    for (SpectrumWidget* pan : spectrumPeaksPans()) {
        pan->reloadSpectrumPeaksSettings();
    }
}

// R-IOS-18: the display settings stored once for every pan (spectrum
// overlays, normalize, the peak value readout, the grid's noise-floor
// tracking, the band plan text size). A change on one pan, from Setup or
// anywhere else, goes to every other pan, so no pan keeps an old value and
// writes it back on its next save. The setters return early on an equal
// value, which ends the fan-out.
void SpectrumWidget::shareWithOtherPans(const std::function<void(SpectrumWidget*)>& apply)
{
    const std::vector<SpectrumWidget*> pans = spectrumPeaksPans();
    for (SpectrumWidget* pan : pans) {
        if (pan != this) {
            apply(pan);
        }
    }
}

// ---- Active Peak Hold trace setters (Task 2.5) ----
// From Thetis display.cs m_bActivePeakHold / groupBoxTS21 [v2.10.3.13].

void SpectrumWidget::setActivePeakHoldEnabled(bool on)
{
    if (m_activePeakHold.enabled() == on) { return; }
    m_activePeakHold.setEnabled(on);
    // Off empties the trace; on starts it afresh, as Thetis's setter does
    // (display.cs:460-470 [v2.10.3.15]:
    //   if (m_bSpectralPeakHoldRX1) { ResetSpectrumPeaks(1); }).
    m_activePeakHold.clear();
    // Force GPU overlay rebuild now — the per-frame nudge in updateSpectrum()
    // only fires once spectrum frames arrive, leaving a stale overlay between
    // the toggle and the next frame.  markOverlayDirty() is guarded for
    // CPU-only builds (Linux without NEREUS_GPU_SPECTRUM).
    markOverlayDirty();
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayActivePeakHoldEnabled"));
}

void SpectrumWidget::setActivePeakHoldDurationMs(int ms)
{
    ms = qBound(100, ms, 60000);
    if (m_activePeakHold.durationMs() == ms) { return; }
    m_activePeakHold.setDurationMs(ms);
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayActivePeakHoldDurationMs"));
}

void SpectrumWidget::setActivePeakHoldDropDbPerSec(double r)
{
    r = qBound(0.1, r, 120.0);
    if (qFuzzyCompare(m_activePeakHold.dropDbPerSec(), r)) { return; }
    m_activePeakHold.setDropDbPerSec(r);
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayActivePeakHoldDropDbPerSec"));
}

void SpectrumWidget::setActivePeakHoldFill(bool on)
{
    if (m_activePeakHold.fill() == on) { return; }
    m_activePeakHold.setFill(on);
    update();
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayActivePeakHoldFill"));
}

void SpectrumWidget::setActivePeakHoldOnTx(bool on)
{
    if (m_activePeakHold.onTx() == on) { return; }
    m_activePeakHold.setOnTx(on);
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayActivePeakHoldOnTx"));
}

void SpectrumWidget::setActivePeakHoldTxActive(bool tx)
{
    m_activePeakHold.setTxActive(tx);
}

void SpectrumWidget::setActivePeakHoldColor(const QColor& c)
{
    if (m_activePeakHoldColor == c) { return; }
    m_activePeakHoldColor = c;
    // Force GPU overlay rebuild so the new colour shows immediately.
    markOverlayDirty();
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayActivePeakHoldColor"));
}

// ---- Peak Blobs (Task 2.6) ----
// From Thetis display.cs:4395-4714 [v2.10.3.13]

void SpectrumWidget::setPeakBlobsEnabled(bool e)
{
    if (m_peakBlobs.enabled() == e) { return; }
    m_peakBlobs.setEnabled(e);
    // Force GPU overlay rebuild now (see setActivePeakHoldEnabled comment).
    markOverlayDirty();
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayPeakBlobsEnabled"));
}

void SpectrumWidget::setPeakBlobsCount(int n)
{
    n = qMax(1, n);
    if (m_peakBlobs.count() == n) { return; }
    m_peakBlobs.setCount(n);
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayPeakBlobsCount"));
}

void SpectrumWidget::setPeakBlobsInsideFilterOnly(bool i)
{
    if (m_peakBlobs.insideOnly() == i) { return; }
    m_peakBlobs.setInsideFilterOnly(i);
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayPeakBlobsInsideFilterOnly"));
}

void SpectrumWidget::setPeakBlobsHoldEnabled(bool h)
{
    if (m_peakBlobs.holdEnabled() == h) { return; }
    m_peakBlobs.setHoldEnabled(h);
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayPeakBlobsHoldEnabled"));
}

void SpectrumWidget::setPeakBlobsHoldMs(int ms)
{
    if (m_peakBlobs.holdMs() == ms) { return; }
    m_peakBlobs.setHoldMs(ms);
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayPeakBlobsHoldMs"));
}

void SpectrumWidget::setPeakBlobsHoldDrop(bool d)
{
    if (m_peakBlobs.holdDrop() == d) { return; }
    m_peakBlobs.setHoldDrop(d);
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayPeakBlobsHoldDrop"));
}

void SpectrumWidget::setPeakBlobsFallDbPerSec(double r)
{
    if (qFuzzyCompare(m_peakBlobs.fallDbPerSec(), r)) { return; }
    m_peakBlobs.setFallDbPerSec(r);
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayPeakBlobsFallDbPerSec"));
}

void SpectrumWidget::setPeakBlobColor(const QColor& c)
{
    if (m_peakBlobColor == c) { return; }
    m_peakBlobColor = c;
    rebuildBlobMarkerPixmap();
    update();
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayPeakBlobColor"));
}

void SpectrumWidget::rebuildBlobMarkerPixmap()
{
    // 2026-05-26 KG4VCF perf polish: bake the blob marker (a small
    // unfilled ellipse, 1 px stroke, radius 3 in logical pixels)
    // into a QPixmap once.  paintPeakBlobs drawPixmap()'s this at
    // each blob position instead of calling QPainter::drawEllipse.
    //
    // Why: drawEllipse routes through QRasterPaintEnginePrivate::
    // rasterize -> blend_color_generic -> QLatch::waitInternal, which
    // dispatches span-blend work to QThreadPool::globalInstance()
    // and waits.  Under build-load contention those pool workers
    // (DEFAULT QoS) get starved and the main thread sits in
    // __ulock_wait2.  Profile showed 88 samples / 8 s of main-thread
    // time stuck there from just our blob ellipses.  A pixmap blit
    // is a tight memcpy + alpha-blend that doesn't enter the parallel
    // raster path at all.
    //
    // Size: 8x8 logical pixels (radius 3 + 1 px stroke margin + 1 px
    // safety).  Drawn with the current device pixel ratio so we get
    // crisp rendering on Retina without aliasing.
    const qreal dpr = devicePixelRatioF();
    const int side = 8;  // logical pixels
    m_blobMarkerPixmap = QPixmap(side * dpr, side * dpr);
    m_blobMarkerPixmap.setDevicePixelRatio(dpr);
    m_blobMarkerPixmap.fill(Qt::transparent);
    QPainter pm(&m_blobMarkerPixmap);
    pm.setRenderHint(QPainter::Antialiasing, true);
    pm.setPen(QPen(m_peakBlobColor, 1));
    pm.setBrush(Qt::NoBrush);
    // Center at (side/2, side/2), radius 3.
    pm.drawEllipse(QPointF(side / 2.0, side / 2.0), 3.0, 3.0);
}

void SpectrumWidget::setPeakBlobTextColor(const QColor& c)
{
    if (m_peakBlobTextColor == c) { return; }
    m_peakBlobTextColor = c;
    update();
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayPeakBlobTextColor"));
}

void SpectrumWidget::setPanFillEnabled(bool on)
{
    // Task 18: guard already present (verified, not assumed) -- left as-is.
    if (m_panFill == on) {
        return;
    }
    m_panFill = on;
    scheduleSettingsSave();
    update();  // vertex gen is next frame; render pass checks m_panFill
    ++m_displaySettingsApplyCount;
    syncDisplaySettingsFromWidget();
}

void SpectrumWidget::setFillAlpha(float a)
{
    a = qBound(0.0f, a, 1.0f);
    // Task 18: guard already present (verified, not assumed) -- left as-is.
    if (qFuzzyCompare(m_fillAlpha, a)) {
        return;
    }
    m_fillAlpha = a;
    scheduleSettingsSave();
    update();
    ++m_displaySettingsApplyCount;
    syncDisplaySettingsFromWidget();
}

void SpectrumWidget::setLineWidth(float w)
{
    // 0.1 to 5 px in tenths (ControlRanges::kDisplayLineWidth*, from Thetis
    // udDisplayLineWidth).
    w = static_cast<float>(ControlRanges::displayLineWidthPx(
        ControlRanges::displayLineWidthTenths(w)));
    if (qFuzzyCompare(m_lineWidth, w)) {
        return;
    }
    m_lineWidth = w;
    scheduleSettingsSave();
    // The QPainter path strokes a pen of this width; the GPU path draws
    // the trace as a ribbon of this width (SpectrumTraceRibbon.h).
    update();
    announceDisplaySetting(QStringLiteral("DisplayLineWidth"));
}

void SpectrumWidget::setGradientEnabled(bool on)
{
    if (m_gradientEnabled == on) {
        return;
    }
    m_gradientEnabled = on;
    scheduleSettingsSave();
    update();  // vertex gen next frame picks flat vs heatmap colours
    announceDisplaySetting(QStringLiteral("DisplayGradientEnabled"));
}

void SpectrumWidget::setDbmCalOffset(float db)
{
    db = clampCalibrationOffsetDb(db);
    if (qFuzzyCompare(m_dbmCalOffset, db)) {
        return;
    }
    m_dbmCalOffset = db;
    scheduleSettingsSave();
    markOverlayDirty();  // dBm scale strip labels shift
    // 2026-05-22 calibration fix: ensure FFT vertex VBO re-runs so the
    // updated m_dbmCalOffset reaches the rendered trace position, not just
    // the axis labels.  FFT data delivery normally triggers update() on its
    // own, but this guards against the case where the cal pushes before any
    // FFT frame has arrived (e.g. controller attaches before connection).
    update();
    announceDisplaySetting(QStringLiteral("DisplayCalOffset"));
}

// Display pill plan Task 8. The station's receive offset, its own term
// beside the operator's Cal Offset above: it was written into
// m_dbmCalOffset with every frame, which erased the operator's value and
// had the save store the station's. No save and no announcement here: this
// is not a setting of the pan.
void SpectrumWidget::setStationCalOffsetDb(float db)
{
    // Every level this pan draws takes this term: a value that is not a
    // number would blank the trace and the waterfall.
    if (!std::isfinite(db)) {
        qCWarning(lcSpectrum) << "SpectrumWidget: station calibration offset is not finite, ignored:"
                              << db;
        return;
    }
    if (qFuzzyCompare(1.0f + m_stationCalOffsetDb, 1.0f + db)) {
        return;
    }
    m_stationCalOffsetDb = db;
    markOverlayDirty();  // dBm scale strip labels shift
    // As setDbmCalOffset: the offset may arrive before any FFT frame.
    update();
}

void SpectrumWidget::setFillColor(const QColor& c)
{
    if (!c.isValid() || m_fillColor == c) {
        return;
    }
    m_fillColor = c;
    scheduleSettingsSave();
    update();
    announceDisplaySetting(QStringLiteral("DisplayFillColor"));
}

// ---- Display pill plan Task 5: trace colour and spectrum background ----

// From AetherSDR src/gui/SpectrumWidget.cpp:4135-4141 [@1e0718ad]
// NereusSDR, based on AetherSDR: saved per pan through the coalesced save
// under DisplayTraceColor (AetherSDR: DisplayFftLineColor, at once).
void SpectrumWidget::setTraceColor(const QColor& c)
{
    if (!c.isValid() || m_traceColor == c) {
        return;
    }
    m_traceColor = c;
    scheduleSettingsSave();
    update();
    announceDisplaySetting(QStringLiteral("DisplayTraceColor"));
}

// NereusSDR: Off hides the background and keeps what was chosen (S6). The
// picture is held in memory only while it can be drawn.
void SpectrumWidget::setBackgroundEnabled(bool on)
{
    if (m_bgEnabled == on) {
        return;
    }
    m_bgEnabled = on;
    reloadBackgroundImage();
    scheduleSettingsSave();
    markBackgroundDirty();
    announceDisplaySetting(QStringLiteral("DisplayBackgroundEnabled"));
}

// From AetherSDR src/gui/SpectrumWidget.cpp:11099-11115 [@1e0718ad]
// (setBackgroundImage). NereusSDR, based on AetherSDR: the path is saved
// here, per pan, and a file that cannot be read is reported through the
// widget's log category.
void SpectrumWidget::setBackgroundImagePath(const QString& path)
{
    if (m_bgImagePath == path) {
        return;
    }
    m_bgImagePath = path;
    reloadBackgroundImage();
    scheduleSettingsSave();
    markBackgroundDirty();
    announceDisplaySetting(QStringLiteral("DisplayBackgroundImage"));
}

// From AetherSDR src/gui/SpectrumWidget.h:437 [@1e0718ad]
void SpectrumWidget::setBackgroundOpacity(int pct)
{
    const int clamped = std::clamp(pct, kBackgroundOpacityMin, kBackgroundOpacityMax);
    if (m_bgOpacity == clamped) {
        return;
    }
    m_bgOpacity = clamped;
    scheduleSettingsSave();
    markBackgroundDirty();
    announceDisplaySetting(QStringLiteral("DisplayBackgroundOpacity"));
}

// From AetherSDR src/gui/SpectrumWidget.cpp:11117-11125 [@1e0718ad]
// NereusSDR, based on AetherSDR: the colour is taken without its alpha
// (AetherSDR drops it when it saves the colour's name); how much of the
// picture shows through is the opacity's job.
void SpectrumWidget::setBackgroundFillColor(const QColor& c)
{
    if (!c.isValid()) {
        return;
    }
    QColor opaque = c;
    opaque.setAlpha(255);
    if (opaque == m_bgFillColor) {
        return;
    }
    m_bgFillColor = opaque;
    scheduleSettingsSave();
    markBackgroundDirty();
    announceDisplaySetting(QStringLiteral("DisplayBackgroundColor"));
}

// NereusSDR (container item parity Task 42): a web image item's picture.
// Not a setting: nothing is saved or announced.
void SpectrumWidget::setBackgroundImageOverride(const QImage& image)
{
    if (image.isNull() && m_bgOverride.isNull()) {
        return;
    }
    if (!image.isNull() && !m_bgOverride.isNull()
        && image.cacheKey() == m_bgOverride.cacheKey()) {
        return;
    }
    m_bgOverride = image;
    m_bgScaled = {};
    m_bgScaledSize = {};
    markBackgroundDirty();
}

// From AetherSDR src/gui/SpectrumWidget.cpp:11101-11113 [@1e0718ad]
void SpectrumWidget::reloadBackgroundImage()
{
    m_bgScaled = {};
    m_bgScaledSize = {};
    if (!m_bgEnabled || m_bgImagePath.isEmpty()) {
        m_bgImage = {};
        return;
    }
    m_bgImage = QImage(m_bgImagePath);
    if (m_bgImage.isNull()) {
        qCWarning(lcSpectrum) << "SpectrumWidget: failed to load background image:"
                              << m_bgImagePath;
    }
}

void SpectrumWidget::markBackgroundDirty()
{
#ifdef NEREUS_GPU_SPECTRUM
    m_bgLayerDirty = true;
#endif
    update();
}

// The 3D spectrum is an opaque surface with its own backdrop, so only the
// 2D spectrum takes the background.
bool SpectrumWidget::drawsSpectrumBackground() const
{
    return (m_bgEnabled || !m_bgOverride.isNull())
        && m_spectrumRenderMode != SpectrumRenderMode::Mode3D;
}

// From AetherSDR src/gui/SpectrumWidget.cpp:14790-14804 [@1e0718ad]
// NereusSDR, based on AetherSDR: the picture is scaled to the painter's
// device pixels, not its logical size, so it is sharp on a HiDPI screen.
void SpectrumWidget::paintSpectrumBackground(QPainter& p, const QRect& specRect)
{
    if (specRect.isEmpty()) {
        return;
    }
    // Composition z-order: bg fill → bg image → grid → FFT trace.
    p.fillRect(specRect, m_bgFillColor);
    // Task 42: a web image's picture takes the chosen picture's place.
    const bool overridden = !m_bgOverride.isNull();
    const QImage& picture = overridden ? m_bgOverride : m_bgImage;
    if (!picture.isNull()) {
        const qreal dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
        const QSize target(qMax(1, qRound(specRect.width() * dpr)),
                           qMax(1, qRound(specRect.height() * dpr)));
        if (m_bgScaledSize != target) {
            QImage expanded = picture.scaled(target,
                Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            int cx = (expanded.width()  - target.width())  / 2;
            int cy = (expanded.height() - target.height()) / 2;
            m_bgScaled = expanded.copy(cx, cy, target.width(), target.height());
            m_bgScaled.setDevicePixelRatio(dpr);
            m_bgScaledSize = target;
        }
        const qreal oldOpacity = p.opacity();
        // With the background off only the web image is drawn, at full
        // strength, as Thetis shows it.
        p.setOpacity(overridden && !m_bgEnabled ? 1.0 : 1.0 - m_bgOpacity / 100.0);
        p.drawImage(specRect.topLeft(), m_bgScaled);
        p.setOpacity(oldOpacity);
    }
}

// ---- Task 2.3: Spectrum text overlay setters ----

// (setShowMHzOnCursor retired in 2026-05 — cursor format unified to always
// MHz; the Setup checkbox now drives m_showCursorFreq for visibility.)

// From Thetis setup.cs:7061 [v2.10.3.13] lblDisplayBinWidth.Text.
void SpectrumWidget::setShowBinWidth(bool on)
{
    if (m_showBinWidth == on) { return; }
    m_showBinWidth = on;
    markOverlayDirty();
    update();
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayShowBinWidth"));
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
}

double SpectrumWidget::binWidthHz() const
{
    // Bin width = sample rate / FFT size.  Plain divide; no factor of 2.
    // From Thetis setup.cs:16151 [v2.10.3.13]:
    //   bin_width = SampleRateRX1 / GetSpecRX(0).FFTSize
    // The legacy * 2 multiplier (preserved through 1A.4 as a "suspicious
    // math" follow-up) was a pre-1A.4 bug that returned half the actual
    // bin width.  Phase 2 source-first port drops it.  m_fullLinearBins
    // is sized to the full FFT (matches FFTEngine::fftSize()).
    // Parity Task 17 (R-R3-01/R-R3-08): a remote pan has no local bins;
    // its FFT runs on the Core at the size the Core granted.
    const int fftSz = (m_remoteSpectrum && m_remoteFftSize > 0) ? m_remoteFftSize
        : (m_fullLinearBins.isEmpty() ? 4096 : m_fullLinearBins.size());
    if (fftSz <= 0 || m_sampleRateHz <= 0.0) { return 0.0; }
    return m_sampleRateHz / fftSz;
}

// formatCursorFreq — always MHz format (4 decimal places, e.g. "14.2700 MHz").
// Earlier integer-Hz alternative dropped to unify with the SpectrumOverlayPanel
// "Cursor Freq" button: both UI surfaces now drive a single visibility flag
// (m_showCursorFreq), the format is fixed.
QString SpectrumWidget::formatCursorFreq(double hz) const
{
    return QString::number(hz / 1.0e6, 'f', 4) + QStringLiteral(" MHz");
}

// From Thetis display.cs:2304 [v2.10.3.13] m_bShowNoiseFloorDBM.
void SpectrumWidget::setShowNoiseFloor(bool on)
{
    if (m_showNoiseFloor == on) { return; }
    m_showNoiseFloor = on;
    // markOverlayDirty() invalidates the GPU overlay cache so the line/text
    // appears (or disappears) on toggle change.  Bare update() alone wasn't
    // sufficient: the GPU path's renderGpuFrame only re-runs the overlay
    // build block when m_overlayStaticDirty is set, so toggling NF without
    // the dirty mark left the cached overlay stale.
    markOverlayDirty();
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayShowNoiseFloor"));
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
}

void SpectrumWidget::setShowNoiseFloorPosition(OverlayPosition pos)
{
    if (m_noiseFloorPosition == pos) { return; }
    m_noiseFloorPosition = pos;
    if (m_showNoiseFloor) { markOverlayDirty(); }
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayShowNoiseFloorPosition"));
}

// From Thetis display.cs:5763-5773 [v2.10.3.13] _fNFshiftDBM setter:
//   if (t < -12f) t = -12f;
//   if (t > 12f) t = 12f;
//   _fNFshiftDBM = t;
void SpectrumWidget::setNFShiftDbm(float db)
{
    const float clamped = NoiseFloorFollower::clampShiftDb(db);
    if (m_nfShiftDbm == clamped) { return; }
    m_nfShiftDbm = clamped;
    if (m_showNoiseFloor) { markOverlayDirty(); }
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayNoiseFloorShiftDb"));
}

void SpectrumWidget::setNoiseFloorColor(const QColor& c)
{
    if (!c.isValid() || m_noiseFloorColor == c) { return; }
    m_noiseFloorColor = c;
    if (m_showNoiseFloor) { markOverlayDirty(); }
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayNoiseFloorColor"));
}

void SpectrumWidget::setNoiseFloorTextColor(const QColor& c)
{
    if (!c.isValid() || m_noiseFloorTextColor == c) { return; }
    m_noiseFloorTextColor = c;
    if (m_showNoiseFloor) { markOverlayDirty(); }
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayNoiseFloorTextColor"));
}

void SpectrumWidget::setNoiseFloorFastColor(const QColor& c)
{
    if (!c.isValid() || m_noiseFloorFastColor == c) { return; }
    m_noiseFloorFastColor = c;
    if (m_showNoiseFloor && m_noiseFloor.fastAttack()) { markOverlayDirty(); }
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayNoiseFloorFastColor"));
}

void SpectrumWidget::setNoiseFloorLineWidth(float w)
{
    const float clamped = qBound(1.0f, w, 5.0f);
    if (m_noiseFloorLineWidth == clamped) { return; }
    m_noiseFloorLineWidth = clamped;
    if (m_showNoiseFloor) { markOverlayDirty(); }
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayNoiseFloorLineWidth"));
}

// From Thetis display.cs:917-927 [v2.10.3.13] FastAttackNoiseFloorRX1 setter,
// now in core/spectrum/DisplayFollowers (NoiseFloorFollower::setFastAttack),
// which stamps the trigger time on every call.
void SpectrumWidget::setNoiseFloorFastAttack(bool on)
{
    applyNoiseFloorFastAttack(on, NoiseFloorFollower::kFastAttackMinMs);
}

void SpectrumWidget::applyNoiseFloorFastAttack(bool on, qint64 minMs)
{
    // Thetis's FastAttackNoiseFloorRX1 setter clears the good flag on any
    // set (display.cs:925-934 [v2.10.3.15]): m_bNoiseFloorGoodRX1 = false;
    m_gridFollowNfGood = false;
    if (!m_noiseFloor.setFastAttack(on, displayNowMs(), minMs)) { return; }
    if (m_showNoiseFloor) { markOverlayDirty(); }
}

qint64 SpectrumWidget::displayNowMs() const
{
    return m_displayClockForTest ? m_displayClockForTest()
                                 : QDateTime::currentMSecsSinceEpoch();
}

void SpectrumWidget::setLocalFftShape(int fftSize, int decimation, double sampleRateHz)
{
    m_localFftSize = fftSize;
    m_localFftDecimation = decimation;
    m_localFftSampleRateHz = sampleRateHz;
}

void SpectrumWidget::setRemoteDecimation(int decimation)
{
    m_remoteDecimation = std::max(1, decimation);
}

qint64 SpectrumWidget::moxHoldLengthMs() const
{
    // Display pill plan Task 15 (design 5.6): a pan a Core feeds holds for
    // the Core's FFT, not this window's own (idle) engine. It is such a pan
    // while it has a granted size, which clearRemoteSpectrum() takes away.
    // The local shape is kept apart (setLocalFftShape) because MainWindow
    // resets it at every refresh.
    if (remoteGrantedFftSize() > 0) {
        return NereusSDR::moxHoldLengthMs(m_remoteFftSize, m_remoteDecimation,
                                          m_remoteCapture.sourceSampleRateHz);
    }
    // A shape that is not usable (none given yet) gives kMoxHoldMinMs.
    return NereusSDR::moxHoldLengthMs(m_localFftSize, m_localFftDecimation,
                                      m_localFftSampleRateHz);
}

// Display pill plan Task 13 (design 5.3 to 5.5, 5.9).
void SpectrumWidget::setDisplayKeyed(bool keyed, qint64 holdLengthMs, int bandKey)
{
    if (m_displayKeyed == keyed) { return; }
    m_displayKeyed = keyed;
    // Either edge: the window has purged its FFT input, so the row the
    // waterfall ticker holds is from before the edge. It is not drawn again
    // (onWaterfallTick has the cites).
    m_pendingWfPixelsStaleSinceKeyEdge = true;
    // Screen-thread plan Task 15: a frame that arrived before this edge is
    // from before it, however late its reduction comes back.
    ++m_localReductionEpoch;
    if (keyed) {
        // The run level is kept for the band, not reset.
        // From Thetis display.cs:7682-7685 [v2.10.3.15]:
        //   if (!local_mox)
        //   {
        //       updateWaterfallAgcCache(rx, false, rx == 1 ? _RX1waterfallPreviousMinValue : _RX2waterfallPreviousMinValue);
        //   }
        // Thetis writes its cache on every receive row. The level cannot
        // move between the last receive row and this edge, so saving it
        // here keeps the same value.
        if (const std::optional<float> level = m_wfLevels.agcRunLevel()) {
            m_agcRunLevelByBand.insert(bandKey, *level);
        }
        // A re-key inside the hold ends the hold and keeps the level; the
        // next un-key starts a fresh one (design 5.5 step 5).
        m_wfLevels.cancelHold();
        // NereusSDR, based on Thetis display.cs:7651 [v2.10.3.15]:
        //   if (!local_mox && !bIgnoreAgc)
        // Thetis stops the AGC of the receiver that transmits. NereusSDR
        // stops it on every pan of the window, because every pan's receiver
        // hears the transmitter.
        m_wfLevels.setKeyed(true);
    } else {
        m_wfLevels.setKeyed(false);
        // From Thetis display.cs:1585 [v2.10.3.15] (Display.MOX):
        //   _RX1waterfallPreviousMinValue = getWaterfallCachedPreviousMinOrFloor(1, rx1WillBeTx);
        // The level saved for the band the pan is on now, or the restart
        // floor when that band has none (a band changed while keyed).
        const auto saved = m_agcRunLevelByBand.constFind(bandKey);
        m_wfLevels.restoreAgcRunLevel(saved != m_agcRunLevelByBand.constEnd()
                                          ? std::optional<float>(*saved)
                                          : std::nullopt);
        // NereusSDR, based on Thetis display.cs:7640-7651 [v2.10.3.15]
        // (bIgnoreAgc) and display.cs:5912 [v2.10.3.15] (the settle time):
        // Thetis delays its AGC for one fill time and lets the noise-floor
        // fast attack ride out the rest. NereusSDR takes no estimate from
        // any row inside one hold of holdLengthMs, because those rows still
        // carry the transmission while the purged FFT input refills.
        m_wfLevels.beginHold(holdLengthMs, displayNowMs());
    }
    // From Thetis display.cs:884-891 [v2.10.3.15] (resetPeaksAndNoise, which
    // PurgeBuffers runs on a MOX edge through clearBuffers):
    //   if (rx == 1)
    //   {
    //       FastAttackNoiseFloorRX1 = true;
    //   }
    // Either edge. NereusSDR, based on Thetis: it reaches every pan, and
    // its minimum is the pan's hold length, so the fast attack and the hold
    // are one length (NoiseFloorFollower::setFastAttack).
    applyNoiseFloorFastAttack(true, holdLengthMs);
    emit displayKeyedChanged(keyed);
}

// Source-first port of Thetis processNoiseFloor — display.cs:5866-5912 [v2.10.3.13],
// now in core/spectrum/DisplayFollowers (NoiseFloorFollower::process) so the
// Core runs the same estimate for an app's display.
void SpectrumWidget::noteRemoteTraceWarmUp(const DisplayCodecFrame& frame)
{
    // The Core averages each frame it sends and no other
    // (SpectrumEndpoint::consume paces before it reduces), and a configure
    // starts the encoder sequence again at 0, so the frame with sequence n
    // is the (n + 1)th the average has taken since the context started. In
    // the recursive modes each takes alpha of the starting value's share
    // away; the alpha is the one this pan asks for (setAveragingFor in
    // RemoteMediaController: averageAlphaForTimeMs at the Core's rate),
    // and the mode the integer this pan asks for (requestFor's plane()).
    if (frame.traceCarried) {
        // NSDC v2: the trace is the last decoded one, carried into a frame
        // whose own trace part was lost, so it is not the Core's average at
        // this frame's sequence and the start's share cannot be taken out
        // of it. Inside the warm-up the pan holds for this frame and keeps
        // the share of the last fresh trace. A pan whose floor has no
        // estimate yet holds too, in any mode: after a context change the
        // decoder has no trace to carry and fills the bottom of the codec
        // range, which would seed the floor there. Otherwise it measures
        // the trace as any other frame's.
        if (m_remoteTraceStartShare > 0.0 || !m_noiseFloor.seeded()) {
            m_noiseFloorMeasurement.fill(std::numeric_limits<float>::quiet_NaN(),
                                         frame.traceDbm.size());
            m_noiseFloorMeasurementFresh = true;
        }
        return;
    }
    const int mode = static_cast<int>(m_spectrumAveraging);
    if (m_remoteTraceStartShareAtContext <= 0.0 || (mode != 1 && mode != 3)) {
        m_remoteTraceStartShare = 0.0;
        return;
    }
    const int fps = std::max(1, m_remoteFps > 0 ? m_remoteFps : overlayFrameRate());
    const double alpha = static_cast<double>(averageAlphaForTimeMs(m_spectrumAverageTimeMs, fps));
    const double share = m_remoteTraceStartShareAtContext
        * std::pow(std::clamp(alpha, 0.0, 1.0), static_cast<double>(frame.encoderSequence) + 1.0);
    m_remoteTraceStartShare = share > SpectrumAvenger::kWarmSeedShare ? share : 0.0;
    if (m_remoteTraceStartShare <= 0.0) {
        return;
    }
    // Holding: no pixel is a measurement, so the follower keeps what it has.
    const QVector<float>& trace = frame.traceDbm;
    m_noiseFloorMeasurement.fill(std::numeric_limits<float>::quiet_NaN(), trace.size());
    m_noiseFloorMeasurementFresh = true;
    if (mode != 3 || !m_remoteTraceTakeStartOut) {
        // Mode 1 averages linear power before the Core's scale, which the
        // pan does not know, so the start cannot be taken out exactly.
        return;
    }
    // At Log Recursive the trace is s * start + (1 - s) * (the frames'
    // weighted mean), in the dBm the Core sends (SpectrumAvenger::unseededDb
    // on the Core's side). A pixel the codec clamped to the bottom of its
    // range is no measurement, nor is one the undoing puts above the top
    // (a picture whose trace average had not started again after all).
    const double minDbm = static_cast<double>(frame.context.minDbm);
    const double maxDbm = static_cast<double>(frame.context.maxDbm);
    const double halfStep = 0.5 * (maxDbm - minDbm) / 255.0;
    // NereusSDR, not in Thetis: the codec rounds each pixel to the nearest
    // of 256 levels, up to half a step out, and taking the start out
    // divides that by (1 - s): at 650 ms and 30 fps the first frame's
    // s is 0.95, which makes a third of a dB six. The pan holds until the
    // rounding can move an undone pixel by at most this much.
    constexpr double kMostUndoneRoundingDb = 1.0;
    if (halfStep > kMostUndoneRoundingDb * (1.0 - share)) {
        return;
    }
    for (int i = 0; i < trace.size(); ++i) {
        const double dBm = static_cast<double>(trace[i]);
        if (dBm <= minDbm + halfStep) {
            continue;
        }
        const double undone = (dBm - share * SpectrumAvenger::kLogRecursiveStartDb)
            / (1.0 - share);
        if (undone <= maxDbm) {
            m_noiseFloorMeasurement[i] = static_cast<float>(undone);
        }
    }
}

void SpectrumWidget::processNoiseFloor()
{
    // The noise floor is a MEASUREMENT, so it reads the undented pixels
    // (design section 8.3).  Upstream does the same: its accumulator takes
    // max_copy from the pristine array while everything else in that loop
    // takes the dented max - display.cs:5256-5259 [v2.10.3.15].
    // While the trace's average warms up from its starting value, or while
    // an extended view's wing holds no data, the local reduce leaves the row
    // to measure in m_noiseFloorMeasurement for this frame only (as the
    // Core's DisplayCodecFrame::measurementDbm).
    const bool useMeasurement = m_noiseFloorMeasurementFresh
        && m_noiseFloorMeasurement.size() == measurementPixels().size();
    m_noiseFloorMeasurementFresh = false;
    const QVector<float>& src = useMeasurement ? m_noiseFloorMeasurement : measurementPixels();
    if (src.isEmpty()) { return; }
    // NereusSDR, not in Thetis: a row with no measured pixel (a remote pan
    // holding while the Core's average warms) changes nothing in the
    // follower, so fast attack's time would pass while it measures nothing
    // and it would leave fast attack on the first frame after the hold. From
    // the end of a hold the fast attack runs for what its minimum had left
    // when the hold began (all of it for a trigger inside the hold), so a
    // MOX edge's keeps the hold length it was given.
    const bool held = useMeasurement
        && std::none_of(src.cbegin(), src.cend(), [](float dB) { return std::isfinite(dB); });
    if (held && !m_noiseFloorHeldLastFrame) {
        m_noiseFloorHoldStartMs = displayNowMs();
    }
    if (m_noiseFloorHeldLastFrame && !held
        && m_noiseFloor.resumeFastAttackAfterHold(m_noiseFloorHoldStartMs, displayNowMs())) {
        // As applyNoiseFloorFastAttack: the grid's reading is not good.
        m_gridFollowNfGood = false;
        if (m_showNoiseFloor) { markOverlayDirty(); }
    }
    m_noiseFloorHeldLastFrame = held;
    const int fps = overlayFrameRate();
    if (m_noiseFloor.process(src, fps, displayNowMs())) {
        if (m_showNoiseFloor) { markOverlayDirty(); }
    }
    // The noise floor Thetis exposes outside Display, set each receive
    // frame that is not in fast attack (gridFollowTick reads it).
    // From Thetis display.cs:5398-5404 [v2.10.3.15]:
    //     if (!m_bFastAttackNoiseFloorRX1 && !bPreviousRX1)
    //     {
    //         m_fNoiseFloorRX1 = m_fLerpAverageRX1 + _fNFshiftDBM;
    //         m_bNoiseFloorGoodRX1 = true;
    //     }
    // Thetis computes it only while not local_mox. NereusSDR: nor before a
    // frame with data has given the follower an estimate (it reads -200).
    if (!m_moxOverlay && !m_noiseFloor.fastAttack() && m_noiseFloor.seeded()) {
        m_gridFollowNfDbm = m_noiseFloor.lerpAverage() + m_nfShiftDbm;
        m_gridFollowNfGood = true;
    }
}

#ifdef NEREUS_GPU_SPECTRUM
// I2 fix (final review of the 3D stacked-trace spectrum port,
// docs/architecture/2026-08-08-3d-stacked-trace-spectrum-plan.md):
// NereusSDR-original -- AetherSDR has no overlay cache to keep fresh.
//
// The 3D dBm-scale strip is baked into m_overlayStatic only when
// m_overlayStaticDirty is set (renderGpuFrame's overlay block calls
// drawDbmScale3D(..., dssFloorDbm()) inside that guard), but dssFloorDbm()
// == m_nfLerpAverage - m_dssFloorDepth re-lerps every frame in
// processNoiseFloor() above without dirtying anything. Left unchecked, the
// baked strip goes stale after any floor shift (e.g. a band change) and
// stays stale indefinitely -- nothing else re-dirties it for this reason.
//
// Dirty ONLY when the ROUNDED LABEL SET drawDbmScaleLabels() would actually
// draw has changed -- not on every sub-pixel lerp step. m_overlayStaticDirty
// is one flag for the WHOLE cached overlay (grid, band plan, freq scale,
// etc.), and the perf-fix comments around the overlay-rebuild block further
// down in this file identify that rebuild as the dominant per-paint cost;
// dirtying unconditionally here would rebuild all of it every frame and
// regress every GPU user, including 2D ones (processNoiseFloor runs
// regardless of render mode).
void SpectrumWidget::updateDssScaleOverlayFreshness()
{
    if (!m_dbmScaleVisible
            || m_spectrumRenderMode != SpectrumRenderMode::Mode3D) {
        return;
    }
    const float floorDbm = dssFloorDbm();
    const float span = dssRoundedSpanDb();
    if (m_dssLastBakedFloorDbm.has_value()) {
        const QVector<int> bakedLabels = NereusSDR::DbmStrip::dssRoundedLabelSet(
            *m_dssLastBakedFloorDbm + span, span);
        const QVector<int> liveLabels = NereusSDR::DbmStrip::dssRoundedLabelSet(
            floorDbm + span, span);
        if (bakedLabels == liveLabels) {
            return;
        }
    }
    m_dssLastBakedFloorDbm = floorDbm;
    markOverlayDirty();
}
#endif

// ---- NF-aware grid (Task 2.9) ----
// From Thetis setup.cs:24202-24213 [v2.10.3.13]
// — RX1 scope dropped; NereusSDR applies as global panadapter default
//   with per-pan override via ContainerSettings dialog (3G-6 pattern).

namespace {
std::optional<bool>& gridFollowSaveHoldStore()
{
    static std::optional<bool> hold;
    return hold;
}
} // namespace

void SpectrumWidget::setGridFollowSaveHold(std::optional<bool> saved)
{
    gridFollowSaveHoldStore() = saved;
    // Keep calibration's existing process-wide suspension while preserving
    // each pan's own setting. The guard's active-pan write is redundant
    // during the hold; releasing restores the captured per-pan choices.
    const std::vector<SpectrumWidget*> pans = spectrumPeaksPans();
    for (SpectrumWidget* pan : pans) {
        if (saved.has_value()) {
            if (!pan->m_gridFollowSaveHold.has_value()) {
                pan->m_gridFollowSaveHold = pan->m_adjustGridMinToNF;
            }
            pan->setAdjustGridMinToNoiseFloor(false);
        } else if (pan->m_gridFollowSaveHold.has_value()) {
            const bool own = *pan->m_gridFollowSaveHold;
            pan->m_gridFollowSaveHold.reset();
            pan->setAdjustGridMinToNoiseFloor(own);
        }
    }
}

std::optional<bool> SpectrumWidget::gridFollowSaveHold()
{
    return gridFollowSaveHoldStore();
}

void SpectrumWidget::setAdjustGridMinToNoiseFloor(bool on)
{
    if (m_adjustGridMinToNF == on) { return; }
    m_adjustGridMinToNF = on;
    updateGridFollowTimer();
    scheduleSettingsSave();
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
    announceDisplaySetting(QStringLiteral("DisplayAdjustGridMinToNoiseFloor"));
}

void SpectrumWidget::setNFOffsetGridFollow(int db)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    db = qBound(-60, db, 60);
    if (m_nfOffsetGridFollow == db) { return; }
    m_nfOffsetGridFollow = db;
    scheduleSettingsSave();
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
    announceDisplaySetting(QStringLiteral("DisplayNFOffsetGridFollow"));
    if (effectiveGuard && m_lastAcceptedGridFollowNfDbm) {
        applyGridFollow(*m_lastAcceptedGridFollowNfDbm, true);
    }
}

void SpectrumWidget::setMaintainNFAdjustDelta(bool on)
{
    if (m_maintainNFAdjustDelta == on) { return; }
    m_maintainNFAdjustDelta = on;
    scheduleSettingsSave();
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
    announceDisplaySetting(QStringLiteral("DisplayMaintainNFAdjustDelta"));
}

// From Thetis console.cs:46074-46086 [v2.10.3.13] tmrAutoAGC_Tick NF grid block:
//   float setPoint = _lastRX1NoiseFloor - _RX1NFoffsetGridFollow;
//   float fDelta = (float)Math.Abs(SetupForm.DisplayGridMax - SetupForm.DisplayGridMin); // abs incase //MW0LGE [2.9.0.7]
//   if (Math.Abs(SetupForm.DisplayGridMin - setPoint) >= 2)
//   {
//       SetupForm.DisplayGridMin = setPoint;
//       if (_maintainNFAdjustDeltaRX1) SetupForm.DisplayGridMax = setPoint + fDelta;
//   }
// NereusSDR adaptation: offset is added rather than subtracted (default 0 vs Thetis
// default +5); semantically equivalent when user enters a negative offset value.
void SpectrumWidget::onNoiseFloorChanged(float nfDbm)
{
    // ClarityController's NF estimate drives ONLY the optional grid
    // auto-tracking feature.  The NF overlay (line + box + text) uses
    // m_nfLerpAverage / m_nfFftBinAverage maintained by processNoiseFloor
    // for true Thetis parity (display.cs:5866-5912 [v2.10.3.13]) — the
    // ClarityController percentile + EWMA produces a different value than
    // Thetis's bins-below-estimate-mean, so previously the overlay line
    // floated above the visible noise on bands with non-trivial signal
    // density.
    if (!m_adjustGridMinToNF) { return; }
    // While Clarity feeds this pan its estimate, Clarity drives the grid
    // (the add-on is kept); otherwise the pan's own display noise floor does
    // (gridFollowTick, the Thetis tmrAutoAGC port).
    m_lastClarityGridNfMs = QDateTime::currentMSecsSinceEpoch();
    applyGridFollow(nfDbm);
}

// The grid rule both feeds share: Thetis tmrAutoAGC_Tick's grid block
// (quoted above onNoiseFloorChanged).
std::optional<float> SpectrumWidget::acceptedGridFollowFloorDbm() const
{
    if (!m_lastAcceptedGridFollowNfDbm
            || !std::isfinite(*m_lastAcceptedGridFollowNfDbm)) {
        return std::nullopt;
    }
    return m_lastAcceptedGridFollowNfDbm;
}

void SpectrumWidget::applyGridFollow(float nfDbm, bool force)
{
    if (!m_adjustGridMinToNF || !std::isfinite(nfDbm)) { return; }

    // Not while transmitting. This tracks a RECEIVE noise floor, and on an
    // ORION-class radio the receiver keeps running through transmit, so the
    // tracker goes on firing at its 500 ms cadence and dragging the grid
    // underneath the transmit graticule.
    //
    // Two things break. The transmit scale the operator is looking at moves
    // on its own, and the MOX fall edge captures whatever the tracker last
    // set rather than what the operator chose -- so the next key-up comes up
    // on a noise-floor-derived range, which is how the dBm labels vanished
    // on the second TUNE at the bench on 2026-08-05.
    //
    // Same reasoning as the Clarity gate 3M-5 already added, and the same
    // reasoning as composeWaterfallActiveThresholds's early return: every
    // receive-side tracker has to stand down while the pan is showing
    // transmit. This one was missed.
    if (m_moxOverlay) { return; }
    m_lastAcceptedGridFollowNfDbm = nfDbm;

    const float oldMin = m_refLevel - m_dynamicRange;
    const float oldMax = m_refLevel;
    // abs incase //MW0LGE [2.9.0.7] [original inline comment from console.cs:46081]
    const float delta  = std::abs(oldMax - oldMin);

    const float proposedMin = nfDbm + static_cast<float>(m_nfOffsetGridFollow);

    // From Thetis setup.cs:7842-7850 [v2.10.3.15] udDisplayGridMin_ValueChanged:
    //   //[2.10.3.6]MW0LGE limit
    //   if (udDisplayGridMin.Value > udDisplayGridMax.Value - udDisplayGridStep.Value)
    //   {
    //       udDisplayGridMin.Value = udDisplayGridMax.Value - udDisplayGridStep.Value;
    //       return;
    //   }
    // udDisplayGridStep is a setting in Thetis (1 to 40 dB, designer value 2,
    // setup.designer.cs:34777-34804 [v2.10.3.15]). NereusSDR applies the
    // accepted stored drawing step, retaining the main Track floor bound.
    //[2.10.3.6]MW0LGE limit [original inline comment from setup.cs:7845]
    // Accepted call 50 caps Min under the unchanged Max. The recovered
    // plan requires the stored drawing step as the grid's minimum gap.
    const float gap = static_cast<float>(m_dbGridStep);
    const float newMin = m_maintainNFAdjustDelta ? proposedMin
        : std::min(proposedMin, oldMax - gap);
    const float newMax = m_maintainNFAdjustDelta ? (newMin + std::max(delta, gap)) : oldMax;
    const bool invalidRange = oldMax - oldMin < gap;

    // From Thetis console.cs:46082 [v2.10.3.13]: only move if delta >= 2 dB
    // Safety correction is required even below the normal movement gate.
    if (!force && !invalidRange && std::abs(oldMin - newMin) < 2.0f) { return; }

    // Update display range directly — do NOT call scheduleSettingsSave() here
    // because the NF-tracking loop fires at 500ms cadence and would flood
    // disk writes. The range reverts to persisted values on next app launch;
    // live NF-tracking then re-adjusts it within the first cadence cycle.
    setDbmRange(newMin, newMax);
}

// The grid's noise-floor tracking on the pan's own display noise floor,
// every 500 ms while it is on. Port of Thetis tmrAutoAGC_Tick's grid block.
// From Thetis console.cs:46136-46167 [v2.10.3.15]:
//     private void tmrAutoAGC_Tick(object sender, EventArgs e)
//     {
//         if (!chkPower.Checked || _mox) return;
//         // every 500ms
//         _lastRX1NoiseFloorGood = Display.IsNoiseFloorGoodRX1;
//         if (!_lastRX1NoiseFloorGood && !_lastRX2NoiseFloorGood) return;
//         if (_lastRX1NoiseFloorGood) _lastRX1NoiseFloor = Display.NoiseFloorRX1; // these update noisefloorgoodrx, and 'use up' the readings
//         //change the display grids if needed to follow NF
//         ... float setPoint = _lastRX1NoiseFloor - _RX1NFoffsetGridFollow;
//         ... float fDelta = (float)Math.Abs(SetupForm.DisplayGridMax - SetupForm.DisplayGridMin); // abs incase MW0LGE [2.9.0.7]
//         ... if (Math.Abs(SetupForm.DisplayGridMin - setPoint) >= 2) { ... }
// Display.NoiseFloorRX1's getter clears the good flag (display.cs:4670-4677
// [v2.10.3.15]), so each reading is used once. The radio-running check is
// the frames themselves: without frames the floor is never good.
void SpectrumWidget::gridFollowTick()
{
    if (m_moxOverlay) { return; }
    if (!m_gridFollowNfGood) { return; }
    const float nfDbm = m_gridFollowNfDbm;
    m_gridFollowNfGood = false;   // 'use up' the reading
    // Clarity keeps the pan it feeds (onNoiseFloorChanged).
    if (m_lastClarityGridNfMs > 0
        && QDateTime::currentMSecsSinceEpoch() - m_lastClarityGridNfMs < kClarityGridHoldMs) {
        return;
    }
    applyGridFollow(nfDbm);
}

void SpectrumWidget::updateGridFollowTimer()
{
    if (!m_adjustGridMinToNF) {
        if (m_gridFollowTimer) { m_gridFollowTimer->stop(); }
        return;
    }
    if (!m_gridFollowTimer) {
        m_gridFollowTimer = new QTimer(this);
        // Thetis tmrAutoAGC ticks every 500 ms ("// every 500ms",
        // console.cs:46140 [v2.10.3.15]).
        m_gridFollowTimer->setInterval(500);
        connect(m_gridFollowTimer, &QTimer::timeout, this, &SpectrumWidget::gridFollowTick);
    }
    m_gridFollowTimer->start();
}

// From Thetis specHPSDR.cs:325 [v2.10.3.13] NormOneHzPan.
// Routes to SetDisplayNormOneHz — stored here; propagated to WDSP
// spectrum engine when integrated in Task 5.x.
void SpectrumWidget::setDispNormalize(bool on)
{
    if (m_dispNormalize == on) { return; }
    m_dispNormalize = on;
    // The shift is applied at render time inside dbmToY / dbmToYf
    // (-10 * log10(binWidthHz)) so the entire spectrum trace, NF line,
    // peak hold, peak blobs, dBm-scale labels, and grid lines all
    // recompose to a 1-Hz reference bandwidth in lockstep.  The WDSP
    // SetDisplayNormOneHz path (Thetis specHPSDR.cs:325) would do the
    // same thing inside the analyzer; doing it at the rendering stage
    // keeps the FFT engine untouched and the toggle is reversible
    // without a channel rebuild.
    markOverlayDirty();
    update();
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayDispNormalize"));
}

// From Thetis console.cs:20073-20080 [v2.10.3.13] PeakTextDelay / timer_peak_text.
// Upstream tags preserved: //MW0LGE (from cited console.cs:20070) [v2.10.3.15]
// ShowPeakValueOverlay creates or destroys the throttle timer as needed.
void SpectrumWidget::setShowPeakValueOverlay(bool on)
{
    if (m_showPeakValueOverlay == on) { return; }
    m_showPeakValueOverlay = on;
    markOverlayDirty();
    if (on) {
        if (!m_peakTextTimer) {
            m_peakTextTimer = new QTimer(this);
            m_peakTextTimer->setSingleShot(false);
            connect(m_peakTextTimer, &QTimer::timeout, this, [this]() {
                // Rebuild the cached peak overlay text from the post-pipeline
                // rendered pixels.  m_renderedPixels spans the visible window
                // (m_centerHz +/- m_bandwidthHz/2) at displayWidth resolution
                // post detector + avenger, mirroring Thetis's per-pixel scan
                // (Display.cs:5249-5316 [v2.10.3.13] inside the per-pixel
                // render loop).
                if (m_renderedPixels.isEmpty()) {
                    m_peakTextCache.clear();
                    return;
                }
                const int n = m_renderedPixels.size();
                float peakDbm = std::numeric_limits<float>::lowest();
                int   peakPx  = 0;
                for (int i = 0; i < n; ++i) {
                    if (m_renderedPixels[i] > peakDbm) {
                        peakDbm = m_renderedPixels[i];
                        peakPx  = i;
                    }
                }
                // Convert pixel index to frequency.  The visible window
                // is m_centerHz +/- m_bandwidthHz/2 mapped across n pixels.
                const double leftHz   = m_centerHz - m_bandwidthHz / 2.0;
                const double pxWidth  = (n > 1) ? m_bandwidthHz / (n - 1) : 0.0;
                const double peakHz   = leftHz + peakPx * pxWidth;
                m_peakTextCache = QStringLiteral("Peak: ")
                    + QString::number(static_cast<double>(peakDbm), 'f', 1)
                    + QStringLiteral(" dBm @ ")
                    + QString::number(peakHz / 1.0e6, 'f', 4)
                    + QStringLiteral(" MHz");
                markOverlayDirty();
                update();
            });
        }
        m_peakTextTimer->start(m_peakTextDelayMs);
    } else {
        if (m_peakTextTimer) {
            m_peakTextTimer->stop();
        }
        m_peakTextCache.clear();
        markOverlayDirty();
        update();
    }
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayShowPeakValueOverlay"));
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
}

void SpectrumWidget::setPeakValuePosition(OverlayPosition pos)
{
    if (m_peakValuePosition == pos) { return; }
    m_peakValuePosition = pos;
    if (m_showPeakValueOverlay) { markOverlayDirty(); }
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayPeakValuePosition"));
}

// From Thetis console.cs:20073-20080 [v2.10.3.13] PeakTextDelay default=500.
// Upstream tags preserved: //MW0LGE (from cited console.cs:20070) [v2.10.3.15]
void SpectrumWidget::setPeakTextDelayMs(int ms)
{
    ms = qBound(50, ms, 10000);
    if (m_peakTextDelayMs == ms) { return; }
    m_peakTextDelayMs = ms;
    if (m_peakTextTimer && m_peakTextTimer->isActive()) {
        m_peakTextTimer->setInterval(ms);
    }
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayPeakTextDelayMs"));
}

// From Thetis console.cs:20278 [v2.10.3.13] peak_text_color = Color.DodgerBlue.
void SpectrumWidget::setPeakValueColor(const QColor& c)
{
    if (!c.isValid() || m_peakValueColor == c) { return; }
    m_peakValueColor = c;
    if (m_showPeakValueOverlay) { markOverlayDirty(); }
    // Historical global behavior, superseded by the approved per-pan scope:
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayPeakValueColor"));
}

// drawTextOverlay — renders text at a corner of specRect with a semi-transparent
// background chip. Shared helper for NF, peak, and bin-width overlays.
// NereusSDR-native (Thetis uses separate per-feature draw calls in DX2D renderer).
void SpectrumWidget::drawTextOverlay(QPainter& p, const QRect& specRect,
                                     OverlayPosition pos, const QString& text,
                                     const QColor& color)
{
    if (text.isEmpty()) { return; }

    QFont font = WorkspacePreview::readableFont(p.font(), p.device());
    font.setPixelSize(WorkspacePreview::readableTextPixelSize(11));
    font.setBold(true);
    p.setFont(font);

    const QFontMetrics fm(font, p.device());
    const int pad  = 6;
    const int tw   = fm.horizontalAdvance(text) + pad * 2;
    const int th   = fm.height() + pad;

    const int margin = 6;
    int x = 0;
    int y = 0;
    switch (pos) {
        case OverlayPosition::TopLeft:
            x = specRect.left()  + margin;
            y = specRect.top()   + margin;
            break;
        case OverlayPosition::TopRight:
            x = specRect.right() - tw   - margin;
            y = specRect.top()   + margin;
            break;
        case OverlayPosition::BottomLeft:
            x = specRect.left()  + margin;
            y = specRect.bottom() - th  - margin;
            break;
        case OverlayPosition::BottomRight:
            x = specRect.right() - tw   - margin;
            y = specRect.bottom() - th  - margin;
            break;
    }

    p.fillRect(x, y, tw, th, QColor(0x10, 0x15, 0x20, 180));
    p.setPen(color);
    p.drawText(x + pad, y + fm.ascent() + pad / 2, text);
}

// ---- Phase 3G-8 commit 4: waterfall setters ----

void SpectrumWidget::setWfHighThreshold(float dbm)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (qFuzzyCompare(m_wfHighThreshold, dbm)) { return; }
    m_wfHighThreshold = dbm;
    // Mirror into render-active so the next paint reflects the new
    // user value even before composeWaterfallActiveThresholds() runs.
    // AGC / NF-AGC / Clarity will re-override active on their next
    // tick — they are the runtime layer per Thetis display.cs:6575-6594
    // [v2.10.3.13].
    m_wfActiveHighThreshold = dbm;
    scheduleSettingsSave();
    update();
    announceDisplaySetting(QStringLiteral("DisplayWfHighLevel"));
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

void SpectrumWidget::setWfLowThreshold(float dbm)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (qFuzzyCompare(m_wfLowThreshold, dbm)) { return; }
    m_wfLowThreshold = dbm;
    m_wfActiveLowThreshold = dbm;
    scheduleSettingsSave();
    update();
    announceDisplaySetting(QStringLiteral("DisplayWfLowLevel"));
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

void SpectrumWidget::enableWaterfallAgcIfManual()
{
    // Smooth Defaults changes only the canonical Manual tuple. Requested
    // Clarity, Scale and inactive Floor flags all retain their meaning.
    // NF is inactive with AGC off, so it does not make that mode Floor.
    if (!m_clarityEnabled && !m_wfUseSpectrumMinMax && !m_wfAgcEnabled) {
        const QPointer<SpectrumWidget> alive(this);
        // Clear the inactive bit before enabling AGC so the result is Auto.
        setWaterfallNFAGCEnabled(false);
        // A picture callback can delete the pan or choose a newer mode.
        if (!alive || m_clarityEnabled || m_wfUseSpectrumMinMax
                || m_wfAgcEnabled || m_wfNfAgcEnabled) { return; }
        setWfAgcEnabled(true);
    }
}

void SpectrumWidget::setWfAgcEnabled(bool on)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (m_wfAgcEnabled == on) { return; }
    m_wfAgcEnabled = on;
    m_wfLevels.resetAgc();
    m_coreWfLevels.reset(); // the Core's levels were for the other mode
    m_wfExtrasDiagnostics.reset();
    scheduleSettingsSave();
    update();
    announceDisplaySetting(QStringLiteral("DisplayWfAgc"));
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

void SpectrumWidget::setCoreWaterfallLevelsAvailable(bool available)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (m_coreWfLevelsAvailable == available) { return; }
    m_coreWfLevelsAvailable = available;
    // Levels from an earlier Core, or from before, never carry over.
    m_coreWfLevels.reset();
    m_wfExtrasDiagnostics.reset();
    m_wfLevels.resetAgc();
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

void SpectrumWidget::setCoreWaterfallLevels(float lowDbm, float highDbm)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (!std::isfinite(lowDbm) || !std::isfinite(highDbm)) { return; }
    m_coreWfLevels = std::make_pair(lowDbm, highDbm);
    // A direct caller supplies no wire provenance; the remote receiver adds it.
    m_wfExtrasDiagnostics.reset();
    if (coreWaterfallLevelsInUse() && !m_moxOverlay) {
        m_wfActiveLowThreshold = lowDbm;
        m_wfActiveHighThreshold = highDbm;
        update();
    }
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

void SpectrumWidget::setClarityEnabled(bool on)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (m_clarityEnabled == on) { return; }
    m_clarityEnabled = on;
    // Store the requested choice before listeners can apply a master
    // change or reset. Measured Clarity output never writes this key.
    writePerPanSettingNow(QStringLiteral("ClarityEnabled"));
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("ClarityEnabled"));
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

void SpectrumWidget::setClarityActive(bool on)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (m_clarityActive == on) { return; }
    m_clarityActive = on;
    emit clarityActiveChanged(on);
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

// Task 2.8: NF-AGC — auto-track waterfall thresholds to noise floor + offset.
void SpectrumWidget::setWaterfallNFAGCEnabled(bool on)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (m_wfNfAgcEnabled == on) { return; }
    m_wfNfAgcEnabled = on;
    m_coreWfLevels.reset(); // the Core's levels were for the other mode
    m_wfExtrasDiagnostics.reset();
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("WaterfallNFAGCEnabled"));
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

void SpectrumWidget::setWaterfallAGCOffsetDb(int db)
{
    // A whole dB that the kept 0.1 dB value already rounds to changes
    // nothing: Setup showing the rounded offset must not write it back.
    db = WaterfallLevelFollower::clampNoiseFloorAgcOffsetDb(db);
    if (waterfallAGCOffsetDb() == db) { return; }
    setWaterfallAGCOffsetTenthsDb(db * kWfNfAgcOffsetTenthsPerDb);
}

int SpectrumWidget::waterfallAGCOffsetDb() const
{
    return qRound(static_cast<double>(m_wfNfAgcOffsetTenthsDb)
                  / static_cast<double>(kWfNfAgcOffsetTenthsPerDb));
}

// Display pill plan Task 17 (design S7): 0.1 dB steps.
void SpectrumWidget::setWaterfallAGCOffsetTenthsDb(int tenths)
{
    tenths = std::clamp(
        tenths,
        WaterfallLevelFollower::kNoiseFloorAgcOffsetMinDb * kWfNfAgcOffsetTenthsPerDb,
        WaterfallLevelFollower::kNoiseFloorAgcOffsetMaxDb * kWfNfAgcOffsetTenthsPerDb);
    if (m_wfNfAgcOffsetTenthsDb == tenths) { return; }
    m_wfNfAgcOffsetTenthsDb = tenths;
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("WaterfallAGCOffsetDb"));
}

// 3M-5b: TX waterfall colormap setters.
// From Thetis display.cs:6506-6595 [v2.10.3.13+501e3f51] -- TX thresholds,
// palette, and low-color switch inline per-frame when m_moxOverlay is active.
// MW0LGE [2.9.0.7]  [original inline comment from display.cs:6588; the
// cited 6506-6595 range spans it]
void SpectrumWidget::setTxWfLowLevel(int dbm)
{
    setSharedTransmitWaterfallValue(QStringLiteral("DisplayTxWfLowLevel"), QString::number(dbm));
}

void SpectrumWidget::setTxWfHighLevel(int dbm)
{
    setSharedTransmitWaterfallValue(QStringLiteral("DisplayTxWfHighLevel"), QString::number(dbm));
}

void SpectrumWidget::setTxWfPalette(WfColorScheme s)
{
    setSharedTransmitWaterfallValue(QStringLiteral("DisplayTxWfPalette"), QString::number(static_cast<int>(s)));
}

void SpectrumWidget::setTxWfLowColor(const QColor& c)
{
    setSharedTransmitWaterfallValue(QStringLiteral("DisplayTxWfLowColor"), c.name(QColor::HexArgb).toUpper());
}

QString SpectrumWidget::defaultRxWfGradient()
{
    int count = 0;
    const WfGradientStop* stops = wfSchemeStops(WfColorScheme::Default, count);
    // Use the picker’s existing capacity and encoding, deriving all visible
    // colors from the canonical Default palette. Disabled slots allow its
    // existing Add behavior; the last enabled endpoint stays last in storage.
    const int capacity = std::max(count, GradientPickerWidget::kDefaultStopCount + 1);
    QString text = QString::number(capacity) + QLatin1Char('|');
    for (int i = 0; i < capacity; ++i) {
        const bool enabled = i < count - 1 || i == capacity - 1;
        const int stopIndex = i == capacity - 1 ? count - 1 : (enabled ? i : 0);
        const WfGradientStop& stop = stops[stopIndex];
        const QColor color(stop.r, stop.g, stop.b);
        text += (enabled ? QStringLiteral("1|") : QStringLiteral("0|"))
            + QString::number(stop.pos, 'f', 3) + QLatin1Char('|')
            + QString::number(static_cast<qint32>(color.rgba())) + QLatin1Char('|');
    }
    return QString::fromLatin1(text.toUtf8().toBase64());
}

void SpectrumWidget::rebuildRxWfGradient()
{
    m_rxCustomLutValid = false;
    ++m_rxCustomPaletteRevision;
    if (m_rxWfGradient.isEmpty()) { return; }
    GradientPickerWidget picker;
    bool parsed = false;
    connect(&picker, &GradientPickerWidget::changed, &picker, [&parsed]() { parsed = true; });
    picker.setEncodedText(m_rxWfGradient);
    // Empty/malformed definitions retain the real Default palette, rather
    // than the picker constructor's independent TX grayscale definition.
    if (!parsed) { return; }
    const QVector<QColor> lut = picker.colorTable(static_cast<int>(m_rxCustomLut.size()));
    if (lut.size() != static_cast<int>(m_rxCustomLut.size())) { return; }
    for (int i = 0; i < lut.size(); ++i) { m_rxCustomLut[i] = lut[i].rgba(); }
    m_rxCustomLutValid = true;
}

void SpectrumWidget::setRxWfGradient(QString encoded)
{
    if (m_rxWfGradient == encoded) { return; }
    static quint64 revision = 0;
    const quint64 thisRevision = ++revision;
    const QPointer<SpectrumWidget> sourceGuard(this);
    scheduleSettingsSave();
    PanDisplayKeys::writeDefault(QStringLiteral("DisplayWfCustomStops"), encoded);
    if (revision != thisRevision || !sourceGuard) { return; }
    std::vector<QPointer<SpectrumWidget>> pans;
    for (SpectrumWidget* pan : spectrumPeaksPans()) { pans.emplace_back(pan); }
    for (const QPointer<SpectrumWidget>& pan : pans) {
        if (!pan) { continue; }
        pan->m_rxWfGradient = encoded;
        pan->rebuildRxWfGradient();
    }
    for (const QPointer<SpectrumWidget>& pan : pans) {
        if (revision != thisRevision) { return; }
        if (!pan) { continue; }
        pan->update();
        pan->announceDisplaySetting(QStringLiteral("DisplayWfCustomStops"));
    }
}

void SpectrumWidget::rebuildTxWfGradient()
{
    // 3M-5c: Rebuild the cached 101-entry color LUT from the encoded
    // string. Mirrors the WaterfallTXGradient() consumer at Thetis
    // setup.cs:33314-33322 [v2.10.3.13+501e3f51]:
    //   Color[] waterfall_grad = new Color[101];
    //   for (int p = 0; p <= 100; p++)
    //       waterfall_grad[p] = lgLinearGradientTX_waterfall.GetColourAtPercent(p / 100f);
    // GradientPickerWidget::setEncodedText is a silent no-op on empty /
    // malformed input, so a fresh-install empty string leaves the picker
    // at its Thetis-verbatim default 8-stop grayscale ramp.
    m_txCustomLutValid = false;
    if (!m_txWfGradient.isEmpty()) {
        GradientPickerWidget tempPicker;
        tempPicker.setEncodedText(m_txWfGradient);
        const QVector<QColor> lut = tempPicker.colorTable(101);
        if (lut.size() == 101) {
            for (int k = 0; k < 101; ++k) {
                m_txCustomLut[k] = lut[k].rgba();
            }
            m_txCustomLutValid = true;
        }
    }

}

void SpectrumWidget::loadSharedWaterfallGradients(bool retirePanKeys)
{
    auto& settings = AppSettings::instance();
    const QString rxBase = QStringLiteral("DisplayWfCustomStops");
    const QString txBase = QStringLiteral("DisplayTxWfGradient");
    m_rxWfGradient = settings.value(rxBase).toString();
    m_txWfGradient = settings.value(txBase).toString();
    rebuildRxWfGradient();
    rebuildTxWfGradient();
    if (!retirePanKeys) { return; }
    // Historical bare definitions win; pill numbered definitions retire.
    // Palette, low color and levels continue to be per-pan picture choices.
    for (const QString& base : {rxBase, txBase}) {
        const QString prefix = base + QLatin1Char('_');
        const QStringList keys = settings.allKeys();
        for (const QString& key : keys) {
            if (!key.startsWith(prefix)) { continue; }
            bool isIndex = false;
            const int index = QStringView(key).mid(prefix.size()).toInt(&isIndex);
            if (isIndex && index >= 0 && key == PanDisplayKeys::panKey(base, index)) {
                PanDisplayKeys::writeDefault(base, settings.value(base).toString());
                break;
            }
        }
    }
}

void SpectrumWidget::setTxWfGradient(const QString& encoded)
{
    if (m_txWfGradient == encoded) { return; }
    static quint64 revision = 0;
    const quint64 thisRevision = ++revision;
    const QPointer<SpectrumWidget> sourceGuard(this);
    scheduleSettingsSave();
    PanDisplayKeys::writeDefault(QStringLiteral("DisplayTxWfGradient"), encoded);
    if (revision != thisRevision || !sourceGuard) { return; }
    std::vector<QPointer<SpectrumWidget>> pans;
    for (SpectrumWidget* pan : spectrumPeaksPans()) { pans.emplace_back(pan); }
    for (const QPointer<SpectrumWidget>& pan : pans) {
        if (!pan) { continue; }
        pan->m_txWfGradient = encoded;
        pan->rebuildTxWfGradient();
    }
    for (const QPointer<SpectrumWidget>& pan : pans) {
        if (revision != thisRevision) { return; }
        if (!pan) { continue; }
        pan->update();
        emit pan->txWfSettingsChanged();
        if (revision != thisRevision) { return; }
        if (pan) { pan->announceDisplaySetting(QStringLiteral("DisplayTxWfGradient")); }
    }
}

// Task 2.8: Stop-on-TX — gate pushWaterfallRow() while this pan transmits.
void SpectrumWidget::setWaterfallStopOnTx(bool on)
{
    if (m_wfStopOnTx == on) { return; }
    m_wfStopOnTx = on;
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("WaterfallStopOnTx"));
}

// ---- Display pill plan Task 4: NB Blank ----

// From AetherSDR src/gui/SpectrumWidget.cpp:4670-4682 [@1e0718ad]
// NereusSDR, based on AetherSDR: saved per pan through the coalesced
// save, and announced, like this widget's other display settings.
// ── NB Waterfall Blanker setters (#277) ──────────────────────────────────────
void SpectrumWidget::setWaterfallBlankingEnabled(bool on)
{
    if (m_wfBlankerEnabled == on) { return; }
    m_wfBlankerEnabled = on;
    if (!on) {
        resetWaterfallBlanker();
    }
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("WaterfallBlankingEnabled"));
}

// NereusSDR design (follow-up wave F1): the threshold in dB, 1 to 20. The
// setter's shape (clamp, save) follows AetherSDR
// src/gui/SpectrumWidget.cpp:4684-4691 [@1e0718ad]; the value and its key
// are NereusSDR's.
void SpectrumWidget::setWaterfallBlankingThresholdDb(int db)
{
    const int clamped = std::clamp(db, kWfBlankingThresholdDbMin,
                                   kWfBlankingThresholdDbMax);
    if (m_wfBlankerThresholdDb == clamped) { return; }
    m_wfBlankerThresholdDb = clamped;
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("WaterfallBlankingThresholdDb"));
}

// From AetherSDR src/gui/SpectrumWidget.cpp:4679-4680, 1601-1603 [@1e0718ad]
// Called where AetherSDR clears the same state: NB Blank turned off, a
// waterfall reset (clearWaterfallHistory) and the end of a transmission
// (setMoxOverlay); and on a settings load.
void SpectrumWidget::resetWaterfallBlanker()
{
    // The baseline and the run of blanked rows go together.
    m_wfBlanker.reset();
    m_wfLastGoodRowDbm.clear();
}

// NereusSDR design. The idea and the workflow are from AetherSDR: a ring of
// row levels as the rolling baseline, rows of history before anything is
// called a burst, the burst replaced by the last good row, the ring frozen
// while transmitting.
// From AetherSDR src/gui/SpectrumWidget.cpp:8426-8468 [@1e0718ad]
//
// The test for a burst is NereusSDR's, in WaterfallImpulseBlanker: a row's
// level is the median of its bins in dB (a row here is dBm per pixel), the
// baseline the median of the last 32 accepted rows' levels, and the row is
// a burst when its level is more than the threshold, in dB, above the
// baseline. At most two rows in a row are blanked; a third burst row and
// those after it are a real change of level and are drawn and enter the
// baseline. The header says what differs from AetherSDR (both its #277
// blanker and its later #6117 decision) and why.
//
// History (2026-10-10 to 2026-10-22): the level was the row's mean LINEAR
// power, and a burst row entered the ring capped at 1.05x the baseline. A
// station 40 dB up on 5 % of the bins lifts that mean by about 27 dB, and
// the capped ring crept up about 0.007 dB a row, so with the threshold at
// 3 dB a talker held the waterfall frozen for about 20 s.
//
// Why AetherSDR's factor was not carried over: its blanker compares the
// mean of raw waterfall tile intensity (binsIntensity, int16 / 128, an
// arbitrary positive scale that is not a power and has no dB meaning)
// with baseline * factor, the factor 1.05 to 2.0. A ratio of those
// intensities is not a ratio of powers, so the same number does not mark
// the same rows on a dBm waterfall, and there is no dB-per-unit figure to
// convert it with.
//
// The row that replaces a burst, and the fallback fill, are in dBm because
// the row is.
// "Transmitting" is this pan keyed (m_moxOverlay), as stop-on-TX reads it.
void SpectrumWidget::blankWaterfallRow(QVector<float>& rowDbm,
                                       std::optional<std::optional<float>> rowMedianDb)
{
    // NB Waterfall Blanker (#277) — suppress impulse rows.
    // Skip entirely during TX: with show-tx-in-waterfall enabled, TX-era tiles
    // flow through and would otherwise poison the rolling baseline.  Post-TX,
    // real RX rows would then read as huge "impulses" against the suppressed
    // TX-era baseline, causing the blanker to substitute m_wfLastGoodLevels (a
    // TX-era row) for ~10–18 s while baseline slowly re-converges —
    // visible as a frozen, striped waterfall.  Freezing the ring across TX
    // means post-TX rows are compared against the pre-TX baseline instead.
    // NereusSDR: the lines above are AetherSDR's (SpectrumWidget.cpp:8426-8433
    // [@1e0718ad]). Here, as in AetherSDR's own setTransmitting (:7750-7751),
    // the ring is frozen while keyed and then cleared at the end of the
    // transmission (setMoxOverlay, resetWaterfallBlanker), so receive does
    // not use the pre-TX baseline: it re-learns one, and nothing is blanked
    // for the first 8 receive rows.
    if (m_wfBlankerEnabled && !(m_moxOverlay || m_txActiveForTest)) {
        const int binCount = rowDbm.size();
        // Screen-thread plan Task 15: a row whose median the reduction
        // thread already took is judged on it, without selecting it again.
        const WaterfallImpulseBlanker::Decision decision = rowMedianDb.has_value()
            ? m_wfBlanker.judgeMedian(*rowMedianDb,
                                      static_cast<float>(m_wfBlankerThresholdDb))
            : m_wfBlanker.judge(
                rowDbm.constData(), static_cast<std::size_t>(binCount),
                static_cast<float>(m_wfBlankerThresholdDb));
        switch (decision.verdict) {
        case WaterfallImpulseBlanker::Verdict::Blanked:
            // Impulse detected — replace with last good row (interpolate)
            if (m_wfLastGoodRowDbm.size() == binCount) {
                rowDbm = m_wfLastGoodRowDbm;
            } else {
                // No previous good row yet — fill with noise floor color
                std::fill(rowDbm.begin(), rowDbm.end(), decision.baselineDb);
            }
            ++m_wfRowsBlanked;
            break;
        case WaterfallImpulseBlanker::Verdict::Accepted:
        case WaterfallImpulseBlanker::Verdict::AcceptedOverHold:
            m_wfLastGoodRowDbm = rowDbm;
            break;
        case WaterfallImpulseBlanker::Verdict::NoFiniteBins:
            // Drawn as it is; not a row to put in place of a later burst.
            break;
        }
    }
}

// 3M-5d: gate the internal pushWaterfallRow inside updateSpectrumLinear
// so the external pixout=1 stream from TxAnalyzer drives the waterfall
// plane during MOX without racing the internal path.  Flipped by
// MainWindow on MOX edges; default false leaves RX path untouched.
void SpectrumWidget::setTxExternalWaterfall(bool on)
{
    if (m_txExternalWaterfall && !on) {
        // Rows that fell due while the transmit view owned the waterfall
        // are superseded even when no pump ran after (pumpRemoteWaterfallRows);
        // the rows due later are the receive's that follows.
        const qint64 now = remoteRowNowNs();
        m_remoteRowQueue.removeIf([now](const RemoteWaterfallRow& row) {
            return row.dueNs <= now;
        });
    }
    m_txExternalWaterfall = on;
}

// 3M-5d: bridge slot wired to TxAnalyzer::txWaterfallReady during MOX.
// WDSP's GetPixels(disp, 1, ...) already applied DetTypeWF +
// AverageModeWF in the analyzer.c domain.  Source array spans the
// TX baseband (96 kHz at WdspEngine::kTxDspSampleRate, centered at
// the TX channel = VFO frequency); visibleBinRange() picks up the
// TX context when m_moxOverlay is true (TX center / TX rate) so the
// slice maps to the panadapter's visible RF window correctly.  The
// slice happens here for the WF path; the trace path slices inside
// updateSpectrumLinear (same code).  Both paths therefore use
// matching X-axis math.
void SpectrumWidget::pushTxWaterfallRow(int receiverId,
                                        const QVector<float>& binsDbm)
{
    m_localSpectrumSource = receiverId;
    pushWaterfallRow(txWaterfallRow(binsDbm));
}

QVector<float> SpectrumWidget::txWaterfallRow(const QVector<float>& binsDbm) const
{
    if (binsDbm.isEmpty()) {
        return binsDbm;
    }
    auto [firstBin, lastBin] = visibleBinRange(binsDbm.size());
    if (lastBin < firstBin) {
        return binsDbm;
    }
    // Parity Task 31 (A11): Thetis's waterfall takes the same offset as the
    // trace (display.cs:6588-6601 [v2.10.3.15], //MW0LGE [2.9.0.7],
    // `max = data[i] + fOffset` with fOffset = RX1Offset): keyed, the TX
    // Display Cal Offset. A remote pan's rows carry the Core's already.
    const float offset = displayCalOffsetDb();
    if (showsTransmitView() && m_txSampleRateHz > 0.0 && m_txCenterHz != 0.0
        && (m_centerHz - m_bandwidthHz / 2.0 < m_txCenterHz - m_txSampleRateHz / 2.0
            || m_centerHz + m_bandwidthHz / 2.0 > m_txCenterHz + m_txSampleRateHz / 2.0)) {
        // The row is stored with the shown view's RF coordinates. Place a
        // narrower shared source there before history captures that binding.
        QVector<float> visible = reprojectedToView(binsDbm, m_txCenterHz, m_txSampleRateHz);
        for (float& value : visible) {
            value += offset;
        }
        return visible;
    }
    QVector<float> visible(lastBin - firstBin + 1);
    for (int k = firstBin; k <= lastBin; ++k) {
        visible[k - firstBin] = binsDbm[k] + offset;
    }
    return visible;
}

// ---- 3DSS stacked-trace mode ----
// 3D Stacked-Trace Spectrum Plan Task 6 (design doc
// docs/architecture/2026-08-08-3d-stacked-trace-spectrum-design.md).
void SpectrumWidget::setSpectrumRenderMode(int mode)
{
    const SpectrumRenderMode next =
        (mode == static_cast<int>(SpectrumRenderMode::Mode3D))
            ? SpectrumRenderMode::Mode3D
            : SpectrumRenderMode::Mode2D;
    if (m_spectrumRenderMode == next) { return; }
    m_spectrumRenderMode = next;
    if (next == SpectrumRenderMode::Mode2D) {
        traceRxHistoryEvent(RxHistoryEvent::Leave3D);
        // Leaving 3D: drop the ring so re-entering starts clean rather than
        // showing a stack of rows captured at a frequency we have since left.
        m_dss.clear();
        m_dssRowsPushed = 0;
        // Task 24: also drop any in-progress peak-hold fold, so re-entering
        // 3D does not push a row built from bins captured at a frequency
        // (or row width) we have since left.
        m_dssFoldCount = 0;
        m_dssFoldRow.clear();
        m_dssFoldFullBins.clear();
    }
    m_dss.invalidate();
    markOverlayDirty();
    scheduleSettingsSave();
    update();
    // Task 15: announce the settled (normalized) value, not the raw
    // possibly-out-of-range `mode` argument, so a listener never observes
    // a value setSpectrumRenderMode() itself would have rejected.
    // Task 18: this signal is bound to DisplaySettingsModel::
    // setSpectrumRenderMode() in bindDisplaySettings(), so it IS the push
    // for this field -- no separate syncDisplaySettingsFromWidget() call
    // needed here, unlike the eight non-3D setters above.
    ++m_displaySettingsApplyCount;
    emit spectrumRenderModeChanged(static_cast<int>(m_spectrumRenderMode));
}

void SpectrumWidget::setDssFloorDepth(int dB)
{
    const int v = std::clamp(dB, 0, 24);
    if (m_dssFloorDepth == v) { return; }
    m_dssFloorDepth = v;
    m_dss.invalidate();
    markOverlayDirty();
    scheduleSettingsSave();
    update();
    // Guard shape (only emit once the resolved value actually settles)
    // borrowed from AetherSDR SpectrumWidget.cpp:4628 [@1872028c]
    // (setDssFloorDepthForSource's `if (resolvedDepth != previousResolvedDepth)
    // emit dssFloorDepthResolved(...)`), which fed the same overlay menu back
    // for a Flex/Kiwi source-dispatch reason this single-source build does
    // not have -- the early-return guard above already does the settling.
    // Task 18: bound to DisplaySettingsModel::setDssFloorDepth() in
    // bindDisplaySettings(); this emit is the push.
    ++m_displaySettingsApplyCount;
    emit dssFloorDepthChanged(m_dssFloorDepth);
}

void SpectrumWidget::setDssGain(int pct)
{
    const int v = std::clamp(pct, 0, 100);
    if (m_dssGain == v) { return; }
    m_dssGain = v;
    m_dss.invalidate();
    scheduleSettingsSave();
    update();
    ++m_displaySettingsApplyCount;
    emit dssGainChanged(m_dssGain);
}

void SpectrumWidget::setDssRowSpan(int pct)
{
    const int v = std::clamp(pct, 0, 100);
    if (m_dssRowSpan == v) { return; }
    m_dssRowSpan = v;
    // Deliberately no m_dss.invalidate() / markOverlayDirty() here, unlike
    // setDssFloorDepth/setDssGain/setDssAngle/setSpectrumRenderMode above.
    // rowSpanFactor (dssRowSpanTarget(), fed from m_dssRowSpan) is written
    // into the mesh UBO fresh every GPU frame from writeDssMeshUbo() --
    // there is no cached geometry or baked overlay pixel that depends on
    // its value, so the very next frame already reflects a change with no
    // invalidation needed. The CPU fallback (buildDssImage()) takes no
    // row-span input at all and always draws the classic narrowing
    // trapezoid regardless -- see dssRowSpanSupported() in
    // DssMeshGeometry.h for the same "GPU-mesh-only" fact stated from the
    // control-enablement side. Do not "fix" this by adding the calls its
    // siblings have; span is the one 3D control that genuinely does not
    // need them.
    scheduleSettingsSave();
    update();
    ++m_displaySettingsApplyCount;
    emit dssRowSpanChanged(m_dssRowSpan);
}

void SpectrumWidget::setDssAngle(int pct)
{
    const int v = std::clamp(pct, 0, 100);
    if (m_dssAngle == v) { return; }
    m_dssAngle = v;
    m_dss.invalidate();
    markOverlayDirty();
    scheduleSettingsSave();
    update();
    // Task 15: lets Display3DSetupPage follow a change made through the
    // overlay menu (or any other caller) the same way it follows its own
    // slider -- see the round-trip guard in DisplaySetupPages.cpp.
    ++m_displaySettingsApplyCount;
    emit dssAngleChanged(m_dssAngle);
}

// 3D Speed (Task 24, NereusSDR-original -- design doc section 4.5).
void SpectrumWidget::setDssRowDivider(int n)
{
    const int v = std::clamp(n, 0, 10);
    if (m_dssRowDivider == v) { return; }
    m_dssRowDivider = v;
    // Deliberately no m_dss.invalidate() / markOverlayDirty() here, same
    // reasoning as setDssRowSpan() above: the divider changes CADENCE --
    // which rows get pushed, and how fast the glide advances -- not the
    // rendered appearance of a row already sitting in the ring, so there
    // is no cached geometry or baked overlay pixel that depends on it.
    scheduleSettingsSave();
    update();
    ++m_displaySettingsApplyCount;
    emit dssRowDividerChanged(m_dssRowDivider);
}

// See the header comment for the contract. kDssVisibleRows (DssGeometry.h)
// is the ring's fixed visible-row count (96); dividing the waterfall's own
// pixel height by it, rounded and clamped, is what "match the 3D history
// to the waterfall's" means in code -- design doc section 4.5. A null or
// zero-height waterfall (never resized, or resized to nothing) clamps to
// 1 via the lower bound; no special case needed.
int SpectrumWidget::effectiveDssRowDivider() const
{
    if (m_dssRowDivider > 0) {
        return m_dssRowDivider;
    }
    return std::clamp(qRound(double(m_wfVisibleRows) / kDssVisibleRows),
                       1, kDssMaxAutoRowDivider);
}

// See the header comment for the contract: period times divider, so the
// glide reaches 1.0 exactly when accumulateDssRow() is due to push the
// next row.
float SpectrumWidget::dssScrollIncrement(int deltaMs) const
{
    const double periodMs = waterfallRowPeriodMs() * effectiveDssRowDivider();
    return static_cast<float>(deltaMs / periodMs);
}

void SpectrumWidget::setThreeDSliceDepth(bool on)
{
    if (m_threeDSliceDepth == on) { return; }
    m_threeDSliceDepth = on;
    scheduleSettingsSave();
    update();
    ++m_displaySettingsApplyCount;
    emit threeDSliceDepthChanged(m_threeDSliceDepth);
}

// Issue #230 fix: Clarity is a NereusSDR-only override modeled on
// Thetis's AGC pattern at display.cs:6584 [v2.10.3.13], where the AGC
// running-min is a runtime field (_RX1waterfallPreviousMinValue) that
// flows into per-render locals — never the persisted user fields.
// Previously the Clarity controller called setWfLow/HighThreshold,
// which scheduled a settings save on every tick and silently
// overwrote the user's saved thresholds.
void SpectrumWidget::setClarityWaterfallThresholds(float low, float high)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (qFuzzyCompare(m_wfActiveLowThreshold, low) &&
        qFuzzyCompare(m_wfActiveHighThreshold, high)) {
        return;
    }
    m_wfActiveLowThreshold  = low;
    m_wfActiveHighThreshold = high;
    update();
    // No scheduleSettingsSave() — Clarity output is runtime state, not
    // a user preference.
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

void SpectrumWidget::setWfOpacity(int percent)
{
    percent = qBound(0, percent, 100);
    if (m_wfOpacity == percent) { return; }
    m_wfOpacity = percent;
    scheduleSettingsSave();
    markOverlayDirty();
    announceDisplaySetting(QStringLiteral("DisplayWfOpacity"));
}

void SpectrumWidget::setWfUpdatePeriodMs(int ms)
{
    ms = qBound(10, ms, 500);  // matches NereusSDR UI range per plan §10
    if (m_wfUpdatePeriodMs == ms) { return; }
    m_wfUpdatePeriodMs = ms;
    scheduleSettingsSave();
    markOverlayDirty();  // the waterfall time scale's seconds

    // 2026-05-25 KG4VCF bench fix: retune the timer-driven waterfall
    // push to the new period so a slider drag actually changes scroll
    // rate immediately (rather than waiting for the next ctor).
    if (m_waterfallTicker) {
        applyWaterfallTickerPeriod();
    }

    // Sub-epic E: capacity may have changed — debounce history rebuild
    // so slider drag doesn't trash history mid-drag.
    if (m_historyResizeTimer) {
        m_historyResizeTimer->start();
    }
    announceDisplaySetting(QStringLiteral("DisplayWfUpdatePeriodMs"));
}

// Sub-epic E: depth setter, called from Setup → Display dropdown.
void SpectrumWidget::setWaterfallHistoryMs(qint64 ms)
{
    ms = qBound(static_cast<qint64>(60 * 1000),     // 60 s minimum
                ms,
                static_cast<qint64>(20 * 60 * 1000)); // 20 min maximum
    if (m_waterfallHistoryMs == ms) { return; }
    m_waterfallHistoryMs = ms;

    writePerPanSettingNow(QStringLiteral("DisplayWaterfallHistoryMs"));
    AppSettings::instance().save();

    if (m_historyResizeTimer) {
        m_historyResizeTimer->start();
    }
    announceDisplaySetting(QStringLiteral("DisplayWaterfallHistoryMs"));
}

void SpectrumWidget::setWfUseSpectrumMinMax(bool on)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (m_wfUseSpectrumMinMax == on) { return; }
    m_wfUseSpectrumMinMax = on;
    scheduleSettingsSave();

    // Issue #230 fix: enabling the flag immediately syncs the
    // persistent waterfall thresholds from the current spectrum
    // range — same effect as Thetis's checkbox handler at
    // setup.cs:19221-19243 [v2.10.3.13], which routes through the
    // WaterfallUseRX1SpectrumMinMax property setter and triggers
    // setWaterfallGainsIfLinkedToSpectrum (console.cs:9098).
    // Approved Scale mode reads this live range in the effective getter
    // instead; switching modes must preserve Manual's saved endpoints.
    update();
    announceDisplaySetting(QStringLiteral("DisplayWfUseSpectrumMinMax"));
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

void SpectrumWidget::setWfAverageMode(AverageMode m)
{
    if (m_wfAverageMode == m) { return; }
    m_wfAverageMode = m;
    // Reset waterfall avenger on mode change (analyzer.c:1854 [v2.10.3.13]).
    requestWaterfallAveragingClear();
    scheduleSettingsSave();
    update();
}

// Start/stop the 1 Hz child-label refresh timer so the clock ticks live.
void SpectrumWidget::syncWfTimestampTicker()
{
    if (m_wfTimestampPos != TimestampPosition::None) {
        if (!m_wfTimestampTicker) {
            m_wfTimestampTicker = new QTimer(this);
            m_wfTimestampTicker->setInterval(1000);
            connect(m_wfTimestampTicker, &QTimer::timeout, this, [this]() {
                // A hidden pan's stamp waits for showEvent.
                if (isVisible()) {
                    refreshWfTimestampLabel();
                }
            });
        }
        m_wfTimestampTicker->start();
    } else if (m_wfTimestampTicker) {
        m_wfTimestampTicker->stop();
    }
    refreshWfTimestampLabel();
}

void SpectrumWidget::showEvent(QShowEvent* event)
{
    SpectrumBaseClass::showEvent(event);
    // The timestamp's tick skipped the time this pan was hidden.
    refreshWfTimestampLabel();
}

void SpectrumWidget::refreshWfTimestampLabel()
{
    if (!m_wfTimestampLabel) {
        return;
    }
    if (m_wfTimestampPos == TimestampPosition::None || width() <= 0) {
        m_wfTimestampLabel->hide();
        return;
    }
    const QDateTime now = (m_wfTimestampMode == TimestampMode::UTC)
                          ? QDateTime::currentDateTimeUtc()
                          : QDateTime::currentDateTime();
    const QString stamp = now.toString(QStringLiteral("hh:mm:ss"));
    QFont font = WorkspacePreview::readableFont(m_wfTimestampLabel->font(), this);
    font.setPixelSize(WorkspacePreview::readableTextPixelSize(10));
    if (m_wfTimestampLabel->font() != font) {
        m_wfTimestampLabel->setFont(font);
    }
    if (m_wfTimestampLabel->text() != stamp) {
        m_wfTimestampLabel->setText(stamp);
    }
    const QRect wf = spectrumLayout().waterfall;
    const int pad = 4;
    const int textW = QFontMetrics(font).horizontalAdvance(stamp) + 2;
    const int textH = QFontMetrics(font).height();
    const int x = (m_wfTimestampPos == TimestampPosition::Left)
                  ? (wf.left() + pad)
                  : (wf.right() - textW - pad);
    const QRect place(x, wf.top() + 2, textW, textH);
    if (m_wfTimestampLabel->geometry() != place) {
        m_wfTimestampLabel->setGeometry(place);
    }
    if (!m_wfTimestampLabel->isVisible()) {
        m_wfTimestampLabel->show();
    }
}

void SpectrumWidget::setWfTimestampPosition(TimestampPosition p)
{
    if (m_wfTimestampPos == p) { return; }
    m_wfTimestampPos = p;
    syncWfTimestampTicker();
    scheduleSettingsSave();
    markOverlayDirty();
    announceDisplaySetting(QStringLiteral("DisplayWfTimestampPos"));
}

void SpectrumWidget::setWfTimestampMode(TimestampMode m)
{
    if (m_wfTimestampMode == m) { return; }
    m_wfTimestampMode = m;
    scheduleSettingsSave();
    markOverlayDirty();
    refreshWfTimestampLabel();
}

void SpectrumWidget::setShowRxFilterOnWaterfall(bool on)
{
    if (m_showRxFilterOnWaterfall == on) { return; }
    m_showRxFilterOnWaterfall = on;
    scheduleSettingsSave();
    markOverlayDirty();
    announceDisplaySetting(QStringLiteral("DisplayShowRxFilterOnWaterfall"));
}

void SpectrumWidget::setShowTxFilterOnRxWaterfall(bool on)
{
    if (m_showTxFilterOnRxWaterfall == on) { return; }
    m_showTxFilterOnRxWaterfall = on;
    scheduleSettingsSave();
    markOverlayDirty();
    announceDisplaySetting(QStringLiteral("DisplayShowTxFilterOnRxWaterfall"));
}

void SpectrumWidget::setShowRxZeroLineOnWaterfall(bool on)
{
    if (m_showRxZeroLineOnWaterfall == on) { return; }
    m_showRxZeroLineOnWaterfall = on;
    scheduleSettingsSave();
    markOverlayDirty();
    announceDisplaySetting(QStringLiteral("DisplayShowRxZeroLine"));
}

void SpectrumWidget::setShowTxZeroLineOnWaterfall(bool on)
{
    if (m_showTxZeroLineOnWaterfall == on) { return; }
    m_showTxZeroLineOnWaterfall = on;
    scheduleSettingsSave();
    markOverlayDirty();
    announceDisplaySetting(QStringLiteral("DisplayShowTxZeroLine"));
}

// ---- Phase 3G-8 commit 5: grid / scales setters ----

void SpectrumWidget::setGridEnabled(bool on)
{
    if (m_gridEnabled == on) { return; }
    m_gridEnabled = on;
    scheduleSettingsSave();
    markOverlayDirty();
    announceDisplaySetting(QStringLiteral("DisplayGridEnabled"));
}

void SpectrumWidget::setShowZeroLine(bool on)
{
    if (m_showZeroLine == on) { return; }
    m_showZeroLine = on;
    scheduleSettingsSave();
    markOverlayDirty();
}

void SpectrumWidget::setShowFps(bool on)
{
    if (m_showFps == on) { return; }
    m_showFps = on;
    m_fpsFrameCount = 0;
    m_fpsLastUpdateMs = 0;
    m_fpsDisplayValue = 0.0f;
    scheduleSettingsSave();
    markOverlayDirty();
}

void SpectrumWidget::setCorePerfLinesProvider(std::function<QStringList()> provider)
{
    m_corePerfLinesProvider = std::move(provider);
    if (m_showPerfOverlay) {
        markOverlayDirty();
        update();
    }
}

QStringList SpectrumWidget::perfOverlayLines() const
{
    // Reads the cached snapshot non-destructively; the 1 Hz poll timer is
    // the sole snapshotAndClearDeltas() consumer.
    const auto stats = PerfMonitor::instance().lastSnapshot();
    QStringList lines;
    lines << QStringLiteral("paint  avg %1 max %2 ms")
                .arg(stats.paintMsAvg, 0, 'f', 1)
                .arg(stats.paintMsMax, 0, 'f', 1)
          << QStringLiteral("gap    avg %1 max %2 ms")
                .arg(stats.gapMsAvg, 0, 'f', 1)
                .arg(stats.gapMsMax, 0, 'f', 1)
          << QStringLiteral("fft    avg %1 max %2 ms")
                .arg(stats.fftMsAvg, 0, 'f', 1)
                .arg(stats.fftMsMax, 0, 'f', 1)
          << QStringLiteral("ovly   avg %1 max %2 ms")
                .arg(stats.ovlyMsAvg, 0, 'f', 1)
                .arg(stats.ovlyMsMax, 0, 'f', 1)
          << QStringLiteral("audio  fill avg %1 min %2 ms (%3 samp)")
                .arg(stats.audioFillAvgMs, 0, 'f', 1)
                .arg(stats.audioFillMinMs, 0, 'f', 1)
                .arg(stats.audioFillSamples)
          << QStringLiteral("audio  underruns %1 (+%2/s)")
                .arg(stats.audioUnderrunsTotal)
                .arg(stats.audioUnderrunsDelta)
          << QStringLiteral("udp    drops %1 (+%2/s)")
                .arg(stats.udpDropsTotal)
                .arg(stats.udpDropsDelta)
          << QStringLiteral("tx iq  underruns %1 (+%2/s)")
                .arg(stats.txIqUnderrunsTotal)
                .arg(stats.txIqUnderrunsDelta)
          << QStringLiteral("tx iq  produced  %1 (+%2/s)")
                .arg(stats.txIqProducedTotal)
                .arg(stats.txIqProducedDelta)
          << QStringLiteral("mem    %1 MB%2")
                .arg(stats.memFootprintMb, 0, 'f', 0)
                .arg(stats.memCompressing
                     ? QStringLiteral(" COMPRESSING")
                     : QString{})
          << QStringLiteral("mlock  %1 regions / %2 MB pinned")
                .arg(memoryLockStats().regionsLocked)
                .arg(memoryLockStats().bytesLocked
                     / (1024.0 * 1024.0), 0, 'f', 1);
    // Parity ruling C13: in a remote window the Core's drops follow this
    // computer's counters, each group headed.
    const QStringList core =
        m_corePerfLinesProvider ? m_corePerfLinesProvider() : QStringList{};
    if (!core.isEmpty()) {
        lines.prepend(QStringLiteral("this computer:"));
        lines << core;
    }
    return lines;
}

void SpectrumWidget::setShowPerfOverlay(bool on)
{
    if (m_showPerfOverlay == on) { return; }
    m_showPerfOverlay = on;
    // Reset the perf counters when toggled on so stats reflect the
    // operator's current question, not stale residue from before.
    if (on) {
        PerfMonitor::instance().resetAll();
    }
    if (m_perfPollTimer) {
        if (on) {
            m_perfPollTimer->start();
        } else {
            m_perfPollTimer->stop();
        }
    }
    AppSettings::instance().setValue(
        QStringLiteral("ShowPerfOverlay"),
        on ? QStringLiteral("True") : QStringLiteral("False"));
    markOverlayDirty();
}

void SpectrumWidget::setCursorFreqVisible(bool on)
{
    if (m_showCursorFreq == on) { return; }
    m_showCursorFreq = on;
    scheduleSettingsSave();
    markOverlayDirty();
    announceDisplaySetting(QStringLiteral("DisplayShowCursorFreq"));
}

void SpectrumWidget::setDbmScaleVisible(bool on)
{
    if (m_dbmScaleVisible == on) { return; }
    m_dbmScaleVisible = on;
    scheduleSettingsSave();
    markOverlayDirty();
}

// From AetherSDR SpectrumWidget.cpp:364-368 [@0cd4559]
void SpectrumWidget::setBandPlanManager(NereusSDR::BandPlanManager* mgr)
{
    if (m_bandPlanMgr == mgr) { return; }
    if (m_bandPlanMgr) {
        disconnect(m_bandPlanMgr, nullptr, this, nullptr);
    }
    m_bandPlanMgr = mgr;
    if (mgr) {
        connect(mgr, &NereusSDR::BandPlanManager::planChanged,
                this, [this]() {
                    setZoomPreset(ZoomPreset::None);
                    markOverlayDirty();
                    update();
                });
    }
    markOverlayDirty();
    update();
}

void SpectrumWidget::setBandPlanFontSize(int pt)
{
    pt = std::clamp(pt, 0, 16);
    if (m_bandPlanFontSize == pt) { return; }
    m_bandPlanFontSize = pt;
    markOverlayDirty();
    update();
    // Stored once for every pan: every pan takes it (shareWithOtherPans).
    shareWithOtherPans([&](SpectrumWidget* pan) { pan->setBandPlanFontSize(pt); });
}

// Width of the right-edge column reserved for the dBm scale strip in the
// SPECTRUM row. The waterfall row's time-scale strip widens to 72px when
// paused but does NOT narrow the spectrum — it overlays the right edge of
// the waterfall image instead. Keeping the spectrum reservation at
// kDbmStripW means the spectrum trace doesn't shift when the user pauses.
int SpectrumWidget::effectiveStripW() const
{
    // dBm strip + paused-mode timescale-strip extension.
    // The strip is always present in the *waterfall* row (where the
    // time scale is painted); the dBm strip is in the *spectrum* row.
    // They occupy the same right-edge column.
    return m_dbmScaleVisible ? kDbmStripW : 0;
}

void SpectrumWidget::setFreqLabelAlign(FreqLabelAlign a)
{
    if (m_freqLabelAlign == a) { return; }
    m_freqLabelAlign = a;
    scheduleSettingsSave();
    markOverlayDirty();
}

// ---- Display pill plan Task 4: grid spacing and scale text size ----

// From AetherSDR src/gui/SpectrumWidget.cpp:3030-3036 [@1e0718ad]
// NereusSDR, based on AetherSDR: Hz, and only Auto or one of the listed
// spacings is taken; saved per pan through the coalesced save.
void SpectrumWidget::setFreqGridSpacingHz(int hz)
{
    if (!isFreqGridSpacing(hz) || m_freqGridSpacingHz == hz) { return; }
    m_freqGridSpacingHz = hz;
    scheduleSettingsSave();
    markOverlayDirty();
    announceDisplaySetting(QStringLiteral("DisplayFreqGridSpacing"));
}

// From AetherSDR src/gui/SpectrumWidget.cpp:3037-3044 [@1e0718ad]
// NereusSDR, based on AetherSDR: pixels, not points.
void SpectrumWidget::setFreqScaleFontPx(int px)
{
    const int clamped = std::clamp(px, kFreqScaleFontPxMin, kFreqScaleFontPxMax);
    if (m_freqScaleFontPx == clamped) { return; }
    m_freqScaleFontPx = clamped;
    // The cached labels were shaped at the old size.
    m_freqLabelCache.clear();
    scheduleSettingsSave();
    markOverlayDirty();
    update();
    announceDisplaySetting(QStringLiteral("DisplayFreqScaleFontPx"));
}

// From AetherSDR src/gui/SpectrumWidget.cpp:16989-16996 [@1e0718ad]
// NereusSDR, based on AetherSDR: the default text is 10 px in a 16 px
// strip (AetherSDR: 8 pt in 20), so the strip only grows when the chosen
// text plus AetherSDR's 6 px of padding is taller than 16.
// NereusSDR differs here by the maintainer's design choice (2026-11-17):
// 16 px, was 28. At the default size the row still holds a whole line of
// the text as drawn (the workspace look's 11 px minimum) under the ticks.
int SpectrumWidget::freqScaleHeight() const
{
    QFont f = font();
    if (m_freqScaleFontPx <= kPanDefaultFreqScaleFontPx) {
        f.setPixelSize(WorkspacePreview::readableTextPixelSize(kPanDefaultFreqScaleFontPx));
        return std::max(kFreqScaleH, QFontMetrics(f).height() + kFreqScaleTickH);
    }
    f.setPixelSize(m_freqScaleFontPx);
    return std::max(kFreqScaleH, QFontMetrics(f).height() + 6);
}

void SpectrumWidget::setGridColor(const QColor& c)
{
    setSharedAppearanceColor(QStringLiteral("DisplayGridColor"), c, &SpectrumWidget::m_gridColor);
}

void SpectrumWidget::setGridFineColor(const QColor& c)
{
    setSharedAppearanceColor(QStringLiteral("DisplayGridFineColor"), c, &SpectrumWidget::m_gridFineColor);
}

void SpectrumWidget::setHGridColor(const QColor& c)
{
    setSharedAppearanceColor(QStringLiteral("DisplayHGridColor"), c, &SpectrumWidget::m_hGridColor);
}

// From Thetis setup.cs:7920-7923 [v2.10.3.15]: udDisplayGridStep_ValueChanged
// sets Display.SpectrumGridStep, the step display.cs:9653-9668 draws with.
void SpectrumWidget::setDbGridStep(int stepDb)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (stepDb < kMinDbGridStep || stepDb > kMaxDbGridStep || m_dbGridStep == stepDb) { return; }
    m_dbGridStep = stepDb;
    markOverlayDirty();
    scheduleSettingsSave();
    announceDisplaySetting(QStringLiteral("DisplayGridStep"));
    if (effectiveGuard && m_lastAcceptedGridFollowNfDbm) {
        applyGridFollow(*m_lastAcceptedGridFollowNfDbm, true);
    }
}

void SpectrumWidget::setGridTextColor(const QColor& c)
{
    setSharedAppearanceColor(QStringLiteral("DisplayGridTextColor"), c, &SpectrumWidget::m_gridTextColor);
}

// Plan 4 D9c-1: zero-line color split into RX + TX.
// Old setZeroLineColor(c) replaced by setRxZeroLineColor(c) + setTxZeroLineColor(c).
// Both setters write immediately (matching D9b setTxFilterColor / setRxFilterColor)
// rather than using the 500 ms scheduleSettingsSave() — ensures persistence is
// observable synchronously in tests and after crash.
void SpectrumWidget::setRxZeroLineColor(const QColor& c)
{
    setSharedAppearanceColor(QStringLiteral("DisplayRxZeroLineColor"), c, &SpectrumWidget::m_rxZeroLineColor);
}

void SpectrumWidget::setTxZeroLineColor(const QColor& c)
{
    setSharedAppearanceColor(QStringLiteral("DisplayTxZeroLineColor"), c, &SpectrumWidget::m_txZeroLineColor);
}

// Plan 4 D9c-3 + Colors & Theme consolidation: reset every theme colour
// exposed via Setup → Appearance → Colors & Theme.
// Original 4 Plan 4 D9/D9c colors are preserved exactly so
// tst_spectrum_tx_overlay::resetDisplayColorsToDefaults() still passes.
void SpectrumWidget::resetDisplayColorsToDefaults()
{
    // Accepted call 48 supersedes the old reset's trace/fill reach. Those
    // choices and background stay per pan; reset only the shared nine.
    const QPointer<SpectrumWidget> guard(this);
    visitSharedAppearanceSettings([&](const QString& base, QColor SpectrumWidget::*member,
                                      const QColor& fallback) {
        if (guard) { setSharedAppearanceColor(base, fallback, member); }
    });
    // Historical reset notes; exact defaults are now in the shared inventory.
    // Spectrum trace & fill
    // default cyan trace
    // Grid colours — defaults match compile-time member initialisers in SpectrumWidget.h
    // m_gridColor default
    // m_gridFineColor default
    // m_hGridColor default
    // m_gridTextColor default (white-grey since 2026-11-17, was yellow)
    // m_bandEdgeColor default (red)
    // Zero-line colours — Plan 4 D9c-1 (unchanged values, kept for test compat)
    // red — Thetis convention
    // amber — NereusSDR-original
    // Passband overlay colours — Plan 4 D9b (unchanged values, kept for test compat)
    // matches kRxFilterOverlayFill
    // matches kTxFilterOverlayFill
    // Waterfall low colour — no backing setter yet; reset handled on the
    // ColorsThemePage side (resets the swatch to Qt::black).
}

// Plan 4 D9c-4: TNF + SubRX scaffolding setters.  No paint code consumes these
// yet.  Persisted so user choices survive the future feature ship.
void SpectrumWidget::setTnfFilterColor(const QColor& c)
{
    if (!c.isValid() || m_tnfFilterColor == c) { return; }
    m_tnfFilterColor = c;
    writePerPanSettingNow(QStringLiteral("DisplayTnfFilterColor"));
    // No update() — no paint code consumes this yet.
}

void SpectrumWidget::setSubRxFilterColor(const QColor& c)
{
    if (!c.isValid() || m_subRxFilterColor == c) { return; }
    m_subRxFilterColor = c;
    writePerPanSettingNow(QStringLiteral("DisplaySubRxFilterColor"));
    // No update() — no paint code consumes this yet.
}

void SpectrumWidget::setBandEdgeColor(const QColor& c)
{
    setSharedAppearanceColor(QStringLiteral("DisplayBandEdgeColor"), c, &SpectrumWidget::m_bandEdgeColor);
}

bool SpectrumWidget::showBandEdges()
{
    return AppSettings::instance().value(QStringLiteral("DisplayShowBandEdges"), QStringLiteral("True")).toString() == QStringLiteral("True");
}

void SpectrumWidget::setShowBandEdges(bool on)
{
    if (showBandEdges() == on) { return; }
    AppSettings::instance().setValue(QStringLiteral("DisplayShowBandEdges"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    for (SpectrumWidget* pan : spectrumPeaksPans()) {
        pan->markOverlayDirty();
        pan->update();
    }
}

bool SpectrumWidget::showBandPlanEdges()
{
    return BandPlanManager::showEdges();
}

void SpectrumWidget::setShowBandPlanEdges(bool on)
{
    if (showBandPlanEdges() == on) { return; }
    AppSettings::instance().setValue(QStringLiteral("DisplayShowBandPlanEdges"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    for (SpectrumWidget* pan : spectrumPeaksPans()) {
        pan->markOverlayDirty();
        pan->update();
    }
}

// Shared overlay consumers of the final local or remote reduced trace.
void SpectrumWidget::updateReducedSpectrumOverlays()
{
    // Rewind (Task 24): while rewound the trace, and the S-meter that reads
    // it (spectrumFrameRendered), are the moment played.
    substituteDsrPastTrace();
    // Legacy per-pixel peak hold -- track running max in display-pixel
    // space.  Replaces the old per-bin m_peakHoldBins.
    if (m_peakHoldEnabled) {
        if (m_pxPeakHold.size() != m_renderedPixels.size()) {
            m_pxPeakHold = m_renderedPixels;
        } else {
            for (int i = 0; i < m_renderedPixels.size(); ++i) {
                if (m_renderedPixels[i] > m_pxPeakHold[i]) {
                    m_pxPeakHold[i] = m_renderedPixels[i];
                }
            }
        }
    }

    // Active Peak Hold trace -- per-display-pixel decay.  From Thetis
    // Display.cs:5341 [v2.10.3.13] spectralPeaks[i] is indexed by pixel
    // (i runs 0..nDecimatedWidth-1) and the y-mapping uses the per-pixel
    // peak.max_dBm value.  Display.cs:5356 decays peak.max_dBm by
    // dBmSpectralPeakFall per second -> /fps per frame (analyzer-adjacent).
    const int intervalMs = m_displayTimer.interval();
    // Parity Task 17: a remote pan's frames arrive at the Core's rate.
    const int fps = overlayFrameRate();

    // Thetis's frame clock (m_dElapsedFrameStart) runs whether or not a
    // feature is on, so a reset's 500 ms display delay (display.cs:859-877
    // [v2.10.3.15]) passes while it is off too: both clocks tick every frame.
    if (m_activePeakHold.enabled()) {
        if (m_activePeakHold.size() != m_renderedPixels.size()) {
            m_activePeakHold.resize(m_renderedPixels.size());
        }
        m_activePeakHold.update(m_renderedPixels);
    }
    m_activePeakHold.tickFrame(fps);

    // Peak Blob detector -- pixel-space local maxima with hold/decay.
    // Filter-passband math becomes pixel-space: visible window is
    // m_centerHz +/- m_bandwidthHz/2 mapped across displayWidth pixels.
    // From Thetis Display.cs:5453-5508 [v2.10.3.13].
    if (m_peakBlobs.enabled() && !m_renderedPixels.isEmpty()) {
        const int n = m_renderedPixels.size();
        int filterLowPx  = 0;
        int filterHighPx = n - 1;
        if (m_peakBlobs.insideOnly() && m_bandwidthHz > 0.0) {
            std::tie(filterLowPx, filterHighPx) = passbandPixels(
                n, m_centerHz, m_bandwidthHz,
                ownPassbandOriginHz() + m_filterLowHz, ownPassbandOriginHz() + m_filterHighHz);
        }
        m_peakBlobs.update(m_renderedPixels, filterLowPx, filterHighPx);
    }
    {
        const int frameMs = (m_remoteSpectrum && m_remoteFps > 0)
            ? qMax(1, 1000 / m_remoteFps) : (intervalMs > 0 ? intervalMs : 33);
        m_peakBlobs.tickFrame(fps, frameMs);
    }

    // Force GPU overlay texture re-render when any per-frame overlay is
    // active -- paintEvent's CPU path calls paintActivePeakHoldTrace +
    // paintPeakBlobs from drawSpectrum() every frame, but the GPU path
    // bakes overlays into m_overlayStatic.  Without this nudge, peak
    // indicators only update on Setup-driven state changes (bug from
    // 2026-05-02).
    //
    // TODO: separate m_overlayDynamic layer so static chrome (grid,
    // scales, band plan) doesn't repaint every frame.
    // Per-frame NF estimate update — Thetis display.cs:5385 [v2.10.3.13]
    // calls processNoiseFloor at the same point in its render loop (after
    // the per-pixel accumulator finishes).  Always runs (not gated on
    // m_showNoiseFloor) so the lerp/fft state stays current even when the
    // overlay is toggled off — saves a cold-start visual jump on toggle on.
    processNoiseFloor();
#ifdef NEREUS_GPU_SPECTRUM
    // I2 fix: dirty the cached 3D dBm-scale strip only when the floor just
    // updated above actually moved its rounded label set. See
    // updateDssScaleOverlayFreshness() for the full rationale.
    updateDssScaleOverlayFreshness();
#endif

    // 2026-05-25 perf fix: this block USED to force the ENTIRE GPU
    // overlay texture (freq scale, dBm strip, bandplan, time scale,
    // VFO marker, spots, waterfall chrome, peak hold trace, peak blobs,
    // NF text/line — ~16 paint ops + a full window-size QImage fill
    // and GPU texture upload) to rebuild on EVERY spectrum frame
    // whenever any of three features were enabled.  Rate-limited to
    // 10 Hz to keep CPU sane, which made blob decay / peak-hold drop
    // look chunky.
    //
    // 2026-05-26 KG4VCF first attempt: bumped 10 Hz -> 30 Hz to fix
    // chunky blob decay.  Bench: under heavy build load (parallel
    // ninja) the system became unusable -- the 30 Hz full-overlay
    // rebuild saturated the raster pool exactly as the earlier
    // measurement warned.  Reverted to 10 Hz here; the next commit
    // does the proper fix (static/dynamic layer split: chrome cached
    // on state change, dynamic overlays in a smaller spectrum-area
    // texture rebuilt every frame).
#ifdef NEREUS_GPU_SPECTRUM
    if (m_activePeakHold.enabled() || m_peakBlobs.enabled()
        || m_showNoiseFloor) {
        const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
        // 2026-05-26 KG4VCF dual-layer overlay split: peak-hold trace
        // + peak blobs + noise-floor line/text live in their own GPU
        // texture (m_overlayDynamic).  We only mark *that* layer
        // dirty here -- chrome stays cached in m_overlayStatic and is
        // invalidated separately by setters that actually change
        // chrome state (band change, zoom, theme, etc.).  Rate-limit
        // raised to 30 Hz because the dynamic layer is dramatically
        // cheaper than the previous full-overlay rebuild (no chrome
        // paint ops, smaller GPU upload bandwidth).
        if (nowMs - m_overlayDynamicDirtyMs >= 33) {  // 30 Hz cap
            m_overlayDynamicDirty = true;
            m_overlayDynamicDirtyMs = nowMs;
        }
    }
#endif

}

// Feed new FFT frame -- single Thetis-faithful pipeline.
//
// Mirrors Thetis Display.cs:4970-5378 [v2.10.3.13] DrawPanadapterDX2D's
// data flow: WDSP analyzer pre-computes display-pixel data
// (current_display_data[i], indexed by pixel 0..nDecimatedWidth-1, sized
// W / m_nDecimation) and the per-pixel render loop iterates that array.
// Our split-pipeline equivalent: FFTEngine emits raw |X[k]|² linear bins;
// SpectrumWidget runs the WDSP detector + avenger ports
// (analyzer.c:283-462 / :464-554 [v2.10.3.13]) on a visible-bin slice
// and lands the result in m_renderedPixels (dBm, displayWidth).
// Spectrum and waterfall share the slice but run independent detector
// + avenger instances per WDSP per-plane model -- analyzer.c configures
// each ANALYZER_INFO[] entry with its own DetType + AvMode.
//
// All visible-window overlay consumers (legacy peak hold, ActivePeakHold,
// PeakBlobs, show-NF readout, cursor peak text) read m_renderedPixels.
// Full-band dBm chrome (ClarityController, NoiseFloorTracker) stay on
// fftReady (full-bin dBm) via independent connects in MainWindow --
// they're band-wide noise estimators by design and migrating them to
// visible-window pixels would lose information when the user zooms in.
void SpectrumWidget::updateSpectrumLinear(int receiverId,
                                          const QVector<float>& binsLinear,
                                          double windowEnb,
                                          double dbmOffset,
                                          bool computedAfterInputPurge)
{
    // Screen-thread plan Task 15: a frame arriving while earlier ones wait
    // for the reduction thread joins them, so every frame keeps its turn.
    if (m_localReductionInFlight || !m_localReductionQueue.empty()) {
        submitSpectrumLinear(receiverId, binsLinear, windowEnb, dbmOffset,
                             computedAfterInputPurge);
        return;
    }
    std::optional<LocalReductionJob> job = prepareLocalReduction(
        receiverId, binsLinear, windowEnb, dbmOffset, computedAfterInputPurge);
    if (!job) { return; }
    job->sequence = ++m_localFramesSubmitted;
    attachDrawnRows(*job);
    NereusSDR::PanReducedFrame frame = m_localPipeline->process(std::move(job->input));
    finishLocalReduction(*job, std::move(frame));
    flushDeferredWaterfallTicks();
}

void SpectrumWidget::resetLocalSpectrumInput()
{
    if (m_remoteSpectrum) { return; }
    ++m_localReductionGeneration;
    m_localReductionQueue.clear();
    m_localFramesDrawn = m_localFramesSubmitted;
    m_wfDeferredTicks.clear();
    m_pendingWfPixelsDbm.clear();
    m_pendingWfRowMiddle = {};
    m_pendingWfPixelsDbmDirty = false;
    m_pendingWfImdAcceptedOrdinal = 0;
    // Clear live measurement pixels (including Max Bin) and the pending
    // row only. The ticker resumes on a fresh frame. A replan with no
    // previous trace clears both averages and any old crossfade on the
    // pipeline's thread, after the job already there.
    m_renderedPixels.clear();
    m_undentedPixels.clear();
    m_wfRenderedPixels.clear();
    m_lastFullBinsDbm.clear();
    m_noiseFloorMeasurementFresh = false;
    m_pendingReplan = true;
}

void SpectrumWidget::submitSpectrumLinear(int receiverId,
                                          const QVector<float>& binsLinear,
                                          double windowEnb,
                                          double dbmOffset,
                                          bool computedAfterInputPurge)
{
    std::optional<LocalReductionJob> job = prepareLocalReduction(
        receiverId, binsLinear, windowEnb, dbmOffset, computedAfterInputPurge);
    if (!job) { return; }
    job->sequence = ++m_localFramesSubmitted;
    m_localReductionQueue.push_back(std::move(*job));
    reduceNextQueuedFrame();
}

void SpectrumWidget::reduceNextQueuedFrame()
{
    if (m_localReductionInFlight || m_localReductionQueue.empty()) { return; }
    if (!m_reductionThread) {
        m_reductionThread = std::make_unique<NereusSDR::SpectrumReductionThread>(
            QStringLiteral("SpectrumReduce%1").arg(m_panIndex));
    }
    // Every frame waiting goes in one job, so a backlog drains in one round
    // trip rather than one frame per pass of the screen thread's event loop.
    // The pipeline hands each later frame the rows the one before it
    // reduced, which is what this thread would have drawn and handed it.
    // While rewound the drawn trace is the moment played
    // (substituteDsrPastTrace), not the reduced one: frames go one at a time.
    if (m_localReductionQueue.size() > kLocalReductionBacklogWarnFrames
        && !m_localReductionBacklogWarned) {
        m_localReductionBacklogWarned = true;
        qCWarning(lcSpectrum) << "SpectrumWidget: pan" << m_panIndex << "has"
                              << m_localReductionQueue.size()
                              << "spectrum frames waiting for its reduction thread";
    }
    const std::size_t take = m_dsrRewound ? 1 : m_localReductionQueue.size();
    auto jobs = std::make_shared<std::vector<LocalReductionJob>>();
    jobs->reserve(take);
    for (std::size_t i = 0; i < take; ++i) {
        jobs->push_back(std::move(m_localReductionQueue.front()));
        m_localReductionQueue.pop_front();
    }
    // The drawn rows now, after every earlier frame was drawn: what the
    // reduction starts from had it run on this thread.
    attachDrawnRows(jobs->front());
    m_localReductionInFlight = true;
    ++m_localReductionRoundTrips;
    const quint64 generation = m_localReductionGeneration;
    const std::shared_ptr<NereusSDR::PanSpectrumPipeline> pipeline = m_localPipeline;
    // The widget outlives the job: its destructor stops the thread first,
    // and a reply still queued to it is dropped with it.
    m_reductionThread->post([this, pipeline, jobs, generation]() {
        std::vector<NereusSDR::PanReductionInput> inputs;
        inputs.reserve(jobs->size());
        for (LocalReductionJob& job : *jobs) {
            inputs.push_back(std::move(job.input));
        }
        auto frames = std::make_shared<std::vector<NereusSDR::PanReducedFrame>>(
            pipeline->processQueued(std::move(inputs)));
        QMetaObject::invokeMethod(this, [this, jobs, frames, generation]() {
            for (std::size_t i = 0; i < jobs->size(); ++i) {
                // A remote pan or a different local input supersedes
                // every row in flight, including the first.
                if (generation != m_localReductionGeneration) { break; }
                // Frames still to draw count as queued: a frame arriving
                // from a slot of this one joins the queue behind them.
                m_localReductionInFlight = (i + 1 < jobs->size());
                finishLocalReduction((*jobs)[i], std::move((*frames)[i]));
                // The ticks that came after this frame and before the next
                // write their rows now, between the two.
                flushDeferredWaterfallTicks();
            }
            m_localReductionInFlight = false;
            if (m_localReductionQueue.empty()) {
                m_localReductionBacklogWarned = false;
            }
            reduceNextQueuedFrame();
        }, Qt::QueuedConnection);
    });
}

void SpectrumWidget::attachDrawnRows(LocalReductionJob& job)
{
    job.input.renderedPixels = m_renderedPixels;
    job.input.wfRenderedPixels = m_wfRenderedPixels;
}

namespace {

// One plane's reduction settings (prepareLocalReduction's, moved here on
// 2026-11-30 so the rewound average takes the same).
NereusSDR::PanReductionPlane reductionPlaneFor(SpectrumDetector detector,
                                               SpectrumAveraging averaging,
                                               float averageAlpha,
                                               int averageTimeMs,
                                               int displayIntervalMs)
{
    auto avengerMode = [](SpectrumAveraging m) -> int {
        // Wire-format integer codes per WDSP analyzer.c:464 [v2.10.3.13].
        switch (m) {
        case SpectrumAveraging::None:         return 0;
        case SpectrumAveraging::Recursive:    return 1;
        case SpectrumAveraging::TimeWindow:   return 2;
        case SpectrumAveraging::LogRecursive: return 3;
        default: return 0;
        }
    };
    // Reuse recomputeAverageAlphas' existing native timer authority for
    // accepted call 51. Remote rows are already reduced by their endpoint.
    constexpr int kMillisecondsPerSecond = 1000;
    constexpr int kFallbackAverageFps = 30; // recomputeAverageAlphas existing fallback
    const int intervalMs = displayIntervalMs;
    const int averageFps = (intervalMs > 0)
        ? qMax(1, kMillisecondsPerSecond / intervalMs) : kFallbackAverageFps;

    NereusSDR::PanReductionPlane plane;
    plane.detector      = detector;
    plane.averageMode   = avengerMode(averaging);
    plane.averageAlpha  = static_cast<double>(averageAlpha);
    plane.averageFrames = SpectrumAvenger::windowFramesForTimeMs(averageTimeMs, averageFps);
    return plane;
}

} // namespace

NereusSDR::PanReductionPlane SpectrumWidget::spectrumReductionPlane() const
{
    return reductionPlaneFor(m_spectrumDetector, m_spectrumAveraging, m_spectrumAverageAlpha,
                             m_spectrumAverageTimeMs, m_displayTimer.interval());
}

NereusSDR::PanReductionPlane SpectrumWidget::waterfallReductionPlane() const
{
    return reductionPlaneFor(m_waterfallDetector, m_waterfallAveraging, m_waterfallAverageAlpha,
                             m_waterfallAverageTimeMs, m_displayTimer.interval());
}

std::optional<SpectrumWidget::LocalReductionJob> SpectrumWidget::prepareLocalReduction(
    int receiverId, const QVector<float>& binsLinear, double windowEnb,
    double dbmOffset, bool computedAfterInputPurge)
{
    if (m_remoteSpectrum) { return std::nullopt; }
    if (binsLinear.isEmpty()) { invalidateImdMeasurement(); return std::nullopt; }
    if (m_imdLocalSource != receiverId) { invalidateImdMeasurement(); }
    m_imdLocalSource = receiverId;
    m_localSpectrumSource = receiverId;
    // A new FFT size is a new bin width: the 1 Hz normalization shift (grid and
    // dBm scale) and the Hz/bin readout in the static overlay move with it.
    if (m_fullLinearBins.size() != binsLinear.size()
        && (normalizeActive() || m_showBinWidth)) {
        markOverlayDirty();
    }

    // FFT size change detection.  When the FFTEngine replans (e.g. via
    // auto-zoom on bandwidth change), the per-pixel resolution shifts:
    // each output pixel now represents a different number of input bins.
    // The avenger's running per-pixel state becomes stale -- old smoothed
    // values reflect the OLD resolution and cross-blend with NEW values
    // for ~10 frames, manifesting as a "ghost smear" in the waterfall
    // and a visible step in the spectrum trace.  Clearing both avengers
    // here trades a brief 1-2 frame flicker of un-smoothed data for the
    // cleaner cross-resolution transition.
    //
    // Screen-thread plan Task 15: the pipeline captures the last good trace
    // and clears its averagers before it reduces the next frame
    // (PanSpectrumPipeline::process).
    if (!m_fullLinearBins.isEmpty()
        && m_fullLinearBins.size() != binsLinear.size()) {
        m_pendingReplan = true;
    }

    m_fullLinearBins = binsLinear;
    // Wideband calibration compares the survey bin bandwidth with the DDC
    // detector bandwidth, so it needs the ENBW from the same frame.
    m_fftWindowEnb = qMax(windowEnb, 1e-9);

    // Display pixel count -- spectrum panel width minus dBm strip column.
    // Per Thetis Display.cs:4970 DrawPanadapterDX2D(int W, ...) signature
    // and :4993 nDecimatedWidth = W / m_nDecimation [v2.10.3.13].  Thetis
    // S16 display-side decimation (an additional W / N reduction) is a
    // Phase 2 follow-up; for now we use the full panel width.
    //
    // R1 Task 5: this is now computed to FILL IN ReducerConfig::pixels
    // rather than being read from inside the reduction stage.  Local
    // rendering is unchanged -- same expression, same value -- but the
    // reducer no longer knows a widget exists, so nereusd can drive it
    // with a client-requested pixel count instead (design section 9.4a).
    const int displayWidth = qMax(width() - effectiveStripW(), 800);

    // Visible bin slice -- CTUN zoom support.  visibleBinRange() maps the
    // current m_centerHz +/- m_bandwidthHz/2 window against m_ddcCenterHz
    // + m_sampleRateHz.  When zoomed out, slice == full FFT.
    auto [firstBin, lastBin] = visibleBinRange(binsLinear.size());

    // Drop the DDC's filter skirt before anything is derived from the range.
    // The outermost bins sit in the decimation filter's transition band and
    // read near-nothing; at normal zoom they are off-screen, but the extended
    // pan draws the island at its true width and puts them on screen as a
    // dark band at each edge (bench 2026-08-08, "still black gaps between
    // wideband" and the DDC). Thetis discards the same 4% on its own display
    // (specHPSDR.cs:529-535 [v2.10.3.15]).
    //
    // Must happen before sliceCount, and it has to agree with the clipped
    // span listenableIslandPixels lays out, or the island's bins and pixels
    // would disagree and every signal in it would land at the wrong
    // frequency.
    if (m_extendedMode) {
        const int clip = static_cast<int>(
            std::floor(kDdcClipFraction * binsLinear.size()));
        firstBin = std::max(firstBin, clip);
        lastBin  = std::min(lastBin,
                            static_cast<int>(binsLinear.size()) - 1 - clip);
    }

    const int sliceCount = lastBin - firstBin + 1;

    // Extended pan (Sub-Epic F Task 8, finished 2026-08-08): the DDC only
    // covers part of the window once the operator zooms past its rate, so it
    // gets only the pixels it actually spans and the wideband ADC fills the
    // rest. visibleBinRange() clamps to the DDC's bin array, so before this
    // the DDC's spectrum was decimated across the FULL panel -- stretched,
    // and no longer aligned with the frequency scale under it.
    //
    // Outside extended mode listenableIslandPixels() returns the whole width,
    // which makes islandWidth == displayWidth and every line below identical
    // to what it was.

    const auto [islandFirstPx, islandLastPx] =
        listenableIslandPixels(displayWidth);
    const int islandWidth = islandLastPx - islandFirstPx + 1;

    // Pan far enough into a wing and the DDC leaves the window entirely.
    // That is a legitimate extended-view state, not an error: the wideband
    // plane still covers every pixel, so there is a full frame to draw and
    // returning here would freeze the survey on whatever was last rendered.
    // The clip above can also invert the bin range on its own once
    // visibleBinRange has clamped both ends to the same terminal bin.
    //
    // Outside extended mode an empty slice still means nothing to draw, and
    // that path returns exactly as it always did. Found by Codex on PR #318.
    const bool islandVisible = (sliceCount > 0) && (islandWidth > 0);
    if (!islandVisible && !m_extendedMode) { return std::nullopt; }

    LocalReductionJob job;
    NereusSDR::PanReductionInput& in = job.input;
    in.binsLinear = binsLinear;
    in.windowEnb = windowEnb;
    in.dbmOffset = dbmOffset;

    // Crop window + stream geometry, identical for both planes.  These are
    // the four members the reducer used to read directly off the widget.
    NereusSDR::ReducerConfig& cfg = in.geometry;
    cfg.pixels         = displayWidth;
    cfg.centreHz       = m_centerHz;
    cfg.spanHz         = m_bandwidthHz;
    cfg.streamCentreHz = m_ddcCenterHz;
    cfg.sampleRateHz   = m_sampleRateHz;
    // Issue #813: Display Decimation is pixel decimation, as Thetis does.
    // The engine feeding this pan transforms every I/Q pair, so the bins span
    // the full sample rate and the reducer draws fewer, wider columns over the
    // same span. The extended view stays at one column per pixel.
    cfg.decimation     = m_extendedMode ? 1 : std::max(1, m_localFftDecimation);
    // --- Spectrum plane: detector -> avenger -> m_renderedPixels (dBm) ---
    in.spectrum = spectrumReductionPlane();

    // --- Waterfall plane: own detector + avenger -> m_wfRenderedPixels ---
    in.waterfall = waterfallReductionPlane();

    // Pipeline state changed since the last frame reduced.
    in.clearSpectrumAveraging = m_pendingSpectrumAveragingClear;
    in.clearWaterfallAveraging = m_pendingWaterfallAveragingClear;
    in.replan = m_pendingReplan;
    m_pendingSpectrumAveragingClear = false;
    m_pendingWaterfallAveragingClear = false;
    m_pendingReplan = false;

    in.extendedMode = m_extendedMode;
    if (m_extendedMode) {
        // Extended mode composes the DDC island and the wideband wings in
        // linear power before the common avenger runs. The wings come from
        // this pan's wideband bins, so they are taken here with the frame;
        // the pipeline puts them beside the island.
        in.islandVisible = islandVisible;
        in.firstBin = firstBin;
        in.sliceCount = sliceCount;
        in.islandFirstPx = islandFirstPx;
        in.islandLastPx = islandLastPx;
        const bool wingsWritten = displayWidth > 0 && m_bandwidthHz > 0.0;
        QVector<float> spectrumWings(displayWidth);
        fillWidebandWings(spectrumWings, islandFirstPx, islandLastPx, dbmOffset,
                          m_spectrumDetector, &in.spectrumPlaceholder);
        QVector<float> waterfallWings(displayWidth);
        fillWidebandWings(waterfallWings, islandFirstPx, islandLastPx, dbmOffset,
                          m_waterfallDetector);
        if (wingsWritten) {
            in.spectrumWings = std::move(spectrumWings);
            in.waterfallWings = std::move(waterfallWings);
        }
    }

    // Visual notch, spectrum plane.  Thetis dents in place right after the
    // analyzer hands the frame over and before its per-pixel render loop
    // (display.cs:5234-5238 [v2.10.3.15]), keeping one pristine copy that
    // only the noise-floor accumulator reads (display.cs:5259 [v2.10.3.15]).
    // Peak hold, the blob / IMD detector and the max readout deliberately see
    // the dent (display.cs:5269, :5280, :5337 [v2.10.3.15]) and so are still
    // fed from m_renderedPixels below.  Do NOT "protect" them: that would be
    // a divergence, not a fix.
    //
    // Visual notch, waterfall plane.  Thetis re-runs modifyDataForNotches on
    // the waterfall array after `data = current_waterfall_data` (:6567), under
    // the same MOX gate - display.cs:6579-6586 [v2.10.3.15].  A second
    // explicit call here because NereusSDR keeps the waterfall pixels in
    // their own array, so denting the spectrum plane above does not reach
    // them.
    //
    // No undented waterfall copy: upstream needs one for its per-frame
    // waterfall minimum (dataCopy at display.cs:6741, :6833, :6915, :6954,
    // :7163, :7369, each carrying //[2.10.3]MW0LGE use non notched data), and
    // NereusSDR has no such tracker - m_wfLowThreshold is a persisted user
    // setting, and pushWaterfallRow is the only consumer of
    // m_wfRenderedPixels.
    //
    // Screen-thread plan Task 15: the pipeline dents both planes with the
    // markers and window this frame arrived with.
    in.notchDent = visualNotchDentForFrame();

    // The 3DSS wide channel's full-resolution dBm row (PanSpectrumPipeline
    // has the note). Gated on Mode3D: nothing reads m_lastFullBinsDbm in 2D.
    in.fullBinsDbm = (m_spectrumRenderMode == SpectrumRenderMode::Mode3D);

    job.receiverId = receiverId;
    job.computedAfterInputPurge = computedAfterInputPurge;
    job.imdSourceEligible = receiverId >= 0 && !showsTransmitView();
    job.epoch = m_localReductionEpoch;
    return job;
}

void SpectrumWidget::finishLocalReduction(const LocalReductionJob& job,
                                          NereusSDR::PanReducedFrame&& frame)
{
    m_localFramesDrawn = std::max(m_localFramesDrawn, job.sequence);
    // A pan that became remote while this frame was reduced draws only the
    // Core's rows.
    if (m_remoteSpectrum) { return; }

    m_renderedPixels = std::move(frame.renderedPixels);
    m_noiseFloorMeasurement = std::move(frame.noiseFloorMeasurement);
    m_noiseFloorMeasurementFresh = !m_noiseFloorMeasurement.isEmpty();
    m_undentedPixels = std::move(frame.undentedPixels);
    m_wfRenderedPixels = std::move(frame.wfRenderedPixels);
    if (frame.fullBinsDbmValid) {
        m_lastFullBinsDbm = std::move(frame.fullBinsDbm);
    }

    updateReducedSpectrumOverlays();
    acceptImdVisibleSpectrum(++m_imdLocalFrameSequence, job.imdSourceEligible);

    // Push display-pixel waterfall row -- waterfall AGC + NF-AGC +
    // threshold compute now operate on display pixels per Thetis
    // Display.cs:6713-6738 [v2.10.3.13] (waterfall_data[i] indexed by
    // pixel).
    //
    // 2026-05-25 KG4VCF bench fix: cache the latest row instead of
    // pushing immediately.  m_wfPushTimer (started in the ctor) drains
    // the cache at strictly m_wfUpdatePeriodMs cadence so network-burst
    // FFT delivery does not produce visible scroll stutter.
    //
    // 3M-5d: skip when the waterfall is being driven externally by
    // TxAnalyzer's pixout=1 stream (set by MainWindow on MOX-up).  This
    // prevents the WDSP's DetTypeWF + AverageModeWF pixels from being
    // overwritten by NereusSDR's own avenger output, and avoids a
    // double-push race.  RX path stays at false, no behaviour change.
    //
    // Revive merge: 3M-5d gated the direct pushWaterfallRow that used to
    // sit here; the gate now wraps the CACHE WRITE instead, which is the
    // same seam one step earlier. Gating the timer drain rather than the
    // write would have been wrong: the cache would keep the last RX row
    // and the drain would replay it under the TX rows.
    if (!m_txExternalWaterfall) {
        m_pendingWfPixelsDbm = m_wfRenderedPixels;
        m_pendingWfRowMiddle = frame.wfRowMiddle;
        m_pendingWfPixelsDbmDirty = true;
        m_pendingWfImdAcceptedOrdinal = m_imdAcceptedFrameOrdinal;
        // A spectrum from after the key edge: the ticker draws again.
        // One computed before the purge and delivered after the edge is
        // not from after it, and leaves the hold as it is. Nor is one that
        // arrived before the edge and was reduced after it.
        if (job.computedAfterInputPurge && job.epoch == m_localReductionEpoch) {
            m_pendingWfPixelsStaleSinceKeyEdge = false;
        }
    }
    m_hasNewSpectrum = true;

    // 2026-05-22 bench fix: signal that a fresh m_renderedPixels frame is
    // available so MainWindow can push the slice's passband peak into the
    // MaxBin detector. See peakDbmInSlicePassband for the rationale.
    emit spectrumFrameRendered();
}

// 2026-05-22 bench fix: maxBin meter accuracy.
//
// Returns the strongest dBm pixel inside the active slice's IF passband,
// using m_renderedPixels (the post detector + avenger pipeline that the
// operator sees on the spectrum trace). MainWindow consumes this each
// render and pushes the value into WdspEngine's MaxBin detector so the
// analog S-meter reads what's visible on the spectrum.
//
// Hz range: [origin + m_filterLowHz, origin + m_filterHighHz], the origin
// being m_vfoHz plus the CW receive shift in CW (R-CW-24). For LSB
// the filter range is negative so the passband is below the VFO; for USB
// positive so the passband is above. Either way the absolute Hz bounds
// land inside the visible window when the operator is parked on a signal
// they can see.
//
// Pixel-to-Hz mapping: m_renderedPixels has displayWidth entries spanning
// [m_centerHz - m_bandwidthHz/2, m_centerHz + m_bandwidthHz/2]. Out-of-
// window pixel indices are clamped to the array bounds; if the passband
// is entirely outside the visible window the clamp degenerates and we
// return -400 sentinel.
double SpectrumWidget::peakDbmInSlicePassband() const
{
    const double origin = ownPassbandOriginHz();
    return peakDbmInPassband(origin + static_cast<double>(m_filterLowHz),
                             origin + static_cast<double>(m_filterHighHz));
}

double SpectrumWidget::peakDbmInPassband(double loHz, double hiHz) const
{
    // Deliberate NereusSDR-specific divergence from the dent-in-place rule
    // (design section 8.3, decision recorded 2026-07-28): this feeds
    // WdspEngine's MaxBin detector and therefore the analog S-Meter. Thetis
    // reads MaxBin from WDSP upstream of its display code (console.cs:46959,
    // dsp.cs:849-850 [v2.10.3.15]), so its visual notch structurally cannot
    // move its meter; ours would if this scanned the dented array. A display
    // preference must not change a measurement.
    const QVector<float>& src = measurementPixels();
    const int n = src.size();
    if (n < 2 || m_bandwidthHz <= 0.0) { return -400.0; }

    if (!std::isfinite(loHz) || !std::isfinite(hiHz) || hiHz <= loHz) { return -400.0; }

    const double leftHz  = m_centerHz - m_bandwidthHz / 2.0;
    const double rightHz = m_centerHz + m_bandwidthHz / 2.0;
    if (hiHz < leftHz || loHz > rightHz) { return -400.0; }

    const double hzPerPx = m_bandwidthHz / static_cast<double>(n - 1);
    if (hzPerPx <= 0.0) { return -400.0; }

    auto hzToPx = [&](double hz) -> int {
        const double idx = (hz - leftHz) / hzPerPx;
        return qBound(0, static_cast<int>(std::round(idx)), n - 1);
    };
    const int firstPx = hzToPx(loHz);
    const int lastPx  = hzToPx(hiHz);
    if (lastPx < firstPx) { return -400.0; }

    float peak = -400.0f;
    for (int i = firstPx; i <= lastPx; ++i) {
        if (src[i] > peak) { peak = src[i]; }
    }
    return static_cast<double>(peak);
}

// ---------------------------------------------------------------------------
// Visual notch (trace dent) - design section 8.3
// ---------------------------------------------------------------------------
//
// Port of Thetis modifyDataForNotches (display.cs:4733-4817 [v2.10.3.15], the
// dent maths itself at :4790-4816) and the non-drawing arm of its
// handleNotches helper (display.cs:8677-8687 [v2.10.3.15]).  Thetis works in
// Hz-from-the-VFO and divides every pixel index by its display decimation;
// our pixel array is absolute-RF and undecimated (the m_nDecimation == 1 case,
// see updateSpectrumLinear), so a pixel index here IS Thetis's xPos and hzToX
// is the whole coordinate map.
//
// Two terms of the upstream maths are deliberately NOT ported, per section 8.3:
//
//   * handleNotches' localRit / CTUN offset (display.cs:8648-8652
//     [v2.10.3.15]).  It compensates for Thetis's VFO-label-anchored pixel
//     maths combined with its RIT-driven DDS retune.  Our x axis is absolute
//     RF, RIT never retunes the hardware, and WDSP applies shift to the
//     passband rather than to the notch, so adding it would displace every
//     dent by rit_hz.  Recorded so nobody re-adds it.
//   * cwSideToneShift (display.cs:8654 [v2.10.3.15]), dropped entirely rather
//     than threaded as a constant zero: a notch added at F in CW stores at
//     exactly F here (design section 1.2).

void SpectrumWidget::setVisualNotchEnabled(bool on)
{
    if (m_visualNotchEnabled == on) { return; }
    m_visualNotchEnabled = on;
    markOverlayDirty();
}

// From Thetis display.cs:5235 [v2.10.3.15]:
//   if (bDoVisualNotch && m_bShowVisualNotch && !local_mox)
// plus the _tnf_active half of the per-notch _Use flag at display.cs:8686
// [v2.10.3.15].  The per-notch Active half is applied inside the loop below,
// exactly as upstream skips on !nc._Use.
bool SpectrumWidget::visualNotchWillDent() const
{
    return m_visualNotchEnabled
        && !m_moxOverlay
        && m_notchGlobalEnabled
        && !m_notchMarkers.isEmpty();
}

void SpectrumWidget::applyVisualNotchDent(QVector<float>& pixels) const
{
    applyVisualNotchDent(pixels, m_notchMarkers, m_centerHz, m_bandwidthHz,
                         m_notchMinWidthHz);
}

// Screen-thread plan Task 15: the body of the member above, with the
// widget's window, markers and minimum width passed in, so the reduction
// thread can dent a frame with the values the frame arrived with.
std::function<void(QVector<float>&)> SpectrumWidget::visualNotchDentForFrame() const
{
    if (!visualNotchWillDent()) { return {}; }
    const QVector<NotchMarker> markers = m_notchMarkers;
    const double windowCentreHz = m_centerHz;
    const double windowSpanHz = m_bandwidthHz;
    const double notchMinWidthHz = m_notchMinWidthHz;
    return [markers, windowCentreHz, windowSpanHz, notchMinWidthHz](QVector<float>& pixels) {
        applyVisualNotchDent(pixels, markers, windowCentreHz, windowSpanHz, notchMinWidthHz);
    };
}

void SpectrumWidget::applyVisualNotchDent(QVector<float>& pixels,
                                          const QVector<NotchMarker>& markers,
                                          double windowCentreHz, double windowSpanHz,
                                          double notchMinWidthHz)
{
    const int n = pixels.size();
    if (n <= 0 || windowSpanHz <= 0.0) { return; }

    // Round the depth before subtracting on both sides of the notch.
    const float fAttenuation = kNotchDentAttenuationDb;

    // A rect the width of the array, so hzToX maps onto the same columns the
    // trace is drawn from regardless of the widget's live geometry.
    const QRect r(0, 0, n, 1);
    // SpectrumWidget::hzToX on the frame's window.
    const auto hzToX = [windowCentreHz, windowSpanHz](double hz, const QRect& rect) {
        double lowHz = windowCentreHz - windowSpanHz / 2.0;
        double frac = (hz - lowHz) / windowSpanHz;
        return rect.left() + static_cast<int>(frac * rect.width());
    };

    for (const NotchMarker& nc : markers) {
        if (!nc.active) { continue; } // skip inactive

        // From Thetis display.cs:8679-8680 [v2.10.3.15]:
        //   double dNewWidth = n.FWidth < min_notch_wdith ? min_notch_wdith : n.FWidth; // use the min width of filter from WDSP
        //   dNewWidth += 20; // fudge factor to align better with spectrum notch
        const double dNewWidth =
            ((nc.widthHz < notchMinWidthHz) ? notchMinWidthHz : nc.widthHz)
            + kNotchDentFudgeHz;

        const double centreHz = nc.freqMhz * 1e6;
        const int cX     = hzToX(centreHz, r);
        const int leftX  = hzToX(centreHz - dNewWidth / 2.0, r);
        const int rightX = hzToX(centreHz + dNewWidth / 2.0, r);

        // do left
        int wL = cX - leftX;
        wL = qMax(1, wL);
        for (int i = cX; i > cX - wL; --i) {
            if (i < 0 || i > n - 1) { continue; }
            const int x = cX - i;
            const float fTmp = 1.0f / static_cast<float>(std::pow(
                static_cast<double>(wL) / static_cast<double>(wL - x),
                1.5)); // pow2 quite sharp
            const float dentDb = fAttenuation * fTmp;
            pixels[i] -= dentDb;
        }
        // do right
        int wR = rightX - cX;
        wR = qMax(1, wR);
        for (int i = cX; i < cX + wR; ++i) {
            if (i < 0 || i > n - 1) { continue; }
            const int x = i - cX;
            const float fTmp = 1.0f / static_cast<float>(std::pow(
                static_cast<double>(wR) / static_cast<double>(wR - x),
                1.5)); // pow2 quite sharp
            const float dentDb = fAttenuation * fTmp;
            pixels[i] -= dentDb;
        }
    }
}

const QVector<float>& SpectrumWidget::measurementPixels() const
{
    return (m_undentedPixels.size() == m_renderedPixels.size())
               ? m_undentedPixels
               : m_renderedPixels;
}

SpectrumWidget::SpectrumLayout SpectrumWidget::spectrumLayout() const
{
    // Preserve the GPU panel ordering and split: fixed divider/frequency
    // chrome is reserved before dividing the remaining spectrum/waterfall
    // height. Both painters and their interaction geometry use these rects.
    // Task 4: the scale strip is as tall as its text needs.
    const int freqScaleH = freqScaleHeight();
    const int contentH = std::max(0, height() - kDividerH - freqScaleH);
    const int specH = static_cast<int>(contentH * m_spectrumFrac);
    const int plotW = width() - effectiveStripW();
    const int freqY = specH + kDividerH;
    // The Roundtable strip comes out of the waterfall's share only: the
    // spectrum keeps the height the split gives it, shown or hidden.
    const int wfShare = std::max(0, contentH - specH);
    const bool stripLaidOut = m_roundtableStripShown
        && wfShare >= kRoundtableStripHeight + kRoundtableStripMinWaterfall;
    const int stripH = stripLaidOut ? kRoundtableStripHeight : 0;
    const int stripY = freqY + freqScaleH;
    const int wfY = stripY + stripH;
    const int wfH = std::max(0, wfShare - stripH);
    return {contentH,
            QRect(0, 0, plotW, specH),
            QRect(0, specH, width(), kDividerH),
            QRect(0, freqY, plotW, freqScaleH),
            QRect(0, wfY, plotW, wfH),
            QRect(0, wfY, width(), wfH),
            stripLaidOut ? QRect(0, stripY, plotW, stripH) : QRect(),
            stripLaidOut ? QRect(0, stripY, width(), stripH) : QRect()};
}

void SpectrumWidget::setRoundtableStripShown(bool shown)
{
    if (shown == m_roundtableStripShown) {
        return;
    }
    m_roundtableStripShown = shown;
    // The waterfall's height changed: the same rebuild as a resize.
    rebuildWaterfallImage();
    updateVfoPositions();
    // Rewind (Task 24): the hours map and the typed-time box stay by the strip.
    layoutDsrChildren();
    refreshWfTimestampLabel();
    emit roundtableInspectorSpotChanged();
    emit waterfallTopChanged();
    markOverlayDirty();
    refreshRoundtableTagLayer();
    update();
}

QRect SpectrumWidget::roundtableStripRectForTest() const
{
    return spectrumLayout().roundtableStrip;
}

namespace {
// The Roundtable strip's colors (strip design): the fill and its edge lines.
constexpr QRgb kRoundtableStripFill = 0x0c0c0e;
constexpr QRgb kRoundtableStripEdge = 0x2c2c31;
} // namespace

void SpectrumWidget::drawRoundtableStrip(QPainter& p, const QRect& strip)
{
    if (strip.isEmpty()) {
        return;
    }
    p.fillRect(strip, QColor(kRoundtableStripFill));
    const QColor edge(kRoundtableStripEdge);
    p.fillRect(QRect(strip.left(), strip.top(), strip.width(), 1), edge);
    p.fillRect(QRect(strip.left(), strip.bottom(), strip.width(), 1), edge);
}

void SpectrumWidget::resizeEvent(QResizeEvent* event)
{
    SpectrumBaseClass::resizeEvent(event);
    invalidateImdMeasurement();

    // Keep mouse overlay covering entire widget
    if (m_mouseOverlay) {
        m_mouseOverlay->setGeometry(0, 0, width(), height());
        m_mouseOverlay->raise();
    }
    if (m_roundtableTagLayer) {
        m_roundtableTagLayer->setGeometry(0, 0, width(), height());
    }
    emit roundtableInspectorSpotChanged();
    refreshWfTimestampLabel();

    // Keep disconnect label sized to the widget; raise so QRhi surface
    // doesn't paint over it on the next frame.
    if (m_disconnectLabel) {
        m_disconnectLabel->setGeometry(0, 0, width(), height());
        if (m_disconnectLabel->isVisible()) {
            m_disconnectLabel->raise();
        }
    }

    // Recreate waterfall image at new size. Screen-thread plan (D7): a
    // size the current buffers cannot show waits for the settle timer, and
    // the previous waterfall and overlays are drawn scaled until then.
    if (m_resizeSettleTimer) {
        m_resizeSettleTimer->start();
    }
    // A pending history rescale waits for the resizing to rest too: a size
    // held for the settle timer does not restart it in
    // rebuildWaterfallImage(), and it would otherwise rescale the history
    // to a width the drag is already leaving.
    if (m_historyResizeTimer && m_historyResizeTimer->isActive()) {
        m_historyResizeTimer->start();
    }
    rebuildWaterfallImage();

    // Reposition VFO flags after resize
    updateVfoPositions();
    // Rewind (Task 24): the hours map and the typed-time box stay by the strip.
    layoutDsrChildren();
    // A bar the pan no longer holds whole goes back to its flag.
    refreshLevelBarSurfaces();
}

// The waterfall image at the layout's waterfall size, refilled from the
// history. Moved out of resizeEvent unchanged so the Roundtable strip
// (setRoundtableStripShown) takes the same path as a resize.
void SpectrumWidget::rebuildWaterfallImage()
{
    const SpectrumLayout layout = spectrumLayout();
    const int wfW = layout.waterfall.width();
    const int wfH = layout.waterfall.height();
    // 2026-11-30: the ring holds kWaterfallRingMarginRows rows below the
    // wfH rows shown (WaterfallCatchUp.h), so a picture held back by the
    // catch-up has real older rows for its bottom edge. The buffer's
    // bucket is checked at the ring's size, the size it is shaped to.
    const int ringRows = wfH + kWaterfallRingMarginRows;
    if (wfW > 0 && wfH > 0 && (m_waterfall.isNull() ||
        m_waterfall.width() != wfW || m_waterfall.height() != ringRows)) {
        const QSize wfSize(wfW, ringRows);
        // Screen-thread plan (D7): while a resize is settling, a size that
        // needs a new buffer keeps the previous image, which goes on
        // taking rows and is drawn scaled into the new rectangle; the
        // settle timer calls here again. A size within the buffer's bucket
        // is shown at once.
        if (!m_waterfall.isNull() && resizeSettling()
            && !m_waterfallStore.fits(wfSize, QImage::Format_RGB32)) {
            return;
        }
        traceRxHistoryEvent(RxHistoryEvent::LiveImageResize, -1, 0, wfSize);
        // 2026-11-27 KG4VCF (screen-thread plan, D7): no longer memory-
        // locked. The lock (2026-05-26, ec16ef581) faulted in the whole
        // image on every resize step and its unlock trimmed the working
        // set of the whole process: the spectrum drew one frame a second
        // while JJ resized it.
        m_waterfallStore.reshape(m_waterfall, wfSize, QImage::Format_RGB32);
        m_wfVisibleRows = wfH;
        m_waterfall.fill(WorkspacePreview::dataBackground(QColor(0x0f, 0x0f, 0x1a), "app-bg"));
        m_wfWriteRow = 0;
        m_wfCatchUp.reset();
#ifdef NEREUS_GPU_SPECTRUM
        m_wfTexFullUpload = true;
        markOverlayDirty();
#endif
        // Sub-epic E: schedule history-image rebuild so the ring buffer's
        // QImage tracks m_waterfall's new dimensions. Debounced 250 ms so
        // rapid resize events don't thrash. Matches the intent of unmerged
        // AetherSDR PR #1478 [@2bb3b5c] — see plan §authoring-time #2.
        if (m_historyResizeTimer) {
            m_historyResizeTimer->start();
        }
        // The new image is empty. Refill it from the history now, or the
        // waterfall stays dark for as long as a dock edge or the window
        // border is dragged and returns only when the debounce fires. The
        // rebuild reads the history at its own width while the resize is
        // settling (historyResizeSettling()), so this rescales nothing.
        if (m_wfHistoryRowCount > 0) {
            rebuildWaterfallViewport();
        }
    }
}

int SpectrumWidget::overlayStaticAllocationsForTest() const
{
#ifdef NEREUS_GPU_SPECTRUM
    return m_overlayStaticStore.allocations();
#else
    return 0;
#endif
}

int SpectrumWidget::overlayDynamicAllocationsForTest() const
{
#ifdef NEREUS_GPU_SPECTRUM
    return m_overlayDynamicStore.allocations();
#else
    return 0;
#endif
}

static void noteSpectrumPaintMs(qint64 ms);

void SpectrumWidget::paintEvent(QPaintEvent* event)
{
    // A remote pan's due rows go in on the frame that draws them, so the
    // glide (renderGpuFrame) and the rows move by the same clock, as Thetis
    // adds its rows in the render loop (RemoteWaterfallRowClock.h).
    if (!m_waterfallTickerPausedForTest) {
        const QPointer<SpectrumWidget> guard(this);
        pumpRemoteWaterfallOnFrame();
        if (!guard) { return; }
    }
#ifdef NEREUS_GPU_SPECTRUM
    // GPU mode: render() handles everything via QRhi.
    // Do NOT use QPainter on QRhiWidget — it doesn't support paintEngine.
    SpectrumBaseClass::paintEvent(event);
    return;
#endif
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const int w = width();
    const SpectrumLayout layout = spectrumLayout();
    const int specH = layout.spectrum.height();

    // Spectrum area (left of dBm strip — strip lives on the right edge per
    // AetherSDR convention). From AetherSDR SpectrumWidget.cpp:4858 [@0cd4559]
    const QRect specRect = layout.spectrum;
    // Waterfall area
    const QRect wfRect = layout.waterfall;
    // Frequency scale bar
    const QRect freqRect = layout.frequency;

    // Draw divider bar between spectrum and waterfall
    p.fillRect(layout.divider, QColor(0x30, 0x40, 0x50));

    // Draw components
    // Display pill plan Task 5: the background goes in first, under the
    // grid and the trace. Off (the default) draws nothing here.
    if (drawsSpectrumBackground()) {
        paintSpectrumBackground(p, specRect);
    }
    drawGrid(p, specRect);
    drawSpectrum(p, specRect);
    drawWaterfall(p, wfRect);
    // TNF notch overlay immediately before the spots, matching upstream's
    // paint order: AetherSDR src/gui/SpectrumWidget.cpp:12903-12904
    // [@c6481cbf] draws drawTnfMarkers then drawSpotMarkers.  No visibility
    // gate: an empty marker list IS the off state, and the master TNF flag
    // recolours the markers rather than hiding them (Thetis
    // display.cs:8704-8707 [v2.10.3.15]).
    //
    // notchSpecRect() and the local specRect both use spectrumLayout(),
    // so the hit-test and painted marker rectangles agree.
    drawNotchMarkers(p, notchSpecRect());
    // Phase 3J-2 Task E1: spot overlay between spectrum/waterfall and the
    // VFO marker so the spot label tick + pill sit on top of the trace
    // but below the slice/VFO marker chrome. Mirrors AetherSDR
    // SpectrumWidget.cpp:3787 [@0cd4559] paint ordering
    // (drawSpotMarkers between drawTnfMarkers and drawSliceMarkers).
    if (m_showSpots) {
        drawSpotMarkers(p, specRect);
    }
    // Band stack plan Task 11: under the slice markers, which win a click too.
    drawBandStackTicks(p, specRect);
    // Roundtable plan Task 14: the room tags, above the band plan and
    // under the VFO marker; the GPU overlay below draws them too.
    drawRoundtableTags(p, specRect);
    drawVfoMarker(p, specRect, wfRect);
    drawOffScreenIndicator(p, specRect, wfRect);

    // Plan 4 D9 (Cluster E) + follow-up (option A): TX filter overlay on
    // panadapter, MOX-gated.  Pairs with the !m_moxOverlay gate on the RX
    // passband fill in drawVfoMarker — the panadapter shows EITHER the
    // cyan RX shadow (RX state) OR the orange TX band (MOX/TUNE state),
    // never both.  m_txFilterVisible is the user toggle (Setup → Display);
    // m_moxOverlay is the live TX-state gate.
    if (m_txFilterVisible && m_moxOverlay) {
        drawTxFilterOverlay(p, specRect);
    }

    // Phase 3M-4 Task 12 — two-tone IMD overlay show condition.
    // From Thetis display.cs:5008 [v2.10.3.13]:
    //   show_imd_measurements = local_mox && _testing_imd
    //                           && _show_imd_measurements && displayduplex;
    if (m_moxOverlay && m_testingIMD && m_showIMDMeasurements && m_displayDuplex) {
        drawImdOverlay(p, specRect);
    }

    drawFreqScale(p, freqRect);
    if (m_dbmScaleVisible) {
        // drawDbmScale needs the FULL-WIDTH spectrum-vertical rect so the strip
        // lands in the reserved right-edge zone at x=[w-kDbmStripW..w-1].
        // Passing the clipped specRect would put the strip INSIDE the spectrum.
        // dBm strip: 2D draws a linear dBm axis; 3D maps the ticks onto the front
        // (live) trace's ridge band. Same strip chrome and click targets either way.
        // From AetherSDR SpectrumWidget.cpp:15122-15128 [@1872028c]
        if (m_spectrumRenderMode == SpectrumRenderMode::Mode3D) {
            drawDbmScale3D(p, QRect(0, 0, w, specH), dssFloorDbm());
        } else {
            drawDbmScale(p, QRect(0, 0, w, specH));
        }
    }
    drawBandPlan(p, specRect);
    // Sub-epic E: time-scale + LIVE button on the right edge of the
    // waterfall area (always painted; widens automatically when paused).
    // Use a full-width wfRect (not the clipped `wfRect` at line 1141) so the
    // strip lands in the same right-edge column as the dBm scale strip.
    const QRect wfRectFull = layout.waterfallChrome;
    drawTimeScale(p, wfRectFull);
    drawDsrOverlay(p, specRect, wfRectFull);
    // B8 Task 21: guard cursor frequency readout by m_showCursorFreq.
    if (m_showCursorFreq) {
        drawCursorInfo(p, specRect);
    }

    // FPS overlay (Phase 3G-8 commit 5 / G8 ShowFPS). Cheap rolling counter
    // updated once per second. QPainter fallback path only; GPU path prints
    // its own counter via a future commit if the feature is exposed there.
    if (m_showFps) {
        const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
        m_fpsFrameCount++;
        if (m_fpsLastUpdateMs == 0) {
            m_fpsLastUpdateMs = nowMs;
        } else if (nowMs - m_fpsLastUpdateMs >= 1000) {
            const double elapsed = (nowMs - m_fpsLastUpdateMs) / 1000.0;
            m_fpsDisplayValue    = static_cast<float>(m_fpsFrameCount / elapsed);
            m_fpsFrameCount      = 0;
            m_fpsLastUpdateMs    = nowMs;
        }
        const QString fpsText = QStringLiteral("%1 fps")
                                    .arg(m_fpsDisplayValue, 0, 'f', 1);
        QFont ff = WorkspacePreview::readableFont(p.font(), p.device());
        ff.setPixelSize(WorkspacePreview::readableTextPixelSize(11));
        p.setFont(ff);
        p.setPen(m_gridTextColor);
        const int tw = p.fontMetrics().horizontalAdvance(fpsText);
        p.drawText(specRect.right() - tw - 8, specRect.top() + 14, fpsText);
    }

    // ---- Task 2.3: spectrum text overlays ----

    // ShowBinWidth — render bin width in corner.
    // From Thetis setup.cs:7061 [v2.10.3.13] lblDisplayBinWidth.
    if (m_showBinWidth) {
        const double bw = binWidthHz();
        if (bw > 0.0) {
            const QString bwText = QString::number(bw, 'f', 3)
                                 + QStringLiteral(" Hz/bin");
            drawTextOverlay(p, specRect, OverlayPosition::BottomRight,
                            bwText, m_gridTextColor);
        }
    }

    // ShowNoiseFloor -- render NF horizontal line + corner text overlay.
    // Both visuals share m_showNoiseFloor in NereusSDR; Thetis splits this
    // into ShowRX1NoiseFloor (line) + m_bShowNoiseFloorDBM (text), but
    // they're typically toggled together and a single flag matches the
    // existing Setup → Display → Spectrum Defaults checkbox.
    paintNoiseFloorOverlay(p, specRect);

    // ShowPeakValueOverlay — render cached peak text (refreshed by timer).
    // From Thetis console.cs:20073 PeakTextDelay=500ms [v2.10.3.13].
    // Upstream tags preserved: //MW0LGE (from cited console.cs:20070) [v2.10.3.15]
    if (m_showPeakValueOverlay && !m_peakTextCache.isEmpty()) {
        drawTextOverlay(p, specRect, m_peakValuePosition,
                        m_peakTextCache, m_peakValueColor);
    }

    // HIGH SWR / PA safety overlay — painted last so it sits on top of all
    // other chrome. From Thetis display.cs:4183-4201 [v2.10.3.13].
    paintHighSwrOverlay(p);

    // MOX / TX overlay — 3 px red border drawn when transmitting.
    // From Thetis display.cs:1569-1593 [v2.10.3.13] Display.MOX setter.
    // Phase 3M-1a H.1.
    paintMoxOverlay(p);

    // Phase 3Q-8: disconnect overlay is now a child QLabel (m_disconnectLabel)
    // so it composites in both CPU and GPU paint paths. Show/hide handled in
    // setConnectionState; geometry tracked in resizeEvent.

    // Reposition VFO flag widgets every frame — ensures flag tracks marker
    // exactly with no frame delay. From AetherSDR: updatePosition called
    // from within the paint/render cycle.
    updateVfoPositions();
}

// ---- Grid drawing ----
// Adapted from Thetis display.cs grid colors:
//   grid_color = Color.FromArgb(65, 255, 255, 255)  — display.cs:2069
//   hgrid_color = Color.White — display.cs:2102
//   grid_text_color = Color.Yellow — display.cs:2003
// The spacing of the vertical grid lines (drawGrid) and of the frequency
// scale's labels (drawFreqScale). Two ladders, kept as they were when each
// lived inside its draw function: between 100 kHz and 500 kHz of span, and
// at exactly 100 kHz, the two differ.
//
// Display pill plan Task 4: a fixed spacing replaces both.
// From AetherSDR src/gui/SpectrumWidget.cpp:15054-15072 [@1e0718ad]
// (effectiveGridStepMhz). NereusSDR, based on AetherSDR: Auto is this
// widget's own two ladders, untouched, not AetherSDR's 1-2-5 sequence.
double SpectrumWidget::gridFreqStepHz() const
{
    // Manual spacing — always respect the user's choice for grid lines.
    // Labels are thinned separately in drawFreqScale() to prevent overlap.
    if (m_freqGridSpacingHz > 0) {
        return static_cast<double>(m_freqGridSpacingHz);
    }

    // Compute a nice frequency step
    double freqStep = 10000.0;  // 10 kHz default
    if (m_bandwidthHz > 500000.0) {
        freqStep = 50000.0;
    } else if (m_bandwidthHz > 100000.0) {
        freqStep = 25000.0;
    } else if (m_bandwidthHz < 50000.0) {
        freqStep = 5000.0;
    }
    return freqStep;
}

double SpectrumWidget::scaleFreqStepHz() const
{
    if (m_freqGridSpacingHz > 0) {
        return static_cast<double>(m_freqGridSpacingHz);
    }

    double freqStep = 25000.0;
    if (m_bandwidthHz > 500000.0) {
        freqStep = 50000.0;
    } else if (m_bandwidthHz < 50000.0) {
        freqStep = 5000.0;
    } else if (m_bandwidthHz < 100000.0) {
        freqStep = 10000.0;
    }
    return freqStep;
}

void SpectrumWidget::drawGrid(QPainter& p, const QRect& specRect)
{
    // Phase 3G-8 commit 5: honours m_gridEnabled plus configurable grid
    // colours (m_hGridColor / m_gridColor / m_gridFineColor).
    if (!m_gridEnabled) {
        return;
    }

    // Horizontal dBm grid lines (major).
    p.setPen(QPen(m_hGridColor, 1));

    // The lines are Setup's dB Step apart (it was 10 dB, or 5 dB for a
    // range of 50 dB or less, whatever the box said).
    // From Thetis display.cs:9653-9668 [v2.10.3.15]: a line every grid_step
    // dB.
    // MW0LGE [original inline comment from display.cs:9661]
    // Our lines keep their own origin, one step above the bottom, so the
    // picture at the default step is unchanged (forEachDbGridLine).
    forEachDbGridLine([this, &p, &specRect](float dbm) {
        int y = dbmToY(dbm, specRect);
        p.drawLine(specRect.left(), y, specRect.right(), y);
    });

    // Vertical frequency grid lines (major).
    p.setPen(QPen(m_gridColor, 1));

    const double freqStep = gridFreqStepHz();

    double startFreq = std::ceil((m_centerHz - m_bandwidthHz / 2.0) / freqStep) * freqStep;
    for (double f = startFreq; f < m_centerHz + m_bandwidthHz / 2.0; f += freqStep) {
        int x = hzToX(f, specRect);
        p.drawLine(x, specRect.top(), x, specRect.bottom());
    }

    // Fine (minor) vertical grid at 1/5 step. Drawn in m_gridFineColor.
    p.setPen(QPen(m_gridFineColor, 1, Qt::DotLine));
    const double fineStep = freqStep / 5.0;
    double startFine = std::ceil((m_centerHz - m_bandwidthHz / 2.0) / fineStep) * fineStep;
    for (double f = startFine; f < m_centerHz + m_bandwidthHz / 2.0; f += fineStep) {
        int x = hzToX(f, specRect);
        p.drawLine(x, specRect.top(), x, specRect.bottom());
    }

    // Source boundaries are the existing models/Band.cpp union identity
    // table. Reuse the normal one-pixel frequency-grid painter in CPU/GPU
    // cached chrome; the selected shared Appearance color now has a consumer.
    if (showBandEdges()) {
        p.save();
        p.setClipRect(specRect, Qt::IntersectClip);
        p.setPen(QPen(m_bandEdgeColor, 1));
        const QVector<double> edges = hamBandEdgesHz(m_centerHz - m_bandwidthHz / 2.0,
                                                   m_centerHz + m_bandwidthHz / 2.0);
        for (const double edge : edges) {
            const int x = qBound(specRect.left(), hzToX(edge, specRect), specRect.right());
            p.drawLine(x, specRect.top(), x, specRect.bottom());
        }
        p.restore();
    }

    if (m_bandPlanMgr && (m_zoomPreset == ZoomPreset::Band || showBandPlanEdges())) {
        const double minHz = m_centerHz - m_bandwidthHz / 2.0;
        const double maxHz = m_centerHz + m_bandwidthHz / 2.0;
        p.save();
        p.setClipRect(specRect, Qt::IntersectClip);
        p.setPen(QPen(QColor(80, 220, 240), 1, Qt::DashLine));
        const auto drawEdge = [&](double hz) {
            if (hz >= minHz && hz <= maxHz) {
                const int x = qBound(specRect.left(), hzToX(hz, specRect), specRect.right());
                p.drawLine(x, specRect.top(), x, specRect.bottom());
            }
        };
        const auto bandEdges = m_zoomPreset == ZoomPreset::Band
            ? m_bandPlanMgr->bandViewEdgesHz(m_vfoHz) : std::nullopt;
        if (bandEdges) {
            drawEdge(bandEdges->first);
            drawEdge(bandEdges->second);
        } else {
            for (const auto& [low, high] : m_bandPlanMgr->outerEdgesHz()) {
                if (low > maxHz) { break; }
                drawEdge(low);
                drawEdge(high);
            }
        }
        p.restore();
    }

    drawExtendedIslandBounds(p, specRect);
}

// Phase 3F Sub-Epic F Task 9, finished 2026-08-08: mark where the DDC's
// listenable island ends and the wideband wings begin.
//
// Without the markers the two data sources are indistinguishable on screen,
// and they are not interchangeable: inside the island the operator can hear
// what they are looking at and a click retunes the slice; outside it the
// trace is survey data off the wideband ADC and a click retunes the whole
// DDC (mousePressEvent, the Task 12 branch). A boundary the operator cannot
// see is a boundary they cross by accident.
//
// Drawn from drawGrid so it lands in the same cached static-overlay texture
// as the rest of the chrome -- the island edges only move when the pan is
// retuned or zoomed, which already invalidates that cache.
void SpectrumWidget::drawExtendedIslandBounds(QPainter& p, const QRect& specRect)
{
    if (!m_extendedMode || m_sampleRateHz <= 0.0 || m_bandwidthHz <= 0.0) {
        return;
    }

    // The CLIPPED edges, which is where the island actually stops. Drawing
    // the markers at the raw rate/2 put them 4% of the DDC rate out into the
    // wings, so they marked a boundary that is not there.
    const double ddcLowHz  = m_ddcCenterHz - ddcIslandHalfSpanHz();
    const double ddcHighHz = m_ddcCenterHz + ddcIslandHalfSpanHz();
    const double windowLow  = m_centerHz - m_bandwidthHz / 2.0;
    const double windowHigh = m_centerHz + m_bandwidthHz / 2.0;

    p.setPen(QPen(m_gridColor.lighter(160), 1, Qt::DashLine));
    for (const double edgeHz : {ddcLowHz, ddcHighHz}) {
        // An edge outside the window has no boundary to draw: the island
        // runs off that side of the panel.
        if (edgeHz < windowLow || edgeHz > windowHigh) {
            continue;
        }
        const int x = hzToX(edgeHz, specRect);
        p.drawLine(x, specRect.top(), x, specRect.bottom());
    }
}

// ---- Spectrum trace drawing ----
// Phase 3G-8 commit 3: honors m_lineWidth, m_gradientEnabled,
// m_peakHoldEnabled. See drawSpectrum() call site in paintEvent for
// the QPainter fallback path. GPU path uses its own vertex generation
// in renderGpuFrame() — line width and gradient wire-up there lands
// in commit 5.
// 2026-10-11: the GPU path honours m_lineWidth too, as a ribbon of that
// width (SpectrumTraceRibbon.h).
// 2026-10-11: that ribbon is one rectangle per segment (it drew with gaps
// on steep runs); one device pixel and under is the line strip.
void SpectrumWidget::drawSpectrum(QPainter& p, const QRect& specRect)
{
    // Task 10: 3DSS CPU-rendered surface replaces the classic FFT trace
    // entirely in 3D mode. This is the ONLY 3DSS surface a
    // -DNEREUS_GPU_SPECTRUM=OFF build ever draws -- that configuration never
    // reaches renderGpuFrame() (the whole function is compiled out), so this
    // early return is not merely a mesh-unavailable fallback here, it is the
    // sole rendering path for CPU-only builds. Skips the grid entirely, like
    // upstream: the opaque plot region (scaleStripPx 0, so no transparent
    // strip) would only paint over it anyway, and the earlier drawGrid(p,
    // specRect) call in paintEvent has already returned by the time this
    // runs, so nothing is wasted by leaving that call site alone.
    // From AetherSDR SpectrumWidget.cpp:14915-14933 [@1872028c] (paintEvent's
    // is3D branch).
    // Spectrum region: the 3DSS surface, or the classic bg + grid + FFT trace.
    // 3DSS replaces ONLY the spectrum trace — the divider, freq scale, waterfall,
    // overlays, and scales below run identically in both modes.
    if (m_spectrumRenderMode == SpectrumRenderMode::Mode3D) {
        // Cap the software surface (like the GPU path) so a HiDPI/maximized
        // window doesn't rebuild a multi-megapixel QImage every frame; the
        // surface is intrinsically low-res, so stretch it on draw.
        const QImage& surf = buildDssImage(
            specRect.size().boundedTo(QSize(kDssFallbackMaxW, kDssFallbackMaxH)),
            0);
        p.fillRect(specRect, WorkspacePreview::dataBackground(QColor(0x0a, 0x0a, 0x14), "app-bg"));
        if (!surf.isNull()) {
            p.drawImage(specRect, surf);
        }
        return;
    }

    // Display-pixel iteration -- mirrors Thetis Display.cs:5249-5378
    // [v2.10.3.13] which loops `for (int i = 0; i < nDecimatedWidth; i++)`
    // over the post-analyzer current_display_data[] array.  Our
    // m_renderedPixels is the equivalent (post detector + avenger), sized
    // to displayWidth.
    const int n = m_renderedPixels.size();
    if (n < 2) {
        return;
    }

    const float xStep = static_cast<float>(specRect.width())
                      / static_cast<float>(n - 1);

    // Build polyline across display pixels.
    // 2026-05-26 KG4VCF perf polish: use member scratch vectors
    // (m_specPointsScratch / m_specPeakPointsScratch / m_specFillPathScratch
    // / m_specPeakPathScratch) so the per-paint allocations don't
    // churn the heap.  QVector::resize is a no-op when n hasn't
    // changed; QPainterPath::clear keeps the internal element buffer.
    QVector<QPointF>& points = m_specPointsScratch;
    points.resize(n);
    for (int j = 0; j < n; ++j) {
        const float x = specRect.left() + static_cast<float>(j) * xStep;
        const float y = dbmToYf(m_renderedPixels[j], specRect);
        points[j] = QPointF(x, y);
    }

    // Fill under the trace (if enabled).
    // From AetherSDR: fill alpha 0.70, cyan color.
    if (m_panFill) {
        QPainterPath& fillPath = m_specFillPathScratch;
        fillPath.clear();
        fillPath.moveTo(points.first().x(), specRect.bottom());
        for (const QPointF& pt : points) {
            fillPath.lineTo(pt);
        }
        fillPath.lineTo(points.last().x(), specRect.bottom());
        fillPath.closeSubpath();

        if (m_gradientEnabled) {
            QLinearGradient grad(QPointF(0, specRect.top()),
                                 QPointF(0, specRect.bottom()));
            QColor topCol = m_fillColor;
            topCol.setAlphaF(qBound(0.0f, m_fillAlpha, 1.0f));
            QColor botCol = m_fillColor;
            botCol.setAlphaF(0.0f);
            grad.setColorAt(0.0, topCol);
            grad.setColorAt(1.0, botCol);
            p.fillPath(fillPath, QBrush(grad));
        } else {
            QColor fill = m_fillColor;
            fill.setAlphaF(m_fillAlpha * 0.4f);
            p.fillPath(fillPath, fill);
        }
    }

    // Legacy per-pixel peak hold trace, drawn underneath the live trace.
    if (m_peakHoldEnabled && m_pxPeakHold.size() == n) {
        QVector<QPointF>& peakPoints = m_specPeakPointsScratch;
        peakPoints.resize(n);
        for (int j = 0; j < n; ++j) {
            const float x = specRect.left() + static_cast<float>(j) * xStep;
            const float y = dbmToYf(m_pxPeakHold[j], specRect);
            peakPoints[j] = QPointF(x, y);
        }
        QColor peakCol = m_fillColor;
        peakCol.setAlphaF(0.55f);
        QPen peakPen(peakCol, qMax(1.0f, m_lineWidth * 0.75f));
        peakPen.setStyle(Qt::DotLine);
        p.setPen(peakPen);
        p.drawPolyline(peakPoints.data(), n);
    }

    // Draw live trace line.
    // From Thetis Display.cs:5376 [v2.10.3.13] DrawLine(previousPoint, point, lineBrush, ...)
    // -- a polyline through display-pixel points.  We use m_fillColor for
    // consistency with AetherSDR style.
    // Display pill plan Task 5: the trace's own colour once one is chosen
    // (traceColor() is m_fillColor until then).
    // From AetherSDR src/gui/SpectrumWidget.cpp:14404-14407 [@1e0718ad]
    // lineColor — trace stroke, independent of fill (#4239)
    QPen tracePen(traceColor(), m_lineWidth);
    p.setPen(tracePen);
    p.drawPolyline(points.data(), n);

    // Active Peak Hold trace -- separate pass per Q14.1.  Drawn AFTER
    // the live trace so the peak line sits on top.  From Thetis
    // Display.cs:5341 [v2.10.3.13] -- per-pixel peak.max_dBm, y mapped
    // via dbmToPixel.
    // Thetis display.cs:5011 [v2.10.3.15]: while this pan transmits
    // without "Also in TX" the trace is not drawn (bSpectralPeakHold).
    if (m_activePeakHold.active() && m_activePeakHold.size() == n) {
        paintActivePeakHoldTrace(p, specRect);
    }

    // Peak Blobs render pass.  Drawn on top of the live trace line.
    // From Thetis Display.cs:5453-5508 [v2.10.3.13].
    if (m_peakBlobs.enabled() && !m_peakBlobs.displayDelayed()
        && !m_peakBlobs.blobs().isEmpty()) {
        paintPeakBlobs(p, specRect);
    }

    // Zero line (0 dBm) — Phase 3G-8 commit 5 (G7).
    // Plan 4 D9c-1: uses m_rxZeroLineColor (was m_zeroLineColor).
    if (m_showZeroLine) {
        const int zy = dbmToY(0.0f, specRect);
        if (zy >= specRect.top() && zy <= specRect.bottom()) {
            QPen zeroPen(m_rxZeroLineColor, 1, Qt::DashLine);
            p.setPen(zeroPen);
            p.drawLine(specRect.left(), zy, specRect.right(), zy);
        }
    }

    // TX zero line on panadapter — Plan 4 D9c-1.  MOX-gated so the TX
    // centre-frequency marker only appears when transmitting.
    if (m_moxOverlay && m_vfoHz > 0.0) {
        const int tx_x = hzToX(m_vfoHz, specRect);
        if (tx_x >= specRect.left() && tx_x <= specRect.right()) {
            QPen txZeroPen(m_txZeroLineColor, 1, Qt::DashLine);
            p.setPen(txZeroPen);
            p.drawLine(tx_x, specRect.top(), tx_x, specRect.bottom());
        }
    }
}

// ---- Active Peak Hold trace render pass (Q14.1 separate pass) ----
// Iterates the per-display-pixel peak array (m_activePeakHold sized to
// m_renderedPixels.size()).  Mirrors Thetis Display.cs:5341 [v2.10.3.13]
// which renders spectralPeaks[i] (i = display pixel) through the same
// dbmToPixel y-mapping as the live trace.  Optional fill shades the
// region between the peak trace and the current live trace.
void SpectrumWidget::paintActivePeakHoldTrace(QPainter& p, const QRect& specRect)
{
    const int n = m_renderedPixels.size();
    if (n < 2 || m_activePeakHold.size() != n) {
        return;
    }

    const float xStep = static_cast<float>(specRect.width())
                      / static_cast<float>(n - 1);

    // Build polyline for the peak trace (same x mapping as main trace).
    // 2026-05-26 KG4VCF perf polish: reuse member-cached scratch.
    QVector<QPointF>& peakPoints = m_specPeakPointsScratch;
    peakPoints.resize(n);
    for (int j = 0; j < n; ++j) {
        const float x = specRect.left() + static_cast<float>(j) * xStep;
        float peakDbm = m_activePeakHold.peak(j);
        // Clamp -inf to display bottom so the fill path closes cleanly.
        if (!std::isfinite(peakDbm)) {
            peakDbm = m_refLevel - m_dynamicRange;
        }
        const float y = dbmToYf(peakDbm, specRect);
        peakPoints[j] = QPointF(x, y);
    }

    // Optional fill between peak trace and current live trace.
    if (m_activePeakHold.fill()) {
        QPainterPath& fillPath = m_specPeakPathScratch;
        fillPath.clear();
        fillPath.moveTo(peakPoints.first());
        for (int j = 1; j < n; ++j) {
            fillPath.lineTo(peakPoints[j]);
        }
        for (int j = n - 1; j >= 0; --j) {
            const float x = specRect.left() + static_cast<float>(j) * xStep;
            const float y = dbmToYf(m_renderedPixels[j], specRect);
            fillPath.lineTo(QPointF(x, y));
        }
        fillPath.closeSubpath();

        QColor fillCol = m_activePeakHoldColor;
        fillCol.setAlphaF(0.18f);
        p.fillPath(fillPath, fillCol);
    }

    // Draw the peak trace line in its own colour so it stays visible
    // against the live data-line trace (which inherits m_fillColor).
    QPen peakPen(m_activePeakHoldColor, qMax(1.0f, m_lineWidth));
    peakPen.setStyle(Qt::DashLine);
    p.setPen(peakPen);
    p.drawPolyline(peakPoints.data(), n);
}

// ---- Peak Blobs render pass (Task 2.6) ----
// Ported from Thetis Display.cs:5507-5508 [v2.10.3.13] -- ellipse + text
// labels at each local-maximum blob position.  Called from drawSpectrum()
// after the live trace line so blobs sit on top of all other spectrum
// content.  Blob.binIndex is now a display-pixel index 0..n-1 (post
// pipeline migration), not a raw FFT bin -- pixel-to-x via direct
// proportional mapping across specRect.
void SpectrumWidget::paintPeakBlobs(QPainter& p, const QRect& specRect)
{
    const int n = m_renderedPixels.size();
    if (n < 2) {
        return;
    }

    const float xStep = static_cast<float>(specRect.width())
                      / static_cast<float>(n - 1);

    p.setRenderHint(QPainter::Antialiasing, true);

    // 2026-05-25 KG4VCF bench fix: PR #286's QStaticText cache for the
    // dBm and frequency scale labels stopped calling QPainter::setFont
    // (drawStaticText carries its own font); the painter is left at
    // whatever the previous section set, which under the old code was
    // 11 px from paintDbmScale's drawText calls.  Post-cache the
    // painter inherits Qt's default ~9 pt fallback, so the blob dBm
    // labels rendered visibly smaller than they used to.  Set the
    // canonical 11 px explicitly here.
    QFont blobFont = WorkspacePreview::readableFont(p.font(), p.device());
    blobFont.setPixelSize(WorkspacePreview::readableTextPixelSize(11));
    p.setFont(blobFont);

    for (const auto& blob : m_peakBlobs.blobs()) {
        // Skip disabled slots in the persistent blob array (post-Phase 2
        // PeakBlobDetector rewrite mirrors Thetis's fixed-size m_RX1Maximums
        // array with an Enabled flag rather than rebuilding the vector
        // every frame).
        if (!blob.enabled) {
            continue;
        }
        // Guard: only render blobs whose pixel falls within the array.
        if (blob.binIndex < 0 || blob.binIndex >= n) {
            continue;
        }

        const int x = static_cast<int>(specRect.left()
                       + static_cast<float>(blob.binIndex) * xStep);

        // dBm value -> pixel Y.
        // From Thetis Display.cs:5507 [v2.10.3.13] -- position at the peak dBm.
        const int y = dbmToY(blob.max_dBm, specRect);

        // Draw ellipse — From Thetis display.cs:5507 [v2.10.3.13]
        //   _d2dRenderTarget.DrawEllipse(m_objEllipse, m_bDX2_PeakBlob);
        // where m_objEllipse is `new SharpDX.Direct2D1.Ellipse(Vector2.Zero, 5f, 5f)`
        // (radius 5 DIPs) and DrawEllipse defaults to 1px stroke.
        //
        // NereusSDR uses radius 3 (not 5) because Qt6/QPainter on HiDPI
        // (Retina/2x) scales drawEllipse by devicePixelRatio, while Direct2D
        // on Thetis's typical Windows 1x-DPI display does not. Radius 3 in
        // logical pixels yields a visual size matching Thetis's 5-radius
        // physical-pixel render on a 1x display.
        //
        // 2026-05-26 KG4VCF perf polish: drawEllipse replaced with
        // drawPixmap(pre-rendered blob marker) to skip Qt's parallel
        // raster span-blend path.  Lazy first-build: rebuild the
        // pixmap if it's null (e.g. when peakBlobs gets enabled
        // before any color setter fires).  Subsequent calls hit the
        // cached pixmap.
        if (m_blobMarkerPixmap.isNull()) {
            rebuildBlobMarkerPixmap();
        }
        // Pixmap is 8x8 logical; center is (4,4).  Draw at top-left so
        // the center lands at (x, y).
        p.drawPixmap(x - 4, y - 4, m_blobMarkerPixmap);

        // Draw dBm text label — From Thetis display.cs:5508 [v2.10.3.13]
        //   _d2dRenderTarget.DrawText(..., new RectangleF(
        //       m_objEllipse.Point.X + 6, m_objEllipse.Point.Y - 8, ...));
        p.setPen(m_peakBlobTextColor);
        p.drawText(x + 5, y - 6, QString::number(static_cast<double>(blob.max_dBm), 'f', 1));
    }

    p.setRenderHint(QPainter::Antialiasing, false);
}

// Noise-floor overlay (8×8 box + horizontal dashed line + dBm text).
// Source-first port of Thetis display.cs:5423-5448 [v2.10.3.13]:
//   Rectangle nf_box = new Rectangle(40, 0, 8, 8);            // ctor:5219
//   ...
//   int yP = (int)yPixelLerp;
//   nf_box.Y = yP - 8;
//   drawFillRectangleDX2D(nf_colour, nf_box);                              // 5437
//   drawLineDX2D(nf_colour, 40, yP, W - 40, yP, m_styleDots,               // 5438
//                m_fNoiseFloorLineWidth);                  // horiz line
//   if (m_bShowNoiseFloorDBM) {
//       drawStringDX2D(lerp.ToString("F1"), fontDX2d_font9b, nf_colour_text,
//                      nf_box.X + nf_box.Width, nf_box.Y - 6);             // 5443
//   }
// Where:
//   noisefloor_color      = Color.Red                     // display.cs:2316
//   noisefloor_color_text = Color.Yellow                  // display.cs:2329
//   m_styleDots = StrokeStyle { DashOffset=2, DashStyle=Dash }  // 8464
//   m_fNoiseFloorLineWidth = 1.0f                         // display.cs:2310
//
// Lerp/actual/connector/fast-attack/NF-shift port complete; fast-attack
// trigger sources (band change, MOX, freq jump) wire from MainWindow via
// setNoiseFloorFastAttack — auto-clear logic still lives in NoiseFloorTracker.
void SpectrumWidget::paintNoiseFloorOverlay(QPainter& p, const QRect& specRect)
{
    if (!m_showNoiseFloor || m_renderedPixels.isEmpty()) {
        return;
    }

    // Both estimates come from processNoiseFloor — display.cs:5400 + 5403
    // [v2.10.3.13]:
    //   lerp        = m_fLerpAverageRX1   + _fNFshiftDBM;
    //   yPixelActual= dBToPixel(m_fFFTBinAverageRX1 + _fNFshiftDBM, H);
    // m_nfFftBinAverage / m_nfLerpAverage are the byte-for-byte ports of
    // those Thetis statics maintained per-frame in processNoiseFloor().
    const float lerp   = m_noiseFloor.lerpAverage()   + m_nfShiftDbm;
    const float actual = m_noiseFloor.fftBinAverage() + m_nfShiftDbm;

    const int yPLerp   = dbmToY(lerp,   specRect);
    const int yPActual = dbmToY(actual, specRect);

    // Fast-attack colour swap — Thetis display.cs:5431-5432 [v2.10.3.13]:
    //   nf_colour      = bFast ? m_bDX2_Gray : m_bDX2_noisefloor;
    //   nf_colour_text = bFast ? m_bDX2_Gray : m_bDX2_noisefloor_text;
    const QColor lineCol = m_noiseFloor.fastAttack()
        ? m_noiseFloorFastColor : m_noiseFloorColor;
    const QColor textCol = m_noiseFloor.fastAttack()
        ? m_noiseFloorFastColor : m_noiseFloorTextColor;

    // 8×8 NF box at lerp Y — Thetis display.cs:5219 + 5436-5437 [v2.10.3.13].
    constexpr int kNfBoxSize = 8;
    const int boxX = specRect.left() + 40;
    const int boxY = yPLerp - kNfBoxSize;
    const QRect nfBox(boxX, boxY, kNfBoxSize, kNfBoxSize);
    p.fillRect(nfBox, lineCol);

    // Horizontal dashed line at lerp Y — Thetis display.cs:5438 [v2.10.3.13].
    // m_styleDots = StrokeStyleProperties { DashOffset=2, DashStyle=Dash }
    // (display.cs:8464); Direct2D's Dash style is a 2-on/2-off pattern,
    // replicated via QPen dashPattern({2,2}) + dashOffset(2).
    const int x0 = specRect.left() + 40;
    const int x1 = specRect.right() - 40;
    if (x1 > x0) {
        QPen nfPen(lineCol, m_noiseFloorLineWidth);
        nfPen.setStyle(Qt::CustomDashLine);
        nfPen.setDashPattern({2.0, 2.0});
        nfPen.setDashOffset(2.0);
        nfPen.setCapStyle(Qt::FlatCap);
        p.setPen(nfPen);
        p.drawLine(x0, yPLerp, x1, yPLerp);
    }

    // Vertical connector between actual and lerp — Thetis display.cs:5442
    // [v2.10.3.13]:
    //   drawLineDX2D(nf_colour, nf_box.X - 3, (int)yPixelActual,
    //                nf_box.X - 3, yP, 2);  // direction up/down line
    // Width 2.  Solid (no dash).  Only visible when actual != lerp.  Thetis
    // gates this on m_bShowNoiseFloorDBM (the text flag) — we honour the
    // same gate via m_showNoiseFloor since both controls collapse to one
    // toggle in NereusSDR.
    if (yPActual != yPLerp) {
        QPen connectorPen(lineCol, 2);
        connectorPen.setCapStyle(Qt::FlatCap);
        p.setPen(connectorPen);
        p.drawLine(boxX - 3, yPActual, boxX - 3, yPLerp);
    }

    // NF dBm text anchored to the box — Thetis display.cs:5443:
    //   drawStringDX2D(lerp.ToString("F1"), fontDX2d_font9b, nf_colour_text,
    //                  nf_box.X + nf_box.Width, nf_box.Y - 6);
    // F1 format only; Thetis omits the "dBm" suffix (the dBm scale is
    // adjacent on the spectrum strip).
    const QString nfText = QString::number(static_cast<double>(lerp), 'f', 1);
    QFont nfFont = WorkspacePreview::readableFont(p.font(), p.device());
    nfFont.setPixelSize(WorkspacePreview::readableTextPixelSize(11));
    nfFont.setBold(true);
    p.setFont(nfFont);
    p.setPen(textCol);
    p.drawText(boxX + kNfBoxSize + 2, boxY - 6 + p.fontMetrics().ascent(),
               nfText);
}

// ---- Waterfall drawing ----
void SpectrumWidget::drawWaterfall(QPainter& p, const QRect& wfRect)
{
    if (m_waterfall.isNull() || wfRect.width() <= 0 || wfRect.height() <= 0) {
        return;
    }

    // Phase 3G-8 commit 4: global opacity for the waterfall image. Overlays
    // (filter bands, zero line, timestamp) are drawn afterward at full alpha.
    const float opacity = qBound(0, m_wfOpacity, 100) / 100.0f;
    const float savedOpacity = static_cast<float>(p.opacity());
    if (!qFuzzyCompare(opacity, 1.0f)) {
        p.setOpacity(opacity);
    }

    // Ring buffer display — newest row at top, oldest at bottom (normal scroll).
    // From Thetis display.cs:7719-7729: new row written at top, old content shifts down.
    // W5 (reverse scroll) removed in Task 2.8; migration in Task 5.1.
    // 2026-11-30: the ring holds kWaterfallRingMarginRows rows below the
    // shownRows rows the picture shows (WaterfallCatchUp.h); shownRows are
    // drawn, from the newest down.
    const int ringRows = m_waterfall.height();
    const int shownRows = std::clamp(m_wfVisibleRows, 1, ringRows);

    // Screen-thread plan (D9): this path has no glide, so it is held back by
    // the whole catch-up rows (WaterfallCatchUp.h), 0 in steady running:
    // the picture then starts that many rows below the newest, and the
    // ring's margin gives its bottom lines the real older rows.
    const int catchUpRows = std::clamp(
        static_cast<int>(std::floor(waterfallCatchUpRows(QDateTime::currentMSecsSinceEpoch()))),
        0, ringRows - shownRows);
    // Part 1 (top of screen): from writeRow to end of image
    // (2026-11-30: from the first row shown, writeRow plus the catch-up
    // rows; part 2 wraps to the image's first row.)
    const int firstRow = (m_wfWriteRow + catchUpRows) % ringRows;
    const int firstPart = std::min(shownRows, ringRows - firstRow);
    p.drawImage(QRect(wfRect.left(), wfRect.top(), wfRect.width(), firstPart),
                m_waterfall, QRect(0, firstRow, m_waterfall.width(), firstPart));
    if (shownRows > firstPart) {
        p.drawImage(QRect(wfRect.left(), wfRect.top() + firstPart, wfRect.width(),
                          shownRows - firstPart),
                    m_waterfall, QRect(0, 0, m_waterfall.width(), shownRows - firstPart));
    }

    if (!qFuzzyCompare(opacity, 1.0f)) {
        p.setOpacity(savedOpacity);
    }

    m_imdWaterfallGlideRows = catchUpRows;
    drawWaterfallChrome(p, wfRect);
}

// Phase 3G-8 commit 10: waterfall chrome (filter/zero-line
// overlays + opacity dim) factored out of drawWaterfall() so the GPU
// overlay texture can reuse it. Called with a full-opacity painter.
void SpectrumWidget::drawWaterfallChrome(QPainter& p, const QRect& wfRect)
{
    // Opacity dim for the GPU path. The QPainter fallback path dims the
    // waterfall image itself via p.setOpacity() before the blit; this
    // dim overlay matches that visual effect on GPU where the waterfall
    // texture is drawn at full alpha by the m_wfPipeline and the
    // overlay texture is layered on top.
#ifdef NEREUS_GPU_SPECTRUM
    const int op = qBound(0, m_wfOpacity, 100);
    if (op < 100) {
        const int dimAlpha = 255 - static_cast<int>(255.0 * op / 100.0);
        p.fillRect(wfRect, QColor(10, 10, 20, dimAlpha));
    }
#endif

    // RX filter passband as a translucent vertical band spanning the
    // waterfall height. Uses the passband origin (m_vfoHz plus the CW
    // receive shift, R-CW-24) + m_filterLowHz/m_filterHighHz.
    if (m_showRxFilterOnWaterfall && m_vfoHz > 0.0) {
        const double loHz = ownPassbandOriginHz() + m_filterLowHz;
        const double hiHz = ownPassbandOriginHz() + m_filterHighHz;
        const int x1 = hzToX(loHz, wfRect);
        const int x2 = hzToX(hiHz, wfRect);
        if (x2 > x1) {
            QColor band(0x00, 0xb4, 0xd8, 50);
            p.fillRect(QRect(x1, wfRect.top(), x2 - x1, wfRect.height()), band);
        }
    }

    // Plan 4 D9 (Cluster E): TX filter column on waterfall, MOX-gated.
    // m_showTxFilterOnRxWaterfall: user preference (Setup → Display).
    // m_moxOverlay: reused from H.1 (3M-1a); set by MoxController.
    if (m_showTxFilterOnRxWaterfall && m_moxOverlay) {
        drawTxFilterWaterfallColumn(p, wfRect);
    }
    // Plan 4 D9c-1: RX zero-line uses m_rxZeroLineColor (was hardcoded red 180).
    if (m_showRxZeroLineOnWaterfall && m_vfoHz > 0.0) {
        const int x = hzToX(m_vfoHz, wfRect);
        if (x >= wfRect.left() && x <= wfRect.right()) {
            QPen zeroPen(m_rxZeroLineColor, 1);
            p.setPen(zeroPen);
            p.drawLine(x, wfRect.top(), x, wfRect.bottom());
        }
    }

    // Plan 4 D9c-1: TX zero-line on waterfall — MOX-gated.
    if (m_showTxZeroLineOnWaterfall && m_moxOverlay && m_vfoHz > 0.0) {
        const int x = hzToX(m_vfoHz, wfRect);
        if (x >= wfRect.left() && x <= wfRect.right()) {
            QPen txZeroPen(m_txZeroLineColor, 1);
            p.setPen(txZeroPen);
            p.drawLine(x, wfRect.top(), x, wfRect.bottom());
        }
    }

    // The clock is m_wfTimestampLabel. Baking it here made the one-second
    // tick rebuild this whole overlay.
    // Current accepted receiver positions mark RF columns, never historical
    // peak strength. The history marks below identify status edges by row.
    const ImdMeasurementFrame& imd = m_imdPresenter.frame();
    if (m_moxOverlay && m_testingIMD
        && m_showIMDMeasurements && m_displayDuplex
        && imd.context.sourceEligible
        && imd.context.contextRevision == m_imdContextRevision) {
        p.save();
        p.setClipRect(wfRect);
        if (m_imdGuidesVisible) {
            for (int index = 0; index < 6; ++index) {
                const auto& frequency = imd.expectedFrequencyHz[index];
                const auto& peak = imd.peaks[index];
                if (!frequency && !peak) { continue; }
                const int x = hzToX(frequency ? *frequency : peak->frequencyHz, wfRect);
                if (x < wfRect.left() || x > wfRect.right()) { continue; }
                QColor ink = PureSignalViewStyle::product(index);
                ink.setAlpha(index == static_cast<int>(m_imdSelectedProduct) ? 100 : 48);
                p.setPen(QPen(ink, 1.0, Qt::DashLine));
                p.drawLine(x, wfRect.top(), x, wfRect.bottom());
            }
        }
        for (const ImdWaterfallEvent& event : m_imdWaterfallAnnotations.events()) {
            if (event.contextRevision != m_imdContextRevision) { continue; }
            const std::optional<qreal> rowY = imdEventY(
                event.rowSequence, m_imdWaterfallGlideRows);
            if (!rowY) { continue; }
            // Classic look ink, unchanged; the workspace look takes the status roles.
            constexpr QColor kCorrectionAppliedInk(100, 210, 170);
            constexpr QColor kCorrectionOffInk(220, 165, 110);
            constexpr int kCorrectionMarkAlpha = 190;
            QColor marker = event.correctionsApplied
                ? WorkspacePreview::statusColour(kCorrectionAppliedInk, "ok")
                : WorkspacePreview::statusColour(kCorrectionOffInk, "warn");
            marker.setAlpha(kCorrectionMarkAlpha);
            p.setPen(QPen(marker, 1.0));
            p.drawLine(QPointF(wfRect.left(), wfRect.top() + *rowY),
                       QPointF(wfRect.right(), wfRect.top() + *rowY));
            const QString caption = event.correctionsApplied
                ? tr("Correction applied") : tr("Correction off");
            QFont captionFont = WorkspacePreview::readableFont(p.font(), p.device());
            captionFont.setPixelSize(WorkspacePreview::readableTextPixelSize(11));
            p.setFont(captionFont);
            const QFontMetrics metrics = p.fontMetrics();
            const int tagWidth = qMin(metrics.horizontalAdvance(caption) + 28,
                                      wfRect.width() - 8);
            if (tagWidth < 24 || wfRect.height() < metrics.height() + 4) { continue; }
            const int tagHeight = metrics.height() + 4;
            const qreal tagTop = qBound(qreal(wfRect.top()),
                wfRect.top() + *rowY - tagHeight / 2.0,
                qreal(wfRect.bottom() - tagHeight + 1));
            const QRectF tag(wfRect.left() + 4, tagTop, tagWidth, tagHeight);
            p.fillRect(tag, WorkspacePreview::roleColour(
                QColor(10, 15, 25, 224), "panel"));
            p.setPen(PureSignalViewStyle::text());
            p.drawText(tag.adjusted(6, 1, -6, -1), Qt::AlignVCenter | Qt::AlignLeft,
                metrics.elidedText(caption, Qt::ElideRight, tagWidth - 12));
        }
        p.restore();
    }


}

// ---- Frequency scale bar ----
void SpectrumWidget::drawFreqScale(QPainter& p, const QRect& r)
{
    p.fillRect(r, QColor(0x10, 0x15, 0x20));

    // Phase 3G-8 commit 5: Off alignment suppresses labels entirely.
    if (m_freqLabelAlign == FreqLabelAlign::Off) {
        return;
    }

    m_freqScaleLabelsDrawn = 0;

    // Display pill plan Task 4: the operator's text size, 10 px by default.
    // From AetherSDR src/gui/SpectrumWidget.cpp:17009-17011 [@1e0718ad]
    QFont font = WorkspacePreview::readableFont(p.font(), p.device());
    font.setPixelSize(WorkspacePreview::readableTextPixelSize(m_freqScaleFontPx));
    // NereusSDR differs here by the maintainer's design choice (2026-11-17):
    // plain weight. The painter arrives carrying the band plan's bold label
    // font (drawBandPlan), which made these numbers bold.
    font.setWeight(QFont::Normal);
    p.setFont(font);
    // From Thetis display.cs:2003 — grid_text_color (now configurable).
    p.setPen(m_gridTextColor);

    const double freqStep = scaleFreqStepHz();

    // Phase 3G-8 commit 5: Thetis 5-mode label alignment.
    // Left / Center / Right / Auto (center with fallback) / Off.
    const Qt::Alignment baseFlags =
        (m_freqLabelAlign == FreqLabelAlign::Left)  ? (Qt::AlignLeft  | Qt::AlignVCenter) :
        (m_freqLabelAlign == FreqLabelAlign::Right) ? (Qt::AlignRight | Qt::AlignVCenter) :
                                                       (Qt::AlignHCenter | Qt::AlignVCenter);

    qreal lastNarrowLabelRight = r.left() - 8.0;
    const qreal narrowLabelRight = std::min<qreal>(r.right(), waterfallLiveButtonRect(QRect(0, r.bottom() + 1, width(), 1)).left() - 6.0);
    // Display pill plan Task 4: with a fixed spacing the labels are thinned
    // so they do not run into each other. Auto never thins.
    // From AetherSDR src/gui/SpectrumWidget.cpp:17021-17028, 17039 [@1e0718ad]
    // NereusSDR, based on AetherSDR: a label is kept by its frequency
    // (every Nth multiple of the spacing), not by its place among the
    // lines on screen, so the labelled lines stay the same ones while the
    // pan scrolls.
    // Compute label thinning: draw a tick on every grid line but only label
    // every Nth line so labels don't overlap (~60px minimum between labels).
    int labelEvery = 1;
    if (m_freqGridSpacingHz > 0 && r.width() > 0 && m_bandwidthHz > 0.0) {
        const double pxPerStep = (freqStep / m_bandwidthHz) * r.width();  // label spacing in mapped px (#3482)
        if (pxPerStep < 60.0) {
            labelEvery = static_cast<int>(std::ceil(60.0 / pxPerStep));
        }
    }
    // A fixed spacing that is not a whole number of 10 kHz (1, 2, 5 and
    // 25 kHz) needs the third decimal; Auto keeps the decimals it had.
    const bool fixedNeedsKhzDigit = m_freqGridSpacingHz > 0
        && (m_freqGridSpacingHz % 10000) != 0;

    // NereusSDR differs here by the maintainer's design choice (2026-11-17):
    // short ticks along the row's top edge, at every label position and
    // evenly between neighbouring ones (kFreqScaleTicksPerLabel per label
    // step), all the same length, in the label colour at about half opacity.
    // They follow the labels' thinning: a thinned-out grid line gets a tick
    // when it falls on one of the in-between marks.
    {
        const double tickStep = freqStep * labelEvery / kFreqScaleTicksPerLabel;
        QColor tickColor = m_gridTextColor;
        tickColor.setAlpha(kFreqScaleTickAlpha);
        const double lowHz = m_centerHz - m_bandwidthHz / 2.0;
        const double highHz = m_centerHz + m_bandwidthHz / 2.0;
        if (tickStep > 0.0) {
            for (double t = std::ceil(lowHz / tickStep) * tickStep; t < highHz; t += tickStep) {
                p.fillRect(QRect(hzToX(t, r), r.top(), 1, kFreqScaleTickH), tickColor);
            }
        }
    }

    double startFreq = std::ceil((m_centerHz - m_bandwidthHz / 2.0) / freqStep) * freqStep;
    for (double f = startFreq; f < m_centerHz + m_bandwidthHz / 2.0; f += freqStep) {
        // Label only every Nth line to prevent overlap
        if (labelEvery > 1
            && (std::llround(f / freqStep) % labelEvery) != 0) {
            continue;
        }

        int x = hzToX(f, r);
        // Format as MHz with appropriate decimals
        double mhz = f / 1.0e6;
        QString label;
        if (fixedNeedsKhzDigit) {
            label = QString::number(mhz, 'f', 3);
        } else if (freqStep >= 100000.0) {
            label = QString::number(mhz, 'f', 1);
        } else if (freqStep >= 10000.0) {
            label = QString::number(mhz, 'f', 2);
        } else {
            label = QString::number(mhz, 'f', 3);
        }

        // Cached QStaticText render — see m_freqLabelCache comment in
        // SpectrumWidget.h.  Working set grows as the user pans but
        // converges quickly because the format strings repeat.
        auto cit = m_freqLabelCache.find(label);
        if (cit == m_freqLabelCache.end()) {
            QStaticText st(label);
            st.setPerformanceHint(QStaticText::AggressiveCaching);
            cit = m_freqLabelCache.insert(label, std::move(st));
        }
        cit.value().prepare(p.transform(), font);

        // Position the cached text inside the same 60-wide rect that
        // drawText was using, honoring the configured alignment.  The
        // rect itself isn't drawn; it's only used to anchor the label.
        // The numbers sit below the ticks, centred in the room left.
        const QRectF textRect(x - 30, r.top() + kFreqScaleTickH, 60,
                              r.height() - kFreqScaleTickH);
        const QSizeF labelSize = cit.value().size();
        qreal lx = textRect.left();   // AlignLeft default
        if (baseFlags & Qt::AlignHCenter) {
            lx = textRect.center().x() - labelSize.width() / 2.0;
        } else if (baseFlags & Qt::AlignRight) {
            lx = textRect.right() - labelSize.width();
        }
        // Narrow rail/inspector layouts keep readable labels without changing the RF grid.
        if (r.width() < 520) {
            if (lx < lastNarrowLabelRight + 8.0 || lx + labelSize.width() > narrowLabelRight) { continue; }
            lastNarrowLabelRight = lx + labelSize.width();
        }
        const qreal ly = textRect.center().y() - labelSize.height() / 2.0;
        p.drawStaticText(QPointF(lx, ly), cit.value());
        // 2026-10-16: counted only once drawn, after the narrow-layout skip
        // above, so the test counter matches the labels on screen.
        ++m_freqScaleLabelsDrawn;
    }
}

// ---- dBm scale strip ----
// From AetherSDR SpectrumWidget.cpp:4856-4925 [@0cd4559]
void SpectrumWidget::drawDbmScale(QPainter& p, const QRect& specRect)
{
    const QRect strip = NereusSDR::DbmStrip::stripRect(specRect, kDbmStripW);

    // Semi-opaque background
    p.fillRect(strip, QColor(0x0a, 0x0a, 0x18, 220));

    // Left border line
    p.setPen(QColor(0x30, 0x40, 0x50));
    p.drawLine(strip.left(), specRect.top(), strip.left(), specRect.bottom());

    // ── Up/Down arrows side by side at top ─────────────────────────────
    const int halfW    = kDbmStripW / 2;
    const int upCx     = strip.left() + halfW / 2;          // left half center
    const int dnCx     = strip.left() + halfW + halfW / 2;  // right half center
    const int arrowTop = specRect.top() + 2;
    const int arrowBot = specRect.top() + kDbmArrowH - 2;

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x60, 0x80, 0xa0));

    // Up arrow (▲) — left side
    QPolygon upTri;
    upTri << QPoint(upCx - 5, arrowBot)
          << QPoint(upCx + 5, arrowBot)
          << QPoint(upCx,     arrowTop);
    p.drawPolygon(upTri);

    // Down arrow (▼) — right side
    QPolygon dnTri;
    dnTri << QPoint(dnCx - 5, arrowTop)
          << QPoint(dnCx + 5, arrowTop)
          << QPoint(dnCx,     arrowBot);
    p.drawPolygon(dnTri);

    // ── dBm labels ───────────────────────────────────────────────────────
    QFont f = WorkspacePreview::readableFont(p.font(), p.device());
    f.setPointSize(7); f = WorkspacePreview::readableFont(f, p.device());
    p.setFont(f);
    const QFontMetrics fm(f, p.device());

    const int labelTop = specRect.top() + kDbmArrowH + 4;
    const float stepDb = NereusSDR::DbmStrip::adaptiveStepDb(m_dynamicRange);

    const float bottomDbm  = m_refLevel - m_dynamicRange;
    const float firstLabel = std::ceil(bottomDbm / stepDb) * stepDb;

    // drawStaticText anchors at the top-left of the glyph run; drawText
    // anchors at the baseline.  The original baseline-y was
    // (y + ascent/2); to keep visual-identical placement, drawStaticText
    // takes y = (y + ascent/2) - ascent = y - ascent/2.
    const qreal staticAscent = fm.ascent();

    for (float dbm = firstLabel; dbm <= m_refLevel; dbm += stepDb) {
        // Route through dbmToY() so m_dbmCalOffset is applied consistently with
        // the grid/trace/peak-hold paths — otherwise a non-zero cal offset would
        // drift strip ticks off the actual grid lines.
        const int y = dbmToY(dbm, specRect);
        if (y < labelTop || y > specRect.bottom() - 5) continue;

        // Tick mark
        p.setPen(QColor(0x50, 0x70, 0x80));
        p.drawLine(strip.left(), y, strip.left() + 4, y);

        // Label — QStaticText cache: HarfBuzz shapes each unique string
        // exactly once over the widget lifetime.  See m_dbmLabelCache
        // comment in SpectrumWidget.h for rationale + AetherSDR cite.
        const QString label = QString::number(static_cast<int>(dbm));
        auto cit = m_dbmLabelCache.find(label);
        if (cit == m_dbmLabelCache.end()) {
            QStaticText st(label);
            st.setPerformanceHint(QStaticText::AggressiveCaching);
            cit = m_dbmLabelCache.insert(label, std::move(st));
        }
        // prepare() with the painter's actual transform avoids a
        // first-paint rebuild on HiDPI displays.
        cit.value().prepare(p.transform(), f);

        p.setPen(QColor(0x80, 0xa0, 0xb0));
        p.drawStaticText(
            QPointF(strip.left() + 6, y - staticAscent / 2.0),
            cit.value());
    }
}

// ---- dBm scale strip: shared chrome + labels for the 3D scale ----
// From AetherSDR SpectrumWidget.cpp:17223-17261 [@1872028c]
//
// Upstream shares this chrome (background/border/up-down arrows) between
// its own drawDbmScale() (2D) and drawDbmScale3D(). Ported fresh here as a
// NEW function rather than factored out of drawDbmScale() above: that
// function is used by the 2D path on every frame and must not change.
// The only current caller is drawDbmScale3D() below.
void SpectrumWidget::drawDbmScaleChrome(QPainter& p, const QRect& specRect)
{
    const QRect strip = NereusSDR::DbmStrip::stripRect(specRect, kDbmStripW);

    // Opaque background: since #3482 the FFT trace/waterfall end at the strip's
    // left edge, so nothing meaningful renders beneath it — a solid fill gives a
    // crisp right edge instead of letting the bg/grid bleed through and read as
    // right-side asymmetry against the hard left window border.
    p.fillRect(strip, QColor(0x0a, 0x0a, 0x18, 220));

    // Left border line
    p.setPen(QColor(0x30, 0x40, 0x50));
    p.drawLine(strip.left(), specRect.top(), strip.left(), specRect.bottom());

    // ── Up/Down arrows side by side at top ─────────────────────────────
    const int halfW = kDbmStripW / 2;
    const int upCx  = strip.left() + halfW / 2;         // left half center
    const int dnCx  = strip.left() + halfW + halfW / 2; // right half center
    const int arrowTop = specRect.top() + 2;
    const int arrowBot = specRect.top() + kDbmArrowH - 2;

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x60, 0x80, 0xa0));

    // Up arrow (▲) — left side
    QPolygon upTri;
    upTri << QPoint(upCx - 5, arrowBot)
          << QPoint(upCx + 5, arrowBot)
          << QPoint(upCx,     arrowTop);
    p.drawPolygon(upTri);

    // Down arrow (▼) — right side
    QPolygon dnTri;
    dnTri << QPoint(dnCx - 5, arrowTop)
          << QPoint(dnCx + 5, arrowTop)
          << QPoint(dnCx,     arrowBot);
    p.drawPolygon(dnTri);
}

// From AetherSDR SpectrumWidget.cpp:17263-17312 [@1872028c]
void SpectrumWidget::drawDbmScaleLabels(QPainter& p, const QRect& specRect,
                                        float topDbm, float rangeDb)
{
    if (rangeDb <= 0.0f) {
        return;
    }
    const QRect strip = NereusSDR::DbmStrip::stripRect(specRect, kDbmStripW);

    // ── dBm labels — full-height LINEAR axis: topDbm at the top, topDbm-rangeDb
    //    at the baseline, evenly spaced across specRect.height(). ──────────
    QFont f = WorkspacePreview::readableFont(p.font(), p.device());
    f.setPointSize(7); f = WorkspacePreview::readableFont(f, p.device());
    p.setFont(f);
    const QFontMetrics fm(f, p.device());

    const int labelTop = specRect.top() + kDbmArrowH + 4;

    // Use adaptive step: aim for ~4-6 labels
    const float stepDb = NereusSDR::DbmStrip::adaptiveStepDb(rangeDb);

    const float bottomDbm = topDbm - rangeDb;
    const float firstLabel = std::ceil(bottomDbm / stepDb) * stepDb;

    auto drawTickLabel = [&](float dbm, int y, int textBaseline) {
        p.setPen(QColor(0x50, 0x70, 0x80));
        p.drawLine(strip.left(), y, strip.left() + 4, y);

        const QString label = QString::number(static_cast<int>(std::lround(dbm)));
        p.setPen(QColor(0x80, 0xa0, 0xb0));
        p.drawText(strip.left() + 6, textBaseline, label);
    };

    for (float dbm = firstLabel; dbm <= topDbm; dbm += stepDb) {
        const float frac = (topDbm - dbm) / rangeDb;
        const int y = specRect.top() + static_cast<int>(frac * specRect.height());
        if (y < labelTop || y > specRect.bottom() - 5) { continue; }

        drawTickLabel(dbm, y, y + fm.ascent() / 2);
    }

    const int bottomY = specRect.bottom();
    if (bottomY >= labelTop) {
        drawTickLabel(bottomDbm, bottomY, bottomY - 2);
    }
}

// ─── dBm scale strip for 3D stacked-trace mode ───────────────────────────────
// From AetherSDR SpectrumWidget.cpp:17320-17335 [@1872028c]
//
// In 3D mode, a single right-side axis cannot be pixel-exact for every
// perspective row. Keep it as a full-height amplitude reference anchored to the
// 3D floor, so plain drag visibly shifts the dBm numbers and Ctrl/Meta-drag
// changes the span.
void SpectrumWidget::drawDbmScale3D(QPainter& p, const QRect& specRect,
                                    float floorDbm)
{
    drawDbmScaleChrome(p, specRect);
    // Round the span the same way the mesh/CPU surface do (buildDssImage /
    // renderGpuFrame use std::round(span*2)/2) so labels and surface agree to
    // the pixel instead of a sub-dB top/bottom skew (#3937). NereusSDR names
    // this rounding once, dssRoundedSpanDb() (Task 11 fast-follow), and all
    // three consumers call it rather than independently inlining it.
    const float span = dssRoundedSpanDb();
    drawDbmScaleLabels(p, specRect, floorDbm + span, span);
}

// ---- Band-plan strip ----
// From AetherSDR SpectrumWidget.cpp:4220-4293 [@0cd4559]
void SpectrumWidget::drawBandPlan(QPainter& p, const QRect& specRect)
{
    if (!m_bandPlanMgr || m_bandPlanFontSize <= 0) {
        return;
    }

    const double startMhz = m_centerHz / 1.0e6 - (m_bandwidthHz / 2.0) / 1.0e6;
    const double endMhz   = m_centerHz / 1.0e6 + (m_bandwidthHz / 2.0) / 1.0e6;
    const int    bandH    = bandPlanStripHeight(p.device());
    const int    bandY    = specRect.bottom() - bandH + 1;

    const auto& segments = m_bandPlanMgr->segments();
    for (const auto& seg : segments) {
        if (seg.highMhz <= startMhz || seg.lowMhz >= endMhz) {
            continue;
        }

        const int x1 = hzToX(std::max(seg.lowMhz,  startMhz) * 1.0e6, specRect);
        const int x2 = hzToX(std::min(seg.highMhz, endMhz)   * 1.0e6, specRect);
        if (x2 <= x1) {
            continue;
        }

        // License-class brightness blend: more-restrictive classes paint dimmer
        // so the eye can scan to "where I'm allowed to operate" at a glance.
        // From AetherSDR SpectrumWidget.cpp:4239-4244 [@0cd4559].
        const QString& lic = seg.license;
        float blend = 0.6f;
        if      (lic == QLatin1String("E"))          { blend = 0.20f; }
        else if (lic == QLatin1String("E,G"))         { blend = 0.40f; }
        else if (lic.contains(QLatin1Char('T')))      { blend = 0.60f; }
        else if (lic.isEmpty())                       { blend = 0.50f; }

        const QColor bg(0x0a, 0x0a, 0x14);
        const QColor fill(
            static_cast<int>(seg.color.red()   * blend + bg.red()   * (1.0f - blend)),
            static_cast<int>(seg.color.green() * blend + bg.green() * (1.0f - blend)),
            static_cast<int>(seg.color.blue()  * blend + bg.blue()  * (1.0f - blend)),
            255);
        p.fillRect(x1, bandY, x2 - x1, bandH, fill);

        // Separator line at left edge of each segment.
        p.setPen(QColor(0x0f, 0x0f, 0x1a, 200));
        p.drawLine(x1, bandY, x1, bandY + bandH);

        // Label: mode + lowest license class allowed (only if there's room).
        if (x2 - x1 > 20) {
            QFont f = font();
            f.setPointSize(m_bandPlanFontSize); f = WorkspacePreview::readableFont(f, p.device());
            f.setBold(true);
            p.setFont(f);

            const QString lowestClass = lowestLicenceClass(lic);

            QString label = seg.label;
            if (!lowestClass.isEmpty() && x2 - x1 > 60) {
                label = QStringLiteral("%1 %2").arg(seg.label, lowestClass);
            }

            p.setPen(Qt::white);
            p.drawText(QRect(x1, bandY, x2 - x1, bandH), Qt::AlignCenter, label);
        }
    }

    // Spot markers (white dots for digital calling frequencies, etc.).
    // From AetherSDR SpectrumWidget.cpp:4282-4292 [@0cd4559].
    const auto& spots = m_bandPlanMgr->spots();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    for (const auto& spot : spots) {
        if (spot.freqMhz < startMhz || spot.freqMhz > endMhz) {
            continue;
        }
        const int sx = hzToX(spot.freqMhz * 1.0e6, specRect);
        p.drawEllipse(QPoint(sx, bandY + bandH / 2), 4, 4);
    }
    p.setRenderHint(QPainter::Antialiasing, false);
}

// ─── Time scale + LIVE button (sub-epic E) ─────────────────────────────
// From AetherSDR SpectrumWidget.cpp:4929-4994 [@0cd4559]
//   adapter: NereusSDR computes msPerRow directly from m_wfUpdatePeriodMs
//   instead of AetherSDR's calibrated m_wfMsPerRow (we have no radio
//   tile clock to calibrate against).

void SpectrumWidget::drawTimeScale(QPainter& p, const QRect& wfRect)
{
    const QRect strip = waterfallTimeScaleRect(wfRect);
    const int stripX = strip.x();

    // Semi-opaque background so spectrum content underneath dims.
    p.fillRect(strip, QColor(0x0a, 0x0a, 0x18, 220));

    // Left border line — separates the strip from waterfall content.
    p.setPen(QColor(0x30, 0x40, 0x50));
    p.drawLine(stripX, wfRect.top(), stripX, wfRect.bottom());

    // LIVE button — grey when live, bright red when paused.
    const QRect liveRect = waterfallLiveButtonRect(wfRect);
    p.setPen(QColor(0x40, 0x50, 0x60));
    // Rewind (Task 24): LIVE also stays red after PTT took a rewound slice
    // live, until it returns to the frequency before rewinding.
    const bool liveGrey = m_wfLive && !m_dsrLiveReturnPending;
    p.setBrush(liveGrey ? QColor(0x45, 0x45, 0x45)
                        : QColor(0xc0, 0x20, 0x20));  // bright red when paused
    p.drawRoundedRect(liveRect, 3, 3);

    QFont liveFont = WorkspacePreview::readableFont(p.font(), p.device());
    liveFont.setPointSize(7); liveFont = WorkspacePreview::readableFont(liveFont, p.device());
    liveFont.setBold(true);
    p.setFont(liveFont);
    p.setPen(liveGrey ? QColor(0xb0, 0xb0, 0xb0) : Qt::white);
    p.drawText(liveRect, Qt::AlignCenter, QStringLiteral("LIVE"));

    // Rewind (Task 24): your transmit rows, marked down the strip's left
    // edge while it shows times.
    if (!m_wfLive && !m_waterfall.isNull() && wfRect.height() > 0) {
        const int rows = std::max(1, m_wfVisibleRows);
        const QColor yours(0xff, 0x5a, 0x5a);
        int runStart = -1;
        for (int y = 0; y <= rows; ++y) {
            const bool tx = y < rows && waterfallRowIsTransmit(m_wfHistoryOffsetRows + y);
            if (tx && runStart < 0) {
                runStart = y;
            } else if (!tx && runStart >= 0) {
                const int y0 = wfRect.top() + runStart * wfRect.height() / rows;
                const int y1 = wfRect.top() + y * wfRect.height() / rows;
                p.fillRect(QRect(stripX + 1, y0, 3, std::max(1, y1 - y0)), yours);
                runStart = -1;
            }
        }
    }

    // Tick labels along the strip.
    const float msPerRow = static_cast<float>(waterfallRowPeriodMs());
    const QRect labelRect = strip.adjusted(0, 4, 0, 0);
    const float totalSec = labelRect.height() * msPerRow / 1000.0f;
    if (totalSec <= 0) {
        return;
    }

    QFont f = WorkspacePreview::readableFont(p.font(), p.device());
    f.setPointSize(7); f = WorkspacePreview::readableFont(f, p.device());
    f.setBold(false);
    p.setFont(f);
    const QFontMetrics fm(f, p.device());

    constexpr float kStepSec = 5.0f;
    for (float sec = 0; sec <= totalSec; sec += kStepSec) {
        const float frac = sec / totalSec;
        const int yy = labelRect.top()
                     + static_cast<int>(frac * labelRect.height());
        if (yy > wfRect.bottom() - 5) {
            continue;
        }

        // Tick mark
        p.setPen(QColor(0x50, 0x70, 0x80));
        p.drawLine(stripX, yy, stripX + 4, yy);

        // Label: elapsed seconds when live, absolute UTC when paused.
        const QString label = m_wfLive
            ? QStringLiteral("%1s").arg(static_cast<int>(sec))
            : pausedTimeLabelForAge(
                m_wfHistoryOffsetRows
                + static_cast<int>(std::round(sec * 1000.0f / msPerRow)));

        p.setPen(QColor(0x80, 0xa0, 0xb0));
        if (m_wfLive) {
            p.drawText(stripX + 6, yy + fm.ascent() / 2, label);
        } else {
            const QRect textRect(stripX + 6, yy - fm.height() / 2,
                                 strip.width() - 10, fm.height());
            p.drawText(textRect, Qt::AlignRight | Qt::AlignVCenter, label);
        }
    }
}

// ---- Coordinate helpers ----

int SpectrumWidget::hzToX(double hz, const QRect& r) const
{
    double lowHz = m_centerHz - m_bandwidthHz / 2.0;
    double frac = (hz - lowHz) / m_bandwidthHz;
    return r.left() + static_cast<int>(frac * r.width());
}

double SpectrumWidget::xToHz(int x, const QRect& r) const
{
    double frac = static_cast<double>(x - r.left()) / r.width();
    return (m_centerHz - m_bandwidthHz / 2.0) + frac * m_bandwidthHz;
}

std::pair<int, int> SpectrumWidget::visibleBinRange(int binCount) const
{
    // R1 Task 5: the arithmetic moved verbatim to
    // NereusSDR::SpectrumReducer::visibleBinRange, which takes the same
    // four values as explicit config instead of reading them off a widget.
    // This overload stays as the widget-state-reading front end so both
    // in-widget callers (updateSpectrumLinear's empty-slice guard and the
    // spot-overlay mapping) keep running the one implementation.
    NereusSDR::ReducerConfig cfg;
    cfg.centreHz       = m_centerHz;
    cfg.spanHz         = m_bandwidthHz;
    // During MOX the bins come from the 96 kHz TX analyzer centered on the
    // transmit carrier. Feed that stream geometry into the same core reducer
    // calculation used for receive frames.
    // Parity Task 31: keyed with DUP on the bins are the receiver's.
    const bool useTx = showsTransmitView()
                    && m_txSampleRateHz > 0.0
                    && m_txCenterHz != 0.0;
    cfg.streamCentreHz = useTx ? m_txCenterHz : m_ddcCenterHz;
    cfg.sampleRateHz = useTx ? m_txSampleRateHz : m_sampleRateHz;
    return NereusSDR::SpectrumReducer::visibleBinRange(binCount, cfg);
}

int SpectrumWidget::bandPlanStripHeight(const QPaintDevice* device) const
{
    // Mirrors drawBandPlan's height calc (display.cpp:3280):
    //   bandH = m_bandPlanFontSize + 4 when a bandplan manager is bound.
    if (!m_bandPlanMgr || m_bandPlanFontSize <= 0) {
        return 0;
    }
    QFont originalFont = font();
    originalFont.setPointSize(m_bandPlanFontSize);
    originalFont.setBold(true);
    const QPaintDevice* metricDevice = device ? device : this;
#ifdef NEREUS_GPU_SPECTRUM
    // GPU strip painting uses this image's DPI. Hit/clip geometry must use
    // the same device once the overlay exists, not the QWidget's screen DPI.
    if (!device && !m_overlayStatic.isNull()) {
        metricDevice = &m_overlayStatic;
    }
#endif
    const QFont labelFont = WorkspacePreview::readableFont(originalFont, metricDevice);
    const int originalHeight = m_bandPlanFontSize + 4;
    // Keep classic geometry, and existing readable labels, unchanged. When
    // the workspace floor grows the label, all consumers reserve its metrics.
    return labelFont == originalFont ? originalHeight
        : qMax(originalHeight, QFontMetrics(labelFont, metricDevice).height() + 2);
}

// 1-Hz-bandwidth normalisation shift.  When m_dispNormalize is on, every
// dB value gets shifted by -10*log10(binWidthHz) — equivalent to dividing
// the linear power per bin by the bin width before logging, so the trace
// represents power-spectral-density referenced to 1 Hz instead of per-bin.
// Mirrors Thetis SetDisplayNormOneHz (specHPSDR.cs:325) but applied at the
// Qt rendering stage so the toggle is instantly reversible without a WDSP
// channel rebuild.
float SpectrumWidget::normalizeShiftDb() const
{
    return NereusSDR::normalizeShiftDb(normalizeActive(), binWidthHz());
}

// The normalise is on and the spectrum detector is one it applies to
// (Average, Sample or RMS; normalizeAppliesToDetector). With Peak or
// Rosenfell the stored choice is kept but nothing moves, as Thetis does.
bool SpectrumWidget::normalizeActive() const
{
    return m_dispNormalize
        && NereusSDR::normalizeAppliesToDetector(static_cast<int>(m_spectrumDetector));
}

// Parity Task 31 (A11, R-R3-49): the calibration the trace is drawn with.
// From Thetis display.cs:4820-4850 [v2.10.3.15] (RX1Offset):
//     bool local_mox = localMox(1);
//     bool displayduplex = isRxDuplex(1);
//     if (local_mox)
//     {
//         fOffset = tx_display_cal_offset;
//         if (displayduplex)
//         {
//             fOffset += rx1_display_cal_offset; //[2.10.1.0] MW0LGE fix issue #137
//             fOffset += tx_attenuator_offset; //[2.10.3.6]MW0LGE att_fix // change fixes #482
//         }
//     }
//     ...
//     else fOffset = rx1_display_cal_offset;
//     if (!local_mox) fOffset += rx1_preamp_offset;
// Thetis's spectrum trace takes it at display.cs:5113 [v2.10.3.15]
// (fOffset = rx == 1 ? RX1Offset : RX2Offset). Here local_mox is the MOX
// overlay on the transmitting pan. m_stationCalOffsetDb is the receive
// rx1_display_cal_offset + rx1_preamp_offset (RadioModel::rxMeterOffsetDb,
// console.cs:21080-21083 [v2.10.3.15] RXOffset); m_rxPreampOffsetDb its
// preamp half, so keyed with DUP on the receive calibration alone is added,
// as Thetis adds it. The _tx_on_vfob branch has no pan of its own here: the
// pan hosting the transmit slice is the one keyed.
// A remote pan's frames, receive and transmit, carry the Core's calibration
// already (DaemonMediaController, RadioModel::keyedDisplayOffsetDb), so it
// adds none.
// NereusSDR, based on Thetis display.cs:4820-4850 [v2.10.3.15]: Thetis has
// the one rx1_display_cal_offset, which here is the station's calibration
// (m_stationCalOffsetDb carries it). m_dbmCalOffset is the operator's own
// Cal Offset for this pan (Display pill plan Task 8), added once to
// whatever this pan draws from its own frames, receiving or keyed, so the
// station's term stays what Thetis computes and the operator's value is
// not erased by it.
float SpectrumWidget::displayCalOffsetDb() const
{
    if (m_remoteSpectrum) {
        return 0.0f;
    }
    if (!m_moxOverlay) {
        // From Thetis display.cs:1372 Display.RX1DisplayCalOffset.
        return m_stationCalOffsetDb + m_dbmCalOffset;
    }
    float offset = m_txDisplayCalOffsetDb;
    if (m_displayDuplex) {
        offset += m_stationCalOffsetDb - m_rxPreampOffsetDb;
        offset += m_txAttOffsetDb;
    }
    return offset + m_dbmCalOffset;
}

// The dB the GPU trace adds to every value, which the Roundtable pan level
// also reads, so it lives outside the GPU block and builds on every target.
// From Longpath src/gui/SpectrumWidget.cpp:11648-11665 [@383f058]
float SpectrumWidget::fftTraceShiftDb() const
{
    // Kalibrierung UND 1-Hz-Normierung, wie dbmToYf -- die Normierung
    // fehlte hier, Gitter und Ueberlagerungen hatten sie schon.
    // [original inline comment from Longpath src/gui/SpectrumWidget.cpp:11663-11664]
    // NereusSDR: the calibration is displayCalOffsetDb(), as dbmToYf takes it.
    return displayCalOffsetDb() + normalizeShiftDb();
}

void SpectrumWidget::setRxPreampOffsetDb(float db)
{
    // From Thetis console.cs:12310 [v2.10.3.15] (UpdateRX1DisplayOffsets):
    //   Display.RX1PreampOffset = RXPreampOffset(1);
    if (qFuzzyCompare(1.0f + m_rxPreampOffsetDb, 1.0f + db)) {
        return;
    }
    m_rxPreampOffsetDb = db;
    if (m_moxOverlay && m_displayDuplex) {
        m_hasNewSpectrum = true;
        markOverlayDirty();
        update();
    }
}

void SpectrumWidget::setTxDisplayCalOffsetDb(float db)
{
    // From Thetis setup.cs:14364 [v2.10.3.15] udTXDisplayCalOffset_ValueChanged
    // -> Display.TXDisplayCalOffset.
    if (qFuzzyCompare(1.0f + m_txDisplayCalOffsetDb, 1.0f + db)) {
        return;
    }
    m_txDisplayCalOffsetDb = db;
    if (m_moxOverlay) {
        m_hasNewSpectrum = true;
        markOverlayDirty();
        update();
    }
}

int SpectrumWidget::dbmToY(float dbm, const QRect& r) const
{
    const float calibrated = dbm + displayCalOffsetDb() + normalizeShiftDb();
    float bottom = m_refLevel - m_dynamicRange;
    float frac = (calibrated - bottom) / m_dynamicRange;
    frac = qBound(0.0f, frac, 1.0f);
    // Reserve the band plan strip height — the dBm floor must map to the
    // TOP of the band plan strip, not the panel bottom, so spectrum
    // overlays don't render on top of (or below) the strip.
    const int bandH = bandPlanStripHeight();
    const int contentBottom = r.bottom() - bandH;
    const int contentH      = qMax(1, r.height() - bandH);
    return contentBottom - static_cast<int>(frac * contentH);
}

float SpectrumWidget::dbmToYf(float dbm, const QRect& r) const
{
    const float calibrated = dbm + displayCalOffsetDb() + normalizeShiftDb();
    float bottom = m_refLevel - m_dynamicRange;
    float frac = (calibrated - bottom) / m_dynamicRange;
    frac = qBound(0.0f, frac, 1.0f);
    const int   bandH        = bandPlanStripHeight();
    const float contentBottom = static_cast<float>(r.bottom() - bandH);
    const float contentH      = static_cast<float>(qMax(1, r.height() - bandH));
    return contentBottom - frac * contentH;
}

// ─── Waterfall scrollback math helpers (sub-epic E) ───────────────────
// From AetherSDR SpectrumWidget.cpp:559-590 [@0cd4559]
//   plus 4096-row cap from [@2bb3b5c] (unmerged AetherSDR PR #1478)

qint64 SpectrumWidget::effectiveWaterfallHistorySeconds() const
{
    // Same effective seconds already displayed by the pill's Rewind note.
    const qint64 wantedSeconds = m_waterfallHistoryMs / 1000;
    const qint64 capacitySeconds = qint64(m_wfUpdatePeriodMs)
        * kMaxWaterfallHistoryRows / 1000;
    return std::min(wantedSeconds, capacitySeconds);
}

int SpectrumWidget::waterfallHistoryCapacityRows() const
{
    const int msPerRow = std::max(1, m_wfUpdatePeriodMs);
    const int rows = static_cast<int>(
        (m_waterfallHistoryMs + msPerRow - 1) / msPerRow);
    return std::min(rows, kMaxWaterfallHistoryRows);
}

int SpectrumWidget::maxWaterfallHistoryOffsetRows() const
{
    const int own = std::max(0, m_wfHistoryRowCount - m_wfVisibleRows);
    if (!m_dsrAvailable || m_dsrOldestUtcMs <= 0) {
        return own;
    }
    // Rewind (Task 24): the top row reaches back to the oldest moment the
    // Digital Spectrum Recorder keeps.
    return std::max(own, waterfallAgeForUtcMs(m_dsrOldestUtcMs));
}

int SpectrumWidget::historyRowIndexForAge(int ageRows) const
{
    if (m_waterfallHistory.isNull() || ageRows < 0
        || ageRows >= m_wfHistoryRowCount) {
        return -1;
    }
    return (m_wfHistoryWriteRow + ageRows) % m_waterfallHistory.height();
}

QString SpectrumWidget::pausedTimeLabelForAge(int ageRows) const
{
    const int rowIndex = historyRowIndexForAge(ageRows);
    if (m_dsrAvailable && ageRows >= m_wfHistoryRowCount) {
        // Rewind (Task 24): past this window's own history the Core's rows,
        // one row period apart.
        const QDateTime utc = QDateTime::fromMSecsSinceEpoch(
            waterfallUtcMsForAge(ageRows), QTimeZone::utc());
        return QStringLiteral("-") + utc.toString(QStringLiteral("HH:mm:ssZ"));
    }
    if (rowIndex < 0 || rowIndex >= m_wfHistoryTimestamps.size()) {
        return QString();
    }
    const qint64 timestampMs = m_wfHistoryTimestamps[rowIndex];
    if (timestampMs <= 0) {
        return QString();
    }
    const QDateTime utc = QDateTime::fromMSecsSinceEpoch(
        timestampMs, QTimeZone::utc());
    return QStringLiteral("-") + utc.toString(QStringLiteral("HH:mm:ssZ"));
}

// From AetherSDR SpectrumWidget.cpp:594-632 [@0cd4559]
void SpectrumWidget::ensureWaterfallHistory()
{
    if (m_waterfall.isNull()) {
        return;
    }

    const QSize desiredSize(m_waterfall.width(), waterfallHistoryCapacityRows());
    if (desiredSize.width() <= 0 || desiredSize.height() <= 0) {
        return;
    }
    if (m_wfHistoryWindows.size() != desiredSize.height()) {
        m_wfHistoryWindows.resize(desiredSize.height());
    }

    if (m_waterfallHistory.size() == desiredSize) {
        return;
    }

    // Preserve rows across width changes (e.g. divider drag, manual window
    // resize) by horizontally scaling the existing history image. Height
    // capacity is fixed via waterfallHistoryCapacityRows() so row indices
    // and timestamps remain valid.
    QImage newHistory;
    if (!m_waterfallHistory.isNull() && m_wfHistoryRowCount > 0
        && m_waterfallHistory.height() == desiredSize.height()) {
        newHistory = m_waterfallHistory.scaled(
            desiredSize, Qt::IgnoreAspectRatio, Qt::FastTransformation);
        ++m_wfHistoryRescales;
    }
    if (newHistory.isNull() || newHistory.size() != desiredSize) {
        traceRxHistoryEvent(RxHistoryEvent::HistoryBufferReset, -1, 0, desiredSize);
        newHistory = QImage(desiredSize, QImage::Format_RGB32);
        newHistory.fill(Qt::black);
        const bool replacingHistory = !m_waterfallHistory.isNull();
        m_wfHistoryTimestamps = QVector<qint64>(desiredSize.height(), 0);
        m_wfHistoryTransmit = QVector<quint8>(desiredSize.height(), 0);
        m_wfHistorySequences = QVector<quint64>(desiredSize.height(), 0);
        m_imdWaterfallAnnotations.clear();
        m_imdEarlyHistoryRows.clear();
        if (replacingHistory) { m_imdPendingCorrectionEdge.reset(); }
        m_wfHistoryWindows = QVector<WaterfallRowWindow>(desiredSize.height());
        m_wfHistoryWriteRow = 0;
        m_wfHistoryRowCount = 0;
        m_wfHistoryOffsetRows = 0;
        m_wfLive = true;
        markOverlayDirty();  // the time scale and LIVE button go live
    }
    m_waterfallHistory = newHistory;
}

// NereusSDR-original. True while the live image has taken a new width and
// the history, same row capacity, still waits for the resize debounce to
// rescale it. Rows are then written to and read from the history at its own
// width; nothing on the row path may rescale it.
bool SpectrumWidget::historyResizeSettling() const
{
    return m_historyResizeTimer
        && m_historyResizeTimer->isActive()
        && !m_waterfallHistory.isNull()
        && m_waterfallHistory.height() == waterfallHistoryCapacityRows()
        && m_waterfallHistory.width() != m_waterfall.width();
}

// From AetherSDR SpectrumWidget.cpp:647-668 [@0cd4559]
void SpectrumWidget::appendHistoryRow(const QRgb* rowData, qint64 timestampMs,
                                      bool imdEligible, quint64 acceptedOrdinal)
{
    // NereusSDR differs from AetherSDR here, which calls
    // ensureWaterfallHistory() for every row. resizeEvent replaces the live
    // image at once and leaves the history to the 250 ms debounce, so while
    // a dock edge or the window border is dragged the two widths differ and
    // that call rescaled the whole history (plot width by up to
    // kMaxWaterfallHistoryRows rows, 85 MB at 1300 px) on the GUI thread
    // for every row that arrived, about every 30 ms: the drag was jerky.
    // While the debounce is pending the history keeps its width and the row
    // is resampled into it; the debounce rescales once when the drag rests.
    if (!historyResizeSettling()) {
        ensureWaterfallHistory();
    }
    if (m_waterfallHistory.isNull() || rowData == nullptr) {
        return;
    }

    const int h = m_waterfallHistory.height();
    m_wfHistoryWriteRow = (m_wfHistoryWriteRow - 1 + h) % h;
    auto* row = reinterpret_cast<QRgb*>(
        m_waterfallHistory.bits()
        + m_wfHistoryWriteRow * m_waterfallHistory.bytesPerLine());
    const int historyWidth = m_waterfallHistory.width();
    const int rowWidth = m_waterfall.width();
    if (historyWidth == rowWidth) {
        std::memcpy(row, rowData, historyWidth * sizeof(QRgb));
    } else {
        // Nearest neighbor, as the settle rescale (Qt::FastTransformation).
        for (int x = 0; x < historyWidth; ++x) {
            row[x] = rowData[static_cast<int>(
                static_cast<qint64>(x) * rowWidth / historyWidth)];
        }
    }
    if (m_wfHistoryWriteRow >= 0
        && m_wfHistoryWriteRow < m_wfHistoryTimestamps.size()) {
        m_wfHistoryTimestamps[m_wfHistoryWriteRow] = timestampMs;
        if (m_wfHistoryWriteRow < m_wfHistoryTransmit.size()) {
            // Rewind (Task 24): a row of your transmit is marked as yours.
            m_wfHistoryTransmit[m_wfHistoryWriteRow] = m_moxOverlay ? 1 : 0;
        }
        m_wfHistoryWindows[m_wfHistoryWriteRow] = {m_centerHz, m_bandwidthHz};
        m_wfHistorySequences[m_wfHistoryWriteRow] = ++m_wfNextRowSequence;
    }
    if (m_wfHistoryRowCount < h) {
        ++m_wfHistoryRowCount;
    }
    recordImdAnnotationForRow(m_wfNextRowSequence, imdEligible, acceptedOrdinal);
    const int oldestIndex = historyRowIndexForAge(m_wfHistoryRowCount - 1);
    if (oldestIndex >= 0) {
        m_imdWaterfallAnnotations.expireBefore(m_wfHistorySequences[oldestIndex]);
    }
    if (!m_wfLive && !m_dsrRewound) {
        // Auto-bump while paused so the displayed row stays visually fixed
        // as new live rows arrive underneath. Rewound (Task 24) the picture
        // moves with the sound instead: the top row stays the moment heard.
        m_wfHistoryOffsetRows = std::min(
            m_wfHistoryOffsetRows + 1, maxWaterfallHistoryOffsetRows());
    }
}

// NereusSDR-original: split out of appendHistoryRow so an early remote
// row, in before its trace was accepted, is tagged at the acceptance.
void SpectrumWidget::recordImdAnnotationForRow(quint64 rowSequence, bool imdEligible,
                                               quint64 acceptedOrdinal)
{
    if (m_imdPendingCorrectionEdge && imdEligible
        && m_imdPendingCorrectionEdge->contextRevision == m_imdContextRevision
        && acceptedOrdinal > m_imdPendingCorrectionEdge->acceptedOrdinalAtObservation
        && m_moxOverlay
        && m_testingIMD && m_showIMDMeasurements && m_displayDuplex) {
        m_imdWaterfallAnnotations.record(rowSequence,
            m_imdContextRevision, m_imdPendingCorrectionEdge->correctionsApplied);
        m_imdPendingCorrectionEdge.reset();
        markOverlayDirty();
    }
}

// From AetherSDR SpectrumWidget.cpp:670-705 [@0cd4559]
void SpectrumWidget::rebuildWaterfallViewport()
{
    rebuildWaterfallViewport(m_centerHz, m_bandwidthHz);
}

// NereusSDR-original: captured RX and TX rows can have different RF
// windows. Rebuild from their original pixels, never from an already
// projected viewport, so returning to an earlier window is lossless.
void SpectrumWidget::rebuildWaterfallViewport(double centerHz, double bandwidthHz)
{
    if (m_waterfall.isNull()) {
        return;
    }
    // resizeEvent replaces the live image before its debounced history
    // resize. Window/MOX changes can rebuild in that interval; synchronize
    // the source width before copying or indexing any history scanline.
    // The exception is a resize still settling: paused in scrollback, every
    // arriving row rebuilds this viewport, and synchronizing here rescaled
    // the whole history per row for as long as a dock edge was dragged.
    // The rows are then read at the history's own width (historyWidth
    // below) and the debounce rescales once.
    if (!historyResizeSettling()) {
        ensureWaterfallHistory();
    }

    traceRxHistoryEvent(RxHistoryEvent::ViewportRebuild);
    m_wfHistoryOffsetRows = std::clamp(
        m_wfHistoryOffsetRows, 0, maxWaterfallHistoryOffsetRows());
    m_waterfall.fill(Qt::black);
    m_wfWriteRow = 0;
    m_wfCatchUp.reset();

    if (m_waterfallHistory.isNull()) {
        update();
        return;
    }

    const int rowWidthBytes = m_waterfall.width() * static_cast<int>(sizeof(QRgb));
    const int historyWidth = m_waterfallHistory.width();
    const bool sameWidth = historyWidth == m_waterfall.width();
    // Rewind (Task 24): past this window's own history, the rows the Core
    // drew from the Digital Spectrum Recorder; those not here yet are asked
    // for once (askDsrRows).
    const bool coreRows = m_dsrAvailable && !m_wfLive;
    if (coreRows && (std::abs(bandwidthHz - m_dsrCacheSpanHz) > 0.5
                     || m_waterfall.width() != m_dsrCacheWidth)) {
        clearDsrRows();
        m_dsrCacheSpanHz = bandwidthHz;
        m_dsrCacheWidth = m_waterfall.width();
    }
    qint64 missingFromMs = 0;
    qint64 missingToMs = 0;
    int missing = 0;
    const float coreRowCalDb = m_remoteSpectrum ? 0.0f : displayCalOffsetDb();
    for (int y = 0; y < m_waterfall.height(); ++y) {
        const int rowIndex = historyRowIndexForAge(m_wfHistoryOffsetRows + y);
        if (rowIndex < 0) {
            if (!coreRows) {
                break;
            }
            const qint64 t = waterfallUtcMsForAge(m_wfHistoryOffsetRows + y);
            if (const DsrPastRow* row = dsrRowNear(t)) {
                auto* dst = reinterpret_cast<QRgb*>(m_waterfall.scanLine(y));
                const int width = m_waterfall.width();
                const double startHz = centerHz - bandwidthHz / 2.0;
                const qsizetype points = row->dbm.size();
                for (int x = 0; x < width; ++x) {
                    const double hz = startHz + (x + 0.5) * bandwidthHz / width;
                    const double k = row->hzPerPoint > 0.0
                        ? std::floor((hz - row->firstHz) / row->hzPerPoint) : -1.0;
                    if (k >= 0.0 && k < double(points)) {
                        dst[x] = dbmToRgb(row->dbm[qsizetype(k)] + coreRowCalDb);
                    }
                }
            } else if (y <= m_wfVisibleRows && !dsrAnswered(t)) {
                // The rows shown are asked for, and the one just below
                // them: at glide 0 the shader blends it into the bottom
                // line (waterfall.frag), so left black it dims that line.
                // The rest of the ring's margin is for the live catch-up
                // (WaterfallCatchUp.h). The loop's bound keeps y in the ring.
                if (missing == 0) {
                    missingToMs = t;   // the top row: the newest
                }
                missingFromMs = t;
                ++missing;
            }
            continue;
        }
        const QRgb* src = reinterpret_cast<const QRgb*>(
            m_waterfallHistory.constScanLine(rowIndex));
        auto* dst = reinterpret_cast<QRgb*>(m_waterfall.scanLine(y));
        const WaterfallRowWindow window = m_wfHistoryWindows.value(rowIndex);
        if (window.bandwidthHz <= 0.0 || bandwidthHz <= 0.0
            || (qFuzzyCompare(window.centerHz, centerHz)
                && qFuzzyCompare(window.bandwidthHz, bandwidthHz))) {
            if (sameWidth) {
                std::memcpy(dst, src, rowWidthBytes);
            } else {
                const int width = m_waterfall.width();
                for (int x = 0; x < width; ++x) {
                    dst[x] = src[static_cast<int>(
                        static_cast<qint64>(x) * historyWidth / width)];
                }
            }
        } else {
            const double startHz = centerHz - bandwidthHz / 2.0;
            const double capturedStartHz = window.centerHz - window.bandwidthHz / 2.0;
            const int width = m_waterfall.width();
            for (int x = 0; x < width; ++x) {
                const double hz = startHz + (x + 0.5) * bandwidthHz / width;
                // In the history row's own pixels, which are the live
                // image's except while a resize is settling.
                const double capturedX = (hz - capturedStartHz)
                                       / window.bandwidthHz * historyWidth;
                if (capturedX >= 0.0 && capturedX < historyWidth) {
                    dst[x] = src[int(capturedX)];
                }
            }
        }
    }

    // Force GPU full re-upload — the per-row delta path can't follow a
    // viewport rebuild because m_wfWriteRow no longer indexes the most
    // recent live row. Two sentinels needed: m_wfTexFullUpload routes
    // the next frame through the full-upload branch (matching upstream
    // AetherSDR's `#ifdef AETHER_GPU_SPECTRUM` path which sets
    // `m_wfTexFullUpload = true`); m_wfLastUploadedRow alone leaves the
    // bottom scanline stale because the incremental loop exits before
    // uploading row texH-1.
#ifdef NEREUS_GPU_SPECTRUM
    m_wfTexFullUpload = true;
    m_wfLastUploadedRow = -1;
#endif
    if (missing > 0) {
        askDsrRows(missingFromMs, missingToMs, missing);
    }
    layoutDsrChildren();
    update();
}

// From AetherSDR SpectrumWidget.cpp:705-718 [@0cd4559]
void SpectrumWidget::setWaterfallLive(bool live)
{
    if (m_wfLive == live) {
        return;
    }
    if (live) {
        m_wfHistoryOffsetRows = 0;
        // Rewind (Task 24): the picture and the spectrum are live again.
        m_dsrRewound = false;
        m_dsrPastTrace = NereusSDR::DsrPastFrames{};
        resetDsrPastAverage();
        m_dsrSpectrumInFlight = false;
        m_dsrDrawing = false;
        m_dsrRowsRefusal.clear();
        m_dsrPlayRefusal.clear();
    }
    m_wfLive = live;
    rebuildWaterfallViewport();
    markOverlayDirty();
}

int SpectrumWidget::waterfallStripWidth() const
{
    // Live: width matches the dBm strip column for visual continuity.
    // Paused: widens to fit absolute UTC labels ("-HH:mm:ssZ").
    // From AetherSDR SpectrumWidget.cpp:716-719 [@0cd4559]
    constexpr int kPausedStripW = 72;
    return m_wfLive ? kDbmStripW : kPausedStripW;
}

// From AetherSDR SpectrumWidget.cpp:720-725 [@0cd4559]
QRect SpectrumWidget::waterfallTimeScaleRect(const QRect& wfRect) const
{
    const int stripWidth = waterfallStripWidth();
    const int stripX = wfRect.right() - stripWidth + 1;
    return QRect(stripX, wfRect.top(), stripWidth, wfRect.height());
}

// From AetherSDR SpectrumWidget.cpp:728-735 [@0cd4559]
//   adapter: NereusSDR uses kFreqScaleH = 16 (vs AetherSDR's 20; 28 until
//   2026-11-17),
//   button Y inset adjusted accordingly.
QRect SpectrumWidget::waterfallLiveButtonRect(const QRect& wfRect) const
{
    const QRect strip = waterfallTimeScaleRect(wfRect);
    // Button width tracks the strip column so it fits without clipping:
    // 32x16 in live mode (strip is 36 px wide, matches upstream), 40x20
    // when paused (strip widens to 72 px and the user is actively trying
    // to click it to resume — bigger target is friendlier).
    const int buttonW = m_wfLive ? 32 : 40;
    const int padding = m_wfLive ? 2 : 4;
    const int buttonX = strip.right() - buttonW - 2;
    // Anchored to the frequency scale row, so the Roundtable strip between
    // the scale and the waterfall leaves it where it was.
    // NereusSDR, 2026-11-17: the row is 16 px at the default text size, so
    // the button keeps its height only while the row has room for it and
    // its padding; otherwise it shrinks to the row less 1 px above and
    // below (the maintainer's slim row), so it never reaches past the row.
    constexpr int kLiveButtonMinInset = 1;
    const QRect row = spectrumLayout().frequency;
    const int rowH = row.height() > 0 ? row.height() : freqScaleHeight();
    const int buttonH = std::min(m_wfLive ? 16 : 20, rowH - 2 * kLiveButtonMinInset);
    const int buttonY = row.top() + std::min(padding, (rowH - buttonH) / 2);
    return QRect(buttonX, buttonY, buttonW, buttonH);
}

// ─── Rewind on the waterfall (recording plan Task 24) ─────────────────────
// NereusSDR-original. Design: docs/architecture/
// 2026-11-15-recording-voice-keyer-dsr-design.md, section 3 ("Rewind
// sound", "Rewind picture", "PTT while rewound", "Moving through hours"),
// 6.7, A11, A12; mockups dsr-rewind/index.html and hours.html.

qint64 SpectrumWidget::wfNowMs() const
{
    return m_wfClockForTest ? m_wfClockForTest() : QDateTime::currentMSecsSinceEpoch();
}

qint64 SpectrumWidget::waterfallUtcMsForAge(int ageRows) const
{
    ageRows = std::max(0, ageRows);
    const int rowIndex = historyRowIndexForAge(ageRows);
    if (rowIndex >= 0 && rowIndex < m_wfHistoryTimestamps.size()
        && m_wfHistoryTimestamps[rowIndex] > 0) {
        return m_wfHistoryTimestamps[rowIndex];
    }
    // Past this window's own history (or before it has any): one row
    // period a row, back from its oldest row, or from now.
    int anchorAge = 0;
    qint64 anchorMs = wfNowMs();
    if (m_wfHistoryRowCount > 0) {
        const int oldest = historyRowIndexForAge(m_wfHistoryRowCount - 1);
        if (oldest >= 0 && oldest < m_wfHistoryTimestamps.size()
            && m_wfHistoryTimestamps[oldest] > 0) {
            anchorAge = m_wfHistoryRowCount - 1;
            anchorMs = m_wfHistoryTimestamps[oldest];
        }
    }
    return anchorMs - std::llround(double(ageRows - anchorAge) * waterfallRowPeriodMs());
}

int SpectrumWidget::waterfallAgeForUtcMs(qint64 utcMs) const
{
    const auto tsAt = [this](int age) -> qint64 {
        const int i = historyRowIndexForAge(age);
        return i >= 0 && i < m_wfHistoryTimestamps.size() ? m_wfHistoryTimestamps[i] : 0;
    };
    if (m_wfHistoryRowCount > 0) {
        const int oldestAge = m_wfHistoryRowCount - 1;
        const qint64 oldestMs = tsAt(oldestAge);
        if (oldestMs > 0 && tsAt(0) > 0 && utcMs >= oldestMs) {
            // Newest first: the first row no newer than the moment.
            int lo = 0;
            int hi = oldestAge;
            while (lo < hi) {
                const int mid = (lo + hi) / 2;
                if (tsAt(mid) <= utcMs) {
                    hi = mid;
                } else {
                    lo = mid + 1;
                }
            }
            return lo;
        }
    }
    int anchorAge = 0;
    qint64 anchorMs = wfNowMs();
    if (m_wfHistoryRowCount > 0 && tsAt(m_wfHistoryRowCount - 1) > 0) {
        anchorAge = m_wfHistoryRowCount - 1;
        anchorMs = tsAt(anchorAge);
    }
    const double rows = double(anchorMs - utcMs) / waterfallRowPeriodMs();
    const double age = double(anchorAge) + rows;
    return int(std::clamp(std::round(age), 0.0, double(std::numeric_limits<int>::max() / 2)));
}

std::optional<qint64> SpectrumWidget::parseTypedUtcTime(const QString& text, qint64 nowMs)
{
    static const QRegularExpression kTime(
        QStringLiteral("^(\\d{1,2}):(\\d{2})(?::(\\d{2}))?$"));
    const QRegularExpressionMatch m = kTime.match(text.trimmed());
    if (!m.hasMatch()) {
        return std::nullopt;
    }
    const int h = m.captured(1).toInt();
    const int min = m.captured(2).toInt();
    const int sec = m.captured(3).isEmpty() ? 0 : m.captured(3).toInt();
    if (h > 23 || min > 59 || sec > 59) {
        return std::nullopt;
    }
    const QDateTime now = QDateTime::fromMSecsSinceEpoch(nowMs, QTimeZone::utc());
    QDateTime at(now.date(), QTime(h, min, sec), QTimeZone::utc());
    if (at.toMSecsSinceEpoch() > nowMs) {
        at = at.addDays(-1);   // the latest such moment: yesterday's
    }
    return at.toMSecsSinceEpoch();
}

int SpectrumWidget::waterfallStripRowsPerHeight(int maxOffset) const
{
    if (!m_dsrAvailable) {
        return maxOffset;   // as before: the strip's height is the whole history
    }
    // The strip stays fine: 20 minutes a height (kDefaultWaterfallHistoryMs).
    return std::max(1, static_cast<int>(std::llround(
        double(kDefaultWaterfallHistoryMs) / waterfallRowPeriodMs())));
}

bool SpectrumWidget::waterfallRowIsTransmit(int ageRows) const
{
    const int rowIndex = historyRowIndexForAge(ageRows);
    if (rowIndex >= 0) {
        return rowIndex < m_wfHistoryTransmit.size() && m_wfHistoryTransmit[rowIndex] != 0;
    }
    if (!m_dsrAvailable) {
        return false;
    }
    const DsrPastRow* row = dsrRowNear(waterfallUtcMsForAge(ageRows));
    return row != nullptr && row->transmit;
}

const SpectrumWidget::DsrPastRow* SpectrumWidget::dsrRowNear(qint64 utcMs) const
{
    if (m_dsrRows.isEmpty()) {
        return nullptr;
    }
    const qint64 reach = std::max<qint64>(1, std::llround(waterfallRowPeriodMs() * kDsrRowMatchPeriods));
    auto it = m_dsrRows.lowerBound(utcMs);
    const DsrPastRow* best = nullptr;
    qint64 bestGap = reach + 1;
    if (it != m_dsrRows.cend()) {
        bestGap = it.key() - utcMs;
        best = &it.value();
    }
    if (it != m_dsrRows.cbegin()) {
        --it;
        const qint64 gap = utcMs - it.key();
        if (gap < bestGap) {
            bestGap = gap;
            best = &it.value();
        }
    }
    return bestGap <= reach ? best : nullptr;
}

bool SpectrumWidget::dsrAnswered(qint64 utcMs) const
{
    const qint64 reach = std::llround(waterfallRowPeriodMs());
    for (const auto& span : m_dsrAnswered) {
        if (utcMs >= span.first - reach && utcMs <= span.second + reach) {
            return true;
        }
    }
    return false;
}

void SpectrumWidget::askDsrRows(qint64 fromMs, qint64 toMs, int missing)
{
    if (m_dsrRowsInFlight || !m_dsrRowsRefusal.isEmpty() || !m_dsrAvailable) {
        return;
    }
    const double period = waterfallRowPeriodMs();
    if (m_dsrRewound) {
        // The picture scrolls toward this window's own rows: the rows it
        // scrolls into next come with these.
        const qint64 ownOldestMs = m_wfHistoryRowCount > 0
            ? waterfallUtcMsForAge(m_wfHistoryRowCount - 1)
            : wfNowMs();
        toMs = std::max(toMs, std::min(toMs + kDsrLeadMs, ownOldestMs - std::llround(period)));
    }
    int rowCount = static_cast<int>(std::llround(double(toMs - fromMs) / period)) + 1;
    rowCount = std::clamp(rowCount, 1, NereusSDR::DsrPastRenderer::kMaxRows);
    fromMs = std::min(fromMs, toMs);
    if (rowCount == NereusSDR::DsrPastRenderer::kMaxRows) {
        fromMs = toMs - std::llround(double(rowCount - 1) * period);
    }
    m_dsrRowsInFlight = true;
    m_dsrInFlightFromMs = fromMs;
    m_dsrInFlightToMs = toMs;
    if (missing * kDsrDrawingShareDivisor >= std::max(1, m_wfVisibleRows)) {
        // Much of the picture waits: dim it with "Drawing" until it comes.
        m_dsrDrawing = true;
        m_dsrDrawingAtMs = waterfallTopUtcMs();
        markOverlayDirty();
    }
    emit dsrPastRowsWanted(fromMs, toMs, rowCount);
}

void SpectrumWidget::clearDsrRows()
{
    m_dsrRows.clear();
    m_dsrAnswered.clear();
    m_dsrRowsRefusal.clear();
}

void SpectrumWidget::addDsrPastRows(const NereusSDR::DsrPastFrames& rows)
{
    const qsizetype n = std::min(rows.utcNs.size(), rows.rows.size());
    for (qsizetype i = 0; i < n; ++i) {
        DsrPastRow row;
        row.dbm = rows.rows.at(i);
        row.firstHz = rows.firstBinHz;
        row.hzPerPoint = rows.hzPerBin;
        row.transmit = rows.transmit.value(i, false);
        m_dsrRows.insert(rows.utcNs.at(i) / 1000000LL, row);
    }
    if (rows.rowsLeft <= 0 && m_dsrRowsInFlight) {
        m_dsrRowsInFlight = false;
        m_dsrAnswered.append({m_dsrInFlightFromMs, m_dsrInFlightToMs});
        constexpr qsizetype kMaxAnswered = 64;
        while (m_dsrAnswered.size() > kMaxAnswered) {
            m_dsrAnswered.removeFirst();
        }
        m_dsrDrawing = false;
    }
    // Keep the rows nearest the picture.
    const qsizetype keep = qsizetype(std::max(1, m_wfVisibleRows)) * kDsrCacheHeights;
    if (m_dsrRows.size() > keep) {
        const qint64 top = waterfallTopUtcMs();
        while (m_dsrRows.size() > keep) {
            const qint64 first = m_dsrRows.firstKey();
            const qint64 last = m_dsrRows.lastKey();
            m_dsrRows.remove(std::abs(top - first) > std::abs(last - top) ? first : last);
        }
    }
    if (!m_wfLive) {
        rebuildWaterfallViewport();
    }
    markOverlayDirty();
}

void SpectrumWidget::dsrPastRowsRefused(const QString& reason)
{
    m_dsrRowsInFlight = false;
    m_dsrDrawing = false;
    m_dsrRowsRefusal = reason;
    markOverlayDirty();
}

void SpectrumWidget::dsrPlayRefused(const QString& reason)
{
    m_dsrPlayRefusal = reason;
    markOverlayDirty();
}

QString SpectrumWidget::dsrWaterfallReason() const
{
    if (m_wfLive) {
        return {};
    }
    if (!m_dsrAvailable) {
        return m_dsrReason;
    }
    if (!m_dsrRowsRefusal.isEmpty()) {
        return m_dsrRowsRefusal;
    }
    return !m_dsrPlayRefusal.isEmpty() ? m_dsrPlayRefusal : m_dsrNote;
}

void SpectrumWidget::setDsrRewindAvailable(bool available, const QString& reason, qint64 oldestUtcMs)
{
    const bool changed = available != m_dsrAvailable || reason != m_dsrReason
        || oldestUtcMs != m_dsrOldestUtcMs;
    if (!changed) {
        return;
    }
    m_dsrAvailable = available;
    m_dsrReason = available ? QString() : reason;
    m_dsrOldestUtcMs = available ? oldestUtcMs : 0;
    if (!available) {
        clearDsrRows();
        m_dsrRowsInFlight = false;
        m_dsrDrawing = false;
    }
    if (!m_wfLive) {
        rebuildWaterfallViewport();   // clamps the offset to what is kept now
    } else {
        layoutDsrChildren();
    }
    markOverlayDirty();
}

void SpectrumWidget::setDsrRewound(bool rewound, qint64 playedUtcMs)
{
    const bool was = m_dsrRewound;
    m_dsrRewound = rewound;
    if (rewound) {
        // Entering the past: its average starts from its first frame.
        if (!was) {
            resetDsrPastAverage();
        }
        if (playedUtcMs > 0) {
            const int age = std::clamp(waterfallAgeForUtcMs(playedUtcMs), 0,
                                       maxWaterfallHistoryOffsetRows());
            // Already following: a row or two of drift is left alone.
            if (!was || std::abs(age - m_wfHistoryOffsetRows) > 2) {
                // More is a jump in time: the average starts again there.
                if (was) {
                    resetDsrPastAverage();
                }
                m_wfHistoryOffsetRows = age;
            }
        }
        m_wfLive = false;
        m_dsrPlayRefusal.clear();
        rebuildWaterfallViewport();
        askDsrPastSpectrum();
    } else {
        m_dsrPastTrace = NereusSDR::DsrPastFrames{};
        resetDsrPastAverage();
        m_dsrSpectrumInFlight = false;
    }
    markOverlayDirty();
    update();
}

void SpectrumWidget::setDsrLiveReturnPending(bool pending)
{
    if (pending != m_dsrLiveReturnPending) {
        m_dsrLiveReturnPending = pending;
        markOverlayDirty();
    }
}

qint64 SpectrumWidget::dsrPlayingUtcMs()
{
    // The top row is the moment playing when it got there; the sound goes
    // on in real time until the next row moves the top, at most one row.
    const qint64 top = waterfallTopUtcMs();
    const qint64 now = wfNowMs();
    if (top != m_dsrTopAnchorUtcMs) {
        m_dsrTopAnchorUtcMs = top;
        m_dsrTopAnchorAtMs = now;
    }
    const qint64 rowMs = std::max<qint64>(1, std::llround(waterfallRowPeriodMs()));
    return top + std::clamp<qint64>(now - m_dsrTopAnchorAtMs, 0, rowMs);
}

void SpectrumWidget::askDsrPastSpectrum()
{
    if (!m_dsrRewound) {
        return;
    }
    // Followed even when no ask goes out, so the moment runs from when the
    // top really moved.
    const qint64 playing = dsrPlayingUtcMs();
    if (m_dsrSpectrumInFlight) {
        return;
    }
    const qint64 now = wfNowMs();
    const qint64 periodMs = std::max(1, m_displayTimer.interval());
    if (m_dsrSpectrumAskedMs > 0 && now - m_dsrSpectrumAskedMs < periodMs - periodMs / kDsrSpectrumSlackDivisor) {
        return;
    }
    m_dsrSpectrumAskedMs = now;
    m_dsrSpectrumInFlight = true;
    emit dsrPastSpectrumWanted(playing);
}

void SpectrumWidget::setDsrPastSpectrum(const NereusSDR::DsrPastFrames& frame)
{
    m_dsrSpectrumInFlight = false;
    if (!m_dsrRewound) {
        return;
    }
    // The PAST tag is in the static overlay: redrawn when it appears.
    const bool tagWas = !m_dsrPastTrace.rows.isEmpty();
    m_dsrPastTrace = frame;
    averageDsrPastFrame();
    updateReducedSpectrumOverlays();   // substitutes the trace first
    // Drawn on the next display tick, as a live frame is (m_hasNewSpectrum),
    // so answers that come unevenly still show at the display's own pace.
    m_hasNewSpectrum = true;
    emit spectrumFrameRendered();
    if (!tagWas && !m_dsrPastTrace.rows.isEmpty()) {
        markOverlayDirty();
    }
    // An answer that took a frame or more: the moment has moved on, so the
    // next is asked for now rather than on the next tick.
    askDsrPastSpectrum();
}

void SpectrumWidget::dsrPastSpectrumRefused()
{
    m_dsrSpectrumInFlight = false;
}

void SpectrumWidget::resetDsrPastAverage()
{
    m_dsrPastAvenger.clear();
    m_dsrPastAveraged.clear();
}

void SpectrumWidget::averageDsrPastFrame()
{
    if (m_dsrPastTrace.rows.isEmpty()) {
        return;
    }
    const QVector<float>& past = m_dsrPastTrace.rows.constFirst();
    if (past.isEmpty()) {
        return;
    }
    // The live trace's averaging, as PanSpectrumPipeline runs it on a live
    // frame (SpectrumReducer::reduce: the avenger after the detector). The
    // Core already took the Peak detector and the window's dBm offset
    // (DsrPastRenderer::toPixels), so the points go in as linear power with
    // no further scale.
    const NereusSDR::PanReductionPlane plane = spectrumReductionPlane();
    // After a reset (resetDsrPastAverage) or a new layout the average
    // starts from this frame.
    const bool fresh = m_dsrPastAveraged.size() != past.size();
    if (m_dsrPastAvenger.numPixels() != past.size()) {
        m_dsrPastAvenger.resize(int(past.size()));
    }
    if (plane.averageMode == SpectrumAvenger::kTimeWindowMode) {
        m_dsrPastAvenger.setNumAverage(plane.averageFrames);
    }
    QVector<float> linear(past.size());
    for (qsizetype k = 0; k < past.size(); ++k) {
        linear[k] = std::pow(10.0f, past[k] / 10.0f);
    }
    // Fresh, it starts from this frame rather than climbing from WDSP's
    // starting value (-160 dB in Log Recursive): the first frame there is
    // drawn as it is and the next ones average onto it, as a warm live
    // trace looks.
    if (fresh) {
        m_dsrPastAvenger.clear();
        m_dsrPastAvenger.startFrom(linear, plane.averageMode, 1.0);
    }
    m_dsrPastAvenger.apply(linear, plane.averageMode, plane.averageAlpha, 1.0, {}, false, 0.0,
                           m_dsrPastAveraged);
}

void SpectrumWidget::substituteDsrPastTrace()
{
    if (!m_dsrRewound || m_dsrPastTrace.rows.isEmpty() || m_dsrPastTrace.hzPerBin <= 0.0) {
        return;
    }
    const QVector<float>& past = m_dsrPastAveraged.size() == m_dsrPastTrace.rows.constFirst().size()
        ? m_dsrPastAveraged : m_dsrPastTrace.rows.constFirst();
    const int n = !m_renderedPixels.isEmpty() ? int(m_renderedPixels.size())
                                              : qMax(width() - effectiveStripW(), 800);
    if (m_renderedPixels.size() != n) {
        m_renderedPixels.resize(n);
    }
    const double startHz = m_centerHz - m_bandwidthHz / 2.0;
    for (int x = 0; x < n; ++x) {
        const double hz = startHz + (x + 0.5) * m_bandwidthHz / n;
        const double k = std::floor((hz - m_dsrPastTrace.firstBinHz) / m_dsrPastTrace.hzPerBin);
        m_renderedPixels[x] = k >= 0.0 && k < double(past.size())
            ? past[qsizetype(k)] : NereusSDR::DsrPastRenderer::kFloorDbm;
    }
    // The visual notch dents the past trace as a live one (the pipeline's
    // notchDent), and the S-meter reads it undented (measurementPixels).
    if (visualNotchWillDent()) {
        m_undentedPixels = m_renderedPixels;
        applyVisualNotchDent(m_renderedPixels);
    } else {
        m_undentedPixels.clear();
    }
}

void SpectrumWidget::setDsrHours(const QList<NereusSDR::DsrHour>& hours)
{
    if (auto* map = qobject_cast<DsrHoursMap*>(m_dsrHoursMap.data())) {
        map->setHours(hours);
    }
}

void SpectrumWidget::jumpWaterfallTo(qint64 utcMs)
{
    m_dsrRowsRefusal.clear();
    m_wfHistoryOffsetRows = std::clamp(waterfallAgeForUtcMs(utcMs), 0,
                                       maxWaterfallHistoryOffsetRows());
    m_wfLive = false;
    rebuildWaterfallViewport();
    markOverlayDirty();
    dsrPlayFromTop();
}

void SpectrumWidget::dsrPlayFromTop()
{
    if (m_wfLive) {
        return;
    }
    m_dsrPlayRefusal.clear();
    markOverlayDirty();
    // A new moment: the past average starts again from its first frame.
    resetDsrPastAverage();
    if (m_dsrRewound) {
        // Already playing the past: the sound follows the picture's top.
        emit dsrPastSeekWanted(waterfallTopUtcMs());
        askDsrPastSpectrum();
        return;
    }
    if (!m_dsrAvailable) {
        return;   // the waterfall already shows why (recorder off, older Core)
    }
    // The picture moves with the sound from here (its top row is the moment
    // heard); a refusal takes this back and shows why.
    m_dsrRewound = true;
    m_dsrLiveReturnPending = false;
    emit dsrPastPlayWanted(waterfallTopUtcMs());
    askDsrPastSpectrum();
}

QWidget* SpectrumWidget::dsrHoursMapForTest() const
{
    return m_dsrHoursMap.data();
}

QWidget* SpectrumWidget::dsrGotoBoxForTest() const
{
    return m_dsrGoto.data();
}

QWidget* SpectrumWidget::dsrSaveButtonForTest() const
{
    return m_dsrSaveButton.data();
}

QWidget* SpectrumWidget::dsrSaveBoxForTest() const
{
    return m_dsrSaveBox.data();
}

void SpectrumWidget::setDsrSaveEstimates(double panBytesPerMs, bool soundAsWav)
{
    m_dsrPanBytesPerMs = panBytesPerMs;
    m_dsrSoundAsWav = soundAsWav;
    if (auto* box = qobject_cast<DsrSaveBox*>(m_dsrSaveBox.data())) {
        box->setEstimates(panBytesPerMs, soundAsWav);
    }
}

void SpectrumWidget::showDsrNote(const QString& text)
{
    m_dsrNote = text;
    const quint64 serial = ++m_dsrNoteSerial;
    QTimer::singleShot(kDsrNoteMs, this, [this, serial] {
        if (serial == m_dsrNoteSerial) {
            m_dsrNote.clear();
            markOverlayDirty();
        }
    });
    markOverlayDirty();
}

void SpectrumWidget::toggleDsrSaveBracket()
{
    auto* map = qobject_cast<DsrHoursMap*>(m_dsrHoursMap.data());
    if (map == nullptr || !m_dsrAvailable || m_wfLive) {
        return;
    }
    if (map->hasBracket()) {
        takeDownDsrSave();
        return;
    }
    if (!m_dsrSaveBox) {
        auto* box = new DsrSaveBox(this);
        box->hide();
        box->setEstimates(m_dsrPanBytesPerMs, m_dsrSoundAsWav);
        connect(box, &DsrSaveBox::saveWanted, this, [this](qint64 fromMs, qint64 toMs, bool wholePan) {
            takeDownDsrSave();
            emit dsrSaveStretchWanted(fromMs, toMs, wholePan);
        });
        connect(box, &DsrSaveBox::cancelled, this, &SpectrumWidget::takeDownDsrSave);
        m_dsrSaveBox = box;
    }
    if (m_dsrGoto) {
        m_dsrGoto->hide();
    }
    // hours.html: the ten minutes from the top row, ending no later than a
    // second ago.
    const qint64 to = std::min(wfNowMs() - kDsrSaveNewestGapMs, waterfallTopUtcMs() + kDsrSaveDefaultMs);
    map->setBracket(to - kDsrSaveDefaultMs, to);
    m_dsrSaveBox->show();
    m_dsrSaveBox->raise();
    placeDsrSaveBox();
    if (m_dsrSaveButton) {
        m_dsrSaveButton->setProperty("on", true);
        m_dsrSaveButton->style()->unpolish(m_dsrSaveButton);
        m_dsrSaveButton->style()->polish(m_dsrSaveButton);
    }
}

void SpectrumWidget::takeDownDsrSave()
{
    if (auto* map = qobject_cast<DsrHoursMap*>(m_dsrHoursMap.data())) {
        map->clearBracket();
    }
    if (m_dsrSaveBox) {
        m_dsrSaveBox->hide();
    }
    if (m_dsrSaveButton && m_dsrSaveButton->property("on").toBool()) {
        m_dsrSaveButton->setProperty("on", false);
        m_dsrSaveButton->style()->unpolish(m_dsrSaveButton);
        m_dsrSaveButton->style()->polish(m_dsrSaveButton);
    }
}

void SpectrumWidget::placeDsrSaveBox()
{
    auto* map = qobject_cast<DsrHoursMap*>(m_dsrHoursMap.data());
    auto* box = qobject_cast<DsrSaveBox*>(m_dsrSaveBox.data());
    if (map == nullptr || box == nullptr || !map->hasBracket()) {
        return;
    }
    box->setStretch(map->bracketFromUtcMs(), map->bracketToUtcMs());
    // hours.html: beside the map, its top 55 px above the bracket's middle,
    // kept on the waterfall.
    const QRect wf = spectrumLayout().waterfall;
    const QRect r = map->bracketRect();
    const int middle = map->y() + (r.top() + r.bottom()) / 2;
    const int top = std::clamp(middle - DsrSaveBox::kAboveMiddlePx, wf.top() + 3,
                               std::max(wf.top() + 3, wf.bottom() - box->height()));
    box->move(std::max(0, map->x() - DsrSaveBox::kWidth - DsrSaveBox::kGapPx), top);
}

void SpectrumWidget::layoutDsrChildren()
{
    // Only beside a waterfall a recordings link has spoken for (available,
    // or a reason it is not): a pan without one stays as it was.
    const bool show = !m_wfLive && !m_waterfall.isNull()
        && (m_dsrAvailable || !m_dsrReason.isEmpty());
    if (!show) {
        if (m_dsrHoursMap) {
            m_dsrHoursMap->hide();
        }
        if (m_dsrGoto) {
            m_dsrGoto->hide();
        }
        // Going live takes the bracket down (hours.html goLive).
        takeDownDsrSave();
        if (m_dsrSaveButton) {
            m_dsrSaveButton->hide();
        }
        return;
    }
    if (!m_dsrHoursMap) {
        auto* map = new DsrHoursMap(this);
        map->hide();
        connect(map, &DsrHoursMap::jumpRequested, this, [this](qint64 utcMs) {
            if (m_dsrGoto) {
                m_dsrGoto->hide();
            }
            jumpWaterfallTo(utcMs);
        });
        connect(map, &DsrHoursMap::bracketChanged, this, [this](qint64, qint64) { placeDsrSaveBox(); });
        m_dsrHoursMap = map;
    }
    auto* map = static_cast<DsrHoursMap*>(m_dsrHoursMap.data());
    const SpectrumLayout layout = spectrumLayout();
    const QRect strip = waterfallTimeScaleRect(layout.waterfallChrome);
    const QRect wf = layout.waterfall;
    map->setGeometry(strip.left() - DsrHoursMap::kWidth, wf.top() + DsrHoursMap::kTopGap,
                     DsrHoursMap::kWidth, std::max(0, wf.height() - DsrHoursMap::kTopGap));
    const qint64 now = wfNowMs();
    const qint64 ownOldestMs = m_wfHistoryRowCount > 0
        ? waterfallUtcMsForAge(m_wfHistoryRowCount - 1) : now;
    const qint64 oldest = m_dsrAvailable && m_dsrOldestUtcMs > 0
        ? std::min(m_dsrOldestUtcMs, ownOldestMs) : ownOldestMs;
    map->setRange(oldest, now);
    map->setOwnSpanMs(now - ownOldestMs);
    map->setPosition(waterfallTopUtcMs());
    const QString reason = m_dsrAvailable ? QString() : m_dsrReason;
    if (map->unavailableReason() != reason) {
        map->setUnavailableReason(reason);
    }
    if (map->isHidden()) {
        map->show();
        map->raise();
        if (m_dsrAvailable) {
            emit dsrHoursWanted();
        }
    }
    if (m_dsrGoto && m_dsrGoto->isVisible()) {
        m_dsrGoto->move(std::max(0, map->x() - m_dsrGoto->width() - 6), m_dsrGoto->y());
    }
    // SAVE above the map (hours.html #saveBtn): 44 by 18, 2 px below the
    // waterfall's top.
    if (!m_dsrSaveButton) {
        auto* save = new QPushButton(QStringLiteral("SAVE"), this);
        save->setObjectName(QStringLiteral("DsrSaveButton"));
        save->setFocusPolicy(Qt::NoFocus);
        save->setStyleSheet(QStringLiteral(
            "#DsrSaveButton { border-radius: 4px; border: 1px solid #405060; background: #1b1b1f;"
            " color: #e8e8ec; font-weight: 700; font-size: 9.5px; padding: 0; }"
            "#DsrSaveButton[on=\"true\"] { background: #264e78; border-color: #4a7ba8; color: #ffffff; }"
            "#DsrSaveButton:disabled { color: #6a6a70; border-color: #2c2c31; }"));
        connect(save, &QPushButton::clicked, this, &SpectrumWidget::toggleDsrSaveBracket);
        m_dsrSaveButton = save;
    }
    constexpr int kSaveButtonHeight = 18;
    constexpr int kSaveButtonTopGap = 2;
    m_dsrSaveButton->setGeometry(map->x(), wf.top() + kSaveButtonTopGap, DsrHoursMap::kWidth, kSaveButtonHeight);
    m_dsrSaveButton->setEnabled(m_dsrAvailable);
    m_dsrSaveButton->setToolTip(m_dsrAvailable
                                    ? QStringLiteral("Save a stretch to Recordings before it is overwritten")
                                    : m_dsrReason);
    if (!m_dsrAvailable) {
        takeDownDsrSave();
    }
    if (m_dsrSaveButton->isHidden()) {
        m_dsrSaveButton->show();
        m_dsrSaveButton->raise();
    }
    if (m_dsrSaveBox && m_dsrSaveBox->isVisible()) {
        placeDsrSaveBox();
    }
}

void SpectrumWidget::openDsrGoto(qint64 utcMs, int y)
{
    if (m_wfLive || (!m_dsrAvailable && m_dsrReason.isEmpty() && m_wfHistoryRowCount == 0)) {
        return;
    }
    if (!m_dsrGoto) {
        // The mockup's box: "Go to [13:05] UTC [Go]", and a line under it
        // when the time cannot be reached.
        auto* box = new QFrame(this);
        box->setObjectName(QStringLiteral("DsrGotoBox"));
        box->setStyleSheet(QStringLiteral(
            "#DsrGotoBox { background: #1b1b1f; border: 1px solid #3d3d41; border-radius: 4px; }"
            "#DsrGotoBox QLabel { color: #e8e8ec; background: transparent; border: none; font-size: 12px; }"
            "#DsrGotoBox QLabel#DsrGotoNote { color: #ff8a8a; }"
            "#DsrGotoBox QLineEdit { min-width: 66px; max-width: 74px; min-height: 20px; border-radius: 4px;"
            " border: 1px solid #3d3d41; background: #040406; color: #ffffff; font-weight: 600; }"
            "#DsrGotoBox QPushButton { min-height: 20px; padding: 0 9px; border-radius: 5px;"
            " border: 1px solid #4a7ba8; background: #264e78; color: #ffffff; font-weight: 700; }"));
        auto* outer = new QVBoxLayout(box);
        outer->setContentsMargins(6, 6, 6, 6);
        outer->setSpacing(4);
        auto* row = new QHBoxLayout;
        row->setSpacing(4);
        row->addWidget(new QLabel(QStringLiteral("Go to"), box));
        auto* edit = new QLineEdit(box);
        edit->setObjectName(QStringLiteral("DsrGotoEdit"));
        edit->setMaxLength(8);
        edit->setAlignment(Qt::AlignCenter);
        edit->setToolTip(QStringLiteral("A UTC time, like 13:05 or 13:05:30"));
        row->addWidget(edit);
        row->addWidget(new QLabel(QStringLiteral("UTC"), box));
        auto* go = new QPushButton(QStringLiteral("Go"), box);
        go->setObjectName(QStringLiteral("DsrGotoGo"));
        row->addWidget(go);
        outer->addLayout(row);
        auto* note = new QLabel(box);
        note->setObjectName(QStringLiteral("DsrGotoNote"));
        note->hide();
        outer->addWidget(note);
        connect(go, &QPushButton::clicked, this, &SpectrumWidget::dsrGotoSubmit);
        connect(edit, &QLineEdit::returnPressed, this, &SpectrumWidget::dsrGotoSubmit);
        // Escape closes it.
        auto* close = new QAction(box);
        close->setShortcut(QKeySequence(Qt::Key_Escape));
        close->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        connect(close, &QAction::triggered, box, &QWidget::hide);
        box->addAction(close);
        box->hide();
        m_dsrGoto = box;
    }
    auto* edit = m_dsrGoto->findChild<QLineEdit*>(QStringLiteral("DsrGotoEdit"));
    auto* note = m_dsrGoto->findChild<QLabel*>(QStringLiteral("DsrGotoNote"));
    if (edit != nullptr) {
        edit->setText(QDateTime::fromMSecsSinceEpoch(utcMs, QTimeZone::utc())
                          .toString(QStringLiteral("HH:mm")));
    }
    if (note != nullptr) {
        note->hide();
    }
    m_dsrGoto->adjustSize();
    layoutDsrChildren();
    const SpectrumLayout layout = spectrumLayout();
    const int mapLeft = m_dsrHoursMap ? m_dsrHoursMap->x()
                                      : waterfallTimeScaleRect(layout.waterfallChrome).left();
    const int top = std::clamp(y - 14, layout.waterfall.top(),
                               std::max(layout.waterfall.top(), layout.waterfall.bottom() - m_dsrGoto->height()));
    m_dsrGoto->move(std::max(0, mapLeft - m_dsrGoto->width() - 6), top);
    m_dsrGoto->show();
    m_dsrGoto->raise();
    if (edit != nullptr) {
        edit->setFocus();
        edit->selectAll();
    }
}

void SpectrumWidget::dsrGotoSubmit()
{
    if (!m_dsrGoto) {
        return;
    }
    auto* edit = m_dsrGoto->findChild<QLineEdit*>(QStringLiteral("DsrGotoEdit"));
    auto* note = m_dsrGoto->findChild<QLabel*>(QStringLiteral("DsrGotoNote"));
    const auto say = [this, note](const QString& words) {
        if (note != nullptr) {
            note->setText(words);
            note->show();
            m_dsrGoto->adjustSize();
        }
    };
    const qint64 now = wfNowMs();
    const std::optional<qint64> at = parseTypedUtcTime(edit != nullptr ? edit->text() : QString(), now);
    if (!at) {
        say(QStringLiteral("Type a time like 13:05"));
        return;
    }
    const qint64 ownOldestMs = m_wfHistoryRowCount > 0
        ? waterfallUtcMsForAge(m_wfHistoryRowCount - 1) : now;
    const qint64 oldest = m_dsrAvailable && m_dsrOldestUtcMs > 0 ? m_dsrOldestUtcMs : ownOldestMs;
    if (*at < oldest) {
        const QString hm = QDateTime::fromMSecsSinceEpoch(oldest, QTimeZone::utc())
                               .toString(QStringLiteral("HH:mm"));
        say(m_dsrAvailable ? QStringLiteral("The Core keeps back to %1 UTC").arg(hm)
                           : QStringLiteral("This window holds back to %1 UTC").arg(hm));
        return;
    }
    m_dsrGoto->hide();
    jumpWaterfallTo(*at);
}

void SpectrumWidget::drawDsrOverlay(QPainter& p, const QRect& specRect, const QRect& wfRect)
{
    // PAST on the spectrum while it shows the moment played.
    if (m_dsrRewound && !m_dsrPastTrace.rows.isEmpty()) {
        QFont f = WorkspacePreview::readableFont(p.font(), p.device());
        f.setPixelSize(10);
        f.setBold(true);
        f.setLetterSpacing(QFont::PercentageSpacing, 106);
        f = WorkspacePreview::readableFont(f, p.device());
        p.setFont(f);
        const QFontMetrics fm(f, p.device());
        const QString past = QStringLiteral("PAST");
        constexpr int kPastLeft = 84;
        constexpr int kPastTop = 6;
        const QRect tag(specRect.left() + kPastLeft, specRect.top() + kPastTop,
                        fm.horizontalAdvance(past) + 14, fm.height() + 2);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xc0, 0x20, 0x20));
        p.drawRoundedRect(tag, 3, 3);
        p.setPen(Qt::white);
        p.drawText(tag, Qt::AlignCenter, past);
    }
    if (m_wfLive) {
        return;
    }
    const QRect strip = waterfallTimeScaleRect(wfRect);
    const bool mapShown = m_dsrHoursMap && m_dsrHoursMap->isVisible();
    const int pictureRight = (mapShown ? m_dsrHoursMap->x() : strip.left()) - 1;
    const QRect picture(wfRect.left(), wfRect.top(), std::max(0, pictureRight - wfRect.left()),
                        wfRect.height());
    if (m_dsrDrawing) {
        // "Drawing" dims the picture while the Core draws it.
        p.fillRect(picture, QColor(5, 5, 12, 184));
        QFont f = WorkspacePreview::readableFont(p.font(), p.device());
        f.setPixelSize(13);
        f.setWeight(QFont::DemiBold);
        f = WorkspacePreview::readableFont(f, p.device());
        p.setFont(f);
        p.setPen(QColor(0xc8, 0xd8, 0xe8));
        const QString at = QDateTime::fromMSecsSinceEpoch(m_dsrDrawingAtMs, QTimeZone::utc())
                               .toString(QStringLiteral("HH:mm"));
        p.drawText(picture, Qt::AlignCenter,
                   QStringLiteral("Digital Spectrum Recorder: drawing %1…").arg(at));
    }
    // Why the past past this window cannot be reached or played, in words.
    const QString why = dsrWaterfallReason();
    if (!why.isEmpty()) {
        QFont f = WorkspacePreview::readableFont(p.font(), p.device());
        f.setPixelSize(12);
        f.setBold(false);
        f = WorkspacePreview::readableFont(f, p.device());
        p.setFont(f);
        const QFontMetrics fm(f, p.device());
        // A few pixels of slack: the text is measured and drawn at slightly
        // different widths on a scaled screen.
        constexpr int kReasonSlackPx = 4;
        const int textW = std::min(fm.horizontalAdvance(why) + kReasonSlackPx,
                                   std::max(40, picture.width() - 40));
        const QRect box(picture.right() - textW - 24, picture.bottom() - fm.height() - 22,
                        textW + 16, fm.height() + 12);
        p.setPen(QColor(0x3d, 0x3d, 0x41));
        p.setBrush(QColor(0x1b, 0x1b, 0x1f));
        p.drawRoundedRect(box, 4, 4);
        p.setPen(QColor(0xe8, 0xe8, 0xec));
        p.drawText(box.adjusted(8, 0, -8, 0), Qt::AlignVCenter | Qt::AlignLeft,
                   fm.elidedText(why, Qt::ElideRight, textW));
    }
}

// Sub-epic E — flush ring buffer + force live. Called from clearDisplay()
// and from setFrequencyRange's largeShift branch (NereusSDR divergence;
// see plan §authoring-time #3).
void SpectrumWidget::clearWaterfallHistory()
{
    traceRxHistoryEvent(RxHistoryEvent::WaterfallClear);
    if (!m_waterfallHistory.isNull()) {
        m_waterfallHistory.fill(Qt::black);
    }
    // Codex P2 (PR #140): also clear the live viewport + reset its write
    // head so a disconnect-flush actually shows a clean waterfall on
    // reconnect, instead of stale rows from the previous session rolling
    // off one frame at a time. The largeShift path's reprojectWaterfall
    // already reallocates m_waterfall, so this is a no-op there; the
    // disconnect path (MainWindow → connectionStateChanged) had no
    // preceding reset.
    if (!m_waterfall.isNull()) {
        m_waterfall.fill(Qt::black);
    }
    m_wfWriteRow = 0;
    m_wfCatchUp.reset();
    std::fill(m_wfHistoryTimestamps.begin(), m_wfHistoryTimestamps.end(), 0);
    std::fill(m_wfHistoryTransmit.begin(), m_wfHistoryTransmit.end(), quint8(0));
    std::fill(m_wfHistoryWindows.begin(), m_wfHistoryWindows.end(), WaterfallRowWindow{});
    std::fill(m_wfHistorySequences.begin(), m_wfHistorySequences.end(), quint64(0));
    m_imdWaterfallAnnotations.clear();
    m_imdEarlyHistoryRows.clear();
    m_imdPendingCorrectionEdge.reset();
    m_wfHistoryWriteRow = 0;
    m_wfHistoryRowCount = 0;
    m_wfHistoryOffsetRows = 0;
    m_wfLive = true;
    // From AetherSDR src/gui/SpectrumWidget.cpp:1601-1603 [@1e0718ad]: a
    // waterfall reset drops the NB Blank baseline and last good row with
    // the rows they were measured on, so a row from before the clear is
    // never drawn after it.
    resetWaterfallBlanker();
    markOverlayDirty();
}

std::optional<qreal> SpectrumWidget::imdEventY(quint64 sequence,
                                                qreal glideRows) const
{
    if (sequence == 0 || sequence > m_wfNextRowSequence
        || m_wfHistoryRowCount <= 0) { return std::nullopt; }
    const quint64 age = m_wfNextRowSequence - sequence;
    if (age >= static_cast<quint64>(m_wfHistoryRowCount)) { return std::nullopt; }
    const int index = historyRowIndexForAge(static_cast<int>(age));
    if (index < 0 || m_wfHistorySequences.value(index) != sequence) {
        return std::nullopt;
    }
    return ImdWaterfallAnnotations::visibleRowY(static_cast<int>(age),
        m_wfHistoryOffsetRows, m_wfVisibleRows, glideRows);
}

// Phase 3F Sub-Epic F Task 6: store the latest per-ADC wideband bins.
//
// Still no update() here. The display timer drives repaints at a fixed rate
// (m_displayTimer, 30 fps by default) and the next tick picks these up, so
// asking for a GPU pass per wideband frame would only add cost.
void SpectrumWidget::setWidebandBins(int adcIndex, const QVector<float>& dbmBins)
{
    if (adcIndex == 0) {
        m_widebandBinsAdc0 = dbmBins;
    } else if (adcIndex == 1) {
        m_widebandBinsAdc1 = dbmBins;
    }
}

// Existing public display helpers delegate to the Core reference shared
// with remote endpoint production. Arithmetic and source explanations live
// in WidebandDisplayReference.cpp; local rendering and station offset
// ownership are unchanged.
float SpectrumWidget::widebandFftNormalisationDb()
{
    return NereusSDR::widebandFftNormalisationDb();
}

float SpectrumWidget::widebandBandwidthNormalisationDb(
    SpectrumDetector detector) const
{
    return NereusSDR::widebandBandwidthNormalisationDb(
        m_widebandAdcRateHz, binWidthHz(), m_fftWindowEnb, detector);
}

float SpectrumWidget::widebandTotalCalibrationDb(SpectrumDetector detector) const
{
    return NereusSDR::widebandRelativeReferenceDb(
        m_widebandAdcRateHz, binWidthHz(), m_fftWindowEnb, detector);
}

void SpectrumWidget::setWidebandAdcIndex(int adcIndex)
{
    // Two ADC slots is the ceiling for every supported SKU; anything else is
    // a resolution failure upstream and must not silently select ADC1.
    m_widebandAdcIndex = (adcIndex == 1) ? 1 : 0;
}

void SpectrumWidget::setWidebandAdcRateHz(double rateHz)
{
    if (rateHz > 0.0) {
        m_widebandAdcRateHz = rateHz;
    }
}

// How far out the operator is allowed to zoom.
//
// Bench 2026-08-08: this is why "Extended view (wideband wings)" did nothing
// even with the paint implemented. BOTH zoom gestures clamped the visible
// bandwidth to m_sampleRateHz (the wheel at wheelEvent, the frequency-scale
// drag at mouseMoveEvent), and m_extendedMode's only trigger is
// `m_bandwidthHz > m_sampleRateHz`. The mode was unreachable from any
// operator gesture: the toggle enabled a state the UI could not enter.
//
// The extended ceiling is the wideband ADC's Nyquist because that is exactly
// the span wing data exists for -- WidebandFftEngine emits bins covering
// 0..adcRate/2 (matching Thetis wbDisplay.cs:4680-4704 [v2.10.3.15], where
// no clipping and no zoom leave low_freq = 0 and high_freq = sample_rate/2).
// Zooming past it would only add panel that can never be filled.
//
// With extended view switched off the ceiling stays exactly where it was, so
// the operator override still pins a pan to its DDC.
double SpectrumWidget::maxZoomOutBandwidthHz() const
{
    if (!m_extendedViewAllowed || m_sampleRateHz <= 0.0) {
        return m_sampleRateHz;
    }
    if (m_remoteSpectrum) {
        return m_remoteWidebandAvailable && m_remoteWidebandAdcRateHz > 0.0
            ? std::max(m_sampleRateHz, m_remoteWidebandAdcRateHz / 2.0)
            : m_sampleRateHz;
    }
    return m_localWidebandAvailable
        ? std::max(m_sampleRateHz, m_widebandAdcRateHz / 2.0)
        : m_sampleRateHz;
}

void SpectrumWidget::setDisplayWindowClamped(double centreHz,
                                             double requestedSpanHz)
{
    const double ceiling = maxZoomOutBandwidthHz();
    double span = requestedSpanHz;
    if (span <= 0.0 || (ceiling > 0.0 && span > ceiling)) {
        span = ceiling;
    }
    if (span > 0.0) {
        if (m_remoteSpectrum) {
            setDisplayWindowPreservingHistory(centreHz, span);
        } else {
            setFrequencyRange(centreHz, span);
        }
    }
}

// Phase 3F Sub-Epic F Task 7 geometry, finished 2026-08-08.
//
// The DDC covers m_ddcCenterHz +/- m_sampleRateHz/2. Mapped into the window
// m_centerHz +/- m_bandwidthHz/2, that is the listenable island; everything
// else is wing. Not extended -> the island is the whole panel, so every
// caller degrades to the pre-existing behaviour by construction.
// Clipped half-span, not the full rate: the outer kDdcClipFraction of the DDC
// is filter skirt and is not drawn. Three things have to agree on this number
// or the display contradicts itself in the 4% strips, so there is one
// definition of it. See the header.
double SpectrumWidget::ddcIslandHalfSpanHz() const
{
    return m_sampleRateHz * (0.5 - kDdcClipFraction);
}

std::pair<int, int> SpectrumWidget::listenableIslandPixels(int displayWidth) const
{
    if (displayWidth <= 0) {
        return {0, -1};
    }
    if (!m_extendedMode || m_sampleRateHz <= 0.0 || m_bandwidthHz <= 0.0) {
        return {0, displayWidth - 1};
    }

    // Has to agree with the bin range updateSpectrumLinear feeds the
    // detector, or the island's signals would land at the wrong frequencies.
    const double ddcHalfSpanHz = ddcIslandHalfSpanHz();
    const double displayLowHz = m_centerHz - m_bandwidthHz / 2.0;
    const double ddcLowHz     = m_ddcCenterHz - ddcHalfSpanHz;
    const double ddcHighHz    = m_ddcCenterHz + ddcHalfSpanHz;
    const double hzPerPixel   = m_bandwidthHz / static_cast<double>(displayWidth);

    // No overlap at all: the operator has panned far enough into a wing that
    // the DDC is off the window entirely. Say so with an empty span rather
    // than clamping both ends together, which manufactured a one-pixel island
    // at whichever edge was nearest and put DDC bins on a pixel the DDC does
    // not cover. Callers read an empty span as "the wideband plane owns every
    // pixel". Found by Codex on PR #318.
    const double displayHighHz = m_centerHz + m_bandwidthHz / 2.0;
    if (ddcHighHz < displayLowHz || ddcLowHz > displayHighHz) {
        return {0, -1};
    }

    int first = static_cast<int>(std::floor((ddcLowHz - displayLowHz) / hzPerPixel));
    int last  = static_cast<int>(std::ceil((ddcHighHz - displayLowHz) / hzPerPixel)) - 1;

    first = std::clamp(first, 0, displayWidth - 1);
    last  = std::clamp(last, 0, displayWidth - 1);
    if (last < first) {
        last = first;
    }
    return {first, last};
}

// Phase 3F Sub-Epic F Task 8, finished 2026-08-08.
//
// Frequency axis from Thetis wbDisplay.cs:4680-4704 [v2.10.3.15]: for real
// samples `bin_width = sample_rate / fft_size`, and with no clipping or zoom
// the usable span works out to 0..sample_rate/2 -- which is exactly the range
// WidebandFftEngine documents. NereusSDR's engine drops the DC bin, so
// dbmBins[i] is the FFT's bin i+1 and sits at (i+1) * bin_width.
//
// dB scale from Thetis wbDisplay.cs:2106 [v2.10.3.15]:
//   max = current_display_data[i];
//   max += rx_display_cal_offset;
//   max += preamp_offset;
void SpectrumWidget::fillWidebandWings(QVector<float>& linearPixels,
                                       int islandFirstPx, int islandLastPx,
                                       double dbmOffset,
                                       SpectrumDetector detector,
                                       QVector<bool>* placeholder) const
{
    const int width = static_cast<int>(linearPixels.size());
    if (placeholder) {
        placeholder->fill(false, std::max(width, 0));
    }
    if (width <= 0 || m_bandwidthHz <= 0.0) {
        return;
    }
    // Ordinary (non-extended) pan: the island IS the panel, so there are no
    // wing pixels. Returning here rather than falling into a loop that skips
    // every pixel keeps the common path free of per-frame work.
    if (islandFirstPx <= 0 && islandLastPx >= width - 1) {
        return;
    }

    const QVector<float>& bins = (m_widebandAdcIndex == 1) ? m_widebandBinsAdc1
                                                           : m_widebandBinsAdc0;
    // Bin SPACING for the frequency mapping (where a bin sits). The
    // bandwidth it integrates is a separate, larger figure and lives in
    // widebandBandwidthNormalisationDb().
    const double binWidthHz =
        m_widebandAdcRateHz
        / static_cast<double>(WidebandFftEngine::kFftSize);
    const double displayLowHz = m_centerHz - m_bandwidthHz / 2.0;
    const double hzPerPixel   = m_bandwidthHz / static_cast<double>(width);

    // The avenger turns its input into dBm as 10*log10(linear * 10^(off/10)),
    // so a wing pixel that should read `db` dBm has to go in as
    // 10^((db - off)/10). Folding dbmOffset out here is what puts the wings
    // and the island on one scale across the boundary.
    const auto toLinear = [dbmOffset](double db) {
        return std::pow(10.0, (db - dbmOffset) / 10.0);
    };
    // Bottom of the current window rather than a fixed constant, so a wing
    // with no data reads as "nothing here" at any ref level / range.
    const double floorLinear = toLinear(m_refLevel - m_dynamicRange);

    const bool haveBins = !bins.isEmpty() && binWidthHz > 0.0;
    // Hoisted: it depends only on the detector and the two rates, none of
    // which move inside the loop.
    const float calDb = widebandTotalCalibrationDb(detector);

    for (int x = 0; x < width; ++x) {
        if (x >= islandFirstPx && x <= islandLastPx) {
            continue;                       // island belongs to the DDC plane
        }
        if (!haveBins) {
            linearPixels[x] = static_cast<float>(floorLinear);
            if (placeholder) { (*placeholder)[x] = true; }
            continue;
        }

        const double pixelLowHz  = displayLowHz + x * hzPerPixel;
        const double pixelHighHz = pixelLowHz + hzPerPixel;

        // -1 undoes the dropped DC bin: dbmBins[i] <-> (i+1) * binWidthHz.
        int firstBin = static_cast<int>(std::floor(pixelLowHz / binWidthHz)) - 1;
        int lastBin  = static_cast<int>(std::ceil(pixelHighHz / binWidthHz)) - 1;
        firstBin = std::max(firstBin, 0);
        lastBin  = std::min(lastBin, static_cast<int>(bins.size()) - 1);

        if (firstBin > lastBin) {
            // Window reaches past the ADC's Nyquist (or below DC): there is
            // no wideband data to show there, so say so rather than smear
            // the nearest bin across it.
            linearPixels[x] = static_cast<float>(floorLinear);
            if (placeholder) { (*placeholder)[x] = true; }
            continue;
        }

        // Peak across the bins under this pixel. Thetis's wideband analyzer
        // is configured for a peak detector too (wbDisplay.cs:4711
        // SetAnalyzer, and its per-pixel loop takes `max`), so a narrow
        // carrier survives decimation instead of averaging away.
        float peakDb = bins[firstBin];
        for (int b = firstBin + 1; b <= lastBin; ++b) {
            peakDb = std::max(peakDb, bins[b]);
        }
        linearPixels[x] = static_cast<float>(
            toLinear(static_cast<double>(peakDb + calDb)));
    }
}

// Phase 3F Sub-Epic F Tasks 7-10: extended-view policy + derived state.
// The operator toggle controls permission; zoom and DDC rate decide whether
// wideband wings are actually needed. State changes notify consumers so they
// can flip SliceModel::widebandExtensionRequested, which triggers the Task 11
// chain (Alex BPF bypass + P2 CmdGeneral byte 23 wideband-enable +
// radio starts streaming wideband packets). The actual paint hook
// for rendering the stored wideband bins as a background fill is
// deferred to a post-bench polish iteration; for now the flag drives
// the data-flow side only.
void SpectrumWidget::setLocalWidebandAvailable(bool available)
{
    m_localWidebandAvailable = available;
    // A known unsupported radio or a remapped ADC must also retire an
    // already extended view, not merely fence the next zoom gesture.
    if (!available && !m_remoteSpectrum && m_sampleRateHz > 0.0
        && m_bandwidthHz > m_sampleRateHz) {
        applyViewWindowForExtendedClamp(m_sampleRateHz);
    }
    recomputeExtendedMode();
}

void SpectrumWidget::setExtendedViewAllowed(bool allowed)
{
    if (m_extendedViewAllowed == allowed) {
        recomputeExtendedMode();
        return;
    }
    m_extendedViewAllowed = allowed;

    // Withdrawing permission has to pull the CURRENT span back inside the
    // DDC, not merely lower the ceiling for the next gesture.
    //
    // maxZoomOutBandwidthHz is consulted by the wheel and the frequency-scale
    // drag and by nothing else, so an operator who zoomed out past the DDC
    // and then switched Extended view off kept the wide span with
    // m_extendedMode cleared. The next frame takes the ordinary path, treats
    // the whole panel as island, and stretches the DDC's bins across a much
    // wider scale with no wings to explain it: the exact stretched-island
    // defect this sub-epic set out to fix, reachable through the toggle that
    // is supposed to be the way out of it. Found by Codex on PR #318.
    if (!allowed && m_sampleRateHz > 0.0 && m_bandwidthHz > m_sampleRateHz) {
        applyViewWindowForExtendedClamp(m_sampleRateHz);
    }

    recomputeExtendedMode();
}

// The clamp above, kept separate so the write goes through one place and
// carries the repaint + history handling every other span change gets.
void SpectrumWidget::applyViewWindowForExtendedClamp(double bandwidthHz)
{
    if (m_remoteSpectrum) {
        setDisplayWindowPreservingHistory(m_centerHz, bandwidthHz);
    } else {
        setFrequencyRange(m_centerHz, bandwidthHz);
    }
    emit bandwidthChangeRequested(bandwidthHz);
}

void SpectrumWidget::applyOperatorZoom(double centreHz, double bandwidthHz, bool requestCentre)
{
    // The Ctrl+wheel branch of wheelEvent(), for a zoom button.
    const double newBw = std::clamp(bandwidthHz, 1000.0, maxZoomOutBandwidthHz());
    applyViewWindow(centreHz, newBw);
    if (requestCentre) { emit centerChanged(m_centerHz); }
    emit bandwidthChangeRequested(newBw);
    updateVfoPositions();
    recomputeExtendedMode();
#ifdef NEREUS_GPU_SPECTRUM
    markOverlayDirty();
#endif
    update();
}

void SpectrumWidget::zoomBy(double factor)
{
    if (!(factor > 0.0) || m_bandwidthHz <= 0.0) { return; }
    // Only an explicit zoom out with B already off changes the receive rate.
    if (factor > 1.0 && m_zoomPreset != ZoomPreset::Band) {
        emit manualZoomOutRequested();
    }
    // Recentre on the VFO, as the Ctrl+wheel zoom does.
    setZoomPreset(ZoomPreset::None);
    applyOperatorZoom(m_vfoHz, m_bandwidthHz * factor);
}

void SpectrumWidget::setZoomPreset(ZoomPreset preset)
{
    if (m_zoomPreset == preset) { return; }
    m_zoomPreset = preset;
    markOverlayDirty();
    update();
    emit zoomPresetChanged();
}

void SpectrumWidget::zoomToSegment()
{
    if (!m_bandPlanMgr) { return; }
    const double vfoMhz = m_vfoHz / 1.0e6;
    for (const BandSegment& seg : m_bandPlanMgr->segments()) {
        if (vfoMhz >= seg.lowMhz && vfoMhz <= seg.highMhz && seg.highMhz > seg.lowMhz) {
            applyOperatorZoom((seg.lowMhz + seg.highMhz) * 0.5e6,
                              (seg.highMhz - seg.lowMhz) * 1.0e6);
            setZoomPreset(ZoomPreset::Segment);
            return;
        }
    }
}

void SpectrumWidget::zoomToBand()
{
    if (m_zoomPreset == ZoomPreset::Band) {
        setZoomPreset(ZoomPreset::None);
        return;
    }
    fitBand(m_vfoHz, true);
}

void SpectrumWidget::restoreBandZoom(double vfoHz)
{
    fitBand(vfoHz, false);
    if (m_zoomPreset == ZoomPreset::Band) {
        // Place the marker after the preset suppresses non-CTUN auto-scroll.
        setVfoFrequency(vfoHz);
    }
}

void SpectrumWidget::fitBand(double vfoHz, bool requestCentre)
{
    if (!m_bandPlanMgr) { return; }
    const auto edges = m_bandPlanMgr->bandViewEdgesHz(vfoHz);
    if (!edges) { return; }
    const auto [low, high] = *edges;
    const auto view = m_bandPlanMgr->bandView(vfoHz, static_cast<int>(m_sampleRateHz));
    applyOperatorZoom(view ? view->centerHz : (low + high) / 2.0,
                      view ? view->spanHz : high - low, requestCentre);
    setZoomPreset(ZoomPreset::Band);
}

void SpectrumWidget::recomputeExtendedMode()
{
    const bool actual = m_remoteSpectrum
        ? m_extendedViewAllowed && m_remoteWidebandAvailable
            && m_remoteWidebandActive
        : m_extendedViewAllowed && m_localWidebandAvailable
            && m_sampleRateHz > 0.0 && m_bandwidthHz > m_sampleRateHz;
    if (m_extendedMode == actual) { return; }
    m_extendedMode = actual;
    // Remote demand belongs to the authenticated subscription. Emitting this
    // signal would route the accepted Core state into the remote RadioModel's
    // local wideband intent through MainWindow.
    if (!m_remoteSpectrum) {
        emit widebandExtensionStateChanged(actual);
    }
    // Island bounds live in the cached overlay, so a context-only active
    // transition must invalidate it even when accepted geometry did not move.
    markOverlayDirty();
    update();
}

// From AetherSDR SpectrumWidget.cpp:951-1000 [@0cd4559]
//   adapter: NereusSDR uses Hz throughout (upstream uses MHz). Both the
//   live waterfall ring buffer and the long-history ring buffer are
//   reprojected so a small pan/zoom preserves the visible content.
void SpectrumWidget::reprojectWaterfall(double oldCenterHz, double oldBandwidthHz,
                                        double newCenterHz, double newBandwidthHz)
{
    if (oldBandwidthHz <= 0.0 || newBandwidthHz <= 0.0) {
        return;
    }

    traceRxHistoryEvent(RxHistoryEvent::RfReproject, -1, 0, {},
                         oldCenterHz, oldBandwidthHz, newCenterHz, newBandwidthHz);
    if (!m_waterfallHistory.isNull() && m_wfHistoryRowCount > 0) {
        // Different RX/TX windows coexist in this ring. Project each row
        // from its captured window; stretching the whole history image
        // would relabel the TX rows and irreversibly crop the RX rows.
        rebuildWaterfallViewport(newCenterHz, newBandwidthHz);
        return;
    }
    const double oldStartHz = oldCenterHz - oldBandwidthHz / 2.0;
    const double oldEndHz   = oldCenterHz + oldBandwidthHz / 2.0;
    const double newStartHz = newCenterHz - newBandwidthHz / 2.0;
    const double newEndHz   = newCenterHz + newBandwidthHz / 2.0;
    const double overlapStartHz = std::max(oldStartHz, newStartHz);
    const double overlapEndHz   = std::min(oldEndHz, newEndHz);

    auto reprojectImage = [&](QImage& image) {
        if (image.isNull()) {
            return;
        }
        const int imageWidth = image.width();
        const int imageHeight = image.height();
        if (imageWidth <= 0 || imageHeight <= 0) {
            return;
        }

        QImage reprojected(imageWidth, imageHeight, QImage::Format_RGB32);
        reprojected.fill(Qt::black);

        if (overlapEndHz > overlapStartHz) {
            const double srcLeft  = (overlapStartHz - oldStartHz) / oldBandwidthHz * imageWidth;
            const double srcRight = (overlapEndHz   - oldStartHz) / oldBandwidthHz * imageWidth;
            const double dstLeft  = (overlapStartHz - newStartHz) / newBandwidthHz * imageWidth;
            const double dstRight = (overlapEndHz   - newStartHz) / newBandwidthHz * imageWidth;

            if (srcRight > srcLeft && dstRight > dstLeft) {
                QPainter painter(&reprojected);
                painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
                painter.drawImage(QRectF(dstLeft, 0.0, dstRight - dstLeft, imageHeight),
                                  image,
                                  QRectF(srcLeft, 0.0, srcRight - srcLeft, imageHeight));
            }
        }
        image = std::move(reprojected);
    };

    reprojectImage(m_waterfall);
    reprojectImage(m_waterfallHistory);

    // Two-sentinel pattern matches rebuildWaterfallViewport (see Task 3
    // review): m_wfTexFullUpload routes the GPU upload through the full
    // path, m_wfLastUploadedRow = -1 forces every scanline to be re-sent.
    // Skipping either leaves the bottom row stale on the next frame.
#ifdef NEREUS_GPU_SPECTRUM
    m_wfLastUploadedRow = -1;
    m_wfTexFullUpload   = true;
#endif
}

// ---- Waterfall threshold composition ----
// Mirrors Thetis display.cs:6575-6594 [v2.10.3.13]: persistent user
// fields (waterfall_low/high_threshold) are seeded into per-render
// locals, then AGC / NF-AGC / Clarity override only the locals.  The
// persistent user fields stay untouched — exactly the bug that
// caused issue #230 before this split landed.
//
// In NereusSDR, "locals" become member fields (m_wfActiveLow/High) so
// external runtime layers (Clarity, between-row signal updates) can
// stick a value that survives until the next row push.  AGC's
// running-envelope state (WaterfallLevelFollower's) is the equivalent of
// Thetis's _RX1waterfallPreviousMinValue field.
void SpectrumWidget::composeWaterfallActiveThresholds(const QVector<float>& wfPixelsDbm)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (wfPixelsDbm.isEmpty()) { return; }

    // 3M-5b: AGC, NF-AGC and Clarity are RX-only. TX uses the static pair
    // from Setup -> Display -> TX; per Thetis display.cs:6506-6595
    // [v2.10.3.13+501e3f51] the TX path has no per-frame tracking at all.
    //
    // Revive merge: 3M-5b expressed this as `!isTx` on each block back when
    // the composition was inline in pushWaterfallRow. Issue #230 moved the
    // composition here, so the gate becomes one early return -- and gains
    // something the inline version did not have. Returning before the AGC
    // follower runs leaves its running envelope holding the last RX values,
    // so unkeying resumes the RX waterfall where it left off. The inline
    // gates skipped the THRESHOLD writes but the follower state lived in
    // the same block, so this is strictly the safer shape.
    //
    // dbmToRgb does not read the active mirror while m_moxOverlay is set,
    // so nothing downstream needs the values this would have written.
    if (m_moxOverlay) { return; }

    // A remote window's AGC and NF-AGC colour against the Core's levels
    // (setCoreWaterfallLevelsAvailable): the stored levels until the first
    // arrive, and the local follower does not run.
    if (coreWaterfallLevelsInUse()) {
        m_wfActiveLowThreshold = m_coreWfLevels ? m_coreWfLevels->first : m_wfLowThreshold;
        m_wfActiveHighThreshold = m_coreWfLevels ? m_coreWfLevels->second : m_wfHighThreshold;
        announceEffectiveWaterfallLevels();
        return;
    }

    // The composition itself (the Thetis display.cs:6575 [v2.10.3.13] seed,
    // the Phase 3G-9c AGC follower and the Task 2.8 NF-AGC) moved to
    // core/spectrum/DisplayFollowers (WaterfallLevelFollower) so the Core
    // composes an app's waterfall levels the same way.
    //
    // Note: "Use spectrum min/max" no longer mutates here.  Thetis
    // wires that flag via setWaterfallGainsIfLinkedToSpectrum
    // (console.cs:9094-9108 [v2.10.3.13]) — the grid-change handler
    // calls the persistent property setter once per grid change, not
    // per render frame.  NereusSDR's port lives in setDbmRange() +
    // setWfUseSpectrumMinMax().  Per-frame mutation here was the
    // issue #230 source.
    WaterfallLevelSettings settings;
    settings.lowDbm = m_wfLowThreshold;
    settings.highDbm = m_wfHighThreshold;
    settings.agc = m_wfAgcEnabled;
    settings.noiseFloorAgc = m_wfNfAgcEnabled;
    settings.noiseFloorAgcOffsetDb = static_cast<float>(m_wfNfAgcOffsetTenthsDb)
        / static_cast<float>(kWfNfAgcOffsetTenthsPerDb);
    // NF-AGC's low level is this pan's own noise floor (Thetis
    // m_fLerpAverageRX1, display.cs:6207 [v2.10.3.15]), once it is settled.
    // The follower measures the uncalibrated pixels (measurementPixels());
    // the row it is compared with here had displayCalOffsetDb() added in
    // pushWaterfallRow, so the floor takes the same offset. This is the
    // receive offset (a keyed pan returned above), and none in a remote
    // window. The Core adds its calibration the same way
    // (core/session/media/DisplayExtras.cpp).
    settings.noiseFloorDbm = m_noiseFloor.lerpAverage() + displayCalOffsetDb();
    settings.noiseFloorSettled = m_noiseFloor.settled();
    settings.noiseFloorSeeded = m_noiseFloor.seeded();
    settings.clarityActive = m_clarityActive;
    m_wfLevels.compose(wfPixelsDbm, settings,
                       m_wfActiveLowThreshold, m_wfActiveHighThreshold,
                       displayNowMs());
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

// ---- Waterfall row push ----
// From Thetis Display.cs:7719 -- new row at top, old content shifts down.
// Ring buffer equivalent: decrement write pointer so newest row is always
// at m_wfWriteRow, and display reads forward from there (wrapping).
//
// Input is the post-pipeline waterfall row (display-pixel dBm, length
// m_wfRenderedPixels.size() == displayWidth) produced by the waterfall
// detector + avenger in updateSpectrumLinear().  AGC + NF-AGC + threshold
// compute iterate display pixels per Thetis Display.cs:6713-6738
// [v2.10.3.13] (waterfall_data[i] indexed by pixel).
void SpectrumWidget::pushWaterfallRow(const QVector<float>& wfPixelsDbm,
                                      bool imdEligible, quint64 acceptedOrdinal)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (m_waterfall.isNull() || wfPixelsDbm.isEmpty()) {
        return;
    }

    // Task 2.8: Stop-on-TX -- skip while this pan is transmitting and the
    // feature is on. From Thetis display.cs:7601-7604 [v2.10.3.15]:
    //   bool stopWaterfallOnTx = (rx == 1 && m_bStopRX1WaterfallOnTX && local_mox) ||
    //                            (rx == 2 && m_bStopRX2WaterfallOnTX && local_mox);
    //   if (!stopWaterfallOnTx) { ... draw the row ... }
    // local_mox is this receiver transmitting: m_moxOverlay, which
    // MoxDisplayController sets on the transmitting pan for a local radio
    // (MoxController::moxStateChanged) and for a Core (txState / transmitting)
    // alike. It used to read the peak hold's transmit flag, which nothing set.
    if (m_wfStopOnTx && (m_moxOverlay || m_txActiveForTest)) {
        return;
    }

    // Display pill plan Task 12: Clarity's drawn floor takes one step
    // toward its target on every row that is drawn, before the row is
    // coloured with it (slewClarityFloor has the Thetis cite).
    slewClarityFloor();

    // Thetis display.cs:6588-6605 [v2.10.3.15] adds RX1Offset to each
    // receive waterfall sample before noise-floor and colour processing.
    //MW0LGE [2.9.0.7]
    // Remote rows already carry Core calibration; txWaterfallRow() already
    // added the keyed offset. Only the local receive row needs it here.
    QVector<float> calibratedPixelsDbm = wfPixelsDbm;
    // Screen-thread plan Task 15: the offset this row took, so the median
    // the reduction thread took of the uncalibrated row is moved with it.
    float addedOffsetDb = 0.0f;
    if (!m_remoteSpectrum && !m_moxOverlay) {
        const float offset = displayCalOffsetDb();
        if (offset != 0.0f) {
            for (float& dbm : calibratedPixelsDbm) {
                dbm += offset;
            }
            addedOffsetDb = offset;
        }
    }
    // The ticker's row is the reduced frame's waterfall row, and adding one
    // offset to every bin keeps their order, so its middle values move by
    // the offset as the bins did (WaterfallImpulseBlanker's median).
    std::optional<std::optional<float>> rowMedianDb;
    if (m_wfWritingTickerRow && m_pendingWfRowMiddle.valid
        && wfPixelsDbm.constData() == m_pendingWfPixelsDbm.constData()) {
        const NereusSDR::WaterfallRowMiddle& middle = m_pendingWfRowMiddle;
        if (middle.finiteCount <= 0) {
            rowMedianDb = std::optional<float>{};
        } else {
            float lower = middle.lower;
            float upper = middle.upper;
            if (addedOffsetDb != 0.0f) {
                lower += addedOffsetDb;
                upper += addedOffsetDb;
            }
            rowMedianDb = (middle.finiteCount % 2 == 1)
                ? upper : 0.5f * (lower + upper);
        }
    }

    // 3DSS: feed the stacked-trace ring from the same call, downstream of the
    // stop-on-TX gate above, so the perspective stack and the flat waterfall
    // beneath it advance and freeze in lockstep. Teeing at the WaterfallTicker
    // callback instead would sit upstream of that gate and let the 3D surface
    // keep scrolling through an over. Task 24: the tee is now
    // accumulateDssRow(), which folds rows per effectiveDssRowDivider()
    // before handing a peak-held row to pushDssRow() -- see that method.
    if (m_spectrumRenderMode == SpectrumRenderMode::Mode3D) {
        accumulateDssRow(calibratedPixelsDbm);
    }

    // Display pill plan Task 4: NB Blank. After calibration, so a burst is
    // judged on what is drawn, and before the levels are composed, so a
    // replaced burst does not pull waterfall AGC. After the 3D tee above:
    // the stacked trace is not blanked. A transmit row
    // (pushTxWaterfallRow) passes through untouched, because the blanker
    // stands still while this pan is keyed.
    blankWaterfallRow(calibratedPixelsDbm, rowMedianDb);

    // 2026-05-25 KG4VCF bench fix: cadence is now driven by
    // m_wfPushTimer (set up in the ctor) at strictly m_wfUpdatePeriodMs
    // intervals, decoupled from FFT arrival.  The legacy inline rate-
    // limit ("drop if too soon since last push") is removed because it
    // could clip an occasional timer tick due to QTimer / wall-clock
    // drift, leaving a visible gap in the waterfall scroll.  m_wfLastPushMs
    // is still updated for any observability (paint debug, telemetry).
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    m_wfLastPushMs = now;
    // Screen-thread plan (D9): a ticker row is counted for the catch-up; a
    // row from anywhere else (transmit, a remote pan) clears it.
    if (m_wfWritingTickerRow) {
        m_wfCatchUp.rowWritten(now);
    } else {
        m_wfCatchUp.reset();
    }

    // Issue #230 fix: threshold composition moved out — writes go to
    // the render-active mirror (m_wfActiveLow/High), never the
    // persisted user fields. Thetis-faithful per Thetis
    // display.cs:6575-6594 [v2.10.3.13].
    composeWaterfallActiveThresholds(calibratedPixelsDbm);
    if (!effectiveGuard) { return; }

    // Resolve the row's levels, palette stops and custom LUT once; the pixel
    // loop below only does the per-pixel colour math.
    const WfRowColorMap rowColorMap = wfRowColorMap();
    const int n = calibratedPixelsDbm.size();
    int h = m_waterfall.height();
    // Decrement write pointer so newest row is always at m_wfWriteRow.
    m_wfWriteRow = (m_wfWriteRow - 1 + h) % h;

    int w = m_waterfall.width();
    QRgb* scanline = reinterpret_cast<QRgb*>(m_waterfall.scanLine(m_wfWriteRow));
    // Map source-pixel range to scanline pixels.  When pipeline displayWidth
    // matches m_waterfall.width() (typical case: both = panel width minus
    // strip), this is a 1:1 copy; if widths diverge (e.g. resize race),
    // proportional sampling preserves visual continuity.
    const float pxScale = static_cast<float>(n) / static_cast<float>(w);
    for (int x = 0; x < w; ++x) {
        int srcPx = static_cast<int>(static_cast<float>(x) * pxScale);
        srcPx = qBound(0, srcPx, n - 1);
        scanline[x] = dbmToRgbWithMap(calibratedPixelsDbm[srcPx], rowColorMap);
    }

#ifdef NEREUS_GPU_SPECTRUM
    // Rows written since the last GPU frame took the texture's rows, up to
    // a whole ring; renderGpuFrame() sends the whole ring at that point.
    if (m_wfRowsSinceUpload < h) {
        ++m_wfRowsSinceUpload;
    }
#endif

    traceWaterfallState(calibratedPixelsDbm, scanline, w, now);

    // ── Sub-epic E: mirror the just-written row into the history ring ───
    // From AetherSDR SpectrumWidget.cpp:2808-2812 [@0cd4559]
    //   adapter: NereusSDR has a single FFT-derived path (no native tile
    //   path), so we always use QDateTime::currentMSecsSinceEpoch().
    {
        const qint64 nowMs = wfNowMs();
        appendHistoryRow(scanline, nowMs, imdEligible, acceptedOrdinal);
        if (!m_wfLive) {
            // Paused: don't show the new row — auto-bump in appendHistoryRow
            // already shifted offset, just rebuild the viewport.
            rebuildWaterfallViewport();
            markOverlayDirty();
            // Rewind (Task 24): the spectrum moves with the sound.
            askDsrPastSpectrum();
        }
    }
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

// NereusSDR-original observability only. The recorded pixels have already
// been calibrated, composed and colored by the existing row-writing path.
void SpectrumWidget::traceWaterfallState(const QVector<float>& calibratedPixelsDbm,
                                        const QRgb* scanline, int width,
                                        qint64 rowTimeMs)
{
    static const bool enabled = qEnvironmentVariableIntValue("NEREUS_TRACE_WF_STATE") == 1;
    if (!enabled) { return; }

    constexpr qint64 kLogIntervalMs = 500;
    const bool due = !m_wfDiagnosticLogClock.isValid()
        || m_wfDiagnosticLogClock.elapsed() >= kLogIntervalMs;
    const SpectrumEndpointContext& represented = m_pendingRemoteCapture.context();
    const QString activePanId = m_wfDiagnosticStack
        ? m_wfDiagnosticStack->activePanId() : QString();
    // Observe dbmToRgb's effective pair without changing its palette inputs.
    // The same function dbmToRgb colours with, so the two cannot drift.
    const std::pair<float, float> effectiveLevels = effectiveWaterfallLevels();
    const float effectiveLow = effectiveLevels.first;
    const float effectiveHigh = effectiveLevels.second;

    int blackPixels = 0;
    for (int x = 0; x < width; ++x) {
        if (qRed(scanline[x]) == 0 && qGreen(scanline[x]) == 0
            && qBlue(scanline[x]) == 0) { ++blackPixels; }
    }
    const auto numeric = [](double value) { return QString::number(value, 'g', 17); };
    QString state;
    {
        QDebug out(&state);
        out.nospace().noquote()
            << " panId=" << m_wfDiagnosticPanId << " panIndex=" << m_panIndex
            << " activePanId=" << activePanId << " activePanKnown=" << !m_wfDiagnosticStack.isNull()
            << " sliceId=" << m_pendingWfRowDiagnostics.sliceId
            << " rowContextKnown=" << (represented.codec.endpointId != 0)
            << " streamIndex=" << represented.source.streamIndex
            << " sourceTier=" << static_cast<int>(represented.source.tier)
            << " bindingStreamEpoch=" << m_pendingWfRowDiagnostics.bindingStreamEpoch
            << " sourceGeneration=" << represented.sourceGeneration
            << " endpoint=" << represented.codec.endpointId
            << " contextGeneration=" << represented.codec.contextGeneration
            << " codecMin=" << represented.codec.minDbm << " codecMax=" << represented.codec.maxDbm
            << " currentEndpoint=" << m_remoteCodec.endpointId
            << " currentContextGeneration=" << m_remoteCodec.contextGeneration
            << " capturedCentre=" << numeric(represented.exactCentreHz)
            << " capturedSpan=" << numeric(represented.exactSpanHz)
            << " viewCentre=" << numeric(m_centerHz) << " viewSpan=" << numeric(m_bandwidthHz)
            << " coreAvailable=" << m_coreWfLevelsAvailable
            << " coreInUse=" << coreWaterfallLevelsInUse()
            << " cachePresent=" << m_coreWfLevels.has_value()
            << " cacheLow=" << (m_coreWfLevels ? m_coreWfLevels->first : qQNaN())
            << " cacheHigh=" << (m_coreWfLevels ? m_coreWfLevels->second : qQNaN())
            << " activeLow=" << m_wfActiveLowThreshold << " activeHigh=" << m_wfActiveHighThreshold
            << " effectiveLow=" << effectiveLow << " effectiveHigh=" << effectiveHigh
            << " clarity=" << m_clarityActive << " agc=" << m_wfAgcEnabled
            << " nfAgc=" << m_wfNfAgcEnabled << " nfOffset=" << waterfallAGCOffsetDb()
            << " black=" << m_wfBlackLevel << " gain=" << m_wfColorGain
            << " mox=" << m_moxOverlay << " remote=" << m_remoteSpectrum
            << " allBlack=" << (width > 0 && blackPixels == width);
    }
    const bool changed = state != m_wfDiagnosticLastState;
    m_wfDiagnosticLastState = state;
    // Preserve the first row after a state change, even inside the throttle
    // window. Emit that exact tuple on the next allowed row, rather than
    // substituting a later row; additional changes are counted, not flooded.
    if (changed && !m_wfDiagnosticFirstChangedRow.isEmpty()) {
        ++m_wfDiagnosticCollapsedChanges;
    }
    if ((changed && m_wfDiagnosticFirstChangedRow.isEmpty())
        || (due && m_wfDiagnosticFirstChangedRow.isEmpty())) {
        QVector<float> finitePixels;
        finitePixels.reserve(calibratedPixelsDbm.size());
        for (float value : calibratedPixelsDbm) {
            if (std::isfinite(value)) { finitePixels.append(value); }
        }
        std::sort(finitePixels.begin(), finitePixels.end());
        QString tuple;
        {
            QDebug out(&tuple);
            out.nospace().noquote()
                << "WF_STATE rowTimeMs=" << rowTimeMs << " stateChanged=" << changed << state
                << " rowSeqKnown=" << m_pendingWfRowDiagnostics.encoderSequence.has_value()
                << " rowSeq=" << (m_pendingWfRowDiagnostics.encoderSequence
                    ? qint64(*m_pendingWfRowDiagnostics.encoderSequence) : -1)
                // Blends/repeats have no contributing sequence range in the
                // existing presenter. Kind records provenance; -1 seq is unknown.
                << " presentationKind=" << m_pendingWfRowDiagnostics.presentationKind
                << " extrasSeqKnown=" << m_wfExtrasDiagnostics.has_value()
                << " extrasEndpoint=" << (m_wfExtrasDiagnostics ? qint64(m_wfExtrasDiagnostics->endpointId) : -1)
                << " extrasContext=" << (m_wfExtrasDiagnostics ? qint64(m_wfExtrasDiagnostics->contextGeneration) : -1)
                << " extrasSeq=" << (m_wfExtrasDiagnostics ? qint64(m_wfExtrasDiagnostics->encoderSequence) : -1)
                << " calibratedP10=" << (finitePixels.isEmpty() ? qQNaN() : finitePixels[finitePixels.size() / 10])
                << " calibratedMax=" << (finitePixels.isEmpty() ? qQNaN() : finitePixels.constLast())
                << " finiteSamples=" << finitePixels.size() << " samples=" << calibratedPixelsDbm.size()
                << " blackPixels=" << blackPixels << " rowWidth=" << width;
        }
        m_wfDiagnosticFirstChangedRow = tuple;
    }
    if (due && !m_wfDiagnosticFirstChangedRow.isEmpty()) {
        qCInfo(lcSpectrum).noquote().nospace() << m_wfDiagnosticFirstChangedRow
            << " collapsedStateChanges=" << m_wfDiagnosticCollapsedChanges;
        m_wfDiagnosticFirstChangedRow.clear();
        m_wfDiagnosticCollapsedChanges = 0;
        m_wfDiagnosticLogClock.start();
    }
}

// ---- 3DSS floor anchoring, wide channel feed ----

// The 3DSS surface baseline. Anchored to the measured noise floor so the
// stack keeps a constant apparent height as band conditions move, offset
// downward by the 3D Floor control to expose more or less noise texture.
float SpectrumWidget::dssFloorDbm() const
{
    // m_nfLerpAverage is this widget's smoothed measured noise floor, the
    // same quantity NoiseFloorTracker::noiseFloor() exposes (both are the
    // Thetis display.cs:4628 lerp average). m_nfFftBinAverage is the
    // per-frame value and would make the surface jitter every frame.
    // NereusSDR: before a frame with data has given the follower an
    // estimate (it reads -200 dBm), the bottom of the dBm range stands in.
    const float floorDbm = m_noiseFloor.seeded() ? m_noiseFloor.lerpAverage()
                                                 : m_refLevel - m_dynamicRange;
    return floorDbm - static_cast<float>(m_dssFloorDepth);
}

float SpectrumWidget::dssSpanDb() const
{
    // The dBm display span. This widget stores the range as a top
    // (m_refLevel) plus a depth (m_dynamicRange), not as a floor/ceiling
    // pair, so the span is m_dynamicRange directly.
    return std::max(1.0f, m_dynamicRange);
}

// Task 11 fast-follow. Upstream inlines std::round(span*2.0f)/2.0f
// independently at each of drawDbmScale3D's, buildDssImage's, and
// writeDssMeshUbo's own call sites (three separate occurrences of the
// identical formula, not a shared function -- see drawDbmScale3D's own
// ported doc comment, "buildDssImage / renderGpuFrame use
// std::round(span*2)/2"). NereusSDR names it once, here, and routes all
// three consumers through it: a code review caught writeDssMeshUbo's
// rangeDb field still writing the RAW dssSpanDb() while the scale and the
// CPU fallback both rounded, so whenever the configured dBm range was not
// already an exact 0.5 dB multiple the GPU mesh's front-ridge height
// mapping (dss_mesh.vert's rangeDb) disagreed with the drawn scale by up
// to 0.25 dB -- several pixels on a tall strip at a narrow range. A single
// named accessor makes that class of drift structurally impossible to
// reintroduce at any one call site without an intentional edit.
float SpectrumWidget::dssRoundedSpanDb() const
{
    return std::round(dssSpanDb() * 2.0f) / 2.0f;
}

// From AetherSDR SpectrumWidget.cpp:14195 [@1872028c] (the writeDssMeshUbo-
// equivalent inline `std::min(rangeDb, DssRenderer::kColorSpanDb)`) and
// SpectrumWidget.cpp:11889-11890 [@1872028c] (buildDssImage()'s own local
// `colorRangeDb`, same expression against the CPU fallback's `rangeDb`).
// Review-round fix: the first pass of this task wrote kDssColorSpanDb
// (formerly kColorSpanDb) unconditionally, uncapped by the actual dBm
// span. At a narrow dBm range (e.g. 20 dB) that stretches the colormap's
// 45 dB aperture across only 20 dB of real signal, washing the surface out
// relative to upstream. The span can only ever narrow the aperture, never
// widen it past kDssColorSpanDb, hence min() rather than the span alone.
float SpectrumWidget::dssColorRangeDb() const
{
    return std::min(dssSpanDb(), kDssColorSpanDb);
}

// Build the wide channel from the off-screen DDC bins of the SAME FFT frame.
//
// The window is sized for the WIDEST angle the slider allows rather than the
// current one, so retained rows stay valid across a runtime angle change and
// moving the slider never forces a re-ingest (design doc section 4.2).
// Returns an empty vector when the view already covers the whole DDC, which
// is the correct "no span available" answer.
QVector<float> SpectrumWidget::buildDssWideRow(
    const QVector<float>& fullBins,
    double& wideCenterMhzOut,
    double& wideBandwidthMhzOut) const
{
    // The core helper is the shared local/remote crop contract. This widget
    // retains ownership of the GUI's maximum-shape choice; core receives that
    // explicit factor and remains QRhi-free.
    const DssWideRow wide = cropDssWideRow(fullBins, {
        m_centerHz,
        m_bandwidthHz,
        m_ddcCenterHz,
        m_sampleRateHz,
        dssMaxRowSpanFactor(dssShapeForAngle(0)),
    });
    wideCenterMhzOut = wide.centreHz / 1.0e6;
    wideBandwidthMhzOut = wide.spanHz / 1.0e6;
    return wide.binsDbm;
}

// From AetherSDR SpectrumWidget.cpp:12743-12784 [@1872028c], minus the
// AETHER_DSS_ROW_SPAN environment-variable override and the "age 0 is not
// authoritative" Flex/Kiwi multi-source caveats: our producer's only row
// source is pushDssRow(), which always attaches a wide slice whenever
// buildDssWideRow() finds one available, so there is no separate producer
// that could append without one while zoomed in.
float SpectrumWidget::dssRowSpanTarget(double targetBandwidthMhz) const
{
    return dssRowSpanFactorFor(
        m_dss.newestWideBandwidthMhz(targetBandwidthMhz),
        targetBandwidthMhz,
        m_dssRowSpan,
        dssShape());
}

// ---- 3DSS slice shadow decals ----

// The shader's shadowBands/shadowStyles arrays are fixed-size (dss_mesh.vert
// / dss_mesh.frag both declare [8]); the builder below truncates to this
// many rather than ever overrunning writeDssMeshUbo()'s UBO write.
// From AetherSDR SpectrumWidget.cpp:14219-14225 [@1872028c]
// (kShadowBandsOffset/kShadowStylesOffset sized off
// SpectrumWidget::kDssMeshShadowSlices [SpectrumWidget.h:2018],
// upstream's own name for this same fixed budget).
static constexpr int kDssShadowSlices = 8;

// Maps every visible slice's passband onto the [0,1] viewport-unit space
// hzToX() uses, for dss_mesh.frag's applySliceShadow() to darken directly
// onto the 3D surface.
//
// From AetherSDR SpectrumWidget.cpp:14216-14366 [@1872028c] (appendShadow /
// writeShadowSlot), simplified to what SliceMarkerGeometry actually carries:
// NereusSDR has no per-slice mode / RTTY mark-space / isActive / markerWidth
// fields at this call site, so unlike upstream this never emits a RTTY
// mark+space cue pair, never emits a band-less cue-only descriptor, and
// never dims an "inactive" slice's alpha independently of an "active" one --
// drawSliceMarker() (the flat 2D marker this decal echoes onto the surface)
// doesn't discriminate active/inactive or per-mode cues either, so none of
// this narrows anything that already existed. Every visible slice therefore
// contributes exactly one band+cue descriptor, using upstream's own
// isActive=true magnitudes (:14263, :14269) since every slice reaching this
// list is, in NereusSDR's simpler model, equally "on screen and current."
QVector<SpectrumWidget::DssShadowBand> SpectrumWidget::buildDssShadowBands() const
{
    QVector<DssShadowBand> out;
    if (!m_threeDSliceDepth || m_bandwidthHz <= 0.0) {
        return out;
    }

    const double lowHz = m_centerHz - m_bandwidthHz / 2.0;
    const auto unitForHz = [&](double hz) {
        return static_cast<float>((hz - lowHz) / m_bandwidthHz);
    };

    // Match drawSliceMarker()'s per-slice VFO cue. The AetherSDR
    // SliceColors.h:15-20 mapping starts with cyan for slice 0 (A).
    for (const SliceMarkerGeometry& g : sliceMarkerGeometry()) {
        if (out.size() >= kDssShadowSlices) {
            break;
        }
        float low  = unitForHz(g.originHz + g.filterLowHz);
        float high = unitForHz(g.originHz + g.filterHighHz);
        if (low > high) {
            std::swap(low, high);
        }
        if (high < 0.0f || low > 1.0f) {
            continue;   // passband never touches the visible viewport
        }
        DssShadowBand band;
        band.lowUnit    = low;
        band.highUnit   = high;
        band.centreUnit = unitForHz(g.centreHz);
        // From AetherSDR SpectrumWidget.cpp:14263 [@1872028c]
        // (writeShadowSlot's `active ? 0.42f : 0.17f` band alpha).
        band.alpha       = 0.42f;
        band.cue         = VfoWidget::sliceColor(
            g.flag ? g.flag->sliceIndex() : m_frontSliceIndex);
        // From AetherSDR SpectrumWidget.cpp:14269 [@1872028c]
        // (writeShadowSlot's `active ? 0.36f : 0.11f` cue alpha).
        band.centreAlpha = 0.36f;
        out.append(band);
    }
    return out;
}

// ---- 3DSS row tee ----
// Resamples the same post-pipeline row pushWaterfallRow() just wrote to the
// flat waterfall into the stacked-trace ring, and fills the wide (off-
// screen) channel from the cached full-DDC dBm snapshot (m_lastFullBinsDbm,
// set in updateSpectrumLinear()) via pushRowWithWide. Transmit rows are
// exact-only because updateSpectrumFromTxPixels() has no full-DDC TX frame;
// using the cache while keyed would mix fresh TX pixels with stale RX
// shoulders. Receive rows also fall back to exact-only whenever
// buildDssWideRow() has nothing to offer (not zoomed in, or no FFT frame
// cached yet).
// set in updateSpectrumLinear()) via pushRowWithWide. Falls back to the
// exact-only pushRow() whenever buildDssWideRow() has nothing to offer
// (not zoomed in, or no FFT frame cached yet).
// 3D Speed (Task 24, NereusSDR-original -- design doc section 4.5).
// Folds wfPixelsDbm (and the wide-channel source m_lastFullBinsDbm) into
// the in-progress fold by per-column maximum (peak-hold), so a burst that
// lasts a single waterfall tick still reaches the ring even when several
// ticks are folded into one 3D row -- an average was rejected for exactly
// this reason (it would shrink such a burst by a factor of N and could
// vanish from the 3D surface while still visible in the waterfall).
//
// A size or frequency-frame change on either channel discards whatever was
// accumulated and starts a fresh fold at count 1, rather than combining
// bin indices that now represent different frequencies.
// Integration: the full-DDC snapshot is cropped and calibrated per tick,
// then the actual exact and wide planes are folded. Remote wide planes
// retain their accepted capture metadata through the native presentation queue.
void SpectrumWidget::accumulateDssRow(const QVector<float>& wfPixelsDbm)
{
    // Fold the planes that this tick actually supplied, after calibration.
    // A remote wide plane already carries Core calibration and its capture axes.
    QVector<float> wide;
    double wideCenterMhz = 0.0;
    double wideBandwidthMhz = 0.0;
    const RemoteSpectrumCapture capture = m_remoteSpectrum
        ? m_pendingRemoteCapture : RemoteSpectrumCapture{};
    if (!m_moxOverlay) {
        if (m_remoteSpectrum) {
            wide = m_pendingRemoteWide;
            wideCenterMhz = capture.context().wideCentreHz / 1.0e6;
            wideBandwidthMhz = capture.context().wideSpanHz / 1.0e6;
        } else {
            wide = buildDssWideRow(m_lastFullBinsDbm, wideCenterMhz, wideBandwidthMhz);
            const float offset = displayCalOffsetDb();
            for (float& dbm : wide) { dbm += offset; }
        }
    }
    const bool incompatible = wfPixelsDbm.size() != m_dssFoldRow.size()
        || wide.size() != m_dssFoldFullBins.size()
        || m_centerHz != m_dssFoldCenterHz
        || m_bandwidthHz != m_dssFoldBandwidthHz
        || m_ddcCenterHz != m_dssFoldDdcCenterHz
        || m_sampleRateHz != m_dssFoldSampleRateHz
        || wideCenterMhz != m_dssFoldWideCenterMhz
        || wideBandwidthMhz != m_dssFoldWideBandwidthMhz
        || m_remoteSpectrum != m_dssFoldRemote || m_moxOverlay != m_dssFoldTx
        || (m_remoteSpectrum ? !(capture == m_dssFoldCapture)
                             : m_localSpectrumSource != m_dssFoldLocalSource);
    if (incompatible) {
        // Keep painted history, but do not smooth a new source against it.
        m_dss.resetInputSmoothing();
    }
    if (m_dssFoldCount == 0 || incompatible) {
        m_dssFoldRow = wfPixelsDbm;
        m_dssFoldFullBins = wide;
        m_dssFoldCount = 1;
        m_dssFoldCenterHz = m_centerHz;
        m_dssFoldBandwidthHz = m_bandwidthHz;
        m_dssFoldDdcCenterHz = m_ddcCenterHz;
        m_dssFoldSampleRateHz = m_sampleRateHz;
        m_dssFoldWideCenterMhz = wideCenterMhz;
        m_dssFoldWideBandwidthMhz = wideBandwidthMhz;
        m_dssFoldCapture = capture;
        m_dssFoldRemote = m_remoteSpectrum;
        m_dssFoldTx = m_moxOverlay;
        m_dssFoldLocalSource = m_localSpectrumSource;
    } else {
        for (int i = 0; i < m_dssFoldRow.size(); ++i) {
            m_dssFoldRow[i] = std::max(m_dssFoldRow[i], wfPixelsDbm[i]);
        }
        for (int i = 0; i < wide.size(); ++i) {
            m_dssFoldFullBins[i] = std::max(m_dssFoldFullBins[i], wide[i]);
        }
        ++m_dssFoldCount;
    }

    // A divider lowered mid-fold (down to at or below the current count)
    // pushes right here, on this very tick, rather than waiting out
    // whatever the count target was when the fold started.
    if (m_dssFoldCount >= effectiveDssRowDivider()) {
        pushDssRow(m_dssFoldRow);
        m_dssFoldCount = 0;
    }
}

void SpectrumWidget::pushDssRow(const QVector<float>& wfPixelsDbm)
{
    const double centerMhz    = m_centerHz    / 1.0e6;
    const double bandwidthMhz = m_bandwidthHz / 1.0e6;
    const double wideCenterMhz = m_dssFoldWideCenterMhz;
    const double wideBandwidthMhz = m_dssFoldWideBandwidthMhz;
    // This is the actual calibrated peak-held plane. Never crop or calibrate it again.
    const QVector<float>& wide = m_dssFoldFullBins;
    if (wide.isEmpty()) {
        m_dss.pushRow(wfPixelsDbm, centerMhz, bandwidthMhz);
    } else {
        m_dss.pushRowWithWide(wfPixelsDbm, centerMhz, bandwidthMhz,
                              wide, wideCenterMhz, wideBandwidthMhz);
    }
    ++m_dssRowsPushed;
    m_dssScrollProgressRows = 0.0f;
}

// ---- dBm to waterfall color ----
// Porting from Thetis display.cs:6826-6954 — waterfall color mapping.
// Thetis uses low_threshold and high_threshold (dBm) directly:
//   if (data <= low_threshold) → low_color (black)
//   if (data >= high_threshold) → max color
//   else: overall_percent = (data - low) / (high - low)  → 0.0 to 1.0
// Color gain adjusts high_threshold, black level adjusts low_threshold.
//
// The low and high dBm the waterfall palette spans for this pan right now.
// dbmToRgb() colours with this pair and traceWaterfallState() reports it.
std::pair<float, float> SpectrumWidget::effectiveWaterfallLevels() const
{
    float effectiveLow;
    float effectiveHigh;
    if (m_moxOverlay) {
        // TX: static thresholds from m_txWfLowLevel / m_txWfHighLevel.
        // From Thetis display.cs:6536-6539 [v2.10.3.13+501e3f51]:
        //   low_threshold  = (float)TXWFAmpMin;
        //   high_threshold = (float)TXWFAmpMax;
        //
        // Deliberately NOT the active mirror. The mirror carries AGC /
        // NF-AGC / Clarity output, all of which are RX noise-floor
        // trackers; Thetis's TX path is static thresholds with no
        // per-frame tracking at all. Reading the mirror here would let an
        // RX-derived level set the TX palette.
        effectiveLow  = static_cast<float>(m_txWfLowLevel);
        effectiveHigh = static_cast<float>(m_txWfHighLevel);
    } else if (m_clarityActive && std::isfinite(m_clarityFloorDbm)) {
        // RX, Clarity driving the levels: Black Level and Color Gain place
        // the colour range against the noise floor N Clarity measured.
        //   Black Level 0-100: 50 = black at N, 0.5 dB a step, UP = BLACKER
        //     (more of the noise goes black).
        //   Color Gain 0-100: the span above the black point, 80 dB at 0
        //     down to 10 dB at 100 (up = more contrast).
        //
        // NereusSDR, based on AetherSDR (design section 4.4, a source-first
        // exception per section 4.5: Thetis has neither control).
        // From AetherSDR src/gui/SpectrumWidget.cpp:11588-11593 [@1e0718ad]
        //   // Black level shifts the floor: higher black_level = more of the noise is black.
        //   const float floorShift = (125 - m_wfBlackLevel) * 0.4f;  // inverted: 0=max shift, 125=no shift
        //   const float visRange = 80.0f - m_wfColorGain * 0.7f;  // 80 dB down to 10 dB
        // AetherSDR's comment and its formula disagree: the formula is
        // inverted, so higher shows MORE noise. NereusSDR copied the formula
        // and the mismatch. Ours differs on purpose: up is blacker, as the
        // comment and the tooltips say, and the values stored under the old
        // formula are converted once so the picture does not jump
        // (AppSettings::convertWaterfallLevelsForClarityModel).
        effectiveLow  = ClarityLevels::blackPointDbm(m_clarityFloorDbm, m_wfBlackLevel);
        effectiveHigh = effectiveLow + ClarityLevels::colorSpanDb(m_wfColorGain);
    } else {
        // The approved non-Clarity trim contract supersedes the old
        // no-effect behavior described below; pending Clarity keeps its
        // untrimmed pair until a measured floor is available.
        // RX, Clarity not driving the levels: Low and High (or AGC / NF-AGC)
        // set them as Thetis does, and Black Level and Color Gain do nothing.
        // From Thetis display.cs:2522-2536 defaults: high=-80, low=-130.
        // Issue #230 fix: read the render-active mirror, not the
        // persistent user fields — AGC / NF-AGC / Clarity drive the
        // active mirror via composeWaterfallActiveThresholds() and
        // setClarityWaterfallThresholds().  Persistent values stay clean.
        //
        // Revive merge: 3M-5b wrote this branch against m_wfLow/HighThreshold,
        // which #230 later split into persisted-vs-active. The RX branch
        // follows #230 onto the mirror; the TX branch above stays on its own
        // static pair, so the two fixes compose rather than collide.
        //
        // Also the pair while Clarity is active but has not passed a noise
        // floor yet (setClarityFloorDbm): Clarity's own thresholds, as is.
        effectiveLow  = m_wfActiveLowThreshold;
        effectiveHigh = m_wfActiveHighThreshold;
        if (!m_clarityEnabled && !m_clarityActive) {
            // Approved live levels(): non-Clarity trims are centered on
            // the existing 57/60 defaults, and affect the effective pair.
            const float lowTrim = static_cast<float>(m_wfBlackLevel - ClarityLevels::kBlackLevelDefault)
                * ClarityLevels::kBlackLevelDbPerStep;
            const float highTrim = static_cast<float>(m_wfColorGain - ClarityLevels::kColorGainDefault)
                * kWaterfallHighTrimDbPerGainStep;
            if (m_wfUseSpectrumMinMax) {
                effectiveLow = m_refLevel - m_dynamicRange;
                effectiveHigh = m_refLevel;
            } else if (!m_wfAgcEnabled) {
                effectiveLow = m_wfLowThreshold;
                effectiveHigh = m_wfHighThreshold;
            }
            effectiveLow += lowTrim;
            if (m_wfAgcEnabled && !m_wfUseSpectrumMinMax) {
                // Math.round in the accepted HTML rounds a negative half
                // toward +infinity, unlike std::round's away-from-zero.
                effectiveHigh = std::max(m_wfHighThreshold,
                    std::floor(effectiveLow + 0.5f) + kEffectiveWaterfallGapDb);
            }
            effectiveHigh -= highTrim;
        }
    }
    if (!m_moxOverlay) {
        effectiveHigh = std::max(effectiveHigh, effectiveLow + kEffectiveWaterfallGapDb);
    } else if (effectiveHigh <= effectiveLow) {
        effectiveHigh = effectiveLow + 1.0f;
    }
    return {effectiveLow, effectiveHigh};
}

void SpectrumWidget::setClarityFloorDbm(float noiseFloorDbm)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (!std::isfinite(noiseFloorDbm)) { return; }
    // The immediate form: the glide (setClarityFloorTargetDbm) ends here too.
    m_clarityFloorTargetDbm = noiseFloorDbm;
    if (std::isfinite(m_clarityFloorDbm)
        && qFuzzyCompare(m_clarityFloorDbm, noiseFloorDbm)) {
        return;
    }
    m_clarityFloorDbm = noiseFloorDbm;
    update();
    // No scheduleSettingsSave() and no announcement: the noise floor is
    // runtime state, not a setting.
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

void SpectrumWidget::setClarityFloorTargetDbm(float noiseFloorDbm)
{
    if (!std::isfinite(noiseFloorDbm)) { return; }
    if (!std::isfinite(m_clarityFloorDbm)) {
        // Nothing drawn to glide from: the first floor is taken at once.
        setClarityFloorDbm(noiseFloorDbm);
        return;
    }
    // pushWaterfallRow() moves the drawn floor toward it, row by row.
    m_clarityFloorTargetDbm = noiseFloorDbm;
}

void SpectrumWidget::slewClarityFloor()
{
    if (!std::isfinite(m_clarityFloorDbm) || !std::isfinite(m_clarityFloorTargetDbm)
        || m_clarityFloorDbm == m_clarityFloorTargetDbm) {
        return;
    }
    // NereusSDR, based on Thetis: Thetis moves its waterfall AGC run level
    // toward the row's target by this blend on every row; NereusSDR moves
    // Clarity's noise floor the same way, so a new Clarity level reaches the
    // colours as a glide and not as a step.
    // From Thetis display.cs:7662-7666 [v2.10.3.15]:
    //   _RX1waterfallPreviousMinValue = (_RX1waterfallPreviousMinValue * 0.6f) + (noiseFloorCompensationTarget * 0.4f);
    //   ...
    //   _RX1waterfallPreviousMinValue = (_RX1waterfallPreviousMinValue * 0.6f) + (waterfall_minimum * 0.4f);
    // The 0.6 and 0.4 are the constants WaterfallLevelFollower names for
    // the same Thetis lines (core/spectrum/DisplayFollowers.h).
    m_clarityFloorDbm = (m_clarityFloorDbm * WaterfallLevelFollower::kNoiseFloorAgcKeepWeight)
                      + (m_clarityFloorTargetDbm * WaterfallLevelFollower::kNoiseFloorAgcTargetWeight);
}

SpectrumWidget::WfRowColorMap SpectrumWidget::wfRowColorMap() const
{
    // The per-pixel colour path used to call effectiveWaterfallLevels() and
    // wfSchemeStops() for every display pixel. A waterfall row is hundreds to
    // thousands of pixels at the row rate, so resolve them once here and let
    // dbmToRgbWithMap() do only the pixel math. Output is unchanged.
    WfRowColorMap map;
    map.isTx = m_moxOverlay;
    map.scheme = map.isTx ? m_txWfPalette : m_wfColorScheme;

    // The low and high the palette spans: one function, shared with
    // traceWaterfallState() (Display pill plan Task 3).
    const std::pair<float, float> levels = effectiveWaterfallLevels();
    map.low = levels.first;
    map.high = levels.second;

    if (map.isTx) {
        // TX only: the operator-set low colour, not the RX palette's first
        // stop. From Thetis display.cs:6424-6427, :6766-6768 [v2.10.3.15].
        map.txLowColor = m_txWfLowColor.rgb();
    }

    // 3M-5c: Custom palette with a populated 101-entry LUT indexes it
    // directly. Without one, fall through to kCustomFallbackStops, exactly
    // as dbmToRgb() always has.
    if (map.scheme == WfColorScheme::Custom) {
        if (map.isTx && m_txCustomLutValid) {
            map.customLut = m_txCustomLut.data();
        } else if (!map.isTx && m_rxCustomLutValid) {
            map.customLut = m_rxCustomLut.data();
        }
    }
    if (map.customLut == nullptr) {
        map.stops = wfSchemeStops(map.scheme, map.stopCount);
    }
    return map;
}

QRgb SpectrumWidget::dbmToRgbWithMap(float dbm, const WfRowColorMap& map) const
{
    // Everything at or under the TX floor is the low colour the operator set
    // (the RX floor colour is the RX palette's own first stop).
    if (map.isTx && dbm <= map.low) {
        return map.txLowColor;
    }

    float range = map.high - map.low;
    float adjusted = (dbm - map.low) / range;
    adjusted = qBound(0.0f, adjusted, 1.0f);

    if (map.customLut != nullptr) {
        const int idx = qBound(0, static_cast<int>(adjusted * 100.0f + 0.5f), 100);
        return map.customLut[idx];
    }

    return interpolateWfGradient(adjusted, map.stops, map.stopCount);
}

QRgb SpectrumWidget::dbmToRgb(float dbm) const
{
    return dbmToRgbWithMap(dbm, wfRowColorMap());
}

// ---- 3DSS surface colour (deliberately NOT dbmToRgb) ----
// From AetherSDR SpectrumWidget.cpp:11710-11719 [@1872028c].
QRgb SpectrumWidget::dssStrengthToRgb(float s) const
{
    // gamma in [0.25 .. 4]: gain=100 -> 0.25 (colour lifted to the noise floor),
    // gain=50 -> 1.0 (linear), gain=0 -> 4 (colour only on the strongest peaks).
    const float gamma = std::pow(4.0f, (50.0f - m_dssGain) / 50.0f);
    if (m_wfColorScheme == WfColorScheme::Custom && m_rxCustomLutValid) {
        const float adjusted = std::pow(std::clamp(s, 0.0f, 1.0f), gamma);
        const int idx = qBound(0, static_cast<int>(adjusted * 100.0f + 0.5f), 100);
        return m_rxCustomLut[idx];
    }
    int n = 0;
    const WfGradientStop* stops = wfSchemeStops(m_wfColorScheme, n);
    return interpolateWfGradient(
        std::pow(std::clamp(s, 0.0f, 1.0f), gamma), stops, n);
}

// From AetherSDR SpectrumWidget.cpp:12727-12728 [@1872028c] -- this is
// uploadDssPaletteLut()'s OWN inline token there (the actual GPU LUT
// re-bake gate), promoted to a named, reusable, publicly-testable method.
//
// NereusSDR divergence, precisely stated: upstream ALSO has a separately
// named 5-field `dssPaletteToken()` member (SpectrumWidget.cpp:11721-11733
// [@1872028c]: "Fold the inputs that define the 3DSS surface colour so the
// cached image recolours when any change. The surface now maps strength
// through the scheme + "3D Gain" (dssStrengthToRgb); the waterfall
// gain/black/min are kept here too since they still affect the
// 2D/waterfall colour path.") -- but that member's one call site,
// buildDssImage() (:11880-11894), belongs to the CPU-fallback cached-image
// path Task 4 explicitly deferred ("image()/rebuild()/m_cache*, deferred to
// Task 10" per docs/attribution/aethersdr-reconciliation.md). This task's
// uploadDssPaletteLut() never calls that 5-field member; it computes the
// inline 2-field token above instead, which is what this function actually
// is. dssStrengthToRgb() never reads m_wfColorGain/m_wfBlackLevel/
// m_wfMinDbm (nor does upstream's), so a 5-field token here would only
// trigger spurious re-bakes -- of a LUT that would come out byte-identical
// -- on every waterfall slider tick and every per-frame floor/range jitter.
// See waterfallKnobs_doNotMove3DColours in tests/tst_dss_palette.cpp. If/
// when Task 10 ports buildDssImage(), it should reconcile with this name
// rather than silently shadowing it with the 5-field upstream meaning.
quint64 SpectrumWidget::dssPaletteToken() const
{
    quint64 t = static_cast<quint64>(m_wfColorScheme);
    t = t * 131 + static_cast<quint64>(m_dssGain);
    if (m_wfColorScheme == WfColorScheme::Custom) {
        t = t * 131 + m_rxCustomPaletteRevision;
    }
    return t;
}

// ---- 3DSS CPU fallback surface (Task 10) ----
// From AetherSDR SpectrumWidget.cpp:11880-11894 [@1872028c], with the
// floorDbm parameter dropped: NereusSDR has one floor source (dssFloorDbm()),
// not upstream's per-caller value (m_lastDetectDssFloor in 2D vs
// dssFloorDbm() in 3D -- a distinction that does not apply here, since this
// helper is only ever called while in 3D mode).
const QImage& SpectrumWidget::buildDssImage(const QSize& px, int scaleStripPx)
{
    const float floorDbm = dssFloorDbm();
    // dssRoundedSpanDb() (Task 11 fast-follow): named once so this CPU
    // fallback, the 3D scale, and the GPU mesh's rangeDb uniform all read
    // the identical rounded span rather than three independent inlines.
    const float rangeDb  = dssRoundedSpanDb();

    // Same mapping as the GPU mesh: a stable colour aperture independent of
    // the Ref-level height span, gamma-shaped by "3D Gain". Uses
    // dssColorRangeDb() (Task 9) rather than re-deriving std::min(rangeDb,
    // kDssColorSpanDb) inline as upstream does, so the CPU fallback and the
    // GPU mesh (writeDssMeshUbo()) read the exact same colour aperture.
    const float colorRangeDb = dssColorRangeDb();
    auto palette = [this, floorDbm, colorRangeDb](float dbm) {
        const float r = (colorRangeDb > 0.0f) ? colorRangeDb : 1.0f;
        return dssStrengthToRgb((dbm - floorDbm) / r);
    };
    // zCurve: 0.6f matches writeDssMeshUbo()'s hardcoded value (Task 9) so
    // the CPU fallback lifts the floor band identically to the GPU mesh.
    // bgFill: 0x0a0a14 matches both the pass clear colour and the mesh
    // UBO's bgFill field (writeDssMeshUbo()), for the same reason.
    return m_dss.image(px, scaleStripPx, floorDbm, rangeDb, 0.6f,
                       palette, dssPaletteToken(),
                       WorkspacePreview::dataBackground(QColor(0x0a, 0x0a, 0x14), "app-bg"),
                       dssShape(), m_centerHz / 1.0e6,
                       m_bandwidthHz / 1.0e6);
}

// ---- VFO marker + filter passband overlay ----
//
// One marker per hosted slice, each from ITS OWN centre and ITS OWN filter
// edges.
//
// This used to be one marker per pan, derived from m_vfoHz plus the pan's
// single m_filterLowHz/m_filterHighHz pair. Both of those track whichever
// slice most recently reached the pan -- MainWindow pushes setVfoFrequency on
// every slice's frequencyChanged and setFilterOffset on every slice's
// filterChanged, and activating a slice re-pushes both -- so a pan hosting two
// slices shaded exactly one passband and it belonged to the last slice
// touched. Bench-reported 2026-07-28: "The pass band of the second flag
// disappears when not active. Let's keep it."
//
// Filter edges come from the flag, not the pan, because filter width is per
// slice: reusing the pan's pair would draw a 2.7 kHz SSB band around a 500 Hz
// CW slice. VfoWidget already receives both values from its SliceModel
// (MainWindow::createSliceFlag seeds setFilter and re-pushes it on
// filterChanged); it just discarded them before.
//
// Two behaviours are deliberately preserved:
//   - A pan with no flag yet still marks its own VFO. wireSliceToSpectrum
//     seeds setVfoFrequency BEFORE it builds the flag, and a paint can land in
//     that window; dropping the fallback would blank the marker there.
//   - A single-slice pan is unchanged. Its one flag carries the same frequency
//     and the same filter the pan does, so the marker is identical to the
//     pre-split one.
//
// Overlap between two slices' bands is left to whatever QPainter's default
// compositing does with the translucent fill, exactly as a single band is
// composited today. No blend rule, colour or opacity is introduced here.
//
// Marker colours. Every marker used to be drawn in slice A's cyan, so with
// two slices on one pan nothing on the band said which line belonged to which
// flag. Each marker now takes its own slice's colour, and the slices the
// operator has not selected are drawn darker, following AetherSDR's
// drawSliceMarkers, src/gui/SpectrumWidget.cpp:17454-17466 [@9f81dc00]:
//   - centre line and triangle: the slice colour when selected, its dim
//     partner otherwise (sliceColorForOverlay, :7922-7926 [@9f81dc00]);
//   - filter edges: the slice colour when selected, the theme's secondary
//     text colour otherwise.
// That split is AetherSDR's second answer. At [@0cd4559], the revision
// NereusSDR's earlier AetherSDR ports are pinned to, the edges dimmed with the
// line, and inactive passbands became hard to see; AetherSDR commit 7ca6bacf
// (#3547) moved them to the neutral grey so colour, not brightness, is what
// says "not selected". NereusSDR's secondary text colour is
// Style::kTextSecondary. The shaded passband does not come from here at all:
// it stays the operator's m_rxFilterColor (Setup > Display) for every slice.
//
// "Selected" is RadioModel's active slice, one for the whole window, carried
// on each flag (VfoWidget::isActiveSlice). A pan that does not host it draws
// every one of its slices darker, as AetherSDR does. It is deliberately not
// the pan's own front slice (m_frontSliceIndex), which would light one slice
// per pan.
//
// Paint order follows the same routine (:17710-17714 [@9f81dc00]): every
// other slice first, the selected slice last so its marker sits on top of any
// overlap.
QVector<SpectrumWidget::SliceMarkerGeometry>
SpectrumWidget::sliceMarkerGeometry() const
{
    // [original inline comment from src/gui/SpectrumWidget.cpp:17450 [@9f81dc00]]
    // Draw inactive slices first, then active slice on top
    const auto marker = [](double centreHz, double originHz, int lowHz, int highHz,
                           const VfoWidget* flag, int sliceIndex, bool active) {
        const QColor lineColor = active ? VfoWidget::sliceColor(sliceIndex)
                                        : VfoWidget::sliceDimColor(sliceIndex);
        // [original inline comments from src/gui/SpectrumWidget.cpp:17455-17462 [@9f81dc00]]
        // Bandwidth affordances (passband fill + filter edges) render at full
        // brightness so they stay visible on non-active slices (#3484) — but an
        // inactive slice uses the neutral secondary colour instead of the
        // slice's own colour, so it is COLOUR (not brightness) that signals
        // inactive. That keeps the panadapter from making an inactive slice look
        // TX-selectable (the #2389 confusion concern) while fixing the
        // near-invisible passband. The VFO centre line, triangle, and RIT/XIT
        // lines keep `col` (dimmed when inactive) to preserve the focus cue.
        const QColor edgeColor = active ? VfoWidget::sliceColor(sliceIndex)
                                        : QColor(Style::kTextSecondary);
        return SliceMarkerGeometry{centreHz, lowHz, highHz, flag,
                                   sliceIndex, active, lineColor, edgeColor, originHz};
    };

    QVector<SliceMarkerGeometry> out;

    if (m_vfoWidgets.isEmpty()) {
        if (m_ownSliceMarkerPresentationAllowed && m_vfoHz > 0.0) {
            // No flag to say which slice this is. Slice A, selected, is the
            // cyan this marker has always been drawn in.
            out.append(marker(m_vfoHz, ownPassbandOriginHz(), m_filterLowHz, m_filterHighHz,
                              nullptr, 0, true));
        }
        return out;
    }

    // QMap, so this walks slices in index order and the paint order is stable
    // frame to frame rather than hash-dependent.
    out.reserve(m_vfoWidgets.size());
    // [original inline comment from src/gui/SpectrumWidget.cpp:17710 [@9f81dc00]]
    // Draw all slices (active last so its marker is on top)
    QVector<SliceMarkerGeometry> selected;
    for (auto it = m_vfoWidgets.constBegin(); it != m_vfoWidgets.constEnd(); ++it) {
        const VfoWidget* flag = it.value();
        if (!flag || !flag->stationPresentationAllowed() || flag->frequency() <= 0.0) {
            continue;
        }
        // R-CW-24: each flag's own mode decides its CW shift.
        const double origin = flag->frequency()
            + cwPassbandOffsetHz(flag->mode(), m_cwPitchHz);
        const SliceMarkerGeometry g = marker(flag->frequency(), origin, flag->filterLow(),
                                             flag->filterHigh(), flag,
                                             flag->sliceIndex(),
                                             flag->isActiveSlice());
        if (g.active) {
            selected.append(g);
        } else {
            out.append(g);
        }
    }
    out += selected;
    return out;
}

void SpectrumWidget::drawVfoMarker(QPainter& p, const QRect& specRect, const QRect& wfRect)
{
    for (const SliceMarkerGeometry& g : sliceMarkerGeometry()) {
        drawSliceMarker(p, specRect, wfRect, g);
    }
    // iPhone app plan Task 78: other devices' slices, under nothing of
    // this window's own (their labels sit at the foot, flags at the top).
    drawForeignMarkers(p, specRect, wfRect);
}

// ── iPhone app plan Task 78: other devices' slices (D46) ─────────────────
//
// NereusSDR-original, drawn as the phone draws them (the several-devices
// design, section 12 item 1): no fill, dashed, and a label at the foot of
// the spectrum instead of a flag, so nothing about them invites a drag.

void SpectrumWidget::setForeignSliceMarkers(const QVector<ForeignSliceMarker>& markers)
{
    m_foreignMarkers = markers;
    m_foreignLabelRects.clear();
    markOverlayDirty();
}

void SpectrumWidget::setOwnSliceMarkerPresentationAllowed(bool allowed)
{
    if (m_ownSliceMarkerPresentationAllowed == allowed) { return; }
    m_ownSliceMarkerPresentationAllowed = allowed;
    markOverlayDirty();
}

QString SpectrumWidget::foreignMarkerLabel(const ForeignSliceMarker& marker)
{
    const QString name = marker.ownerShortName.isEmpty() ? marker.ownerName
                                                         : marker.ownerShortName;
    QString text = name.isEmpty() ? marker.letter
                                  : QStringLiteral("%1 %2").arg(marker.letter, name);
    if (marker.tx) {
        text += QStringLiteral(" TX");
    }
    return text;
}

QString SpectrumWidget::foreignMarkerExplanation(const ForeignSliceMarker& marker)
{
    // Any slice can be taken except while it transmits, so the words are
    // the listener's (SliceAccessMirror::listenerReason, as the Core words
    // its refusal): who controls it, and Take control.
    if (marker.unowned) {
        return QStringLiteral("Nobody controls slice %1. Take control to change it.")
            .arg(marker.letter);
    }
    const QString name = marker.ownerName.isEmpty()
        ? (marker.ownerShortName.isEmpty() ? QStringLiteral("another device")
                                           : marker.ownerShortName)
        : marker.ownerName;
    return QStringLiteral("Slice %1 is controlled by %2. Take control to change it.")
        .arg(marker.letter, name);
}

void SpectrumWidget::drawForeignMarkers(QPainter& p, const QRect& specRect, const QRect& wfRect)
{
    m_foreignLabelRects.clear();
    if (m_foreignMarkers.isEmpty()) {
        return;
    }
    const int bandPlanH = bandPlanStripHeight(p.device());
    const int specBottom = specRect.bottom() - bandPlanH;
    QFont labelFont = WorkspacePreview::readableFont(p.font(), p.device());
    labelFont.setPixelSize(WorkspacePreview::readableTextPixelSize(10));
    labelFont.setBold(true);
    const QFontMetrics fm(labelFont, p.device());
    static constexpr int kTriHalf = 6;
    static constexpr int kTriH = 10;
    static constexpr int kLabelPadX = 4;
    static constexpr int kLabelH = 14;
    const QColor edgeGrey(0x9a, 0xa4, 0xb0, 170);

    p.save();
    for (const ForeignSliceMarker& m : m_foreignMarkers) {
        if (m.centreHz <= 0.0) {
            continue;
        }
        const int x = hzToX(m.centreHz, specRect);
        const double origin = m.centreHz + m.passbandOffsetHz;  // R-CW-24
        int xLo = hzToX(origin + m.filterLowHz, specRect);
        int xHi = hzToX(origin + m.filterHighHz, specRect);
        if (xLo > xHi) {
            std::swap(xLo, xHi);
        }
        if (xHi < specRect.left() || xLo > specRect.right()) {
            continue;
        }
        const QColor colour = m.color.isValid() ? m.color : QColor(0x00, 0xd4, 0xff);
        p.setBrush(Qt::NoBrush);

        // Passband edges: dashed grey, no fill.
        QPen edges(edgeGrey, 1.0, Qt::DashLine);
        p.setPen(edges);
        p.drawLine(xLo, specRect.top(), xLo, specBottom);
        p.drawLine(xLo, wfRect.top(), xLo, wfRect.bottom());
        p.drawLine(xHi, specRect.top(), xHi, specBottom);
        p.drawLine(xHi, wfRect.top(), xHi, wfRect.bottom());

        if (x < specRect.left() || x > specRect.right()) {
            continue;
        }
        // Centre line: dashed, in the slice's colour.
        QPen centre(colour, 1.5, Qt::DashLine);
        p.setPen(centre);
        p.drawLine(x, specRect.top(), x, specBottom);
        p.drawLine(x, wfRect.top(), x, wfRect.bottom());

        // Hollow triangle at the top.
        p.setPen(QPen(colour, 1.5));
        QPolygon tri;
        tri << QPoint(x - kTriHalf, specRect.top()) << QPoint(x + kTriHalf, specRect.top())
            << QPoint(x, specRect.top() + kTriH);
        p.drawPolygon(tri);

        // The label at the foot of the spectrum.
        const QString text = foreignMarkerLabel(m);
        const int labelW = fm.horizontalAdvance(text) + 2 * kLabelPadX;
        int left = x - labelW / 2;
        left = std::clamp(left, specRect.left(), std::max(specRect.left(),
                                                           specRect.right() - labelW));
        const QRect label(left, specBottom - kLabelH - 2, labelW, kLabelH);
        p.setFont(labelFont);
        p.setPen(QPen(m.tx ? QColor(0xff, 0x44, 0x44) : colour, 1.0));
        p.setBrush(QColor(0x0f, 0x0f, 0x1a, 210));
        p.drawRoundedRect(label, 3, 3);
        p.setPen(m.away ? edgeGrey : colour);
        p.drawText(label, Qt::AlignCenter, text);
        p.setBrush(Qt::NoBrush);
        m_foreignLabelRects.insert(m.sliceId, label);
    }
    p.restore();
}

// ── Band stack plan Task 11: the overlay (design section 7, V6, V11, V17) ──
//
// NereusSDR-original, drawn as desktop.html's draw() draws its ticks. The
// entries come in as a list; everything here is QPainter in the overlay layer,
// so the spectrum shaders do not change.
QColor SpectrumWidget::bandStackTickColour(bool active)
{
    return active ? QColor(0xd8, 0xa5, 0x5f) : QColor(0x6e, 0xa5, 0xd8);
}

void SpectrumWidget::setBandStackTicks(const QVector<BandStackTick>& ticks)
{
    QVector<BandStackTick> ordered = ticks;
    std::stable_sort(ordered.begin(), ordered.end(),
                     [](const BandStackTick& a, const BandStackTick& b) { return a.hz < b.hz; });
    if (ordered == m_bandStackTicks) {
        return;
    }
    m_bandStackTicks = std::move(ordered);
    const auto stillHere = [this](const QString& id) {
        return std::any_of(m_bandStackTicks.cbegin(), m_bandStackTicks.cend(),
                           [&id](const BandStackTick& tick) { return tick.entryId == id; });
    };
    if (!m_hoveredBandStackTick.isEmpty() && !stillHere(m_hoveredBandStackTick)) {
        m_hoveredBandStackTick.clear();
        QToolTip::hideText();
    }
    markOverlayDirty();
}

void SpectrumWidget::setBandStackTicksHidden(bool hidden)
{
    if (hidden == m_bandStackTicksHidden) {
        return;
    }
    m_bandStackTicksHidden = hidden;
    if (hidden) {
        m_bandStackPressTick.clear();
        if (!m_hoveredBandStackTick.isEmpty()) {
            m_hoveredBandStackTick.clear();
            QToolTip::hideText();
        }
    }
    if (!m_bandStackTicks.isEmpty()) {
        markOverlayDirty();
    }
}

QString SpectrumWidget::bandStackTickAt(int mx, int my, const QRect& specRect) const
{
    if (m_bandStackTicksHidden || m_bandStackTicks.isEmpty()) {
        return {};
    }
    QString nearest;
    int nearestPx = kBandStackTickHitPx + 1;
    for (const BandStackTick& tick : m_bandStackTicks) {
        const int x = hzToX(tick.hz, specRect);
        if (x < specRect.left() || x > specRect.right()) {
            continue;
        }
        const int px = std::abs(mx - x);
        if (px < nearestPx) {
            nearestPx = px;
            nearest = tick.entryId;
        }
    }
    if (nearest.isEmpty()) {
        return {};
    }
    // The spectrum only: not the band plan strip, nor the 6 px over the
    // divider that its own press and cursor take (mouseMoveEvent's strip).
    static constexpr int kDividerGrabPx = 6;
    const int bottom = std::min(specRect.bottom() - bandPlanStripHeight(),
                                specRect.bottom() - kDividerGrabPx);
    if (my < specRect.top() || my > bottom) {
        return {};
    }
    const ReceiverGrab grab = receiverGrabAt(mx, my, specRect);
    if (grab.part == ReceiverGrabPart::LowEdge || grab.part == ReceiverGrabPart::HighEdge) {
        return {};
    }
    if (grab.part == ReceiverGrabPart::Tune
        && std::abs(mx - hzToX(grab.marker.centreHz, specRect)) <= kReceiverCenterGrabPx) {
        return {};
    }
    return nearest;
}

void SpectrumWidget::drawBandStackTicks(QPainter& p, const QRect& specRect)
{
    if (m_bandStackTicksHidden || m_bandStackTicks.isEmpty()) {
        return;
    }
    // desktop.html's draw(): the dot, the line down from it, and the label in
    // one of three rows when ticks crowd.
    static constexpr int kDotY = 10;
    static constexpr qreal kDotRadius = 4.0;
    static constexpr qreal kDotHoverRadius = 5.0;
    static constexpr int kLineTop = 12;
    static constexpr int kLabelBaseline = 26;
    static constexpr int kLabelRowStep = 13;
    static constexpr int kLabelRows = 3;
    static constexpr int kCrowdedPx = 76;
    static constexpr int kLineAlpha = 0x70;
    static constexpr int kLineStrongAlpha = 0xc0;
    const QColor washColour(110, 165, 216, 51);
    const QColor labelBox(8, 8, 10, 184);
    const QColor labelText(0xa9, 0xc7, 0xe4);
    const QColor activeLabelText(0xec, 0xd3, 0xa9);
    const QColor lockColour(0xc9, 0xa2, 0x4a);

    const int bottom = specRect.bottom() - bandPlanStripHeight(p.device());
    QFont labelFont = WorkspacePreview::readableFont(p.font(), p.device());
    labelFont.setFamilies({QStringLiteral("Menlo"), QStringLiteral("DejaVu Sans Mono"),
                           QStringLiteral("Consolas")});
    labelFont.setStyleHint(QFont::Monospace);
    labelFont.setPixelSize(WorkspacePreview::readableTextPixelSize(10));
    labelFont.setWeight(QFont::DemiBold);
    const QFontMetrics fm(labelFont, p.device());

    p.save();
    p.setFont(labelFont);
    int lastX = -999;
    int row = 0;
    for (const BandStackTick& tick : m_bandStackTicks) {
        const int x = hzToX(tick.hz, specRect);
        if (x < specRect.left() || x > specRect.right()) {
            continue;
        }
        const bool hovered = tick.entryId == m_hoveredBandStackTick;

        if (hovered) {
            int xLo = hzToX(tick.hz + tick.filterLowHz, specRect);
            int xHi = hzToX(tick.hz + tick.filterHighHz, specRect);
            if (xLo > xHi) {
                std::swap(xLo, xHi);
            }
            p.fillRect(QRect(xLo, specRect.top(), xHi - xLo, bottom - specRect.top()), washColour);
        }

        QColor line = tick.colour;
        line.setAlpha(hovered || tick.active ? kLineStrongAlpha : kLineAlpha);
        p.setRenderHint(QPainter::Antialiasing, false);
        p.setPen(QPen(line, 1.0));
        p.drawLine(x, specRect.top() + kLineTop, x, bottom);

        row = x - lastX < kCrowdedPx ? (row + 1) % kLabelRows : 0;
        lastX = x;
        const int baseline = specRect.top() + kLabelBaseline + row * kLabelRowStep;

        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(tick.colour);
        const qreal radius = hovered ? kDotHoverRadius : kDotRadius;
        p.drawEllipse(QPointF(x, specRect.top() + kDotY), radius, radius);

        const int textWidth = fm.horizontalAdvance(tick.label);
        const int textX = std::min(specRect.right() - textWidth - 3,
                                   std::max(specRect.left() + 2, x + 3));
        p.setRenderHint(QPainter::Antialiasing, false);
        p.fillRect(QRect(textX - 1, baseline - 9, textWidth + 2 + (tick.locked ? 10 : 0), 12),
                   labelBox);
        p.setPen(tick.active ? activeLabelText : labelText);
        p.drawText(textX, baseline, tick.label);

        if (tick.locked) {
            const int lockX = textX + textWidth + 2;
            p.fillRect(QRect(lockX, baseline - 5, 6, 5), lockColour);
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(QPen(lockColour, 1.0));
            p.setBrush(Qt::NoBrush);
            p.drawArc(QRectF(lockX + 1, baseline - 7, 4, 4), 0, 180 * 16);
        }
    }
    p.restore();
}

// Ported from AetherSDR SpectrumWidget.cpp:3211-3294
// Uses per-slice colors with exact alpha values from AetherSDR.
//
// Body unchanged by the Phase 3F split; it reads its centre and filter edges
// off the passed-in marker instead of the pan's m_vfoHz / m_filterLowHz /
// m_filterHighHz, so the same paint runs once per hosted slice. Its colours
// come off the marker too (see sliceMarkerGeometry for the rule); this used
// to paint every slice in slice A's cyan.
void SpectrumWidget::drawSliceMarker(QPainter& p, const QRect& specRect,
                                     const QRect& wfRect,
                                     const SliceMarkerGeometry& g)
{
    int vfoX = hzToX(g.centreHz, specRect);

    // Filter passband rectangle, from the passband origin (R-CW-24); the
    // VFO line stays on the dial.
    double loHz = g.originHz + g.filterLowHz;
    double hiHz = g.originHz + g.filterHighHz;
    int xLo = hzToX(loHz, specRect);
    int xHi = hzToX(hiHz, specRect);
    if (xLo > xHi) {
        std::swap(xLo, xHi);
    }
    int fW = xHi - xLo;

    // Reserve the bandplan strip at the bottom of specRect (drawBandPlan paints
    // colored segments there with transparent gaps; without this clip the
    // translucent passband colour bleeds through the gaps and visually sits
    // "in front of" the bandplan strip).  Same height calc as drawBandPlan:
    // bandH = m_bandPlanFontSize + 4 when a bandplan manager is bound.
    const int bandPlanH = bandPlanStripHeight(p.device());
    const int specBottomClipped = specRect.bottom() - bandPlanH;
    const int specHeightClipped = std::max(0, specBottomClipped - specRect.top());

    // Plan 4 follow-up (option A): MOX-gate the RX passband fill so it
    // disappears during TX/TUNE.  The TX filter overlay (drawTxFilterOverlay)
    // takes over in that state — gives the user a clear visual swap between
    // the cyan RX shadow and the orange TX band on MOX/TUNE engage.
    if (!m_moxOverlay) {
        // Spectrum passband fill — Plan 4 D9b: user-pickable m_rxFilterColor.
        // Previously hardcoded AetherSDR cyan alpha=35/25; now single user colour.
        if (specHeightClipped > 0) {
            p.fillRect(xLo, specRect.top(), fW, specHeightClipped, m_rxFilterColor);
        }

        // Waterfall passband fill — Plan 4 D9b: same user-pickable colour.
        p.fillRect(xLo, wfRect.top(), fW, wfRect.height(), m_rxFilterColor);
    }

    // Filter edge lines: the marker's edge colour at alpha 130.
    // From AetherSDR src/gui/SpectrumWidget.cpp:17539-17544 [@9f81dc00].
    // Clip the spectrum-side edge to specBottomClipped so the line stops at
    // the bandplan strip's top edge.
    QColor edgeColor = g.edgeColor;
    edgeColor.setAlpha(130);
    p.setPen(QPen(edgeColor, 1));
    p.drawLine(xLo, specRect.top(), xLo, specBottomClipped);
    p.drawLine(xLo, wfRect.top(),   xLo, wfRect.bottom());
    p.drawLine(xHi, specRect.top(), xHi, specBottomClipped);
    p.drawLine(xHi, wfRect.top(),   xHi, wfRect.bottom());

    // VFO center line: the marker's line colour at alpha 220.
    // From AetherSDR src/gui/SpectrumWidget.cpp:17587 [@9f81dc00]. The width
    // is NereusSDR's own, unchanged by the colour work: 2, narrowing to 1
    // when a filter edge is ≤4px away (CW modes).
    qreal vfoLineW = (std::abs(vfoX - xLo) <= 4 || std::abs(vfoX - xHi) <= 4) ? 1.0 : 2.0;
    QColor lineColor = g.lineColor;
    lineColor.setAlpha(220);
    p.setPen(QPen(lineColor, vfoLineW));
    p.drawLine(vfoX, specRect.top(), vfoX, wfRect.bottom());

    // VFO triangle marker — from AetherSDR line 3285-3293
    // Drawn below any VFO flag widget that may be positioned at the top.
    // If a VfoWidget exists for this slice, draw triangle at the flag's bottom edge.
    // Otherwise draw at spectrum top.
    if (vfoX >= specRect.left() && vfoX <= specRect.right()) {
        static constexpr int kTriHalf = 6;
        static constexpr int kTriH = 10;

        int triTop = specRect.top();
        // If VFO flag is present, position triangle below it.
        //
        // THIS marker's flag, not m_vfoWidgets[0]. The slice-0 lookup was
        // harmless while one marker was drawn per pan; with one per slice it
        // would hang every triangle off slice A's flag height, which is only
        // ever right by coincidence.
        if (g.flag && g.flag->isVisible()) {
            triTop = g.flag->y() + g.flag->height();
        }
        // Clamp to spectrum area
        triTop = std::max(triTop, specRect.top());

        // Opaque, in the same colour as the centre line.
        // From AetherSDR src/gui/SpectrumWidget.cpp:17590-17594 [@9f81dc00].
        p.setPen(Qt::NoPen);
        p.setBrush(g.lineColor);
        QPolygon tri;
        tri << QPoint(vfoX - kTriHalf, triTop)
            << QPoint(vfoX + kTriHalf, triTop)
            << QPoint(vfoX, triTop + kTriH);
        p.drawPolygon(tri);
    }
}

// ---- Off-screen VFO indicator (AetherSDR pattern) ----
void SpectrumWidget::drawOffScreenIndicator(QPainter& p, const QRect& specRect,
                                             const QRect& wfRect)
{
    Q_UNUSED(wfRect);
    if (!m_ownSliceMarkerPresentationAllowed) {
        return;
    }

    int leftRows = 0;
    int rightRows = 0;
    if (m_vfoOffScreen != VfoOffScreen::None) {
        // Arrow and label colors — match slice accent color
        int arrowSliceId = m_frontSliceIndex;
        bool drawPanArrow = true;
        if (!m_vfoWidgets.isEmpty()) {
            // The pan-level VFO can still name a selected foreign slice. Never
            // borrow another own flag's color for that foreign frequency.
            const VfoWidget* front = m_vfoWidgets.value(arrowSliceId, nullptr);
            if (!front || !front->stationPresentationAllowed()
                || !qFuzzyCompare(front->frequency(), m_vfoHz)) {
                arrowSliceId = -1;
                for (auto it = m_vfoWidgets.cbegin(); it != m_vfoWidgets.cend(); ++it) {
                    if (it.value() && it.value()->stationPresentationAllowed()
                        && !m_edgeMarkedSlices.contains(it.key())
                        && qFuzzyCompare(it.value()->frequency(), m_vfoHz)) {
                        arrowSliceId = it.key();
                        break;
                    }
                }
            }
            if (arrowSliceId < 0) { drawPanArrow = false; }
        }
        if (drawPanArrow) {
            const bool left = (m_vfoOffScreen == VfoOffScreen::Left);
            drawOffScreenArrow(p, specRect, left, VfoWidget::sliceColor(arrowSliceId),
                               m_vfoHz, 0);
            (left ? leftRows : rightRows) = 1;
        }
    }

    // A slice this pan shows only as its flag (a listened slice a layout
    // change placed here) never moves the pan's VFO, so off the span it gets
    // its own marker, the same arrow in its own colour, one row per slice
    // below the pan's own.
    const double leftEdge = m_centerHz - m_bandwidthHz / 2.0;
    const double rightEdge = m_centerHz + m_bandwidthHz / 2.0;
    for (auto it = m_vfoWidgets.cbegin(); it != m_vfoWidgets.cend(); ++it) {
        if (!m_edgeMarkedSlices.contains(it.key()) || !it.value()
            || !it.value()->stationPresentationAllowed()) {
            continue;
        }
        const double hz = it.value()->frequency();
        if (hz >= leftEdge && hz <= rightEdge) { continue; }
        const bool left = hz < leftEdge;
        int& row = left ? leftRows : rightRows;
        drawOffScreenArrow(p, specRect, left, VfoWidget::sliceColor(it.key()), hz, row);
        ++row;
    }
}

void SpectrumWidget::drawOffScreenArrow(QPainter& p, const QRect& specRect, bool left,
                                        const QColor& arrowColor, double hz, int row)
{
    static constexpr int kArrowW = 14;
    static constexpr int kArrowH = 20;
    static constexpr int kRowGap = 6;

    // Format frequency text
    double mhz = hz / 1.0e6;
    QString label = QString::number(mhz, 'f', 4);

    QFont font = WorkspacePreview::readableFont(p.font(), p.device());
    font.setPixelSize(WorkspacePreview::readableTextPixelSize(11));
    font.setBold(true);
    p.setFont(font);
    QFontMetrics fm(font,p.device());

    int arrowY = specRect.top() + specRect.height() / 2 - kArrowH / 2
        + row * (kArrowH + kRowGap);

    if (left) {
        // Left arrow at left edge
        int x = specRect.left() + 4;
        QPolygon arrow;
        arrow << QPoint(x, arrowY + kArrowH / 2)
              << QPoint(x + kArrowW, arrowY)
              << QPoint(x + kArrowW, arrowY + kArrowH);
        p.setPen(Qt::NoPen);
        p.setBrush(arrowColor);
        p.drawPolygon(arrow);

        // Frequency label to the right of arrow
        p.setPen(arrowColor);
        p.drawText(x + kArrowW + 4, arrowY + kArrowH / 2 + fm.ascent() / 2, label);
    } else {
        // Right arrow at right edge
        int textW = fm.horizontalAdvance(label);
        int x = specRect.right() - 4;
        QPolygon arrow;
        arrow << QPoint(x, arrowY + kArrowH / 2)
              << QPoint(x - kArrowW, arrowY)
              << QPoint(x - kArrowW, arrowY + kArrowH);
        p.setPen(Qt::NoPen);
        p.setBrush(arrowColor);
        p.drawPolygon(arrow);

        // Frequency label to the left of arrow
        p.setPen(arrowColor);
        p.drawText(x - kArrowW - textW - 4, arrowY + kArrowH / 2 + fm.ascent() / 2, label);
    }
}

// ---- Cursor frequency display ----
void SpectrumWidget::drawCursorInfo(QPainter& p, const QRect& specRect)
{
    if (!m_mouseInWidget) {
        return;
    }

    double hz = xToHz(m_mousePos.x(), specRect);

    // formatCursorFreq always returns MHz format ("14.2700 MHz") — see its
    // doc comment for why the Hz alternative was retired.
    QString label = formatCursorFreq(hz);

    QFont font = WorkspacePreview::readableFont(p.font(), p.device());
    font.setPixelSize(WorkspacePreview::readableTextPixelSize(11));
    font.setBold(true);
    p.setFont(font);

    QFontMetrics fm(font,p.device());
    int textW = fm.horizontalAdvance(label) + 12;
    int textH = fm.height() + 6;

    // Position near cursor, offset to avoid covering the crosshair
    int labelX = m_mousePos.x() + 12;
    int labelY = m_mousePos.y() - textH - 4;
    if (labelX + textW > specRect.right()) {
        labelX = m_mousePos.x() - textW - 12;
    }
    if (labelY < specRect.top()) {
        labelY = m_mousePos.y() + 12;
    }

    // Background
    p.fillRect(labelX, labelY, textW, textH, QColor(0x10, 0x15, 0x20, 200));
    p.setPen(QColor(0xc8, 0xd8, 0xe8));
    p.drawText(labelX + 6, labelY + fm.ascent() + 3, label);
}

// ---- HIGH SWR / PA safety overlay ----
// Porting from display.cs:4183-4201 [v2.10.3.13] — original C# logic:
//
//   if (high_swr || _power_folded_back)
//   {
//       if (_power_folded_back)
//           drawStringDX2D("HIGH SWR\n\nPOWER FOLD BACK", fontDX2d_font14, m_bDX2_Red, 245, 20);
//       else
//           drawStringDX2D("HIGH SWR", fontDX2d_font14, m_bDX2_Red, 245, 20);
//   }
//   _d2dRenderTarget.DrawRectangle(new RectangleF(3, 3, displayTargetWidth-6, displayTargetHeight-6),
//                                  m_bDX2_Red, 6f);
//
// //MW0LGE_21k8  [original inline comment from display.cs:4213]

void SpectrumWidget::setHighSwrOverlay(bool active, bool foldback) noexcept
{
    if (m_highSwrActive == active && m_highSwrFoldback == foldback) {
        return;
    }
    m_highSwrActive   = active;
    m_highSwrFoldback = foldback;
    markOverlayDirty();
}

// ---- MOX / TX overlay slots (H.1, Phase 3M-1a) ----------------------------
//
// Porting from Thetis display.cs:1569-1593 [v2.10.3.13] — Display.MOX setter.
// Original C# logic:
//   public static bool MOX {
//     get { return _mox; }
//     set {
//       lock(_objDX2Lock) {
//         if (value != _old_mox) { PurgeBuffers(); _old_mox = value; }
//         _mox = value;
//       }
//     }
//   }
// NereusSDR translation: track state flag, markOverlayDirty() to trigger
// the border repaint on the next paint pass.

void SpectrumWidget::setDisplayFps(int fps)
{
    const int clamped = qBound(1, fps, 60);
    const int periodMs = 1000 / clamped;
    m_displayTimer.setInterval(periodMs);
    // 2026-05-26 KG4VCF bench fix: DO NOT overwrite m_wfUpdatePeriodMs
    // here.  Earlier revisions tried to "lock the waterfall throttle to
    // the same period as paint" by force-writing m_wfUpdatePeriodMs =
    // periodMs on every setDisplayFps call.  Problem: setDisplayFps
    // runs once at startup from MainWindow's persistence-restore (with
    // the persisted DisplaySpectrumFps), so the loaded
    // DisplayWfUpdatePeriodMs got clobbered to 1000/fps every launch.
    // Operator's saved waterfall period (e.g. 33 ms when FPS=20 forces
    // 50 ms) was silently lost.
    //
    // Waterfall update period now lives independently in AppSettings
    // under DisplayWfUpdatePeriodMs and is mutated only by an explicit
    // setWfUpdatePeriodMs() call (Setup -> Display slider).  If the
    // operator wants them locked, both controls expose the value and
    // either can be set to match the other.
    //
    // Averaging alphas depend on fps via Thetis α = exp(-1/(fps×τ)).
    // Recompute so the smoothing time constants stay correct after a rate change.
    recomputeAverageAlphas();
}

void SpectrumWidget::setMoxOverlay(bool isTx)
{
    const QPointer<SpectrumWidget> effectiveGuard(this);
    if (m_moxOverlay == isTx) {
        return;  // idempotent
    }
    // Park the live grid in the store it belongs to, then load the other.
    // Doing it here rather than in MainWindow means the widget can never be
    // caught holding the wrong grid: there is exactly one place the swap
    // happens and it is the same flag every renderer already branches on.
    // Parity Task 31: the grid swaps whatever DUP says (Thetis's
    // SpectrumGridMaxMoxModified reads localMox only, display.cs:1782-1790
    // [v2.10.3.15]); the span swaps only for the transmit view. With DUP on
    // the display keeps the receive Low and High (getFilterXPositions,
    // display.cs:4564-4594 [v2.10.3.15]; getLowHighForRXn,
    // console.cs:22069-22150 [v2.10.3.15]).
    const bool spanWasLoaded = m_txSpanLoaded;
    if (isTx) {
        m_rxRefLevel        = m_refLevel;
        m_rxDynamicRange    = m_dynamicRange;
        m_refLevel          = m_txRefLevel;
        m_dynamicRange      = m_txDynamicRange;
        if (!m_displayDuplex) {
            loadTransmitSpan();
        }
    } else {
        m_txRefLevel        = m_refLevel;
        m_txDynamicRange    = m_dynamicRange;
        m_refLevel          = m_rxRefLevel;
        m_dynamicRange      = m_rxDynamicRange;
        if (m_txSpanLoaded) {
            restoreReceiveSpan();
        }
        // From AetherSDR src/gui/SpectrumWidget.cpp:7750-7751 [@1e0718ad]
        // (setTransmitting, the transmit-end branch). The NB Blank ring is
        // frozen while keyed (blankWaterfallRow); at the fall it and the
        // last good row are dropped, so the first receive rows are drawn as
        // they are and build a new baseline.
        // reset stale blanker baseline [original inline comment from AetherSDR SpectrumWidget.cpp:7750]
        // forget any TX-era last-good row [original inline comment from AetherSDR SpectrumWidget.cpp:7751]
        resetWaterfallBlanker();
    }
    const bool axisMoved = spanWasLoaded != m_txSpanLoaded;
    // Deliberately NO scheduleSettingsSave() here.
    //
    // onNoiseFloorChanged moves the live receive grid at 500 ms cadence and
    // pointedly does not save, so its tracking reverts on restart and the
    // operator's own scale survives (SpectrumWidget.cpp, "do NOT call
    // scheduleSettingsSave() here"). Saving from the MOX edge launders that
    // drift into persistence: every transmission would bake whatever the
    // tracker last did into DisplayGridMax/Min, and the receive scale the
    // operator chose would erode away a few dB per key-up.
    //
    // Bench 2026-08-05, JJ KG4VCF: receive stopped reaching -1xx dBm and
    // bottomed out around -90 after a few transmissions. Deliberate changes
    // -- a strip drag, a Setup edit -- schedule their own save, which is
    // where both grids get written.

    m_moxOverlay = isTx;
    invalidateImdMeasurement();
    //-KG4VCF [v0.5.2] Retire the partial fold on either ownership edge,
    // including DUP with unchanged axes and stop-on-TX with no keyed row.
    m_dssFoldCount = 0;
    m_dssFoldRow.clear();
    m_dssFoldFullBins.clear();
    m_dss.resetInputSmoothing();
    syncDisplaySettingsFromWidget();
    // The active peak hold's transmit gate follows the same local_mox
    // (Thetis display.cs:5011 [v2.10.3.15]:
    //   bSpectralPeakHold = (!local_mox || _activePeakInTxRX1) && m_bSpectralPeakHoldRX1 && ...).
    m_activePeakHold.setTxActive(isTx);
    // Parity Task 31: keyed with DUP on the axis stays the receiver's, and
    // so does its trace.
    if (m_remoteSpectrum && axisMoved) {
        // Either edge on a remote pan: the last trace built belongs to the
        // other axis (the receive trace at the rise, the transmit display at
        // the fall). Retire it, and the vertices built from it, so nothing
        // is drawn under the new axis until a frame for it lands: the
        // Core's transmit context and frames at the rise (none at all from
        // a Core that sends no transmit display, whose pan stays blank with
        // its status line), its receive context and keyframe at the fall,
        // each a round trip away. The rise's move to the carrier cleared
        // the pixels only when the view actually moved. A local pan's
        // frames follow at once.
        m_renderedPixels.clear();
        m_undentedPixels.clear();
        m_visibleBinCount = 0;
        m_hasNewSpectrum = true;
    }
    markOverlayDirty();
    update();   // ensure QPainter path repaints immediately on MOX flip;
                // markOverlayDirty alone waits for the next natural QRhi
                // frame and was visibly laggy on bench (the panadapter went
                // "clear" briefly between cyan RX shadow + orange TX band).

    // Phase 3M-4 Task 12 — IMD overlay show condition includes local_mox.
    // When MOX flips off, clear EMA state so the next MOX-on transition
    // re-seeds from raw values (mirrors Thetis display.cs:5680 [v2.10.3.13]
    // "_ema_dbc != -999" reset path).
    if (!isTx && m_imdOverlay) {
        m_imdOverlay->reset();
    }

    // Phase 3M-4 bench-fix Round 2: log all 4 IMD-overlay gate transitions
    // so bench testers can see in the terminal exactly which gate is
    // failing when the overlay doesn't appear.  All four conditions must
    // be true at paintEvent time for drawImdOverlay to fire (gate at
    // SpectrumWidget.cpp:1438 + GPU mirror at :4369).
    qCInfo(lcSpectrum) << "IMD overlay gate: mox=" << m_moxOverlay
                       << "testIMD=" << m_testingIMD
                       << "showImd=" << m_showIMDMeasurements
                       << "duplex=" << m_displayDuplex
                       << " (after setMoxOverlay)";
    if (effectiveGuard) { announceEffectiveWaterfallLevels(); }
}

// ── Two-tone IMD overlay state slots (Phase 3M-4 Task 12) ──────────────────
//
// Wired in MainWindow:
//   TwoToneController::twoToneActiveChanged    -> setTestingIMD
//   PureSignal::show2ToneMeasurementsChanged   -> setShowIMDMeasurements
// Mirrors Thetis Display.TestingIMD (display.cs:296-302 [v2.10.3.13]) and
// Display.ShowIMDMeasurments (display.cs:304-311 [v2.10.3.13]).
void SpectrumWidget::setTestingIMD(bool on)
{
    if (m_testingIMD == on) {
        return;
    }
    m_testingIMD = on;
    invalidateImdMeasurement();
    if (!on && m_imdOverlay) {
        m_imdOverlay->reset();  // EMA reset, see setMoxOverlay note above.
    }
    qCInfo(lcSpectrum) << "IMD overlay gate: mox=" << m_moxOverlay
                       << "testIMD=" << m_testingIMD
                       << "showImd=" << m_showIMDMeasurements
                       << "duplex=" << m_displayDuplex
                       << " (after setTestingIMD)";
    markOverlayDirty();
}

void SpectrumWidget::setShowIMDMeasurements(bool on)
{
    if (m_showIMDMeasurements == on) {
        return;
    }
    m_showIMDMeasurements = on;
    invalidateImdMeasurement();
    if (!on && m_imdOverlay) {
        m_imdOverlay->reset();
    }
    qCInfo(lcSpectrum) << "IMD overlay gate: mox=" << m_moxOverlay
                       << "testIMD=" << m_testingIMD
                       << "showImd=" << m_showIMDMeasurements
                       << "duplex=" << m_displayDuplex
                       << " (after setShowIMDMeasurements)";
    markOverlayDirty();
}

void SpectrumWidget::loadTransmitSpan()
{
    // Park the receive view; the centre is re-aimed at the carrier by the
    // caller, and the SPAN is what carries over, so a zoom made last
    // transmission survives.
    m_rxViewCenterHz    = m_centerHz;
    m_rxViewBandwidthHz = m_bandwidthHz;
    if (m_txViewBandwidthHz > 0.0) { m_bandwidthHz = m_txViewBandwidthHz; }
    m_txSpanLoaded = true;
    rebuildWaterfallViewport();
    emit viewSpanChanged(m_bandwidthHz);
}

void SpectrumWidget::restoreReceiveSpan()
{
    m_txViewCenterHz    = m_centerHz;
    m_txViewBandwidthHz = m_bandwidthHz;
    if (m_rxViewBandwidthHz > 0.0) {
        m_centerHz    = m_rxViewCenterHz;
        m_bandwidthHz = m_rxViewBandwidthHz;
    }
    m_txSpanLoaded = false;
    rebuildWaterfallViewport();
    emit viewSpanChanged(m_bandwidthHz);
}

void SpectrumWidget::resetPeaksForDuplexChange()
{
    // From Thetis display.cs:514-521 [v2.10.3.15] (Display.DisplayDuplex):
    //     if (_mox && value != display_duplex)
    //     {
    //         // just incase dup is changed whilst tx'ing
    //         ResetBlobMaximums(1, true);
    //         ResetBlobMaximums(2, true);
    //         ResetSpectrumPeaks(1);
    //         ResetSpectrumPeaks(2);
    //     }
    // Blob maxima: PeakBlobDetector; spectrum peaks: the active peak hold
    // trace (Thetis m_rx1_spectrumPeaks). One pan here, one receiver there.
    resetPeaks();
}

void SpectrumWidget::resetPeaks()
{
    // Thetis's reset pair for one receiver, as every reset site calls it
    // (display.cs:881-882 [v2.10.3.15] resetPeaksAndNoise):
    //   ResetBlobMaximums(rx, true);
    //   ResetSpectrumPeaks(rx);
    // Both empty and hold their display back 500 ms (display.cs:859-877).
    m_peakBlobs.clearMaximums();
    m_activePeakHold.clear();
    markOverlayDirty();
}

void SpectrumWidget::setDisplayDuplex(bool on)
{
    // From Thetis console.cs:15390-15395 [v2.10.3.15]:
    //   private bool _display_duplex = false;
    //   public bool DisplayDuplex { get; set; }
    // Parity Task 31: false by default, as Thetis. MoxDisplayController sets
    // it on the transmitting pan; while keyed a change swaps the pan between
    // the transmit view and the receiver's (the controller moves the source
    // and the bins, this the span), and resets the peaks.
    if (m_displayDuplex == on) {
        return;
    }
    m_displayDuplex = on;
    invalidateImdMeasurement();
    if (m_moxOverlay) {
        resetPeaksForDuplexChange();
        const bool spanWasLoaded = m_txSpanLoaded;
        if (on && m_txSpanLoaded) {
            restoreReceiveSpan();
        } else if (!on && !m_txSpanLoaded) {
            loadTransmitSpan();
        }
        if (m_remoteSpectrum && spanWasLoaded != m_txSpanLoaded) {
            // As at the rise and the fall: the last trace belongs to the
            // other axis.
            m_renderedPixels.clear();
            m_undentedPixels.clear();
            m_visibleBinCount = 0;
            m_hasNewSpectrum = true;
        }
    }
    markOverlayDirty();
    update();
}

// From Thetis display.cs:4840 [v2.10.3.13]:
// Upstream tags preserved: //MW0LGE (from cited upstream lines) [v2.10.3.15]
//   if (!local_mox) fOffset += rx1_preamp_offset;
// The RX cal offset is only added in RX mode; during TX, the TX path uses
// its own calibration. Parity Task 31: the TX ATT offset is added keyed
// with DUP on (displayCalOffsetDb); MainWindow feeds it from
// StepAttenuatorController::txAttenuatorOffsetDb.
void SpectrumWidget::setTxAttenuatorOffsetDb(float offsetDb)
{
    if (m_txAttOffsetDb == offsetDb) {
        return;
    }
    m_txAttOffsetDb = offsetDb;
    if (m_moxOverlay) {
        // Parity Task 31: the keyed trace moves with it (DUP on).
        m_hasNewSpectrum = true;
        markOverlayDirty();  // only repaints while TX is active
        update();
    }
}

// From Thetis display.cs:2481 [v2.10.3.13]:
//   public static bool DrawTXFilter { ... }
// Enables the TX passband overlay on the spectrum during TX.
// 3G-8 already wired setShowTxFilterOnRxWaterfall for the waterfall side;
// this slot controls the spectrum-panel TX filter shadow.
void SpectrumWidget::setTxFilterVisible(bool on)
{
    if (m_txFilterVisible == on) {
        return;
    }
    m_txFilterVisible = on;
    markOverlayDirty();
}

// ---------------------------------------------------------------------------
// setTxFilterRange()
//
// Plan 4 D9 (Cluster E).  Stores the TX audio-Hz passband edges and triggers
// a panadapter overlay repaint.  Waterfall column repaint is MOX-gated at the
// call site (see drawTxFilterWaterfallColumn).
//
// Source: NereusSDR-original.  IQ-space conversion follows
//   deskhpsdr/transmitter.c:2136-2186 [@120188f]
// which is the same mapping used by TxChannel::applyTxFilterForMode
// (TxChannel.cpp:1047-1078).
// ---------------------------------------------------------------------------
void SpectrumWidget::setTxFilterRange(int audioLowHz, int audioHighHz)
{
    if (m_txFilterLow == audioLowHz && m_txFilterHigh == audioHighHz) {
        return;
    }
    m_txFilterLow  = audioLowHz;
    m_txFilterHigh = audioHighHz;
    markOverlayDirty();
    update();
}

// ---------------------------------------------------------------------------
// setTxMode()
//
// Plan 4 D9 (Cluster E).  Records the active DSP mode so drawTxFilterOverlay
// applies the correct IQ-space sign convention (USB positive, LSB
// negated+swapped, AM/FM/DSB symmetric).
// ---------------------------------------------------------------------------
void SpectrumWidget::setTxMode(DSPMode mode)
{
    if (m_txMode == mode) {
        return;
    }
    m_txMode = mode;
    if (m_txFilterVisible) {
        markOverlayDirty();
        update();
    }
}

// ---------------------------------------------------------------------------
// setTxVfoOffsetHz()
//
// Plan 4 D9 + post-merge Codex review fix.  Signed Hz offset added to m_vfoHz
// when computing the TX overlay position.  Tracks the slice's active XIT
// offset (xitEnabled ? xitHz : 0) so the orange band centers on the actual
// transmit frequency, not the RX VFO.  Wired from SliceModel xit signals
// in MainWindow::wireSliceToSpectrum.
// ---------------------------------------------------------------------------
void SpectrumWidget::setTxVfoOffsetHz(int offsetHz)
{
    if (m_txVfoOffsetHz == offsetHz) {
        return;
    }
    m_txVfoOffsetHz = offsetHz;
    if (m_txFilterVisible) {
        markOverlayDirty();
        update();
    }
}

// ---------------------------------------------------------------------------
// setTxFilterColor()
//
// Plan 4 D9b (Cluster F).  User-pickable TX passband overlay fill colour.
// Persists per-pan to DisplayTxFilterColor (AppSettings "#RRGGBBAA").
// ---------------------------------------------------------------------------
void SpectrumWidget::setTxFilterColor(const QColor& c)
{
    setSharedAppearanceColor(QStringLiteral("DisplayTxFilterColor"), c, &SpectrumWidget::m_txFilterColor);
}

// ---------------------------------------------------------------------------
// setRxFilterColor()
//
// Plan 4 D9b (Cluster F).  User-pickable RX passband overlay fill colour.
// Replaces the formerly hardcoded AetherSDR cyan at two fillRect sites.
// Persists per-pan to DisplayRxFilterColor (AppSettings "#RRGGBBAA").
// ---------------------------------------------------------------------------
void SpectrumWidget::setRxFilterColor(const QColor& c)
{
    setSharedAppearanceColor(QStringLiteral("DisplayRxFilterColor"), c, &SpectrumWidget::m_rxFilterColor);
}

// ---------------------------------------------------------------------------
// txAudioToIq()
//
// Converts audio-Hz passband [audioLow, audioHigh] to IQ-space signed offsets
// from the VFO center.  Matches TxChannel::applyTxFilterForMode exactly.
//
// Per deskhpsdr/transmitter.c:2136-2186 [@120188f] — tx_set_filter per-mode
// IQ-space sign convention.
// ---------------------------------------------------------------------------
std::pair<int,int> SpectrumWidget::txAudioToIq(int audioLow, int audioHigh,
                                                DSPMode mode) const
{
    // LSB family: bandpass sits below the carrier — negate and swap.
    auto isLsbFamily = [](DSPMode m) {
        return m == DSPMode::LSB || m == DSPMode::DIGL || m == DSPMode::CWL;
    };
    // Symmetric modes: equal sidebands around the carrier.
    auto isSymmetric = [](DSPMode m) {
        return m == DSPMode::AM  || m == DSPMode::SAM
            || m == DSPMode::DSB || m == DSPMode::FM
            || m == DSPMode::DRM;
    };

    int iqLow, iqHigh;
    if (isLsbFamily(mode)) {
        iqLow  = -audioHigh;
        iqHigh = -audioLow;
    } else if (isSymmetric(mode)) {
        iqLow  = -audioHigh;
        iqHigh = +audioHigh;
    } else {
        // USB family (USB / DIGU / CWU / SPEC / others): positive sideband.
        iqLow  = +audioLow;
        iqHigh = +audioHigh;
    }
    return {iqLow, iqHigh};
}

// ---------------------------------------------------------------------------
// TNF / notch overlay: setters, colour resolution, render
// (design sections 8.1 and 8.2).
//
// Geometry is AetherSDR's drawTnfMarkers ported unchanged
// (src/gui/SpectrumWidget.cpp:13503-13554 [@c6481cbf]).  The only two
// divergences are the ones the missing depth axis forces: the hatch spacing
// is fixed instead of depth-derived (upstream :13535) and the handle height
// is fixed instead of 8 + depthDb * 2 (upstream :13545).
//
// Colours are Thetis's, not AetherSDR's: upstream encodes permanent versus
// temporary in green/yellow and we have no permanence, while Thetis encodes
// exactly the four states we do have (display.cs:386-390 [v2.10.3.15]).
// ---------------------------------------------------------------------------

// From Thetis display.cs:389 [v2.10.3.15]: notch_active_colour = Color.Yellow.
static constexpr QRgb kNotchActiveColour = qRgb(0xFF, 0xFF, 0x00);
// From Thetis display.cs:390 [v2.10.3.15]: notch_inactive_colour = Color.Gray.
// System.Drawing.Color.Gray is #808080 while Qt::gray is #A0A0A4, so the
// literal is spelled out rather than reaching for the Qt global colour.
static constexpr QRgb kNotchInactiveColour = qRgb(0x80, 0x80, 0x80);
// From Thetis display.cs:387 [v2.10.3.15]: notch_tnf_off_colour = Color.Olive.
static constexpr QRgb kNotchTnfOffColour = qRgb(0x80, 0x80, 0x00);
// From Thetis display.cs:386 [v2.10.3.15]:
// notch_highlight_color = Color.Chartreuse.
static constexpr QRgb kNotchHighlightColour = qRgb(0x7F, 0xFF, 0x00);

// From Thetis display.cs:400-408 [v2.10.3.15]: every notch fill brush is
// changeAlpha(colour, 92); changeAlpha itself is display.cs:2939-2942.
static constexpr int kNotchFillAlpha = 92;

// Fixed, replacing AetherSDR's depth-derived
// (depthDb <= 1) ? 12 : (depthDb == 2 ? 8 : 5) at
// src/gui/SpectrumWidget.cpp:13535 [@c6481cbf].
static constexpr int kNotchHatchSpacingPx = 8;

// Fixed, replacing AetherSDR's 8 + depthDb * 2 at
// src/gui/SpectrumWidget.cpp:13545 [@c6481cbf].
static constexpr int kNotchHandleHeightPx = 10;

// From AetherSDR src/gui/SpectrumWidget.cpp:13547-13548 [@c6481cbf]:
// tri << QPoint(cx - 5, ...) << QPoint(cx + 5, ...).
static constexpr int kNotchHandleHalfWidthPx = 5;

// From AetherSDR src/gui/SpectrumWidget.cpp:13523 [@c6481cbf]:
// std::max(2, ...), so a sub-2-pixel notch stays grabbable.
static constexpr int kNotchMinHalfWidthPx = 2;

// From AetherSDR src/gui/SpectrumWidget.cpp:13551 [@c6481cbf]: the grab
// handle dims with the master flag as well as changing colour.
static constexpr int kNotchHandleAlphaOn  = 200;
static constexpr int kNotchHandleAlphaOff = 80;

// From AetherSDR src/gui/SpectrumWidget.cpp:13436-13440 [@c6481cbf]
void SpectrumWidget::setNotchMarkers(const QVector<NotchMarker>& markers)
{
    m_notchMarkers = markers;
    markOverlayDirty();
}

// From AetherSDR src/gui/SpectrumWidget.cpp:13497-13501 [@c6481cbf]
void SpectrumWidget::setNotchGlobalEnabled(bool on)
{
    m_notchGlobalEnabled = on;
    markOverlayDirty();
}

void SpectrumWidget::setNotchMinWidthHz(double hz)
{
    m_notchMinWidthHz = hz;
    markOverlayDirty();
}

// From Thetis display.cs:8691-8722 [v2.10.3.15]: handleNotches' brush
// selection, flattened to a colour because our pen and fill derive from one
// base (upstream keeps a Pen and a Brush per state and they never disagree).
QColor SpectrumWidget::notchColor(const NotchMarker& n) const
{
    // From Thetis display.cs:8710-8722 [v2.10.3.15]:
    //   //overide if highlighed  [original inline comment from display.cs:8710]
    // The highlight is applied AFTER the master-off branch upstream, so it
    // wins over every other state.  Guarded on a real id because both
    // selection members and a default-constructed marker share -1.
    if (n.id >= 0 && (n.id == m_selectedNotchId || n.id == m_hoveredNotchId)) {
        return QColor::fromRgb(kNotchHighlightColour);
    }

    // From Thetis display.cs:8704-8707 [v2.10.3.15]: master TNF off repaints
    // every marker olive rather than hiding it.
    if (!m_notchGlobalEnabled) {
        return QColor::fromRgb(kNotchTnfOffColour);
    }

    // From Thetis display.cs:8693-8702 [v2.10.3.15]
    return n.active ? QColor::fromRgb(kNotchActiveColour)
                    : QColor::fromRgb(kNotchInactiveColour);
}

// From AetherSDR src/gui/SpectrumWidget.cpp:13503-13554 [@c6481cbf]
void SpectrumWidget::drawNotchMarkers(QPainter& p, const QRect& specRect)
{
    if (m_notchMarkers.isEmpty()) {
        return;
    }

    // From AetherSDR src/gui/SpectrumWidget.cpp:13507-13519 [@c6481cbf]:
    // the drawDepthHatch lambda, renamed because the depth argument is gone.
    const auto drawHatch = [&](const QRect& rect, const QColor& colour,
                               int left, int right, int spacing) {
        if (rect.isEmpty()) {
            return;
        }
        p.save();
        p.setClipRect(rect);
        p.setPen(QPen(colour, 1));
        const int height = rect.height();
        for (int x = left - height; x < right; x += spacing) {
            p.drawLine(x, rect.bottom(), x + height, rect.top());
        }
        p.restore();
    };

    for (const NotchMarker& n : m_notchMarkers) {
        // NereusSDR coordinate mapping: hzToX(double hz, QRect) takes Hz.
        // AetherSDR upstream uses mhzToX(freqMhz) at :13522-13523; multiply
        // by 1e6, exactly as drawSpotMarkers already does.
        const double centreHz = n.freqMhz * 1.0e6;
        const int cx    = hzToX(centreHz, specRect);
        const int halfW = std::max(kNotchMinHalfWidthPx,
                                   hzToX(centreHz + n.widthHz / 2.0, specRect) - cx);
        const int left  = cx - halfW;
        const int right = cx + halfW;

        // From AetherSDR src/gui/SpectrumWidget.cpp:13527-13528 [@c6481cbf]
        // Skip if fully off-screen
        if (right < 0 || left > width()) {
            continue;
        }

        const QColor base = notchColor(n);
        QColor fill(base);
        fill.setAlpha(kNotchFillAlpha);

        const QRect notchRect(left, specRect.top(), right - left, specRect.height());
        p.fillRect(notchRect, fill);
        drawHatch(notchRect, base, left, right, kNotchHatchSpacingPx);

        // From AetherSDR src/gui/SpectrumWidget.cpp:13538-13542 [@c6481cbf]
        // Edge lines
        p.setPen(QPen(base, 1, Qt::SolidLine));
        p.drawLine(left,  specRect.top(), left,  specRect.bottom());
        p.drawLine(right, specRect.top(), right, specRect.bottom());

        // From AetherSDR src/gui/SpectrumWidget.cpp:13544-13552 [@c6481cbf]
        // Center triangle (grab handle) at top of spectrum
        QPolygon tri;
        tri << QPoint(cx - kNotchHandleHalfWidthPx, specRect.top())
            << QPoint(cx + kNotchHandleHalfWidthPx, specRect.top())
            << QPoint(cx, specRect.top() + kNotchHandleHeightPx);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(base.red(), base.green(), base.blue(),
                          m_notchGlobalEnabled ? kNotchHandleAlphaOn
                                               : kNotchHandleAlphaOff));
        p.drawPolygon(tri);
    }

    p.setBrush(Qt::NoBrush);
    p.setPen(Qt::NoPen);
}

// ---------------------------------------------------------------------------
// drawTxFilterOverlay()
//
// ---------------------------------------------------------------------------
// Spot overlay setter + render + cluster popup (Phase 3J-2 Task E1).
// Port of AetherSDR src/gui/SpectrumWidget.cpp:4303-4672 [@0cd4559].
// Algorithm preserved verbatim. NereusSDR divergences are local to the
// coordinate helpers (NereusSDR uses hzToX(double hz, QRect) over Hz-units
// and m_centerHz / m_bandwidthHz; AetherSDR's mhzToX(mhz) uses MHz units
// and m_centerMhz / m_bandwidthMhz). Visibility test and tick / label /
// cluster geometry mirror upstream byte-for-byte.
// ---------------------------------------------------------------------------

// From AetherSDR src/gui/SpectrumWidget.cpp:4303-4307 [@0cd4559]
// Repaint guard added per AetherSDR [@a173272d] PR #2474.
// From AetherSDR src/gui/SpectrumWidget.cpp:15378-15383 [@1e0718ad]: a
// visual change marks the overlay dirty. The GPU path draws the spot labels
// into its cached static overlay; update() alone left them stale until
// something else invalidated it.
void SpectrumWidget::setSpotMarkers(const QVector<SpotMarker>& markers)
{
    const bool visualChange = !spotMarkersVisuallyEqual(m_spotMarkers, markers);
    m_spotMarkers = markers;
    if (!visualChange) {
        return;
    }
    markOverlayDirty();
}

// Phase 3J-2 + 3R M2: refresh every Spot Display knob from AppSettings.
// The producer side lives on SpotHubDialog F4 (buildDisplayTab,
// SpotHubDialog.cpp:1619-2010); every knob change writes to AppSettings
// and emits settingsChanged. MainWindow::openSpotHub wires that signal
// to this method so the live overlay tracks the dialog. Defaults
// duplicate the F4 read-side at SpotHubDialog.cpp:1714-1730.
//
// NereusSDR-original. AetherSDR splits these reads across a freestanding
// SpotSettingsDialog and a refreshSpots() lambda on MainWindow; the
// NereusSDR shape collapses both into a single helper on the consumer
// widget, called once on construction (when MainWindow wires the panel)
// and again whenever the dialog raises settingsChanged.
void SpectrumWidget::loadSpotDisplaySettings()
{
    auto& s = AppSettings::instance();
    setShowSpots(
        s.value(QStringLiteral("IsSpotsEnabled"),
                QStringLiteral("True")).toString() == QStringLiteral("True"));
    setSpotFontSize(s.value(QStringLiteral("SpotFontSize"), 16).toInt());
    setSpotMaxLevels(s.value(QStringLiteral("SpotsMaxLevel"), 3).toInt());
    setSpotStartPct(
        s.value(QStringLiteral("SpotsStartingHeightPercentage"), 50).toInt());
    setSpotOverrideColors(
        s.value(QStringLiteral("IsSpotsOverrideColorsEnabled"),
                QStringLiteral("False")).toString()
            == QStringLiteral("True"));
    setSpotOverrideBg(
        s.value(QStringLiteral("IsSpotsOverrideBackgroundColorsEnabled"),
                QStringLiteral("True")).toString()
            == QStringLiteral("True"));
    setSpotColor(QColor(
        s.value(QStringLiteral("SpotsOverrideColor"),
                QStringLiteral("#FFFF00")).toString()));
    setSpotBgColor(QColor(
        s.value(QStringLiteral("SpotsOverrideBgColor"),
                QStringLiteral("#000000")).toString()));
    setSpotBgOpacity(
        s.value(QStringLiteral("SpotsBackgroundOpacity"), 48).toInt());

    // 2026-05-12 bench fix (Gap #7).  Pull per-source panadapter
    // visibility from AppSettings.  Default True (visible) so a fresh
    // install or pre-Phase-3J-2 settings file keeps showing all
    // sources.  Keys match the source strings the per-source spot
    // adapters in RadioModel stamp into SpotData::source.
    static const QStringList kSpotSources = {
        QStringLiteral("Cluster"),       QStringLiteral("RBN"),
        QStringLiteral("WSJT-X"),        QStringLiteral("SpotCollector"),
        QStringLiteral("POTA"),          QStringLiteral("FreeDV"),
        QStringLiteral("PSK"),
    };
    for (const QString& source : kSpotSources) {
        const QString key = QStringLiteral("SpotSourceVisible/") + source;
        const bool visible =
            s.value(key, QStringLiteral("True")).toString()
            == QStringLiteral("True");
        setSpotSourceVisible(source, visible);
    }
    // The spot labels are in the GPU path's static overlay.
    markOverlayDirty();
}

// From AetherSDR src/gui/SpectrumWidget.cpp:4497-4633 [@0cd4559]
void SpectrumWidget::drawSpotMarkers(QPainter& p, const QRect& specRect)
{
    if (m_spotMarkers.isEmpty()) {
        m_spotClickRects.clear();
        m_spotClusters.clear();
        return;
    }

    QFont spotFont = WorkspacePreview::readableFont(p.font(), p.device());
    spotFont.setPixelSize(WorkspacePreview::readableTextPixelSize(m_spotFontSize));
    spotFont.setBold(true);
    p.setFont(spotFont);
    const QFontMetrics fm(spotFont, p.device());

    // Starting Y position based on percentage setting
    const int startY = specRect.top() + specRect.height() * m_spotStartPct / 100;
    const int th = fm.height() + 2;
    const int maxBottom = startY + th * m_spotMaxLevels;

    // Track label positions to avoid overlap and for click detection
    QVector<QRect> placed;
    m_spotClickRects.clear();
    m_spotClusters.clear();

    // Track which spots overflow (can't be placed within max levels)
    // Key: x pixel position (quantized to label width), Value: list of overflowed spots
    QMap<int, QVector<SpotMarker>> overflowGroups;
    constexpr int ClusterBinWidth = 40;  // pixels — spots within this range cluster together

    // Phase 3J-1 closeout follow-up (2026-05-12): one-shot diagnostic
    // log so the bench operator can verify the per-source mask state
    // matches the spots being rendered.  Logs once per second of
    // unique state to avoid spamming the log file.  The mask check
    // is otherwise unchanged: missing key in m_spotSourceVisible
    // defaults to visible (true); explicit `false` value hides.
    static qint64 s_lastSpotMaskLogMs = 0;
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    if (!m_spotMarkers.isEmpty() && nowMs - s_lastSpotMaskLogMs > 1000) {
        QStringList parts;
        for (auto it = m_spotSourceVisible.constBegin();
             it != m_spotSourceVisible.constEnd(); ++it) {
            parts << QString("%1=%2").arg(it.key())
                                     .arg(it.value() ? "T" : "F");
        }
        QStringList sources;
        for (const auto& s : m_spotMarkers) {
            if (!s.source.isEmpty() && !sources.contains(s.source)) {
                sources << s.source;
            }
        }
        // qCInfo so the bench log captures it (lcSpectrum defaults to
        // QtInfoMsg; qCDebug would be suppressed).  Throttled to once
        // per second of unique state so it doesn't spam mid-tune.
        qCInfo(lcSpectrum) << "drawSpotMarkers: mask=" << parts
                           << "spot.sources=" << sources
                           << "total=" << m_spotMarkers.size();
        s_lastSpotMaskLogMs = nowMs;
    }

    for (const auto& spot : m_spotMarkers) {
        // 2026-05-12 bench fix (Gap #7).  Per-source panadapter
        // visibility mask.  Missing key in m_spotSourceVisible defaults
        // to visible, so untouched sources keep the prior behaviour;
        // an explicit `false` value hides this marker entirely (no
        // label, no tick line, no hit-rect).  SpotHubDialog Display
        // tab drives this.
        if (!m_spotSourceVisible.value(spot.source, true)) {
            continue;
        }

        // NereusSDR coordinate mapping: hzToX(double hz, QRect) takes Hz.
        // AetherSDR upstream uses mhzToX(spot.freqMhz). Multiply by 1e6.
        const int x = hzToX(spot.freqMhz * 1.0e6, specRect);
        if (x < 0 || x > width()) continue;

        // Color priority: override → DXCC → spot-provided → default cyan
        QColor col(0x00, 0xb4, 0xd8);  // default cyan
        if (m_spotOverrideColors) {
            col = m_spotColor;
        } else if (spot.dxccColor.isValid()) {
            col = spot.dxccColor;
        } else if (!spot.color.isEmpty() && spot.color.startsWith('#')) {
            QColor parsed(spot.color);
            if (parsed.isValid()) col = parsed;
        }

        // Draw callsign label
        const QString label = spot.callsign;
        const int tw = fm.horizontalAdvance(label) + 6;

        // Start at configured position, nudge down to avoid overlap.
        // Re-scan from the start after each nudge to handle cases where
        // nudging past label A lands on top of label B.
        QRect labelRect(x - tw / 2, startY, tw, th);
        bool collision = true;
        while (collision) {
            collision = false;
            for (const auto& r : placed) {
                if (labelRect.intersects(r)) {
                    labelRect.moveTop(r.bottom() + 1);
                    collision = true;
                    break;
                }
            }
        }
        // Overflow — collect for cluster badge
        if (labelRect.bottom() > maxBottom) {
            int bin = x / ClusterBinWidth;
            overflowGroups[bin].append(spot);
            continue;
        }

        // Draw vertical tick line from bottom of spectrum up to the label
        p.setPen(QPen(QColor(col.red(), col.green(), col.blue(), 120), 1, Qt::DotLine));
        p.drawLine(x, specRect.bottom(), x, labelRect.bottom());

        placed.append(labelRect);
        int mIdx = static_cast<int>(&spot - &m_spotMarkers[0]);
        m_spotClickRects.append({labelRect, spot.freqMhz, mIdx});

        // Background pill — only draw when override background is enabled (#768)
        if (m_spotOverrideBg) {
            int bgAlpha = m_spotBgOpacity * 255 / 100;
            QColor bgCol = m_spotBgColor;
            bgCol.setAlpha(bgAlpha);
            p.setPen(Qt::NoPen);
            p.setBrush(bgCol);
            p.drawRoundedRect(labelRect, 3, 3);
        }

        // 2026-05-12 bench fix (Gap #6 follow-on — Spot List hover halo).
        // When the user is hovering the matching row in the Spot List
        // table, SpotHubDialog calls setHoverSpotIndexExternal(idx) on
        // this widget.  Draw a bright outline so the user can map the
        // table row to the spectrum overlay at a glance.  The halo is
        // intentionally drawn AFTER the bg pill but BEFORE the text so
        // the callsign stays on top.
        if (spot.index >= 0 && spot.index == m_hoverSpotIndexExternal) {
            QColor halo(0xff, 0xff, 0x00, 220);  // bright yellow
            p.setPen(QPen(halo, 2));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(labelRect.adjusted(-2, -2, 2, 2), 4, 4);
        }

        // Text
        p.setPen(col);
        p.drawText(labelRect, Qt::AlignCenter, label);
    }

    // Draw cluster badges for overflow groups
    if (!overflowGroups.isEmpty()) {
        QFont badgeFont = spotFont;
        badgeFont.setPixelSize(WorkspacePreview::readableTextPixelSize(m_spotFontSize - 2));
        p.setFont(badgeFont);
        const QFontMetrics bfm(badgeFont, p.device());

        for (auto it = overflowGroups.constBegin(); it != overflowGroups.constEnd(); ++it) {
            const auto& spots = it.value();
            if (spots.isEmpty()) continue;

            // Position badge at average x of the group, at maxBottom
            int avgX = 0;
            for (const auto& s : spots) {
                avgX += hzToX(s.freqMhz * 1.0e6, specRect);
            }
            avgX /= spots.size();

            const QString badgeText = QString("+%1").arg(spots.size());
            const int bw = bfm.horizontalAdvance(badgeText) + 10;
            QRect badgeRect(avgX - bw / 2, maxBottom + 2, bw, th);

            // Nudge horizontally to avoid overlapping other badges/labels
            for (const auto& r : placed) {
                if (badgeRect.intersects(r)) {
                    badgeRect.moveLeft(r.right() + 3);
                }
            }
            placed.append(badgeRect);

            // Draw badge with distinct style
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x30, 0x50, 0x70, 200));
            p.drawRoundedRect(badgeRect, 3, 3);

            p.setPen(QColor(0xff, 0xc0, 0x40));  // amber text
            p.drawText(badgeRect, Qt::AlignCenter, badgeText);

            // Store for click detection
            SpotCluster cluster;
            cluster.rect = badgeRect;
            cluster.spots = spots;
            m_spotClusters.append(cluster);
        }

        p.setFont(spotFont);  // restore spot font
    }

    p.setFont(WorkspacePreview::readableFont(QFont(), p.device()));  // restore default
}

// From AetherSDR src/gui/SpectrumWidget.cpp:4635-4672 [@0cd4559]
void SpectrumWidget::showSpotClusterPopup(const SpotCluster& cluster, const QPoint& globalPos)
{
    auto* menu = new QMenu(this);
    menu->setStyleSheet(
        "QMenu {"
        "  background: #0f0f1a;"
        "  border: 1px solid #305070;"
        "  padding: 4px;"
        "}"
        "QMenu::item {"
        "  color: #c8d8e8;"
        "  padding: 4px 12px;"
        "  font-size: 12px;"
        "}"
        "QMenu::item:selected {"
        "  background: #1a3a5a;"
        "  color: #00b4d8;"
        "}");

    for (const auto& spot : cluster.spots) {
        QString text = QString("%1  %2 kHz")
            .arg(spot.callsign, -10)
            .arg(spot.freqMhz * 1000.0, 0, 'f', 1);
        if (!spot.mode.isEmpty()) {
            text += "  " + spot.mode;
        }
        auto* action = menu->addAction(text);
        connect(action, &QAction::triggered, this, [this, spot] {
            // NereusSDR signal contract: frequencyClicked(double hz).
            // AetherSDR emits MHz; multiply by 1e6 to match the Hz signature.
            const double freqHz = spot.freqMhz * 1.0e6;
            // Rotor control plan Task 8: through tuneToSpot, for auto-turn.
            tuneToSpot(freqHz, spot.callsign, spot.bearingDeg, spot.index);
            if (spot.source == "Memory") {
                emit spotTriggered(spot.index);
            }
        });
    }

    menu->popup(globalPos);
    // QMenu self-deletes on close with WA_DeleteOnClose
    menu->setAttribute(Qt::WA_DeleteOnClose);
}

// ---------------------------------------------------------------------------
// Roundtable room tags (Roundtable plan Task 14, design 11.2 Panadapter
// tags, U4, U7, U8, U10). NereusSDR-original; the look is the mockup's
// (docs/architecture/reporter-brainstorm/mockups/board.html, .rt-tag and
// .rt-fold): a 22 px tag 8 px above the band plan, a 1 px border in the
// state color, the glyph, the talker in bold 11 px and the member count.
// ---------------------------------------------------------------------------
namespace {

constexpr int kRoundtableTagHeight = 22;
constexpr int kRoundtableTagFootGap = 8;      // tag bottom to band plan top
constexpr int kRoundtableTagGap = 4;          // between tags and from the edges
constexpr int kRoundtableTagMinWidth = 56;
constexpr int kRoundtableTagMaxWidth = 128;
constexpr int kRoundtableCardTopGap = 2;      // card top limit, under the pan's top edge
constexpr int kRoundtableTagNameLine = 16;    // each name under a double's head
constexpr int kRoundtableTagNameIndent = 14;  // a double's names, past the glyph
constexpr int kRoundtableTagNames = 2;        // a double names up to two (D20)
constexpr int kRoundtableDetailsDialGap = 8;  // the details' left edge off the dial, with no line drawn
constexpr int kRoundtableTagLineGap = 6;      // .rct--line gap: a double's word, names and count
constexpr int kRoundtableLineKeepOut = 4;     // tags keep this clear each side of your line
constexpr int kRoundtableTagPadLeft = 6;
constexpr int kRoundtableTagPadRight = 7;
constexpr int kRoundtableTagInnerGap = 5;     // glyph to text
constexpr qreal kRoundtableGlyphSize = 9.0;
constexpr int kRoundtableFoldStackStep = 6;   // stacked glyphs overlap 3 px
constexpr int kRoundtableFoldStackMax = 3;
constexpr int kRoundtableTagWidthCacheMax = 512;

// How many of a double's names its tag shows, side by side after the word.
int roundtableTagNames(const RoundtableTag& tag)
{
    return tag.state == static_cast<int>(RoundtableGlyph::Doubled)
        ? std::min(kRoundtableTagNames, static_cast<int>(tag.keyed.size())) : 0;
}

bool roundtableTagsEqual(const QList<RoundtableTag>& a, const QList<RoundtableTag>& b)
{
    if (a.size() != b.size()) {
        return false;
    }
    for (qsizetype i = 0; i < a.size(); ++i) {
        const RoundtableTag& x = a.at(i);
        const RoundtableTag& y = b.at(i);
        if (x.roomId != y.roomId || x.hz != y.hz || x.state != y.state || x.label != y.label
            || x.members != y.members || x.mine != y.mine || x.active != y.active || x.mentionsMe != y.mentionsMe
            || x.stations != y.stations || x.keyed != y.keyed || x.reportLines != y.reportLines
            || x.mergedHz != y.mergedHz) {
            return false;
        }
    }
    return true;
}

bool roundtableCardRowsEqual(const QVector<RoundtableCardRow>& a, const QVector<RoundtableCardRow>& b)
{
    if (a.size() != b.size()) {
        return false;
    }
    for (qsizetype i = 0; i < a.size(); ++i) {
        const RoundtableCardRow& x = a.at(i);
        const RoundtableCardRow& y = b.at(i);
        if (x.call != y.call || x.dbm != y.dbm || x.ageMs != y.ageMs || x.you != y.you || x.old != y.old
            || x.peakDbm != y.peakDbm || x.hasPeak != y.hasPeak || x.reported != y.reported || x.id != y.id) {
            return false;
        }
    }
    return true;
}

bool roundtableCardsEqual(const RoundtableCardModel& a, const RoundtableCardModel& b)
{
    return a.kind == b.kind && a.hz == b.hz && a.liveHz == b.liveHz && a.keyed == b.keyed && a.keyedYou == b.keyedYou
        && a.clockMs == b.clockMs && a.endedAgoMs == b.endedAgoMs && a.frozen == b.frozen && a.note == b.note
        && roundtableCardRowsEqual(a.rows, b.rows);
}

// Beside a frequency tag's name, "+N" for the others there (D20). A legacy
// room's tag keeps its member count.
QString roundtableTagCountText(const RoundtableTag& tag)
{
    if (tag.stations.isEmpty()) {
        return QString::number(tag.members);
    }
    return tag.members > 1 ? QStringLiteral("+%1").arg(tag.members - 1) : QString();
}

int roundtableTagNameLines(const RoundtableTag& tag)
{
    return tag.state == static_cast<int>(RoundtableGlyph::Doubled)
        ? std::min(kRoundtableTagNames, static_cast<int>(tag.keyed.size())) : 0;
}

QColor roundtableTagBorder(int glyph)
{
    // The mockup's quiet border is darker than its glyph.
    if (static_cast<RoundtableGlyph>(glyph) == RoundtableGlyph::Quiet) {
        return QColor(0x60, 0x60, 0x66);
    }
    return roundtableGlyphColor(glyph);
}

QFont roundtableTagFont(const QPaintDevice* device, int pixels, int weight)
{
    QFont font = WorkspacePreview::readableFont(QFont(), device);
    font.setPixelSize(WorkspacePreview::readableTextPixelSize(pixels));
    font.setWeight(static_cast<QFont::Weight>(weight));
    return font;
}

// The words a tag may name while its stations stay: its own label and each of
// its stations' callsigns. A tag is as wide as the widest of them, so a key or
// an unkey there renames it in place and moves no neighbor.
QStringList roundtableTagLabelChoices(const RoundtableTag& tag)
{
    QStringList choices{tag.label};
    for (const QJsonValue& value : tag.stations) {
        const QJsonObject station = value.toObject();
        const QString call = station.value(QStringLiteral("callsign")).toString();
        const int nth = station.value(QStringLiteral("nth")).toInt(1);
        const QString label = nth > 1 ? QStringLiteral("%1 (%2)").arg(call).arg(nth) : call;
        if (!label.isEmpty() && !choices.contains(label)) {
            choices.append(label);
        }
    }
    return choices;
}

QString roundtableFoldWho(const RoundtableTag& tag)
{
    if (static_cast<RoundtableGlyph>(tag.state) == RoundtableGlyph::Unknown) {
        return QStringLiteral("Unknown talker");
    }
    return tag.label;
}

} // namespace

void SpectrumWidget::setRoundtableTags(const QList<RoundtableTag>& tags, RoundtableTagDisplay display)
{
    if (display == m_roundtableTagDisplay && roundtableTagsEqual(tags, m_roundtableTags)) {
        return;
    }
    m_roundtableTags = tags;
    m_roundtablePanTags = roundtableMergeDoubleTags(tags);
    m_roundtableTagsMeasured = false;
    m_roundtableTagDisplay = display;
    ++m_roundtableTagContentSerial;
    // The child repaints the tags. The spectrum frame is left alone.
    refreshRoundtableTagLayer();
    announceRoundtableStripLine();
}

// Each tag is as wide as its own text (D20) at its widest station's callsign,
// within the bound. A paint with
// nothing new measures nothing; new tags measure only text not yet seen.
void SpectrumWidget::measureRoundtableTags(const QFont& labelFont, const QFont& countFont, const QPaintDevice* device)
{
    const bool fontChanged = labelFont != m_roundtableTagMeasuredFont;
    if (m_roundtableTagsMeasured && !fontChanged) {
        return;
    }
    if (fontChanged || m_roundtableTagWidths.size() > kRoundtableTagWidthCacheMax) {
        m_roundtableTagWidths.clear();
    }
    m_roundtableTagMeasuredFont = labelFont;
    const QFontMetrics labelMetrics(labelFont, device);
    const QFontMetrics countMetrics(countFont, device);
    const int fixed = 2 + kRoundtableTagPadLeft + static_cast<int>(kRoundtableGlyphSize)
        + kRoundtableTagInnerGap + kRoundtableTagPadRight;
    for (RoundtableTag& tag : m_roundtablePanTags) {
        const QString count = roundtableTagCountText(tag);
        const int names = roundtableTagNames(tag);
        // A double names who is on it; any other tag takes room for any of its stations.
        const QStringList choices = names > 0 ? QStringList{tag.label} : roundtableTagLabelChoices(tag);
        QString key = choices.join(QChar(0x1e)) + QChar(0x1f) + count;
        for (int k = 0; k < names; ++k) {
            key += QChar(0x1f) + tag.keyed.at(k);
        }
        auto found = m_roundtableTagWidths.constFind(key);
        if (found == m_roundtableTagWidths.constEnd()) {
            int labelWidth = 0;
            for (const QString& choice : choices) {
                labelWidth = std::max(labelWidth, labelMetrics.horizontalAdvance(choice));
            }
            // 2 px over: advances round, and a name must not elide at its own width.
            int width = fixed + labelWidth + 2;
            if (names == 0 && !count.isEmpty()) {
                width += labelMetrics.horizontalAdvance(QLatin1Char(' ')) + countMetrics.horizontalAdvance(count);
            }
            for (int k = 0; k < names; ++k) {
                width = std::max(width, 2 + kRoundtableTagPadLeft + kRoundtableTagNameIndent
                                            + labelMetrics.horizontalAdvance(tag.keyed.at(k))
                                            + kRoundtableTagPadRight + 2);
            }
            found = m_roundtableTagWidths.insert(key, std::min(width, kRoundtableTagMaxWidth));
        }
        tag.width = found.value();
    }
    // A fold: its stacked glyphs and a two digit +N.
    const int stack = 1 + 5 + static_cast<int>(kRoundtableGlyphSize)
        + (kRoundtableFoldStackMax - 1) * kRoundtableFoldStackStep + 4;
    m_roundtableFoldWidth = std::max(kRoundtableTagMinWidth, stack + labelMetrics.horizontalAdvance(QStringLiteral("+99"))
                                                                 + kRoundtableTagPadRight + 1);
    m_roundtableTagsMeasured = true;
}

void SpectrumWidget::setRoundtableCard(const RoundtableCardModel& card, const QString& roomId)
{
    const QString format = AppSettings::instance()
        .value(QStringLiteral("Roundtable/SignalFormat"), QStringLiteral("dBm")).toString();
    if (roomId == m_roundtableCardRoom && format == m_roundtableCardFormat
        && roundtableCardsEqual(card, m_roundtableCard)) {
        return;
    }
    // Values redraw in place; only structure places the line again (D14).
    const bool sameShape = roomId == m_roundtableCardRoom && format == m_roundtableCardFormat
        && roundtableCardSameStructure(card, m_roundtableCard);
    if (!sameShape) {
        m_roundtableStripLinePlacedValid = false;
    }
    m_roundtableCard = card;
    m_roundtableCardRoom = roomId;
    m_roundtableCardFormat = format;
    // As a tag: values update in the child, never in the static overlay (D14),
    // and a value-only change repaints no more than the line.
    if (sameShape && m_roundtableTagLayer && m_roundtableStripLinePlacedValid
        && !m_roundtableStripLineDrawn.line.isNull()) {
        m_roundtableTagLayer->update(m_roundtableStripLineDrawn.line.adjusted(-1, -1, 1, 1));
        return;
    }
    ++m_roundtableTagContentSerial;
    refreshRoundtableTagLayer();
    announceRoundtableStripLine();
}

void SpectrumWidget::announceRoundtableStripLine()
{
    // The line placed now, before the paint: open details move with it in the
    // same pass, not a frame after it (strip design 5).
    const QRect line = roundtableStripLineNow().line;
    if (line != m_roundtableStripLineAnnounced) {
        m_roundtableStripLineAnnounced = line;
        emit roundtableInspectorSpotChanged();
    }
}

const QPaintDevice* SpectrumWidget::roundtableTagDevice() const
{
    // The tag child when there is one (GPU builds), else this widget (CPU
    // builds paint the tags in paintEvent): the device the tags and your line
    // are measured and drawn in, so placing the line outside paint uses the
    // same font metrics as the paint.
    if (m_roundtableTagLayer) {
        return m_roundtableTagLayer;
    }
    return this;
}

RoundtableStripLinePlacement SpectrumWidget::roundtableStripLineNow() const
{
    const QRect strip = spectrumLayout().roundtableStrip;
    const QRect specRect = spectrumLayout().spectrum;
    const bool wantsLine = m_roundtableCard.kind != RoundtableCardModel::Kind::Quiet || !m_roundtableCard.note.isEmpty();
    if (!wantsLine || m_roundtableTagDisplay == RoundtableTagDisplay::Hidden || strip.isEmpty() || m_bandwidthHz <= 0.0
        || specRect.width() <= 0) {
        return {};
    }
    const int dialX = hzToX(static_cast<double>(m_roundtableCard.hz), specRect);
    if (dialX < specRect.left() || dialX > specRect.right()) {
        return {};
    }
    // The flag whose dial this is says which side it hangs on.
    bool flipped = false;
    double nearest = -1.0;
    for (const VfoWidget* vfo : std::as_const(m_vfoWidgets)) {
        const double off = std::abs(vfo->frequency() - static_cast<double>(m_roundtableCard.hz));
        if (nearest < 0.0 || off < nearest) {
            nearest = off;
            flipped = vfo->geometry().center().x() < dialX;
        }
    }
    // The flag hanging into the strip nearest the dial sends the line to
    // the dial's other side, when at least its head fits there.
    RoundtableStripLineSide side = RoundtableStripLineSide::Either;
    int nearestFlag = -1;
    for (const QRect& rect : m_receiverFlagRegion) {
        if (rect.top() > strip.bottom() || rect.bottom() < strip.top()) {
            continue;
        }
        const int off = std::min(std::abs(rect.left() - dialX), std::abs(rect.right() - dialX));
        if (nearestFlag < 0 || off < nearestFlag) {
            nearestFlag = off;
            side = rect.center().x() < dialX ? RoundtableStripLineSide::Right : RoundtableStripLineSide::Left;
        }
    }
    // The line's text size, which a workspace text size changes. Placed in the
    // fonts of the device the tags draw into, as layoutAndDrawRoundtableTags
    // measures and paints them.
    const QPaintDevice* const device = roundtableTagDevice();
    const QFont lineFont = roundtableTagFont(device, 12, QFont::Bold);
    const qsizetype places = m_roundtableCard.rows.size();
    const bool reasons = strip != m_roundtableStripLinePlacedStrip || dialX != m_roundtableStripLinePlacedDialX
        || flipped != m_roundtableStripLinePlacedFlipped || side != m_roundtableStripLinePlacedSide
        || lineFont != m_roundtableStripLinePlacedFont || places != m_roundtableStripLinePlacedPlaces;
    if (m_roundtableStripLinePlacedValid && !reasons) {
        return m_roundtableStripLinePlaced;
    }
    const RoundtableStripLineSide held = m_roundtableStripLineHeldSide;
    RoundtableStripLinePlacement placed;
    if (side == RoundtableStripLineSide::Either && held != RoundtableStripLineSide::Either && !reasons) {
        // Only the data changed: the line keeps its side, whatever its width.
        placed = placeRoundtableStripLine(m_roundtableCard, strip, dialX, flipped, m_roundtableCardFormat, device, held);
    }
    if (placed.line.isNull()) {
        // A tune, zoom, resize, flag or station change: the side it sits on
        // stays when the whole line still fits there.
        placed = placeRoundtableStripLine(m_roundtableCard, strip, dialX, flipped, m_roundtableCardFormat, device, side,
                                          held);
    }
    if (placed.line.isNull() && side != RoundtableStripLineSide::Either) {
        // Not even the head fits there: the rule as without the flag.
        placed = placeRoundtableStripLine(m_roundtableCard, strip, dialX, flipped, m_roundtableCardFormat, device,
                                          RoundtableStripLineSide::Either, held);
    }
    if (!placed.line.isNull()) {
        m_roundtableStripLineHeldSide = roundtableStripLineSideOf(placed, dialX);
    }
    m_roundtableStripLinePlaced = placed;
    m_roundtableStripLinePlacedStrip = strip;
    m_roundtableStripLinePlacedDialX = dialX;
    m_roundtableStripLinePlacedFlipped = flipped;
    m_roundtableStripLinePlacedSide = side;
    m_roundtableStripLinePlacedFont = lineFont;
    m_roundtableStripLinePlacedPlaces = places;
    m_roundtableStripLinePlacedValid = true;
    ++m_roundtableCardPlacements;
    return placed;
}

namespace {
// How far a tag's drawing reaches past its hit rect: the viewed outline is
// 2 px out with a 2 px pen.
constexpr int kRoundtableTagPaintMargin = 3;

bool roundtableTagHitsSamePlaces(const QList<SpectrumWidget::RoundtableTagHit>& a,
                                 const QList<SpectrumWidget::RoundtableTagHit>& b)
{
    if (a.size() != b.size()) {
        return false;
    }
    for (qsizetype i = 0; i < a.size(); ++i) {
        const SpectrumWidget::RoundtableTagHit& x = a.at(i);
        const SpectrumWidget::RoundtableTagHit& y = b.at(i);
        if (x.rect != y.rect || x.kind != y.kind || x.folded != y.folded || x.hz != y.hz
            || x.roomIds != y.roomIds) {
            return false;
        }
    }
    return true;
}
} // namespace

void SpectrumWidget::refreshRoundtableTagLayer()
{
    // What the child last showed, taken before the announce below: placing
    // your line there already records its new font, and a font change alone
    // must still count as a restyle.
    const QList<RoundtableTagHit> before = m_roundtableTagHits;
    const QFont tagFontBefore = m_roundtableTagMeasuredFont;
    const QFont lineFontBefore = m_roundtableStripLinePlacedFont;
    // Said before the layout below: open details move with your line in this
    // pass, not on a queued signal from the layout's own watch.
    announceRoundtableStripLine();
    if (!m_roundtableTagLayer) {
        // CPU builds paint tags in paintEvent. With no incoming FFT there
        // is no other frame to reveal a changed, hidden or aged tag.
        update();
        return;
    }
    // Lay the tags out as the child will paint them, without painting: a
    // whole-child update copies the whole window with the next GPU frame (D6),
    // so the child repaints only where a tag or your line was or now is.
    layoutAndDrawRoundtableTags(nullptr, m_roundtableTagLayer, spectrumLayout().spectrum);
    if (m_roundtableTagHits.isEmpty()) {
        m_roundtableTagShownSerial = m_roundtableTagContentSerial;
        if (!m_roundtableTagLayer->isHidden()) {
            m_roundtableTagLayer->hide();
        }
        return;
    }
    QList<QRgb> dimmed;
    if (m_roundtableTagDisplay == RoundtableTagDisplay::Dimmed) {
        // The dimmed markings take the workspace look's colors.
        for (int glyph = static_cast<int>(RoundtableGlyph::Quiet); glyph <= static_cast<int>(RoundtableGlyph::Offline);
             ++glyph) {
            dimmed.append(roundtableDimmedColor(glyph).rgba());
        }
    }
    const bool restyled = m_roundtableTagShownSerial != m_roundtableTagContentSerial
        || tagFontBefore != m_roundtableTagMeasuredFont || lineFontBefore != m_roundtableStripLinePlacedFont
        || dimmed != m_roundtableTagShownDimmed;
    m_roundtableTagShownSerial = m_roundtableTagContentSerial;
    m_roundtableTagShownDimmed = dimmed;
    if (m_roundtableTagLayer->isHidden()) {
        m_roundtableTagLayer->show();
        return;
    }
    if (!restyled && roundtableTagHitsSamePlaces(before, m_roundtableTagHits)) {
        return;
    }
    QRegion dirty;
    const QList<RoundtableTagHit>* const both[] = {&before, &m_roundtableTagHits};
    for (const QList<RoundtableTagHit>* hits : both) {
        for (const RoundtableTagHit& hit : *hits) {
            dirty += hit.rect.adjusted(-kRoundtableTagPaintMargin, -kRoundtableTagPaintMargin,
                                       kRoundtableTagPaintMargin, kRoundtableTagPaintMargin);
        }
    }
    m_roundtableTagLayer->update(dirty);
}

void SpectrumWidget::paintRoundtableTags(QPainter& painter)
{
    drawRoundtableTags(painter, spectrumLayout().spectrum);
}

QRect SpectrumWidget::roundtableTagSpectrumRectForTest() const
{
    return spectrumLayout().spectrum;
}

void SpectrumWidget::drawRoundtableTags(QPainter& p, const QRect& specRect)
{
    layoutAndDrawRoundtableTags(&p, p.device(), specRect);
}

void SpectrumWidget::layoutAndDrawRoundtableTags(QPainter* painter, const QPaintDevice* device, const QRect& specRect)
{
    // Open details line up with your line. Its moves are announced before the
    // paint (announceRoundtableStripLine); one no setter announced is caught
    // here and re-places them after this paint.
    struct LineWatch {
        SpectrumWidget* widget;
        ~LineWatch()
        {
            if (widget->m_roundtableStripLineDrawn.line != widget->m_roundtableStripLineAnnounced) {
                widget->m_roundtableStripLineAnnounced = widget->m_roundtableStripLineDrawn.line;
                QMetaObject::invokeMethod(widget, &SpectrumWidget::roundtableInspectorSpotChanged, Qt::QueuedConnection);
            }
        }
    } lineWatch{this};
    m_roundtableTagHits.clear();
    m_roundtableStripLineDrawn = RoundtableStripLinePlacement{};
    // Everything Roundtable sits in the strip under the frequency scale (strip
    // design 3, 4); nothing is drawn on the spectrum.
    const QRect strip = spectrumLayout().roundtableStrip;
    const bool wantsLine = m_roundtableCard.kind != RoundtableCardModel::Kind::Quiet || !m_roundtableCard.note.isEmpty();
    if (m_roundtableTagDisplay == RoundtableTagDisplay::Hidden || strip.isEmpty()
        || (m_roundtablePanTags.isEmpty() && !wantsLine) || m_bandwidthHz <= 0.0 || specRect.width() <= 0) {
        return;
    }
    // A dropped link draws no live color (overlay design D7).
    const bool stale = m_roundtableTagDisplay == RoundtableTagDisplay::Frozen;
    // You are hidden: the rooms as when live, each state's marking dimmed
    // (roundtableDimmedColor, the workspace look's role).
    const bool dimmed = m_roundtableTagDisplay == RoundtableTagDisplay::Dimmed;
    const bool inspecting = !m_roundtableInspectorRect.isNull();

    // A flag taller than a short spectrum hangs down into the strip: tags keep
    // clear of it, and your line goes on the dial's other side from it.
    QList<QRect> flagsInStrip;
    for (const QRect& rect : m_receiverFlagRegion) {
        if (rect.top() <= strip.bottom() && rect.bottom() >= strip.top()) {
            flagsInStrip.append(rect);
        }
    }

    // Your frequency's line, beside its dial (strip design 3), when the dial is
    // here, as placed for the details too.
    const RoundtableStripLinePlacement placed = roundtableStripLineNow();
    const bool hasLine = !placed.line.isNull();

    const QFont labelFont = roundtableTagFont(device, 11, QFont::Bold);
    const QFont countFont = roundtableTagFont(device, 11, QFont::DemiBold);
    measureRoundtableTags(labelFont, countFont, device);

    QList<RoundtableTag> shown;
    shown.reserve(m_roundtablePanTags.size());
    for (const RoundtableTag& tag : std::as_const(m_roundtablePanTags)) {
        // The line speaks for your active frequency; another slice of yours keeps its tag.
        if (hasLine && (tag.active || tag.roomId == m_roundtableCardRoom)) {
            continue;
        }
        // Your compact tag stays while the details show your own frequency, with
        // the viewed outline, so a click on it closes them; while they show
        // another, a click on it goes to your own (D37).
        shown.append(tag);
    }

    const QFontMetrics labelMetrics(labelFont, device);
    const QFontMetrics countMetrics(countFont, device);
    const int space = labelMetrics.horizontalAdvance(QLatin1Char(' '));

    // Tags keep clear of your line and of a flag hanging into the strip; the
    // toolbar and other flags stand on the spectrum, above it.
    QList<RoundtableKeepOut> keepOut;
    if (hasLine) {
        keepOut.append(RoundtableKeepOut{
            static_cast<double>(placed.line.left() - kRoundtableLineKeepOut - specRect.left()),
            static_cast<double>(placed.line.right() + 1 + kRoundtableLineKeepOut - specRect.left())});
    }
    for (const QRect& rect : std::as_const(flagsInStrip)) {
        keepOut.append(RoundtableKeepOut{static_cast<double>(rect.left() - specRect.left()),
                                         static_cast<double>(rect.right() + 1 - specRect.left())});
    }

    const double lowHz = m_centerHz - m_bandwidthHz / 2.0;
    const double hzPerPixel = m_bandwidthHz / specRect.width();
    const QList<RoundtableTagPlacement> placements = layoutRoundtableTags(
        shown, hzPerPixel, static_cast<qint64>(std::llround(lowHz)), specRect.width(), m_roundtableFoldWidth,
        kRoundtableTagGap, keepOut);

    QHash<QString, const RoundtableTag*> byId;
    for (const RoundtableTag& tag : std::as_const(shown)) {
        byId.insert(tag.roomId, &tag);
    }

    // The tags, centered in the strip.
    const int top = strip.top() + (strip.height() - kRoundtableTagHeight) / 2;
    const auto tagRect = [&specRect, top](const RoundtableTagPlacement& placement) {
        return QRect(specRect.left() + static_cast<int>(std::lround(placement.rect.left())), top,
                     static_cast<int>(std::lround(placement.rect.width())), kRoundtableTagHeight);
    };
    if (hasLine) {
        m_roundtableStripLineDrawn = placed;
        m_roundtableTagHits.append(RoundtableTagHit{placed.line,
            m_roundtableCardRoom.isEmpty() ? QStringList{} : QStringList{m_roundtableCardRoom}, false,
            RoundtableTagHit::Kind::Card, static_cast<qint64>(m_roundtableCard.hz)});
    }
    for (const RoundtableTagPlacement& placement : placements) {
        const RoundtableTag* first = byId.value(placement.roomIds.value(0));
        m_roundtableTagHits.append(RoundtableTagHit{tagRect(placement), placement.roomIds, placement.folded,
                                                    RoundtableTagHit::Kind::Tag, first ? first->hz : 0});
    }
    if (painter == nullptr) {
        return;
    }
    QPainter& p = *painter;

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);

    if (hasLine) {
        // Open while the inspector shows your own frequency (.rcs.is-open).
        const bool open = inspecting && !m_roundtableViewedIsFold && !m_roundtableCardRoom.isEmpty()
            && m_roundtableViewedRoom == m_roundtableCardRoom;
        paintRoundtableStripLine(p, m_roundtableCard, placed, m_roundtableCardFormat, dimmed, open);
    }

    for (const RoundtableTagPlacement& placement : placements) {
        const RoundtableTag* first = byId.value(placement.roomIds.value(0));
        const QRect rect = tagRect(placement);
        if (first == nullptr) {
            continue;
        }

        const QColor border = stale ? QColor(0x60, 0x60, 0x66)
            : placement.folded     ? QColor(0x71, 0x71, 0x75)
            : dimmed               ? roundtableDimmedColor(first->state)
                                   : roundtableTagBorder(first->state);
        const QRectF body = QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5);
        if (!placement.folded && first->mine && !stale) {
            QColor ring = dimmed ? roundtableDimmedColor(static_cast<int>(RoundtableGlyph::You))
                                 : QColor(0x00, 0xd4, 0xff);
            ring.setAlphaF(ring.alphaF() * (89.0 / 255.0));
            p.setPen(QPen(ring, 1));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(body.adjusted(-1, -1, 1, 1), 5, 5);
        }
        p.setPen(QPen(border, 1));
        p.setBrush(QColor(10, 10, 12, 224));
        p.drawRoundedRect(body, 4, 4);
        if (!m_roundtableViewedRoom.isEmpty() && placement.roomIds.contains(m_roundtableViewedRoom)) {
            // .rct.is-peek: the tag whose frequency is being viewed.
            p.setPen(QPen(QColor(0x5e, 0x8d, 0xb8), 2));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(body.adjusted(-2, -2, 2, 2), 5, 5);
        }

        const qreal midY = rect.top() + kRoundtableTagHeight / 2.0;
        const QColor text = stale ? QColor(0xa6, 0xa6, 0xac) : QColor(0xec, 0xec, 0xf0);
        const QColor count = stale ? roundtableStaleColor() : QColor(0xa6, 0xa6, 0xac);
        if (placement.folded) {
            // The first rooms' glyphs, stacked, then +N.
            const int shownGlyphs = std::min<int>(kRoundtableFoldStackMax, placement.roomIds.size());
            qreal x = rect.left() + 1 + 5 + kRoundtableGlyphSize / 2.0;
            for (int k = 0; k < shownGlyphs; ++k) {
                const RoundtableTag* tag = byId.value(placement.roomIds.at(k));
                paintRoundtableGlyph(p, QPointF(x, midY), kRoundtableGlyphSize,
                                     tag != nullptr ? tag->state : 0, stale, dimmed);
                x += kRoundtableFoldStackStep;
            }
            const int textLeft = static_cast<int>(x - kRoundtableFoldStackStep + kRoundtableGlyphSize / 2.0) + 4;
            p.setFont(labelFont);
            p.setPen(stale ? text : QColor(0xdc, 0xdc, 0xe1));
            p.drawText(QRect(textLeft, rect.top(), rect.right() - kRoundtableTagPadRight - textLeft,
                             rect.height()),
                       Qt::AlignVCenter | Qt::AlignLeft,
                       QStringLiteral("+%1").arg(placement.roomIds.size()));
            continue;
        }

        const bool isDouble = first->state == static_cast<int>(RoundtableGlyph::Doubled);
        if (isDouble && !stale) {
            // A double's striped top edge, inside the border (D20).
            QPainterPath inner;
            inner.addRoundedRect(body, 4, 4);
            p.save();
            p.setClipPath(inner, Qt::IntersectClip);
            paintRoundtableStripes(p, QRectF(rect.left() + 1, rect.top() + 1, rect.width() - 2, 2),
                                   dimmed ? roundtableDimmedColor(first->state) : QColor(0xe0, 0x6c, 0x6e),
                                   QColor(0x3a, 0x1a, 0x1b), 4.0, 3.0);
            p.restore();
        }
        const qreal glyphX = rect.left() + 1 + kRoundtableTagPadLeft + kRoundtableGlyphSize / 2.0;
        paintRoundtableGlyph(p, QPointF(glyphX, midY), kRoundtableGlyphSize, first->state, stale, dimmed);
        const int textLeft = static_cast<int>(glyphX + kRoundtableGlyphSize / 2.0) + kRoundtableTagInnerGap;
        const int textRight = rect.right() - kRoundtableTagPadRight;
        const QString members = roundtableTagCountText(*first);
        const int countWidth = countMetrics.horizontalAdvance(members);
        const int names = roundtableTagNames(*first);
        if (names > 0) {
            // One line (.rct--line): the word, the names side by side, the count.
            const QColor word = !stale ? QColor(0xe0, 0x6c, 0x6e) : text;
            const auto drawPiece = [&](int x, const QString& piece, const QFont& font, const QColor& color, int width) {
                const int room = std::min(width + 1, textRight + 1 - x);
                if (room <= 0) {
                    return x;
                }
                p.setFont(font);
                p.setPen(color);
                p.drawText(QRect(x, rect.top(), room, kRoundtableTagHeight),
                           Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, piece);
                return x + width;
            };
            int x = drawPiece(textLeft, first->label, labelFont, word, labelMetrics.horizontalAdvance(first->label));
            for (int k = 0; k < names; ++k) {
                const QString& name = first->keyed.at(k);
                x = drawPiece(x + kRoundtableTagLineGap, name, labelFont, text, labelMetrics.horizontalAdvance(name));
            }
            if (!members.isEmpty()) {
                drawPiece(x + kRoundtableTagLineGap, members, countFont, count, countWidth);
            }
            continue;
        }
        const int labelRoom = std::max(0, textRight - textLeft - (members.isEmpty() ? 0 : space + countWidth));
        const QString label = labelMetrics.elidedText(first->label, Qt::ElideRight, labelRoom);
        p.setFont(labelFont);
        p.setPen(isDouble && !stale ? QColor(0xe0, 0x6c, 0x6e) : text);
        p.drawText(QRect(textLeft, rect.top(), labelRoom, kRoundtableTagHeight), Qt::AlignVCenter | Qt::AlignLeft,
                   label);
        p.setFont(countFont);
        p.setPen(count);
        const int countLeft = textLeft + labelMetrics.horizontalAdvance(label) + space;
        p.drawText(QRect(countLeft, rect.top(), countWidth + 2, kRoundtableTagHeight), Qt::AlignVCenter | Qt::AlignLeft,
                   members);
    }
    p.restore();
}

namespace {

QString roundtableMenuStyle()
{
    return QStringLiteral(
        "QMenu { background: #1b1b1f; border: 1px solid #2c2c31; padding: 4px 0; }"
        "QMenu::item { color: #e8e8ec; padding: 6px 12px 6px 8px; font-size: 12px; }"
        "QMenu::item:disabled { color: #a6a6ac; font-size: 11px; }"
        "QMenu::item:selected { background: #1e3d5f; color: #ececf0; }"
        "QMenu::separator { height: 1px; background: #2a2a2e; margin: 2px 0; }");
}

// The sideband window beside a viewed frequency (overlay design D23). This is a
// display choice for this design, not a radio fact.
constexpr double kRoundtablePanWindowHz = 2700.0;
// peekDbmInPassband's answer when there is nothing to read.
constexpr double kRoundtableNoPanLevelDbm = -400.0;

} // namespace

std::optional<double> SpectrumWidget::roundtablePanLevel(quint64 hz, const QString& family) const
{
    if (m_moxOverlay || m_txActiveForTest || m_bandwidthHz <= 0.0) {
        return std::nullopt;
    }
    const double dial = static_cast<double>(hz);
    if (dial < m_centerHz - m_bandwidthHz / 2.0 || dial > m_centerHz + m_bandwidthHz / 2.0) {
        return std::nullopt;
    }
    double low = dial - kRoundtablePanWindowHz / 2.0;
    double high = dial + kRoundtablePanWindowHz / 2.0;
    if (family == QLatin1String("lsb") || family == QLatin1String("digl") || family == QLatin1String("fdvl")) {
        low = dial - kRoundtablePanWindowHz;
        high = dial;
    } else if (family == QLatin1String("usb") || family == QLatin1String("digu") || family == QLatin1String("fdvu")) {
        low = dial;
        high = dial + kRoundtablePanWindowHz;
    }
    const double peak = peakDbmInPassband(low, high);
    if (peak <= kRoundtableNoPanLevelDbm) {
        return std::nullopt;
    }
    // As the trace draws it (D23): its calibration and its 1 Hz normalize.
    return peak + static_cast<double>(fftTraceShiftDb());
}

QVector<QRect> SpectrumWidget::roundtableControlRects() const
{
    // Every flag, and the pan's toolbar down its left side, is kept clear.
    QVector<QRect> controls;
    for (const QRect& flag : m_receiverFlagRegion) {
        controls.append(flag);
    }
    for (const QWidget* child : findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
        if (child->isVisible() && child->inherits("NereusSDR::SpectrumOverlayPanel")) {
            controls.append(child->geometry());
        }
    }
    return controls;
}

SpectrumWidget::RoundtableInspectorSpot SpectrumWidget::roundtableInspectorSpot(int sliceId, qint64 fallbackHz,
                                                                               int inspectorWidth) const
{
    const SpectrumLayout layout = spectrumLayout();
    const QRect spec = layout.spectrum;
    RoundtableInspectorSpot spot;
    // Below: the waterfall, cut clear of the time scale down its right edge.
    QRect below = layout.waterfall;
    if (!below.isEmpty()) {
        const QRect timeScale = waterfallTimeScaleRect(layout.waterfallChrome);
        below.setRight(std::min(below.right(), timeScale.left() - 1));
    }
    spot.below = below;
    // Above: the spectrum from its top to the divider's top edge, so the
    // divider's grab stays free.
    spot.above = QRect(spec.left(), spec.top(), spec.width(), std::max(0, layout.divider.top() - spec.top()));

    const VfoWidget* flag = m_vfoWidgets.value(sliceId, nullptr);
    if (flag == nullptr && !m_vfoWidgets.isEmpty()) {
        flag = m_vfoWidgets.first();
    }
    if (flag != nullptr) {
        spot.dialX = hzToX(flag->frequency(), spec);
        spot.flagFlipped = flag->geometry().center().x() < spot.dialX;
    } else {
        spot.dialX = hzToX(static_cast<double>(fallbackHz), spec);
    }
    // Lined up with your line when it is drawn here, whatever the details show;
    // else beside the dial on the flag's far side (strip design 5).
    // The line as the next paint draws it, so the details move in the same pass.
    const QRect line = layout.roundtableStrip.isNull() ? QRect() : roundtableStripLineNow().line;
    if (!line.isNull()) {
        spot.anchorLeft = line.left();
    } else if (spot.flagFlipped) {
        const int width = std::min(inspectorWidth, std::max(0, below.width()));
        spot.anchorLeft = spot.dialX - kRoundtableDetailsDialGap - width;
        spot.pinRight = true;
    } else {
        spot.anchorLeft = spot.dialX + kRoundtableDetailsDialGap;
    }
    // Upward, over the spectrum, the flag stands there: past its outer edge,
    // else on the dial's other side, when the details fit; else as below.
    spot.upwardAnchorLeft = spot.anchorLeft;
    spot.upwardPinRight = spot.pinRight;
    const int upWidth = std::min(inspectorWidth, std::max(0, spot.above.width()));
    const int upLow = spot.above.left();
    const int upHigh = spot.above.left() + spot.above.width() - upWidth;
    const auto fitsUp = [upLow, upHigh](int left) { return left >= upLow && left <= upHigh; };
    std::optional<int> pastFlag;
    if (flag != nullptr) {
        const QRect flagRect = flag->occupiedRegion().boundingRect();
        if (!flagRect.isEmpty()) {
            pastFlag = spot.flagFlipped ? flagRect.left() - kRoundtableDetailsDialGap - upWidth
                                        : flagRect.right() + 1 + kRoundtableDetailsDialGap;
        }
    }
    const int otherSide = spot.flagFlipped ? spot.dialX + kRoundtableDetailsDialGap
                                           : spot.dialX - kRoundtableDetailsDialGap - upWidth;
    if (pastFlag.has_value() && fitsUp(*pastFlag)) {
        spot.upwardAnchorLeft = *pastFlag;
        spot.upwardPinRight = spot.flagFlipped;
    } else if (fitsUp(otherSide)) {
        spot.upwardAnchorLeft = otherSide;
        spot.upwardPinRight = !spot.flagFlipped;
    }
    return spot;
}

void SpectrumWidget::setRoundtableInspectorRect(const QRect& rect)
{
    if (rect == m_roundtableInspectorRect) {
        return;
    }
    m_roundtableInspectorRect = rect;
    ++m_roundtableTagContentSerial;
    refreshRoundtableTagLayer();
}

QVector<RoundtableFoldRow> SpectrumWidget::roundtableFoldRows(const QStringList& roomIds) const
{
    QVector<RoundtableFoldRow> rows;
    rows.reserve(roomIds.size());
    for (const QString& id : roomIds) {
        const auto it = std::find_if(m_roundtablePanTags.cbegin(), m_roundtablePanTags.cend(),
                                     [&id](const RoundtableTag& tag) { return tag.roomId == id; });
        if (it == m_roundtablePanTags.cend()) {
            continue;
        }
        RoundtableFoldRow row;
        row.roomId = id;
        row.hz = it->hz;
        row.state = it->state;
        row.who = roundtableFoldWho(*it);
        if (static_cast<RoundtableGlyph>(it->state) == RoundtableGlyph::Doubled && it->keyed.size() > 1) {
            row.who = QStringLiteral("%1 \u00b7 %2").arg(row.who, it->keyed.join(QStringLiteral(" + ")));
        }
        row.frozen = m_roundtableTagDisplay == RoundtableTagDisplay::Frozen;
        row.dimmed = m_roundtableTagDisplay == RoundtableTagDisplay::Dimmed;
        rows.append(row);
    }
    return rows;
}

void SpectrumWidget::setRoundtableViewedRoom(const QString& room, bool fold)
{
    if (room == m_roundtableViewedRoom && fold == m_roundtableViewedIsFold) {
        return;
    }
    m_roundtableViewedRoom = room;
    m_roundtableViewedIsFold = fold;
    ++m_roundtableTagContentSerial;
    refreshRoundtableTagLayer();
}

// Every pan of the window is keyed together (setDisplayKeyed); only the
// transmitting pan has the overlay (overlay design D22).
bool SpectrumWidget::roundtableKeyed() const
{
    return m_moxOverlay || m_displayKeyed;
}

void SpectrumWidget::buildRoundtableCardMenu(const QString& room, qint64 hz, bool alreadyThere, QMenu& menu,
                                             const RoundtableMenuOptions& options)
{
    menu.setStyleSheet(roundtableMenuStyle());
    menu.setToolTipsVisible(true);
    QAction* heading = menu.addAction(QStringLiteral("%1 MHz").arg(roundtableFrequencyText(hz)));
    heading->setEnabled(false);
    menu.addSeparator();

    if (!options.fromInspector) {
        QAction* view = menu.addAction(options.inspectorOpen ? QStringLiteral("Close inspector") : QStringLiteral("Open inspector"),
                                       this, [this, room]() { emit roundtableReadRequested(room); });
        view->setObjectName(QStringLiteral("roundtableMenuInspector"));
    }

    // The same gates and the same reasons as the inspector's button (D36).
    const bool keyed = roundtableKeyed() || options.transmitting;
    const bool canTune = !keyed && options.connected && !room.isEmpty() && !alreadyThere && !m_roundtableSliceName.isEmpty();
    QAction* tune = menu.addAction(roundtableTuneText(), this, [this, room]() {
        if (!roundtableKeyed() && !room.isEmpty()) { emit roundtableRoomClicked(room); }
    });
    tune->setObjectName(QStringLiteral("roundtableMenuTune"));
    tune->setEnabled(canTune);
    if (!m_roundtableSliceName.isEmpty() && alreadyThere) {
        tune->setToolTip(QStringLiteral("Slice %1 is already here").arg(m_roundtableSliceName));
    } else if (!m_roundtableSliceName.isEmpty() && !options.connected) {
        tune->setToolTip(QStringLiteral("No radio connected"));
    } else if (!m_roundtableSliceName.isEmpty() && keyed) {
        tune->setToolTip(QStringLiteral("Not while you transmit"));
    }

    QAction* messages = menu.addAction(QStringLiteral("Messages"), this, [this, room]() { emit roundtableMessagesRequested(room); });
    messages->setObjectName(QStringLiteral("roundtableMenuMessages"));

    addRoundtableSignalRow(menu, this, [this]() {
        setRoundtableCard(m_roundtableCard, m_roundtableCardRoom);
        emit roundtableSignalFormatCycled();
    });

    if (options.fromInspector) {
        QAction* read = menu.addAction(QStringLiteral("Read reports"), this, [this]() { emit roundtableReportsRequested(); });
        read->setObjectName(QStringLiteral("roundtableMenuRead"));
    }
}

void SpectrumWidget::addRoundtableSignalRow(QMenu& menu, QObject* context, std::function<void()> cycled)
{
    const QString format = AppSettings::instance()
        .value(QStringLiteral("Roundtable/SignalFormat"), QStringLiteral("dBm")).toString();
    QAction* signal = menu.addAction(QStringLiteral("Signal: %1 \u00b7 Change").arg(format), context, [format, cycled]() {
        // The panel's order, and its key.
        AppSettings::instance().setValue(QStringLiteral("Roundtable/SignalFormat"),
            format == QLatin1String("dBm") ? QStringLiteral("S-units")
            : format == QLatin1String("S-units") ? QStringLiteral("Both") : QStringLiteral("dBm"));
        cycled();
    });
    signal->setObjectName(QStringLiteral("roundtableMenuSignal"));
}

void SpectrumWidget::buildRoundtableUnavailableMenu(const QString& heading, QMenu& menu, QObject* context,
                                                    std::function<void()> signalCycled)
{
    menu.setStyleSheet(roundtableMenuStyle());
    menu.setToolTipsVisible(true);
    menu.addAction(heading)->setEnabled(false);
    menu.addSeparator();
    for (const QString& text : {QStringLiteral("Open inspector"), QStringLiteral("Tune slice here"), QStringLiteral("Messages")}) {
        QAction* action = menu.addAction(text);
        action->setEnabled(false);
        action->setToolTip(QStringLiteral("Not available in this mode"));
    }
    addRoundtableSignalRow(menu, context, std::move(signalCycled));
}

void SpectrumWidget::buildRoundtableFoldMenu(const QStringList& roomIds, QMenu& menu)
{
    menu.setStyleSheet(roundtableMenuStyle());
    QAction* heading = menu.addAction(QStringLiteral("%1 frequencies here").arg(roomIds.size()));
    heading->setEnabled(false);
    menu.addSeparator();
    const qreal dpr = std::max<qreal>(1.0, devicePixelRatioF());
    for (const QString& id : roomIds) {
        const auto it = std::find_if(m_roundtableTags.cbegin(), m_roundtableTags.cend(),
                                     [&id](const RoundtableTag& tag) { return tag.roomId == id; });
        if (it == m_roundtableTags.cend()) {
            continue;
        }
        const RoundtableTag tag = *it;
        QPixmap glyph(QSize(12, 12) * dpr);
        glyph.setDevicePixelRatio(dpr);
        glyph.fill(Qt::transparent);
        {
            QPainter gp(&glyph);
            paintRoundtableGlyph(gp, QPointF(6.0, 6.0), kRoundtableGlyphSize, tag.state,
                                 m_roundtableTagDisplay == RoundtableTagDisplay::Frozen,
                                 m_roundtableTagDisplay == RoundtableTagDisplay::Dimmed);
        }
        const QString text = QStringLiteral("%1   %2   %3")
                                 .arg(roundtableFrequencyText(tag.hz), roundtableFoldWho(tag))
                                 .arg(tag.members);
        if (!tag.stations.isEmpty()) {
            auto* details = menu.addMenu(QIcon(glyph), QStringLiteral("%1 · %2 cochannel")
                .arg(roundtableFrequencyText(tag.hz)).arg(tag.stations.size()));
            for (const QJsonValue& value : tag.stations) {
                const QJsonObject station = value.toObject();
                QAction* person = details->addAction(QStringLiteral("%1 · slice %2 · %3")
                    .arg(station.value(QStringLiteral("callsign")).toString())
                    .arg(station.value(QStringLiteral("slice")).toInt())
                    .arg(station.value(QStringLiteral("grid")).toString()));
                person->setEnabled(false);
            }
            details->addAction(QStringLiteral("Read this frequency"), this,
                               [this, id]() { emit roundtableReadRequested(id); });
            QAction* tune = details->addAction(roundtableTuneText(), this,
                               [this, id]() { if (!roundtableKeyed()) { emit roundtableRoomClicked(id); } });
            tune->setEnabled(!roundtableKeyed() && !m_roundtableSliceName.isEmpty());
            continue;
        }
        QAction* row = menu.addAction(QIcon(glyph), text);
        row->setData(id);
        connect(row, &QAction::triggered, this, [this, id] {
            if (roundtableKeyed()) {
                return;
            }
            emit roundtableRoomClicked(id);
        });
    }
}

bool SpectrumWidget::roundtableTagClick(const QPoint& pos, const QPoint& globalPos)
{
    if (m_roundtableTagDisplay == RoundtableTagDisplay::Hidden) {
        return false;
    }
    for (const RoundtableTagHit& hit : std::as_const(m_roundtableTagHits)) {
        if (!hit.rect.contains(pos)) {
            continue;
        }
        const bool frequency = !hit.roomIds.isEmpty()
            && hit.roomIds.first().startsWith(QLatin1String("frequency:"));
        // Your own card, your compact tag or another's tag toggles the one inspector
        // on that frequency (overlay design D21, D25, D34); a fold lists in it (D37).
        if (frequency && hit.folded) {
            // Opening the inspector can synchronously rebuild the hit list
            // while a direct receiver is still using the signal argument.
            const QStringList rooms = hit.roomIds;
            emit roundtableFoldClicked(rooms);
        } else if (frequency) {
            emit roundtableReadRequested(hit.roomIds.first());
        } else if (hit.folded) {
            // On the top level window: this widget's native window cannot be a
            // popup's transient parent.
            auto* menu = new QMenu(window());
            menu->setObjectName(QStringLiteral("roundtableFoldMenu"));
            menu->setAttribute(Qt::WA_DeleteOnClose);
            buildRoundtableFoldMenu(hit.roomIds, *menu);
            menu->popup(globalPos);
        } else if (!roundtableKeyed() && !hit.roomIds.isEmpty()) {
            // Tuning while keyed is refused, as requestTune.
            emit roundtableRoomClicked(hit.roomIds.first());
        }
        return true;
    }
    return false;
}

// Plan 4 D9 (Cluster E).  Panadapter TX filter band fill + border lines +
// inline label.  Always drawn when m_txFilterVisible is set (called from the
// main paint sequence regardless of MOX state — Thetis shows the TX filter
// band on the spectrum even in RX mode to hint where TX will land).
//
// Source: NereusSDR-original rendering.  IQ-space mapping per
//   deskhpsdr/transmitter.c:2136-2186 [@120188f].
// ---------------------------------------------------------------------------
double SpectrumWidget::txFilterXitHz() const
{
    // Parity Task 31: no XIT keyed with DUP on (drawTxFilterOverlay).
    if (m_moxOverlay && m_displayDuplex) {
        return 0.0;
    }
    return static_cast<double>(m_txVfoOffsetHz);
}

void SpectrumWidget::drawTxFilterOverlay(QPainter& p, const QRect& specRect)
{
    if (m_vfoHz <= 0.0) {
        return;
    }

    auto [iqLow, iqHigh] = txAudioToIq(m_txFilterLow, m_txFilterHigh, m_txMode);

    // m_txVfoOffsetHz tracks the active XIT offset so the overlay centers
    // on the actual TX frequency rather than the RX VFO.  Zero when XIT is
    // disabled or the slice has no XIT.
    // Parity Task 31: keyed with DUP on the filter sits against the receive
    // span at the VFO, XIT left out, as Thetis's getFilterXPositions
    // (display.cs:4564-4594 [v2.10.3.15]) draws tx_filter_low/high from the
    // receive Low/High and freq_diff, and getLowHighForRXn adds XIT only
    // "when not in display duplex mode" (console.cs:22144 [v2.10.3.15]).
    const double txCenter = m_vfoHz + txFilterXitHz();
    const double absLow  = txCenter + static_cast<double>(iqLow);
    const double absHigh = txCenter + static_cast<double>(iqHigh);

    int xLow  = hzToX(absLow,  specRect);
    int xHigh = hzToX(absHigh, specRect);

    // Ensure xLow ≤ xHigh (defensive; IQ mapping should already order them).
    if (xLow > xHigh) {
        std::swap(xLow, xHigh);
    }

    // Emit test seam before any painting so QSignalSpy sees the values.
    emit txFilterOverlayPainted(xLow, xHigh);

    // Clamp to visible rect.
    const int left  = std::max(xLow,  specRect.left());
    const int right = std::min(xHigh, specRect.right());
    if (left >= right) {
        return;
    }
    const int bandW = right - left;

    // Reserve the bandplan strip at the bottom of specRect (drawBandPlan paints
    // colored segments there but leaves transparent gaps between segments;
    // without this clip the translucent filter colour would bleed through the
    // gaps and visually sit "in front of" the bandplan strip).  Mirrors the
    // height calculation in drawBandPlan: bandH = m_bandPlanFontSize + 4 when a
    // bandplan manager is bound, else 0.
    const int bandPlanH = bandPlanStripHeight(p.device());
    const int filterBottom = specRect.bottom() - bandPlanH;
    const int filterH      = std::max(0, filterBottom - specRect.top());
    if (filterH <= 0) {
        return;
    }

    // Fill band with translucent orange.
    p.fillRect(QRect(left, specRect.top(), bandW, filterH),
               m_txFilterColor);

    // Border lines — 2 px solid orange.
    const QColor borderColor(0xff, 0x78, 0x33);  // kTxFilterOverlayBorder
    p.save();
    p.setPen(QPen(borderColor, 2));
    if (xLow >= specRect.left()) {
        p.drawLine(xLow, specRect.top(), xLow, filterBottom);
    }
    if (xHigh <= specRect.right()) {
        p.drawLine(xHigh, specRect.top(), xHigh, filterBottom);
    }
    p.restore();

    // Inline label — kTxFilterOverlayLabel (#ffaa70), 9 px, top-left inside band.
    // Format: "TX <low>-<high> Hz"
    {
        const QString label = QStringLiteral("TX %1-%2 Hz")
                                  .arg(m_txFilterLow)
                                  .arg(m_txFilterHigh);
        const QColor labelColor(0xff, 0xaa, 0x70);  // kTxFilterOverlayLabel
        p.save();
        QFont f = WorkspacePreview::readableFont(p.font(), p.device());
        f.setPixelSize(WorkspacePreview::readableTextPixelSize(9));
        p.setFont(f);
        p.setPen(labelColor);
        // 8 px left-pad from the left edge, 4 px top-pad.
        const int labelX = left + 8;
        const int labelY = specRect.top() + 4 + p.fontMetrics().ascent();
        if (labelX + p.fontMetrics().horizontalAdvance(label) <= right) {
            p.drawText(labelX, labelY, label);
        }
        p.restore();
    }
}

// ---------------------------------------------------------------------------
// Cached two-tone measurement presentation. The existing Thetis-derived gates
// and measurement helper remain authoritative; this NereusSDR-original painter
// draws the approved product identities and optional frequency guides only.
// Numerical readings live in ImdMeasurementPanel outside the trace.
// ---------------------------------------------------------------------------
const ImdMeasurementFrame& SpectrumWidget::imdMeasurementFrame() const
{
    return m_imdPresenter.frame();
}

void SpectrumWidget::setImdInspectorVisible(bool visible)
{
    if (m_imdInspectorVisible == visible) { return; }
    m_imdInspectorVisible = visible;
    AppSettings::instance().setValue(imdPresentationKey(QStringLiteral("PureSignalImdInspectorVisible"), m_panIndex), visible ? QStringLiteral("True") : QStringLiteral("False"));
    emit imdPresentationChanged();
    markOverlayDirty();
}

void SpectrumWidget::setImdGuidesVisible(bool visible)
{
    if (m_imdGuidesVisible == visible) { return; }
    m_imdGuidesVisible = visible;
    AppSettings::instance().setValue(imdPresentationKey(QStringLiteral("PureSignalImdGuidesVisible"), m_panIndex), visible ? QStringLiteral("True") : QStringLiteral("False"));
    emit imdPresentationChanged();
    markOverlayDirty();
}

ImdInputContext SpectrumWidget::imdInputContext(quint64 sequence, bool sourceEligible) const
{
    const int count = m_renderedPixels.size();
    return {sequence, m_imdContextRevision, QDateTime::currentMSecsSinceEpoch(),
        m_centerHz - m_bandwidthHz / 2.0,
        count > 1 ? m_bandwidthHz / (count - 1) : 0.0,
        m_moxOverlay, m_testingIMD, m_showIMDMeasurements, m_displayDuplex,
        sourceEligible};
}

void SpectrumWidget::invalidateImdMeasurement()
{
    ++m_imdContextRevision;
    m_imdPendingCorrectionEdge.reset();
    m_imdWaterfallAnnotations.clear();
    m_imdEarlyHistoryRows.clear();
    const ImdInputContext context = imdInputContext(0, false);
    const ImdStatus status = !context.measurementsEnabled ? ImdStatus::Disabled
        : !context.mox || !context.testing ? ImdStatus::WaitingForTx
        : !context.duplex ? ImdStatus::DuplexRequired : ImdStatus::WaitingForSpectrum;
    m_imdPresenter.invalidate(status, context);
    emit imdMeasurementChanged(m_imdPresenter.frame());
    // No overlay mark: while the IMD display is shown the GPU path rebuilds
    // the overlay every frame (imdOverlayShown()), and the CPU path repaints
    // all of it on each frame. The display transmit path and remote held
    // traces invalidate on every frame, so a mark here rebuilt the overlay
    // on each one. Callers that change anything else the overlay draws mark
    // it themselves.
}

// Thetis display.cs:5008 show condition, which drawImdOverlay() and
// drawWaterfallChrome() require before they draw any IMD marker, guide or
// annotation.
bool SpectrumWidget::imdOverlayShown() const
{
    return m_moxOverlay && m_testingIMD && m_showIMDMeasurements
        && m_displayDuplex;
}

void SpectrumWidget::queueImdCorrectionEdge(bool correctionsApplied)
{
    if (!m_moxOverlay || !m_testingIMD || !m_showIMDMeasurements
        || !m_displayDuplex) { return; }
    // Several facade edges before a receiver row describe one observed row
    // position; retain the latest actual predicate and the accepted identity
    // at observation instead of inventing a position for a queued old row.
    m_imdPendingCorrectionEdge = PendingImdCorrectionEdge{
        correctionsApplied, m_imdContextRevision, m_imdAcceptedFrameOrdinal};
}

qint64 SpectrumWidget::imdFreshnessTimeoutMs() const
{
    // Nereus GUI presentation policy, not a protocol or DSP timeout: allow
    // five expected source intervals and at least one second for ordinary
    // scheduling/burst gaps. Explicit decoder loss invalidates immediately.
    constexpr qint64 kMinimumMs = 1000;
    constexpr qint64 kExpectedIntervals = 5;
    const qint64 periodMs = m_remoteSpectrum && m_remoteFps > 0
        ? qMax(1, (1000 + m_remoteFps - 1) / m_remoteFps)
        : qMax(1, m_displayTimer.interval());
    return qMax(kMinimumMs, kExpectedIntervals * periodMs);
}

void SpectrumWidget::checkImdFreshness(qint64 nowMs)
{
    const ImdInputContext& context = m_imdPresenter.frame().context;
    if (context.sourceEligible && context.acceptedAtMs > 0
        && nowMs - context.acceptedAtMs > imdFreshnessTimeoutMs()) {
        noteImdReceiverInputLost();
    }
}

void SpectrumWidget::noteImdReceiverInputLost()
{
    if (!m_moxOverlay || !m_testingIMD || !m_showIMDMeasurements
        || !m_displayDuplex) { return; }
    const ImdInputContext& current = m_imdPresenter.frame().context;
    if (!current.sourceEligible) { return; } // one transition until recovery
    m_imdPendingCorrectionEdge.reset();
    ImdInputContext missing = current;
    missing.sourceEligible = false;
    missing.acceptedAtMs = 0;
    m_imdPresenter.invalidate(ImdStatus::WaitingForSpectrum, missing);
    emit imdMeasurementChanged(m_imdPresenter.frame());
    markOverlayDirty();
}

void SpectrumWidget::acceptImdVisibleSpectrum(quint64 sequence, bool sourceEligible)
{
    if (m_imdPixelCount != m_renderedPixels.size()) {
        m_imdPixelCount = m_renderedPixels.size();
        invalidateImdMeasurement();
    }
    const ImdInputContext context = imdInputContext(sequence, sourceEligible);
    m_imdPresenter.acceptVisibleSpectrum(m_renderedPixels, context);
    if (sourceEligible && context.mox && context.testing
        && context.measurementsEnabled && context.duplex
        && m_renderedPixels.size() >= 2) {
        ++m_imdAcceptedFrameOrdinal;
    }
    emit imdMeasurementChanged(m_imdPresenter.frame());
    // The markers live in the static overlay, but this runs on every local
    // and remote frame, so it does not mark it: while the markers can be
    // drawn (imdOverlayShown()) the GPU path rebuilds the overlay every
    // frame anyway, and the CPU path repaints all of it on each frame. A
    // mark here rebuilt and uploaded the whole overlay on every frame.
}

void SpectrumWidget::setImdSelectedProduct(ImdProduct product)
{
    const int index = static_cast<int>(product);
    if (index < 0 || index >= 6 || m_imdSelectedProduct == product) { return; }
    m_imdSelectedProduct = product;
    emit imdPresentationChanged();
    markOverlayDirty();
}

void SpectrumWidget::drawImdOverlay(QPainter& p, const QRect& specRect)
{
    const ImdMeasurementFrame& frame = m_imdPresenter.frame();
    if (!m_showIMDMeasurements || !m_testingIMD || !m_moxOverlay || !m_displayDuplex
        || !frame.context.sourceEligible || m_imdPixelCount < 2) { return; }
    // Consume accepted positions only. No matching, smoothing, or fabricated peaks in paint.
    const ImdReadout& readout = m_imdOverlay->readout();
    const QColor imdInk(255, 94, 203);   // same magenta as the WaveNode overlay
    p.save();
    p.setClipRect(specRect);
    p.setRenderHint(QPainter::Antialiasing);
    for (int index = 0; index < 6; ++index) {
        const auto& peak = frame.peaks[index];
        const auto& expected = frame.expectedFrequencyHz[index];
        if (!peak && !expected) { continue; }
        const double hz = peak ? peak->frequencyHz : *expected;
        const double sample = (hz - frame.context.firstSampleHz) / frame.context.sampleStepHz;
        const double x = specRect.left() + sample * specRect.width() / (m_imdPixelCount - 1);
        if (x < specRect.left() || x > specRect.right()) { continue; }
        QColor ink = (index == 2 || index == 3)
            ? imdInk : PureSignalViewStyle::product(index);
        const bool selected = index == static_cast<int>(m_imdSelectedProduct);
        const double radius = selected ? 7.0 : 5.0;
        if (m_imdGuidesVisible) {
            QColor guide = ink;
            guide.setAlpha(selected ? 150 : 80);
            p.setPen(QPen(guide, 1.0, Qt::DashLine));
            p.drawLine(QPointF(x, specRect.top()), QPointF(x, specRect.bottom()));
        }
        const double y = peak ? dbmToY(peak->absoluteDbm, specRect) : specRect.top() + 12.0;
        p.setPen(QPen(ink, selected ? 2.0 : 1.4, peak ? Qt::SolidLine : Qt::DashLine));
        p.setBrush(peak ? QBrush(ink) : QBrush(Qt::NoBrush));
        if (index < 2) {
            p.drawEllipse(QPointF(x, y), radius, radius);
        } else if (index < 4) {
            p.drawPolygon(QPolygonF{QPointF(x, y - radius), QPointF(x + radius, y), QPointF(x, y + radius), QPointF(x - radius, y)});
        } else { p.drawRect(QRectF(x - radius, y - radius, radius * 2, radius * 2)); }

        // The WaveNode-style product label, only for the two IMD3 products.
        if (peak && (index == 2 || index == 3) && readout.valid) {
            const double dbc = double(index == 2 ? readout.imd3L : readout.imd3U)
                               - double(readout.dbc);
            const QString tag = index == 2
                ? tr("2f1-f2 %1").arg(dbc, 0, 'f', 1)
                : tr("2f2-f1 %1").arg(dbc, 0, 'f', 1);
            QFont lf = p.font();
            lf.setPointSizeF(std::max(9.0, lf.pointSizeF() + 0.5));
            p.setFont(lf);
            QFontMetrics fm(lf);
            const double w = double(fm.horizontalAdvance(tag)) + 8.0;
            const double h = double(fm.height()) + 2.0;
            QRectF box(x + 8.0, y - h - 6.0, w, h);
            if (box.right() > specRect.right()) { box.moveRight(specRect.right() - 4.0); }
            if (box.top() < specRect.top()) { box.moveTop(y + 8.0); }
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(8, 12, 18, 210));
            p.drawRect(box);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(ink, 1.0));
            p.drawText(box, Qt::AlignCenter, tag);
        }
    }

    // Corner summary, in the WaveNode style: the worse IMD3 product in dBc.
    if (readout.valid) {
        QFont sf = p.font();
        sf.setPointSizeF(std::max(11.0, sf.pointSizeF() + 2.0));
        sf.setBold(true);
        p.setFont(sf);
        const QString summary = tr("IMD3 %1 dBc")
                                    .arg(-double(readout.worstImd3DBc), 0, 'f', 1);
        QFontMetrics fm(sf);
        const double w = double(fm.horizontalAdvance(summary)) + 14.0;
        const double h = double(fm.height()) + 6.0;
        const QRectF box(specRect.right() - w - 8.0, specRect.top() + 8.0, w, h);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(8, 12, 18, 215));
        p.drawRect(box);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(imdInk, 1.0));
        p.drawText(box, Qt::AlignCenter, summary);
    }
    p.restore();
}

// ---------------------------------------------------------------------------
// drawTxFilterWaterfallColumn()
//
// Plan 4 D9 (Cluster E).  Waterfall column fill for the TX filter band.
// Only called when m_showTxFilterOnRxWaterfall && m_moxOverlay.
// Same IQ-space mapping as drawTxFilterOverlay.
//
// Source: NereusSDR-original rendering.  IQ-space mapping per
//   deskhpsdr/transmitter.c:2136-2186 [@120188f].
// ---------------------------------------------------------------------------
void SpectrumWidget::drawTxFilterWaterfallColumn(QPainter& p, const QRect& wfRect)
{
    if (m_vfoHz <= 0.0) {
        return;
    }

    auto [iqLow, iqHigh] = txAudioToIq(m_txFilterLow, m_txFilterHigh, m_txMode);

    // m_txVfoOffsetHz tracks active XIT offset — same rationale as in
    // drawTxFilterOverlay (panadapter side); kept in lockstep (parity Task
    // 31's DUP rule included).
    const double txCenter = m_vfoHz + txFilterXitHz();
    const double absLow  = txCenter + static_cast<double>(iqLow);
    const double absHigh = txCenter + static_cast<double>(iqHigh);

    int xLow  = hzToX(absLow,  wfRect);
    int xHigh = hzToX(absHigh, wfRect);
    if (xLow > xHigh) {
        std::swap(xLow, xHigh);
    }

    const int left  = std::max(xLow,  wfRect.left());
    const int right = std::min(xHigh, wfRect.right());
    if (left >= right) {
        return;
    }
    const int bandW = right - left;

    // Fill the entire current waterfall row height with translucent orange.
    p.fillRect(QRect(left, wfRect.top(), bandW, wfRect.height()), m_txFilterColor);
}

// Paint "HIGH SWR" (and optionally "POWER FOLD BACK") text centred on the
// widget, plus a 6 px red border inset by ~3 px.
// From Thetis display.cs:4183-4201 [v2.10.3.13]
void SpectrumWidget::paintHighSwrOverlay(QPainter& p)
{
    if (!m_highSwrActive) {
        return;
    }

    // 6 px red border inset 3 px from widget edges.
    // display.cs:4200 — DrawRectangle(RectangleF(3, 3, W-6, H-6), red, 6f)
    // From Thetis display.cs:4200 [v2.10.3.13]
    const QColor kRed(255, 0, 0);  // m_bDX2_Red from display.cs
    p.save();
    p.setPen(QPen(kRed, 6));
    p.setBrush(Qt::NoBrush);
    p.drawRect(rect().adjusted(3, 3, -3, -3));

    // Centred "HIGH SWR" text — large bold red.
    // display.cs:4189/4193 — drawStringDX2D("HIGH SWR[\n\nPOWER FOLD BACK]", fontDX2d_font14, m_bDX2_Red, 245, 20)
    // From Thetis display.cs:4187-4194 [v2.10.3.13]
    const QString text = m_highSwrFoldback
        ? QStringLiteral("HIGH SWR\n\nPOWER FOLD BACK")
        : QStringLiteral("HIGH SWR");

    QFont f = WorkspacePreview::readableFont(p.font(), p.device());
    f.setPointSize(48); f = WorkspacePreview::readableFont(f, p.device());
    f.setBold(true);
    p.setFont(f);
    p.setPen(kRed);
    p.drawText(rect(), Qt::AlignCenter, text);

    p.restore();
}

// Paint a 3 px red border around the full spectrum widget when MOX is active.
//
// Porting from Thetis display.cs:1569-1593 [v2.10.3.13] — Display.MOX setter.
// Original C# sets _mox=true and (in the drawing path) switches grid pens from
// the RX colours to the TX red variants (tx_vgrid_pen [display.cs:2086],
// tx_band_edge_pen [display.cs:1955], tx_grid_zero_pen [display.cs:2053]).
// tx_band_edge_color = Color.Red  [display.cs:1955 v2.10.3.13]
//
// NereusSDR 3M-1a draws a border tint only.  Full grid re-colouring
// (switching grid pens to TX reds) is deferred to Phase 3M-3.
// Phase 3M-1a H.1.
void SpectrumWidget::paintMoxOverlay(QPainter& p)
{
    if (!m_moxOverlay) {
        return;
    }

    // 3 px red border inset 2 px from widget edges.
    // Derives from tx_band_edge_color = Color.Red [display.cs:1955 v2.10.3.13]
    // and the 6 px HIGH SWR border (display.cs:4200); TX overlay uses 3 px
    // (half-width) so it is visually distinct from the SWR alert.
    p.save();
    p.setPen(QPen(QColor(255, 0, 0, 200), 3));  // semi-transparent red
    p.setBrush(Qt::NoBrush);
    p.drawRect(rect().adjusted(2, 2, -2, -2));
    p.restore();
}

// ---- Mouse event handlers ----
// From gpu-waterfall.md:1064-1076 mouse interaction table

// ---- QRhiWidget hover event workaround ----
// QRhiWidget on macOS Metal does not deliver mouseMoveEvent without a button press.
// Workaround: m_mouseOverlay (a plain QWidget child) receives mouse tracking events.
// This eventFilter forwards them to our mouseMoveEvent/mousePressEvent/etc.
void SpectrumWidget::childEvent(QChildEvent* event)
{
    SpectrumBaseClass::childEvent(event);
    // Roundtable plan Task 15: the child is not built yet when it is
    // added, so which kind it is is checked as its events come in.
    if (event->type() == QEvent::ChildAdded && event->child() != nullptr
        && event->child()->isWidgetType()) {
        event->child()->installEventFilter(this);
    }
    // Screen-thread plan (D6): a widget gone from over or under a bar may
    // let the GPU pass draw it again.
    if (event->type() == QEvent::ChildRemoved) {
        refreshLevelBarSurfaces();
    }
}

bool SpectrumWidget::eventFilter(QObject* obj, QEvent* ev)
{
    // Screen-thread plan (D6): a child of this pan, or a flag's S-meter bar,
    // that moves, resizes, shows, hides or changes its stacking can put
    // something the window paints under a bar the GPU pass draws, or clear
    // the way for one. Decided here, before the next frame is drawn.
    switch (ev->type()) {
    case QEvent::Move:
    case QEvent::Resize:
    case QEvent::Show:
    case QEvent::Hide:
    case QEvent::ZOrderChange:
        if (obj->isWidgetType()
            && (obj->parent() == this || qobject_cast<VfoLevelBar*>(obj) != nullptr)) {
            refreshLevelBarSurfaces();
        }
        break;
    default:
        break;
    }

    // This pan's slice flags (addVfoWidget): the marker triangle sits at the
    // flag's bottom edge.
    if (obj->parent() == this && qobject_cast<VfoWidget*>(obj)) {
        switch (ev->type()) {
        case QEvent::Resize:
        case QEvent::Move:
        case QEvent::Show:
        case QEvent::Hide:
            markOverlayDirty();
            break;
        default:
            break;
        }
        return false;
    }

    // Roundtable plan Task 15: the room tags keep clear of the pan's
    // toolbar (drawRoundtableTags), so when it collapses, moves, shows or
    // hides they are laid out again; the GPU path's overlay is cached.
    switch (ev->type()) {
    case QEvent::Move:
    case QEvent::Resize:
    case QEvent::Show:
    case QEvent::Hide:
        if ((!m_roundtableTags.isEmpty() || m_roundtableCard.kind != RoundtableCardModel::Kind::Quiet)
            && obj->inherits("NereusSDR::SpectrumOverlayPanel")) {
            refreshRoundtableTagLayer();
        }
        break;
    default:
        break;
    }

    // Phase 3Q-8: clicks on the disconnect-overlay label open the connection panel.
    if (obj == m_disconnectLabel) {
        if (ev->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(ev);
            if (me->button() == Qt::LeftButton) {
                emit disconnectedClickRequest();
                return true;
            }
        }
        return false;
    }

    if (obj == m_mouseOverlay) {
        switch (ev->type()) {
        case QEvent::MouseMove: {
            auto* me = static_cast<QMouseEvent*>(ev);
            mouseMoveEvent(me);
            // Propagate cursor from SpectrumWidget to the overlay
            m_mouseOverlay->setCursor(cursor());
            return true;
        }
        case QEvent::MouseButtonPress:
            mousePressEvent(static_cast<QMouseEvent*>(ev));
            return true;
        case QEvent::MouseButtonRelease:
            mouseReleaseEvent(static_cast<QMouseEvent*>(ev));
            return true;
        case QEvent::MouseButtonDblClick:
            mousePressEvent(static_cast<QMouseEvent*>(ev));
            return true;
        case QEvent::Wheel:
            wheelEvent(static_cast<QWheelEvent*>(ev));
            return true;
        case QEvent::Leave:
            m_mouseInWidget = false;
            markOverlayDirty();  // the cursor readout goes
            return true;
        default:
            break;
        }
    }
    return SpectrumBaseClass::eventFilter(obj, ev);
}

// ---- AetherSDR panadapter interaction model ----
// Hit-test priority from AetherSDR SpectrumWidget.cpp:824-1128
// Filter edge drag, passband slide-to-tune, divider drag, dBm drag, click-to-tune

// ===========================================================================
// Notch (TNF) geometry -- design sections 8.1 and 8.2
// ===========================================================================
// Both notch paint sites and the interaction layer use the shared panel
// layout, including the same spectrum boundary in CPU and GPU builds.
QRect SpectrumWidget::notchSpecRect() const
{
    return spectrumLayout().spectrum;
}

// ===========================================================================
// Notch (TNF) interaction -- design section 7
// ===========================================================================

// From Thetis console.cs:49039 [v2.10.3.15]: if (nHpx - nLpx > 8)
static constexpr int kNotchEdgeZoneMinPx = 8;
// From Thetis console.cs:49042 [v2.10.3.15]: if (Math.Abs(e.X - nLpx) < 4)
// and console.cs:49047 [v2.10.3.15]: else if (Math.Abs(e.X - nHpx) < 4)
static constexpr int kNotchEdgeGrabPx = 4;

const SpectrumWidget::NotchMarker* SpectrumWidget::notchMarkerById(int id) const
{
    for (const NotchMarker& n : m_notchMarkers) {
        if (n.id == id) {
            return &n;
        }
    }
    return nullptr;
}

// Pixel-space port of Thetis MNotchDB.NotchThatSurroundsFrequencyInBW:
// first-found in list order, with the pad applied only when the notch is
// narrower than twice the pad.  AetherSDR's nearest-centre tnfAtPixel
// (src/gui/SpectrumWidget.cpp:13648-13681 [@c6481cbf]) is deliberately NOT
// what governs here; design section 7.3.
//
// From Thetis radio.cs:4296-4325 [v2.10.3.15]
//MW0LGE return first notch found that surrounds a given frequency in the given bandwidth
//   [original inline comment from radio.cs:4296]
//MW0LGE return list of notches in given bandwidth
//notch is included if filter width is enough to be within the BW
//   [original inline comments from radio.cs:4274-4275, the NotchesInBW
//   prefilter this folds in]
//
// The call site supplies the arguments: Thetis passes HzInNPixels(1) as the
// pad ("we pad it with 1pixel worth of hz to make it selectable at low
// zoom", console.cs:49920 [v2.10.3.15]) and widens the bandwidth window by
// _max_filter_width on both sides (console.cs:49921 [v2.10.3.15]).
int SpectrumWidget::notchAtPixel(int x, const QRect& specRect) const
{
    if (m_notchMarkers.isEmpty() || specRect.width() <= 0) {
        return -1;
    }
    // Off-screen rejection: neither hzToX nor xToHz clamps, so a pixel
    // outside the plot maps to a frequency outside the displayed span.
    if (x < specRect.left() || x > specRect.right()) {
        return -1;
    }

    const double freqHz = xToHz(x, specRect);
    const double padHz  = m_bandwidthHz / static_cast<double>(specRect.width());
    const double windowLowHz  = m_centerHz - m_bandwidthHz / 2.0
                                - NotchModel::kMaxNotchWidthHz;
    const double windowHighHz = m_centerHz + m_bandwidthHz / 2.0
                                + NotchModel::kMaxNotchWidthHz;

    for (const NotchMarker& n : m_notchMarkers) {
        const double centreHz = n.freqMhz * 1.0e6;
        const double halfHz   = n.widthHz / 2.0;

        // NotchesInBW inclusive edge overlap.
        // From Thetis radio.cs:4286 [v2.10.3.15]
        if (centreHz + halfHz < windowLowHz) {
            continue;
        }
        if (centreHz - halfHz > windowHighHz) {
            continue;
        }

        double lowHz  = centreHz - halfHz;
        double highHz = centreHz + halfHz;
        // From Thetis radio.cs:4310 [v2.10.3.15]:
        //   if (n.FWidth < (nPadWidth * 2))
        if (n.widthHz < padHz * 2.0) {
            lowHz  -= padHz;
            highHz += padHz;
        }
        if (freqHz >= lowHz && freqHz <= highHz) {
            return n.id;
        }
    }
    return -1;
}

int SpectrumWidget::notchAtPixelForTest(int x) const
{
    return notchAtPixel(x, notchSpecRect());
}

// Edge-vs-centre discrimination for a press on a notch.
// From Thetis console.cs:49024-49067 [v2.10.3.15]
//NOTCH MW0LGE  [original section marker from console.cs:48981]
SpectrumWidget::NotchGrab SpectrumWidget::notchGrabAt(
    int id, int x, bool shiftHeld, const QRect& specRect) const
{
    const NotchMarker* n = notchMarkerById(id);
    if (!n || specRect.width() <= 0) {
        return NotchGrab::None;
    }

    const double centreHz = n->freqMhz * 1.0e6;

    // upper and lower sides of the notch
    //   [original comment from console.cs:49024]
    const double dL = centreHz - (n->widthHz / 2.0);
    const double dH = centreHz + (n->widthHz / 2.0);

    // convert the upper and lower sides into pixels from left edge of pnlDisplay
    //   [original comment from console.cs:49028]
    const int nLpx = hzToX(dL, specRect);
    const int nHpx = hzToX(dH, specRect);

    bool bNearEdge = false;

    // default this based on which side of middle the mouse is
    // so that we get inuative feeling when using shift modifier to resize
    // ie we are not draggin an edge
    //   [original comments from console.cs:49034-49036]
    NotchGrab grab = (xToHz(x, specRect) >= centreHz) ? NotchGrab::HighEdge
                                                      : NotchGrab::LowEdge;

    if (nHpx - nLpx > kNotchEdgeZoneMinPx) {
        // ok, the edges are far enough appart in pixels to actually check to see if we are over low or high side
        //   [original comment from console.cs:49041]
        if (std::abs(x - nLpx) < kNotchEdgeGrabPx) {
            grab = NotchGrab::LowEdge;
            bNearEdge = true;
        } else if (std::abs(x - nHpx) < kNotchEdgeGrabPx) {
            grab = NotchGrab::HighEdge;
            bNearEdge = true;
        }
    }

    // can also hold shift drag to resize the notch
    //   [original comment from console.cs:49056]
    // near edge of notch, let us drag the width
    //   [original comment from console.cs:49058]
    // drag whole notch, as we are not near the edge
    //   [original comment from console.cs:49064]
    return (bNearEdge || shiftHeld) ? grab : NotchGrab::Centre;
}

SpectrumWidget::NotchGrab SpectrumWidget::notchGrabAtForTest(
    int id, int x, bool shiftHeld) const
{
    return notchGrabAt(id, x, shiftHeld, notchSpecRect());
}

// Notch right-click menu.  Contents from AetherSDR
// src/gui/SpectrumWidget.cpp:8517-8572 [@c6481cbf], minus the Depth
// submenu and the Permanent toggle: WDSP's NBP notch database carries
// neither, so per design section 1.2 the per-notch Active flag takes the
// Permanent slot.  Thetis has no notch menu at all: it suppresses every
// right-click action while a notch is highlighted (console.cs:49615-49616
// [v2.10.3.15]), so the whole surface is AetherSDR's.
void SpectrumWidget::buildNotchContextMenu(int id, QMenu& menu)
{
    const NotchMarker* n = notchMarkerById(id);
    if (!n) {
        return;
    }
    const double freqMhz = n->freqMhz;
    const int    widthHz = qRound(n->widthHz);
    const bool   active  = n->active;

    // Info header.  AetherSDR renders it as a disabled QWidgetAction with
    // a two-line styled label (src/gui/SpectrumWidget.cpp:8521-8545
    // [@c6481cbf]); a disabled QAction carries the same text with no
    // styling to maintain.
    QAction* info = menu.addAction(QString("%1 MHz    %2 Hz")
                                       .arg(freqMhz, 0, 'f', 6)
                                       .arg(widthHz));
    info->setEnabled(false);
    menu.addSeparator();

    // From AetherSDR src/gui/SpectrumWidget.cpp:8548-8554 [@c6481cbf]
    //
    // Presets below the filter's achievable minimum are disabled, not hidden,
    // so the floor is visible rather than mysterious.
    //
    // 2026-08-02 bench (JJ): the list was offered unconditionally, and 50 Hz
    // is below the minimum at our default nc of 4096
    // (min_width = 1600 / (nc / 256) * (rate / 48000) = 100 Hz,
    // third_party/wdsp/src/nbp.c:88). WDSP's autoincr defaults on
    // (RXA.c:105; Thetis ships chkMNFAutoIncrease.Checked = true,
    // setup.designer.cs:44197) and silently widens a sub-minimum notch back
    // to the minimum (nbp.c:122-125). So picking 50 Hz stored 50, drew a
    // 50 Hz marker and notched 100 Hz: the menu, the marker, the settings
    // table and the DSP all disagreed with no indication.
    //
    // Thetis has no preset list at all (it uses the udMNFWidth spinner) and
    // its own widths are 200 and 100, both at or above the floor, so this
    // list is a NereusSDR addition and this clamp is what makes it honest.
    // To go genuinely narrower, raise nc: 8192 gives 50 Hz, 16384 gives 25,
    // at proportional filter cost on every channel.
    const int minWidthHz = static_cast<int>(std::ceil(m_notchMinWidthHz));
    QMenu* widthMenu = menu.addMenu(QStringLiteral("Width"));
    for (int presetHz : {50, 100, 200, 500}) {
        const bool realisable = (presetHz >= minWidthHz);
        QAction* a = widthMenu->addAction(
            realisable ? QString("%1 Hz").arg(presetHz)
                       : QString("%1 Hz  (min %2 Hz)").arg(presetHz).arg(minWidthHz),
            this,
            [this, id, presetHz]() {
                emit notchWidthRequested(id, presetHz);
            });
        a->setCheckable(true);
        a->setChecked(widthHz == presetHz);
        a->setEnabled(realisable);
        if (!realisable) {
            a->setToolTip(
                QStringLiteral("Below the narrowest notch this filter can "
                               "realise (%1 Hz). Raise the DSP filter size to "
                               "go narrower.").arg(minWidthHz));
        }
    }

    menu.addSeparator();
    // Replaces AetherSDR's Make Permanent / Make Temporary pair
    // (src/gui/SpectrumWidget.cpp:8565-8571 [@c6481cbf]) with the WDSP
    // notch's own active flag (third_party/wdsp/src/nbp.c:362,
    // RXANBPAddNotch takes fcenter / fwidth / active only).
    menu.addAction(active ? QStringLiteral("Bypass Notch")
                          : QStringLiteral("Activate Notch"),
                   this, [this, id, active]() {
                       emit notchActiveRequested(id, !active);
                   });

    menu.addSeparator();
    // From AetherSDR src/gui/SpectrumWidget.cpp:8547 [@c6481cbf]
    // ("Remove TNF").
    menu.addAction(QStringLiteral("Remove Notch"), this,
                   [this, id]() { emit notchRemoveRequested(id); });
}

// ---- Task 19: Ctrl-drag dBm-range zoom (dBm strip, right edge) ----
//
// Bounds ported verbatim -- these are upstream's own numbers, not invented
// for NereusSDR. The sibling wheel-zoom gesture a few hundred lines below
// (mx >= stripX wheelEvent branch) inlines a DIFFERENT, NereusSDR-local
// bound (qBound(10.0f, ..., 200.0f)) for the same "dynamic range" field;
// that is pre-existing code this task does not touch. This task's own
// gesture uses upstream's clampDbmRangeForBottom, and upstream's bound is
// 180, not 200 -- see tst_dbm_range_drag.cpp's clampsAtMaximum test, which
// specifically pins 180 to catch a copy-paste of the wheel gesture's 200.
//
// From AetherSDR SpectrumWidget.cpp:337-340 [@1872028c]:
//   static constexpr float kMinDisplayDbm = -180.0f;
//   static constexpr float kMaxDisplayDbm = 80.0f;
//   static constexpr float kMinDisplayRangeDb = 10.0f;
//   static constexpr float kMaxDisplayRangeDb = 180.0f;
static constexpr float kMinDisplayDbm = -180.0f;
static constexpr float kMaxDisplayDbm = 80.0f;
static constexpr float kMinDisplayRangeDb = 10.0f;
static constexpr float kMaxDisplayRangeDb = 180.0f;

// From AetherSDR SpectrumWidget.cpp:389-397 [@1872028c]
static float clampDbmBottom(float bottomDbm)
{
    if (!std::isfinite(bottomDbm)) {
        return kMinDisplayDbm;
    }
    return std::clamp(bottomDbm,
                      kMinDisplayDbm,
                      kMaxDisplayDbm - kMinDisplayRangeDb);
}

// From AetherSDR SpectrumWidget.cpp:399-410 [@1872028c]
static float clampDbmRangeForBottom(float bottomDbm, float rangeDb)
{
    bottomDbm = clampDbmBottom(bottomDbm);
    if (!std::isfinite(rangeDb)) {
        rangeDb = kMinDisplayRangeDb;
    }
    const float maxRangeForBottom =
        std::min(kMaxDisplayRangeDb, kMaxDisplayDbm - bottomDbm);
    return std::clamp(rangeDb,
                      kMinDisplayRangeDb,
                      std::max(kMinDisplayRangeDb, maxRangeForBottom));
}

namespace {

// From AetherSDR src/gui/SpectrumWidget.cpp:519-526 [@1e0718ad]
int receiverInteriorGrabPx(int loX, int hiX, int grabPx, int minBodyPx)
{
    const int widthPx = std::abs(hiX - loX);
    if (widthPx <= minBodyPx) {
        return 0;
    }
    return std::min(grabPx, (widthPx - minBodyPx - 1) / 2);
}

// -1 low edge, +1 high edge, 0 neither.
// From AetherSDR src/gui/SpectrumWidget.cpp:528-556 [@1e0718ad]
int receiverEdgeHitAtPixel(int mx, int loX, int hiX, int grabPx, int minBodyPx)
{
    const int left = std::min(loX, hiX);
    const int right = std::max(loX, hiX);
    const bool insidePassband = mx >= left && mx <= right;
    if (insidePassband && right - left <= minBodyPx) {
        return 0;
    }

    const int insideGrabPx = receiverInteriorGrabPx(loX, hiX, grabPx, minBodyPx);
    const bool lowIsLeft = loX <= hiX;
    const bool lowHit = lowIsLeft
        ? (mx >= loX - grabPx && mx <= loX + insideGrabPx)
        : (mx >= loX - insideGrabPx && mx <= loX + grabPx);
    const bool highHit = lowIsLeft
        ? (mx >= hiX - insideGrabPx && mx <= hiX + grabPx)
        : (mx >= hiX - grabPx && mx <= hiX + insideGrabPx);

    if (lowHit && highHit) {
        return (std::abs(mx - loX) <= std::abs(mx - hiX)) ? -1 : 1;
    }
    if (lowHit) {
        return -1;
    }
    if (highHit) {
        return 1;
    }
    return 0;
}

} // namespace

// Receiver grab (2026-10-18). The press and the hover cursor both ask this.
//
// Each receiver this pan shows offers its filter edges (AetherSDR's
// filterEdgeHitAtPixel: 8 px outside the band, shrinking inside it so 6 px
// of body remain), its band body, and a strip 8 px either side of its center
// line over the spectrum (which covers the triangle under its flag). Within
// that strip the center line wins over the receiver's own edges, so a press
// on the line or triangle tunes even when an edge lies a pixel away; outside
// it the edges resize. The selected receiver is tested first and wins any
// overlap; then the others, topmost first. sliceMarkerGeometry() lists them in paint order with the
// selected one last, so walking it backwards is exactly that order.
//
// Only the selected receiver's edges resize; on any other receiver the edges
// tune like the body does (AetherSDR activates the receiver and starts a
// resize, src/gui/SpectrumWidget.cpp:9935-9944 [@1e0718ad]; NereusSDR's
// edges on a receiver that is not selected are grey, so a press there is a
// grab of the receiver, not of its filter).
SpectrumWidget::ReceiverGrab
SpectrumWidget::receiverGrabAt(int mx, int my, const QRect& specRect) const
{
    const QVector<SliceMarkerGeometry> markers = sliceMarkerGeometry();
    for (int i = markers.size() - 1; i >= 0; --i) {
        const SliceMarkerGeometry& g = markers[i];
        const int centerX = hzToX(g.centreHz, specRect);
        const int loX = hzToX(g.originHz + g.filterLowHz, specRect);
        const int hiX = hzToX(g.originHz + g.filterHighHz, specRect);
        // The center line wins within its strip (2026-10-21): a filter edge
        // a pixel or two from the line (a 100 Hz low cut) would otherwise
        // turn every press on the line or its triangle into a resize.
        if (my >= specRect.top() && my <= specRect.bottom()
            && std::abs(mx - centerX) <= kReceiverCenterGrabPx) {
            return ReceiverGrab{ReceiverGrabPart::Tune, g};
        }
        const int edge = receiverEdgeHitAtPixel(mx, loX, hiX, kReceiverEdgeGrabPx,
                                                kReceiverMinBodyPx);
        if (edge != 0) {
            if (!g.active) {
                return ReceiverGrab{ReceiverGrabPart::Tune, g};
            }
            return ReceiverGrab{edge < 0 ? ReceiverGrabPart::LowEdge
                                         : ReceiverGrabPart::HighEdge, g};
        }
        if (mx >= std::min(loX, hiX) && mx <= std::max(loX, hiX)) {
            return ReceiverGrab{ReceiverGrabPart::Tune, g};
        }
    }
    return ReceiverGrab{};
}

void SpectrumWidget::beginReceiverDrag(int sliceIndex, bool viaFlag, double centerHz,
                                       int pressX)
{
    // From AetherSDR src/gui/SpectrumWidget.cpp:9966-9967, 10004 [@1e0718ad]:
    // m_vfoDragOffsetHz = xToMhz(mx) - the slice's frequency.
    // NereusSDR keeps the receiver's frequency and the press column instead
    // (2026-10-21), so the drag moves by the cursor's travel whatever the
    // view does in between: a pan that re-centers under the press (a
    // receiver from another stream being selected) does not retune by the
    // jump.
    m_receiverDrag.sliceIndex = sliceIndex;
    m_receiverDrag.viaFlag = viaFlag;
    m_receiverDrag.pressHz = centerHz;
    m_receiverDrag.pressX = pressX;
    m_receiverDrag.moved = false;
    int step = m_stepHz;
    if (viaFlag) {
        if (const VfoWidget* flag = m_vfoWidgets.value(sliceIndex, nullptr)) {
            step = flag->stepHz();
        }
    }
    m_receiverDrag.stepHz = std::max(1, step);
}

void SpectrumWidget::moveReceiverDrag(int mx, const QRect& specRect)
{
    // Band stack plan Task 11: within a click's travel of a tick this is still
    // a recall and nothing moves. Past it, the slide starts as any other does.
    if (!m_bandStackPressTick.isEmpty()) {
        if (std::abs(mx - m_receiverDrag.pressX) <= kBandStackTickHitPx) {
            return;
        }
        m_bandStackPressTick.clear();
        if (m_bandStackPressActivates) {
            m_bandStackPressActivates = false;
            if (VfoWidget* flag = m_vfoWidgets.value(m_receiverDrag.sliceIndex, nullptr)) {
                flag->requestActivation();
            }
        }
    }
    // A press with no horizontal travel does not retune: snapping alone
    // would otherwise move a receiver that sits off the step grid. Once the
    // cursor has left the press column, every move tunes, a return to that
    // column included.
    if (!m_receiverDrag.moved) {
        if (mx == m_receiverDrag.pressX) {
            return;
        }
        m_receiverDrag.moved = true;
    }
    // Withheld while this pan shows transmit, as requestTune is.
    if (m_moxOverlay) {
        return;
    }
    VfoWidget* flag = m_vfoWidgets.value(m_receiverDrag.sliceIndex, nullptr);
    // A locked receiver, or one this window only listens to, does not move,
    // as its flag's wheel refuses.
    if (flag && (flag->isLocked() || flag->isListening())) {
        return;
    }
    // The receiver's frequency at the press plus the cursor's travel since,
    // at the view's current Hz per pixel. Without CTUN the view scrolls to
    // keep the receiver 10% inside its edges (setVfoFrequency); the drag
    // goes on by its travel across that scroll rather than chasing the
    // cursor's new place in the moved view.
    const double hzPerPx = m_bandwidthHz / std::max(1, specRect.width());
    const double step = m_receiverDrag.stepHz;
    const double hz = std::round((m_receiverDrag.pressHz
                                  + (mx - m_receiverDrag.pressX) * hzPerPx) / step) * step;
    if (m_receiverDrag.viaFlag) {
        if (flag) {
            flag->tuneFromDrag(hz);
        }
        return;
    }
    requestTune(hz);
}

void SpectrumWidget::mousePressEvent(QMouseEvent* event)
{
    m_bandStackPressTick.clear();
    m_bandStackPressActivates = false;
    m_bandStackTickMenuPressed = false;

    // Phase 3Q-8: while disconnected, swallow all left-clicks and signal
    // MainWindow to open the ConnectionPanel instead.
    if (m_connState != ConnectionState::Connected
        && event->button() == Qt::LeftButton) {
        emit disconnectedClickRequest();
        return;
    }

    // iPhone app plan Task 78: a click on another device's slice label says
    // whose it is; it tunes nothing and starts no drag.
    if (event->button() == Qt::LeftButton) {
        const QPoint at = event->position().toPoint();
        for (const ForeignSliceMarker& m : m_foreignMarkers) {
            const QRect label = m_foreignLabelRects.value(m.sliceId);
            if (label.isValid() && label.contains(at)) {
                emit foreignMarkerClicked(m.sliceId, foreignMarkerExplanation(m));
                event->accept();
                return;
            }
        }
    }

    const SpectrumLayout layout = spectrumLayout();
    const int specH = layout.spectrum.height();
    const int dividerY = layout.divider.top();
    const QRect specRect = layout.spectrum;
    int mx = static_cast<int>(event->position().x());
    int my = static_cast<int>(event->position().y());

    // Double-click on off-screen indicator → recenter pan on VFO
    if (event->type() == QEvent::MouseButtonDblClick
        && event->button() == Qt::LeftButton
        && m_vfoOffScreen != VfoOffScreen::None) {
        if ((m_vfoOffScreen == VfoOffScreen::Left && mx < specRect.left() + 60)
            || (m_vfoOffScreen == VfoOffScreen::Right && mx > specRect.right() - 60)) {
            recenterOnVfo();
            return;
        }
    }

    if (event->button() == Qt::RightButton) {
        // The dBm strip claims right-press first: on that strip a right drag
        // adjusts the RANGE (Thetis gridmaxadjust, PanDisplay.cs:4424-4431
        // [v2.10.3.15]), and the notch / spot / overlay menus below would
        // otherwise swallow it before the strip hit-test further down ever
        // ran. The strip is 36 px of the right edge above the divider, so
        // this takes nothing away from the menus.
        {
            if (isOnDbmStrip(QPoint(mx, my))) {
                m_draggingDbmRange = true;
                m_dragStartY       = my;
                m_dragStartRef     = m_refLevel;
                m_dragStartFloor   = m_refLevel - m_dynamicRange;
                setCursor(Qt::SizeVerCursor);
                event->accept();
                return;
            }
        }

        // Ctrl + right-click adds a notch at the clicked frequency; Shift
        // makes it narrow.  Checked before the spot menu and the overlay
        // menu, so plain right-click behaviour is unchanged when Ctrl is
        // not held (design section 7.3).
        //
        // From Thetis console.cs:49614-49646 [v2.10.3.15]:
        //   case MouseButtons.Right: -> if (Common.CtrlKeyDown) ->
        //   AddNotch(dFreq, rx).  The "add notch from cross hair mode with
        //   middle mouse" comment at console.cs:49633 is stale: the only
        //   MouseButtons.Middle branch (console.cs:49725) toggles active or
        //   removes on Shift, and never adds (design section 7.1).
        //
        // Both Control and Meta count: macOS swaps them, so the physical
        // Ctrl key arrives as Qt::MetaModifier.  The zoom wheel below
        // already accepts either.
        const bool notchCtrlHeld =
            (event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier)) != 0;
        if (notchCtrlHeld && my < specH && mx <= specRect.right()) {
            const bool narrow = (event->modifiers() & Qt::ShiftModifier) != 0;
            emit notchCreateRequested(xToHz(mx, specRect), narrow);
            event->accept();
            return;
        }

        if (event->modifiers() == Qt::NoModifier && m_roundtableTagDisplay != RoundtableTagDisplay::Hidden) {
            for (const RoundtableTagHit& hit : std::as_const(m_roundtableTagHits)) {
                if (hit.rect.contains(QPoint(mx, my)) && !hit.roomIds.isEmpty()
                    && hit.roomIds.first().startsWith(QLatin1String("frequency:"))) {
                    // The short menu, before the pan's own menus (D36). A fold has none.
                    if (!hit.folded) {
                        emit roundtableTagMenuRequested(hit.roomIds.first(), event->globalPosition().toPoint());
                    }
                    event->accept();
                    return;
                }
            }
        }

        // Right-click on a notch marker opens the notch menu.  Thetis
        // suppresses every other right-click action while a notch is
        // highlighted:
        // if we have a notch highlighted, then all other right click is ignored
        //   [original comment from console.cs:49615, guarding the return at
        //   console.cs:49616 [v2.10.3.15]].  NereusSDR fills that suppressed
        //   slot with AetherSDR's notch menu rather than doing nothing.
        if (my < specH && mx <= specRect.right()) {
            const int hitNotch = notchAtPixel(mx, specRect);
            if (hitNotch >= 0) {
                // From Longpath src/gui/ConnectionPanel.cpp:1536-1570 [@383f058]
                ScopedChildWidget<QMenu> menuOwner(this);   // stirbt nicht mit dem Rahmen, siehe ScopedChildWidget.h
                QMenu& menu = *menuOwner.get();
                buildNotchContextMenu(hitNotch, menu);
                menu.exec(event->globalPosition().toPoint());
                // Das Elternteil kann waehrend exec() gestorben sein — dann ist
                // auch das Menue weg und `this` eine Leiche. Siehe ScopedChildWidget.h.
                if (!menuOwner) { return; }
                event->accept();
                return;
            }
        }

        // 2026-05-12 bench fix (Gaps #3 + #5 — right-click context menu
        // on spot labels + memory-spot variant).  Ported from
        // AetherSDR SpectrumWidget.cpp:1779-1822 [@0cd4559].  Without
        // this the right-click always falls through to the overlay
        // menu (waterfall colors / ref level / etc.) even when the
        // user is clearly targeting a spot label.
        //
        // Menu actions (non-Memory source):
        //   - Tune to <call>         -> frequencyClicked(hz)
        //   - Copy Callsign          -> clipboard
        //   - Lookup on QRZ          -> this window's QRZ container
        //   - Remove Spot            -> spotRemoveRequested(index)
        // Memory source replaces the menu with a single action that
        // applies the memory (different verb: "Apply <call>"), matching
        // upstream behaviour.
        if (m_showSpots) {
            const QPoint hitPos(mx, my);
            int hitMarkerIdx = -1;
            for (int i = 0; i < m_spotClickRects.size(); ++i) {
                if (m_spotClickRects[i].rect.contains(hitPos)) {
                    hitMarkerIdx = m_spotClickRects[i].markerIndex;
                    break;
                }
            }
            if (hitMarkerIdx >= 0 && hitMarkerIdx < m_spotMarkers.size()) {
                // Rotor control plan Task 8: the menu is built by
                // buildSpotContextMenu, so a test can read it.
                // From Longpath src/gui/ConnectionPanel.cpp:1536-1570 [@383f058]
                ScopedChildWidget<QMenu> menuOwner(this);   // stirbt nicht mit dem Rahmen, siehe ScopedChildWidget.h
                QMenu& menu = *menuOwner.get();
                buildSpotContextMenu(hitMarkerIdx, menu);
                menu.exec(event->globalPosition().toPoint());
                // Das Elternteil kann waehrend exec() gestorben sein — dann ist
                // auch das Menue weg und `this` eine Leiche. Siehe ScopedChildWidget.h.
                if (!menuOwner) { return; }
                event->accept();
                return;
            }
        }

        // Band stack plan Task 11: a right-click on a tick opens its entry's
        // menu (V17). The window may run the menu here, so the pan can be gone
        // by the time it returns.
        {
            const QString tick = bandStackTickAt(mx, my, specRect);
            if (!tick.isEmpty()) {
                m_bandStackTickMenuPressed = true;
                const QPointer<SpectrumWidget> guard(this);
                emit bandStackTickContext(tick, event->globalPosition().toPoint());
                if (!guard) {
                    return;
                }
                event->accept();
                return;
            }
        }

        // Show overlay menu on right-click (default — not on a spot).
        if (!m_overlayMenu) {
            m_overlayMenu = new SpectrumOverlayMenu(this);
            // Display pill plan Task 19 (design section 7): the menu holds
            // the dB range, CTUN, "Add notch here" and the line that opens
            // the pan's Display pill. Its scheme, gain, black, fill and 3D
            // rows, and their connections to DisplaySettingsModel, went
            // with the trim: the pill holds those controls.
            //
            // Ref Level and Dyn Range are requests. The range is the
            // band's, kept in the band store (design S9), so this widget
            // does not take it here: it asks (bandRangeRequested), the
            // window stores it for the pan's band, and the store sets the
            // pan's range (setReceiveDbmRange). Ref Level moves the
            // ceiling and keeps the span; Dyn Range keeps the ceiling and
            // moves the floor. The connection is direct, so the answer is
            // in by the time the emit returns, and the menu is then read
            // again from the pan: a request that was not taken goes back.
            //
            // Keyed, the pan shows the transmit grid, which is not the
            // band's. The two rows then move that live grid as they did
            // before the trim (through the display model's setters, which
            // land in setRefLevel() / setDynamicRange(): the same live
            // range, model follow and keyed-save protection the dB strip
            // uses) and ask for nothing, so nothing is stored for the
            // band and the receive range comes back at un-key.
            connect(m_overlayMenu, &SpectrumOverlayMenu::refLevelChanged,
                    this, [this](float dBm) {
                        if (m_moxOverlay) {
                            m_displaySettings->setRefLevel(dBm);
                        } else {
                            emit bandRangeRequested(dBm - m_dynamicRange, dBm);
                        }
                        seedOverlayMenu();
                    });
            connect(m_overlayMenu, &SpectrumOverlayMenu::dynRangeChanged,
                    this, [this](float dB) {
                        if (m_moxOverlay) {
                            m_displaySettings->setDynamicRange(dB);
                        } else {
                            emit bandRangeRequested(m_refLevel - dB, m_refLevel);
                        }
                        seedOverlayMenu();
                    });
            connect(m_overlayMenu, &SpectrumOverlayMenu::displaySettingsRequested,
                    this, &SpectrumWidget::displayPillRequested);
            connect(m_overlayMenu, &SpectrumOverlayMenu::ctunChanged,
                    this, [this](bool v) { setCtunEnabled(v); });
            // Plan decision D-e: the empty-pan "add a notch here" row.
            // The overlay-menu route always places the default width, so
            // narrow is false; Ctrl + Shift + right-click on the pan is
            // the narrow variant.
            connect(m_overlayMenu, &SpectrumOverlayMenu::notchAddRequested,
                    this, [this](double freqHz) {
                        emit notchCreateRequested(freqHz, false);
                    });
            // Live refresh: while the popup stays open, a range change
            // from anywhere else (the band store, the dB strip, the
            // Display pill, a key edge) is shown at once. The reseed
            // reads the model's own current state and blocks the popup's
            // signals while it does, so it can never feed a popup signal
            // back out. isVisible() skips it while the popup is closed;
            // the next right-click seeds it anyway.
            auto refreshOverlayMenuFromModel = [this]() {
                if (!m_overlayMenu->isVisible()) { return; }
                seedOverlayMenu();
            };
            connect(m_displaySettings, &DisplaySettingsModel::refLevelChanged,
                    this, refreshOverlayMenuFromModel);
            connect(m_displaySettings, &DisplaySettingsModel::dynamicRangeChanged,
                    this, refreshOverlayMenuFromModel);
        }
        seedOverlayMenu();
        m_overlayMenu->setCtunAvailable(m_ctunAvailable, m_ctunHeldReason);
        // The frequency under the cursor, captured at popup time: the
        // popup outlives the press, and by the time the button is clicked
        // the pointer has moved onto the popup itself.
        m_overlayMenu->setNotchAddFrequency(xToHz(mx, specRect));

        // Clamp onto the screen before showing.
        //
        // Qt constrains a QMenu to the screen on its own but does NOT do the
        // same for a plain QWidget carrying Qt::Popup, which is what
        // SpectrumOverlayMenu is: asked for a y near the bottom edge it is
        // placed there verbatim and its body hangs off the screen. That never
        // showed while there was one full-height pan whose top sat high on the
        // display; on the LOWER pan of a 2v layout -- right-clicking its
        // waterfall, which is exactly what an operator does when they want the
        // waterfall controls -- the panel opened below the visible area.
        // Bench-reported 2026-07-28: "I have now lost the ability to adjust the
        // second RX waterfall via the right click menu."
        //
        // adjustSize() first: on the very first right-click the popup has never
        // been laid out, so size() would still be the default and the clamp
        // would be computed against the wrong height.
        const QPoint desired = event->globalPosition().toPoint();
        m_overlayMenu->adjustSize();
        const QScreen* screen = QGuiApplication::screenAt(desired);
        if (!screen) { screen = QGuiApplication::primaryScreen(); }
        m_overlayMenu->move(PopupPlacement::clampToAvailable(
            desired, m_overlayMenu->size(),
            screen ? screen->availableGeometry() : QRect()));
        m_overlayMenu->show();
        return;
    }

    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }

    // Roundtable plan Task 14: a legacy server's tag tunes the active slice to
    // its room; a frequency tag views it (overlay design D21); a +N fold lists
    // its rooms. The band itself tunes below as always and leaves the inspector as
    // it is (D27).
    if (roundtableTagClick(QPoint(mx, my), event->globalPosition().toPoint())) {
        event->accept();
        return;
    }

    // Phase 3J-2 Task E1: spot label / cluster badge hit-test.
    // Click on a spot label → tune to that frequency and notify spot
    // sources via spotTriggered(index). Click on a cluster badge (+N)
    // → show popup menu of the collapsed spots.
    // From AetherSDR src/gui/SpectrumWidget.cpp:1623-1644 [@0cd4559]
    if (m_showSpots) {
        const QPoint pos(mx, my);
        for (const auto& hr : m_spotClickRects) {
            if (hr.rect.contains(pos)) {
                // NereusSDR signal contract: frequencyClicked(double hz).
                // AetherSDR emits MHz; multiply by 1e6 to match Hz signature.
                // Rotor control plan Task 8: through tuneToSpot, for
                // auto-turn.
                if (hr.markerIndex >= 0 && hr.markerIndex < m_spotMarkers.size()) {
                    // Tuning can refresh the markers before the mode change.
                    const SpotMarker sm = m_spotMarkers[hr.markerIndex];
                    tuneToSpot(hr.freqMhz * 1.0e6, sm.callsign, sm.bearingDeg, sm.index);
                    // Notify the radio that a spot was clicked (#341)
                    emit spotTriggered(sm.index);
                } else {
                    requestTune(hr.freqMhz * 1.0e6);
                }
                event->accept();
                return;
            }
        }
        // Click on a cluster badge → show popup with collapsed spots
        for (const auto& cluster : m_spotClusters) {
            if (cluster.rect.contains(pos)) {
                showSpotClusterPopup(cluster, mapToGlobal(pos));
                event->accept();
                return;
            }
        }
    }

    // 1. dBm scale strip — right edge. Arrow row adjusts ref level,
    // body is drag-pan. From AetherSDR SpectrumWidget.cpp:1712-1745 [@0cd4559]
    // Sub-epic E: hit-test against the actual dBm-strip width, not the
    // effectiveStripW() layout reservation (which widens to 72px when paused
    // to make room for the time-scale strip's UTC labels — but the dBm strip
    // itself stays at kDbmStripW = 36px wide).
    const int stripX = width() - kDbmStripW;
    if (mx >= stripX && effectiveStripW() > 0 && my < specH) {
        // Use FULL-WIDTH rect so stripRect() lands in the reserved zone.
        // Matches the rect passed to drawDbmScale in paintEvent.
        const QRect fullSpecRect(0, 0, width(), specH);
        const QRect strip    = NereusSDR::DbmStrip::stripRect(fullSpecRect, kDbmStripW);
        const QRect arrowRow = NereusSDR::DbmStrip::arrowRowRect(strip, kDbmArrowH);

        // Task 19: Ctrl-drag (Cmd/Meta too -- macOS swaps them, same
        // rationale as the notch-add modifier check above and the
        // Ctrl/Cmd+scroll bandwidth zoom in wheelEvent below) zooms the
        // dBm span instead of panning it. Checked ahead of the arrow-row
        // hit test, matching upstream precedence: a Ctrl-click landing on
        // the arrow row still starts a range-drag rather than nudging ref
        // level (upstream's controlClick branch runs before its
        // `if (y < DBM_ARROW_H)` arrow check).
        // From AetherSDR SpectrumWidget.cpp:9520-9550 [@1872028c]
        if (event->button() == Qt::LeftButton
            && (event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier))) {
            m_draggingDbmRangeZoom = true;
            m_dbmRangeDragStartY = my;
            m_dbmRangeDragStartRange = m_dynamicRange;
            m_dbmRangeDragStartBottom = m_refLevel - m_dynamicRange;
            setCursor(Qt::SizeVerCursor);
            return;
        }

        if (arrowRow.contains(mx, my)) {
            const int hit = NereusSDR::DbmStrip::arrowHit(mx, arrowRow);
            const float bottom = m_refLevel - m_dynamicRange;
            if (hit == 0) {
                // Up arrow: raise ref level by 10 dB, keep bottom fixed
                m_refLevel += 10.0f;
            } else if (hit == 1) {
                // Down arrow: lower ref level by 10 dB, keep bottom fixed
                m_refLevel -= 10.0f;
            }
            m_dynamicRange = m_refLevel - bottom;
            if (m_dynamicRange < 10.0f) {
                m_dynamicRange = 10.0f;
                m_refLevel = bottom + m_dynamicRange;
            }
            emit dbmRangeChangeRequested(m_refLevel - m_dynamicRange, m_refLevel);
            scheduleSettingsSave();
            markOverlayDirty();  // grid and dBm scale
            syncDisplaySettingsFromWidget(); // Task 18
            return;
        }

        // Below arrows: left pans the window, right stretches it.
        // From Thetis PanDisplay.cs:4105-4115 [v2.10.3.15] (left ->
        // gridminmaxadjust) and :4424-4431 (right -> gridmaxadjust).
        m_dragStartY   = my;
        m_dragStartRef = m_refLevel;
        if (event->button() == Qt::RightButton) {
            m_draggingDbmRange = true;
            m_dragStartFloor   = m_refLevel - m_dynamicRange;
        } else {
            m_draggingDbm = true;
        }
        // Task 16: captured unconditionally, same as m_dragStartRef above,
        // so mouseMoveEvent's 3D branch has a baseline regardless of which
        // mode is active when the press lands (mode cannot change mid-drag).
        m_dragStartDssFloorDepth = m_dssFloorDepth;
        setCursor(Qt::SizeVerCursor);
        return;
    }

    // 2. Divider bar (thin line) — resize spectrum/waterfall split up/down
    // Grab zone extends 6px above/below the 4px visual line for easier targeting
    static constexpr int kDividerGrab = 6;
    if (my >= dividerY - kDividerGrab && my < dividerY + kDividerH + kDividerGrab) {
        m_draggingDivider = true;
        setCursor(Qt::SplitVCursor);
        return;
    }

    // 3. Frequency scale bar (wider gray bar below divider) — zoom bandwidth left/right
    const int freqBarY = layout.frequency.top();
    if (my >= freqBarY && my < freqBarY + freqScaleHeight()) {
        // Sub-epic E: the LIVE button sits in the freq-scale row, so its
        // hit-test MUST run before the bandwidth-drag below grabs the click.
        // From AetherSDR SpectrumWidget.cpp:1655-1660 [@0cd4559]
        const QRect wfRect = layout.waterfallChrome;
        if (waterfallLiveButtonRect(wfRect).contains(event->position().toPoint())
            && event->button() == Qt::LeftButton) {
            setWaterfallLive(true);
            // Rewind (Task 24): live sound on the frequency before rewinding.
            emit dsrLiveRequested();
            event->accept();
            return;
        }

        m_draggingBandwidth = true;
        m_bwDragStartX = mx;
        m_bwDragStartBw = m_bandwidthHz;
        setCursor(Qt::SizeHorCursor);
        return;
    }

    // 3b. Notch (TNF) grab.  Thetis runs its notch block first inside
    // case MouseButtons.Left:, ahead of every filter drag, so a notch
    // marker sitting on a filter edge still drags as a notch.  The dBm
    // strip / divider / freq-scale rows above are NereusSDR chrome outside
    // the spectrum plot and keep their existing precedence, so the notch
    // test is guarded on my < specH.
    //
    // The press also writes m_selectedNotchId, so a press is
    // self-contained rather than relying on a prior hover, and the grab
    // latches the notch for the whole gesture: hover stops writing until
    // release, so an overlapping neighbour cannot steal the drag
    // (design section 7.3).
    //
    // From Thetis console.cs:48981-48998 [v2.10.3.15]
    //NOTCH MW0LGE  [original section marker from console.cs:48981]
    if (my < specH) {
        const int hitNotch = notchAtPixel(mx, specRect);
        if (m_selectedNotchId != hitNotch) {
            m_selectedNotchId = hitNotch;
            markOverlayDirty();
        }
        if (hitNotch >= 0) {
            const bool shiftHeld =
                (event->modifiers() & Qt::ShiftModifier) != 0;
            m_notchGrab = notchGrabAt(hitNotch, mx, shiftHeld, specRect);
            const NotchMarker* n = notchMarkerById(hitNotch);
            // the inital click point, delta is worked in mouse_move
            //   [original comment from console.cs:48997]
            m_notchDragStartX = mx;
            // From Thetis console.cs:49059 [v2.10.3.15] (width, edge drag)
            // and console.cs:49065 [v2.10.3.15] (centre, whole-notch drag).
            m_notchDragStartData = (m_notchGrab == NotchGrab::Centre)
                ? (n ? n->freqMhz * 1.0e6 : 0.0)
                : (n ? n->widthHz : 0.0);
            setCursor(Qt::SizeHorCursor);
            event->accept();
            return;
        }
    }

    // Sub-epic E: time-scale strip + LIVE button
    // From AetherSDR SpectrumWidget.cpp:1655-1693 [@0cd4559]
    // (2026-10-18: ahead of the receiver grab, so a band under the strip
    // cannot take the strip's press.)
    const int wfY = layout.waterfall.top();
    const QRect wfRect = layout.waterfallChrome;

    // LIVE button click (sits in the freq-scale row above the waterfall)
    if (waterfallLiveButtonRect(wfRect).contains(event->position().toPoint())
        && event->button() == Qt::LeftButton) {
        setWaterfallLive(true);
        // Rewind (Task 24): live sound on the frequency before rewinding.
        emit dsrLiveRequested();
        event->accept();
        return;
    }

    // Time-scale strip drag start (right edge of waterfall)
    if (my >= wfY && event->button() == Qt::LeftButton) {
        const QRect timeScaleRect = waterfallTimeScaleRect(wfRect);
        const QPoint pos = event->position().toPoint();
        if (timeScaleRect.contains(pos)) {
            m_draggingTimeScale = true;
            m_timeScaleDragStartY = my;
            m_timeScaleDragStartOffsetRows = m_wfHistoryOffsetRows;
            m_timeScaleDragMoved = false;
            setCursor(Qt::SizeVerCursor);
            event->accept();
            return;
        }
    }

    // 3. Filter edge grab and 4. slide-to-tune, for every receiver this pan
    // shows (receiverGrabAt).
    // From AetherSDR SpectrumWidget.cpp:1080-1109
    // From AetherSDR SpectrumWidget.cpp:1112-1119
    // From AetherSDR src/gui/SpectrumWidget.cpp:9920-10010 [@1e0718ad]
    const ReceiverGrab grab = receiverGrabAt(mx, my, specRect);
    // Band stack plan Task 11: a press on a tick is a recall until it travels
    // past a click (mouseReleaseEvent), and otherwise the gesture it would have
    // been. bandStackTickAt has already given way to a marker line or an edge.
    if (event->button() == Qt::LeftButton) {
        m_bandStackPressTick = bandStackTickAt(mx, my, specRect);
    }
    if (grab.part == ReceiverGrabPart::LowEdge || grab.part == ReceiverGrabPart::HighEdge) {
        m_draggingFilter = (grab.part == ReceiverGrabPart::LowEdge)
            ? FilterEdge::Low : FilterEdge::High;
        m_filterDragStartX = mx;
        m_filterDragStartHz = (m_draggingFilter == FilterEdge::Low)
            ? grab.marker.filterLowHz : grab.marker.filterHighHz;
        // The edge that stays put is the grabbed receiver's own. A receiver
        // with a flag has its filter set through that flag (2026-10-21);
        // the pan's own pair is left for its own slice.
        m_filterDragSliceIndex = grab.marker.flag ? grab.marker.sliceIndex : -1;
        m_filterDragLowHz = grab.marker.filterLowHz;
        m_filterDragHighHz = grab.marker.filterHighHz;
        setCursor(Qt::SizeHorCursor);
        return;
    }
    if (grab.part == ReceiverGrabPart::Tune) {
        // A receiver that is not selected becomes the selected one, through
        // its flag's own activation, and this same press drags it. Any
        // receiver with a flag is tuned through that flag: selecting it may
        // not make it this pan's tuning target before the drag's first move
        // (a hosting window's select goes through the Core), and the slice
        // the pan's frequencyClicked resolves to (sliceForPan) need not be
        // the one grabbed (2026-10-21).
        const bool viaFlag = grab.marker.flag != nullptr;
        // On a tick inside its passband, selecting waits for the press to
        // become a drag (moveReceiverDrag): a recall selects nothing.
        if (!grab.marker.active && viaFlag) {
            if (!m_bandStackPressTick.isEmpty()) {
                m_bandStackPressActivates = true;
            } else if (VfoWidget* flag = m_vfoWidgets.value(grab.marker.sliceIndex, nullptr)) {
                flag->requestActivation();
            }
        }
        beginReceiverDrag(grab.marker.flag ? grab.marker.sliceIndex : -1, viaFlag,
                          grab.marker.centreHz, mx);
        m_draggingVfo = true;
        setCursor(Qt::SizeHorCursor);
        return;
    }

    // 5. Pan drag — click in spectrum/waterfall area and drag to pan the view
    // From AetherSDR SpectrumWidget.cpp:879-887
    m_draggingPan = true;
    m_panDragStartX = mx;
    m_panDragStartCenter = m_centerHz;
    setCursor(Qt::ClosedHandCursor);
    // Don't emit click-to-tune — the release event handles that if drag distance is small

    QWidget::mousePressEvent(event);
}

void SpectrumWidget::mouseMoveEvent(QMouseEvent* event)
{
    // The cursor frequency readout (drawCursorInfo) is in the static
    // overlay and reads m_mousePos. Mark it here, before the hover and drag
    // branches below, several of which return without marking.
    if (m_showCursorFreq && (!m_mouseInWidget || event->pos() != m_mousePos)) {
        markOverlayDirty();
    }
    m_mousePos = event->pos();
    m_mouseInWidget = true;
    int mx = static_cast<int>(event->position().x());
    int my = static_cast<int>(event->position().y());
    const int w = width();
    const SpectrumLayout layout = spectrumLayout();
    const int specH = layout.spectrum.height();
    const QRect specRect = layout.spectrum;

    // --- Active drag modes ---

    // Sub-epic E: time-scale drag = scrub through history
    // From AetherSDR SpectrumWidget.cpp:2122-2145 [@0cd4559]
    if (m_draggingTimeScale) {
        const QRect wfRect = layout.waterfallChrome;
        const QRect timeScaleRect = waterfallTimeScaleRect(wfRect);
        const int dragHeight = std::max(1, timeScaleRect.height());
        const int maxOffset = maxWaterfallHistoryOffsetRows();
        const int dy = m_timeScaleDragStartY - my;  // pull up = scroll back
        // Rewind (Task 24): with the recorder the strip still moves 20
        // minutes per height, however far back the Core keeps.
        const int perHeight = waterfallStripRowsPerHeight(maxOffset);
        const int deltaRows = (perHeight > 0)
            ? static_cast<int>(std::round(
                (static_cast<double>(dy) / dragHeight) * perHeight))
            : 0;
        if (std::abs(dy) > 3) {
            m_timeScaleDragMoved = true;
            m_dsrRowsRefusal.clear();
            m_dsrPlayRefusal.clear();
        }
        const int newOffset = std::clamp(
            m_timeScaleDragStartOffsetRows + deltaRows, 0, maxOffset);

        if (newOffset != m_wfHistoryOffsetRows) {
            m_wfHistoryOffsetRows = newOffset;
            if (newOffset > 0) {
                m_wfLive = false;  // entering paused state
            }
            rebuildWaterfallViewport();
            markOverlayDirty();
        }

        setCursor(Qt::SizeVerCursor);
        event->accept();
        return;
    }

    // Notch drag: whole-notch move, or width from the latched edge.  The
    // pixel delta is worked here from the press point recorded above; the
    // NotchModel owns every clamp (min/max centre, 0..10000 width), so
    // this layer emits the raw request.  AetherSDR's y-axis width gesture
    // (src/gui/SpectrumWidget.cpp:9051-9070 [@c6481cbf]) is deliberately
    // declined, so vertical movement during a centre drag cannot silently
    // change the width (design section 7.2).
    //
    // From Thetis console.cs:49928-49968 [v2.10.3.15] (centre)
    //MW0LGE [2.9.0.7] update on drag
    //   [original inline comment from console.cs:49967 — Thetis pushes on
    //   every mouse-move by named design; design section 6.2 says do not
    //   add throttling here.]
    // From Thetis console.cs:49971-49987 [v2.10.3.15] (width)
    if (m_notchGrab != NotchGrab::None && m_selectedNotchId >= 0
        && specRect.width() > 0) {
        const double hzPerPx = m_bandwidthHz / specRect.width();
        if (m_notchGrab == NotchGrab::Centre) {
            // drag the whole notch  [original comment from console.cs:49930]
            const double diff = (mx - m_notchDragStartX) * hzPerPx;
            emit notchMoveRequested(m_selectedNotchId,
                                    m_notchDragStartData + diff);
        } else {
            // drag the bw edges of the notch
            //   [original comment from console.cs:49973]
            const double diff = (m_notchGrab == NotchGrab::HighEdge)
                ? (mx - m_notchDragStartX) * hzPerPx
                : (m_notchDragStartX - mx) * hzPerPx;
            // we want double the diff, as we are doing 'both sides'
            //   [original comment from console.cs:49984]
            emit notchWidthRequested(m_selectedNotchId,
                                     m_notchDragStartData + (diff * 2.0));
        }
        setCursor(Qt::SizeHorCursor);
        markOverlayDirty();
        event->accept();
        return;
    }

    // A drag ends when its button is no longer held, whether or not a
    // release event ever reached us. On macOS a right-press that the window
    // system turns into a context-menu gesture can swallow the matching
    // release, and the drag flag then stays set forever: every subsequent
    // mouse move keeps dragging the scale with no button down and no way to
    // stop. Bench 2026-08-05, "i cant let go, it just goes up and down no
    // matter where the mouse is". Checking the live button state costs
    // nothing and cannot get stuck.
    //
    // A drag that ends here is a drag that ENDED, so it has to finalise the
    // same way mouseReleaseEvent does. The first version only cleared the
    // flag, so on exactly the macOS case this exists for, the scale change
    // held for the session and was thrown away at exit: no
    // dbmRangeChangeRequested for the observers, no scheduleSettingsSave.
    // The operator drags the scale into shape, quits, and comes back to the
    // old one having done nothing wrong. Found by Codex on PR #317.
    if (m_draggingDbm && !(event->buttons() & Qt::LeftButton)) {
        m_draggingDbm = false;
        setCursor(Qt::ArrowCursor);
        emit dbmRangeChangeRequested(m_refLevel - m_dynamicRange, m_refLevel);
        if (m_moxOverlay) {
            setTransmitDbmRange(m_refLevel - m_dynamicRange, m_refLevel);
        } else {
            scheduleSettingsSave();
        }
    }
    if (m_draggingDbmRange && !(event->buttons() & Qt::RightButton)) {
        m_draggingDbmRange = false;
        setCursor(Qt::ArrowCursor);
        emit dbmRangeChangeRequested(m_refLevel - m_dynamicRange, m_refLevel);
        if (m_moxOverlay) {
            setTransmitDbmRange(m_refLevel - m_dynamicRange, m_refLevel);
        } else {
            scheduleSettingsSave();
        }
    }
    if (m_draggingDbmRangeZoom && !(event->buttons() & Qt::LeftButton)) {
        m_draggingDbmRangeZoom = false;
        setCursor(Qt::ArrowCursor);
        emit dbmRangeChangeRequested(m_refLevel - m_dynamicRange, m_refLevel);
        if (m_moxOverlay) {
            setTransmitDbmRange(m_refLevel - m_dynamicRange, m_refLevel);
        } else {
            scheduleSettingsSave();
        }
    }

    // Ctrl-drag zooms the dBm span with the bottom pinned. This runs in
    // both render modes because m_dynamicRange also supplies the 3D span.
    if (m_draggingDbmRangeZoom) {
        const int dragHeight = std::max(1, specH);
        const int dy = m_dbmRangeDragStartY - my;
        const float deltaDb = (static_cast<float>(dy) / static_cast<float>(dragHeight))
            * m_dbmRangeDragStartRange;
        m_dynamicRange = clampDbmRangeForBottom(m_dbmRangeDragStartBottom,
                                                 m_dbmRangeDragStartRange + deltaDb);
        m_refLevel = m_dbmRangeDragStartBottom + m_dynamicRange;
        markOverlayDirty();
        syncDisplaySettingsFromWidget(); // Task 18
        return;
    }

    if (m_draggingDbm) {
        const int dy = my - m_dragStartY;

        if (m_spectrumRenderMode == SpectrumRenderMode::Mode3D) {
            const float depthPerPixel = 24.0f / static_cast<float>(specH);
            const int newDepth = m_dragStartDssFloorDepth
                + qRound(static_cast<float>(dy) * depthPerPixel);
            setDssFloorDepth(newDepth);
            return;
        }

        // From Thetis PanDisplay.cs:3688-3699 [v2.10.3.15]:
        //     int delta_y = e.Y - grid_minmax_drag_start_point.Y;
        //     double delta_db = ((double)delta_y / 10) * 5;
        //     val += (decimal)delta_db;  min_val += (decimal)delta_db;
        //     if (val > 200) val = 200;
        //     if (min_val < -200) min_val = -200;
        //
        // A FIXED half-dB per pixel, not a fraction of the current range.
        // Ours scaled by m_dynamicRange / specH, which on a 49 dB receive
        // window came out around 0.13 dB per pixel -- roughly a quarter of
        // Thetis's, so the scale barely moved and the drag felt dead. It
        // also meant the drag's feel changed with the zoom level, which
        // Thetis's does not.
        static constexpr float kDbPerPixel = 0.5f;

        float newRef = m_dragStartRef + static_cast<float>(dy) * kDbPerPixel;

        // Thetis's own limits. The old +20 ceiling was the reason dragging
        // up did nothing at all while transmitting: the transmit grid's
        // reference level IS +20 (display.cs:1887 tx_spectrum_grid_max), so
        // the drag started already pinned against the stop.
        // Bench 2026-08-05.
        newRef = qBound(-200.0f + m_dynamicRange, newRef, 200.0f);
        m_refLevel = newRef;
        syncDisplaySettingsFromWidget();
        // The scale labels and grid lines live in the CACHED overlay texture
        // (renderGpuFrame draws them only under `if (m_overlayStaticDirty)`),
        // while the trace is vertex geometry rebuilt every frame. update()
        // alone therefore moved the trace and left the numbers frozen at
        // whatever range was live when something else last invalidated the
        // overlay -- which is the whole complaint: "the spectrum goes up and
        // down but the scale does not adjust". Bench 2026-08-05.
        markOverlayDirty();
        update();
        return;
    }

    if (m_draggingDbmRange) {
        // From Thetis PanDisplay.cs:3702-3712 [v2.10.3.15]:
        //     if (gridmaxadjust) {
        //         int delta_y = e.Y - grid_minmax_drag_start_point.Y;
        //         double delta_db = ((double)delta_y / 10) * 5;
        //         decimal val = grid_minmax_max_y;  val += (decimal)delta_db;
        //         if (val > 200) val = 200;
        //         SpectrumGridMax = (int)val;
        //     }
        // Only the ceiling moves; the floor is untouched, so the RANGE is
        // what changes. Same half-dB per pixel as the pan.
        static constexpr float kDbPerPixel = 0.5f;

        const int dy = my - m_dragStartY;
        float newRef = m_dragStartRef + static_cast<float>(dy) * kDbPerPixel;
        newRef = qMin(newRef, 200.0f);

        // The floor stays put, so guard the range rather than the ceiling:
        // a ceiling dragged to or below the floor would invert the scale.
        float newRange = newRef - m_dragStartFloor;
        if (newRange < 10.0f) {
            newRange = 10.0f;
            newRef   = m_dragStartFloor + newRange;
        } else if (newRange > 200.0f) {
            newRange = 200.0f;
            newRef   = m_dragStartFloor + newRange;
        }

        m_refLevel     = newRef;
        m_dynamicRange = newRange;
        markOverlayDirty();
        update();
        syncDisplaySettingsFromWidget(); // Task 18
        return;
    }

    if (m_draggingFilter != FilterEdge::None) {
        // Compute new filter Hz from pixel delta
        // From AetherSDR SpectrumWidget.cpp:1203-1220
        double hzPerPx = m_bandwidthHz / specRect.width();
        int newHz = m_filterDragStartHz +
            static_cast<int>(std::round((mx - m_filterDragStartX) * hzPerPx));
        int low = m_filterDragLowHz;
        int high = m_filterDragHighHz;
        if (m_draggingFilter == FilterEdge::Low) {
            low = newHz;
        } else {
            high = newHz;
        }
        // Ensure minimum 10 Hz width
        if (std::abs(high - low) >= 10) {
            m_filterDragLowHz = low;
            m_filterDragHighHz = high;
            // The grabbed receiver's own filter (2026-10-21): through its
            // flag when it has one, else the pan's own.
            if (m_filterDragSliceIndex >= 0) {
                if (VfoWidget* flag = m_vfoWidgets.value(m_filterDragSliceIndex, nullptr)) {
                    flag->setFilterFromDrag(low, high);
                }
            } else {
                m_filterLowHz = low;
                m_filterHighHz = high;
                emit filterEdgeDragged(low, high);
            }
        }
        update();
        return;
    }

    if (m_draggingVfo) {
        // Slide-to-tune: real-time frequency update
        // From AetherSDR SpectrumWidget.cpp:1222-1228
        // (2026-10-18: by the cursor's travel from the press, keeping the
        // grab offset; see moveReceiverDrag.)
        moveReceiverDrag(mx, specRect);
        return;
    }

    if (m_draggingBandwidth) {
        // Zoom bandwidth by horizontal drag
        // From AetherSDR SpectrumWidget.cpp:868-876
        // Drag right = zoom in (narrower), drag left = zoom out (wider)
        int dx = m_bwDragStartX - mx;
        double factor = 1.0 + dx * 0.003;  // 0.3% per pixel
        double newBw = m_bwDragStartBw * factor;
        newBw = std::clamp(newBw, 1000.0, maxZoomOutBandwidthHz());
        // Recenter on VFO when zooming so the signal stays visible.
        // Only emit centerChanged if center actually moved — avoids DDC retune per drag frame
        const bool centreMoved = !qFuzzyCompare(m_centerHz, m_vfoHz);
        applyViewWindow(centreMoved ? m_vfoHz : m_centerHz, newBw);
        if (centreMoved) {
            emit centerChanged(m_centerHz);
        }
        updateVfoPositions();
#ifdef NEREUS_GPU_SPECTRUM
        markOverlayDirty();
#else
        update();
#endif
        return;
    }

    if (m_draggingDivider) {
        // Resize spectrum/waterfall split
        const float frac = static_cast<float>(my)
            / std::max(1, layout.contentHeight);
        m_spectrumFrac = std::clamp(frac, 0.10f, 0.90f);
        refreshWfTimestampLabel();
#ifdef NEREUS_GPU_SPECTRUM
        markOverlayDirty();
#else
        update();
#endif
        syncDisplaySettingsFromWidget(); // Task 18
        return;
    }

    if (m_draggingPan) {
        // Pan the view — drag changes center, not VFO
        // From AetherSDR SpectrumWidget.cpp:1230-1237
        double deltaPx = mx - m_panDragStartX;
        double deltaHz = -(deltaPx / static_cast<double>(specRect.width())) * m_bandwidthHz;
        applyViewWindow(m_panDragStartCenter + deltaHz, m_bandwidthHz);
        emit centerChanged(m_centerHz);
        updateVfoPositions();
#ifdef NEREUS_GPU_SPECTRUM
        markOverlayDirty();
#else
        update();
#endif
        return;
    }

    // --- Hover cursor feedback (not dragging) ---
    // From AetherSDR SpectrumWidget.cpp:1242-1344

    const int freqBarY = layout.frequency.top();

    // Sub-epic E: hover cursors for LIVE button + time scale
    // From AetherSDR SpectrumWidget.cpp:2200-2225 [@0cd4559]
    {
        const int wfY = layout.waterfall.top();
        if (my >= freqBarY && my < wfY) {
            // In the freq-scale row — LIVE button overlaps here.
            const QRect wfRect = layout.waterfallChrome;
            if (waterfallLiveButtonRect(wfRect).contains(event->position().toPoint())) {
                setCursor(Qt::PointingHandCursor);
                return;
            }
        }
        if (my >= wfY) {
            const QRect wfRect = layout.waterfallChrome;
            const QRect timeScaleRect = waterfallTimeScaleRect(wfRect);
            if (timeScaleRect.contains(event->position().toPoint())) {
                setCursor(Qt::SizeVerCursor);
                return;
            }
            // fall through to existing crosshair assignment
        }
    }

    // 2026-05-12 bench fix (Gaps #1 + #2 + #6 from the spot-overlay
    // adversarial audit): hover-cursor + tooltip + hover-index emit for
    // spot labels and cluster badges.  Ported from AetherSDR
    // SpectrumWidget.cpp:2282-2318 [@0cd4559].  Without this:
    //   - the cursor stays as a crosshair when over a spot, hiding the
    //     fact that the label is clickable;
    //   - hovering yields no information about the spot (callsign,
    //     spotter, source, comment, age);
    //   - the Spot List tab cannot highlight the row the user is
    //     pointing at on the spectrum.
    //
    // Two hit-test loops in priority order: per-spot labels first (so
    // the tooltip wins over a cluster badge that visually overlaps a
    // label edge), then cluster badges.  Both early-return after
    // setting cursor + emitting hover signal so we don't fall through
    // to the filter-edge / passband / crosshair logic below.
    if (m_showSpots && my < specH) {
        const QPoint pos(mx, my);
        for (int i = 0; i < m_spotClickRects.size(); ++i) {
            const auto& hr = m_spotClickRects[i];
            if (!hr.rect.contains(pos)) continue;
            setCursor(Qt::PointingHandCursor);
            if (hr.markerIndex >= 0 && hr.markerIndex < m_spotMarkers.size()) {
                const auto& sm = m_spotMarkers[hr.markerIndex];
                QString tip = QString("<b>%1</b>&nbsp;&nbsp;%2 MHz")
                    .arg(sm.callsign)
                    .arg(sm.freqMhz, 0, 'f', 4);
                if (!sm.mode.isEmpty()) {
                    tip += QString("<br>Mode: %1").arg(sm.mode);
                }
                if (!sm.source.isEmpty()) {
                    tip += QString("<br>Source: %1").arg(sm.source);
                }
                if (!sm.spotterCallsign.isEmpty()) {
                    tip += QString("<br>Spotter: %1").arg(sm.spotterCallsign);
                }
                if (!sm.comment.isEmpty()) {
                    tip += QString("<br>%1").arg(sm.comment.toHtmlEscaped());
                }
                if (sm.timestampMs > 0) {
                    tip += QString("<br>Spotted: %1 UTC").arg(
                        QDateTime::fromMSecsSinceEpoch(sm.timestampMs, QTimeZone::utc())
                            .toString("yyyy-MM-dd HH:mm:ss"));
                }
                QToolTip::showText(event->globalPosition().toPoint(), tip, this);
                // Gap #6 — let the Spot List tab know which row to
                // highlight.  -1 sentinel via leaveEvent / non-spot
                // hover clears the highlight.
                if (m_hoverSpotIndex != sm.index) {
                    m_hoverSpotIndex = sm.index;
                    emit spotHoverIndexChanged(sm.index);
                }
            }
            event->accept();
            return;
        }
        // No label hit — try cluster badges.
        for (const auto& cluster : m_spotClusters) {
            if (!cluster.rect.contains(pos)) continue;
            setCursor(Qt::PointingHandCursor);
            QString tip = QString("<b>%1 spot%2 at this freq</b>")
                .arg(cluster.spots.size())
                .arg(cluster.spots.size() == 1 ? "" : "s");
            const int previewN = std::min(8, static_cast<int>(cluster.spots.size()));
            for (int k = 0; k < previewN; ++k) {
                const auto& sp = cluster.spots[k];
                tip += QString("<br>%1 %2 %3")
                    .arg(sp.callsign,
                         QString::number(sp.freqMhz, 'f', 4),
                         sp.mode);
            }
            if (cluster.spots.size() > previewN) {
                tip += QString("<br>... %1 more").arg(
                    cluster.spots.size() - previewN);
            }
            QToolTip::showText(event->globalPosition().toPoint(), tip, this);
            // Clear any per-spot hover highlight when we're hovering
            // a cluster (not a specific spot).
            if (m_hoverSpotIndex != -1) {
                m_hoverSpotIndex = -1;
                emit spotHoverIndexChanged(-1);
            }
            event->accept();
            return;
        }
        // Moved off any spot/cluster -> hide tooltip and clear hover.
        if (m_hoverSpotIndex != -1) {
            m_hoverSpotIndex = -1;
            emit spotHoverIndexChanged(-1);
            QToolTip::hideText();
        }
    }

    // Notch hover: highlight, frequency/width readout, and the selection
    // the wheel resize is gated on.  Thetis re-evaluates the selected notch
    // on every non-dragging move and clears it when the cursor is not over
    // one, which is what keeps a plain scroll tuning the VFO.
    //
    // ok are we over the top of a notch?
    //   [original comment from console.cs:49919]
    // From Thetis console.cs:49917-49926 [v2.10.3.15]
    if (my < specH) {
        const int hoverNotch = notchAtPixel(mx, specRect);
        if (hoverNotch != m_hoveredNotchId) {
            m_hoveredNotchId = hoverNotch;
            if (hoverNotch < 0) {
                QToolTip::hideText();
            }
            markOverlayDirty();
        }
        if (hoverNotch != m_selectedNotchId) {
            m_selectedNotchId = hoverNotch;
            markOverlayDirty();
        }
        if (hoverNotch >= 0) {
            const NotchMarker* n = notchMarkerById(hoverNotch);
            if (n) {
                // AetherSDR renders this in a styled QLabel popup
                // (m_tnfHoverPopup, src/gui/SpectrumWidget.cpp:13591-13646
                // [@c6481cbf]); NereusSDR routes the same frequency +
                // width readout through QToolTip, the path the spot
                // overlay above already uses.
                QToolTip::showText(event->globalPosition().toPoint(),
                    QString("<b>%1 MHz</b><br>Width: %2 Hz")
                        .arg(n->freqMhz, 0, 'f', 6)
                        .arg(qRound(n->widthHz)),
                    this);
            }
            setCursor(Qt::SizeHorCursor);
            // Unconditional, not just when the hovered id changes: the
            // cursor-frequency readout is painted into the same cached
            // static overlay (drawCursorInfo), so skipping this would
            // freeze it for as long as the pointer stayed over a marker.
            markOverlayDirty();
            event->accept();
            return;
        }
    }

    // Band stack plan Task 11: the wash and tooltip of the tick under the
    // pointer. It marks the overlay on every move, not just a change of tick,
    // as the notch hover above does, for the cursor readout in the same layer.
    {
        const QString hoverTick = bandStackTickAt(mx, my, specRect);
        if (hoverTick != m_hoveredBandStackTick) {
            m_hoveredBandStackTick = hoverTick;
            if (hoverTick.isEmpty()) {
                QToolTip::hideText();
            }
            markOverlayDirty();
        }
        if (!hoverTick.isEmpty()) {
            for (const BandStackTick& tick : std::as_const(m_bandStackTicks)) {
                if (tick.entryId == hoverTick) {
                    QToolTip::showText(event->globalPosition().toPoint(), tick.tip, this);
                    break;
                }
            }
            setCursor(Qt::PointingHandCursor);
            markOverlayDirty();
            event->accept();
            return;
        }
    }

    // Sub-epic E: hit-test against the actual dBm-strip width, not the
    // effectiveStripW() layout reservation (which widens to 72px when paused
    // to make room for the time-scale strip's UTC labels — but the dBm strip
    // itself stays at kDbmStripW = 36px wide).
    if (mx >= w - kDbmStripW && effectiveStripW() > 0 && my < specH) {
        // Hover over dBm strip → change cursor.
        // From AetherSDR SpectrumWidget.cpp:2241-2248 [@0cd4559]
        // Strip's arrow row is the top kDbmArrowH pixels of the strip.
        // The strip's top aligns with the widget's top (y=0 in SpectrumWidget).
        if (my < kDbmArrowH) {
            setCursor(Qt::PointingHandCursor);
        } else {
            setCursor(Qt::SizeVerCursor);
        }
    } else if (my >= specH - 6 && my < specH + kDividerH + 6) {
        setCursor(Qt::SplitVCursor);
    } else if (my >= freqBarY && my < freqBarY + freqScaleHeight()) {
        setCursor(Qt::SizeHorCursor);
    } else {
        // Check filter edges and passband: the press's own hit test.
        if (receiverGrabAt(mx, my, specRect).part != ReceiverGrabPart::None) {
            setCursor(Qt::SizeHorCursor);
        } else {
            setCursor(Qt::CrossCursor);
        }
    }

#ifdef NEREUS_GPU_SPECTRUM
    markOverlayDirty();
#else
    update();
#endif
    QWidget::mouseMoveEvent(event);
}

void SpectrumWidget::applyViewWindow(double centreHz, double bandwidthHz)
{
    if (m_zoomPreset != ZoomPreset::Band
        && (!qFuzzyCompare(centreHz, m_centerHz) || !qFuzzyCompare(bandwidthHz, m_bandwidthHz))) {
        setZoomPreset(ZoomPreset::None);
    }
    const bool moved   = !qFuzzyCompare(m_centerHz, centreHz);
    const bool resized = !qFuzzyCompare(m_bandwidthHz, bandwidthHz);
    if (!moved && !resized) { return; }

    // The ONLY direct writes to these two in the whole class, apart from
    // setMoxOverlay's swap. Everything else routes through here.
    m_centerHz    = centreHz;
    m_bandwidthHz = bandwidthHz;
    invalidateImdMeasurement();

    // A moved or resized view resets this pan's peaks, local or remote.
    // From Thetis display.cs:907-921 [v2.10.3.15] (OnCentreFrequencyChanged,
    // a new display centre):
    //   ResetBlobMaximums(1, true);
    //   ResetSpectrumPeaks(1);
    // and display.cs:1214-1245 [v2.10.3.15] (RXDisplayLow / RXDisplayHigh,
    // new display edges):
    //   if (value != rx_display_low)
    //   {
    //       ResetBlobMaximums(1, true);
    //       ResetSpectrumPeaks(1);
    resetPeaks();

    if (m_remoteSpectrum) {
        // A gesture can precede the subscription observer by one tick.
        // Retire the old plane immediately so it cannot acquire new RF labels.
        m_renderedPixels.clear();
        m_undentedPixels.clear();
        m_wfRenderedPixels.clear();
        m_pendingWfPixelsDbm.clear();
        m_pendingWfRowMiddle = {};
        m_pendingWfPixelsDbmDirty = false;
        m_hasNewSpectrum = true;
        // R-R3-21: the last trace, drawn at the frequency it was captured
        // at, so a drag never blanks it.
        refreshRemoteTraceProjection();
    }

    // The scale and grid are cached chrome; the trace is not. Without this
    // the numbers stay frozen while the trace moves.
    markOverlayDirty();

    // Child flags and their floating controls follow the same RF window as
    // the ruler. GPU painting does not run the CPU paintEvent position pass.
    updateVfoPositions();

    // Structural, not remembered: any zoom or pan path added later inherits
    // this because it cannot change the window without coming through here.
    notifyTxViewWindow();

    // Display pill plan Task 9: the pan's band follows its receive centre.
    if (moved && !m_txSpanLoaded) {
        emit centerFrequencyChanged(m_centerHz);
    }

    if (resized) {
        emit viewSpanChanged(m_bandwidthHz);
    }
}

// Rotor control plan Task 8: the spot label's right-click menu, moved here
// from the right-click handler unchanged (AetherSDR
// SpectrumWidget.cpp:1779-1822 [@0cd4559]) with "Turn beam to CALL (330°)"
// added under "Tune to CALL". Turn beam is shown greyed with the reason
// when this window has no rotor or the spot has no bearing (disabled,
// never hidden).
void SpectrumWidget::buildSpotContextMenu(int markerIdx, QMenu& menu)
{
    if (markerIdx < 0 || markerIdx >= m_spotMarkers.size()) {
        return;
    }
    const SpotMarker sm = m_spotMarkers[markerIdx];
    const int   spotIndex = sm.index;
    const QString call    = sm.callsign;
    const double freqHz   = sm.freqMhz * 1.0e6;
    const double bearing  = sm.bearingDeg;
    const QString source  = sm.source;

    if (source == QStringLiteral("Memory")) {
        const QString title = call.isEmpty()
            ? QStringLiteral("Apply Memory")
            : QString("Apply %1").arg(call);
        menu.addAction(title, this,
            [this, freqHz, spotIndex]() {
                requestTune(freqHz);
                emit spotTriggered(spotIndex);
            });
        return;
    }
    menu.addAction(QString("Tune to %1").arg(call), this,
        [this, freqHz, call, bearing, spotIndex]() {
            tuneToSpot(freqHz, call, bearing, spotIndex);
        });
    // The reason a greyed Turn beam gives shows as its tooltip.
    menu.setToolTipsVisible(true);
    QAction* turn = nullptr;
    if (m_spotBeamTurner) {
        const SpotBeamTurner::Action a = m_spotBeamTurner->turnAction(call, bearing);
        QPointer<SpotBeamTurner> turner = m_spotBeamTurner;
        turn = menu.addAction(a.text, this, [turner, call, bearing]() {
            if (turner) {
                turner->turnBeam(call, bearing);
            }
        });
        turn->setEnabled(a.enabled);
        turn->setToolTip(a.reason);
    } else {
        turn = menu.addAction(QStringLiteral("Turn beam to %1").arg(call));
        turn->setEnabled(false);
        turn->setToolTip(StationRotorController::noRotorReason());
    }
    turn->setObjectName(QStringLiteral("spotTurnBeamAction"));
    menu.addAction(QStringLiteral("Copy Callsign"), this,
        [call]() {
            QApplication::clipboard()->setText(call);
        });
    menu.addAction(QStringLiteral("Lookup on QRZ"), this,
        [this, call]() {
            if (m_qrzLookup) {
                m_qrzLookup(call);
                return;
            }
            QDesktopServices::openUrl(
                QUrl(QStringLiteral("https://www.qrz.com/db/")
                     + call));
        });
    menu.addSeparator();
    menu.addAction(QStringLiteral("Remove Spot"), this,
        [this, spotIndex]() {
            emit spotRemoveRequested(spotIndex);
        });
}

void SpectrumWidget::tuneToSpot(double hz, QString call, double bearingDeg, int spotIndex)
{
    // requestTune holds the tune while keyed; a tune that did not go out is
    // not a tune to the spot, so auto-turn does not hear of it.
    if (m_moxOverlay) { return; }
    requestTune(hz);
    emit spotTuned(call, bearingDeg, spotIndex, hz);
}

void SpectrumWidget::requestTune(double hz)
{
    // See the header. One gate, one emitter, so the next tune path added
    // inherits the safety rule instead of having to remember it.
    if (m_moxOverlay) { return; }
    emit frequencyClicked(hz);
}

void SpectrumWidget::notifyTxViewWindow()
{
    if (!showsTransmitView() || m_bandwidthHz <= 0.0) { return; }
    emit txViewWindowChanged(m_centerHz, m_bandwidthHz);
}

bool SpectrumWidget::isOnDbmStrip(const QPoint& pos) const
{
    if (effectiveStripW() <= 0) { return false; }
    const int specH = spectrumLayout().spectrum.height();
    return pos.x() >= width() - kDbmStripW && pos.y() < specH;
}

void SpectrumWidget::contextMenuEvent(QContextMenuEvent* event)
{
    // A right press on the dBm strip is a range drag (Thetis gridmaxadjust,
    // PanDisplay.cs:4424-4431 [v2.10.3.15]), so swallow the context menu
    // there. Without this the pan menu opens on top of the gesture: Qt
    // synthesises this event independently of mousePressEvent, so accepting
    // the press is not enough, and it propagates to PanadapterApplet, whose
    // contextMenuEvent builds the pan menu. Bench 2026-08-05.
    if (isOnDbmStrip(event->pos())) {
        event->accept();
        return;
    }
    // Band stack plan Task 11: the right press already opened the entry's menu
    // (it can have deleted the entry, so the flag and not the tick says so).
    // Reaching the applet would open the pan's menu after it.
    if (event->reason() == QContextMenuEvent::Mouse
        && (m_bandStackTickMenuPressed
            || !bandStackTickAt(event->pos().x(), event->pos().y(),
                                spectrumLayout().spectrum).isEmpty())) {
        m_bandStackTickMenuPressed = false;
        event->accept();
        return;
    }
    // A frequency tag's right press took its own menu (mousePressEvent); the pan's
    // would open on top of it.
    if (event->modifiers() == Qt::NoModifier && m_roundtableTagDisplay != RoundtableTagDisplay::Hidden) {
        for (const RoundtableTagHit& hit : std::as_const(m_roundtableTagHits)) {
            if (hit.rect.contains(event->pos()) && !hit.roomIds.isEmpty()
                && hit.roomIds.first().startsWith(QLatin1String("frequency:"))) {
                event->accept();
                return;
            }
        }
    }
    // A detached spectrum is its own window, so ignoring this event walks to
    // the host window and never reaches the pan applet. Keyed on the pan's
    // detach, not isWindow(): a parentless spectrum is not detached.
    if (m_detachedIntoOwnWindow && isWindow()) {
        event->accept();
        emit panContextMenuRequested(event->globalPos());
        return;
    }
    // Anywhere else, let it reach the pan applet as before.
    event->ignore();
    // SpectrumBaseClass, not QRhiWidget: the CPU-only build
    // (-DNEREUS_GPU_SPECTRUM=OFF, the Rock's Core) derives from QWidget.
    SpectrumBaseClass::contextMenuEvent(event);
}

void SpectrumWidget::mouseReleaseEvent(QMouseEvent* event)
{
    // Outside the LeftButton gate below, which never sees a right release.
    // Deliberately not filtered on which button was released: the point is
    // to end the gesture, and being fussy about that is how it got stuck.
    if (m_draggingDbmRange) {
        m_draggingDbmRange = false;
        setCursor(Qt::ArrowCursor);
        emit dbmRangeChangeRequested(m_refLevel - m_dynamicRange, m_refLevel);
        if (m_moxOverlay) {
            setTransmitDbmRange(m_refLevel - m_dynamicRange, m_refLevel);
        } else {
            scheduleSettingsSave();
        }
        event->accept();
        return;
    }

    // Sub-epic E: time-scale drag end
    // From AetherSDR SpectrumWidget.cpp:2382-2387 [@0cd4559]
    //   note: drag release does NOT auto-resume to live — m_wfLive is only
    //   flipped true by the LIVE button. Drag-to-zero would auto-bump back
    //   on the next row otherwise. This is deliberate; see plan
    //   §authoring-time decisions discussion.
    if (m_draggingTimeScale) {
        m_draggingTimeScale = false;
        setCursor(Qt::CrossCursor);
        if (!m_timeScaleDragMoved && !m_wfLive) {
            // Rewind (Task 24): a click on a strip time opens the box to
            // type one.
            const SpectrumLayout layout = spectrumLayout();
            const QRect wf = layout.waterfall;
            const int y = static_cast<int>(event->position().y());
            const int rows = m_wfVisibleRows;
            const int row = wf.height() > 0 ? (y - wf.top()) * rows / wf.height() : 0;
            openDsrGoto(waterfallUtcMsForAge(m_wfHistoryOffsetRows + std::max(0, row)), y);
        } else if (m_timeScaleDragMoved) {
            // Rewind plays on release (JJ, 2026-11-16): the slice plays from
            // the top row, or, already playing, the sound follows there.
            dsrPlayFromTop();
        }
        event->accept();
        return;
    }

    if (event->button() == Qt::LeftButton) {
        // Band stack plan Task 11: the tick this click recalls, emitted last so
        // whatever it starts finds the gesture ended. moveReceiverDrag has
        // cleared it if this was a slide.
        QString recallTick;
        if (m_draggingVfo) {
            recallTick = m_bandStackPressTick;
        }
        // Rewind plays on release: a tune in the past while the slice does
        // not play it yet (a refusal, say) plays from the top row.
        bool tunedInPast = m_draggingVfo && !m_wfLive;
        // If pan drag was short (click, not real drag), treat as click-to-tune
        // From AetherSDR SpectrumWidget.cpp:1427-1457 — 4px Manhattan threshold
        if (m_draggingPan) {
            int dx = std::abs(static_cast<int>(event->position().x()) - m_panDragStartX);
            // NOT while transmitting. A release that moved less than the
            // 4 px threshold is read as a click-to-tune and retunes the VFO
            // -- which, keyed into an antenna and an amplifier, is not
            // something a stray click should be able to do. The panadapter
            // was effectively read-only during transmit until this branch
            // made it pannable and zoomable, so the exposure is new even
            // though the code is not.
            //
            // Panning and zooming the view stay available while keyed; it
            // is only the retune that is withheld. Bench 2026-08-05: "the
            // tune jumps when I let go".
            //
            // requestTune now carries the same gate for every tune path, so
            // the check here is redundant for the frequencyClicked branches.
            // It stays because ddcRetuneRequested below is NOT one of them
            // and moves the slice just as surely: its own comment records
            // that MainWindow forwards it to slice frequency.
            if (dx <= 4 && !m_bandStackPressTick.isEmpty()) {
                recallTick = m_bandStackPressTick;
            } else if (dx <= 4 && !m_moxOverlay) {
                // In the past a click tunes as a live click does (JJ,
                // 2026-11-16); while rewound the sound follows the slice.
                tunedInPast = !m_wfLive;
                const QRect specRect = spectrumLayout().spectrum;
                double hz = xToHz(static_cast<int>(event->position().x()), specRect);
                if (m_stepHz > 0 && AppSettings::instance()
                        .value(QStringLiteral("SnapClickTuneToStep"), true).toBool()) {
                    hz = std::round(hz / m_stepHz) * m_stepHz;
                }

                // Phase 3F Sub-Epic F Task 12: click-in-wing vs click-in-island
                // disambiguation. Only engages when extended-mode is on
                // (operator zoomed past the DDC's listenable range). When
                // off, this falls through to the existing single-path
                // frequencyClicked behavior — no regression to non-extended
                // pan tuning.
                if (m_extendedMode && m_sampleRateHz > 0.0) {
                    // The CLIPPED half-span, matching what is painted. The
                    // raw rate/2 left each 4% edge strip showing wideband
                    // survey data while a click there still retuned the
                    // slice, which is the one thing the operator can see is
                    // wrong only after the radio has moved.
                    const double halfBwHz = ddcIslandHalfSpanHz();
                    if (std::abs(hz - m_ddcCenterHz) <= halfBwHz) {
                        // Click landed inside the listenable island —
                        // standard slice retune.
                        requestTune(hz);
                    } else {
                        // Click landed in a wing — operator wants the
                        // clicked Hz to become the new DDC center.
                        // MainWindow forwards this to slice frequency,
                        // which propagates to the codec / DDC NCO retune.
                        emit ddcRetuneRequested(hz);
                    }
                } else {
                    requestTune(hz);
                }
            }
        }

        // Persist display settings after drag adjustments.
        // Also emit range-change for observers (MainWindow, tests).
        // From AetherSDR SpectrumWidget.cpp:2115 [@0cd4559]
        //
        // The Ctrl-drag range zoom joins this gate rather than getting
        // its own block. Upstream's release handler (SpectrumWidget.cpp:
        // 10893-10926 [@1872028c]) does much more here -- a
        // DbmRangeTransition/beginDbmRangeTransition smoothing system,
        // refreshNoiseFloorTarget(), a dbmRangeDragFinished signal -- none
        // of which exists in NereusSDR (see the .h field comment: no
        // NereusSDR counterpart to m_dbmDragStartRef's oldMinDbm/oldMaxDbm
        // role). The settled behaviour both gestures need is the same:
        // announce the final range and persist it, which this pre-existing
        // simple gate already does correctly for m_draggingDbm.
        if (m_draggingDbm || m_draggingDbmRangeZoom) {
            emit dbmRangeChangeRequested(m_refLevel - m_dynamicRange, m_refLevel);
        }
        if (m_draggingDbm || m_draggingDbmRangeZoom || m_draggingDivider) {
            if (m_moxOverlay && (m_draggingDbm || m_draggingDbmRangeZoom)) {
                setTransmitDbmRange(m_refLevel - m_dynamicRange, m_refLevel);
            } else {
                scheduleSettingsSave();
            }
        }

        // Hybrid zoom: replan FFT on drag-end for sharp resolution
        if (m_draggingBandwidth) {
            emit bandwidthChangeRequested(m_bandwidthHz);
        }

        m_draggingDbm = false;
        m_draggingDbmRangeZoom = false;
        m_draggingDbmRange = false;
        m_draggingFilter = FilterEdge::None;
        m_draggingVfo = false;
        m_draggingDivider = false;
        m_draggingPan = false;
        m_draggingBandwidth = false;
        // Ends the notch gesture; hover resumes writing the selection.
        if (m_notchGrab != NotchGrab::None) {
            m_notchGrab = NotchGrab::None;
            emit notchDragFinished();
        }
        setCursor(Qt::CrossCursor);
        m_bandStackPressTick.clear();
        m_bandStackPressActivates = false;
        if (tunedInPast && !m_dsrRewound && !m_moxOverlay) {
            dsrPlayFromTop();
        }
        if (!recallTick.isEmpty()) {
            const QPointer<SpectrumWidget> guard(this);
            emit bandStackTickClicked(recallTick);
            if (!guard) {
                return;
            }
        }
    }
    QWidget::mouseReleaseEvent(event);
}

// 2026-05-12 bench fix (Gap #8 — tooltip cleanup on mouse leave).
// Ported from AetherSDR SpectrumWidget.cpp:2556-2560 [@0cd4559].  When
// the mouse exits the widget rect entirely the cursor never crosses a
// "not over a spot" boundary inside mouseMoveEvent (the move events
// stop firing), so we explicitly hide any in-flight tooltip and clear
// the hover index here.  Without this the tooltip can linger after the
// pointer has moved off the panadapter into another widget.
void SpectrumWidget::leaveEvent(QEvent* event)
{
    m_mouseInWidget = false;
    markOverlayDirty();  // the cursor readout goes
    QToolTip::hideText();
    if (m_hoverSpotIndex != -1) {
        m_hoverSpotIndex = -1;
        emit spotHoverIndexChanged(-1);
    }
    // Same reasoning for the notch overlay: the cursor never crosses a
    // "not over a notch" boundary inside mouseMoveEvent when it leaves the
    // widget outright, so the Chartreuse highlight would stay lit and the
    // wheel would keep resizing a notch the operator is no longer near.
    if (m_hoveredNotchId != -1 || m_selectedNotchId != -1) {
        m_hoveredNotchId = -1;
        m_selectedNotchId = -1;
        markOverlayDirty();
    }
    m_hoveredBandStackTick.clear();
    QWidget::leaveEvent(event);
}

void SpectrumWidget::wheelEvent(QWheelEvent* event)
{
    // One answer per event for every branch below: -1, 0 or +1, one step
    // per mouse notch or per 15 px of trackpad travel (WheelStepAccumulator).
    // A trackpad sends many small events a second, and each used to be a
    // whole step.
    // An event with no step (a horizontal one, or trackpad travel short of a
    // step) is ignored so it reaches the parent, as the zero-delta check
    // here did before and as AetherSDR does (src/gui/SpectrumWidget.cpp:11329
    // [@1e0718ad]: if (steps == 0) { ev->ignore(); return; }). 2026-10-21.
    const int steps = m_wheelSteps.stepsFor(*event);
    if (steps == 0) {
        event->ignore();
        return;
    }

    // MW0LGE before all, handle the notch size change
    //   [original inline comment from console.cs:31140]
    // From Thetis console.cs:31133-31145 [v2.10.3.15] — the wheel resizes
    // the selected notch and returns before any other wheel handling.  The
    // gate is mandatory: without a selected notch a plain scroll over the
    // panadapter tunes the VFO, so an ungated resize would steal every
    // scroll (design section 7.4).  num_steps is 1 per click upstream, not
    // a raw delta, which is what makes the step constants below Hz.
    const int notchSteps = steps;
    if (m_selectedNotchId >= 0 && notchSteps != 0) {
        const NotchMarker* n = notchMarkerById(m_selectedNotchId);
        if (n) {
            // From Thetis console.cs:33299-33321 [v2.10.3.15],
            // notchMouseWheel: Shift adds the raw detent count
            // (console.cs:33306), no modifier multiplies it by 10
            // (console.cs:33309).
            //
            // Upstream's own clamps (0..._max_filter_width at
            // console.cs:33312-33313, and the "check to see if outside
            // frequency limits" pair at console.cs:33315-33318) are NOT
            // repeated here: NotchModel::setWidth carries both, so the
            // bound has one owner.
            const double step = (event->modifiers() & Qt::ShiftModifier)
                ? NotchModel::kWheelWidthStepFineHz
                : NotchModel::kWheelWidthStepHz;
            emit notchWidthRequested(m_selectedNotchId,
                                     n->widthHz + notchSteps * step);
        }
        event->accept();
        return;
    }

    // Wheel over dBm strip: adjust dynamic range in ±5 dB steps.
    // From AetherSDR SpectrumWidget.cpp:2630-2636 [@0cd4559]
    const int mx = static_cast<int>(event->position().x());
    const int my = static_cast<int>(event->position().y());
    const int specH = spectrumLayout().spectrum.height();
    // Sub-epic E: hit-test against the actual dBm-strip width, not the
    // effectiveStripW() layout reservation (which widens to 72px when paused
    // to make room for the time-scale strip's UTC labels — but the dBm strip
    // itself stays at kDbmStripW = 36px wide).
    const int stripX = width() - kDbmStripW;
    if (mx >= stripX && effectiveStripW() > 0 && my < specH) {
        const int notches = steps;
        if (notches != 0) {
            const float bottom = m_refLevel - m_dynamicRange;
            m_dynamicRange = qBound(10.0f, m_dynamicRange - notches * 5.0f, 200.0f);
            m_refLevel = bottom + m_dynamicRange;
            markOverlayDirty();   // cached scale; see the drag handler
            emit dbmRangeChangeRequested(bottom, m_refLevel);
            update();
            scheduleSettingsSave();
            syncDisplaySettingsFromWidget(); // Task 18
        }
        event->accept();
        return;
    }

    // Plain scroll: tune VFO by step size (matches Thetis panadapter behavior)
    // Ctrl+scroll: adjust ref level
    // Ctrl+Shift+scroll: zoom bandwidth
    const int delta = steps;

    if (event->modifiers() & Qt::MetaModifier || event->modifiers() & Qt::ControlModifier) {
        if (delta < 0 && m_zoomPreset != ZoomPreset::Band) {
            emit manualZoomOutRequested();
        }
        setZoomPreset(ZoomPreset::None);
        // Cmd+scroll (macOS) or Ctrl+scroll: zoom bandwidth in/out
        double factor = (delta > 0) ? 0.8 : 1.25;
        double newBw = m_bandwidthHz * factor;
        newBw = std::clamp(newBw, 1000.0, maxZoomOutBandwidthHz());
        // Recenter on VFO when zooming
        applyViewWindow(m_vfoHz, newBw);
        {
            const QScopedValueRollback<bool> zooming(m_wheelZoomRecentring, true);
            emit centerChanged(m_centerHz);
        }
        emit bandwidthChangeRequested(newBw);
        updateVfoPositions();
        // This path writes m_bandwidthHz directly instead of going through
        // setFrequencyRange, so it has to re-derive extended mode itself --
        // otherwise zooming past the DDC with the wheel widens the window
        // without ever asking the radio for the wideband stream that fills
        // the wings.
        recomputeExtendedMode();
#ifdef NEREUS_GPU_SPECTRUM
        markOverlayDirty();
#endif
    } else if (event->modifiers() & Qt::ShiftModifier) {
        // Shift+scroll: adjust ref level
        float step = (delta > 0) ? 5.0f : -5.0f;
        m_refLevel = qBound(-160.0f, m_refLevel + step, 20.0f);
        markOverlayDirty();   // cached scale; see the drag handler
        // In receive the range is the band's, as it is from the dB strip:
        // MainWindow stores it for the band this pan is on. Without this
        // the next push from the band store, or a restart, put the old
        // range back. While this pan shows the transmit grid the edit is
        // live only (that range is the transmitter's, not the band's).
        if (!m_moxOverlay) {
            emit dbmRangeChangeRequested(m_refLevel - m_dynamicRange, m_refLevel);
        }
        scheduleSettingsSave();
        syncDisplaySettingsFromWidget(); // Task 18 -- this arm only; the
                                          // other two touch none of the
                                          // eight tracked fields
    } else {
        // Plain scroll: tune VFO by step size
        double newHz = m_vfoHz + steps * m_stepHz;
        newHz = std::max(newHz, 100000.0);
        requestTune(newHz);
    }

    update();
    QWidget::wheelEvent(event);
}

// ============================================================================
// GPU Rendering Path (QRhiWidget)
// Ported from AetherSDR SpectrumWidget GPU pipeline
// ============================================================================

#ifdef NEREUS_GPU_SPECTRUM

// Fullscreen quad: position (x,y) + texcoord (u,v)
// From AetherSDR SpectrumWidget.cpp:1779
static const float kQuadData[] = {
    -1, -1,  0, 1,   // bottom-left
     1, -1,  1, 1,   // bottom-right
    -1,  1,  0, 0,   // top-left
     1,  1,  1, 0,   // top-right
};

static QShader loadShader(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning() << "SpectrumWidget: failed to load shader" << path;
        return {};
    }
    QShader s = QShader::fromSerialized(f.readAll());
    if (!s.isValid()) {
        qWarning() << "SpectrumWidget: invalid shader" << path;
    }
    return s;
}

void SpectrumWidget::initWaterfallPipeline()
{
    QRhi* r = rhi();

    m_wfVbo = r->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, sizeof(kQuadData));
    m_wfVbo->create();

    m_wfUbo = r->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 16);
    m_wfUbo->create();

    // 2026-12-04: the texture is made at the waterfall image's size, as
    // renderGpuFrame() keeps it. Made at width() instead, the first frame
    // found the image narrower (a layout whose waterfall is narrower than
    // the widget), recreated the texture, and the upload initialize() had
    // already recorded went to the released D3D11 texture: the Intel
    // driver crashed on it (igd10um64xe.dll +0x76a06, inside
    // QRhi::endOffscreenFrame) on every launch into such a layout.
    m_wfGpuTexW = m_waterfall.isNull() ? qMax(width(), 64) : qMax(m_waterfall.width(), 1);
    m_wfGpuTexH = m_waterfall.isNull() ? qMax(m_waterfall.height(), 64) : qMax(m_waterfall.height(), 1);
    m_wfGpuTex = r->newTexture(QRhiTexture::RGBA8, QSize(m_wfGpuTexW, m_wfGpuTexH));
    m_wfGpuTex->create();

    // From AetherSDR: ClampToEdge U, Repeat V (for ring buffer wrap)
    m_wfSampler = r->newSampler(QRhiSampler::Linear, QRhiSampler::Linear,
                                 QRhiSampler::None,
                                 QRhiSampler::ClampToEdge, QRhiSampler::Repeat);
    m_wfSampler->create();

    m_wfSrb = r->newShaderResourceBindings();
    m_wfSrb->setBindings({
        QRhiShaderResourceBinding::uniformBuffer(0, QRhiShaderResourceBinding::FragmentStage, m_wfUbo),
        QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, m_wfGpuTex, m_wfSampler),
    });
    m_wfSrb->create();

    QShader vs = loadShader(QStringLiteral(":/shaders/resources/shaders/waterfall.vert.qsb"));
    QShader fs = loadShader(QStringLiteral(":/shaders/resources/shaders/waterfall.frag.qsb"));
    if (!vs.isValid() || !fs.isValid()) { return; }

    m_wfPipeline = r->newGraphicsPipeline();
    m_wfPipeline->setShaderStages({
        {QRhiShaderStage::Vertex, vs},
        {QRhiShaderStage::Fragment, fs},
    });

    QRhiVertexInputLayout layout;
    layout.setBindings({{4 * sizeof(float)}});
    layout.setAttributes({
        {0, 0, QRhiVertexInputAttribute::Float2, 0},
        {0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float)},
    });
    m_wfPipeline->setVertexInputLayout(layout);
    m_wfPipeline->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    m_wfPipeline->setShaderResourceBindings(m_wfSrb);
    m_wfPipeline->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
    m_wfPipeline->create();
}

// From AetherSDR src/gui/SpectrumWidget.cpp:12399-12408 [@1e0718ad]
// (the upstream comment, verbatim; it sits in AetherSDR's
// initOverlayPipeline above the blend):
// Enable alpha blending for overlay compositing.
// The overlay textures (m_overlayStatic / m_overlayBg) are painted into
// QImage::Format_RGBA8888_Premultiplied and the overlay.frag shader emits
// the texel as-is, so the source is PREMULTIPLIED. Premultiplied
// compositing wants srcColor = One (the RGB already carries × alpha);
// using SrcAlpha here double-multiplies the texel by alpha (color × α²),
// which crushed the passband fill (α=35/255 → 1.9% instead of 13.7%) below
// the visible floor while the brighter edge lines (α=130/255) survived.
// See issue #3294. NOTE: keep SrcAlpha on the FFT fill/line pipelines —
// those source from non-premultiplied baked vertex colors.
//
// NereusSDR: every texture this pipeline draws here (m_overlayStatic,
// m_overlayDynamic, m_bgLayer, the 3DSS fallback surface) is premultiplied
// the same way. With SrcAlpha the hidden Roundtable tags at
// kRoundtableDimmedAlpha came out at about half the CPU border's
// brightness. AetherSDR's fix commit is af68d3df.
// From AetherSDR src/gui/SpectrumWidget.cpp:12409-12415 [@1e0718ad]
QRhiGraphicsPipeline::TargetBlend SpectrumWidget::overlayTargetBlend()
{
    QRhiGraphicsPipeline::TargetBlend blend;
    blend.enable = true;
    blend.srcColor = QRhiGraphicsPipeline::One;   // premultiplied source
    blend.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    blend.srcAlpha = QRhiGraphicsPipeline::One;
    blend.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    return blend;
}

void SpectrumWidget::initOverlayPipeline()
{
    QRhi* r = rhi();

    m_ovVbo = r->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, sizeof(kQuadData));
    m_ovVbo->create();

    int w = qMax(width(), 64);
    int h = qMax(height(), 64);
    const qreal dpr = devicePixelRatioF();
    const int pw = static_cast<int>(w * dpr);
    const int ph = static_cast<int>(h * dpr);
    m_ovGpuTex = r->newTexture(QRhiTexture::RGBA8, QSize(pw, ph));
    m_ovGpuTex->create();

    m_ovSampler = r->newSampler(QRhiSampler::Linear, QRhiSampler::Linear,
                                 QRhiSampler::None,
                                 QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge);
    m_ovSampler->create();

    m_ovSrb = r->newShaderResourceBindings();
    m_ovSrb->setBindings({
        QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, m_ovGpuTex, m_ovSampler),
    });
    m_ovSrb->create();

    QShader vs = loadShader(QStringLiteral(":/shaders/resources/shaders/overlay.vert.qsb"));
    QShader fs = loadShader(QStringLiteral(":/shaders/resources/shaders/overlay.frag.qsb"));
    if (!vs.isValid() || !fs.isValid()) { return; }

    m_ovPipeline = r->newGraphicsPipeline();
    m_ovPipeline->setShaderStages({
        {QRhiShaderStage::Vertex, vs},
        {QRhiShaderStage::Fragment, fs},
    });

    QRhiVertexInputLayout layout;
    layout.setBindings({{4 * sizeof(float)}});
    layout.setAttributes({
        {0, 0, QRhiVertexInputAttribute::Float2, 0},
        {0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float)},
    });
    m_ovPipeline->setVertexInputLayout(layout);
    m_ovPipeline->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    m_ovPipeline->setShaderResourceBindings(m_ovSrb);
    m_ovPipeline->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());

    m_ovPipeline->setTargetBlends({overlayTargetBlend()});
    m_ovPipeline->create();

    // 2026-11-27 KG4VCF (screen-thread plan, D7): shown from a bucketed
    // buffer and no longer memory-locked; see rebuildWaterfallImage().
    m_overlayStaticStore.reshape(m_overlayStatic, QSize(pw, ph),
                                 QImage::Format_RGBA8888_Premultiplied);
    m_overlayStatic.setDevicePixelRatio(dpr);

    // 2026-05-26 KG4VCF dual-layer split: dynamic overlay texture.
    // Same dimensions, format, sampler, pipeline as the static
    // layer -- only the texture handle + SRB binding differ.  This
    // is the layer that carries peak-hold trace / peak blobs /
    // noise-floor overlays.  Chrome stays in the static layer.
    m_ovDynGpuTex = r->newTexture(QRhiTexture::RGBA8, QSize(pw, ph));
    m_ovDynGpuTex->create();
    // A created texture's memory is undefined: the first rebuild clears
    // and uploads every row, not just the spectrum band.
    m_overlayDynamicRows.textureCreated(ph);
    m_overlayDynamicDirty = true;
    m_ovDynSrb = r->newShaderResourceBindings();
    m_ovDynSrb->setBindings({
        QRhiShaderResourceBinding::sampledTexture(1,
            QRhiShaderResourceBinding::FragmentStage,
            m_ovDynGpuTex, m_ovSampler),
    });
    m_ovDynSrb->create();
    m_overlayDynamicStore.reshape(m_overlayDynamic, QSize(pw, ph),
                                  QImage::Format_RGBA8888_Premultiplied);
    m_overlayDynamic.setDevicePixelRatio(dpr);
    // QImage's buffer is uninitialized, and the dynamic quad is composited
    // across the WHOLE widget while the rebuild below only clears and
    // uploads the spectrum-height band.  The waterfall region therefore
    // sampled whatever the allocator handed us and could show opaque
    // garbage, most visibly right after init or a resize.  Codex review,
    // PR #291.
    m_overlayDynamic.fill(Qt::transparent);

    // 3DSS surface layer — parallel texture + SRB so the overlay pipeline can
    // paint the cached 3D image as a full-screen quad in 3D mode. The image is
    // built/uploaded on demand in renderGpuFrame().
    // 3DSS CPU-fallback quad (Task 10). Parallel texture + SRB so the same
    // overlay pipeline can paint the cached CPU 3D surface as a quad in the
    // spectrum viewport when the GPU mesh path is unavailable (RGBA16F
    // unsupported). Initially sized to the full window like m_ovGpuTex/
    // m_ovDynGpuTex above; uploadDssFallbackImage() resizes it down to the
    // actual (capped) surface size on first use. The image itself is built/
    // uploaded on demand there, called from renderGpuFrame().
    // From AetherSDR SpectrumWidget.cpp:12619-12630 [@1872028c] (upstream's
    // own m_dssGpuTex/m_dssSrb init, same shape, different field names --
    // see the .h declaration for why the names differ).
    m_dssFallbackTex = r->newTexture(QRhiTexture::RGBA8, QSize(pw, ph));
    m_dssFallbackTex->create();
    m_dssFallbackTexW = pw;
    m_dssFallbackTexH = ph;
    m_dssFallbackSrb = r->newShaderResourceBindings();
    m_dssFallbackSrb->setBindings({
        QRhiShaderResourceBinding::sampledTexture(1,
            QRhiShaderResourceBinding::FragmentStage,
            m_dssFallbackTex, m_ovSampler),
    });
    m_dssFallbackSrb->create();
    m_dssFallbackUploadedGen = ~0ull;
}

void SpectrumWidget::initSpectrumPipeline()
{
    QRhi* r = rhi();

    // The live trace's geometry (SpectrumTraceRibbon.h): four vertices per
    // segment when it is wider than a device pixel, one per display pixel
    // when it is not.
    m_fftLineVbo = r->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::VertexBuffer,
                                 traceRibbonMaxVertexCount(kMaxFftBins)
                                     * kFftVertStride * sizeof(float));
    m_fftLineVbo->create();

    m_fftFillVbo = r->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::VertexBuffer,
                                 kMaxFftBins * 2 * kFftVertStride * sizeof(float));
    m_fftFillVbo->create();

    // Phase 3G-8 commit 10: peak hold VBO (same layout as line VBO).
    m_fftPeakVbo = r->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::VertexBuffer,
                                 kMaxFftBins * kFftVertStride * sizeof(float));
    m_fftPeakVbo->create();

    m_fftSrb = r->newShaderResourceBindings();
    m_fftSrb->setBindings({});
    m_fftSrb->create();

    QShader vs = loadShader(QStringLiteral(":/shaders/resources/shaders/spectrum.vert.qsb"));
    QShader fs = loadShader(QStringLiteral(":/shaders/resources/shaders/spectrum.frag.qsb"));
    if (!vs.isValid() || !fs.isValid()) { return; }

    QRhiVertexInputLayout layout;
    layout.setBindings({{kFftVertStride * sizeof(float)}});
    layout.setAttributes({
        {0, 0, QRhiVertexInputAttribute::Float2, 0},
        {0, 1, QRhiVertexInputAttribute::Float4, 2 * sizeof(float)},
    });

    QRhiGraphicsPipeline::TargetBlend blend;
    blend.enable = true;
    blend.srcColor = QRhiGraphicsPipeline::SrcAlpha;
    blend.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    blend.srcAlpha = QRhiGraphicsPipeline::One;
    blend.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;

    // Fill pipeline (triangle strip)
    m_fftFillPipeline = r->newGraphicsPipeline();
    m_fftFillPipeline->setShaderStages({{QRhiShaderStage::Vertex, vs}, {QRhiShaderStage::Fragment, fs}});
    m_fftFillPipeline->setVertexInputLayout(layout);
    m_fftFillPipeline->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    m_fftFillPipeline->setShaderResourceBindings(m_fftSrb);
    m_fftFillPipeline->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
    m_fftFillPipeline->setTargetBlends({blend});
    m_fftFillPipeline->create();

    // Line pipeline (line strip)
    m_fftLinePipeline = r->newGraphicsPipeline();
    m_fftLinePipeline->setShaderStages({{QRhiShaderStage::Vertex, vs}, {QRhiShaderStage::Fragment, fs}});
    m_fftLinePipeline->setVertexInputLayout(layout);
    m_fftLinePipeline->setTopology(QRhiGraphicsPipeline::LineStrip);
    m_fftLinePipeline->setShaderResourceBindings(m_fftSrb);
    m_fftLinePipeline->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
    m_fftLinePipeline->setTargetBlends({blend});
    m_fftLinePipeline->create();
}

// ---- 3DSS mesh GPU resources (3D stacked-trace spectrum plan, Task 7) ----
// Pipeline/SRB/texture structure follows AetherSDR SpectrumWidget.cpp's
// initDssMeshPipeline() [@1872028c]; see per-function comments below for the
// exact cited ranges. The one behavioural divergence: the vertex buffers are
// sized from the live perspective shape (dssMeshColsFor(dssShape())) rather
// than a compile-time constant, and are reallocated only when that column
// count actually changes -- see rebuildDssMeshIfNeeded().

bool SpectrumWidget::initDssMeshPipeline()
{
    QRhi* r = rhi();
    setDssMeshReady(false);
    if (!r) { return false; }

    // Linux takes Qt's default QRhiWidget backend (this file's setApi() only
    // covers Q_OS_MAC/Q_OS_WIN), typically OpenGL, whose driver renders the
    // ribbon outline flat/stale from a separate, identically configured
    // pipeline -- see DssMeshGeometry.h.
    m_dssOutlinePipelineMode = dssOutlinePipelineModeForBackend(
        r->backend() == QRhi::OpenGLES2);

    // R stores dBm and G stores captured-frequency coverage. The second
    // channel keeps zoom-created floor spans colour-stable without hiding
    // their lines. From AetherSDR SpectrumWidget.cpp:12793-12798 [@1872028c].
    if (!r->isTextureFormatSupported(QRhiTexture::RGBA16F, {})) {
        qCWarning(lcSpectrum) << "SpectrumWidget: RGBA16F unsupported — "
                                  "stacked-trace mesh disabled (CPU fallback)";
        return false;
    }

    QShader vs = loadShader(QStringLiteral(
        ":/shaders/resources/shaders/dss_mesh.vert.qsb"));
    QShader fs = loadShader(QStringLiteral(
        ":/shaders/resources/shaders/dss_mesh.frag.qsb"));
    if (!vs.isValid() || !fs.isValid()) {
        qCWarning(lcSpectrum) << "SpectrumWidget: dss_mesh shader load "
                                  "failed — stacked-trace mesh disabled";
        return false;
    }

    m_dssMeshCols = dssMeshColsFor(dssShape());
    const int fillVerts = kDssVisibleRows * dssFillVerticesPerRow(m_dssMeshCols);
    const int lineVerts = kDssVisibleRows * dssLineVerticesPerRow(m_dssMeshCols);

    m_dssMeshVbo = r->newBuffer(QRhiBuffer::Immutable,
                                QRhiBuffer::VertexBuffer,
                                fillVerts * 3 * sizeof(float));
    m_dssMeshLineVbo = r->newBuffer(QRhiBuffer::Immutable,
                                    QRhiBuffer::VertexBuffer,
                                    lineVerts * 3 * sizeof(float));
    m_dssUbo = r->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer,
                            kDssMeshUboFloats * sizeof(float));
    if (!m_dssMeshVbo->create() || !m_dssMeshLineVbo->create()
        || !m_dssUbo->create()) {
        qCWarning(lcSpectrum) << "SpectrumWidget: dss_mesh buffer create failed";
        return false;
    }

    m_dssHeightTex = r->newTexture(QRhiTexture::RGBA16F,
                                   QSize(m_dss.cols(), m_dss.rows()));
    m_dssPaletteTex = r->newTexture(QRhiTexture::RGBA8, QSize(256, 1));
    if (!m_dssHeightTex->create() || !m_dssPaletteTex->create()) {
        qCWarning(lcSpectrum) << "SpectrumWidget: dss_mesh texture create failed";
        return false;
    }

    // Height sampled in the vertex stage; Nearest is enough because the mesh
    // grid is never sparser than the texture -- the column count is sized so
    // that even at the widest rowSpanFactor the on-screen columns still cover
    // every texel, so no bin can fall between two samples. Palette is Linear
    // for a smooth floor->peak gradient.
    m_dssHeightSampler = r->newSampler(
        QRhiSampler::Nearest, QRhiSampler::Nearest, QRhiSampler::None,
        QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge);
    m_dssPaletteSampler = r->newSampler(
        QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::None,
        QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge);
    if (!m_dssHeightSampler->create() || !m_dssPaletteSampler->create()) {
        qCWarning(lcSpectrum) << "SpectrumWidget: dss_mesh sampler create failed";
        return false;
    }

    // Binding numbers 0 (UBO, both stages), 1 (height, vertex stage), 2
    // (palette, fragment stage) are load-bearing: dss_mesh.vert:63 and
    // dss_mesh.frag:47/50 declare these exact bindings.
    m_dssSrb = r->newShaderResourceBindings();
    m_dssSrb->setBindings({
        QRhiShaderResourceBinding::uniformBuffer(0,
            QRhiShaderResourceBinding::VertexStage
                | QRhiShaderResourceBinding::FragmentStage, m_dssUbo),
        QRhiShaderResourceBinding::sampledTexture(1,
            QRhiShaderResourceBinding::VertexStage,
            m_dssHeightTex, m_dssHeightSampler),
        QRhiShaderResourceBinding::sampledTexture(2,
            QRhiShaderResourceBinding::FragmentStage,
            m_dssPaletteTex, m_dssPaletteSampler),
    });
    if (!m_dssSrb->create()) {
        qCWarning(lcSpectrum) << "SpectrumWidget: dss_mesh SRB create failed";
        return false;
    }

    QRhiVertexInputLayout layout;
    layout.setBindings({{3 * sizeof(float)}});
    layout.setAttributes({{0, 0, QRhiVertexInputAttribute::Float3, 0}});

    QRhiGraphicsPipeline::TargetBlend blend;
    blend.enable   = true;
    blend.srcColor = QRhiGraphicsPipeline::SrcAlpha;
    blend.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    blend.srcAlpha = QRhiGraphicsPipeline::One;
    blend.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;

    const auto makePipeline = [&]() -> QRhiGraphicsPipeline* {
        QRhiGraphicsPipeline* p = r->newGraphicsPipeline();
        p->setShaderStages({{QRhiShaderStage::Vertex, vs},
                            {QRhiShaderStage::Fragment, fs}});
        p->setVertexInputLayout(layout);
        p->setTopology(QRhiGraphicsPipeline::Triangles);
        p->setShaderResourceBindings(m_dssSrb);
        p->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
        p->setTargetBlends({blend});
        return p;
    };
    m_dssFillPipeline = makePipeline();
    // QRhi's OpenGLES2 backend shares the fill pipeline for the outline draw
    // (dssOutlinePipelineFor, DssMeshGeometry.h) instead of a second,
    // identically configured one -- skip allocating it there, not just
    // skip drawing with it.
    if (m_dssOutlinePipelineMode
        == DssOutlinePipelineMode::DedicatedRibbonPipeline) {
        m_dssLinePipeline = makePipeline();
    }
    if (!m_dssFillPipeline->create()
        || (m_dssLinePipeline && !m_dssLinePipeline->create())) {
        qCWarning(lcSpectrum) << "SpectrumWidget: dss_mesh pipeline create failed";
        return false;
    }

    setDssMeshReady(true);
    return true;
}

// Rebuilds the static mesh VBOs only when the column count derived from the
// live perspective shape actually changed (angle slider moved enough to
// cross a column boundary), never unconditionally. Sizing every panadapter
// for the widest angle unconditionally would cost 57.8 MiB instead of 33.8
// MiB at the default angle, and reallocating every frame would stall the
// render thread. NereusSDR-original: upstream sizes its VBOs once at a
// fixed viewing angle and never rebuilds them (design doc section 5.5).
void SpectrumWidget::rebuildDssMeshIfNeeded(QRhiResourceUpdateBatch* batch)
{
    if (!m_dssMeshReady || !batch) { return; }
    const int wanted = dssMeshColsFor(dssShape());
    // Skip only when the geometry currently ON THE GPU is already right.
    //
    // The condition is deliberately "have we uploaded, and is the column
    // count still the one we uploaded for", NOT a dirty flag plus a size
    // check. initDssMeshPipeline() sets m_dssMeshCols and creates a
    // correctly sized but EMPTY buffer, so a guard keyed on
    // "wanted == m_dssMeshCols && vbo->size() > 0" is satisfied on the very
    // first call and skips the only code path that ever uploads vertices.
    // The mesh would then draw undefined GPU memory forever.
    //
    // Keying on m_dssMeshUploaded also fixes the converse waste: the vertex
    // data is a pure function of the column count, so an angle change that
    // does not cross a dssMeshColsFor boundary needs no work at all. Without
    // this, a slider drag re-uploads tens of MiB of identical data per tick.
    if (m_dssMeshUploaded && wanted == m_dssMeshCols) {
        return;
    }

    QVector<float> fill;
    QVector<float> line;
    dssBuildMeshVertices(wanted, fill, line);
    const quint32 fillBytes = quint32(fill.size()) * sizeof(float);
    const quint32 lineBytes = quint32(line.size()) * sizeof(float);

    if (wanted != m_dssMeshCols) {
        m_dssMeshVbo->destroy();
        m_dssMeshVbo->setSize(fillBytes);
        m_dssMeshLineVbo->destroy();
        m_dssMeshLineVbo->setSize(lineBytes);
        if (!m_dssMeshVbo->create() || !m_dssMeshLineVbo->create()) {
            qCWarning(lcSpectrum) << "SpectrumWidget: dss_mesh resize failed";
            setDssMeshReady(false);
            return;
        }
        m_dssMeshCols = wanted;
    }
    batch->uploadStaticBuffer(m_dssMeshVbo, 0, fillBytes, fill.constData());
    batch->uploadStaticBuffer(m_dssMeshLineVbo, 0, lineBytes, line.constData());
    m_dssMeshUploaded = true;
}

// Uploads the ring texture. Only the newest row changes per frame under
// normal scrolling, so upload one row unless the ring generation jumped by
// more than one push (mode just entered 3D, or several rows arrived between
// paints) -- in which case the whole texture is re-uploaded to avoid
// re-deriving which rows are stale from the generation delta alone.
QVector<int> SpectrumWidget::dssHeightRowsToUpload() const
{
    if (m_dss.rowCount() == 0
        || m_dss.rowGeneration() == m_dssUploadedRowGeneration) {
        return {};
    }
    if (m_dssLastUploadedHead < 0 || m_dss.rowCount() < kDssRows
        || m_dss.rowGeneration() - m_dssUploadedRowGeneration != 1) {
        QVector<int> rows;
        rows.reserve(m_dss.rows());
        for (int ring = 0; ring < m_dss.rows(); ++ring) {
            rows.append(ring);
        }
        return rows;
    }
    return {m_dss.headRing()};
}

void SpectrumWidget::uploadDssHeightRows(QRhiResourceUpdateBatch* batch)
{
    if (!m_dssMeshReady || !batch || m_dss.rowCount() == 0) { return; }
    const QVector<int> rowsToUpload = dssHeightRowsToUpload();
    if (rowsToUpload.isEmpty()) { return; }

    const int cols = m_dss.cols();
    const auto packRow = [&](int ring, QVector<qfloat16>& out) {
        const float*  exact    = m_dss.rowDataRing(ring);
        const quint8* exactCov = m_dss.rowCoverageRing(ring);
        const float*  wide     = m_dss.rowWideDataRing(ring);
        const quint8* wideCov  = m_dss.rowWideCoverageRing(ring);
        out.resize(cols * 4);
        for (int c = 0; c < cols; ++c) {
            out[c * 4 + 0] = qfloat16(exact[c]);
            out[c * 4 + 1] = qfloat16(exactCov[c] ? 1.0f : 0.0f);
            out[c * 4 + 2] = qfloat16(wide[c]);
            out[c * 4 + 3] = qfloat16(wideCov[c] ? 1.0f : 0.0f);
        }
    };

    QVector<qfloat16> packed;
    const int head = m_dss.headRing();
    for (int ring : rowsToUpload) {
        packRow(ring, packed);
        QRhiTextureSubresourceUploadDescription desc(
            packed.constData(), static_cast<quint32>(packed.size() * sizeof(qfloat16)));
        desc.setSourceSize(QSize(cols, 1));
        desc.setDestinationTopLeft(QPoint(0, ring));
        batch->uploadTexture(m_dssHeightTex,
                             QRhiTextureUploadEntry(0, 0, desc));
    }
    m_dssLastUploadedHead = head;
    m_dssUploadedRowGeneration = m_dss.rowGeneration();
}

// From AetherSDR SpectrumWidget.cpp:12713-12741 [@1872028c], adapted to this
// file's simpler single-argument signature (Task 7's stub takes no
// floorDbm/rangeDb -- dssStrengthToRgb() operates on an already-normalised
// 0..1 strength, so this upload path never needs the per-frame dBm floor or
// range at all).
void SpectrumWidget::uploadDssPaletteLut(QRhiResourceUpdateBatch* batch)
{
    if (!m_dssPaletteTex || !batch) { return; }
    // The 3D surface maps its stable colour aperture across the FULL colormap,
    // independently of the Ref-level height span. This bypasses dbmToRgb()'s
    // waterfall black-level window while preventing a high Ref level from
    // compressing every real signal into blue. "3D Gain" gamma-shapes the LUT.
    // Colour depends only on the scheme + that control (NOT the per-frame floor/
    // range, which jitter every frame), so the LUT re-bakes only on a real change.
    const quint64 token = dssPaletteToken();
    if (token == m_dssLutToken) { return; }   // unchanged

    QImage lut(256, 1, QImage::Format_RGBA8888);   // owns its data
    for (int i = 0; i < 256; ++i) {
        const QRgb c = dssStrengthToRgb(i / 255.0f);
        lut.setPixelColor(i, 0, QColor(qRed(c), qGreen(c), qBlue(c)));
    }
    QRhiTextureSubresourceUploadDescription desc(lut);
    batch->uploadTexture(m_dssPaletteTex, QRhiTextureUploadEntry(0, 0, desc));
    m_dssLutToken = token;
}

// Writes the std140 uniform block dss_mesh.vert declares at :14-58. Field
// order matches the shader exactly: twenty-two leading float scalars, two
// explicit std140 padding floats to reach the vec4 boundary the scalar run
// rounds up to, then bgFill / shadowBands[8] / shadowStyles[8] / shadowMeta
// / rowFrames[kDssRows]. A single float out of order here shifts every
// vec4 after it and the surface renders garbage with no compile error --
// see tst_dss_shader_contract.cpp for the count half of this contract
// (parses the real shader; cannot catch a wrong order, only a wrong total).
//
// Restructured from AetherSDR SpectrumWidget.cpp:14148-14408 [@1872028c],
// which assembles the equivalent block inline inside renderGpuFrame()
// rather than as a separate function. Two upstream sections are NOT
// ported here: the row-span-factor ease-toward-target animation
// (:14164-14183, m_dssRowSpanFactor += kRowSpanAlpha * (target -
// m_dssRowSpanFactor) -- this task writes dssRowSpanTarget() straight
// through; an eased approach is a possible follow-up, not a correctness
// requirement) and the slice-shadow descriptor computation (:14216-14366,
// writeShadowSlot/appendShadow against m_sliceOverlays), left zeroed here
// per the task brief and filled in by Task 12. The rowFrames loop
// (:14373-14401) is the closest thing to a verbatim carry-over: same
// four-component-per-row shape, ages 0..kDssRows-1, oldest first.
// Upstream pre-subtracts each row's own target-relative delta at write
// time (rowCenterMhz - dssTargetCenterMhz) and always writes 0 for
// targetCenterOffsetMhz; this port writes both sides absolute (the row's
// own captured centre, and the CURRENT centre) and lets the shader's
// "(targetCenterOffsetMhz - frame.x)" subtraction do the same work --
// algebraically identical (target - row) either way, verified by hand
// against dss_mesh.vert:120-122 before porting this way, and cheaper: one
// subtraction per fragment instead of kDssRows subtractions per frame on
// the CPU whether or not that row is ever sampled.
void SpectrumWidget::writeDssMeshUbo(QRhiResourceUpdateBatch* batch,
                                     const QRect& specRect, float dpr)
{
    if (!m_dssUbo || !batch) { return; }
    const double targetBwMhz = m_bandwidthHz / 1.0e6;
    const double targetCenterMhz = m_centerHz / 1.0e6;
    const DssShape shape = dssShape();

    std::array<float, kDssMeshUboFloats> ubo{};
    int i = 0;
            // rowOffset carries a half-texel so the shader (texY = fract(rowOffset
            // + v), v = rr/rows) samples row (head+rr) CENTRES, not boundaries —
            // avoids Nearest off-by-one. Column centring uses texCols in the shader.
    // rowOffset: ring scroll plus a half texel so Nearest lands on centres.
    ubo[i++] = (m_dss.headRing() + 0.5f) / static_cast<float>(m_dss.rows());
    ubo[i++] = dssFloorDbm();
    // dssRoundedSpanDb() (Task 11 fast-follow): this field originally wrote
    // the raw dssSpanDb() here while drawDbmScale3D() and buildDssImage()
    // both rounded to the nearest 0.5 dB, so this GPU mesh's rangeDb
    // (dss_mesh.vert's front-ridge height mapping) could disagree with the
    // drawn scale and the CPU fallback by up to 0.25 dB whenever
    // m_dynamicRange was not already an exact 0.5 dB multiple. All three
    // now read the identical named, rounded value.
    ubo[i++] = dssRoundedSpanDb();
    ubo[i++] = 0.6f;                                  // zCurve: lift the floor band
    ubo[i++] = shape.backWidthFrac;
    ubo[i++] = shape.depthSpanFrac;
    ubo[i++] = shape.frontMaxRidgeFrac;
    ubo[i++] = kDssHaze;
    ubo[i++] = static_cast<float>(m_dss.cols());
    ubo[i++] = static_cast<float>(targetBwMhz);
    ubo[i++] = static_cast<float>(targetCenterMhz);
    ubo[i++] = 1.0f;                                  // rowFrequencyFrames on
    ubo[i++] = m_dssScrollProgressRows;
    ubo[i++] = static_cast<float>(m_dss.rows());
    //-KG4VCF [v0.5.3] Always one: our producer appends a single row per
    // waterfall tick. Permitted tier 1 deviation 2 of 2, design doc 2.3.
    ubo[i++] = 1.0f;                                  // scrollDistanceRows
    // colorRangeDb: dssSpanDb() capped at kDssColorSpanDb, never the
    // constant alone -- see dssColorRangeDb()'s comment (review-round fix;
    // AetherSDR SpectrumWidget.cpp:14195 [@1872028c]).
    ubo[i++] = dssColorRangeDb();
    ubo[i++] = static_cast<float>(m_dss.rowCount());
    ubo[i++] = static_cast<float>(kDssVisibleRows);
    ubo[i++] = specRect.width()  * dpr;
    ubo[i++] = specRect.height() * dpr;
    ubo[i++] = dssRowSpanTarget(targetBwMhz);
    ubo[i++] = static_cast<float>(m_dssMeshCols);
                // std140 rounds the 22-float scalar run up to bgFill's vec4
                // alignment. These two are the hole, not fields.
    ubo[i++] = 0.0f;                                  // std140 pad
    ubo[i++] = 0.0f;                                  // std140 pad

    const QColor bg = WorkspacePreview::dataBackground(QColor(0x0a, 0x0a, 0x14), "app-bg");
    ubo[i++] = bg.redF();
    ubo[i++] = bg.greenF();
    ubo[i++] = bg.blueF();
    ubo[i++] = 1.0f;                                         // bgFill vec4

    // shadowBands / shadowStyles: buildDssShadowBands() already returns
    // empty when 3D Slice Shadow is off, so both loops below fall straight
    // through to the zero-padding branch and the shader's `shadowMeta.y <
    // 0.5` early-out (redundantly, but harmlessly) never even needs it.
    const QVector<DssShadowBand> shadowBands = buildDssShadowBands();
    for (int slot = 0; slot < kDssShadowSlices; ++slot) {
        if (slot < shadowBands.size()) {
            const DssShadowBand& band = shadowBands[slot];
            ubo[i++] = band.lowUnit;
            ubo[i++] = band.highUnit;
            ubo[i++] = band.centreUnit;
            ubo[i++] = band.alpha;
        } else {
            i += 4;   // std::array is zero-initialized; no descriptor here
        }
    }
    for (int slot = 0; slot < kDssShadowSlices; ++slot) {
        if (slot < shadowBands.size()) {
            const DssShadowBand& band = shadowBands[slot];
            ubo[i++] = static_cast<float>(band.cue.redF());
            ubo[i++] = static_cast<float>(band.cue.greenF());
            ubo[i++] = static_cast<float>(band.cue.blueF());
            ubo[i++] = band.centreAlpha;
        } else {
            i += 4;
        }
    }
    ubo[i++] = static_cast<float>(shadowBands.size());   // descriptor count
    ubo[i++] = m_threeDSliceDepth ? 1.0f : 0.0f;
    ubo[i++] = specRect.width() * dpr;
    ubo[i++] = 0.0f;

    // rowFrames: per-row capture frame so older rows remap correctly while
    // the operator zooms or tunes with history on screen.
    for (int age = 0; age < kDssRows; ++age) {
        ubo[i++] = static_cast<float>(m_dss.rowCenterMhzAtAge(age));
        ubo[i++] = static_cast<float>(m_dss.rowBandwidthMhzAtAge(age));
        ubo[i++] = static_cast<float>(m_dss.rowWideCenterMhzAtAge(age));
        ubo[i++] = static_cast<float>(m_dss.rowWideBandwidthMhzAtAge(age));
    }
    // Local shader metadata only: each retained folded row owns its quiet
    // value; absent/nonfinite data stays unknown, never a synthetic floor.
    for (int age = 0; age < kDssRows; ++age) {
        const std::optional<float> quiet = m_dss.rowQuietDbmAtAge(age);
        const bool known = quiet && std::isfinite(*quiet);
        ubo[i++] = known ? *quiet : 0.0f;
        ubo[i++] = known ? 1.0f : 0.0f;
        ubo[i++] = 0.0f;
        ubo[i++] = 0.0f;
    }
    Q_ASSERT(i == kDssMeshUboFloats);
    batch->updateDynamicBuffer(m_dssUbo, 0,
                               kDssMeshUboFloats * sizeof(float), ubo.data());
}

// 3DSS CPU-fallback quad (Task 10). Builds the capped-resolution CPU surface
// via buildDssImage() and uploads it into m_dssFallbackTex, resizing the
// texture/SRB first if the target size changed. Called from renderGpuFrame()
// only when the mesh pipeline never came up (m_dssMeshReady false); the draw
// call that actually composites the result lives in renderGpuFrame()'s
// spectrum-region branch, reusing m_ovPipeline + m_ovVbo with this SRB.
//
// From AetherSDR SpectrumWidget.cpp:14409-14447 [@1872028c]. Two exclusions:
// dpr is a parameter here rather than recomputed from
// renderTarget()->pixelSize() locally -- the caller already has it (see
// writeDssMeshUbo()'s own dpr parameter, same existing convention); and the
// perfEnabled PerfTelemetry::recordGpuUpload() call is dropped, no
// NereusSDR PerfMonitor equivalent exists for this specific texture-upload
// event and adding one is out of this task's scope.
            // CPU cached-image fallback (no mesh pipeline). Rendered at a capped
            // resolution and stretched to the specRect viewport.
void SpectrumWidget::uploadDssFallbackImage(QRhiResourceUpdateBatch* batch,
                                            const QRect& specRect, float dpr)
{
    if (!batch) { return; }

    // Cap the software surface (like the CPU-only paint path) so a HiDPI/
    // maximized window doesn't rebuild a multi-megapixel QImage every frame;
    // the surface is intrinsically low-res, so stretch it on draw.
    const int specPwDev = qMax(1, qRound(specRect.width()  * dpr));
    const int specPhDev = qMax(1, qRound(specRect.height() * dpr));
    const double sc = qMin(1.0, qMin(double(kDssFallbackMaxW) / specPwDev,
                                     double(kDssFallbackMaxH) / specPhDev));
    const int dssW = qMax(2, static_cast<int>(specPwDev * sc));
    const int dssH = qMax(2, static_cast<int>(specPhDev * sc));
    const QImage& surf = buildDssImage(QSize(dssW, dssH), 0);

    // m_dssFallbackTex/m_dssFallbackSrb/m_ovSampler come from
    // initOverlayPipeline(); guard against a partial GPU init (OOM / device
    // loss) so the fallback never dereferences a null resource.
    if (surf.isNull() || !m_dssFallbackTex || !m_dssFallbackSrb || !m_ovSampler) {
        return;
    }
    if (m_dssFallbackTexW != dssW || m_dssFallbackTexH != dssH) {
        m_dssFallbackTexW = dssW;
        m_dssFallbackTexH = dssH;
        m_dssFallbackTex->setPixelSize(QSize(dssW, dssH));
        m_dssFallbackTex->create();
        m_dssFallbackSrb->setBindings({
            QRhiShaderResourceBinding::sampledTexture(1,
                QRhiShaderResourceBinding::FragmentStage,
                m_dssFallbackTex, m_ovSampler),
        });
        m_dssFallbackSrb->create();
        m_dssFallbackUploadedGen = ~0ull;   // force the upload below
    }
    if (m_dssFallbackUploadedGen != m_dss.generation()) {
        QRhiTextureSubresourceUploadDescription desc(surf);
        batch->uploadTexture(m_dssFallbackTex, QRhiTextureUploadEntry(0, 0, desc));
        m_dssFallbackUploadedGen = m_dss.generation();
    }
}

void SpectrumWidget::initialize(QRhiCommandBuffer* cb)
{
    if (m_rhiInitialized) { return; }

    QRhi* r = rhi();
    if (!r) {
        qWarning() << "SpectrumWidget: QRhi init failed — no GPU backend";
        return;
    }
    qDebug() << "SpectrumWidget: QRhi backend:" << r->backendName();

    auto* batch = r->nextResourceUpdateBatch();

    initWaterfallPipeline();
    initOverlayPipeline();
    initSpectrumPipeline();
    initDssMeshPipeline();

    // Upload quad VBO data
    batch->uploadStaticBuffer(m_wfVbo, kQuadData);
    batch->uploadStaticBuffer(m_ovVbo, kQuadData);

    // Initial full waterfall texture upload
    if (!m_waterfall.isNull()) {
        QImage rgba = m_waterfall.convertToFormat(QImage::Format_RGBA8888);
        QRhiTextureSubresourceUploadDescription desc(rgba);
        batch->uploadTexture(m_wfGpuTex, QRhiTextureUploadEntry(0, 0, desc));
    }

    cb->resourceUpdate(batch);
    m_wfTexFullUpload = false;
    m_wfLastUploadedRow = m_wfWriteRow;
    m_rhiInitialized = true;
    // Screen-thread plan (D6): the bars move to this pass from the next
    // event loop turn, outside the paint that runs initialize().
    QMetaObject::invokeMethod(this, [this]() { refreshLevelBarSurfaces(); },
                              Qt::QueuedConnection);
}

// The GPU trace's dBm floor in the spectrum viewport's normalized device
// coordinates (-1 bottom, +1 top), and the dB it adds to every value: the
// same floor and shift dbmToYf() gives the grid, the dBm scale and every
// overlay, so the trace sits on its grid with the band plan shown and with
// the 1 Hz normalization on.
// From Longpath src/gui/SpectrumWidget.cpp:11648-11665 [@383f058]
float SpectrumWidget::fftTraceFloorNdc(const QRect& specRect) const
{
    const float yBot = -1.0f;
    // Boden der dBm-Achse: wie dbmToYf die OBERKANTE des Bandplan-
    // Streifens, nicht der Rand des Bereichs. Bis 2026-09-25 rechnete
    // die GPU-Kurve ueber die volle Hoehe, Gitter und Ueberlagerungen
    // ohne den Streifen -- mit Bandplan lag die Kurve am Rauschboden
    // um fast die Streifenhoehe zu tief (tst_spectrum_trace_on_grid).
    // Die Fuellung reicht weiter bis yBot, wie im CPU-Pfad bis
    // specRect.bottom().
    const float stripFrac = (specRect.height() > 0)
        ? static_cast<float>(bandPlanStripHeight()) / static_cast<float>(specRect.height())
        : 0.0f;
    return yBot + 2.0f * qBound(0.0f, stripFrac, 1.0f);
}

// The trace and fill vertices renderGpuFrame() uploads, moved out of it
// (Display pill plan Task 5). Since then the two colors below follow the
// trace and fill colours, and the dBm floor and shift are the grid's
// (Longpath PR 100): yFloor is fftTraceFloorNdc() of the spectrum area,
// computed once per frame by the caller and shared with the peak hold.
void SpectrumWidget::buildFftTraceVertices(int n, float yFloor, bool buildFill,
                                           QVector<float>& lineVerts,
                                           QVector<float>& fillVerts) const
{
    const float minDbm = m_refLevel - m_dynamicRange;
    const float range  = m_dynamicRange;
    const float yBot = -1.0f;
    const float yTop = 1.0f;

    const float fa = m_fillAlpha;
    // From Longpath src/gui/SpectrumWidget.cpp:11665 [@383f058]
    const float cal = fftTraceShiftDb();

    // Flat-mode colour picked from m_fillColor.
    const float flatR = m_fillColor.redF();
    const float flatG = m_fillColor.greenF();
    const float flatB = m_fillColor.blueF();

    // Display pill plan Task 5: once a trace colour is chosen the line is
    // that colour, heat map or not. Until then it is what it always was
    // (the fill colour, or the heat map's colour).
    // From AetherSDR src/gui/SpectrumWidget.cpp:14404-14407 [@1e0718ad]
    // lineColor — trace stroke, independent of fill (#4239)
    const bool  ownTrace = m_traceColor.isValid();
    const float traceR = ownTrace ? m_traceColor.redF()   : flatR;
    const float traceG = ownTrace ? m_traceColor.greenF() : flatG;
    const float traceB = ownTrace ? m_traceColor.blueF()  : flatB;

    // Display pill plan Task 5 (S10): the fill's lower edge follows the
    // fill colour. It was a fixed (0, 0, 0.3) whatever the fill colour.
    // From AetherSDR src/gui/SpectrumWidget.cpp:14379 [@1e0718ad]
    const QColor dk = m_fillColor.darker(kFillBaseDarkerFactor);
    const float baseR = dk.redF();
    const float baseG = dk.greenF();
    const float baseB = dk.blueF();

    lineVerts.resize(n * kFftVertStride);
    fillVerts.resize(buildFill ? n * 2 * kFftVertStride : 0);

    for (int j = 0; j < n; ++j) {
        float x = (n > 1) ? 2.0f * j / (n - 1) - 1.0f : 0.0f;
        float t = qBound(0.0f, ((m_renderedPixels[j] + cal) - minDbm) / range, 1.0f);
        // From Longpath src/gui/SpectrumWidget.cpp:11753 [@383f058]
        float y = yFloor + t * (yTop - yFloor);

        float cr, cg, cb2;
        if (m_gradientEnabled) {
            // Heat map: blue → cyan → green → yellow → red
            // From AetherSDR SpectrumWidget.cpp:2298-2310
            if (t < 0.25f) {
                float s = t / 0.25f;
                cr = 0.0f; cg = s; cb2 = 1.0f;
            } else if (t < 0.5f) {
                float s = (t - 0.25f) / 0.25f;
                cr = 0.0f; cg = 1.0f; cb2 = 1.0f - s;
            } else if (t < 0.75f) {
                float s = (t - 0.5f) / 0.25f;
                cr = s; cg = 1.0f; cb2 = 0.0f;
            } else {
                float s = (t - 0.75f) / 0.25f;
                cr = 1.0f; cg = 1.0f - s; cb2 = 0.0f;
            }
        } else {
            cr = flatR; cg = flatG; cb2 = flatB;
        }

        // Line vertex
        int li = j * kFftVertStride;
        lineVerts[li]     = x;
        lineVerts[li + 1] = y;
        lineVerts[li + 2] = ownTrace ? traceR : cr;
        lineVerts[li + 3] = ownTrace ? traceG : cg;
        lineVerts[li + 4] = ownTrace ? traceB : cb2;
        lineVerts[li + 5] = 0.9f;

        // Fill vertices (top at signal, bottom at base).
        if (!buildFill) {
            continue;
        }
        int fi = j * 2 * kFftVertStride;
        fillVerts[fi]     = x;
        fillVerts[fi + 1] = y;
        fillVerts[fi + 2] = cr;
        fillVerts[fi + 3] = cg;
        fillVerts[fi + 4] = cb2;
        fillVerts[fi + 5] = fa * 0.3f;
        fillVerts[fi + 6] = x;
        fillVerts[fi + 7] = yBot;
        fillVerts[fi + 8]  = baseR;
        fillVerts[fi + 9]  = baseG;
        fillVerts[fi + 10] = baseB;
        fillVerts[fi + 11] = fa;
    }
}

// The peak hold line's vertices renderGpuFrame() uploads, moved out of it
// so a test can read them; on the same floor (yFloor, fftTraceFloorNdc())
// and shift as the trace.
void SpectrumWidget::buildFftPeakVertices(int n, float yFloor,
                                          QVector<float>& peakVerts) const
{
    const float minDbm = m_refLevel - m_dynamicRange;
    const float range  = m_dynamicRange;
    const float yTop = 1.0f;
    // From Longpath src/gui/SpectrumWidget.cpp:11660-11665 [@383f058]
    const float cal = fftTraceShiftDb();

    // Flat-mode colour picked from m_fillColor.
    const float flatR = m_fillColor.redF();
    const float flatG = m_fillColor.greenF();
    const float flatB = m_fillColor.blueF();

    peakVerts.resize(n * kFftVertStride);
    for (int j = 0; j < n; ++j) {
        float x = (n > 1) ? 2.0f * j / (n - 1) - 1.0f : 0.0f;
        float t = qBound(0.0f, ((m_pxPeakHold[j] + cal) - minDbm) / range, 1.0f);
        // From Longpath src/gui/SpectrumWidget.cpp:11894 [@383f058]
        float y = yFloor + t * (yTop - yFloor);
        int li = j * kFftVertStride;
        peakVerts[li]     = x;
        peakVerts[li + 1] = y;
        peakVerts[li + 2] = flatR;
        peakVerts[li + 3] = flatG;
        peakVerts[li + 4] = flatB;
        peakVerts[li + 5] = 0.55f;
    }
}

QVector<float> SpectrumWidget::fftTraceRibbonForTest(float viewportWidthPx,
                                                     float viewportHeightPx,
                                                     float devicePixelRatio) const
{
    const int n = static_cast<int>(qMin<qsizetype>(m_renderedPixels.size(), kMaxFftBins));
    QVector<float> lineVerts;
    QVector<float> fillVerts;
    buildFftTraceVertices(n, fftTraceFloorNdc(spectrumLayout().spectrum), false,
                          lineVerts, fillVerts);
    QVector<float> ribbon;
    buildSpectrumTraceRibbon(lineVerts, n, kFftVertStride, viewportWidthPx, viewportHeightPx,
                             m_lineWidth * devicePixelRatio, ribbon);
    return ribbon;
}

// The spectrum background as a texture of the spectrum area's size, for the
// overlay pipeline to draw before the trace (Display pill plan Task 5).
// From AetherSDR src/gui/SpectrumWidget.cpp:12465-12477, 13621-13647,
// 13880-13887 [@1e0718ad]
// NereusSDR, based on AetherSDR: the layer covers the spectrum area only
// and holds the background alone (AetherSDR's is the whole window and also
// carries its grid, which here stays in the chrome overlay); it is built
// and uploaded when the background changes or the area is resized, and its
// texture exists only once the background has been turned on.
bool SpectrumWidget::prepareBackgroundLayer(QRhiResourceUpdateBatch* batch,
                                            const QRect& specRect)
{
    if (!drawsSpectrumBackground() || !m_ovPipeline || !m_ovSampler
        || specRect.isEmpty()) {
        return false;
    }
    const qreal dpr = devicePixelRatioF();
    const QSize px(qMax(1, qRound(specRect.width() * dpr)),
                   qMax(1, qRound(specRect.height() * dpr)));

    // Background-image layer — parallel texture + SRB so the same overlay
    // pipeline can paint a separate quad BEFORE the FFT pass.
    if (!m_bgGpuTex) {
        m_bgGpuTex = rhi()->newTexture(QRhiTexture::RGBA8, px);
        if (!m_bgGpuTex->create()) {
            qCWarning(lcSpectrum) << "SpectrumWidget: background texture create failed";
            delete m_bgGpuTex;
            m_bgGpuTex = nullptr;
            return false;
        }
        m_bgSrb = rhi()->newShaderResourceBindings();
        m_bgSrb->setBindings({
            QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, m_bgGpuTex, m_ovSampler),
        });
        m_bgSrb->create();
        m_bgLayerDirty = true;
    } else if (m_bgGpuTex->pixelSize() != px) {
        // Background layer mirrors the resize so its texture stays the
        // same pixel size as the framebuffer.
        m_bgGpuTex->setPixelSize(px);
        m_bgGpuTex->create();
        m_bgSrb->setBindings({
            QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, m_bgGpuTex, m_ovSampler),
        });
        m_bgSrb->create();
        m_bgLayerDirty = true;
    }

    if (m_bgLayerDirty || m_bgLayer.size() != px) {
        // Composition (bottom → top):
        //     m_bgFillColor (full opacity)
        //     m_bgImage     (opacity = 1 - m_bgOpacity/100, lets fill bleed through)
        if (m_bgLayer.size() != px) {
            m_bgLayer = QImage(px, QImage::Format_RGBA8888_Premultiplied);
        }
        m_bgLayer.setDevicePixelRatio(dpr);
        // The whole image first: a fractional pixel ratio can leave the
        // logical rectangle a device pixel short of the edge.
        m_bgLayer.fill(m_bgFillColor);
        {
            QPainter bp(&m_bgLayer);
            bp.setRenderHint(QPainter::Antialiasing, false);
            paintSpectrumBackground(bp, QRect(QPoint(0, 0), specRect.size()));
        }
        batch->uploadTexture(m_bgGpuTex, QRhiTextureUploadEntry(0, 0,
            QRhiTextureSubresourceUploadDescription(m_bgLayer)));
        m_bgLayerDirty = false;
    }
    return true;
}

void SpectrumWidget::renderGpuFrame(QRhiCommandBuffer* cb)
{
    // AMD's D3D11 driver faults in UpdateSubresource when the overlay layers
    // upload in the very first GPU frame (RX 9060 XT, Adrenalin 26.11.2).
    // The spectrum, waterfall and meter surfaces are fine; priming one frame
    // before the overlay textures upload avoids the fault. The layers are
    // static content and are drawn from the next frame on.
    ++m_gpuFrameIndex;
    const bool uploadOverlays = m_gpuFrameIndex > 1;
    const bool readableText = WorkspacePreview::enabled();
    if (m_readableTextCache != readableText) {
        m_readableTextCache = readableText;
        markOverlayDirty();
    }

    // 2026-05-26 KG4VCF perf instrumentation: time the whole GPU
    // render path (texture uploads + draw-call submission) so the
    // in-spectrum overlay can show avg/max paint cost and the gap
    // between consecutive paints (proxy for main-thread starvation).
    // ns/1e6 -> ms; perf snapshot averages over the last ~1 s.
    QElapsedTimer paintTimer;
    paintTimer.start();
    {
        const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
        if (m_lastPaintWallMs > 0) {
            PerfMonitor::instance().recordInterFrameGap(
                static_cast<double>(nowMs - m_lastPaintWallMs));
        }
        m_lastPaintWallMs = nowMs;
    }

    QRhi* r = rhi();
    const int w = width();
    const int h = height();
    if (w <= 0 || h <= freqScaleHeight() + kDividerH + 2) { return; }

    const SpectrumLayout layout = spectrumLayout();
    const int specH = layout.spectrum.height();
    // Strip lives on the right edge (overlay texture paints it there).
    // Clip GPU content to w - effectiveStripW() so the trace stops at the
    // strip's border instead of being drawn under it (or fills full width
    // when the strip is hidden).
    const QRect specRect = layout.spectrum;
    const QRect wfRect = layout.waterfall;

    auto* batch = r->nextResourceUpdateBatch();

    // ---- Waterfall texture upload (incremental) ----
    if (!m_waterfall.isNull()) {
        if (m_waterfall.width() != m_wfGpuTexW || m_waterfall.height() != m_wfGpuTexH) {
            m_wfGpuTexW = m_waterfall.width();
            m_wfGpuTexH = m_waterfall.height();
            m_wfGpuTex->setPixelSize(QSize(m_wfGpuTexW, m_wfGpuTexH));
            m_wfGpuTex->create();
            m_wfSrb->setBindings({
                QRhiShaderResourceBinding::uniformBuffer(0, QRhiShaderResourceBinding::FragmentStage, m_wfUbo),
                QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, m_wfGpuTex, m_wfSampler),
            });
            m_wfSrb->create();
            m_wfTexFullUpload = true;
        }

        // 2026-10-11 KG4VCF: rows keep arriving while no frame is drawn (a
        // hidden, covered or minimized window). After a ring's worth of them
        // or more the write row can stand anywhere, even where the last
        // frame left it, and the walk below would send only the remainder
        // and leave the rest of the picture as it was before. Send it all.
        if (m_wfRowsSinceUpload >= m_wfGpuTexH) {
            m_wfTexFullUpload = true;
        }
        m_wfRowsSinceUpload = 0;

        if (m_wfTexFullUpload) {
            QImage rgba = m_waterfall.convertToFormat(QImage::Format_RGBA8888);
            batch->uploadTexture(m_wfGpuTex, QRhiTextureUploadEntry(0, 0,
                QRhiTextureSubresourceUploadDescription(rgba)));
            m_wfLastUploadedRow = m_wfWriteRow;
            m_wfTexFullUpload = false;
        } else if (m_wfWriteRow != m_wfLastUploadedRow) {
            // Incremental: upload only dirty rows
            const int texH = m_wfGpuTexH;
            int row = m_wfLastUploadedRow;
            QVector<QRhiTextureUploadEntry> entries;
            int maxRows = texH;
            while (row != m_wfWriteRow && maxRows-- > 0) {
                row = (row - 1 + texH) % texH;
                const uchar* srcLine = m_waterfall.constScanLine(row);
                QImage rowImg(srcLine, m_wfGpuTexW, 1, m_waterfall.bytesPerLine(),
                              QImage::Format_RGB32);
                QImage rowRgba = rowImg.convertToFormat(QImage::Format_RGBA8888);
                QRhiTextureSubresourceUploadDescription desc(rowRgba);
                desc.setDestinationTopLeft(QPoint(0, row));
                entries.append(QRhiTextureUploadEntry(0, 0, desc));
            }
            if (!entries.isEmpty()) {
                QRhiTextureUploadDescription uploadDesc;
                uploadDesc.setEntries(entries.begin(), entries.end());
                batch->uploadTexture(m_wfGpuTex, uploadDesc);
            }
            m_wfLastUploadedRow = m_wfWriteRow;
        }
    }

    // ---- Waterfall UBO (ring buffer offset) ----
    //
    // 2026-05-25 KG4VCF Option B: GPU sub-row scroll interpolation.
    //
    // The waterfall is a ring-buffer texture: each row push decrements
    // m_wfWriteRow and writes new dBm data at that index.  Sampling the
    // texture at v_uv.y = 0 with rowOffset = m_wfWriteRow/H places the
    // newest row at the top of the viewport.
    //
    // Before Option B, rowOffset jumped by 1/H on every push.  Even with
    // PreciseTimer + WaterfallTicker on its own thread, small drift
    // between the push cadence and the display cadence let the eye see a
    // ~1 Hz hitch in the scroll.
    //
    // Option B turns rowOffset into a CONTINUOUS function of time by
    // having the displayed top row LAG the most recent push by exactly
    // one push period.  At each display frame between push N and push
    // N+1, we blend texel m_wfWriteRow (newest, just pushed at N) with
    // texel (m_wfWriteRow + 1) mod H (the previously-newest, pushed at
    // N-1).  Both texels hold valid data, so the bilinear sampler
    // produces a clean gradient with no garbage-row artifacts.  At the
    // push moment, frac saturates to 1.0 and effectiveRow reaches
    // m_wfWriteRow exactly; immediately after the push m_wfWriteRow has
    // decremented by one and frac has reset to 0, so the formula
    // effectiveRow = m_wfWriteRow + (1 - frac) holds continuous across
    // the boundary (no visible step on push).
    //
    // The visual lag is one push period (~33 ms at the default 30 Hz
    // cadence) -- imperceptible to the operator and the price for not
    // having to invent data that doesn't exist yet.
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    // A remote pan's rows come at the Core's row period: gliding over the
    // update period instead reached the next row early and rested there.
    const float pushPeriodMs = static_cast<float>(waterfallRowPeriodMs());
    const float elapsedMs = static_cast<float>(qMax<qint64>(0, nowMs - m_wfLastPushMs));
    // A remote pan glides by its row clock, which put this frame's rows in
    // (paintEvent): when a row reached the main thread no longer moves it,
    // so a late hand-off neither rests the glide nor jumps it after.
    const float pushFrac = (m_remoteSpectrum && m_remoteRowClock.running())
        ? qBound(0.0f, m_remoteRowClock.progress(), 1.0f)
        : qBound(0.0f, elapsedMs / pushPeriodMs, 1.0f);
    // 2026-10-11 KG4VCF: the glide rests while the waterfall is paused. A
    // paused waterfall shows a fixed set of rows, but every row that arrives
    // underneath still restarts m_wfLastPushMs, and the glide lifted the
    // paused picture a row and slid it back each time. AetherSDR holds its
    // scroll offset at zero while paused as well (SpectrumWidget.cpp
    // waterfallScrollProgressRows() [@aa9336ae]).
    // Screen-thread plan (D9): after a stall the ticker's queued rows are
    // all written at once; the picture is held back by the catch-up rows
    // and glides down to them over the next frames, at most two rows a
    // frame (WaterfallCatchUp.h). The catch-up is 0 in steady running, so
    // the glide is the one above to the bit. The shader holds every row it
    // samples to the ring's rows (waterfall.frag); the ring holds
    // kWaterfallRingMarginRows rows below the rows shown (2026-11-30), so
    // while held back the bottom lines show those real older rows.
    const float catchUpRows = static_cast<float>(waterfallCatchUpRows(nowMs));
    const float clockGlideRows = m_wfLive ? 1.0f - pushFrac + catchUpRows : 0.0f;
    // A native test may hold the glide at a point of its choosing.
    const float glideRows = (m_wfGlideRowsForTest >= 0.0f) ? m_wfGlideRowsForTest
                                                           : clockGlideRows;
    // 2026-10-11 KG4VCF: the ring row and the glide go to the shader apart,
    // with the ring's height. "Both texels hold valid data" above is true of
    // the top of the picture only: at the bottom the glide wants the row
    // below the oldest, which the ring does not hold, and the texture's
    // repeat handed it the newest instead. The shader now holds every row it
    // samples to the rows the ring has (waterfall.frag).
    //
    // 2026-10-11 KG4VCF: "the bilinear sampler produces a clean gradient"
    // above was the cause of a shimmer: a two-row mix is sharp when a row
    // has just settled and a 50/50 blur half way to the next, so the grain
    // of a noisy waterfall pulsed once per row, by 29% where a row is one
    // screen pixel tall. The shader now blends four rows with cubic
    // B-spline weights, ported from AetherSDR texturedquad.frag
    // [@a9a83e66], whose softness is close to the same at every point of
    // the glide. The lag and the clock above are unchanged.
    // Written further down, from the frame plan, only when the waterfall
    // draws (GUI-M1).
    m_imdWaterfallGlideRows = glideRows;
    // 2026-11-30: the fourth value, padding before, is the rows the picture
    // shows; the ring holds kWaterfallRingMarginRows more (waterfall.frag).
    const float wfUniforms[] = {static_cast<float>(m_wfWriteRow), glideRows,
                                static_cast<float>(qMax(1, m_wfGpuTexH)),
                                static_cast<float>(qMax(1, m_wfVisibleRows))};

    // ---- Overlay texture (static, only on state change) ----
    {
        const qreal dpr = devicePixelRatioF();
        const int pw = static_cast<int>(w * dpr);
        const int ph = static_cast<int>(h * dpr);
        // Screen-thread plan (D7): while a resize is settling, a size that
        // needs a new buffer keeps the previous overlay and texture, drawn
        // scaled over the widget, and leaves the rebuild for the frame the
        // settle timer asks for. No longer memory-locked (see
        // rebuildWaterfallImage()).
        const QSize overlaySize(pw, ph);
        if (m_overlayStatic.size() != overlaySize
            && (m_overlayStatic.isNull() || !resizeSettling()
                || m_overlayStaticStore.fits(overlaySize,
                                             QImage::Format_RGBA8888_Premultiplied))) {
            m_overlayStaticStore.reshape(m_overlayStatic, overlaySize,
                                         QImage::Format_RGBA8888_Premultiplied);
            m_overlayStatic.setDevicePixelRatio(dpr);
            m_ovGpuTex->setPixelSize(QSize(pw, ph));
            m_ovGpuTex->create();
            m_ovSrb->setBindings({
                QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, m_ovGpuTex, m_ovSampler),
            });
            m_ovSrb->create();
            m_overlayStaticDirty = true;
        }

        // Phase 3M-4 Task 12 — the IMD overlay needs live re-rendering
        // each frame: its correction annotations glide down the waterfall
        // with the sub-row scroll (drawWaterfallChrome, imdEventY with
        // m_imdWaterfallGlideRows), and its markers follow each accepted
        // frame. Force the otherwise-static overlay to rebuild while the
        // IMD show condition is satisfied. Cost is one QImage repaint per
        // frame; only paid during PureSignal two-tone calibration.
        if (imdOverlayShown()) {
            m_overlayStaticDirty = true;
        }

        // FPS readout: count every GPU frame here, outside the rebuild, and
        // rebuild once a second with the new value. Counted inside the
        // rebuild it reported the overlay's rebuild rate, not the frame rate.
        if (m_showFps) {
            const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
            m_fpsFrameCount++;
            if (m_fpsLastUpdateMs == 0) {
                m_fpsLastUpdateMs = nowMs;
            } else if (nowMs - m_fpsLastUpdateMs >= 1000) {
                const double elapsed = (nowMs - m_fpsLastUpdateMs) / 1000.0;
                m_fpsDisplayValue = static_cast<float>(m_fpsFrameCount / elapsed);
                m_fpsFrameCount   = 0;
                m_fpsLastUpdateMs = nowMs;
                m_overlayStaticDirty = true;
            }
        }

        // 2026-05-26 KG4VCF perf instrumentation: time the overlay-
        // rebuild block (QImage fill + ~16 paint ops + GPU texture
        // upload) so the perf overlay can show avg/max cost and
        // confirm whether this is the dominant per-paint expense.
        QElapsedTimer ovlyTimer;
        // A stale-sized overlay (resize settling, above) is not repainted:
        // the chrome would land at the new size's places in the old image.
        const bool needsOverlayRebuild = m_overlayStaticDirty
            && m_overlayStatic.size() == overlaySize;
        if (needsOverlayRebuild) {
            ovlyTimer.start();
        }
        if (needsOverlayRebuild) {
            m_overlayStatic.fill(Qt::transparent);
            QPainter p(&m_overlayStatic);
            p.setRenderHint(QPainter::Antialiasing, false);

            drawGrid(p, specRect);
            if (m_dbmScaleVisible) {
                // drawDbmScale needs the FULL-WIDTH rect so the strip
                // lands in the reserved right-edge zone at x=[w-kDbmStripW..w-1].
                // Passing the clipped specRect would put the strip INSIDE the spectrum.
                // dBm strip: both render modes use a readable full-height amplitude
                // reference; the 3D surface itself is perspective-foreshortened.
                // From AetherSDR SpectrumWidget.cpp:13983-13989 [@1872028c]
                if (m_spectrumRenderMode == SpectrumRenderMode::Mode3D) {
                    drawDbmScale3D(p, QRect(0, 0, w, specH), dssFloorDbm());
                } else {
                    drawDbmScale(p, QRect(0, 0, w, specH));
                }
            }
            // Plan 4 D9 (Cluster E) + follow-up (option A): TX filter overlay
            // on panadapter (GPU path), MOX-gated.  Painted BEFORE drawBandPlan
            // + drawFreqScale so they overpaint the translucent filter band —
            // matches the QPainter path's z-order.  Same MOX gate as the
            // QPainter call site to keep both paths in lockstep.
            if (m_txFilterVisible && m_moxOverlay) {
                drawTxFilterOverlay(p, specRect);
            }
            // Cached IMD overlay (product markers + optional frequency guides).
            // Show condition mirrors paintEvent (CPU path) and Thetis
            // display.cs:5008 [v2.10.3.13] verbatim.
            if (m_moxOverlay && m_testingIMD && m_showIMDMeasurements
                    && m_displayDuplex) {
                drawImdOverlay(p, specRect);
            }
            drawBandPlan(p, specRect);
            // Sub-epic E: time-scale + LIVE button on the right edge of the
            // waterfall area. Same FULL-WIDTH wfRect contract as the QPainter
            // path — the clipped `wfRect` local at line 3079 cannot be reused
            // because the time-scale helpers expect a wfRect spanning the full
            // widget width (the strip lives in the dBm-strip column).
            //
            // drawTimeScale must paint AFTER drawFreqScale so the LIVE
            // button (in the freq-scale row) is on top of the freq labels —
            // when paused the 40px button extends slightly past the
            // dBm-strip column's left edge into freq-scale territory.
            const QRect wfRectFull = layout.waterfallChrome;
            p.fillRect(layout.divider, QColor(0x30, 0x40, 0x50));
            drawFreqScale(p, layout.frequency);
            drawTimeScale(p, wfRectFull);
            drawDsrOverlay(p, specRect, wfRectFull);
            // TNF notch overlay, GPU static-overlay path.  Same relative
            // ordering as the CPU paintEvent above and as AetherSDR
            // src/gui/SpectrumWidget.cpp:12013-12016 [@c6481cbf], where
            // drawTnfMarkers likewise precedes drawSpotMarkers in the
            // frequency-plane painter.  Missing THIS call site while
            // having the CPU one is a silent GPU-only regression, since
            // NEREUS_GPU_SPECTRUM is the shipping path.
            drawNotchMarkers(p, notchSpecRect());
            // Phase 3J-2 Task E1: spot overlay before VFO marker so labels
            // sit below the slice marker chrome. Mirrors the CPU paintEvent
            // ordering and AetherSDR SpectrumWidget.cpp:3787 [@0cd4559]
            // (drawSpotMarkers between trace and drawSliceMarkers).
            if (m_showSpots) {
                drawSpotMarkers(p, specRect);
            }
            // Band stack plan Task 11: under the slice markers, as in paintEvent.
            drawBandStackTicks(p, specRect);
            // Roundtable tags are not baked here. A report or an age would
            // otherwise rebuild this whole chrome texture. Their child
            // widget paints independently of both GPU overlay textures.
            drawVfoMarker(p, specRect, wfRect);
            drawOffScreenIndicator(p, specRect, wfRect);

            // Phase 3G-8 commit 10: waterfall chrome (filter/zero line/
            // opacity dim) lands in the overlay texture on GPU
            // so the same setters work in both paths. Overlay texture
            // invalidation keys track every setter that feeds this plus
            // VFO/filter changes via setVfoFrequency/setFilterOffset.
            drawWaterfallChrome(p, wfRect);

            // 2026-05-26 KG4VCF dual-layer overlay split: peak-hold
            // trace + peak blobs + noise floor are NO LONGER painted
            // here.  They live in m_overlayDynamic which rebuilds at
            // 30 Hz (cheap) -- this static texture only rebuilds on
            // state change, so the expensive chrome work (grid,
            // scales, bandplan, freq/time scale, VFO marker, spot
            // markers, waterfall chrome) amortises to ~zero per
            // frame.

            // Bin width corner readout — Thetis lblDisplayBinWidth
            // (setup.cs:7061 [v2.10.3.13]).  Mirrors the CPU drawSpectrum
            // call; GPU overlay was missing it before this commit so the
            // toggle silently did nothing in the default Metal path.
            if (m_showBinWidth) {
                const double bw = binWidthHz();
                if (bw > 0.0) {
                    const QString bwText = QString::number(bw, 'f', 3)
                                         + QStringLiteral(" Hz/bin");
                    drawTextOverlay(p, specRect, OverlayPosition::BottomRight,
                                    bwText, m_gridTextColor);
                }
            }

            // Peak value overlay — Thetis console.cs:20073 PeakTextDelay
            // (refresh interval).  m_peakTextCache is rebuilt by the
            // m_peakTextTimer slot (SpectrumWidget.cpp:1735+) when the
            // toggle is on; this just renders the cached string through
            // drawTextOverlay so the GPU path has parity with CPU.
            if (m_showPeakValueOverlay && !m_peakTextCache.isEmpty()) {
                drawTextOverlay(p, specRect, m_peakValuePosition,
                                m_peakTextCache, m_peakValueColor);
            }

            // FPS overlay for GPU mode (QPainter path draws its own
            // counter in paintEvent). Drawn into the cached overlay
            // texture means it only updates on state changes or VFO
            // tuning — good enough for a diagnostic counter and avoids
            // re-uploading every frame.
            // The value is counted per frame above, refreshed once a second.
            if (m_showFps) {
                const QString fpsText =
                    QStringLiteral("%1 fps").arg(m_fpsDisplayValue, 0, 'f', 1);
                QFont ff = WorkspacePreview::readableFont(p.font(), p.device());
                ff.setPixelSize(WorkspacePreview::readableTextPixelSize(11));
                p.setFont(ff);
                p.setPen(m_gridTextColor);
                const int tw = p.fontMetrics().horizontalAdvance(fpsText);
                p.drawText(specRect.right() - tw - 8, specRect.top() + 14, fpsText);
            }

            // Cursor info — guarded by m_showCursorFreq (B8 Task 21).
            if (m_showCursorFreq && m_mouseInWidget) {
                drawCursorInfo(p, specRect);
            }

            // 2026-05-26 KG4VCF perf instrumentation overlay.  Painted
            // into the static cache so the cost is only paid when the
            // 1 Hz perf-poll timer invalidates the overlay (see
            // SpectrumWidget ctor).  Operator toggles via View ->
            // Performance Overlay; persisted under "ShowPerfOverlay".
            if (m_showPerfOverlay) {
                // Read the cached snapshot (the 1 Hz poll timer is the
                // sole snapshotAndClearDeltas() consumer; reading
                // here non-destructively avoids double-clearing the
                // delta counters).
                const auto stats =
                    PerfMonitor::instance().lastSnapshot();
                const QStringList lines = perfOverlayLines();
                QFont pf = WorkspacePreview::readableFont(p.font(), p.device());
                pf.setPixelSize(WorkspacePreview::readableTextPixelSize(11));
                pf.setFamily(QStringLiteral("Menlo"));
                p.setFont(pf);
                const QFontMetrics fm(pf,p.device());
                const int lineH = fm.height();
                int maxW = 0;
                for (const QString& s : lines) {
                    maxW = qMax(maxW, fm.horizontalAdvance(s));
                }
                const int padX = 8;
                const int padY = 4;
                const int boxW = maxW + 2 * padX;
                const int boxH = lines.size() * lineH + 2 * padY;
                // 2026-05-26 KG4VCF: top-right of the spectrum region.
                // The SpectrumOverlayPanel (10-button panel) lives in
                // the top-left of the spectrum, so a left-anchored
                // box slips behind those controls.  Top-right is
                // shared with the FPS counter (single line); push the
                // perf overlay down by ~22 px when FPS is on so they
                // do not collide.  specRect already excludes the
                // dBm strip column so we do not need to subtract
                // effectiveStripW() again.
                const int boxX = specRect.right() - boxW - 8;
                const int fpsOffset = m_showFps ? 22 : 0;
                const int boxY = specRect.top() + 8 + fpsOffset;
                // Health-coloured background: red if underruns/drops/
                // compressing OR paint/gap exceeds 33 ms; amber if any
                // metric is hot but functional; green when clean.
                // 2026-05-26 KG4VCF: factor audio ring-fill into the
                // health colour.  audioFillMinMs < 5 ms means the
                // plugin only had 5 ms of audio left at the worst
                // point in the last window -- a hair away from
                // underrun even if the underrun counter is still 0.
                const bool audioTight = stats.audioFillSamples > 0
                                     && stats.audioFillMinMs < 5.0;
                const bool audioWarn  = stats.audioFillSamples > 0
                                     && stats.audioFillMinMs < 15.0;
                bool red   = stats.audioUnderrunsDelta > 0
                          || stats.udpDropsDelta > 0
                          || stats.txIqUnderrunsDelta > 0
                          || stats.memCompressing
                          || stats.paintMsMax > 33.0
                          || stats.gapMsMax   > 50.0
                          || audioTight;
                bool amber = !red && (stats.paintMsMax > 20.0
                                   || stats.gapMsMax   > 40.0
                                   || stats.ovlyMsMax  > 15.0
                                   || audioWarn);
                const QColor bg = red   ? QColor(80, 20, 20, 220)
                                : amber ? QColor(80, 60, 20, 220)
                                        : QColor(20, 40, 20, 220);
                const QColor border = red   ? QColor(200, 80, 80)
                                    : amber ? QColor(200, 160, 60)
                                            : QColor(80, 200, 80);
                p.setPen(QPen(border, 1));
                p.setBrush(bg);
                p.drawRect(boxX, boxY, boxW, boxH);
                p.setPen(QColor(220, 220, 220));
                for (int i = 0; i < lines.size(); ++i) {
                    p.drawText(boxX + padX,
                               boxY + padY + fm.ascent() + i * lineH,
                               lines.at(i));
                }
            }

            // HIGH SWR / PA safety overlay — painted last so it sits on top
            // of all other chrome. From Thetis display.cs:4183-4201 [v2.10.3.13].
            paintHighSwrOverlay(p);

            m_overlayStaticDirty = false;
            m_overlayNeedsUpload = true;
        }
        if (needsOverlayRebuild) {
            PerfMonitor::instance().recordOverlayRebuild(
                static_cast<double>(ovlyTimer.nsecsElapsed()) / 1e6);
        }

        if (uploadOverlays && m_overlayNeedsUpload) {
            batch->uploadTexture(m_ovGpuTex, QRhiTextureUploadEntry(0, 0,
                QRhiTextureSubresourceUploadDescription(m_overlayStatic)));
            m_overlayNeedsUpload = false;
        }

        // ---- Dynamic overlay (peak-hold trace + peak blobs + NF) ----
        // 2026-05-26 KG4VCF dual-layer split: rebuild ONLY this small
        // set of per-frame features.  Chrome stays cached in
        // m_overlayStatic.  No chrome paint ops here = cheap rebuild
        // even under heavy system load.
        //
        // Sizing follows the static layer (full window) so the GPU
        // composite can use the same quad geometry + UBO.  Bytes
        // touched per rebuild are dominated by the QImage::fill -- a
        // memset over ~1.6 MB pinned memory, which under our mlock
        // pass is deterministic-latency regardless of system memory
        // pressure.  The per-frame paint ops themselves (3 ellipses
        // + 3 small text labels + 1 polyline + 1 dashed line) are
        // < 1 ms even under contention.
        // Screen-thread plan (D7): held while a resize settles, as the
        // static layer above.
        if (m_overlayDynamic.size() != overlaySize
            && (m_overlayDynamic.isNull() || !resizeSettling()
                || m_overlayDynamicStore.fits(overlaySize,
                                              QImage::Format_RGBA8888_Premultiplied))) {
            m_overlayDynamicStore.reshape(m_overlayDynamic, overlaySize,
                                          QImage::Format_RGBA8888_Premultiplied);
            m_overlayDynamic.setDevicePixelRatio(dpr);
            // Same uninitialized-buffer hazard as the init path above: the
            // rebuild below only touches the spectrum-height band, while the
            // quad samples the full texture.  Codex review, PR #291.
            m_overlayDynamic.fill(Qt::transparent);
            m_ovDynGpuTex->setPixelSize(QSize(pw, ph));
            m_ovDynGpuTex->create();
            // Clearing the QImage above does not reach the new texture,
            // whose memory is undefined until uploaded: the next rebuild
            // uploads every row of it.
            m_overlayDynamicRows.textureCreated(ph);
            m_ovDynSrb->setBindings({
                QRhiShaderResourceBinding::sampledTexture(1,
                    QRhiShaderResourceBinding::FragmentStage,
                    m_ovDynGpuTex, m_ovSampler),
            });
            m_ovDynSrb->create();
            m_overlayDynamicDirty = true;
        }

        // The spectrum band in device rows. When it differs from the rows
        // that may still hold earlier pixels (it got shorter, or the
        // texture was just created), rebuild now even if no overlay
        // feature asked: those rows must be cleared on the GPU.
        const int dynBandRows = qMax(1, static_cast<int>(specH * dpr));
        if (m_overlayDynamicRows.needsRebuild(dynBandRows)) {
            m_overlayDynamicDirty = true;
        }

        if (m_overlayDynamicDirty && m_overlayDynamic.size() == overlaySize) {
            QElapsedTimer dynTimer;
            dynTimer.start();

            // 2026-05-26 KG4VCF perf polish: partial-region rebuild.
            // The dynamic-overlay features (peak hold trace, peak blobs,
            // noise floor) ONLY paint into the spectrum portion of the
            // widget; the waterfall portion below is always transparent.
            // Bench under load 279 showed 75 / 82 samples of paint cost
            // were stuck in QRhiMetal::enqueueResourceUpdates -- the
            // Metal command queue was contended.  Halving the texture
            // upload bandwidth (only spectrum area, not full window)
            // proportionally reduces Metal queue pressure.
            //
            // Clear + upload only the spectrum region in device pixels.
            // CompositionMode_Source replaces the existing pixels with
            // transparent (vs Alpha-blend which would leave them).
            // 2026-10-09 KG4VCF: the band alone was not enough. Rows
            // below a spectrum that got shorter kept the lines drawn
            // while it was taller, and a created texture's rows below
            // the band were never written at all, so stale noise-floor
            // lines showed over the frequency scale and the waterfall.
            // The region now also covers every row that may still hold
            // an earlier frame (m_overlayDynamicRows), which is the
            // band itself in steady state.
            const QRect dynRectDevPx(0, 0, pw,
                m_overlayDynamicRows.beginUpload(dynBandRows));

            {
                QPainter clearP(&m_overlayDynamic);
                clearP.setCompositionMode(QPainter::CompositionMode_Source);
                clearP.fillRect(dynRectDevPx, Qt::transparent);
            }

            QPainter pd(&m_overlayDynamic);
            pd.setRenderHint(QPainter::Antialiasing, false);
            // Paint only inside the band, so the rows beyond it that this
            // upload clears hold nothing the row tracking does not know
            // about. Nothing below the band was ever uploaded from here.
            pd.setClipRect(QRectF(0.0, 0.0, pw / dpr, dynBandRows / dpr));

            if ((m_activePeakHold.enabled() || m_peakBlobs.enabled()) &&
                !m_renderedPixels.isEmpty()) {
                if (m_activePeakHold.active() && m_activePeakHold.size() > 0) {
                    paintActivePeakHoldTrace(pd, specRect);
                }
                if (m_peakBlobs.enabled() && !m_peakBlobs.displayDelayed()
                    && !m_peakBlobs.blobs().isEmpty()) {
                    paintPeakBlobs(pd, specRect);
                }
            }
            paintNoiseFloorOverlay(pd, specRect);

            // Reuse PerfMonitor's ovly metric for the *dynamic* rebuild
            // cost since that's now the per-frame variable; chrome
            // rebuilds are rare and their cost amortises out of the
            // 1 s perf window.
            PerfMonitor::instance().recordOverlayRebuild(
                static_cast<double>(dynTimer.nsecsElapsed()) / 1e6);

            // 2026-12-02: ended before the upload is described. QImage's copy
            // constructor deep-copies an image a painter is still open on,
            // so building the description with pd open copied the whole
            // overlay on every frame (stack sample: renderGpuFrame ->
            // QRhiTextureSubresourceUploadDescription -> QImage::copy).
            pd.end();

            // Partial-region upload.  setSourceTopLeft / setSourceSize
            // tell QRhi to copy only the spectrum portion of the QImage
            // into the matching region of the texture; the rest of the
            // texture is untouched.  Cuts Metal command-buffer payload
            // by 30-50% depending on spectrum / waterfall split.
            QRhiTextureSubresourceUploadDescription desc(m_overlayDynamic);
            ++m_overlayDynamicUploads;
            if (desc.image().constBits() != m_overlayDynamic.constBits()) {
                ++m_overlayDynamicUploadCopies;
            }
            desc.setSourceTopLeft(QPoint(0, 0));
            desc.setSourceSize(dynRectDevPx.size());
            desc.setDestinationTopLeft(QPoint(0, 0));
            batch->uploadTexture(m_ovDynGpuTex, QRhiTextureUploadEntry(0, 0, desc));
            m_overlayDynamicDirty = false;
        }
    }

    // ---- 3DSS mesh resource updates (only when 3D is the active mode) ----
    // Queued alongside the FFT vertex updates below so a single
    // cb->resourceUpdate(batch) submits everything for this frame. dpr is
    // computed locally here (rather than reusing the post-beginPass
    // declaration below) because renderTarget()->pixelSize() does not
    // require an active pass, and these batch writes must be recorded
    // before cb->resourceUpdate(batch) consumes the batch.
    if (m_spectrumRenderMode == SpectrumRenderMode::Mode3D) {
        rebuildDssMeshIfNeeded(batch);
        uploadDssPaletteLut(batch);
        uploadDssHeightRows(batch);
        const QSize dssOutputSize = renderTarget()->pixelSize();
        const float dssDpr =
            dssOutputSize.width() / static_cast<float>(qMax(1, w));
        // The mesh uniforms are written below, from the frame plan, only
        // when the mesh is drawn (GUI-I2).
        // Task 10: CPU fallback surface, built/uploaded only when the mesh
        // pipeline never came up (RGBA16F unsupported at
        // initDssMeshPipeline() time -- see its warning log). Skipped
        // whenever the mesh is live: no point paying for a QImage rebuild
        // the draw-call chain below will never composite.
        if (!m_dssMeshReady) {
            uploadDssFallbackImage(batch, specRect, dssDpr);
        }
    }

    // ---- Spectrum-region draw selection ----
    // Which spectrum-region draw this frame makes, and which trace buffers
    // it writes and binds, decided once by planSpectrumTraceFrame()
    // (SpectrumTraceFramePlan.h), after the 3DSS updates above (they can
    // clear m_dssMeshReady or size the fallback texture). The trace uploads
    // below and the draw calls after beginPass both read this plan, so a
    // buffer is never written in a frame that does not bind it.
    SpectrumTraceFrameInputs traceIn;
    traceIn.mode3D = (m_spectrumRenderMode == SpectrumRenderMode::Mode3D);
    traceIn.dssMeshReady = m_dssMeshReady;
    traceIn.dssHasRows = m_dss.rowCount() > 0;
    traceIn.dssFallbackReady =
        m_ovPipeline && m_dssFallbackSrb && m_dssFallbackTexW > 0;
    traceIn.tracePipelines = m_fftFillPipeline && m_fftLinePipeline;
    traceIn.traceBuffers = m_fftLineVbo && m_fftFillVbo;
    traceIn.peakBuffer = m_fftPeakVbo != nullptr;
    traceIn.hasPixels = !m_renderedPixels.isEmpty();
    traceIn.panFill = m_panFill;
    traceIn.peakHoldReady = m_peakHoldEnabled
        && m_pxPeakHold.size() == m_renderedPixels.size();
    traceIn.showsTransmitView = showsTransmitView();
    traceIn.waterfallPipeline = m_wfPipeline != nullptr;
    traceIn.heldTrace = m_visibleBinCount > 0;
    traceIn.heldFill = m_fftFillHasData;
    traceIn.heldPeak = m_peakHoldHasData;
    const SpectrumTraceFramePlan trace = planSpectrumTraceFrame(traceIn);

    // GUI-I2 / GUI-M1 (fix wave 2026-09-30): the 3DSS mesh and waterfall
    // uniform buffers are dynamic, so a write the frame does not bind stays
    // pending in Metal's list (see SpectrumTraceFramePlan.h). Each is
    // written only in a frame that draws with it.
    if (trace.writeDssMeshUbo) {
        const QSize dssOutputSize = renderTarget()->pixelSize();
        const float dssDpr =
            dssOutputSize.width() / static_cast<float>(qMax(1, w));
        writeDssMeshUbo(batch, specRect, dssDpr);
    }
    if (trace.writeWaterfallUbo) {
        batch->updateDynamicBuffer(m_wfUbo, 0, sizeof(wfUniforms), wfUniforms);
    }

    // ---- FFT spectrum vertices ----
    // GPU vertex generation -- one vertex per display pixel.  Mirrors
    // Thetis Display.cs:5249-5378 [v2.10.3.13] per-pixel render loop
    // (DrawLine over current_display_data[i], i = 0..nDecimatedWidth-1).
    // Honours:
    //   - local m_dbmCalOffset (shifts local pixels before y mapping)
    //   - m_gradientEnabled (off = flat m_fillColor, on = heatmap)
    //   - m_panFill (skips fill VBO update when disabled)
    //   - m_fillColor / m_fillAlpha (used for the flat-fill path)
    //   - m_peakHoldEnabled (generates a second line VBO for peak hold)
    //
    // Written only when this frame binds them (the trace plan, above). Qt's
    // Metal backend keeps a partial dynamic-buffer write in the buffer's
    // pending list until the buffer is next bound
    // (QRhiMetal::executeBufferHostWritesForSlot, qrhimetal.mm, Qt 6.11);
    // a buffer written every frame and never bound -- the 2D trace under a
    // 3D pan, the fill with pan fill off -- kept every frame's vertex copy,
    // 23 GB in 2.5 hours on the desktop window.
    if (trace.writeLine) {
        const int n = qMin(m_renderedPixels.size(), kMaxFftBins);
        m_visibleBinCount = n;

        // Display pill plan Task 5: the loop that was here is
        // buildFftTraceVertices(), so a test can read what is uploaded.
        QVector<float> lineVerts;
        const bool buildFill = trace.writeFill;
        QVector<float> fillVerts;
        // The trace's dBm floor, once per frame for the trace and the peak
        // hold (it measures the band plan strip's font).
        // From Longpath src/gui/SpectrumWidget.cpp:11660 [@383f058]: the floor
        // (yFloor) is the top of the band plan strip; the fill still reaches yBot.
        const float traceFloorNdc = fftTraceFloorNdc(specRect);
        buildFftTraceVertices(n, traceFloorNdc, buildFill, lineVerts, fillVerts);

        // The live trace goes up as geometry of its line width, in device
        // pixels of the spectrum viewport the line pass below draws in.
        // The width it was built for is kept: it decides the pipeline and
        // the vertex count of that pass.
        const float traceDpr = renderTarget()->pixelSize().width()
                             / static_cast<float>(qMax(1, w));
        m_traceRibbonWidthPx = m_lineWidth * traceDpr;
        QVector<float> ribbonVerts;
        buildSpectrumTraceRibbon(lineVerts, n, kFftVertStride,
                                 static_cast<float>(specRect.width()) * traceDpr,
                                 static_cast<float>(specRect.height()) * traceDpr,
                                 m_traceRibbonWidthPx, ribbonVerts);
        if (!ribbonVerts.isEmpty()) {
            batch->updateDynamicBuffer(m_fftLineVbo, 0,
                static_cast<quint32>(ribbonVerts.size() * sizeof(float)), ribbonVerts.constData());
        }
        if (buildFill) {
            batch->updateDynamicBuffer(m_fftFillVbo, 0,
                n * 2 * kFftVertStride * sizeof(float), fillVerts.constData());
        }

        // Peak hold VBO lives alongside the line VBO -- generated here,
        // drawn in the render pass after the main line. When peak hold
        // is off we leave the buffer stale and skip the draw call via
        // m_peakHoldHasData.  Per-display-pixel array (m_pxPeakHold) is
        // sized to m_renderedPixels in updateSpectrumLinear.
        if (trace.writePeak) {
            QVector<float> peakVerts;
            buildFftPeakVertices(n, traceFloorNdc, peakVerts);
            batch->updateDynamicBuffer(m_fftPeakVbo, 0,
                n * kFftVertStride * sizeof(float), peakVerts.constData());
        }
    } else if (!trace.heldTrace) {
        // Nothing this frame binds the trace buffers, so nothing was written
        // to them: they no longer hold a trace to redraw later.
        m_visibleBinCount = 0;
    }
    m_fftFillHasData = trace.heldFill;
    m_peakHoldHasData = trace.heldPeak;

    // Display pill plan Task 5: the spectrum background layer, only while
    // the background is on. Off, nothing is created, uploaded or drawn.
    const bool drawsBackground = prepareBackgroundLayer(batch, specRect);

    // Screen-thread plan (D6): the flags' S-meter bars, at the pass's ratio.
    prepareLevelBarLayers(batch,
        renderTarget()->pixelSize().width() / static_cast<qreal>(qMax(1, w)));

    cb->resourceUpdate(batch);

    // ---- Begin render pass ----
    const QColor clearColor = WorkspacePreview::dataBackground(QColor(0x0a, 0x0a, 0x14), "app-bg");
    cb->beginPass(renderTarget(), clearColor, {1.0f, 0});

    const QSize outputSize = renderTarget()->pixelSize();
    const float dpr = outputSize.width() / static_cast<float>(qMax(1, w));

    // Draw waterfall
    if (trace.drawsWaterfall) {
        cb->setGraphicsPipeline(m_wfPipeline);
        cb->setShaderResources(m_wfSrb);
        float vpX = static_cast<float>(wfRect.x()) * dpr;
        float vpY = static_cast<float>(h - wfRect.bottom() - 1) * dpr;
        float vpW = static_cast<float>(wfRect.width()) * dpr;
        float vpH = static_cast<float>(wfRect.height()) * dpr;
        cb->setViewport({vpX, vpY, vpW, vpH});
        const QRhiCommandBuffer::VertexInput vbuf(m_wfVbo, 0);
        cb->setVertexInput(0, 1, &vbuf);
        cb->draw(4);
    }

    // Display pill plan Task 5: the background, under the trace and under
    // the grid the chrome overlay draws later.
    // From AetherSDR src/gui/SpectrumWidget.cpp:14452-14465 [@1e0718ad]
    // Draw background-image quad BELOW the FFT — same overlay pipeline,
    // different SRB.  Sits between the waterfall pass and the FFT pass so
    // the FFT trace ends up on top of any user-set bg image, matching the
    // software paint path's ordering.
    // NereusSDR, based on AetherSDR: the quad fills the spectrum viewport,
    // which is the size its texture was built at.
    if (drawsBackground) {
        cb->setGraphicsPipeline(m_ovPipeline);
        cb->setShaderResources(m_bgSrb);
        cb->setViewport({static_cast<float>(specRect.x()) * dpr,
                         static_cast<float>(h - specRect.bottom() - 1) * dpr,
                         static_cast<float>(specRect.width()) * dpr,
                         static_cast<float>(specRect.height()) * dpr});
        const QRhiCommandBuffer::VertexInput vbuf(m_ovVbo, 0);
        cb->setVertexInput(0, 1, &vbuf);
        cb->draw(4);
    }

    // Spectrum region: the 3DSS surface, or the classic FFT trace.
    // 3DSS replaces only the spectrum trace: the surface fills specRect and
    // the waterfall, divider, freq scale, and all overlays keep their
    // normal 2D positions. Everything below is identical to 2D except the
    // FFT trace is swapped for the 3DSS surface quad inside specRect.
    // From AetherSDR SpectrumWidget.cpp:13304-13307 [@1872028c].
    // The region draw comes from the trace plan decided above, before the
    // resource updates.
    if (trace.drawsDssMesh) {
        const float specVpX = static_cast<float>(specRect.x()) * dpr;
        const float specVpY = static_cast<float>(h - specRect.bottom() - 1) * dpr;
        const float specVpW = static_cast<float>(specRect.width()) * dpr;
        const float specVpH = static_cast<float>(specRect.height()) * dpr;
        const QRhiViewport specVp(specVpX, specVpY, specVpW, specVpH);
        const int rows = m_dss.visibleRowCount();

        cb->setGraphicsPipeline(m_dssFillPipeline);
        cb->setShaderResources(m_dssSrb);
        cb->setViewport(specVp);
        const QRhiCommandBuffer::VertexInput fillVbuf(m_dssMeshVbo, 0);
        cb->setVertexInput(0, 1, &fillVbuf);
        cb->draw(rows * dssFillVerticesPerRow(m_dssMeshCols));

        // OpenGL binds the fill pipeline here too (dssOutlinePipelineFor) --
        // m_dssLinePipeline is null on that backend, never created above.
        cb->setGraphicsPipeline(dssOutlinePipelineFor(
            m_dssOutlinePipelineMode, m_dssFillPipeline, m_dssLinePipeline));
        cb->setShaderResources(m_dssSrb);
        cb->setViewport(specVp);
        const QRhiCommandBuffer::VertexInput lineVbuf(m_dssMeshLineVbo, 0);
        cb->setVertexInput(0, 1, &lineVbuf);
        cb->draw(rows * dssLineVerticesPerRow(m_dssMeshCols));
    } else if (trace.drawsDssFallback) {
        // Task 10: CPU cached-image fallback (mesh pipeline unavailable --
        // is3D is false here precisely because m_dssMeshReady is false, so
        // this branch is Mode3D's ONLY remaining path; it must win over the
        // classic-FFT-trace branch below or 3D mode would silently render
        // the 2D trace instead of the CPU surface it's supposed to fall
        // back to). Reuses the overlay pipeline/VBO -- the same textured
        // full-screen-quad shader every static/dynamic overlay draw already
        // uses -- with its own SRB bound to the small capped-resolution DSS
        // texture, stretched to the spectrum viewport exactly like the mesh
        // draw above. From AetherSDR SpectrumWidget.cpp:14643-14654
        // [@1872028c] (upstream's own `is3D && m_ovPipeline && m_dssSrb &&
        // m_dssTexW > 0` cached-image draw, same shape, this task's own
        // field names).
        const float specVpX = static_cast<float>(specRect.x()) * dpr;
        const float specVpY = static_cast<float>(h - specRect.bottom() - 1) * dpr;
        const float specVpW = static_cast<float>(specRect.width()) * dpr;
        const float specVpH = static_cast<float>(specRect.height()) * dpr;
        cb->setGraphicsPipeline(m_ovPipeline);
        cb->setShaderResources(m_dssFallbackSrb);
        cb->setViewport({specVpX, specVpY, specVpW, specVpH});
        const QRhiCommandBuffer::VertexInput vbuf(m_ovVbo, 0);
        cb->setVertexInput(0, 1, &vbuf);
        cb->draw(4);
    } else if (trace.drawsTrace) {
        float specVpX = static_cast<float>(specRect.x()) * dpr;
        float specVpY = static_cast<float>(h - specRect.bottom() - 1) * dpr;
        float specVpW = static_cast<float>(specRect.width()) * dpr;
        float specVpH = static_cast<float>(specRect.height()) * dpr;
        QRhiViewport specVp(specVpX, specVpY, specVpW, specVpH);

        // Fill pass — Phase 3G-8 commit 10: skip when fill is disabled.
        if (trace.bindFill) {
            cb->setGraphicsPipeline(m_fftFillPipeline);
            cb->setShaderResources(m_fftSrb);
            cb->setViewport(specVp);
            const QRhiCommandBuffer::VertexInput fillVbuf(m_fftFillVbo, 0);
            cb->setVertexInput(0, 1, &fillVbuf);
            cb->draw(m_visibleBinCount * 2);
        }

        // Peak hold line (drawn before main line so live trace is on top).
        if (trace.bindPeak) {
            cb->setGraphicsPipeline(m_fftLinePipeline);
            cb->setShaderResources(m_fftSrb);
            cb->setViewport(specVp);
            const QRhiCommandBuffer::VertexInput peakVbuf(m_fftPeakVbo, 0);
            cb->setVertexInput(0, 1, &peakVbuf);
            cb->draw(m_visibleBinCount);
        }

        // Line pass: the trace's geometry (SpectrumTraceRibbon.h). Wider
        // than a device pixel it is a triangle strip, which the fill
        // pipeline draws; at a device pixel or under it is the line strip.
        // (The line pipeline is one device pixel wide whatever the width.)
        const int traceVertices =
            traceRibbonVertexCount(m_visibleBinCount, m_traceRibbonWidthPx);
        if (traceVertices > 0) {
            cb->setGraphicsPipeline(
                traceRibbonTopology(m_traceRibbonWidthPx) == TraceRibbonTopology::LineStrip
                    ? m_fftLinePipeline : m_fftFillPipeline);
            cb->setShaderResources(m_fftSrb);
            cb->setViewport(specVp);
            const QRhiCommandBuffer::VertexInput lineVbuf(m_fftLineVbo, 0);
            cb->setVertexInput(0, 1, &lineVbuf);
            cb->draw(traceVertices);
        }
    }

    // Draw overlay -- static chrome layer first, then dynamic
    // overlays on top.  Same pipeline + VBO; only the SRB / texture
    // binding differs.  Order matters: chrome includes the
    // freq/dBm/time scales which need to read clean from the
    // spectrum; dynamic overlays (peak blobs / peak hold / NF) sit
    // on top of chrome.
    if (m_ovPipeline) {
        cb->setGraphicsPipeline(m_ovPipeline);
        cb->setViewport({0, 0,
            static_cast<float>(outputSize.width()),
            static_cast<float>(outputSize.height())});
        const QRhiCommandBuffer::VertexInput vbuf(m_ovVbo, 0);
        cb->setVertexInput(0, 1, &vbuf);
        // Chrome layer.
        cb->setShaderResources(m_ovSrb);
        cb->draw(4);
        // Dynamic layer (peak hold / peak blobs / noise floor).
        // 2026-05-26 KG4VCF dual-layer overlay split.
        if (m_ovDynSrb) {
            cb->setShaderResources(m_ovDynSrb);
            cb->draw(4);
        }
        // The flags' S-meter bars over everything this pass draws, as the
        // flags lie over the spectrum.
        drawLevelBarLayers(cb, h, dpr);
    }

    cb->endPass();

    // 2026-05-26 KG4VCF perf instrumentation: record total render
    // cost (texture uploads + draw-call submission, both main-thread).
    // Excludes GPU-side execution because that completes asynchronously
    // after this function returns -- this is purely the CPU-side
    // command-build cost the main thread paid.
    PerfMonitor::instance().recordPaintFrame(
        static_cast<double>(paintTimer.nsecsElapsed()) / 1e6);
}

// Screen-thread plan (D6), NereusSDR-native: the level bar layer.
void SpectrumWidget::prepareLevelBarLayers(QRhiResourceUpdateBatch* batch, qreal dpr)
{
    m_levelBarDraws.clear();
    m_gpuLevelBars.erase(std::remove_if(m_gpuLevelBars.begin(), m_gpuLevelBars.end(),
                                        [](const GpuLevelBar& g) { return g.flag.isNull(); }),
                         m_gpuLevelBars.end());
    if (!m_ovPipeline || !m_ovSampler) {
        return;
    }
    QRhi* r = rhi();
    const bool readable = WorkspacePreview::enabled();
    const QRgb panel = VfoWidget::panelFill().rgba();
    // children() is the stacking order, bottom first: a higher flag's bar
    // is drawn over a lower one's, as the flags lie.
    for (QObject* child : children()) {
        auto* flag = qobject_cast<VfoWidget*>(child);
        if (flag == nullptr || flag->isHidden() || !flag->levelBarDrawnElsewhere()) {
            continue;
        }
        const VfoLevelBar* bar = flag->levelBar();
        const QRect barRect(bar->mapTo(this, QPoint(0, 0)), bar->size());
        if (bar->isHidden() || barRect.isEmpty() || !rect().contains(barRect)) {
            continue;
        }
        std::size_t index = 0;
        while (index < m_gpuLevelBars.size() && m_gpuLevelBars[index].flag != flag) {
            ++index;
        }
        if (index == m_gpuLevelBars.size()) {
            m_gpuLevelBars.emplace_back();
            m_gpuLevelBars.back().flag = flag;
        }
        GpuLevelBar& g = m_gpuLevelBars[index];
        const QSize px(qMax(1, qRound(bar->width() * dpr)), qMax(1, qRound(bar->height() * dpr)));
        if (!g.texture || g.pixels != px) {
            g.srb.reset();
            g.texture.reset(r->newTexture(QRhiTexture::RGBA8, px));
            if (!g.texture->create()) {
                qCWarning(lcSpectrum) << "SpectrumWidget: level bar texture not created" << px;
                g.texture.reset();
                continue;
            }
            g.srb.reset(r->newShaderResourceBindings());
            g.srb->setBindings({
                QRhiShaderResourceBinding::sampledTexture(1,
                    QRhiShaderResourceBinding::FragmentStage, g.texture.get(), m_ovSampler),
            });
            g.srb->create();
            g.pixels = px;
            g.uploaded = false;
        }
        if (!g.uploaded || g.revision != bar->pictureRevision() || g.panel != panel
            || g.readableText != readable) {
            // Drawn in the backing store's format, as the flag drew it, then
            // reordered for the texture.
            const QImage picture = flag->levelBarPicture(dpr)
                                       .convertToFormat(QImage::Format_RGBA8888_Premultiplied);
            batch->uploadTexture(g.texture.get(), QRhiTextureUploadEntry(0, 0,
                QRhiTextureSubresourceUploadDescription(picture)));
            g.revision = bar->pictureRevision();
            g.panel = panel;
            g.readableText = readable;
            g.uploaded = true;
            ++m_levelBarUploads;
        }
        m_levelBarDraws.emplace_back(index, barRect);
    }
}

void SpectrumWidget::drawLevelBarLayers(QRhiCommandBuffer* cb, int widgetH, float dpr)
{
    // The overlay pipeline and quad are bound; each bar is that quad over
    // its own rectangle, blended premultiplied as the window blends the flag.
    for (const auto& [index, barRect] : m_levelBarDraws) {
        const GpuLevelBar& g = m_gpuLevelBars[index];
        if (!g.srb) {
            continue;
        }
        cb->setShaderResources(g.srb.get());
        cb->setViewport({static_cast<float>(barRect.x()) * dpr,
                         static_cast<float>(widgetH - barRect.bottom() - 1) * dpr,
                         static_cast<float>(barRect.width()) * dpr,
                         static_cast<float>(barRect.height()) * dpr});
        cb->draw(4);
    }
}

void SpectrumWidget::render(QRhiCommandBuffer* cb)
{
    if (!m_rhiInitialized) { return; }
    renderGpuFrame(cb);
}

void SpectrumWidget::releaseResources()
{
    delete m_wfPipeline;      m_wfPipeline = nullptr;
    delete m_wfSrb;           m_wfSrb = nullptr;
    delete m_wfVbo;           m_wfVbo = nullptr;
    delete m_wfUbo;           m_wfUbo = nullptr;
    delete m_wfGpuTex;        m_wfGpuTex = nullptr;
    delete m_wfSampler;       m_wfSampler = nullptr;

    delete m_ovPipeline;      m_ovPipeline = nullptr;
    delete m_ovSrb;           m_ovSrb = nullptr;
    delete m_ovVbo;           m_ovVbo = nullptr;
    delete m_ovGpuTex;        m_ovGpuTex = nullptr;
    delete m_ovSampler;       m_ovSampler = nullptr;
    // 2026-11-27 KG4VCF (screen-thread plan, D7): the overlays are no
    // longer memory-locked, so there is no lock to release here.
    // initOverlayPipeline() reshapes them from their bucketed buffers.
    // 2026-05-26 KG4VCF dual-layer overlay split: tear down the
    // dynamic-overlay resources.  Pipeline + VBO + sampler are
    // shared with the static layer; only SRB + texture are
    // separate.
    delete m_ovDynSrb;        m_ovDynSrb = nullptr;
    delete m_ovDynGpuTex;     m_ovDynGpuTex = nullptr;
    // Display pill plan Task 5: the spectrum background layer. It shares
    // the overlay pipeline, VBO and sampler; rebuilt on the next frame that
    // draws the background.
    // From AetherSDR src/gui/SpectrumWidget.cpp:14670-14671 [@1e0718ad]
    delete m_bgSrb;           m_bgSrb = nullptr;
    delete m_bgGpuTex;        m_bgGpuTex = nullptr;
    m_bgLayerDirty = true;

    delete m_fftLinePipeline;  m_fftLinePipeline = nullptr;
    delete m_fftFillPipeline;  m_fftFillPipeline = nullptr;
    delete m_fftSrb;           m_fftSrb = nullptr;
    delete m_fftLineVbo;       m_fftLineVbo = nullptr;
    delete m_fftFillVbo;       m_fftFillVbo = nullptr;
    delete m_fftPeakVbo;       m_fftPeakVbo = nullptr;

    // 3DSS mesh (3D stacked-trace spectrum plan, Task 7).
    delete m_dssFillPipeline;    m_dssFillPipeline = nullptr;
    delete m_dssLinePipeline;    m_dssLinePipeline = nullptr;
    delete m_dssSrb;             m_dssSrb = nullptr;
    delete m_dssMeshVbo;         m_dssMeshVbo = nullptr;
    delete m_dssMeshLineVbo;     m_dssMeshLineVbo = nullptr;
    delete m_dssUbo;             m_dssUbo = nullptr;
    delete m_dssHeightTex;       m_dssHeightTex = nullptr;
    delete m_dssPaletteTex;      m_dssPaletteTex = nullptr;
    delete m_dssHeightSampler;   m_dssHeightSampler = nullptr;
    delete m_dssPaletteSampler;  m_dssPaletteSampler = nullptr;
    setDssMeshReady(false);
    m_dssMeshUploaded = false;
    m_dssMeshCols = 0;
    m_dssLutToken = ~0ull;
    m_dssUploadedRowGeneration = ~0ull;
    m_dssLastUploadedHead = -1;

    // 3DSS CPU-fallback quad (Task 10).
    delete m_dssFallbackTex;  m_dssFallbackTex = nullptr;
    delete m_dssFallbackSrb;  m_dssFallbackSrb = nullptr;
    m_dssFallbackTexW = 0;
    m_dssFallbackTexH = 0;
    m_dssFallbackUploadedGen = ~0ull;

    // Screen-thread plan (D6): the level bar layer, and the flags draw their
    // bars again until a pass runs.
    m_levelBarDraws.clear();
    m_gpuLevelBars.clear();

    m_rhiInitialized = false;
    refreshLevelBarSurfaces();
}

#endif // NEREUS_GPU_SPECTRUM

// ── Detach-safe RHI lifecycle (float / dock a pan) ───────────────────────
// See SpectrumWidget.h for the bench report these three close.

// From AetherSDR src/gui/SpectrumWidget.cpp:2227-2247 [@1e0718ad]
//   adapter: NereusSDR gates on NEREUS_GPU_SPECTRUM where upstream gates on
//   AETHER_GPU_SPECTRUM. Upstream's comment records that gating this to
//   Q_OS_MAC let the identical crash through on Windows, so it stays
//   cross-platform here too.
void SpectrumWidget::prepareForTopLevelChange()
{
#ifdef NEREUS_GPU_SPECTRUM
    // QEvent::WindowAboutToChangeInternal is how QRhiWidgetPrivate
    // deregisters its cleanup callback from the outgoing QRhi, and it does
    // so identically on Metal, D3D and Vulkan.
    QEvent event(QEvent::WindowAboutToChangeInternal);
    QCoreApplication::sendEvent(this, &event);
#endif
}

// From AetherSDR src/gui/SpectrumWidget.cpp:2397-2420 [@0dea0dd7].
// Adapter: use Nereus's GPU build flag; shutdown is also invoked by the stack
// before the top-level backing store is destroyed. Only destroy native CHILD
// windows here: a standalone SpectrumWidget owns the QRhi its base destructor
// still needs, so destroying its top-level window here would free that QRhi.
void SpectrumWidget::prepareForShutdown()
{
    if (m_shutdownPrepared) { return; }
    m_shutdownPrepared = true;

    prepareForTopLevelChange();
    setUpdatesEnabled(false);
    hide();

#ifdef NEREUS_GPU_SPECTRUM
    releaseResources();
#ifdef Q_OS_MAC
    // Drop the native child window while its parent backing store is still
    // alive, so any remaining platform resources are gone before QWidgetWindow
    // destruction runs on app exit.
    if (!isWindow()) { destroy(true, true); }
#endif
#endif
}

// From AetherSDR src/gui/SpectrumWidget.cpp:7092-7110 [@1e0718ad]
//   adapter: upstream also commits/clears a frequency preview here (its
//   shutdown path shares this entry point); NereusSDR has no preview state
//   to settle, so only the GPU teardown ports.
void SpectrumWidget::resetGpuResources()
{
#ifdef NEREUS_GPU_SPECTRUM
    // On macOS/Windows the GPU surface does not survive reparenting, so the
    // pipelines have to go and be rebuilt by initialize() against the new
    // window. On Linux (OpenGL) a repaint is enough.
#ifndef Q_OS_LINUX
    releaseResources();
#endif
#endif
    update();
}

// From AetherSDR src/gui/SpectrumWidget.cpp:1843-1857 [@1e0718ad]
//   adapter: upstream gates on an env-var escape hatch
//   (nativeWindowPreferred(), AETHER_PAN_NO_NATIVE_WINDOW); NereusSDR has no
//   such override today, so the policy applies unconditionally on macOS.
void SpectrumWidget::applyNativeWindowIsolationPolicy()
{
#if defined(NEREUS_GPU_SPECTRUM) && defined(Q_OS_MAC)
    // Order matters: block ancestor promotion *before* requesting the native
    // window, so realizing the leaf's NSView cannot drag its QWidget tree
    // native (redundant window-sized Core Animation backing stores).
    setAttribute(Qt::WA_DontCreateNativeAncestors);
    setAttribute(Qt::WA_NativeWindow);
#endif
}

void SpectrumWidget::applyIntelDetachedPresentFormat()
{
#if defined(Q_OS_MACOS) && defined(Q_PROCESSOR_X86_64)
    // The swap interval stays at the display default. An unsynced present
    // landed between panel refreshes, so the same row sat for two refreshes
    // and the next one jumped.
    Q_UNUSED(this);
#endif
}

// ============================================================================
// VFO Flag Widget Hosting (AetherSDR pattern)
// ============================================================================

void SpectrumWidget::setVfoFrequency(double hz)
{
    m_vfoHz = hz;

    if (!m_ctunEnabled && m_zoomPreset != ZoomPreset::Band) {
        // Traditional mode: auto-scroll pan center to keep VFO visible
        // From Thetis console.cs:31371-31385
        // Upstream inline attribution preserved verbatim (console.cs:31381):
        //   //-W2PA If we tune beyond the display limits, re-center or scroll display, and keep going.  Original code above just stops tuning at edges.
        double leftEdge = m_centerHz - m_bandwidthHz / 2.0;
        double rightEdge = m_centerHz + m_bandwidthHz / 2.0;
        double margin = m_bandwidthHz * 0.10;

        bool needsScroll = false;
        if (hz < leftEdge + margin) {
            applyViewWindow(hz + m_bandwidthHz / 2.0 - margin, m_bandwidthHz);
            needsScroll = true;
        } else if (hz > rightEdge - margin) {
            applyViewWindow(hz - m_bandwidthHz / 2.0 + margin, m_bandwidthHz);
            needsScroll = true;
        }

        if (needsScroll) {
            emit centerChanged(m_centerHz);
        }
    }

    // Update off-screen indicator state (both modes)
    double leftEdge = m_centerHz - m_bandwidthHz / 2.0;
    double rightEdge = m_centerHz + m_bandwidthHz / 2.0;
    if (hz < leftEdge) {
        m_vfoOffScreen = VfoOffScreen::Left;
    } else if (hz > rightEdge) {
        m_vfoOffScreen = VfoOffScreen::Right;
    } else {
        m_vfoOffScreen = VfoOffScreen::None;
    }

    updateVfoPositions();
#ifdef NEREUS_GPU_SPECTRUM
    markOverlayDirty();
#else
    update();
#endif
}

void SpectrumWidget::recenterOnVfo()
{
    applyViewWindow(m_vfoHz, m_bandwidthHz);
    m_vfoOffScreen = VfoOffScreen::None;
    emit centerChanged(m_centerHz);
    updateVfoPositions();
#ifdef NEREUS_GPU_SPECTRUM
    markOverlayDirty();
#else
    update();
#endif
}

void SpectrumWidget::endPanDrag()
{
    if (!m_draggingPan && !m_draggingBandwidth) { return; }
    m_draggingPan = false;
    m_draggingBandwidth = false;
    setCursor(Qt::CrossCursor);
}

void SpectrumWidget::applyRemoteCtunState(bool available, bool pinned, const QString& heldReason)
{
    const bool enabled = available && pinned;
    const QString reason = available ? heldReason : QString();
    const bool changed = m_ctunAvailable != available || m_ctunEnabled != enabled
        || m_ctunHeldReason != reason;
    m_ctunAvailable = available;
    m_ctunEnabled = enabled;
    m_ctunHeldReason = reason;
    if (m_overlayMenu) {
        m_overlayMenu->setCtunAvailable(available, m_ctunHeldReason);
        m_overlayMenu->setCtunState(m_ctunEnabled);
    }
    update();
    if (changed) {
        emit remoteCtunStateChanged();
    }
}

void SpectrumWidget::setCtunEnabled(bool enabled)
{
    if (!m_ctunAvailable || !m_ctunHeldReason.isEmpty()) { return; }
    m_ctunPreference = enabled;
    if (m_ctunEnabled == enabled) {
        return;
    }
    m_ctunEnabled = enabled;

    if (!enabled) {
        // Switching to traditional mode: recenter on VFO
        recenterOnVfo();
    }
    // Recompute off-screen state
    setVfoFrequency(m_vfoHz);

    emit ctunEnabledChanged(enabled);
    scheduleSettingsSave();
}

VfoWidget* SpectrumWidget::addVfoWidget(int sliceIndex)
{
    if (m_vfoWidgets.contains(sliceIndex)) {
        return m_vfoWidgets[sliceIndex];
    }

    auto* w = new VfoWidget(this);
    w->setSliceIndex(sliceIndex);
    m_vfoWidgets[sliceIndex] = w;
    // Whether the flag's slice is the selected one decides its marker's
    // colours (sliceMarkerGeometry). The GPU path caches the markers in the
    // static overlay, so a flip has to invalidate that cache; a bare update()
    // would redraw the old colours from it.
    connect(w, &VfoWidget::activeSliceChanged, this, [this](bool) {
        markOverlayDirty();
    });
    // A flag raises its floating buttons outside a placement pass too (a
    // re-show, the station presentation gate, the access line), which puts
    // them over an open overlay flyout. Say so, as a pass does at its end.
    // Inside a pass the pass's own flagsRaised() covers it.
    connect(w, &VfoWidget::floatingButtonsRaised, this, [this]() {
        if (!m_placingFlags) {
            emit flagsRaised();
        }
    });
    // Flag fold (workspace visual review Task 26): a folded or opened flag
    // is placed again at its new width, and its marker redrawn.
    connect(w, &VfoWidget::collapsedChanged, this, [this](bool) {
        updateVfoPositions();
        markOverlayDirty();
    });
    // Drag to tune (2026-10-18): a drag on the flag reports the cursor's
    // global x; this pan converts it with its own Hz per pixel and tunes the
    // flag's slice through the flag, keeping the grab offset, under the same
    // transmit, lock and listen gates as a drag on the spectrum.
    QPointer<VfoWidget> flagRef(w);
    connect(w, &VfoWidget::flagDragStarted, this, [this, flagRef](int pressGlobalX) {
        if (!flagRef) {
            return;
        }
        const int pressX = mapFromGlobal(QPoint(pressGlobalX, 0)).x();
        beginReceiverDrag(flagRef->sliceIndex(), true, flagRef->frequency(), pressX);
        m_flagDragActive = true;
    });
    connect(w, &VfoWidget::flagDragMoved, this, [this, flagRef](int globalX) {
        if (!flagRef || !m_flagDragActive
            || m_receiverDrag.sliceIndex != flagRef->sliceIndex()) {
            return;
        }
        moveReceiverDrag(mapFromGlobal(QPoint(globalX, 0)).x(), spectrumLayout().spectrum);
    });
    // The flag shows the drag cursor itself while it holds the grab; the
    // spectrum's cursor is left for its next hover to set.
    connect(w, &VfoWidget::flagDragFinished, this, [this]() {
        m_flagDragActive = false;
    });
    // The marker's triangle hangs off the flag's bottom edge
    // (drawSliceMarker), and the markers are in the static overlay: a flag
    // that changes size (a tab opened or closed), moves, shows or hides
    // marks it (eventFilter).
    w->installEventFilter(this);
    // Screen-thread plan (D6): while this pan's GPU pass draws the flag's
    // S-meter bar, a level step asks for a GPU frame only. The bar's own
    // show, hide and moves pick where it is drawn (eventFilter).
    if (VfoLevelBar* bar = w->levelBar()) {
        connect(bar, &VfoLevelBar::pictureChanged, this, [this]() { update(); });
        bar->installEventFilter(this);
    }
    w->show();
    w->raise();
    emit flagsRaised();
    // The new slice's marker, whatever else is or is not marking.
    markOverlayDirty();
    refreshLevelBarSurfaces();
    return w;
}

void SpectrumWidget::removeVfoWidget(int sliceIndex)
{
    m_edgeMarkedSlices.remove(sliceIndex);
    if (auto* w = m_vfoWidgets.take(sliceIndex)) {
        // The flag's close / lock / record / play buttons are parented to THIS
        // widget, not to the flag, so deleting the flag alone orphans them and
        // they stay painted on the pan. Bench-caught 2026-07-26: creating and
        // removing slices left a stack of dead button columns behind. Cleared
        // here rather than in ~VfoWidget because doing it while both objects
        // are alive keeps the destruction order ours (issue #113).
        w->destroyFloatingButtons();
        delete w;
        refreshReceiverFlagRegion();
        markOverlayDirty();  // its off-screen arrow, if it had one
    }
}

// Screen-thread plan (D6), NereusSDR-native.
void SpectrumWidget::refreshLevelBarSurfaces()
{
#ifdef NEREUS_GPU_SPECTRUM
    const bool gpu = m_rhiInitialized && m_ovPipeline != nullptr && m_levelBarsOnGpu;
    bool changed = false;
    // The children, not m_vfoWidgets: a flag being destroyed no longer casts.
    for (QObject* child : children()) {
        auto* flag = qobject_cast<VfoWidget*>(child);
        if (flag == nullptr) {
            continue;
        }
        const bool onGpu = gpu && flag->levelBar() != nullptr && levelBarClearOfOtherWidgets(flag);
        if (onGpu != flag->levelBarDrawnElsewhere()) {
            flag->setLevelBarDrawnElsewhere(onGpu);
            changed = true;
        }
    }
    if (changed) {
        update();
    }
#endif
}

bool SpectrumWidget::levelBarClearOfOtherWidgets(const VfoWidget* flag) const
{
    const VfoLevelBar* bar = flag->levelBar();
    if (bar == nullptr) {
        return false;
    }
    const QRect inFlag = bar->geometry();
    const QRect barRect(bar->mapTo(this, QPoint(0, 0)), bar->size());
    // A bar the pan does not hold whole stays with its flag.
    if (!rect().contains(barRect)) {
        return false;
    }
    const auto paintsUnder = [](const QObject* o, const QRect& area) {
        const auto* w = qobject_cast<const QWidget*>(o);
        return w != nullptr && !w->isWindow() && !w->isHidden() && w->geometry().intersects(area);
    };
    // The flag's own children below the bar (the layout keeps them apart).
    for (const QObject* o : flag->children()) {
        if (o == bar) {
            break;
        }
        if (paintsUnder(o, inFlag)) {
            return false;
        }
    }
    // Everything else on this pan, other flags included, below the flag or
    // above it.
    for (const QObject* o : children()) {
        if (o == flag) {
            continue;
        }
#ifdef NEREUS_GPU_SPECTRUM
        // The Roundtable tags cover the pan but keep clear of every flag
        // (drawRoundtableTags, m_receiverFlagRegion).
        if (o == m_roundtableTagLayer) {
            continue;
        }
#endif
        if (paintsUnder(o, barRect)) {
            return false;
        }
    }
    return true;
}

void SpectrumWidget::setLevelBarsOnGpuForTest(bool on)
{
    m_levelBarsOnGpu = on;
    refreshLevelBarSurfaces();
    update();
}

VfoWidget* SpectrumWidget::vfoWidget(int sliceIndex) const
{
    return m_vfoWidgets.value(sliceIndex, nullptr);
}

void SpectrumWidget::setEdgeMarkedSlice(int sliceIndex, bool edgeMarked)
{
    const bool changed = edgeMarked ? !m_edgeMarkedSlices.contains(sliceIndex)
                                    : m_edgeMarkedSlices.contains(sliceIndex);
    if (!changed) { return; }
    if (edgeMarked) {
        m_edgeMarkedSlices.insert(sliceIndex);
    } else {
        m_edgeMarkedSlices.remove(sliceIndex);
    }
    refreshSliceFlags();
}

void SpectrumWidget::refreshSliceFlags()
{
    updateVfoPositions();
#ifdef NEREUS_GPU_SPECTRUM
    markOverlayDirty();
#else
    update();
#endif
}

// See the header for the bench defect this closes (Sub-Epic J,
// 2026-07-28). Immediate effect here is only half the fix -- see
// raiseFrontVfoWidget(), which updateVfoPositions() also calls every frame
// so the pin survives past the next position pass.
void SpectrumWidget::setFrontSliceIndex(int sliceIndex)
{
    if (m_frontSliceIndex != sliceIndex) {
        markOverlayDirty();  // the off-screen arrow takes the front slice's color
    }
    m_frontSliceIndex = sliceIndex;
    raiseFrontVfoWidget();
    if (!m_vfoWidgets.isEmpty()) {
        emit flagsRaised();
    }
}

void SpectrumWidget::raiseFrontVfoWidget()
{
    VfoWidget* w = m_vfoWidgets.value(m_frontSliceIndex, nullptr);
    if (!w) {
        // No pin, or the pinned slice has no flag on THIS pan (a different
        // pan hosts it, or this pan's flag has not been built yet) -- leave
        // this pan's own order alone.
        return;
    }
    w->raiseAboveSiblings();
}

void SpectrumWidget::updateVfoPositions()
{
    if (width() <= 0 || height() <= 0) {
        return;
    }

    // Recompute off-screen state (pan drag changes center without calling setVfoFrequency)
    double leftEdge = m_centerHz - m_bandwidthHz / 2.0;
    double rightEdge = m_centerHz + m_bandwidthHz / 2.0;
    if (m_vfoHz < leftEdge) {
        m_vfoOffScreen = VfoOffScreen::Left;
    } else if (m_vfoHz > rightEdge) {
        m_vfoOffScreen = VfoOffScreen::Right;
    } else {
        m_vfoOffScreen = VfoOffScreen::None;
    }

    const QRect specRect = spectrumLayout().spectrum;

    const QScopedValueRollback<bool> placing(m_placingFlags, true);

    // Each flag is placed from ITS OWN slice frequency, not from the pan's
    // m_vfoHz.
    //
    // m_vfoHz is a single per-pan value that tracks whichever slice most
    // recently called setVfoFrequency, so deriving one vfoX from it and moving
    // every flag there stacked all the co-hosted flags on one x and made them
    // move together. The models were never wrong -- tst_radio_model_slice_
    // lifecycle pins that two slices sharing a DDC window hold independent
    // frequencies and independent shift offsets -- this was placement alone.
    // Bench-reported 2026-07-28: "If I add B flag to panadapter 1, A and B are
    // still overlaid and stuck on top of each other."
    //
    // A single-slice pan is unchanged: its one flag carries the same frequency
    // the pan does, so the x it lands on is identical to the pre-fix one.
    for (auto it = m_vfoWidgets.begin(); it != m_vfoWidgets.end(); ++it) {
        VfoWidget* vfo = it.value();
        if (vfo->width() <= 0) {
            vfo->adjustSize();
        }
        // Hide VFO flag when off-screen (SmartSDR pattern).
        //
        // Per flag, for the same reason as the placement above: the pan-level
        // m_vfoOffScreen answers "is the PAN's VFO outside the window", which
        // hid a perfectly on-window flag whenever some other slice on the same
        // pan was tuned away. m_vfoOffScreen still drives the pan's own
        // off-screen chevron (drawOffScreenIndicator) and is left alone.
        const double flagHz = vfo->frequency();
        if (!vfo->stationPresentationAllowed() || flagHz < leftEdge || flagHz > rightEdge) {
            vfo->hide();
        } else {
            // isHidden(), not isVisible(): a flag on a pan that has not been
            // shown yet reads !isVisible() forever, which turned this into an
            // unconditional show() on every pass.
            if (vfo->isHidden()) {
                vfo->show();
            }
            vfo->updatePosition(hzToX(flagHz, specRect), 0);
            vfo->raise();
        }
    }

    // The loop above just raised every visible flag once, in m_vfoWidgets'
    // ascending slice-index order -- so without this, whichever slice has
    // the HIGHEST index would land on top after every single frame,
    // regardless of which one is active. Bench-reported 2026-07-28
    // (Sub-Epic J): "slice A selected, slice B's flag covered A's, clipping
    // A's frequency readout." Re-asserting the pin here, after the loop, is
    // what makes it survive this pass instead of only the one it was set on.
    raiseFrontVfoWidget();

    // The raises above put the flags over every sibling, an open overlay
    // flyout (the Display pill, BAND, ANT, VAX, ATT) included: the flag then
    // covered the flyout and took its clicks (bench-reported 2026-10-11).
    // The strip puts its open flyout back on top on this. Among the flags
    // the order just set is untouched, and with no flyout open nothing
    // moves.
    if (!m_vfoWidgets.isEmpty()) {
        emit flagsRaised();
    }
    refreshReceiverFlagRegion();
    // A tune, zoom or pan moves the dial: the details move with your line now.
    announceRoundtableStripLine();
}

void SpectrumWidget::refreshReceiverFlagRegion()
{
    QRegion region;
    for (VfoWidget* vfo : std::as_const(m_vfoWidgets)) {
        region += vfo->occupiedRegion();
    }
    if (region != m_receiverFlagRegion) {
        m_receiverFlagRegion = region;
        emit receiverFlagRegionChanged();
        emit roundtableInspectorSpotChanged();
        // Roundtable keepouts belong to the tag child. The flag event
        // filter separately invalidates static marker geometry as needed.
        if (m_roundtableTagDisplay != RoundtableTagDisplay::Hidden
            && (!m_roundtableTags.isEmpty() || m_roundtableCard.kind != RoundtableCardModel::Kind::Quiet)) {
            refreshRoundtableTagLayer();
        }
    }
}

// ---- Phase 3Q-8: disconnect overlay ----------------------------------------

void SpectrumWidget::setConnectionState(ConnectionState s)
{
    if (m_connState == s) {
        return;
    }
    const bool wasConnected = (m_connState == ConnectionState::Connected);
    const bool isConnected = (s == ConnectionState::Connected);
    m_connState = s;
    invalidateImdMeasurement();

    if (wasConnected && !isConnected) {
        // Connected → not-Connected: fade dim factor 1.0 → 0.4 over 800 ms.
        if (!m_fadeAnim) {
            m_fadeAnim = new QPropertyAnimation(this, "disconnectFade");
            m_fadeAnim->setDuration(800);
        }
        m_fadeAnim->stop();
        m_fadeAnim->setStartValue(1.0f);
        m_fadeAnim->setEndValue(0.4f);
        m_fadeAnim->start();
    } else if (!wasConnected && isConnected) {
        // not-Connected → Connected: snap back to full opacity.
        if (m_fadeAnim) {
            m_fadeAnim->stop();
        }
        m_disconnectFade = 1.0f;
    }

    // Show/hide the child overlay label and keep it sized + on top.
    if (m_disconnectLabel) {
        m_disconnectLabel->setGeometry(0, 0, width(), height());
        m_disconnectLabel->setVisible(!isConnected);
        if (!isConnected) {
            m_disconnectLabel->raise();
        }
    }
    update();
}

} // namespace NereusSDR
