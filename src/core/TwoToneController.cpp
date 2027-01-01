// =================================================================
// src/core/TwoToneController.cpp  (NereusSDR)
// =================================================================
//
// NereusSDR-original file.  Activation flow ports
// chkTestIMD_CheckedChanged (setup.cs:11040-11191 [v2.10.3.13]).
// See TwoToneController.h header for the full attribution block.
// =================================================================
//
// Modification history (NereusSDR):
//   2026-12-22: Transverters (VHF0-VHF13): power follows the slice's band. J.J.
//               Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-10-04: CAT accepted-intent tags and guarded cycle lifetimes,
//                NereusSDR-original, by J.J. Boyd (KG4VCF), AI-assisted
//                via OpenAI Codex.
//   2026-04-29 — Phase 3M-1c chunk I.1-I.5 — see header.
//   2026-05-03 — Phase 4 Agent 4B of issue #167 PA-cal hotfix — wires
//                start()/stop() through Phase 3C
//                TransmitModel::setPowerUsingTargetDbm with bTwoTone=true.
//                See header for full attribution.
//   2026-09-22 : R-R3-36 fix wave by J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code. m_keyingMox scoped around the
//                activation walk's own setMox(true). NereusSDR-original.
//   2026-09-23 : R-R3-36 gate fix by J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code. onMoxRejected reacts only to a
//                rejection of two-tone's own key. NereusSDR-original.
//   2026-09-24 : Receiver and transmit gaps plan, Task 7, by J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code. Two-tone
//                holds the manual key (console.ManualMox) around its key,
//                so no mic PTT or VOX releases or takes it.
//   2026-09-24 : Receiver and transmit gaps plan, Task 7 fix wave, by
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//                A start waits out a TUN-off still completing (M9,
//                console.cs:44805-44813 [v2.10.3.15]); a refused start
//                keeps the manual key through the 200 ms settle (M2,
//                setup.cs:11190-11193).
//   2026-09-24 : Receiver and transmit gaps plan, Task 7 follow-up, by
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//                A refused start's settle leaves a manual key another key
//                took (N1). A start with TUN on turns TUN off through its
//                own TUN-off path first, then keys (item 6, ported from
//                console.cs:44805-44813 [v2.10.3.15]).
//   2026-09-25 : iPhone app plan Task 34 (R-IOS-02, ruling 8.5), by
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//                A start asks the keying gate first (admitStationKey), so a
//                refused two-tone never releases or rides another device's
//                key. NereusSDR-original.
//   2026-09-25 : iPhone app plan Task 35 (R-IOS-13), by J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code. A remote
//                device's start asks and keys as that device
//                (setActive(bool, const KeyerIdentity&)). NereusSDR-original.
//   2026-09-29 : PA on-air gate re-review, item 5, by J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code. setTxBandFn:
//                the PA-gain drive reads the held transmit band, as Thetis's
//                GainByBand(TXBand, ...) does (console.cs:46808 [v2.10.3.15]).
//   2026-09-29 : Two-tone PA wiring, by J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code. The start runs in Thetis order
//                (setup.cs:11146-11170 [v2.10.3.15]): PA-gain drive before
//                the key, PWR slider limit off for the FIXED source, TwoTone
//                set before MOX with or without a PA profile. The stop and a
//                refused key clear TwoTone, then restore PWR with the limit.
//   2026-09-30 : Fix round 1 (minor 3), by J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code. An abandoned start
//                under another device's key clears its manual key.
//   2026-10-06 : CAT review X1, by J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code. A CAT stop already settling runs out
//                its 200 ms settle when another source's request arrives
//                (setup.cs:11151-11152 [v2.10.3.15]) instead of being dropped.
//   2026-10-06 : CAT review, by J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code. A start refused for power off while a cycle is
//                live stops it (setup.cs:11063-11071 [v2.10.3.15]).
//   2026-12-26 : A start pressed while a PA gain calibration runs ends the
//                calibration and transmits nothing, by J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code. NereusSDR-original.
//   2026-12-26 : A start stopped while it still waits says it is off, so the
//                button goes dark, by J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code. NereusSDR-original.
// =================================================================

// no-port-check: NereusSDR-original file; Thetis-derived activation flow
// is cited inline below.

#include "TwoToneController.h"

#include "core/LogCategories.h"
#include "core/MoxController.h"
#include "core/PaProfile.h"
#include "core/PaProfileManager.h"
#include "core/TxChannel.h"
#include "models/Band.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

#include <QLoggingCategory>
#include <QScopeGuard>
#include <QtMath>

