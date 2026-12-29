// SPDX-License-Identifier: GPL-3.0-or-later
// Modification history (NereusSDR):
//   2026-11-05 - J.J. Boyd (KG4VCF), hot keys plan Task 1.
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-07 - J.J. Boyd (KG4VCF), hot keys: VOX on or off (vox.toggle).
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-08 - J.J. Boyd (KG4VCF), hot keys: on a Mac CW message 5 has no
//                default key.
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-16 - J.J. Boyd (KG4VCF), recording plan Task 13: eight voice
//                messages, Escape, and F1 to F8 (msg.N).
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-12-07 - Simo (IU3QEZ), zero beat step 4: tune.zerobeat, no default key.
//                AI-assisted implementation via Anthropic Claude Code.
// no-port-check: NereusSDR-original test.
//
// The action list, chord text and bindings, against the plan's Action ids table
// and rebinding rules (R-HK-01, R-HK-12, R-HK-18).
#include <QtTest>

#include <QKeySequence>
#include <QSet>
#include <QSignalSpy>

#include "core/AppSettings.h"
#include "core/hotkeys/HotKeyActionList.h"
#include "core/hotkeys/HotKeyBindings.h"
#include "core/hotkeys/HotKeyChord.h"

using namespace NereusSDR;

namespace {

struct ExpectedAction {
    const char* id;
    const char* group;
    HotKeyGesture gesture;
    bool transmits;
    QStringList keys;
};

// The plan's Action ids table, written out by hand so the two must agree.
QList<ExpectedAction> expectedActions()
{
    using G = HotKeyGesture;
    QList<ExpectedAction> e = {
        {"tune.up", "Tuning", G::Turn, false, {"Right"}},
        {"tune.down", "Tuning", G::Turn, false, {"Left"}},
        {"tune.up10", "Tuning", G::Turn, false, {"Shift+Right"}},
        {"tune.down10", "Tuning", G::Turn, false, {"Shift+Left"}},
        {"tune.up100k", "Tuning", G::Press, false, {}},
        {"tune.down100k", "Tuning", G::Press, false, {}},
        {"step.larger", "Tuning", G::Press, false, {"]"}},
        {"step.smaller", "Tuning", G::Press, false, {"["}},
        {"slice.lock", "Tuning", G::Press, false, {"L"}},
        {"tune.goto", "Tuning", G::Press, false, {"G"}},
        {"tune.zerobeat", "Tuning", G::Press, false, {}},
        {"ctun.toggle", "Tuning", G::Press, false, {}},
        {"slice.next", "Tuning", G::Press, false, {"`"}},
        {"filter.next", "Filter", G::Press, false, {"B"}},
        {"filter.previous", "Filter", G::Press, false, {"V"}},
        {"filter.wider", "Filter", G::Press, false, {}},
        {"filter.narrower", "Filter", G::Press, false, {}},
        {"filter.shift.up", "Filter", G::Press, false, {}},
        {"filter.shift.down", "Filter", G::Press, false, {}},
        {"filter.high.up", "Filter", G::Press, false, {}},
        {"filter.high.down", "Filter", G::Press, false, {}},
        {"filter.low.up", "Filter", G::Press, false, {}},
        {"filter.low.down", "Filter", G::Press, false, {}},
        {"volume.up", "Audio", G::Turn, false, {"Up", "Num++"}},
        {"volume.down", "Audio", G::Turn, false, {"Down", "Num+-"}},
        {"mute", "Audio", G::Press, false, {"U", "Num+*"}},
        {"binaural.toggle", "Audio", G::Press, false, {}},
        {"balance.right", "Audio", G::Press, false, {}},
        {"balance.left", "Audio", G::Press, false, {}},
        {"bandstack.next", "Band and mode", G::Press, false, {"M"}},
        {"bandstack.previous", "Band and mode", G::Press, false, {"N"}},
        {"band.next", "Band and mode", G::Press, false, {"J"}},
        {"band.previous", "Band and mode", G::Press, false, {"H"}},
        {"band.160m", "Band and mode", G::Press, false, {}},
        {"band.80m", "Band and mode", G::Press, false, {}},
        {"band.60m", "Band and mode", G::Press, false, {}},
        {"band.40m", "Band and mode", G::Press, false, {}},
        {"band.30m", "Band and mode", G::Press, false, {}},
        {"band.20m", "Band and mode", G::Press, false, {}},
        {"band.17m", "Band and mode", G::Press, false, {}},
        {"band.15m", "Band and mode", G::Press, false, {}},
        {"band.12m", "Band and mode", G::Press, false, {}},
        {"band.10m", "Band and mode", G::Press, false, {}},
        {"band.6m", "Band and mode", G::Press, false, {}},
        {"band.2m", "Band and mode", G::Press, false, {}},
        {"bandstack.add", "Band and mode", G::Press, false, {"Shift+M"}},
        {"bandstack.panel", "Band and mode", G::Press, false, {"Shift+N"}},
        {"mode.next", "Band and mode", G::Press, false, {"X"}},
        {"mode.previous", "Band and mode", G::Press, false, {"Z"}},
        {"mode.lsb", "Band and mode", G::Press, false, {}},
        {"mode.usb", "Band and mode", G::Press, false, {}},
        {"mode.am", "Band and mode", G::Press, false, {}},
        {"mode.sam", "Band and mode", G::Press, false, {}},
        {"mode.dsb", "Band and mode", G::Press, false, {}},
        {"mode.fm", "Band and mode", G::Press, false, {}},
        {"mode.digu", "Band and mode", G::Press, false, {}},
        {"mode.digl", "Band and mode", G::Press, false, {}},
        {"mode.drm", "Band and mode", G::Press, false, {}},
        {"mode.cwl", "Band and mode", G::Press, false, {}},
        {"mode.cwu", "Band and mode", G::Press, false, {}},
        {"zoom.in", "Display", G::Press, false, {"="}},
        {"zoom.out", "Display", G::Press, false, {"-"}},
        {"nr.toggle", "DSP", G::Press, false, {"R"}},
        {"nb.toggle", "DSP", G::Press, false, {"E"}},
        {"anf.toggle", "DSP", G::Press, false, {"A"}},
        {"nr1.toggle", "DSP", G::Press, false, {}},
        {"nr2.toggle", "DSP", G::Press, false, {}},
        {"nr3.toggle", "DSP", G::Press, false, {}},
        {"nr4.toggle", "DSP", G::Press, false, {}},
        {"nb1.toggle", "DSP", G::Press, false, {}},
        {"nb2.toggle", "DSP", G::Press, false, {}},
        {"snb.toggle", "DSP", G::Press, false, {}},
        {"agc.auto", "DSP", G::Press, false, {}},
        {"agc.fixed", "DSP", G::Press, false, {}},
        {"agc.long", "DSP", G::Press, false, {}},
        {"agc.slow", "DSP", G::Press, false, {}},
        {"agc.medium", "DSP", G::Press, false, {}},
        {"agc.fast", "DSP", G::Press, false, {}},
        {"agc.threshold.up", "DSP", G::Press, false, {}},
        {"agc.threshold.down", "DSP", G::Press, false, {}},
        {"squelch.toggle", "DSP", G::Press, false, {}},
        {"squelch.up", "DSP", G::Press, false, {}},
        {"squelch.down", "DSP", G::Press, false, {}},
        {"rit.toggle", "DSP", G::Press, false, {"I"}},
        {"xit.toggle", "DSP", G::Press, false, {"O"}},
        {"rit.up", "DSP", G::Press, false, {}},
        {"rit.down", "DSP", G::Press, false, {}},
        {"rit.clear", "DSP", G::Press, false, {}},
        {"xit.up", "DSP", G::Press, false, {}},
        {"xit.down", "DSP", G::Press, false, {}},
        {"xit.clear", "DSP", G::Press, false, {}},
        {"apf.toggle", "DSP", G::Press, false, {}},
        {"apf.type.next", "DSP", G::Press, false, {}},
        {"apf.tune.up", "DSP", G::Press, false, {}},
        {"apf.tune.down", "DSP", G::Press, false, {}},
        {"apf.width.up", "DSP", G::Press, false, {}},
        {"apf.width.down", "DSP", G::Press, false, {}},
        {"apf.gain.up", "DSP", G::Press, false, {}},
        {"apf.gain.down", "DSP", G::Press, false, {}},
        {"tx.hold", "Transmit", G::Hold, true, {"Space"}},
        {"tx.mox", "Transmit", G::Press, true, {"Ctrl+Shift+M"}},
        {"tx.tune", "Transmit", G::Press, true, {"Ctrl+T"}},
        {"tx.twotone", "Transmit", G::Press, true, {"Ctrl+Shift+T"}},
        // JJ, 2026-11-07: VOX on or off, with no default key.
        {"vox.toggle", "Transmit", G::Press, true, {}},
        {"cw.msg1", "CW", G::Press, true, {"Ctrl+F1"}},
        {"cw.msg2", "CW", G::Press, true, {"Ctrl+F2"}},
        {"cw.msg3", "CW", G::Press, true, {"Ctrl+F3"}},
        {"cw.msg4", "CW", G::Press, true, {"Ctrl+F4"}},
#ifdef Q_OS_MAC
        // JJ, 2026-11-08: Cmd+F5 is macOS's VoiceOver key, so no default on a Mac.
        {"cw.msg5", "CW", G::Press, true, {}},
#else
        {"cw.msg5", "CW", G::Press, true, {"Ctrl+F5"}},
#endif
        {"cw.msg6", "CW", G::Press, true, {"Ctrl+F6"}},
        {"cw.msg7", "CW", G::Press, true, {"Ctrl+F7"}},
        {"cw.msg8", "CW", G::Press, true, {"Ctrl+F8"}},
        {"cw.stop", "CW", G::Press, false, {"Ctrl+F10"}},
        {"cw.dot", "CW", G::Hold, true, {","}},
        {"cw.dash", "CW", G::Hold, true, {"."}},
        {"cw.straight", "CW", G::Hold, true, {"/"}},
        {"cw.breakin", "CW", G::Press, true, {}},
        {"cw.qsk", "CW", G::Press, true, {}},
        {"cw.speed.up", "CW", G::Press, false, {}},
        {"cw.speed.down", "CW", G::Press, false, {}},
        {"voice.msg1", "Voice", G::Press, true, {"Ctrl+Shift+F1"}},
        {"voice.msg2", "Voice", G::Press, true, {"Ctrl+Shift+F2"}},
        {"voice.msg3", "Voice", G::Press, true, {"Ctrl+Shift+F3"}},
        {"voice.msg4", "Voice", G::Press, true, {"Ctrl+Shift+F4"}},
        // Recording plan Task 13 (design V8 and 6.6): M1 to M8, and Escape stops.
        {"voice.msg5", "Voice", G::Press, true, {"Ctrl+Shift+F5"}},
        {"voice.msg6", "Voice", G::Press, true, {"Ctrl+Shift+F6"}},
        {"voice.msg7", "Voice", G::Press, true, {"Ctrl+Shift+F7"}},
        {"voice.msg8", "Voice", G::Press, true, {"Ctrl+Shift+F8"}},
        {"voice.stop", "Voice", G::Press, false, {"Ctrl+Shift+F10", "Esc"}},
        {"msg.1", "Messages", G::Press, true, {"F1"}},
        {"msg.2", "Messages", G::Press, true, {"F2"}},
        {"msg.3", "Messages", G::Press, true, {"F3"}},
        {"msg.4", "Messages", G::Press, true, {"F4"}},
        {"msg.5", "Messages", G::Press, true, {"F5"}},
        {"msg.6", "Messages", G::Press, true, {"F6"}},
        {"msg.7", "Messages", G::Press, true, {"F7"}},
        {"msg.8", "Messages", G::Press, true, {"F8"}},
    };
    return e;
}

QStringList storedHotKeySettings()
{
    QStringList keys;
    const QStringList all = AppSettings::instance().allKeys();
    for (const QString& key : all) {
        if (key.startsWith(QLatin1String("HotKeys/"))) {
            keys.append(key);
        }
    }
    keys.sort();
    return keys;
}

} // namespace

