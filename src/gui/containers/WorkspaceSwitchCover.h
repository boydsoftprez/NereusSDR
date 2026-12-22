#pragma once

// =================================================================
// src/gui/containers/WorkspaceSwitchCover.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. Hides the intermediate frames of a
// workspace profile switch.
//
// A switch rebuilds the workspace synchronously, but the queued moves and
// resizes, the native child windows' repaints and the meters' GPU set-up
// and first frames land over the next event-loop turns, each one painted
// as it arrives. That shows as jitter before the new layout settles.
//
// begin() lays a snapshot of each visible workspace window (the main
// window and floating containers) over it in a frameless, input-
// transparent tool window. The real windows keep laying out and painting
// underneath. Once the switch has returned and the GUI has been quiet
// (no meter set-up or first frame, no late event-loop tick) for a short
// while, or a cap is reached, the snapshots fade out together, so the old
// layout cross-fades into the settled new one.
//
// NEREUS_NO_SWITCH_COVER=1 turns it off, for comparison.
// Logged under nereus.container.timing.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-10 - New: snapshot cover and cross-fade for workspace profile
//                 switches. Brian Sutton (W4KZO), AI-assisted via
//                 Claude Code / Opus 5.5.
// =================================================================

namespace NereusSDR::WorkspaceSwitchCover {

// Covers the visible workspace windows with snapshots of themselves. A
// second begin() while a cover is up keeps the existing snapshots (they
// show the last settled layout) and restarts the hold.
void begin();

// The switch has returned to its caller; the reveal timing starts here.
// Safe to call without a begin().
void switchFinished();

// A meter (or other GPU view) set itself up or drew its first frame. Each
// one restarts the quiet period. Cheap when no cover is up.
void noteGpuActivity();

// True while snapshots are on screen.
bool active();

} // namespace NereusSDR::WorkspaceSwitchCover
