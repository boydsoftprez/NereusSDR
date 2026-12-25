// SPDX-License-Identifier: GPL-3.0-or-later
// Modification history (NereusSDR):
//   2026-12-23 - Bands, modes, NR and NB by number, SNB, AGC, squelch,
//                binaural, balance, CTUN and 100 kHz steps. Simo (IU3QEZ), AI-
//                assisted via Anthropic Claude Code.
//   2026-12-23 - Break-in, QSK, CW speed, APF, RIT, XIT, filter and CW mode
//                actions; isCwSetting. Simo (IU3QEZ), AI-assisted via Anthropic
//                Claude Code.
//   2026-11-05 - J.J. Boyd (KG4VCF), hot keys plan Task 1.
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-07 - J.J. Boyd (KG4VCF), hot keys: VOX on or off (vox.toggle).
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-08 - J.J. Boyd (KG4VCF), hot keys: on a Mac CW message 5 has no
//                default key, since Cmd+F5 is VoiceOver's.
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-16 - J.J. Boyd (KG4VCF), recording plan Task 13: eight voice
//                messages, Escape stops one, and F1 to F8 send the message
//                the transmit slice's mode calls for (msg.1 to msg.8).
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-12-07 - Simo (IU3QEZ), zero beat step 4: tune.zerobeat, no default key.
//                AI-assisted implementation via Anthropic Claude Code.
// no-port-check: NereusSDR-original.
#include "core/hotkeys/HotKeyActionList.h"

#include <QHash>

