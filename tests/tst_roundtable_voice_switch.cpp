// no-port-check: NereusSDR-original.
// =================================================================
// tests/tst_roundtable_voice_switch.cpp  (NereusSDR)
// =================================================================
//
// The names of the digital voice modes in Roundtable and the rule behind the
// Switch button (digital voice design 8.2 and 8.3, R-DV-12 and R-DV-13): every
// talker's mode against every mode and receive choice of the slice, then every
// reason the button is gray.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31 - New for NereusSDR by J.J. Boyd (KG4VCF), with AI-assisted
//                implementation via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include "models/roundtable/VoiceSwitch.h"

using namespace NereusSDR;

namespace {

constexpr qint64 kHz = 14225000;

// W1TLK talks in NORA V2 on the frequency of slice A, which is in USB.
VoiceSwitchInput noraTalker()
{
    VoiceSwitchInput input;
    input.otherTalking = true;
    input.talker = QStringLiteral("W1TLK");
    input.voice = QStringLiteral("NORAV2");
    input.family = QStringLiteral("fdvu");
    input.talkerHz = kHz;
    input.hasSlice = true;
    input.sliceName = QStringLiteral("A");
    input.sliceMode = DSPMode::USB;
    input.sliceHz = kHz;
    return input;
}

} // namespace

class TestRoundtableVoiceSwitch : public QObject {
    Q_OBJECT

private slots:
    void names()
    {
        QCOMPARE(voiceDisplayName(QStringLiteral("NORAV2")), QStringLiteral("NORA V2"));
        QCOMPARE(voiceDisplayName(QStringLiteral("PACEV1")), QStringLiteral("PACE V1"));
        QCOMPARE(voiceDisplayName(QStringLiteral("MONDRIAN1")), QStringLiteral("MONDRIAN"));
        QCOMPARE(voiceDisplayName(QStringLiteral("RADEV2")), QStringLiteral("RADE V2"));
        QCOMPARE(voiceDisplayName(QStringLiteral("RADEV1")), QStringLiteral("RADE V1"));
        // Whatever else another station sends is never shown.
        for (const char* other : {"", "NORAV3", "norav2", "NORA V2", "FreeDV", "<b>NORAV2</b>"}) {
            QCOMPARE(voiceDisplayName(QString::fromLatin1(other)), QStringLiteral("FreeDV"));
            QVERIFY(knownVoiceName(QString::fromLatin1(other), QStringLiteral("fdvu")).isEmpty());
        }
        QCOMPARE(voiceDisplayOrder(),
                 (QStringList{QStringLiteral("NORA V2"), QStringLiteral("PACE V1"), QStringLiteral("MONDRIAN"),
                              QStringLiteral("RADE V2"), QStringLiteral("RADE V1"), QStringLiteral("FreeDV")}));
    }

    // NORA V2, PACE V1 and MONDRIAN have no lower sideband form; only digital
    // voice frequencies have modes.
    void aNameThatCannotBeOnThatFrequencyIsNotKnown()
    {
        for (const char* upper : {"NORAV2", "PACEV1", "MONDRIAN1"}) {
            const QString name = QString::fromLatin1(upper);
            QCOMPARE(knownVoiceName(name, QStringLiteral("fdvu")), name);
            QVERIFY(knownVoiceName(name, QStringLiteral("fdvl")).isEmpty());
        }
        for (const char* both : {"RADEV1", "RADEV2"}) {
            const QString name = QString::fromLatin1(both);
            QCOMPARE(knownVoiceName(name, QStringLiteral("fdvu")), name);
            QCOMPARE(knownVoiceName(name, QStringLiteral("fdvl")), name);
            QVERIFY(knownVoiceName(name, QStringLiteral("usb")).isEmpty());
        }
    }