namespace NereusSDR {

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------
TwoToneController::TwoToneController(QObject* parent)
    : QObject(parent)
{
    m_moxReleaseSettleTimer.setSingleShot(true);
    m_moxReleaseSettleTimer.setInterval(kMoxReleaseSettleMs);
    connect(&m_moxReleaseSettleTimer, &QTimer::timeout,
            this, &TwoToneController::onMoxReleaseSettleElapsed);

    m_tuneReleaseSettleTimer.setSingleShot(true);
    m_tuneReleaseSettleTimer.setInterval(kTuneReleaseSettleMs);
    connect(&m_tuneReleaseSettleTimer, &QTimer::timeout,
            this, &TwoToneController::onTuneReleaseSettleElapsed);

    m_freq2DelayTimer.setSingleShot(true);
    connect(&m_freq2DelayTimer, &QTimer::timeout,
            this, &TwoToneController::onFreq2DelayElapsed);

    m_deactivationSettleTimer.setSingleShot(true);
    m_deactivationSettleTimer.setInterval(kMoxReleaseSettleMs);
    connect(&m_deactivationSettleTimer, &QTimer::timeout,
            this, &TwoToneController::onDeactivationSettleElapsed);

    m_rejectSettleTimer.setSingleShot(true);
    m_rejectSettleTimer.setInterval(kMoxReleaseSettleMs);
    connect(&m_rejectSettleTimer, &QTimer::timeout,
            this, &TwoToneController::onRejectSettleElapsed);
}

TwoToneController::~TwoToneController() = default;

// ---------------------------------------------------------------------------
// Dependency injection
// ---------------------------------------------------------------------------
void TwoToneController::setTransmitModel(TransmitModel* tx)
{
    m_tx = tx;
}

void TwoToneController::setTxChannel(TxChannel* tx)
{
    m_txChannel = tx;
}

void TwoToneController::setMoxController(MoxController* mox)
{
    // Disconnect any previous moxRejected hookup before swapping.
    if (m_moxController) {
        disconnect(m_moxController, &MoxController::moxRejected,
                   this, &TwoToneController::onMoxRejected);
    }
    disconnect(m_acceptedConnection);
    m_moxController = mox;
    if (m_moxController) {
        m_acceptedConnection = connect(m_moxController, &MoxController::requestAccepted, this,
            [this](const KeyerIdentity& requester, quint64 generation, bool) {
                if (requester.requestTag == m_keyer.requestTag) { m_acceptedGeneration = generation; }
                else if (m_cycleGuarded && m_deactivationSettleTimer.isActive() && !m_startObserving) {
                    // A CAT stop already settling is finished, not dropped: the
                    // newer intent is not a two-tone start, so nothing else would
                    // turn the tones off, put the power back or release the manual
                    // key. The settle runs out as it did before CAT
                    // (setup.cs:11151-11152 [v2.10.3.15], console.MOX = false;
                    // await Task.Delay(200)), and the stop is the station's now.
                    m_cycleGuarded = false;
                    m_acceptedGeneration = 0;
                } else if (m_cycleGuarded) {
                    ++m_cycleSerial;
                    m_acceptedGeneration = 0;
                    m_moxReleaseSettleTimer.stop(); m_tuneReleaseSettleTimer.stop();
                    m_freq2DelayTimer.stop(); m_deactivationSettleTimer.stop(); m_rejectSettleTimer.stop();
                    m_activationInFlight = false;
                    // A start cut short never reaches a stop, so its hold on
                    // the band-power write ends here.
                    if (!m_active && m_tx) {
                        m_tx->setBandPowerSaveHeld(TransmitModel::BandPowerSaveHolder::TwoTone, false);
                    }
                }
            });
        connect(m_moxController, &MoxController::moxRejected,
                this, &TwoToneController::onMoxRejected,
                Qt::UniqueConnection);
    }
}

void TwoToneController::setSliceModel(SliceModel* slice)
{
    m_slice = slice;
}

void TwoToneController::setPaProfileManager(PaProfileManager* mgr)
{
    // Phase 4B of #167.  Non-owning pointer.  RadioModel injects the
    // manager on connect; tests inject a manager they own directly.
    // nullptr -> Phase 4B wrapper invocation is skipped and the
    // controller falls back to its pre-Phase-4B behaviour (TXPostGen +
    // MOX + Fixed-mode setPower snapshot only).
    m_paProfileManager = mgr;
}

void TwoToneController::setPowerOn(bool on)
{
    m_powerOn = on;
}

void TwoToneController::setTuneOffPendingFn(std::function<bool()> fn)
{
    m_tuneOffPending = std::move(fn);
}

void TwoToneController::setTuneActiveFn(std::function<bool()> fn)
{
    m_tuneActive = std::move(fn);
}

void TwoToneController::setTuneOffFn(std::function<void()> fn)
{
    m_tuneOff = std::move(fn);
}

void TwoToneController::setTxBandFn(std::function<Band()> fn)
{
    m_txBand = std::move(fn);
}

void TwoToneController::setSettleDelaysMs(int moxReleaseMs, int tuneReleaseMs)
{
    m_moxReleaseSettleTimer.setInterval(moxReleaseMs);
    m_tuneReleaseSettleTimer.setInterval(tuneReleaseMs);
    m_deactivationSettleTimer.setInterval(moxReleaseMs);
    m_rejectSettleTimer.setInterval(moxReleaseMs);
}

// ---------------------------------------------------------------------------
// setActive — canonical entry point
// ---------------------------------------------------------------------------
//
// From Thetis setup.cs:11040-11191 [v2.10.3.13] — chkTestIMD_CheckedChanged.
// ---------------------------------------------------------------------------
bool TwoToneController::cycleCurrent(quint64 serial) const
{
    return serial == m_cycleSerial && (!m_cycleGuarded || (m_moxController
        && m_acceptedGeneration != 0
        && m_acceptedGeneration == m_moxController->acceptedRequestGeneration()));
}

bool TwoToneController::endIfRequest(quint64 tag, quint64 expectedAcceptedGeneration)
{
    if (tag == 0 || m_keyer.requestTag != tag || !cycleCurrent(m_cycleSerial)
        || m_acceptedGeneration != expectedAcceptedGeneration) { return false; }
    const KeyerIdentity requester = m_keyer;
    setActive(false, requester);
    return true;
}

void TwoToneController::setActive(bool on, const KeyerIdentity& keyer)
{
    m_requestedKeyer = keyer;
    m_keyerFromCaller = true;
    setActive(on);
}

void TwoToneController::setActive(bool on)
{
    // Task 35: a start from setActive(true) alone is the station device's.
    const bool keyerFromCaller = m_keyerFromCaller;
    m_keyerFromCaller = false;
    const KeyerIdentity requester = keyerFromCaller ? m_requestedKeyer
        : KeyerIdentity::station(PttMode::None);
    if (!on && !m_active && !m_activationInFlight) { return; }

    if (on) {
        // ── Stage 1: power-on precondition.  From Thetis setup.cs:11063-11071
        //     [v2.10.3.13]:
        //       if (!console.PowerOn) {
        //           MessageBox.Show("Power must be on to run this test.", ...);
        //           chkTestIMD.Checked = false;
        //           return;
        //       }
        if (!m_powerOn) {
            qCWarning(lcDsp).noquote()
                << "TwoToneController: power must be on to run two-tone test "
                   "— ignoring activation request.";
            // chkTestIMD.Checked = false re-enters CheckedChanged as the
            // stop, so a start refused while a cycle is live (a repeat that
            // now reaches here) ends it through the normal walk: tones off,
            // power and the manual key restored, then the false transition.
            // Nothing is live otherwise, and no transition is emitted.
            if (m_active || m_activationInFlight) { setActive(false); }
            return;
        }

        if (!m_tx || !m_txChannel || !m_moxController) {
            qCWarning(lcDsp).noquote()
                << "TwoToneController: missing dependencies (tx/txChannel/mox); "
                   "cannot activate.";
            return;
        }

        // iPhone app plan Task 34 (ruling 8.5): two-tone is a station key.
        // Asked before anything releases MOX, so a refused start never
        // unkeys, or rides on, another device's key.
        // Task 35: a remote device's start asks for that device.
        const QPointer<TwoToneController> lifetime(this);
        const bool admitted = m_moxController->admitKey(requester);
        if (!lifetime || !admitted) { return; }
        // PA gain calibration: this press ends a running one and does
        // nothing else, as a MOX or TUNE press does. Asked before the stages
        // below turn the calibration's TUNE off: by the time they key, the
        // calibration is over and nothing would stop the key.
        if (m_moxController->interceptKey()) {
            // The button the press turned on goes back.
            if (lifetime) { emit twoToneActiveChanged(m_active); }
            return;
        }
        if (m_active || m_activationInFlight) {
            const bool previous = m_keyingMox;
            m_keyingMox = true;
            const auto restore = qScopeGuard([lifetime, previous] {
                if (lifetime) { lifetime->m_keyingMox = previous; }
            });
            const TxRefusal refusal = m_moxController->refusalBeforeTheGate();
            if (!lifetime) { return; }
            if (!refusal.isEmpty()) { qCWarning(lcDsp) << refusal.text; return; }
        }
        // Read before the start is reported: a guarded cycle's handler stops
        // the settle for any other requester, this start included.
        const bool pendingOff = m_deactivationSettleTimer.isActive();
        m_startObserving = true;
        const quint64 generation = m_moxController->observeAcceptedRequest(requester, true);
        if (!lifetime) { return; }
        m_startObserving = false;
        if (generation != m_moxController->acceptedRequestGeneration()) { return; }
        const bool repeat = m_active || m_activationInFlight;
        m_keyer = requester;
        m_cycleGuarded = requester.requestTag != 0;
        m_acceptedGeneration = generation;
        const quint64 serial = ++m_cycleSerial;
        m_deactivationSettleTimer.stop();
        if (repeat) {
            // Adopt deferred tone parameters with the live cycle, without resaving power.
            m_freq2Serial = serial; m_moxReleaseSerial = serial; m_tuneReleaseSerial = serial;
            if (pendingOff) {
                m_moxController->setMox(true, requester);
                if (!lifetime || !cycleCurrent(serial)) { return; }
            }
            return;
        }
        m_activationInFlight = true;
        // Task 7 fix wave, M2: a new start owns the manual key from here.
        m_rejectSettleTimer.stop();

        // ── Stage 2a: if TUN is on, turn it off first.  Porting from Thetis
        //     console.cs:44805-44813 [v2.10.3.15], chk2TONE_CheckedChanged,
        //     original C# logic:
        //       // stop tune if currently running and we want to run 2tone
        //       if (chk2TONE.Checked && chkTUN.Checked)
        //       {
        //           //dont want this to fire the checked changed event late, so unlink it, call it, then relink it
        //           chkTUN.CheckedChanged -= new System.EventHandler(chkTUN_CheckedChanged);
        //           chkTUN.Checked = false;
        //           chkTUN_CheckedChanged(this, EventArgs.Empty); // it needs to happen here and now
        //           chkTUN.CheckedChanged += new System.EventHandler(chkTUN_CheckedChanged);
        //           await Task.Delay(300);
        //       }
        //     and only then SetupForm.TestIMD = true, whose Stage 2 below
        //     releases MOX if anything still holds it.
        //
        // Task 7 follow-up, item 6: TUN ends through its own TUN-off path
        // (RadioModel::setTune(false): tune tone off, mode, power and TX
        // VFO back, TUN no longer counted on at tune power), not through a
        // bare setMox(false) that left RadioModel's TUN state on. This
        // replaces the 3M-1c TODO that left Stage 2b unported. The 300 ms
        // wait (kTuneReleaseSettleMs) then also waits until that TUN-off
        // has completed (M9, below).
        if (m_tuneActive && m_tuneActive()
            && !(m_tuneOffPending && m_tuneOffPending()) && m_tuneOff) {
            // chkTUN.Checked = false; chkTUN_CheckedChanged(this, EventArgs.Empty); // it needs to happen here and now  [original inline comment from console.cs:44810]
            m_tuneOff();
            if (!lifetime || !cycleCurrent(serial)) { return; }
            // await Task.Delay(300);  [console.cs:44812]
            m_tuneReleaseSerial = m_cycleSerial;
            m_tuneReleaseSettleTimer.start();
            return;
        }

        // Task 7 fix wave, M9: a TUN-off already under way is waited out.
        // Keying now would cancel the TX-to-RX walk its completion waits for
        // and leave the tune tone running under two-tone. Thetis waits
        // 300 ms after turning TUN off (console.cs:44805-44813 [v2.10.3.15]):
        //   chkTUN.Checked = false;
        //   chkTUN_CheckedChanged(this, EventArgs.Empty); // it needs to happen here and now
        //   ...
        //   await Task.Delay(300);
        if (m_tuneOffPending && m_tuneOffPending()) {
            m_tuneReleaseSerial = m_cycleSerial;
            m_tuneReleaseSettleTimer.start();
            return;
        }

        releaseMoxThenContinue();
    } else {
        // Deactivation.  From Thetis setup.cs:11149-11177 [v2.10.3.13].
        if (!m_active && !m_activationInFlight) {
            return;
        }

        const QPointer<TwoToneController> lifetime(this);
        const quint64 generation = m_moxController->observeAcceptedRequest(
            keyerFromCaller ? m_requestedKeyer : KeyerIdentity::station(PttMode::None), false);
        if (!lifetime || generation != m_moxController->acceptedRequestGeneration()) { return; }
        m_keyer.requestTag = keyerFromCaller ? m_requestedKeyer.requestTag : 0;
        m_cycleGuarded = m_keyer.requestTag != 0;
        m_acceptedGeneration = generation;
        const quint64 serial = ++m_cycleSerial;

        // Cancel any in-flight activation timers before starting teardown.
        m_moxReleaseSettleTimer.stop();
        m_tuneReleaseSettleTimer.stop();
        m_freq2DelayTimer.stop();

        releaseOwnKey();
        if (!lifetime || !cycleCurrent(serial)) { return; }
        // From Thetis setup.cs:11151-11152 [v2.10.3.13]:
        //   console.MOX = false;
        //   await Task.Delay(200); // MW0LGE_21a
        m_deactivationSerial = m_cycleSerial;
        m_deactivationSettleTimer.start();
    }
}

// ---------------------------------------------------------------------------
// stopNow: power off. From Thetis console.cs:27473 and 27492 [v2.10.3.15]
// (chkPower_CheckedChanged, power going off):
//   SetupForm.TestIMD = false;
//   ...
//   chk2TONE.Checked = false;  // MW0LGE_21a
// Thetis's stop waits 200 ms after console.MOX = false before its restore
// (setup.cs:11190-11201 [v2.10.3.15]); its _tx_band is never cleared, so
// the restore still lands in the held band after that wait. NereusSDR's
// teardown saves the powers and clears the held band without running the
// event loop again, so the stop's steps run here at once instead.
// ---------------------------------------------------------------------------
void TwoToneController::stopNow()
{
    // Global shutdown retains authority over a superseded cycle.
    m_cycleGuarded = false;
    ++m_cycleSerial;
    if (m_rejectSettleTimer.isActive()) {
        m_rejectSettleTimer.stop();
        m_rejectSerial = m_cycleSerial;
        onRejectSettleElapsed();
    }
    if (!m_active && !m_activationInFlight) {
        // Nothing is left to restore, so no hold outlives the session.
        if (m_tx) {
            m_tx->setBandPowerSaveHeld(TransmitModel::BandPowerSaveHolder::TwoTone, false);
        }
        return;
    }

    m_moxReleaseSettleTimer.stop();
    m_tuneReleaseSettleTimer.stop();
    m_freq2DelayTimer.stop();
    m_deactivationSettleTimer.stop();

    releaseOwnKey();
    continueDeactivation();
}

void TwoToneController::releaseOwnKey()
{
    // Fix wave RD-I4: console.MOX = false ends this two-tone's key. With
    // several devices one may have keyed since (after a take), and a
    // bare setMox(false) would unkey it; the keyer overload releases only
    // a key of this two-tone's device.
    if (m_moxController && m_moxController->isMox()) {
        m_moxController->setMox(false, m_keyer);
    }
}

// ---------------------------------------------------------------------------
// releaseMoxThenContinue: Stage 2 of activation (the TestIMD setter, after
// chk2TONE_CheckedChanged has turned TUN off).
// ---------------------------------------------------------------------------
void TwoToneController::releaseMoxThenContinue()
{
    const quint64 serial = m_cycleSerial;
    const QPointer<TwoToneController> lifetime(this);
    if (!cycleCurrent(serial)) { return; }
    if (m_moxController == nullptr) {
        m_activationInFlight = false;
        return;
    }
    // ── Stage 2: if MOX is currently engaged, release first.  From Thetis
    //     setup.cs:11072-11077 [v2.10.3.13]:
    //       if (console.MOX) {
    //           Audio.MOX = false;
    //           console.MOX = false;
    //           await Task.Delay(200); // MW0LGE_21a
    //       }
    if (m_moxController->isMox()) {
        m_moxController->setMox(false, m_keyer);
        if (!lifetime || !cycleCurrent(serial)) { return; }
        m_moxReleaseSerial = m_cycleSerial;
        m_moxReleaseSettleTimer.start();
        return;
    }
    continueActivation();
}

// ---------------------------------------------------------------------------
// onMoxReleaseSettleElapsed — Stage 2 of activation
// ---------------------------------------------------------------------------
void TwoToneController::onMoxReleaseSettleElapsed()
{
    const quint64 serial = m_moxReleaseSerial;
    const QPointer<TwoToneController> lifetime(this);
    if (!cycleCurrent(serial)) { return; }
    // After the 200 ms MOX-release settle, continue the activation walk.
    // (TUN, Stage 2a, is turned off before this stage; Task 7 follow-up.)
    continueActivation();
}

// ---------------------------------------------------------------------------
// onTuneReleaseSettleElapsed — Stage 2b of activation
// ---------------------------------------------------------------------------
void TwoToneController::onTuneReleaseSettleElapsed()
{
    const quint64 serial = m_tuneReleaseSerial;
    const QPointer<TwoToneController> lifetime(this);
    if (!cycleCurrent(serial)) { return; }
    // From Thetis console.cs:44740 [v2.10.3.13]:
    //   await Task.Delay(300);
    // Task 7 fix wave, M9: never key while the TUN-off is still completing
    // (it holds the manual key and the tune tone until then).
    if (m_tuneOffPending && m_tuneOffPending()) {
        m_tuneReleaseSerial = m_cycleSerial;
        m_tuneReleaseSettleTimer.start();
        return;
    }
    // Task 7 follow-up, item 6: TUN pressed on again inside the wait is
    // turned off again (Stage 2a); two-tone never keys with TUN on.
    if (m_tuneActive && m_tuneActive() && m_tuneOff) {
        // PA gain calibration: that TUNE is a calibration's. The two-tone
        // still waiting ends it and is given up, as a press now would be.
        if (m_moxController && m_moxController->interceptKey()) {
            // Cutting the calibration's carrier (Stop All TX) gives the
            // start up itself: continueDeactivation says so.
            if (lifetime && cycleCurrent(serial)) { abandonUnkeyedStart(); }
            return;
        }
        if (!lifetime || !cycleCurrent(serial)) { return; }
        m_tuneOff();
        if (!lifetime || !cycleCurrent(serial)) { return; }
        m_tuneReleaseSerial = m_cycleSerial;
        m_tuneReleaseSettleTimer.start();
        return;
    }
    // Then the TestIMD setter's own Stage 2 (setup.cs:11072-11077): a key
    // made after the TUN-off completed (a held mic) is released first.
    releaseMoxThenContinue();
}

// ---------------------------------------------------------------------------
// continueActivation — stages 3-10 of the activation flow
// ---------------------------------------------------------------------------
void TwoToneController::continueActivation()
{
    const quint64 serial = m_cycleSerial;
    const QPointer<TwoToneController> lifetime(this);
    if (!cycleCurrent(serial)) { return; }
    if (!m_tx || !m_txChannel || !m_moxController) {
        m_activationInFlight = false;
        return;
    }

    // ── Stage 3: read tone parameters from TransmitModel and compute the
    //     magnitude.  From Thetis setup.cs:11052-11056 [v2.10.3.13]:
    //       double ttfreq1 = (double)udTestIMDFreq1.Value;
    //       double ttfreq2 = (double)udTestIMDFreq2.Value;
    //       double ttmag = (double)udTwoToneLevel.Value;
    //       double ttmag1, ttmag2;
    //       ttmag1 = ttmag2 = 0.49999 * Math.Pow(10.0, ttmag / 20.0);
    //
    // The literal 0.49999 MUST be preserved verbatim per source-first
    // protocol (CLAUDE.md "Constants and Magic Numbers").
    double ttfreq1 = static_cast<double>(m_tx->twoToneFreq1());
    double ttfreq2 = static_cast<double>(m_tx->twoToneFreq2());
    const double ttLevel = m_tx->twoToneLevel();
    const double ttmag1 = 0.49999 * std::pow(10.0, ttLevel / 20.0); // setup.cs:11056 [v2.10.3.13]
    const double ttmag2 = ttmag1; // ttmag1 = ttmag2 = ... [setup.cs:11056]

    // ── Stage 4: mode-aware invert.  From Thetis setup.cs:11057-11062
    //     [v2.10.3.13]:
    //       DSPMode mode = console.radio.GetDSPTX(0).CurrentDSPMode;
    //       if (chkInvertTones.Checked && ((mode == DSPMode.CWL) ||
    //                                      (mode == DSPMode.DIGL) ||
    //                                      (mode == DSPMode.LSB))) {
    //           ttfreq1 = -ttfreq1;
    //           ttfreq2 = -ttfreq2;
    //       }
    const DSPMode txMode = currentTxMode();
    if (m_tx->twoToneInvert() && isLowerSidebandMode(txMode)) {
        ttfreq1 = -ttfreq1;
        ttfreq2 = -ttfreq2;
    }

    // ── Stage 5: pulsed vs continuous branch.  From Thetis setup.cs:11079-
    //     11106 [v2.10.3.13].
    const bool pulsed = m_tx->twoTonePulsed();
    const int  freq2DelayMs = m_tx->twoToneFreq2Delay();

    if (pulsed) {
        // From Thetis setup.cs:11083-11092 [v2.10.3.13]:
        //   setupTwoTonePulse();
        //   console.radio.GetDSPTX(0).TXPostGenMode = 7; // pulsed two tone
        //   console.radio.GetDSPTX(0).TXPostGenTTPulseToneFreq1 = ttfreq1;
        //   console.radio.GetDSPTX(0).TXPostGenTTPulseToneFreq2 = ttfreq2;
        //   console.radio.GetDSPTX(0).TXPostGenTTPulseMag1 = ttmag1;
        //   if ((int)udFreq2Delay.Value == 0)
        //       console.radio.GetDSPTX(0).TXPostGenTTPulseMag2 = ttmag2;
        //   else
        //       console.radio.GetDSPTX(0).TXPostGenTTPulseMag2 = 0.0;
        //
        // setupTwoTonePulse() applies the Designer-default pulse profile.
        // From Thetis setup.cs:34409-34418 [v2.10.3.13]:
        //   TXPostGenTTPulseIQOut      = true;                                  [line 34414]
        //   TXPostGenTTPulseFreq       = (int)nudPulsed_TwoTone_window.Value;   [line 34415]
        //   TXPostGenTTPulseDutyCycle  = (float)(percent.Value)/100f;            [line 34416]
        //   TXPostGenTTPulseTransition = (float)(ramp.Value)/1000f;              [line 34417]
        m_txChannel->setTxPostGenTTPulseIQOut(true);
        if (!lifetime || !cycleCurrent(serial)) { return; }
        m_txChannel->setTxPostGenTTPulseFreq(kPulseWindowPpsDefault);
        if (!lifetime || !cycleCurrent(serial)) { return; }
        m_txChannel->setTxPostGenTTPulseDutyCycle(
            static_cast<double>(kPulsePercentDefault) / 100.0);
        if (!lifetime || !cycleCurrent(serial)) { return; }
        m_txChannel->setTxPostGenTTPulseTransition(
            static_cast<double>(kPulseRampMsDefault) / 1000.0);
        if (!lifetime || !cycleCurrent(serial)) { return; }

        m_txChannel->setTxPostGenMode(7);
        if (!lifetime || !cycleCurrent(serial)) { return; }
        m_txChannel->setTxPostGenTTPulseToneFreq1(ttfreq1);
        if (!lifetime || !cycleCurrent(serial)) { return; }
        m_txChannel->setTxPostGenTTPulseToneFreq2(ttfreq2);
        if (!lifetime || !cycleCurrent(serial)) { return; }
        m_txChannel->setTxPostGenTTPulseMag1(ttmag1);
        if (!lifetime || !cycleCurrent(serial)) { return; }

        if (freq2DelayMs == 0) {
            m_txChannel->setTxPostGenTTPulseMag2(ttmag2);
            if (!lifetime || !cycleCurrent(serial)) { return; }
        } else {
            m_txChannel->setTxPostGenTTPulseMag2(0.0);
            if (!lifetime || !cycleCurrent(serial)) { return; }
        }
    } else {
        // From Thetis setup.cs:11096-11105 [v2.10.3.13]:
        //   console.radio.GetDSPTX(0).TXPostGenMode = 1;
        //   console.radio.GetDSPTX(0).TXPostGenTTFreq1 = ttfreq1;
        //   console.radio.GetDSPTX(0).TXPostGenTTFreq2 = ttfreq2;
        //   console.radio.GetDSPTX(0).TXPostGenTTMag1 = ttmag1;
        //   //MW0LGE_21a change to delay Freq2 output. Fixes problems with some Amps frequency counters
        //   if ((int)udFreq2Delay.Value == 0)
        //       console.radio.GetDSPTX(0).TXPostGenTTMag2 = ttmag2;
        //   else
        //       console.radio.GetDSPTX(0).TXPostGenTTMag2 = 0.0;
        m_txChannel->setTxPostGenMode(1);
        if (!lifetime || !cycleCurrent(serial)) { return; }
        m_txChannel->setTxPostGenTTFreq1(ttfreq1);
        if (!lifetime || !cycleCurrent(serial)) { return; }
        m_txChannel->setTxPostGenTTFreq2(ttfreq2);
        if (!lifetime || !cycleCurrent(serial)) { return; }
        m_txChannel->setTxPostGenTTMag1(ttmag1);
        if (!lifetime || !cycleCurrent(serial)) { return; }

        // MW0LGE_21a change to delay Freq2 output. Fixes problems with
        // some Amps frequency counters  [from setup.cs:11101 [v2.10.3.13]]
        if (freq2DelayMs == 0) {
            m_txChannel->setTxPostGenTTMag2(ttmag2);
            if (!lifetime || !cycleCurrent(serial)) { return; }
        } else {
            m_txChannel->setTxPostGenTTMag2(0.0);
            if (!lifetime || !cycleCurrent(serial)) { return; }
        }
    }

    // ── Stage 6: setTxPostGenRun(true).  From Thetis setup.cs:11107
    //     [v2.10.3.13]:
    //       console.radio.GetDSPTX(0).TXPostGenRun = 1;
    m_txChannel->setTxPostGenRun(true);
    if (!lifetime || !cycleCurrent(serial)) { return; }

    // ── Stage 7: DrivePowerSource handling.  From Thetis setup.cs:11148-
    //     11159 [v2.10.3.15]:
    //       //MW0LGE_22b
    //       // remember old power //MW0LGE_22b
    //       if (console.TwoToneDrivePowerOrigin == DrivePowerSource.FIXED)
    //           console.PreviousPWR = console.PWR;
    //       // set power
    //       int new_pwr = console.SetPowerUsingTargetDBM(out bool bUseConstrain, out double targetdBm, true, true, true);
    //       //
    //       if (console.TwoToneDrivePowerOrigin == DrivePowerSource.FIXED)
    //       {
    //           console.PWRSliderLimitEnabled = false;
    //           console.PWR = new_pwr;
    //       }
    //
    // SetPowerUsingTargetDBM runs before console.TwoTone and console.MOX are
    // set, so bFromTune=true with bTwoTone=true gives txMode 2
    // (console.cs:46724-46747 [v2.10.3.15]), and bSetPower=true sets the
    // drive: setPowerUsingTargetDbm emits audioVolumeChanged, which
    // RadioModel pumps to the wire byte and the IQ scalar.  Its gain is
    // GainByBand(TXBand, new_pwr) (console.cs:46808 [v2.10.3.15]): the
    // transmit band RadioModel holds while keyed (setTxBandFn), else the
    // slice's band.
    //
    // PR #212 follow-up bench fix (J.J. KG4VCF, 2026-05-07): pass the
    // connected HPSDRModel so the HL2 audio-volume formula
    // `(hl2Power * gbb/100) / 93.75` engages instead of the linear
    // fallback when model defaults to FIRST.
    //
    // Without a PA profile (no manager, or none loaded yet) there is no
    // drive to compute; new_pwr is then the source's own value, which is
    // what the FIXED branch below needs.
    m_savedPwrValid = false;
    m_savedPwrBandMoved = false;
    // A restore a superseded cycle left undone has none coming now.
    m_tx->setBandPowerSaveHeld(TransmitModel::BandPowerSaveHolder::TwoTone, false);
    const bool fixedSource =
        m_tx->twoToneDrivePowerSource() == DrivePowerSource::Fixed;
    if (fixedSource) {
        m_savedPwr = m_tx->power();
        m_savedPwrValid = true;
    }
    int newPwr = m_tx->twoTonePower();
    if (m_paProfileManager) {
        if (const PaProfile* profile = m_paProfileManager->activeProfile()) {
            Band band = m_slice
                ? m_slice->band()
                : Band::Band20m;
            if (m_txBand) {
                band = m_txBand();
            }
            newPwr = m_tx->setPowerUsingTargetDbm(
                *profile, band,
                /*bSetPower=*/true,
                /*bFromTune=*/true,
                /*bTwoTone=*/true,
                m_tx->hpsdrModel()).newPower;
        }
    }
    if (fixedSource) {
        // console.PWRSliderLimitEnabled = false; console.PWR = new_pwr;
        // The PWR setter runs ptbPWR_Scroll (console.cs:18437 [v2.10.3.15]),
        // RadioModel's powerChanged: txMode 0 here, so it drives new_pwr
        // past the band's PWR limit and saves it in power_by_band.
        // NereusSDR's own (Thetis has no timed save): new_pwr is kept in
        // power_by_band, but stays off disk until the restore.
        m_tx->setBandPowerSaveHeld(TransmitModel::BandPowerSaveHolder::TwoTone, true);
        m_tx->setPowerSliderLimitEnabled(false);
        if (!lifetime || !cycleCurrent(serial)) { return; }
        m_tx->setPower(newPwr);
        if (!lifetime || !cycleCurrent(serial)) { return; }
    }

    // ── Stage 8: engage MOX.  From Thetis setup.cs:11162-11170 [v2.10.3.15]:
    //       console.ManualMox = true;
    //       console.TwoTone = true; // MW0LGE_21a
    //       Audio.MOX = true;//
    //       console.MOX = true;
    //       if (!console.MOX)
    //       {
    //           chkTestIMD.Checked = false;
    //           return;
    //       }
    //
    // The (!console.MOX) check above corresponds to BandPlanGuard rejecting
    // the request.  The MoxController emits moxRejected(...) on rejection;
    // we catch that via onMoxRejected() and run the cleanup there.
    // R-R3-36: m_keyingMox marks this call (and only this call) as
    // two-tone keying for the PC-microphone admission check.
    //
    // Receiver and transmit gaps plan, Task 7: console.ManualMox = true is
    // MoxController::setManualKey(true), set before the key as Thetis does
    // (setup.cs:11162 [v2.10.3.15]). While it is set no mic PTT, VOX, CAT or
    // TCI keys or releases (PollPTT, console.cs:25470 [v2.10.3.15]).
    m_moxController->setManualKey(true);
    if (!lifetime || !cycleCurrent(serial)) { return; }
    // console.TwoTone (chk2TONE.Checked) is TransmitModel's two-tone mirror:
    // set before the key, whether or not a PA profile is loaded, so the
    // drive math takes txMode 2 while keyed and RadioModel's MOX-edge
    // restore leaves the two-tone drive on the air.
    m_tx->setTwoToneActive(true);
    if (!lifetime || !cycleCurrent(serial)) { return; }
    {
        const bool previousKeying = m_keyingMox;
        m_keyingMox = true;
        const auto keying = qScopeGuard([lifetime, previousKeying] {
            if (lifetime) { lifetime->m_keyingMox = previousKeying; }
        });
        // Task 35: a remote device's two-tone keys as that device.
        m_moxController->setMox(true, m_keyer);
        if (!lifetime || !cycleCurrent(serial)) { return; }
    }

    // If the setMox call above resulted in immediate rejection (synchronous
    // moxRejected emission), m_active will already be false here and we
    // should not commit.  Use isMox() to detect: a successful setMox(true)
    // walk completes synchronously when MoxController has 0-ms test timers,
    // but most importantly, on rejection isMox() will still be false.
    //
    // In production (real timer durations), MOX is mid-walk after setMox(true)
    // returns; we still commit m_active=true here because the walk WILL
    // complete unless rejected (and rejection is signalled synchronously by
    // moxRejected — see onMoxRejected which clears m_active synchronously).
    if (!m_activationInFlight) {
        // onMoxRejected fired synchronously; nothing more to do.
        return;
    }
    // Fix wave RD-I4: a key the holder gate took or refused without a
    // word (moxRejected is not emitted then) leaves MOX off, or on for
    // another device. Thetis setup.cs:11165-11170 [v2.10.3.15]:
    //   if (!console.MOX)
    //   {
    //       chkTestIMD.Checked = false;
    //       return;
    //   }
    if (!m_moxController->isMox()
        || m_moxController->currentKeyer().deviceId != m_keyer.deviceId) {
        abandonUnkeyedStart();
        return;
    }

    // ── Stage 9: Freq2Delay deferred Mag2.  From Thetis setup.cs:11134-11142
    //     [v2.10.3.13]:
    //       if ((int)udFreq2Delay.Value > 0) {
    //           await Task.Delay((int)udFreq2Delay.Value);
    //           if (pulsed)
    //               console.radio.GetDSPTX(0).TXPostGenTTPulseMag2 = ttmag2;
    //           else
    //               console.radio.GetDSPTX(0).TXPostGenTTMag2 = ttmag2;
    //       }
    if (freq2DelayMs > 0) {
        m_pulsedAtMag2Defer = pulsed;
        m_deferredMag2 = ttmag2;
        m_freq2DelayTimer.setInterval(freq2DelayMs);
        m_freq2Serial = m_cycleSerial;
        m_freq2DelayTimer.start();
    }

    // ── Stage 10: commit active state.
    m_activationInFlight = false;
    if (!m_active) {
        m_active = true;
        emit twoToneActiveChanged(true);
    }
}

// ---------------------------------------------------------------------------
// onFreq2DelayElapsed — Stage 9 of activation
// ---------------------------------------------------------------------------
void TwoToneController::onFreq2DelayElapsed()
{
    const quint64 serial = m_freq2Serial;
    const QPointer<TwoToneController> lifetime(this);
    if (!cycleCurrent(serial)) { return; }
    if (!m_active) {
        return; // raced with deactivation
    }
    applyMag2Now();
    if (!lifetime || !cycleCurrent(serial)) { return; }
}

// ---------------------------------------------------------------------------
// applyMag2Now
// ---------------------------------------------------------------------------
void TwoToneController::applyMag2Now()
{
    const quint64 serial = m_cycleSerial;
    const QPointer<TwoToneController> lifetime(this);
    if (!cycleCurrent(serial)) { return; }
    if (!m_txChannel) {
        return;
    }
    // From Thetis setup.cs:11138-11141 [v2.10.3.13]:
    //   if (pulsed)
    //       console.radio.GetDSPTX(0).TXPostGenTTPulseMag2 = ttmag2;
    //   else
    //       console.radio.GetDSPTX(0).TXPostGenTTMag2 = ttmag2;
    if (m_pulsedAtMag2Defer) {
        m_txChannel->setTxPostGenTTPulseMag2(m_deferredMag2);
        if (!lifetime || !cycleCurrent(serial)) { return; }
    } else {
        m_txChannel->setTxPostGenTTMag2(m_deferredMag2);
        if (!lifetime || !cycleCurrent(serial)) { return; }
    }
}

// ---------------------------------------------------------------------------
// onDeactivationSettleElapsed — Stage 1 of deactivation completes
// ---------------------------------------------------------------------------
void TwoToneController::onDeactivationSettleElapsed()
{
    const quint64 serial = m_deactivationSerial;
    const QPointer<TwoToneController> lifetime(this);
    if (!cycleCurrent(serial)) { return; }
    continueDeactivation();
}

// ---------------------------------------------------------------------------
// continueDeactivation
// ---------------------------------------------------------------------------
void TwoToneController::continueDeactivation()
{
    const quint64 serial = m_cycleSerial;
    const QPointer<TwoToneController> lifetime(this);
    if (!cycleCurrent(serial)) { return; }
    // From Thetis setup.cs:11151-11177 [v2.10.3.13]:
    //   console.MOX = false;
    //   await Task.Delay(200); // MW0LGE_21a
    //   Audio.MOX = false;
    //   console.ManualMox = false;
    //   console.TwoTone = false; // MW0LGE_21a
    //
    //   //MW0LGE_22b
    //   if (console.TwoToneDrivePowerOrigin == DrivePowerSource.FIXED) {
    //       console.PWRSliderLimitEnabled = true;
    //       console.PWR = console.PreviousPWR;
    //   }
    //
    //   chkTestIMD.BackColor = SystemColors.Control;
    //   console.psform.TTgenON = false;
    //   console.radio.GetDSPTX(0).TXPostGenRun = 0;

    // Receiver and transmit gaps plan, Task 7: console.ManualMox = false
    // after the release settle (setup.cs:11193 [v2.10.3.15]).
    if (m_moxController) {
        m_moxController->setManualKey(false);
        if (!lifetime || !cycleCurrent(serial)) { return; }
    }

    // console.TwoTone = false; // MW0LGE_21a (setup.cs:11194 [v2.10.3.15]),
    // before the FIXED power restore, so the PWR setter's scroll below
    // takes txMode 0.  The controller does not itself call
    // setPowerUsingTargetDbm on the stop, as Thetis's stop does not.
    if (m_tx) {
        m_tx->setTwoToneActive(false);
        if (!lifetime || !cycleCurrent(serial)) { return; }
    }

    // //MW0LGE_22b (setup.cs:11196-11201 [v2.10.3.15]):
    //   if (console.TwoToneDrivePowerOrigin == DrivePowerSource.FIXED)
    //   {
    //       console.PWRSliderLimitEnabled = true;
    //       console.PWR = console.PreviousPWR;
    //   }
    restoreSavedPower();
    if (!lifetime || !cycleCurrent(serial)) { return; }

    // console.radio.GetDSPTX(0).TXPostGenRun = 0; (setup.cs:11205)
    if (m_txChannel) {
        m_txChannel->setTxPostGenRun(false);
        if (!lifetime || !cycleCurrent(serial)) { return; }
    }

    // A start stopped while it still waited never said it was on, but the
    // press lit the button: that is told too.
    const bool ended = m_active || m_activationInFlight;
    m_active = false;
    m_activationInFlight = false;
    if (ended) {
        emit twoToneActiveChanged(false);
    }
}

// ---------------------------------------------------------------------------
// onRejectSettleElapsed: Task 7 fix wave, M2 (see onMoxRejected).
// ---------------------------------------------------------------------------
void TwoToneController::onRejectSettleElapsed()
{
    const quint64 serial = m_rejectSerial;
    const QPointer<TwoToneController> lifetime(this);
    if (!cycleCurrent(serial)) { return; }
    if (m_active || m_activationInFlight || m_moxController == nullptr) {
        return;   // a new start owns the manual key now
    }
    // Task 7 follow-up, N1: inside the settle another manual key may have
    // taken over (the MOX button or TUN keyed, or a TUN-off is still
    // completing). That key is theirs and ends on its own path (chkMOX_Click,
    // completeTuneOff). Clearing it here let a held mic key inside the
    // TUN-off window and leave the tune tone on air under it.
    // Fix round 1 (minor 3): only a station key is a manual key here. A
    // key another device holds is not (MoxController::onMoxButton clears
    // _manual_mox for a key refused under another device's key), so the
    // flag this start set is cleared under it.
    if ((m_moxController->isMox() && m_moxController->currentKeyer().isStation())
        || (m_tuneActive && m_tuneActive())
        || (m_tuneOffPending && m_tuneOffPending())) {
        return;
    }
    m_moxController->setManualKey(false);
    if (!lifetime || !cycleCurrent(serial)) { return; }
}

// ---------------------------------------------------------------------------
// onMoxRejected — BandPlanGuard rejected our setMox(true) call
// ---------------------------------------------------------------------------
//
// I.5 contract: the existing 3M-1b K.1 SSB-mode allow-list rule already
// rejects CW for SSB-related operations, including two-tone (which runs
// on the SSB modulator stage).  We don't add a new BandPlanGuard rule
// for two-tone — we just clean up our own state if MoxController emits
// moxRejected after we called setMox(true).
//
// Cleanup:
//   - clear m_activationInFlight so continueActivation() returns early.
//   - revert PWR if we snapshotted it for Fixed mode.
//   - if we had committed m_active=true, revert and emit false.
// ---------------------------------------------------------------------------
void TwoToneController::onMoxRejected(const QString& reason)
{
    Q_UNUSED(reason);

    // R-R3-36: act only on a rejection of the activation walk's own
    // setMox(true). moxRejected is emitted synchronously from inside that
    // call, so m_keyingMox is set exactly then. Any other refused press
    // (a voice key during the MOX-release settle, or a later press while
    // two-tone is live) is not ours: tearing down here would stop the
    // generator and leave MOX keyed on a path that now reads the PC
    // microphone, or abandon a start the operator did not cancel.
    if (!m_keyingMox) {
        return;
    }
    abandonUnkeyedStart();
}

void TwoToneController::abandonUnkeyedStart()
{
    const quint64 serial = m_cycleSerial;
    const QPointer<TwoToneController> lifetime(this);
    if (!cycleCurrent(serial)) { return; }
    // Stop any in-flight activation timers.
    m_moxReleaseSettleTimer.stop();
    m_tuneReleaseSettleTimer.stop();
    m_freq2DelayTimer.stop();

    // Tear down the gen if it was started in continueActivation.
    if (m_txChannel) {
        m_txChannel->setTxPostGenRun(false);
        if (!lifetime || !cycleCurrent(serial)) { return; }
    }

    // Receiver and transmit gaps plan, Task 7: a refused key unchecks
    // chkTestIMD in Thetis, whose off branch ends with console.ManualMox =
    // false (setup.cs:11193 [v2.10.3.15]).
    //
    // Task 7 fix wave, M2: after the 200 ms settle, not here. From Thetis
    // setup.cs:11190-11193 [v2.10.3.15]:
    //   console.MOX = false;
    //   await Task.Delay(200); //MW0LGE_21a
    //   Audio.MOX = false;//
    //   console.ManualMox = false;
    // Clearing it inside this refused call ran a PollPTT pass while
    // m_keyingMox was still set: a held mic was tried at once, refused
    // again, re-entered here and raised a second message.
    m_rejectSerial = m_cycleSerial;
    m_rejectSettleTimer.start();

    // chkTestIMD.Checked = false runs the stop branch (setup.cs:11194-11201
    // [v2.10.3.15]): console.TwoTone = false; // MW0LGE_21a, then under
    // FIXED the PWR limit back on and PWR restored.  continueActivation set
    // TwoTone before the key.
    if (m_tx) {
        m_tx->setTwoToneActive(false);
        if (!lifetime || !cycleCurrent(serial)) { return; }
    }
    restoreSavedPower();
    if (!lifetime || !cycleCurrent(serial)) { return; }

    m_activationInFlight = false;

    if (m_active) {
        m_active = false;
        emit twoToneActiveChanged(false);
    } else {
        // Emit twoToneActiveChanged(false) anyway so UI can revert any
        // optimistic-on highlight (TxApplet 2-TONE button toggle).
        emit twoToneActiveChanged(false);
    }
}

// ---------------------------------------------------------------------------
// restoreSavedPower: the FIXED source's stop.  From Thetis setup.cs:11196-
// 11201 [v2.10.3.15]:
//   //MW0LGE_22b
//   if (console.TwoToneDrivePowerOrigin == DrivePowerSource.FIXED)
//   {
//       console.PWRSliderLimitEnabled = true;
//       console.PWR = console.PreviousPWR;
//   }
// ---------------------------------------------------------------------------
void TwoToneController::restoreSavedPower()
{
    const quint64 serial = m_cycleSerial;
    const QPointer<TwoToneController> lifetime(this);
    if (!cycleCurrent(serial)) { return; }
    if (!m_savedPwrValid || !m_tx) {
        return;
    }
    m_tx->setPowerSliderLimitEnabled(true);
    if (!lifetime || !cycleCurrent(serial)) { return; }
    m_tx->setPower(m_savedPwr);
    if (!lifetime || !cycleCurrent(serial)) { return; }
    // Ours differs on purpose from setup.cs:11196-11201 [v2.10.3.15]: after a
    // band change in the stop's settle (console.cs:17533-17537 [v2.10.3.15]),
    // PWR is already this band's, so the setPower above may not scroll, and the
    // drive was last computed for the two-tone with the limit off. txMode 0 now,
    // as setTwoToneActive(false) ran first, so this drives PWR within the limit.
    if (m_savedPwrBandMoved && m_paProfileManager) {
        if (const PaProfile* profile = m_paProfileManager->activeProfile()) {
            Band band = m_slice
                ? m_slice->band()
                : Band::Band20m;
            if (m_txBand) {
                band = m_txBand();
            }
            (void)m_tx->setPowerUsingTargetDbm(
                *profile, band,
                /*bSetPower=*/true,
                /*bFromTune=*/false,
                /*bTwoTone=*/false,
                m_tx->hpsdrModel());
            if (!lifetime || !cycleCurrent(serial)) { return; }
        }
    }
    m_savedPwrValid = false;
    m_savedPwrBandMoved = false;
    m_tx->setBandPowerSaveHeld(TransmitModel::BandPowerSaveHolder::TwoTone, false);
}

void TwoToneController::transmitBandMoved(int newBandPower) noexcept
{
    m_savedPwr = newBandPower;
    m_savedPwrBandMoved = true;
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
bool TwoToneController::isLowerSidebandMode(DSPMode mode) noexcept
{
    // From Thetis setup.cs:11058 [v2.10.3.13]:
    //   ((mode == DSPMode.CWL) || (mode == DSPMode.DIGL) || (mode == DSPMode.LSB))
    return mode == DSPMode::LSB
        || mode == DSPMode::DIGL
        || mode == DSPMode::CWL;
}

DSPMode TwoToneController::currentTxMode() const
{
    if (m_slice) {
        return m_slice->dspMode();
    }
    // Default USB mirrors SliceModel::m_dspMode default.
    return DSPMode::USB;
}

} // namespace NereusSDR