namespace NereusSDR {

namespace {

#ifdef Q_OS_MAC
// The CW message whose default, Cmd+F5, is macOS's VoiceOver key.
constexpr int kMacVoiceOverMessage = 5;
#endif

QList<HotKeyAction> buildActions()
{
    using G = HotKeyGesture;
    using S = HotKeyScope;

    const QString tuning = QStringLiteral("Tuning");
    const QString filter = QStringLiteral("Filter");
    const QString audio = QStringLiteral("Audio");
    const QString bandMode = QStringLiteral("Band and mode");
    const QString display = QStringLiteral("Display");
    const QString dsp = QStringLiteral("DSP");
    const QString transmit = QStringLiteral("Transmit");
    const QString cw = QStringLiteral("CW");
    const QString voice = QStringLiteral("Voice");
    const QString messages = QStringLiteral("Messages");

    QList<HotKeyAction> a;
    const auto add = [&a](const QString& id, const QString& name, const QString& group,
                          HotKeyGesture gesture, bool transmits, HotKeyScope scope,
                          const QStringList& keys) {
        a.append(HotKeyAction{id, name, group, gesture, transmits, scope, keys});
    };

    add(QStringLiteral("tune.up"), QStringLiteral("Tune up one step"), tuning, G::Turn, false, S::Slice, {QStringLiteral("Right")});
    add(QStringLiteral("tune.down"), QStringLiteral("Tune down one step"), tuning, G::Turn, false, S::Slice, {QStringLiteral("Left")});
    add(QStringLiteral("tune.up10"), QStringLiteral("Tune up ten steps"), tuning, G::Turn, false, S::Slice, {QStringLiteral("Shift+Right")});
    add(QStringLiteral("tune.down10"), QStringLiteral("Tune down ten steps"), tuning, G::Turn, false, S::Slice, {QStringLiteral("Shift+Left")});
    add(QStringLiteral("tune.up100k"), QStringLiteral("Tune up 100 kHz"), tuning, G::Press, false, S::Slice, {});
    add(QStringLiteral("tune.down100k"), QStringLiteral("Tune down 100 kHz"), tuning, G::Press, false, S::Slice, {});
    add(QStringLiteral("step.larger"), QStringLiteral("Tune step larger"), tuning, G::Press, false, S::Slice, {QStringLiteral("]")});
    add(QStringLiteral("step.smaller"), QStringLiteral("Tune step smaller"), tuning, G::Press, false, S::Slice, {QStringLiteral("[")});
    add(QStringLiteral("slice.lock"), QStringLiteral("Lock"), tuning, G::Press, false, S::Slice, {QStringLiteral("L")});
    add(QStringLiteral("tune.goto"), QStringLiteral("Go to frequency"), tuning, G::Press, false, S::Slice, {QStringLiteral("G")});
    // Zero beat: the container's 0 Beat button on the target slice. Thetis's
    // key is Alt+Z (console.cs:26578 `else if (e.Alt && !e.Control)`, :26702
    // `case Keys.Z` [v2.10.3.15]), but the Keyboard page's map has no Alt
    // layer, so it has no default key (IU3QEZ, 2026-12-07; for maintainer review),
    // as VOX.
    add(QStringLiteral("tune.zerobeat"), QStringLiteral("Zero beat"), tuning, G::Press, false, S::Slice, {});
    add(QStringLiteral("ctun.toggle"), QStringLiteral("CTUN on or off"), tuning, G::Press, false, S::Slice, {});
    add(QStringLiteral("slice.next"), QStringLiteral("Next slice"), tuning, G::Press, false, S::Window, {QStringLiteral("`")});

    add(QStringLiteral("filter.next"), QStringLiteral("Filter next"), filter, G::Press, false, S::Slice, {QStringLiteral("B")});
    add(QStringLiteral("filter.previous"), QStringLiteral("Filter previous"), filter, G::Press, false, S::Slice, {QStringLiteral("V")});
    // From here on, the actions Thetis's MIDI list has and this one lacked
    // (Midi2Cat.Data/CatCmdDb.cs [v2.10.3.15]) have no default key.
    add(QStringLiteral("filter.wider"), QStringLiteral("Filter wider"), filter, G::Press, false, S::Slice, {});
    add(QStringLiteral("filter.narrower"), QStringLiteral("Filter narrower"), filter, G::Press, false, S::Slice, {});
    add(QStringLiteral("filter.shift.up"), QStringLiteral("Filter shift up"), filter, G::Press, false, S::Slice, {});
    add(QStringLiteral("filter.shift.down"), QStringLiteral("Filter shift down"), filter, G::Press, false, S::Slice, {});
    add(QStringLiteral("filter.high.up"), QStringLiteral("Filter high edge up"), filter, G::Press, false, S::Slice, {});
    add(QStringLiteral("filter.high.down"), QStringLiteral("Filter high edge down"), filter, G::Press, false, S::Slice, {});
    add(QStringLiteral("filter.low.up"), QStringLiteral("Filter low edge up"), filter, G::Press, false, S::Slice, {});
    add(QStringLiteral("filter.low.down"), QStringLiteral("Filter low edge down"), filter, G::Press, false, S::Slice, {});

    add(QStringLiteral("volume.up"), QStringLiteral("Volume up"), audio, G::Turn, false, S::Slice, {QStringLiteral("Up"), QStringLiteral("Num++")});
    add(QStringLiteral("volume.down"), QStringLiteral("Volume down"), audio, G::Turn, false, S::Slice, {QStringLiteral("Down"), QStringLiteral("Num+-")});
    add(QStringLiteral("mute"), QStringLiteral("Mute"), audio, G::Press, false, S::Slice, {QStringLiteral("U"), QStringLiteral("Num+*")});
    add(QStringLiteral("binaural.toggle"), QStringLiteral("Binaural"), audio, G::Press, false, S::Slice, {});
    add(QStringLiteral("balance.right"), QStringLiteral("Balance right"), audio, G::Press, false, S::Slice, {});
    add(QStringLiteral("balance.left"), QStringLiteral("Balance left"), audio, G::Press, false, S::Slice, {});

    add(QStringLiteral("bandstack.next"), QStringLiteral("Band stack next"), bandMode, G::Press, false, S::Window, {QStringLiteral("M")});
    add(QStringLiteral("bandstack.previous"), QStringLiteral("Band stack previous"), bandMode, G::Press, false, S::Window, {QStringLiteral("N")});
    add(QStringLiteral("band.next"), QStringLiteral("Next band"), bandMode, G::Press, false, S::Slice, {QStringLiteral("J")});
    add(QStringLiteral("band.previous"), QStringLiteral("Previous band"), bandMode, G::Press, false, S::Slice, {QStringLiteral("H")});
    add(QStringLiteral("band.160m"), QStringLiteral("Band 160 m"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("band.80m"), QStringLiteral("Band 80 m"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("band.60m"), QStringLiteral("Band 60 m"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("band.40m"), QStringLiteral("Band 40 m"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("band.30m"), QStringLiteral("Band 30 m"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("band.20m"), QStringLiteral("Band 20 m"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("band.17m"), QStringLiteral("Band 17 m"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("band.15m"), QStringLiteral("Band 15 m"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("band.12m"), QStringLiteral("Band 12 m"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("band.10m"), QStringLiteral("Band 10 m"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("band.6m"), QStringLiteral("Band 6 m"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("band.2m"), QStringLiteral("Band 2 m"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("bandstack.add"), QStringLiteral("Add band stack entry"), bandMode, G::Press, false, S::Window, {QStringLiteral("Shift+M")});
    add(QStringLiteral("bandstack.panel"), QStringLiteral("Open band stack panel"), bandMode, G::Press, false, S::Window, {QStringLiteral("Shift+N")});
    add(QStringLiteral("mode.next"), QStringLiteral("Mode next"), bandMode, G::Press, false, S::Slice, {QStringLiteral("X")});
    add(QStringLiteral("mode.previous"), QStringLiteral("Mode previous"), bandMode, G::Press, false, S::Slice, {QStringLiteral("Z")});
    add(QStringLiteral("mode.lsb"), QStringLiteral("Mode LSB"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("mode.usb"), QStringLiteral("Mode USB"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("mode.am"), QStringLiteral("Mode AM"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("mode.sam"), QStringLiteral("Mode SAM"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("mode.dsb"), QStringLiteral("Mode DSB"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("mode.fm"), QStringLiteral("Mode FM"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("mode.digu"), QStringLiteral("Mode DIGU"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("mode.digl"), QStringLiteral("Mode DIGL"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("mode.drm"), QStringLiteral("Mode DRM"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("mode.cwl"), QStringLiteral("Mode CWL"), bandMode, G::Press, false, S::Slice, {});
    add(QStringLiteral("mode.cwu"), QStringLiteral("Mode CWU"), bandMode, G::Press, false, S::Slice, {});

    add(QStringLiteral("zoom.in"), QStringLiteral("Zoom in"), display, G::Press, false, S::Pan, {QStringLiteral("=")});
    add(QStringLiteral("zoom.out"), QStringLiteral("Zoom out"), display, G::Press, false, S::Pan, {QStringLiteral("-")});

    add(QStringLiteral("nr.toggle"), QStringLiteral("Noise reduction"), dsp, G::Press, false, S::Slice, {QStringLiteral("R")});
    add(QStringLiteral("nb.toggle"), QStringLiteral("Noise blanker"), dsp, G::Press, false, S::Slice, {QStringLiteral("E")});
    add(QStringLiteral("anf.toggle"), QStringLiteral("Auto notch"), dsp, G::Press, false, S::Slice, {QStringLiteral("A")});
    add(QStringLiteral("nr1.toggle"), QStringLiteral("Noise reduction NR1"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("nr2.toggle"), QStringLiteral("Noise reduction NR2"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("nr3.toggle"), QStringLiteral("Noise reduction NR3"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("nr4.toggle"), QStringLiteral("Noise reduction NR4"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("nb1.toggle"), QStringLiteral("Noise blanker NB1"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("nb2.toggle"), QStringLiteral("Noise blanker NB2"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("snb.toggle"), QStringLiteral("Spectral noise blanker"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("agc.auto"), QStringLiteral("AGC threshold automatic"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("agc.fixed"), QStringLiteral("AGC fixed"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("agc.long"), QStringLiteral("AGC long"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("agc.slow"), QStringLiteral("AGC slow"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("agc.medium"), QStringLiteral("AGC medium"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("agc.fast"), QStringLiteral("AGC fast"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("agc.threshold.up"), QStringLiteral("AGC threshold up"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("agc.threshold.down"), QStringLiteral("AGC threshold down"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("squelch.toggle"), QStringLiteral("Squelch on or off"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("squelch.up"), QStringLiteral("Squelch up"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("squelch.down"), QStringLiteral("Squelch down"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("rit.toggle"), QStringLiteral("RIT on or off"), dsp, G::Press, false, S::Slice, {QStringLiteral("I")});
    add(QStringLiteral("xit.toggle"), QStringLiteral("XIT on or off"), dsp, G::Press, false, S::Slice, {QStringLiteral("O")});
    add(QStringLiteral("rit.up"), QStringLiteral("RIT up"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("rit.down"), QStringLiteral("RIT down"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("rit.clear"), QStringLiteral("RIT clear"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("xit.up"), QStringLiteral("XIT up"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("xit.down"), QStringLiteral("XIT down"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("xit.clear"), QStringLiteral("XIT clear"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("apf.toggle"), QStringLiteral("CW peak filter on or off"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("apf.type.next"), QStringLiteral("CW peak filter type"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("apf.tune.up"), QStringLiteral("CW peak filter tune up"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("apf.tune.down"), QStringLiteral("CW peak filter tune down"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("apf.width.up"), QStringLiteral("CW peak filter wider"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("apf.width.down"), QStringLiteral("CW peak filter narrower"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("apf.gain.up"), QStringLiteral("CW peak filter gain up"), dsp, G::Press, false, S::Slice, {});
    add(QStringLiteral("apf.gain.down"), QStringLiteral("CW peak filter gain down"), dsp, G::Press, false, S::Slice, {});

    add(QStringLiteral("tx.hold"), QStringLiteral("Hold to talk"), transmit, G::Hold, true, S::TransmitSlice, {QStringLiteral("Space")});
    add(QStringLiteral("tx.mox"), QStringLiteral("MOX"), transmit, G::Press, true, S::TransmitSlice, {QStringLiteral("Ctrl+Shift+M")});
    add(QStringLiteral("tx.tune"), QStringLiteral("TUNE"), transmit, G::Press, true, S::TransmitSlice, {QStringLiteral("Ctrl+T")});
    add(QStringLiteral("tx.twotone"), QStringLiteral("Two-tone"), transmit, G::Press, true, S::TransmitSlice, {QStringLiteral("Ctrl+Shift+T")});
    // The TX applet's VOX button. It lets the voice key the radio, so it takes the
    // transmit rules. It has no default key.
    add(QStringLiteral("vox.toggle"), QStringLiteral("VOX on or off"), transmit, G::Press, true, S::TransmitSlice, {});

    for (int n = 1; n <= 8; ++n) {
        QStringList keys{QStringLiteral("Ctrl+F%1").arg(n)};
#ifdef Q_OS_MAC
        // macOS turns VoiceOver on or off with Cmd+F5 (Apple's VoiceOver guide,
        // "Turn VoiceOver on or off"), so on a Mac CW message 5 has no default key.
        if (n == kMacVoiceOverMessage) {
            keys.clear();
        }
#endif
        add(QStringLiteral("cw.msg%1").arg(n), QStringLiteral("CW message %1").arg(n), cw, G::Press, true,
            S::TransmitSlice, keys);
    }
    add(QStringLiteral("cw.stop"), QStringLiteral("Stop CW message"), cw, G::Press, false, S::TransmitSlice, {QStringLiteral("Ctrl+F10")});
    add(QStringLiteral("cw.dot"), QStringLiteral("CW dot"), cw, G::Hold, true, S::TransmitSlice, {QStringLiteral(",")});
    add(QStringLiteral("cw.dash"), QStringLiteral("CW dash"), cw, G::Hold, true, S::TransmitSlice, {QStringLiteral(".")});
    add(QStringLiteral("cw.straight"), QStringLiteral("CW straight key"), cw, G::Hold, true, S::TransmitSlice, {QStringLiteral("/")});
    // Break-in lets the paddle key the radio, so it takes the transmit rules, as
    // VOX does: a button, never a knob.
    add(QStringLiteral("cw.breakin"), QStringLiteral("CW break-in off or semi"), cw, G::Press, true, S::TransmitSlice, {});
    add(QStringLiteral("cw.qsk"), QStringLiteral("CW break-in semi or QSK"), cw, G::Press, true, S::TransmitSlice, {});
    add(QStringLiteral("cw.speed.up"), QStringLiteral("CW speed up"), cw, G::Press, false, S::TransmitSlice, {});
    add(QStringLiteral("cw.speed.down"), QStringLiteral("CW speed down"), cw, G::Press, false, S::TransmitSlice, {});

    // Design V8: M1 to M8. Ctrl+Shift+F5 is not the VoiceOver key (Cmd+F5), so
    // the Mac exception above does not reach it.
    for (int n = 1; n <= 8; ++n) {
        add(QStringLiteral("voice.msg%1").arg(n), QStringLiteral("Voice message %1").arg(n), voice, G::Press, true,
            S::TransmitSlice, {QStringLiteral("Ctrl+Shift+F%1").arg(n)});
    }
    // Design 6.6: Escape stops the message. The keyboard's usual rules still
    // apply, so Escape in a text field or an open popup keeps its meaning.
    add(QStringLiteral("voice.stop"), QStringLiteral("Stop voice message"), voice, G::Press, false, S::TransmitSlice,
        {QStringLiteral("Ctrl+Shift+F10"), QStringLiteral("Esc")});

    // Design V8: F1 to F8 send voice message n in a voice mode and CW message n
    // in CW, by the transmit slice's mode. Plain F5 is not the VoiceOver key
    // either, so every message keeps its default on a Mac.
    for (int n = 1; n <= 8; ++n) {
        add(QStringLiteral("msg.%1").arg(n), QStringLiteral("Message %1").arg(n), messages, G::Press, true,
            S::TransmitSlice, {QStringLiteral("F%1").arg(n)});
    }

    return a;
}

} // namespace

const QList<HotKeyAction>& HotKeyActionList::all()
{
    static const QList<HotKeyAction> kActions = buildActions();
    return kActions;
}

const HotKeyAction* HotKeyActionList::find(const QString& id)
{
    static const QHash<QString, const HotKeyAction*> kById = [] {
        QHash<QString, const HotKeyAction*> byId;
        for (const HotKeyAction& action : all()) {
            byId.insert(action.id, &action);
        }
        return byId;
    }();
    return kById.value(id, nullptr);
}

bool HotKeyActionList::isCwSetting(const QString& id)
{
    return id == QLatin1String("cw.breakin") || id == QLatin1String("cw.qsk")
        || id.startsWith(QLatin1String("cw.speed."));
}

} // namespace NereusSDR
