// SPDX-License-Identifier: GPL-3.0-or-later
// Modification history (NereusSDR):
//   2026-11-05 - J.J. Boyd (KG4VCF), hot keys plan Task 2.
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-06 - J.J. Boyd (KG4VCF), exported: tests take its signal addresses across
//                the Windows DLL. AI-assisted via Anthropic Claude Code.
//   2026-11-06 - J.J. Boyd (KG4VCF), hot keys plan Task 12: what the hold ledger says,
//                for the state feed and the RC-28's stay-on. AI-assisted via Anthropic Claude Code.
//   2026-12-26 - J.J. Boyd (KG4VCF), a transmit press that waited while the window
//                was held up counts only while it is held. AI-assisted via Anthropic Claude Code.
// no-port-check: NereusSDR-original.
// The only code that runs a hot key action. Keyboard, MIDI, knobs and deck
// plugins all call it. It finds the slice, applies refusals, limits bursts and
// keeps the hold ledger, then calls HotKeyTargets. Main thread only.
#pragma once

#include "core/hotkeys/HotKeyAction.h"
#include "core/hotkeys/TuneCoalescer.h"
#include "gui/NereusGuiExport.h"
#include "gui/hotkeys/HotKeyTargets.h"

#include <QList>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>

namespace NereusSDR {

class HotKeyBindings;
class SliceModel;

class NEREUS_GUI_EXPORT HotKeyDispatcher : public QObject {
    Q_OBJECT

public:
    HotKeyDispatcher(HotKeyBindings* bindings, HotKeyTargets* targets, QObject* parent = nullptr);

    // A Turn action takes one step per press, ten for tune.up10 and tune.down10.
    void press(const QString& id, const HotKeySource& source, QChar pin = {});
    void release(const QString& id, const HotKeySource& source);
    void turn(const QString& idUp, const QString& idDown, int steps, const HotKeySource& source, QChar pin = {});
    void releaseAll(const HotKeySource& source);    // failsafes, one source
    void releaseAllHolds();                         // the off switch

    // A hold drops when its release can't arrive, and across sleep it can't. While
    // anything is held, a timer compares the wall clock with a clock that stops
    // while the machine sleeps. Wall time gained on it was time asleep.
    //
    // A stall moves both clocks together, so a 2 s hitch on this thread reads as a
    // gap near zero, however long it is. So the threshold only has to clear a hitch
    // landing between the two clock reads, which is why it is above 2 s, and it
    // matches the 3 s the radio links allow for silence. A shorter sleep goes unseen.
    static constexpr qint64 kSleepGapMs = 3000;
    // Costs nothing at rest: it runs only while something is held. A hold still
    // down on wake drops within one tick of waking.
    static constexpr int kSleepTickMs = 1000;

    bool enabled() const;                           // the off switch

    // Old presses (JJ, 2026-12-26). `mayBeOld` says the program was held up for
    // longer than kOldPressLimit and has not caught up yet, so a press handled now
    // may be one made then (HeldLoopWatch). Until it has:
    //   - a hold (hold to talk, the CW keys) keys only if it is still held kOldHoldMs
    //     later, when its release would have come;
    //   - a toggle or a message runs only if it turns something off;
    //   - MOX, TUNE, two-tone, a hold and a voice message still end a running
    //     PA gain calibration, and key nothing;
    //   - a release and everything that does not transmit are as ever.
    // With none set, no press is old.
    void setOldPressCheck(std::function<bool()> mayBeOld) { m_mayBeOld = std::move(mayBeOld); }
    bool pressMayBeOld() const { return m_mayBeOld && m_mayBeOld(); }
    static constexpr int kOldHoldMs = 50;

