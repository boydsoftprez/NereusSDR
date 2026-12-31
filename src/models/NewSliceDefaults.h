#pragma once
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brian Sutton (W4KZO)
// no-port-check: NereusSDR-original.
// =================================================================
// src/models/NewSliceDefaults.h  (NereusSDR)
// =================================================================
//
// The settings a slice someone asked for opens with (+RX, Ctrl+R, Add
// slice on the pan). They live on the Core (NewSlice/ in AppSettings).
// A row left at its usual choice keeps today's behaviour: the new slice
// is a copy of the slice the operator is on, and lock, mute, RIT and XIT
// start off.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-11-24 - The operator's defaults for a slice they open.
//                NereusSDR-original. Brian Sutton (W4KZO), AI-assisted via
//                xAI Grok.
//   2026-11-26 - AGC-T sets the receive panel's AGC-T (the AGC threshold),
//                ranges from ControlRanges, a band with no free receiver
//                is not used, and Follow is -1 for every row. J.J. Boyd
//                (KG4VCF), AI tooling Claude Code / Opus 5.5.
//   2026-12-31 - The slice made at startup takes these settings too
//                (applyToStartingSlice). Brian Sutton (W4KZO), AI-assisted
//                via Anthropic Claude Code.
// =================================================================

#include "core/ControlRanges.h"
#include "core/WdspTypes.h"

namespace NereusSDR {

class SliceModel;

// Choices for opening a new receiver. Stored under NewSlice/ on the Core.
class NewSliceDefaults {
public:
    // A row follows the slice the operator is on. Lock, mute, RIT and XIT
    // do not: their usual choice is Off.
    static constexpr int kFollowSlice = -1;

    // AGC-T's "follow the slice" value. AGC-T is the receive panel's AGC-T,
    // the AGC threshold (SliceModel::agcThreshold). -1 sits inside its
    // ControlRanges::kAgcThresholdMinDb..kAgcThresholdMaxDb range, so it
    // cannot mean "follow".
    static constexpr int kAgcTFollow = -999;

    // AUTO AGC ± Offset's "follow the slice" value. The real range is
    // ControlRanges::kAutoAgcOffsetMinDb..kAutoAgcOffsetMaxDb, so -1 cannot
    // mean "follow".
    static constexpr int kAutoAgcOffsetFollow = -999;

    // The volume and AGC-T rows' "a value I choose" item. Never stored.
    static constexpr int kSpecify = -2;

    enum class FilterPolicy : int {
        FollowSlice = kFollowSlice,
        ModeDefault = 1,
    };

    // Off and On are the stored switch. FollowSlice is kFollowSlice.
    enum class SwitchPolicy : int {
        Off = 0,
        On = 1,
        FollowSlice = kFollowSlice,
    };

    static int modeChoice();
    static void setModeChoice(int mode);

    // kFollowSlice stays on the tuned frequency. Any other value is a
    // band-grid band, and the new slice opens on that band's usual
    // frequency. Its usual mode is used only when Mode is still
    // "same as the slice I am on".
    static int bandChoice();
    static void setBandChoice(int band);

    // The band's usual frequency in Hz when Band names a band, else 0.
    static double bandOpeningHz();

    // The quick controls for a noise-reduction choice, or nullptr for Off,
    // "same as the slice", and a reducer with no quick controls (BNR).
    static const ControlRanges::NrSlotControls* nrControlsForChoice(int nrSlot);

    // One knob, in the SliceModel property's own units. Absent means the
    // copied slice's value stays.
    static bool nrSetting(const char* slotKey, const char* property, double* value);
    static void followNrSetting(const char* slotKey, const char* property);
    static void setNrSetting(const char* slotKey, const char* property, double value);

    static FilterPolicy filterPolicy();
    static void setFilterPolicy(FilterPolicy policy);

    static int agcModeChoice();
    static void setAgcModeChoice(int mode);

    static SwitchPolicy autoAgcChoice();
    static void setAutoAgcChoice(SwitchPolicy policy);

    static int agcTChoice();
    static void setAgcTChoice(int db);

    // AUTO AGC ± Offset, the dB shift from the noise floor. kAutoAgcOffsetFollow
    // follows the slice you are on.
    static int autoAgcOffsetChoice();
    static void setAutoAgcOffsetChoice(int db);

    static int nrChoice();
    static void setNrChoice(int slot);

    static SwitchPolicy anfChoice();
    static void setAnfChoice(SwitchPolicy policy);

    static int nbChoice();
    static void setNbChoice(int mode);

    static SwitchPolicy snbChoice();
    static void setSnbChoice(SwitchPolicy policy);

    static SwitchPolicy squelchChoice();
    static void setSquelchChoice(SwitchPolicy policy);

    static int stepChoice();
    static void setStepChoice(int hz);

    static int afGainChoice();
    static void setAfGainChoice(int gain);

    static SwitchPolicy lockChoice();
    static void setLockChoice(SwitchPolicy policy);

    static SwitchPolicy muteChoice();
    static void setMuteChoice(SwitchPolicy policy);

    static SwitchPolicy ritChoice();
    static void setRitChoice(SwitchPolicy policy);

    static SwitchPolicy xitChoice();
    static void setXitChoice(SwitchPolicy policy);

    // Puts every row back on its usual choice.
    static void reset();

    // Applies the rows that are not on their usual choice. `seed` is the
    // slice the new one was copied from, or null when there was none.
    // Frequency and sample rate are left as the caller set them, unless
    // Band names a band and `useBand` is true. The caller passes false when
    // no receiver can be given to that band, so the slice stays where it
    // was copied to.
    static void apply(SliceModel& slice, const SliceModel* seed, bool useBand = true);

    // The slice made at startup. With `restored` true its saved state is
    // already on it: it keeps its frequency, mode and filter, and the
    // receiver rows that name a value replace the saved one. Lock and mute
    // apply only when On, and RIT and XIT not at all: the Setup page stores
    // Off for a row nobody touched, so Off must not undo a saved lock, mute
    // or offset. With `restored` false nothing was saved, and it opens as a
    // new slice with none to copy.
    static void applyToStartingSlice(SliceModel& slice, bool restored);

private:
    // AGC, noise, squelch, step and volume: the rows with no tuning in them.
    static void applyReceiverRows(SliceModel& slice);
};

} // namespace NereusSDR