class TstHotKeyBindings : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    void listMatchesThePlanTable()
    {
        const QList<ExpectedAction> expected = expectedActions();
        const QList<HotKeyAction>& actual = HotKeyActionList::all();
        QCOMPARE(actual.size(), 137);
        QCOMPARE(actual.size(), expected.size());
        for (int i = 0; i < expected.size(); ++i) {
            const ExpectedAction& e = expected.at(i);
            const HotKeyAction& a = actual.at(i);
            QCOMPARE(a.id, QString::fromLatin1(e.id));
            QCOMPARE(a.group, QString::fromLatin1(e.group));
            QCOMPARE(a.gesture, e.gesture);
            QCOMPARE(a.transmits, e.transmits);
            QCOMPARE(a.defaultKeys, e.keys);
            QVERIFY2(!a.name.isEmpty(), e.id);
            QCOMPARE(HotKeyActionList::find(a.id), &a);
        }
        QCOMPARE(HotKeyActionList::find(QStringLiteral("no.such")), nullptr);
    }

    void scopesFollowTheDesign()
    {
        const auto scopeOf = [](const char* id) {
            return HotKeyActionList::find(QString::fromLatin1(id))->scope;
        };
        QCOMPARE(scopeOf("tune.up"), HotKeyScope::Slice);
        QCOMPARE(scopeOf("volume.up"), HotKeyScope::Slice);
        QCOMPARE(scopeOf("band.next"), HotKeyScope::Slice);
        QCOMPARE(scopeOf("tx.hold"), HotKeyScope::TransmitSlice);
        QCOMPARE(scopeOf("cw.stop"), HotKeyScope::TransmitSlice);
        QCOMPARE(scopeOf("voice.msg1"), HotKeyScope::TransmitSlice);
        QCOMPARE(scopeOf("voice.stop"), HotKeyScope::TransmitSlice);
        QCOMPARE(scopeOf("msg.1"), HotKeyScope::TransmitSlice);
        QCOMPARE(scopeOf("zoom.in"), HotKeyScope::Pan);
        QCOMPARE(scopeOf("zoom.out"), HotKeyScope::Pan);
        QCOMPARE(scopeOf("slice.next"), HotKeyScope::Window);
        QCOMPARE(scopeOf("bandstack.panel"), HotKeyScope::Window);
    }

    void defaultsAreSharedByNoOneAndBreakNoRule()
    {
        QSet<QString> seen;
        for (const HotKeyAction& action : HotKeyActionList::all()) {
            for (const QString& key : action.defaultKeys) {
                QVERIFY2(!seen.contains(key), qPrintable(key));
                seen.insert(key);
                QVERIFY2(HotKeyBindings::reservedBy(key).isEmpty(), qPrintable(key));
                const auto chord = HotKeyChord::parse(key);
                QVERIFY2(chord.has_value(), qPrintable(key));
                QCOMPARE(chord->toString(), key);
            }
        }
    }

    void cwMessage5HasNoDefaultOnAMac()
    {
        // Only the default changes: a key the user saved still loads, and a
        // reset goes back to the platform's default.
        const HotKeyAction* const action = HotKeyActionList::find(QStringLiteral("cw.msg5"));
        QVERIFY(action != nullptr);
        HotKeyBindings b;
        b.load();
#ifdef Q_OS_MAC
        QVERIFY(action->defaultKeys.isEmpty());
        QVERIFY(b.keysFor(QStringLiteral("cw.msg5")).isEmpty());
        QCOMPARE(b.actionForChord("Ctrl+F5"), QString());
#else
        QCOMPARE(action->defaultKeys, QStringList{QStringLiteral("Ctrl+F5")});
        QCOMPARE(b.actionForChord("Ctrl+F5"), QStringLiteral("cw.msg5"));
#endif
        AppSettings::instance().setValue(QStringLiteral("HotKeys/Binding/cw.msg5"), QStringLiteral("Ctrl+F5"));
        HotKeyBindings saved;
        saved.load();
        QCOMPARE(saved.keysFor(QStringLiteral("cw.msg5")), QStringList{QStringLiteral("Ctrl+F5")});
        saved.resetToDefault(QStringLiteral("cw.msg5"));
        QCOMPARE(saved.keysFor(QStringLiteral("cw.msg5")), action->defaultKeys);
    }

    void freshSettingsUseTheDefaults()
    {
        HotKeyBindings b;
        b.load();
        QCOMPARE(b.actionForChord("Right"), QStringLiteral("tune.up"));
        QCOMPARE(b.actionForChord("Num++"), QStringLiteral("volume.up"));
        QCOMPARE(b.actionForChord("Up"), QStringLiteral("volume.up"));
        QCOMPARE(b.actionForChord("Ctrl+T"), QStringLiteral("tx.tune"));
        QCOMPARE(b.actionForChord("Ctrl+F8"), QStringLiteral("cw.msg8"));
        QCOMPARE(b.actionForChord("/"), QStringLiteral("cw.straight"));
        QCOMPARE(b.actionForChord("F3"), QStringLiteral("msg.3"));
        QCOMPARE(b.actionForChord("Ctrl+Shift+F7"), QStringLiteral("voice.msg7"));
        QCOMPARE(b.actionForChord("Ctrl+F3"), QStringLiteral("cw.msg3"));
        QCOMPARE(b.actionForChord("Escape"), QStringLiteral("voice.stop"));
        QCOMPARE(b.actionForChord("Esc"), QStringLiteral("voice.stop"));
        QCOMPARE(b.actionForChord("Ctrl+Shift+F10"), QStringLiteral("voice.stop"));
        // Plain F5 and Ctrl+Shift+F5 are not VoiceOver's Cmd+F5: a Mac keeps them.
        QCOMPARE(b.actionForChord("F5"), QStringLiteral("msg.5"));
        QCOMPARE(b.actionForChord("Ctrl+Shift+F5"), QStringLiteral("voice.msg5"));
        QCOMPARE(b.actionForChord("Ctrl+Y"), QString());
        QCOMPARE(b.actionForChord("not a key"), QString());
        QVERIFY(b.enabled());
        QVERIFY(b.pinFor("tune.up").isNull());
    }

    void usableBeforeLoad()
    {
        HotKeyBindings b;
        QCOMPARE(b.actionForChord("Right"), QStringLiteral("tune.up"));
    }

    void chordParsing_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("canonical");  // empty means refused

        QTest::newRow("modifier order") << "Shift+Ctrl+T" << "Ctrl+Shift+T";
        QTest::newRow("all modifiers") << "Num+Meta+Alt+Shift+Ctrl+F1" << "Ctrl+Shift+Alt+Meta+Num+F1";
        QTest::newRow("Qt order") << "Ctrl+Alt+Shift+X" << "Ctrl+Shift+Alt+X";
        QTest::newRow("case") << "ctrl+t" << "Ctrl+T";
        QTest::newRow("named key case") << "shift+PGUP" << "Shift+PgUp";
        QTest::newRow("escape's full name") << "Escape" << "Esc";
        QTest::newRow("escape's full name, any case") << "ctrl+ESCAPE" << "Ctrl+Esc";
        QTest::newRow("keypad plus") << "Num++" << "Num++";
        QTest::newRow("keypad minus") << "Num+-" << "Num+-";
        QTest::newRow("keypad star") << "Num+*" << "Num+*";
        QTest::newRow("plus key") << "+" << "+";
        QTest::newRow("ctrl plus") << "Ctrl++" << "Ctrl++";
        QTest::newRow("comma") << "Ctrl+," << "Ctrl+,";
        QTest::newRow("backtick") << "`" << "`";
        QTest::newRow("F35") << "F35" << "F35";
        QTest::newRow("empty") << "" << "";
        QTest::newRow("no key") << "Ctrl+" << "";
        QTest::newRow("only a modifier") << "Ctrl" << "";
        QTest::newRow("keypad no key") << "Num+" << "";
        QTest::newRow("modifier twice") << "Ctrl+Ctrl+T" << "";
        QTest::newRow("two keys") << "Ctrl+T+Y" << "";
        QTest::newRow("unknown key") << "Banana" << "";
        QTest::newRow("unknown modifier") << "Hyper+T" << "";
        QTest::newRow("double plus") << "++" << "";
        QTest::newRow("literal space") << " " << "";
        QTest::newRow("F0") << "F0" << "";
        QTest::newRow("F36") << "F36" << "";
        QTest::newRow("spaces") << "Ctrl + T" << "";
    }

    void chordParsing()
    {
        QFETCH(QString, text);
        QFETCH(QString, canonical);
        const std::optional<HotKeyChord> chord = HotKeyChord::parse(text);
        if (canonical.isEmpty()) {
            QVERIFY(!chord.has_value());
        } else {
            QVERIFY(chord.has_value());
            QCOMPARE(chord->toString(), canonical);
        }
    }

    void chordClassification()
    {
        QVERIFY(HotKeyChord::parse("T")->hasNoModifier());
        QVERIFY(!HotKeyChord::parse("Shift+T")->hasNoModifier());
        QVERIFY(!HotKeyChord::parse("Num+5")->hasNoModifier());
        for (const char* key : {"T", "7", "Left", "Right", "Up", "Down"}) {
            QVERIFY2(HotKeyChord::parse(key)->isLetterOrNumberOrArrow(), key);
        }
        for (const char* key : {",", ";", "Space", "F1", "`", "Home"}) {
            QVERIFY2(!HotKeyChord::parse(key)->isLetterOrNumberOrArrow(), key);
        }
        QCOMPARE(*HotKeyChord::parse("Shift+Ctrl+T"), *HotKeyChord::parse("Ctrl+Shift+T"));
        QVERIFY(!(*HotKeyChord::parse("Ctrl+T") == *HotKeyChord::parse("Ctrl+Y")));
    }

    // Core code holds chords as text, so this is where the text is held against
    // Qt's own: every name parse() knows must be one QKeySequence reads and
    // writes, and whatever QKeySequence writes must parse to the same chord.
    void chordTextAgreesWithQt()
    {
        QStringList texts = {
            "Esc", "Tab", "Backtab", "Backspace", "Return", "Enter", "Ins", "Del", "Pause", "Print", "SysReq",
            "Home", "End", "Left", "Up", "Right", "Down", "PgUp", "PgDown", "CapsLock", "NumLock", "ScrollLock",
            "Menu", "Help", "Space", "F1", "F35", "Ctrl+Shift+Alt+Meta+Num+Q",
        };
        for (const HotKeyAction& action : HotKeyActionList::all()) {
            texts += action.defaultKeys;
        }
        for (const QString& text : std::as_const(texts)) {
            const QKeySequence sequence = QKeySequence::fromString(text, QKeySequence::PortableText);
            QVERIFY2(sequence.count() == 1, qPrintable(text));
            const QString fromQt = sequence.toString(QKeySequence::PortableText);
            const std::optional<HotKeyChord> chord = HotKeyChord::parse(fromQt);
            QVERIFY2(chord.has_value(), qPrintable(fromQt));
            QCOMPARE(chord->toString(), text);
        }
    }

    void transmitActionsRefusePlainKeys_data()
    {
        QTest::addColumn<QString>("id");
        QTest::addColumn<QString>("key");
        QTest::newRow("mox letter") << "tx.mox" << "T";
        QTest::newRow("hold number") << "tx.hold" << "7";
        QTest::newRow("cw arrow") << "cw.msg1" << "Left";
        QTest::newRow("voice letter") << "voice.msg1" << "Q";
        QTest::newRow("cw stop is in the CW group") << "cw.stop" << "S";
        QTest::newRow("voice stop is in the Voice group") << "voice.stop" << "S";
        QTest::newRow("message letter") << "msg.3" << "Q";
        QTest::newRow("keypad number is still a plain number") << "tx.mox" << "Num+5";
    }

    void transmitActionsRefusePlainKeys()
    {
        QFETCH(QString, id);
        QFETCH(QString, key);
        HotKeyBindings b;
        const QStringList before = b.keysFor(id);
        const HotKeyBindOutcome outcome = b.bind(id, key, false);
        QCOMPARE(outcome.result, HotKeyBindResult::RefusedTransmitPlainKey);
        QVERIFY(!outcome.reason.isEmpty());
        QCOMPARE(b.keysFor(id), before);
    }

    void latchedActionsRefuseSpace()
    {
        for (const char* id : {"tx.mox", "tx.tune", "tx.twotone"}) {
            HotKeyBindings b;
            const HotKeyBindOutcome outcome = b.bind(QString::fromLatin1(id), "Space", false);
            QCOMPARE(outcome.result, HotKeyBindResult::RefusedLatchedOnSpace);
            QVERIFY(!outcome.reason.isEmpty());
        }
    }

    void transmitActionsTakeOtherKeys()
    {
        HotKeyBindings b;
        QCOMPARE(b.bind("cw.dot", ",", false).result, HotKeyBindResult::Bound);
        QCOMPARE(b.bind("tx.mox", "Ctrl+Y", false).result, HotKeyBindResult::Bound);
        QCOMPARE(b.bind("cw.dash", ";", false).result, HotKeyBindResult::Bound);
        QCOMPARE(b.actionForChord("Ctrl+Y"), QStringLiteral("tx.mox"));
        QCOMPARE(b.actionForChord(";"), QStringLiteral("cw.dash"));
    }

    void reservedKeysNameTheMenuItem_data()
    {
        QTest::addColumn<QString>("chord");
        QTest::addColumn<QString>("item");
        QTest::newRow("comma") << "Ctrl+," << "Settings";
        QTest::newRow("Q") << "Ctrl+Q" << "Quit";
        QTest::newRow("K") << "Ctrl+K" << "Connect";
        QTest::newRow("L") << "Ctrl+L" << "Pan Layout";
        QTest::newRow("R") << "Ctrl+R" << "Add slice on active pan";
        QTest::newRow("M") << "Ctrl+M" << "Minimal Mode";
        QTest::newRow("X") << "Ctrl+X" << "CWX";
        for (int n = 1; n <= 9; ++n) {
            const QByteArray tag = QByteArray::number(n);
            QTest::newRow(tag.constData()) << QStringLiteral("Ctrl+%1").arg(n) << QStringLiteral("Profile %1").arg(n);
        }
        QTest::newRow("shift A") << "Ctrl+Shift+A" << "Arrange Workspace";
        QTest::newRow("shift S") << "Ctrl+Shift+S" << "Spot Hub";
        QTest::newRow("shift R") << "Ctrl+Shift+R" << "FreeDV Reporter";
        QTest::newRow("shift D") << "Ctrl+Shift+D" << "Diversity";
        QTest::newRow("shift K") << "Ctrl+Shift+K" << "Disconnect";
        QTest::newRow("shift N") << "Ctrl+Shift+N" << "TNF";
        QTest::newRow("shift X") << "Ctrl+Shift+X" << "Clear Spots";
        QTest::newRow("any modifier order") << "Shift+Ctrl+X" << "Clear Spots";
    }

    void reservedKeysNameTheMenuItem()
    {
        QFETCH(QString, chord);
        QFETCH(QString, item);
        QCOMPARE(HotKeyBindings::reservedBy(chord), item);
        HotKeyBindings b;
        const HotKeyBindOutcome outcome = b.bind("mute", chord, false);
        QCOMPARE(outcome.result, HotKeyBindResult::RefusedReserved);
        QVERIFY2(outcome.reason.contains(item), qPrintable(outcome.reason));
        QCOMPARE(b.keysFor("mute"), (QStringList{"U", "Num+*"}));
    }

    void unreservedKeysAreNotReserved()
    {
        QCOMPARE(HotKeyBindings::reservedBy("Ctrl+T"), QString());
        QCOMPARE(HotKeyBindings::reservedBy("Ctrl+0"), QString());
        QCOMPARE(HotKeyBindings::reservedBy("Q"), QString());
        QCOMPARE(HotKeyBindings::reservedBy("rubbish key"), QString());
    }

    void conflictChangesNothingUntilReplaced()
    {
        HotKeyBindings b;
        QSignalSpy changed(&b, &HotKeyBindings::bindingsChanged);

        const HotKeyBindOutcome refused = b.bind("mute", "B", false);
        QCOMPARE(refused.result, HotKeyBindResult::Conflict);
        QCOMPARE(refused.conflictId, QStringLiteral("filter.next"));
        QVERIFY(!refused.reason.isEmpty());
        QCOMPARE(b.keysFor("mute"), (QStringList{"U", "Num+*"}));
        QCOMPARE(b.keysFor("filter.next"), QStringList{"B"});
        QCOMPARE(changed.count(), 0);

        const HotKeyBindOutcome bound = b.bind("mute", "B", true);
        QCOMPARE(bound.result, HotKeyBindResult::Bound);
        QVERIFY(bound.reason.isEmpty());
        QCOMPARE(b.keysFor("mute"), QStringList{"B"});
        QVERIFY(b.keysFor("filter.next").isEmpty());
        QCOMPARE(b.actionForChord("B"), QStringLiteral("mute"));
        QCOMPARE(b.actionForChord("U"), QString());
        QCOMPARE(changed.count(), 1);
    }

    void replaceTakesOnlyTheOneKey()
    {
        HotKeyBindings b;
        QCOMPARE(b.bind("mute", "Up", true).result, HotKeyBindResult::Bound);
        QCOMPARE(b.keysFor("volume.up"), QStringList{"Num++"});
    }

    void rebindingAnOwnKeyIsNoConflict()
    {
        HotKeyBindings b;
        QCOMPARE(b.bind("mute", "U", false).result, HotKeyBindResult::Bound);
        QCOMPARE(b.keysFor("mute"), QStringList{"U"});
    }

    void invalidBindsAreRefused()
    {
        HotKeyBindings b;
        QCOMPARE(b.bind("no.such", "Ctrl+Y", false).result, HotKeyBindResult::RefusedInvalid);
        QCOMPARE(b.bind("mute", "Ctrl+", false).result, HotKeyBindResult::RefusedInvalid);
        QCOMPARE(b.keysFor("mute"), (QStringList{"U", "Num+*"}));
    }

    void clearKeyTakesOnlyThatKey()
    {
        HotKeyBindings b;
        QSignalSpy spy(&b, &HotKeyBindings::bindingsChanged);
        b.setPin("volume.up", QLatin1Char('B'));
        spy.clear();
        b.clearKey("volume.up", "Up");
        QCOMPARE(b.keysFor("volume.up"), QStringList{"Num++"});
        QVERIFY(b.actionForChord("Up").isEmpty());
        QCOMPARE(b.actionForChord("Num++"), QString("volume.up"));
        QCOMPARE(b.pinFor("volume.up"), QLatin1Char('B'));
        QCOMPARE(spy.size(), 1);

        // A key it doesn't have, an action or a chord that doesn't exist: nothing.
        b.clearKey("volume.up", "Up");
        b.clearKey("volume.up", "L");
        b.clearKey("no.such.action", "Num++");
        b.clearKey("volume.up", "not a key");
        QCOMPARE(b.keysFor("volume.up"), QStringList{"Num++"});
        QCOMPARE(spy.size(), 1);

        // Any spelling of the chord.
        b.clearKey("volume.up", "num++");
        QVERIFY(b.keysFor("volume.up").isEmpty());
    }

    void aStrayPressSaysWhatItWouldDo()
    {
        HotKeyBindings b;
        QCOMPARE(b.bind("cw.stop", "Q", false).reason,
                 QString("Q is a plain key, so a stray press would stop the message. "
                         "Use Space, a function key or a combination."));
        QCOMPARE(b.bind("voice.stop", "Q", false).reason,
                 QString("Q is a plain key, so a stray press would stop the message. "
                         "Use Space, a function key or a combination."));
        QCOMPARE(b.bind("tx.hold", "Q", false).reason,
                 QString("Q is a plain key, so a stray press would transmit. "
                         "Use Space, a function key or a combination."));
        QCOMPARE(b.bind("cw.msg1", "Q", false).reason,
                 QString("Q is a plain key, so a stray press would transmit. "
                         "Use Space, a function key or a combination."));
    }

    void clearAndReset()
    {
        HotKeyBindings b;
        b.clear("mute");
        QVERIFY(b.keysFor("mute").isEmpty());
        QCOMPARE(b.actionForChord("U"), QString());

        b.resetToDefault("mute");
        QCOMPARE(b.keysFor("mute"), (QStringList{"U", "Num+*"}));

        QCOMPARE(b.bind("mute", "B", true).result, HotKeyBindResult::Bound);
        b.resetToDefault("filter.next");
        QCOMPARE(b.actionForChord("B"), QStringLiteral("filter.next"));
        QVERIFY(b.keysFor("mute").isEmpty());

        b.setPin("mute", QLatin1Char('B'));
        b.setEnabled(false);
        b.resetAll();
        QCOMPARE(b.keysFor("mute"), (QStringList{"U", "Num+*"}));
        QVERIFY(b.pinFor("mute").isNull());
        QVERIFY(!b.enabled());
    }

    void pins()
    {
        HotKeyBindings b;
        b.setPin("tune.up", QLatin1Char('b'));
        QCOMPARE(b.pinFor("tune.up"), QLatin1Char('B'));
        b.setPin("tune.up", QChar());
        QVERIFY(b.pinFor("tune.up").isNull());

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Pin that is not allowed"));
        b.setPin("tune.up", QLatin1Char('E'));
        QVERIFY(b.pinFor("tune.up").isNull());

        // A transmit action uses the transmit slice; it can't be pinned.
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Pin that is not allowed"));
        b.setPin("tx.mox", QLatin1Char('A'));
        QVERIFY(b.pinFor("tx.mox").isNull());
    }

    void enabledSignalsOnlyOnChange()
    {
        HotKeyBindings b;
        QSignalSpy spy(&b, &HotKeyBindings::enabledChanged);
        b.setEnabled(true);
        QCOMPARE(spy.count(), 0);
        b.setEnabled(false);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toBool(), false);
    }

    void saveStoresOnlyWhatDiffers()
    {
        HotKeyBindings first;
        first.save();
        QVERIFY(storedHotKeySettings().isEmpty());

        QCOMPARE(first.bind("mute", "B", true).result, HotKeyBindResult::Bound);
        first.clear("zoom.in");
        first.setPin("tune.up", QLatin1Char('C'));
        first.setEnabled(false);
        first.save();

        QCOMPARE(storedHotKeySettings(),
                 (QStringList{"HotKeys/Binding/filter.next", "HotKeys/Binding/mute", "HotKeys/Binding/zoom.in",
                              "HotKeys/Enabled", "HotKeys/Pin/tune.up"}));
        AppSettings& s = AppSettings::instance();
        QCOMPARE(s.value("HotKeys/Binding/mute").toString(), QStringLiteral("B"));
        QCOMPARE(s.value("HotKeys/Binding/filter.next").toString(), QString());
        QCOMPARE(s.value("HotKeys/Enabled").toString(), QStringLiteral("False"));
        QCOMPARE(s.value("HotKeys/Pin/tune.up").toString(), QStringLiteral("C"));

        HotKeyBindings second;
        second.load();
        QCOMPARE(second.exportText(), first.exportText());
        QVERIFY(!second.enabled());
        QCOMPARE(second.pinFor("tune.up"), QLatin1Char('C'));
        QVERIFY(second.keysFor("zoom.in").isEmpty());
        QVERIFY(second.keysFor("filter.next").isEmpty());
        // Everything else was never stored, so it follows the table.
        QCOMPARE(second.keysFor("tx.mox"), QStringList{"Ctrl+Shift+M"});

        // Putting it all back leaves nothing stored.
        second.resetAll();
        second.setEnabled(true);
        second.save();
        QVERIFY(storedHotKeySettings().isEmpty());
    }

    // Keys saved by the last release load as they were beside the actions
    // added since, and those start with no key.
    void keysSavedBeforeTheNewActionsLoadUnchanged()
    {
        AppSettings& s = AppSettings::instance();
        s.setValue("HotKeys/Binding/band.next", "Ctrl+Y");
        s.setValue("HotKeys/Binding/zoom.in", "");
        s.setValue("HotKeys/Pin/tune.up", "C");
        HotKeyBindings b;
        b.load();
        QCOMPARE(b.keysFor("band.next"), QStringList{"Ctrl+Y"});
        QVERIFY(b.keysFor("zoom.in").isEmpty());
        QCOMPARE(b.pinFor("tune.up"), QLatin1Char('C'));
        for (const char* added : {"cw.breakin", "cw.qsk", "apf.toggle", "band.80m", "mode.usb"}) {
            QVERIFY2(HotKeyActionList::find(QLatin1String(added)) != nullptr, added);
            QVERIFY2(b.keysFor(QLatin1String(added)).isEmpty(), added);
        }
        b.save();
        QCOMPARE(storedHotKeySettings(),
                 (QStringList{"HotKeys/Binding/band.next", "HotKeys/Binding/zoom.in", "HotKeys/Pin/tune.up"}));
    }

    void changedDefaultYieldsToASavedKey()
    {
        // A saved key on a default another action holds, the shape a later
        // change to the defaults leaves: the saved key stands, and the action
        // with no saved value keeps the rest of its defaults.
        AppSettings::instance().setValue("HotKeys/Binding/mute", "Num++");
        HotKeyBindings b;
        b.load();
        QCOMPARE(b.actionForChord("Num++"), QStringLiteral("mute"));
        QCOMPARE(b.keysFor("volume.up"), QStringList{"Up"});
    }

    void unknownSettingsAreDropped()
    {
        AppSettings& s = AppSettings::instance();
        s.setValue("HotKeys/Binding/gone.action", "Ctrl+Y");
        s.setValue("HotKeys/Pin/gone.action", "A");
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("unknown action.*HotKeys/Binding/gone.action"));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("unknown action.*HotKeys/Pin/gone.action"));
        HotKeyBindings b;
        b.load();
        QCOMPARE(b.actionForChord("Ctrl+Y"), QString());
        QVERIFY(!s.contains("HotKeys/Binding/gone.action"));
        QVERIFY(!s.contains("HotKeys/Pin/gone.action"));
    }

    void savedKeysBreakingARuleAreDropped()
    {
        AppSettings& s = AppSettings::instance();
        s.setValue("HotKeys/Binding/tx.mox", "T");
        s.setValue("HotKeys/Pin/tx.tune", "A");
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("saved key that is not allowed"));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("saved pin that is not allowed"));
        HotKeyBindings b;
        b.load();
        QCOMPARE(b.actionForChord("T"), QString());
        QVERIFY(b.pinFor("tx.tune").isNull());
    }

    void exportFormat()
    {
        HotKeyBindings b;
        b.setPin("tune.up", QLatin1Char('D'));
        const QStringList lines = b.exportText().split('\n', Qt::SkipEmptyParts);
        QCOMPARE(lines.size(), 138);
        QCOMPARE(lines.at(0), QStringLiteral("# NereusSDR shortcuts 1"));
        QCOMPARE(lines.at(1), QStringLiteral("tune.up\tRight\tD"));
        QVERIFY(lines.contains(QStringLiteral("volume.up\tUp Num++\t")));
        QVERIFY(lines.contains(QStringLiteral("cw.dot\t,\t")));
        QVERIFY(lines.contains(QStringLiteral("tx.hold\tSpace\t")));
        QVERIFY(lines.contains(QStringLiteral("vox.toggle\t\t")));
        QVERIFY(lines.contains(QStringLiteral("voice.stop\tCtrl+Shift+F10 Esc\t")));
        QVERIFY(lines.contains(QStringLiteral("msg.3\tF3\t")));
    }

    void importRestoresAnExport()
    {
        HotKeyBindings source;
        QCOMPARE(source.bind("mute", "B", true).result, HotKeyBindResult::Bound);
        QCOMPARE(source.bind("filter.previous", "Ctrl+,", false).result, HotKeyBindResult::RefusedReserved);
        QCOMPARE(source.bind("filter.previous", "Shift+,", false).result, HotKeyBindResult::Bound);
        QCOMPARE(source.bind("slice.lock", "Shift+Space", false).result, HotKeyBindResult::Bound);
        source.clear("zoom.in");
        source.setPin("tune.down", QLatin1Char('A'));
        const QString text = source.exportText();

        HotKeyBindings target;
        QSignalSpy changed(&target, &HotKeyBindings::bindingsChanged);
        QCOMPARE(target.importText(text), QStringList());
        QCOMPARE(changed.count(), 1);
        QCOMPARE(target.exportText(), text);
        QCOMPARE(target.actionForChord("Shift+,"), QStringLiteral("filter.previous"));
        QCOMPARE(target.actionForChord("Shift+Space"), QStringLiteral("slice.lock"));
        QCOMPARE(target.actionForChord("B"), QStringLiteral("mute"));
        QCOMPARE(target.pinFor("tune.down"), QLatin1Char('A'));
    }

    void importOrderDoesNotMatter()
    {
        // Two actions swap keys; each line names a key the other holds right now.
        HotKeyBindings b;
        const QStringList skipped = b.importText(QStringLiteral("filter.next\tV\t\nfilter.previous\tB\t\n"));
        QCOMPARE(skipped, QStringList());
        QCOMPARE(b.actionForChord("V"), QStringLiteral("filter.next"));
        QCOMPARE(b.actionForChord("B"), QStringLiteral("filter.previous"));
    }

    void importSkipsBadLinesAndAppliesGoodOnes()
    {
        HotKeyBindings b;
        const QStringList skipped = b.importText(QStringLiteral("# NereusSDR shortcuts 1\r\n"
                                                                "gone.action\tCtrl+Y\t\r\n"
                                                                "tx.mox\tT\t\r\n"
                                                                "\r\n"
                                                                "mute\tShift+U\t\r\n"));
        QCOMPARE(skipped.size(), 2);
        QVERIFY2(skipped.at(0).contains("gone.action") && skipped.at(0).contains("no action"),
                 qPrintable(skipped.at(0)));
        QVERIFY2(skipped.at(1).contains("tx.mox") && skipped.at(1).contains("plain key"),
                 qPrintable(skipped.at(1)));
        QCOMPARE(b.keysFor("mute"), QStringList{"Shift+U"});
        QCOMPARE(b.keysFor("tx.mox"), QStringList{"Ctrl+Shift+M"});
    }

    void importRefusesEachKindOfBadLine()
    {
        HotKeyBindings b;
        const QString before = b.exportText();
        const QStringList skipped = b.importText(QStringLiteral("just some words\n"
                                                                "mute\tNot+A+Key\t\n"
                                                                "mute\tShift+U\tE\n"
                                                                "tx.mox\tCtrl+Y\tA\n"
                                                                "mute\tCtrl+Q\t\n"
                                                                "tx.tune\tSpace\t\n"));
        QCOMPARE(skipped.size(), 6);
        QCOMPARE(b.exportText(), before);

        const QStringList twice = b.importText(QStringLiteral("mute\tShift+U\t\nmute\tShift+Y\t\n"
                                                              "zoom.in\tShift+U\t\n"));
        QCOMPARE(twice.size(), 2);
        QCOMPARE(b.keysFor("mute"), QStringList{"Shift+U"});
        QCOMPARE(b.keysFor("zoom.in"), QStringList{"="});
    }

    void importTakesAKeyFromAnActionItDoesNotList()
    {
        HotKeyBindings b;
        QCOMPARE(b.importText(QStringLiteral("mute\tB\t\n")), QStringList());
        QCOMPARE(b.actionForChord("B"), QStringLiteral("mute"));
        QVERIFY(b.keysFor("filter.next").isEmpty());
    }
};

QTEST_GUILESS_MAIN(TstHotKeyBindings)
#include "tst_hot_key_bindings.moc"