    // For a button that decides for itself whether to press (a front panel, the
    // RC-28 with its key set to stay on): its press ends a running PA gain
    // calibration. True when it did, and the press is used up.
    bool endCalibration() { return m_targets->endCalibration(); }
    // For a button in the window that keys the radio, as `id` does where that
    // is a hot key action. True when its press may be an old one: it ended a PA
    // gain calibration, or it does nothing. False when the button is to have
    // it: the press is new, or `turnsOff` (or the action says) it turns off.
    bool takesOldPress(const QString& id, bool turnsOff = false);
    // Such a button that only goes on with something: the calibration's own Go,
    // the answer to a question. It ends no calibration.
    static constexpr char kGoesOn[] = "goes.on";

    // A hold is keying the radio: the light for tx.hold.
    bool transmitHoldOn() const { return !m_holdSources.isEmpty() && m_holdKeyed; }
    // This source's press is in the ledger, whether or not it keyed.
    bool holdsTransmit(const HotKeySource& source) const { return m_holdSources.contains(source); }

    using ClockMs = std::function<qint64()>;
    void setSleepClocksForTest(ClockMs wallClock, ClockMs awakeClock);
    bool sleepWatchRunning() const { return m_sleepTimer.isActive(); }

public slots:
    void onTransmitWentOff();                       // clears the ledger's claim
    void flushTune();                               // the timer's slot; public for tests
    void checkForSleep();                           // the timer's slot; public for tests
    void onOldHoldTimer();                          // the timer's slot; public for tests
    void dropOldHolds();                            // Stop All TX: they key nothing now

signals:
    // After the holds dropped. Whoever pairs presses with releases forgets its keys.
    void holdsDroppedBySleep();
    void transmitHoldChanged(bool on);
    // The key went off by some route of its own. A hold still in the ledger no longer keys.
    void transmitKeyWentOff();

private:
    // Steps waiting on one slice. Tune and levels limit separately, so a volume
    // knob can't hold back a tuning knob.
    struct TurnQueue {
        QPointer<SliceModel> slice;
        bool isTune{false};
        TuneCoalescer coalescer;
        double inFlightHz{0.0};
        qint64 inFlightAtMs{0};
        bool hasInFlight{false};
    };

    struct CwKeyHold {
        QString id;
        HotKeySource source;
    };
    struct OldHold {
        const HotKeyAction* action;
        HotKeySource source;
    };

    bool admit(const HotKeyAction& action, QChar pin, SliceModel*& slice);
    void execute(const HotKeyAction& action, SliceModel* slice);
    void addTurnSteps(const HotKeyAction& action, SliceModel* slice, int steps);
    void sendTurnSteps(TurnQueue& queue, int steps);
    void sendTune(TurnQueue& queue, int steps);
    void dropTune(const SliceModel* slice);
    void dropAllTurns();
    bool tuneStillAllowed(const SliceModel* slice) const;
    void armFlushTimer();

    // True when the press was an old one, and dealt with here.
    bool handleOldPress(const HotKeyAction& action, const HotKeySource& source);
    void startHold(const HotKeyAction& action, const HotKeySource& source);
    void endTransmitHold(const HotKeySource& source);
    void endCwKey(const QString& id, const HotKeySource& source);
    void updateSleepWatch();
    void noteSleepClocks();
    void noteTransmitHold();

    HotKeyBindings* m_bindings;
    HotKeyTargets* m_targets;
    QTimer m_flushTimer;
    QList<TurnQueue> m_turnQueues;

    // The hold ledger. m_holdKeyed: a hold keyed the radio and the key has not
    // gone off since, so the last release may unkey. Holding without that claim
    // (a latched MOX, say) leaves the key alone.
    QList<HotKeySource> m_holdSources;
    bool m_holdKeyed{false};
    bool m_transmitHoldOn{false};   // the last transmitHoldChanged
    QList<CwKeyHold> m_cwKeysDown;

    // Holds that keyed nothing yet, because their press may be over already.
    std::function<bool()> m_mayBeOld;
    QList<OldHold> m_oldHolds;
    QTimer m_oldHoldTimer;

    QTimer m_sleepTimer;
    ClockMs m_wallClock;
    ClockMs m_awakeClock;
    qint64 m_lastWallMs{0};
    qint64 m_lastAwakeMs{0};
};

} // namespace NereusSDR