    void whatTheSliceHears_data()
    {
        QTest::addColumn<QString>("voice");
        QTest::addColumn<QString>("family");
        QTest::addColumn<DSPMode>("sliceMode");
        QTest::addColumn<int>("policy");
        // The mode offered; empty keeps "Tune slice A here".
        QTest::addColumn<QString>("offered");
        QTest::addColumn<DSPMode>("target");
        const QString u = QStringLiteral("fdvu");
        const QString l = QStringLiteral("fdvl");
        const auto row = [](const char* tag, const char* voice, const QString& family, DSPMode mode, int policy,
                            const char* offered = "", DSPMode target = DSPMode::USB) {
            QTest::newRow(tag) << QString::fromLatin1(voice) << family << mode << policy << QString::fromLatin1(offered)
                               << target;
        };
        row("NORA V2, slice in USB", "NORAV2", u, DSPMode::USB, 0, "NORA V2", DSPMode::NORA2);
        row("NORA V2, slice in LSB", "NORAV2", u, DSPMode::LSB, 0, "NORA V2", DSPMode::NORA2);
        row("NORA V2, slice in NORA V2", "NORAV2", u, DSPMode::NORA2, 0);
        row("NORA V2, slice in PACE V1", "NORAV2", u, DSPMode::PACE, 0, "NORA V2", DSPMode::NORA2);
        row("NORA V2, slice in RADE V1", "NORAV2", u, DSPMode::RADE_U, 0, "NORA V2", DSPMode::NORA2);
        // RADE Auto covers RADE, not the others.
        row("NORA V2, slice in RADE Auto", "NORAV2", u, DSPMode::RADE_U, 1, "NORA V2", DSPMode::NORA2);
        row("PACE V1, slice in PACE V1", "PACEV1", u, DSPMode::PACE, 0);
        row("PACE V1, slice in MONDRIAN", "PACEV1", u, DSPMode::MONDRIAN, 0, "PACE V1", DSPMode::PACE);
        row("MONDRIAN, slice in MONDRIAN", "MONDRIAN1", u, DSPMode::MONDRIAN, 0);
        row("MONDRIAN, slice in USB", "MONDRIAN1", u, DSPMode::USB, 0, "MONDRIAN", DSPMode::MONDRIAN);

        row("RADE V1, slice in USB", "RADEV1", u, DSPMode::USB, 0, "RADE V1", DSPMode::RADE_U);
        row("RADE V1, slice in RADE V1", "RADEV1", u, DSPMode::RADE_U, 0);
        row("RADE V1, slice in RADE V2", "RADEV1", u, DSPMode::RADE2_U, 0, "RADE V1", DSPMode::RADE_U);
        row("RADE V1, slice in RADE V1 LSB", "RADEV1", u, DSPMode::RADE_L, 0, "RADE V1", DSPMode::RADE_U);
        row("RADE V1, slice in NORA V2", "RADEV1", u, DSPMode::NORA2, 0, "RADE V1", DSPMode::RADE_U);
        row("RADE V1, slice in RADE Auto", "RADEV1", u, DSPMode::RADE_U, 1);
        row("RADE V1, slice in RADE Auto, sending V2", "RADEV1", u, DSPMode::RADE2_L, 1);
        row("RADE V1 LSB, slice in LSB", "RADEV1", l, DSPMode::LSB, 0, "RADE V1", DSPMode::RADE_L);
        row("RADE V2, slice in USB", "RADEV2", u, DSPMode::USB, 0, "RADE V2", DSPMode::RADE2_U);
        row("RADE V2 LSB, slice in RADE V2", "RADEV2", l, DSPMode::RADE2_U, 0, "RADE V2", DSPMode::RADE2_L);
        // Auto on one side only: 2 any version USB, 3 any version LSB, 4 V1 on
        // either sideband, 5 V1 USB, 9 V2 LSB.
        row("RADE V1, listening on USB", "RADEV1", u, DSPMode::RADE2_U, 2);
        row("RADE V1, listening on LSB", "RADEV1", u, DSPMode::RADE_U, 3, "RADE V1", DSPMode::RADE_U);
        row("RADE V1, listening for V1", "RADEV1", u, DSPMode::RADE2_L, 4);
        row("RADE V2, listening for V1", "RADEV2", u, DSPMode::RADE2_U, 4, "RADE V2", DSPMode::RADE2_U);
        row("RADE V1, listening for V1 USB", "RADEV1", u, DSPMode::RADE2_U, 5);
        row("RADE V2 LSB, listening for V2 LSB", "RADEV2", l, DSPMode::RADE_U, 9);

        row("not known, slice in USB", "", u, DSPMode::USB, 0);
        row("a name from a newer version", "NORAV3", u, DSPMode::USB, 0);
        row("NORA V2 said on LSB", "NORAV2", l, DSPMode::LSB, 0);
        row("a mode said on a USB frequency", "RADEV1", QStringLiteral("usb"), DSPMode::USB, 0);
    }

    void whatTheSliceHears()
    {
        QFETCH(QString, voice);
        QFETCH(QString, family);
        QFETCH(DSPMode, sliceMode);
        QFETCH(int, policy);
        QFETCH(QString, offered);
        QFETCH(DSPMode, target);
        VoiceSwitchInput input = noraTalker();
        input.voice = voice;
        input.family = family;
        input.sliceMode = sliceMode;
        input.radeReceivePolicy = policy;
        for (const qint64 sliceHz : {kHz, kHz + 3000}) {
            input.sliceHz = sliceHz;
            const VoiceSwitch result = voiceSwitchFor(input);
            QCOMPARE(result.shown, !offered.isEmpty());
            if (!result.shown) {
                QVERIFY(!result.enabled);
                QVERIFY(result.text.isEmpty());
                continue;
            }
            QVERIFY(result.enabled);
            QCOMPARE(result.text, QStringLiteral("Switch slice A to ") + offered);
            QCOMPARE(result.target, target);
            QCOMPARE(result.hz, kHz);
        }
    }

    void nobodyElseTalkingKeepsTune()
    {
        // You, a double, an unknown signal, nobody, or a dropped link.
        VoiceSwitchInput input = noraTalker();
        input.otherTalking = false;
        QVERIFY(!voiceSwitchFor(input).shown);
        // And a window that controls no slice.
        input = noraTalker();
        input.hasSlice = false;
        QVERIFY(!voiceSwitchFor(input).shown);
    }

    void theTipSaysWhatItDoes()
    {
        VoiceSwitchInput input = noraTalker();
        QCOMPARE(voiceSwitchFor(input).tip,
                 QStringLiteral("W1TLK is on NORA V2. This keeps your frequency and changes the mode."));
        input.sliceHz = kHz - 10000;
        QCOMPARE(voiceSwitchFor(input).tip,
                 QStringLiteral("W1TLK is on NORA V2. This tunes your slice there and changes the mode."));
        input.voice = QStringLiteral("RADEV1");
        input.family = QStringLiteral("fdvl");
        QCOMPARE(voiceSwitchFor(input).tip,
                 QStringLiteral("W1TLK is on RADE V1 LSB. This tunes your slice there and changes the mode."));
        QCOMPARE(voiceSwitchFor(input).text, QStringLiteral("Switch slice A to RADE V1"));
    }

    // Gray with its reason, never gone.
    void whenItCannot()
    {
        const auto gray = [](const VoiceSwitchInput& input, const char* reason) {
            const VoiceSwitch result = voiceSwitchFor(input);
            QVERIFY(result.shown);
            QVERIFY(!result.enabled);
            QCOMPARE(result.tip, QString::fromLatin1(reason));
        };
        VoiceSwitchInput input = noraTalker();
        input.transmitting = true;
        gray(input, "Not while you transmit");
        input = noraTalker();
        input.locked = true;
        gray(input, "Slice A is locked");
        input = noraTalker();
        input.listenOnly = true;
        gray(input, "You are only listening to slice A");
        input = noraTalker();
        input.connected = false;
        gray(input, "No radio connected");
        // An older Core.
        const std::pair<const char*, const char*> lacking[] = {
            {"NORAV2", "Update the Core to use NORA V2."},
            {"PACEV1", "Update the Core to use PACE V1."},
            {"MONDRIAN1", "Update the Core to use MONDRIAN."},
            {"RADEV2", "This Core does not offer RADE V2."},
        };
        for (const auto& [voice, reason] : lacking) {
            input = noraTalker();
            input.voice = QString::fromLatin1(voice);
            input.coreOffers = [](DSPMode mode) { return mode == DSPMode::RADE_U; };
            gray(input, reason);
        }
        input.voice = QStringLiteral("RADEV1");
        QVERIFY(voiceSwitchFor(input).enabled);
    }
};

QTEST_MAIN(TestRoundtableVoiceSwitch)
#include "tst_roundtable_voice_switch.moc"
