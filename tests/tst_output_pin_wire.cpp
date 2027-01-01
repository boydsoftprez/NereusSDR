// no-port-check: NereusSDR-original test. The byte places it reads are cited
// in P2CodecOrionMkII.cpp and P1CodecAnvelinaPro3.cpp.
//
// The output pins on the wire: every byte each radio is sent is what it was
// before the Anvelina's outputs could follow the band and before the AMP
// button, unless the operator turns one of them on. The fingerprints were
// taken from the code at 1e825dc4d, before either was added.
// J.J. Boyd (KG4VCF), 2026-12-25, AI-assisted via Anthropic Claude Code.
#include <QtTest/QtTest>

#include "core/BoardCapabilities.h"
#include "core/HpsdrModel.h"
#include "core/OcMatrix.h"
#include "core/P1RadioConnection.h"
#include "core/P2RadioConnection.h"
#include "core/accessories/PennyLaneController.h"
#include "core/codec/IP1Codec.h"
#include "models/Band.h"
#include "models/BandDefaults.h"
#include "models/RadioModel.h"

#include <QCryptographicHash>

using namespace NereusSDR;

namespace {

constexpr quint64 k20m = 14'200'000;
constexpr quint64 k40m = 7'100'000;
constexpr quint64 k31m = 9'600'000;

// Pins and actions of every kind, so a changed mask shows. 31 m has none:
// its row was never sent when the fingerprints were taken.
void fillPins(OcMatrix& oc)
{
    using A = OcMatrix::TXPinAction;
    for (Band band : {Band::Band20m, Band::Band40m}) {
        for (int pin = 0; pin < 7; ++pin) {
            oc.setPin(band, pin, false, (pin + int(band)) % 2 == 0);
            oc.setPin(band, pin, true, true);
        }
    }
    const A actions[] = {A::Mox, A::Tune, A::TwoTone, A::MoxTune, A::MoxTwoTone, A::TuneTwoTone,
                         A::MoxTuneTwoTone};
    for (int pin = 0; pin < 7; ++pin) { oc.setPinAction(OcGroup::Hf, pin, actions[pin]); }
}

// A row of its own for every band: its number on receive, and the number
// with every bit turned over on transmit.
int rowBits(Band band, bool tx)
{
    const int bits = int(band) + 1;
    return tx ? ~bits & 0x7F : bits;
}

void fillEveryRow(OcMatrix& oc)
{
    for (int b = 0; b < int(Band::Count); ++b) {
        const Band band = Band(b);
        for (int pin = 0; pin < OcMatrix::kPinCount; ++pin) {
            oc.setPin(band, pin, false, (rowBits(band, false) >> pin) & 1);
            oc.setPin(band, pin, true, (rowBits(band, true) >> pin) & 1);
        }
        oc.setPin(band, OcMatrix::kPinCount + b % 4, false, true);
    }
}

BandOutputs outputsFor(const OcMatrix& oc, quint64 hz, int state)
{
    const Band band = BandDefaults::outputPinBandFromFrequency(double(hz));
    return {oc.maskFor(band, false), oc.maskFor(band, true, state == 2, state == 3),
            int(band), int(band), oc.dxFollowsBand(), oc.dxMaskFor(band, false, false, false),
            oc.dxMaskFor(band, true, state == 2, state == 3)};
}

// Every state a radio is put in, in one order.
template <typename Connection, typename Packets>
QByteArray fingerprint(Connection& conn, Packets packets, const OcMatrix& oc)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (quint64 hz : {k20m, k40m, k31m}) {
        for (int slot = 0; slot < 5; ++slot) { conn.setReceiverFrequency(slot, hz); }
        conn.setTxFrequency(hz);
        for (int state = 0; state < 4; ++state) {
            conn.setBandOutputs(outputsFor(oc, hz, state));
            conn.setMox(state != 0);
            hash.addData(packets(conn));
        }
        conn.setBandOutputs(outputsFor(oc, hz, 0));
        conn.setMox(false);
    }
    return hash.result().toHex();
}

QByteArray p1Packets(P1RadioConnection& conn)
{
    QByteArray all;
    for (int bank = 0; bank <= conn.codecForTest()->maxBank(); ++bank) {
        quint8 out[5] = {};
        conn.composeCcForBankForTest(bank, out);
        all.append(reinterpret_cast<const char*>(out), 5);
    }
    return all;
}

QByteArray p2Packets(P2RadioConnection& conn)
{
    return conn.cmdGeneralPacketForTest().mid(4) + conn.cmdHighPriorityPacketForTest().mid(4)
        + conn.cmdRxPacketForTest().mid(4) + conn.cmdTxPacketForTest().mid(4);
}

void setUp(P1RadioConnection& conn, HPSDRModel model)
{
    const HardwareProfile profile = profileForModel(model);
    conn.setDiscoveredRadioForTest(profile.effectiveBoard, 0, profile);
}

void setUp(P2RadioConnection& conn, HPSDRModel model)
{
    const HardwareProfile profile = profileForModel(model);
    conn.setBoardForTest(profile.effectiveBoard);
    conn.setHardwareProfile(profile);
}

template <typename Connection, typename Packets>
QByteArray sent(HPSDRModel model, const OcMatrix& oc, quint8 byHand, Packets packets)
{
    Connection conn;
    setUp(conn, model);

    conn.setOcExtrasByte(byHand);
    return fingerprint(conn, packets, oc);
}

QByteArray sent(HPSDRModel model, bool p2, const OcMatrix& oc, quint8 byHand)
{
    return p2 ? sent<P2RadioConnection>(model, oc, byHand, p2Packets)
              : sent<P1RadioConnection>(model, oc, byHand, p1Packets);
}

// The Anvelina's DX byte as sent on `hz` in one state: P2 byte 1397, P1 bank
// 17 C1.
template <typename Connection>
void enter(Connection& conn, const OcMatrix& oc, quint64 hz, int state,
           HPSDRModel model = HPSDRModel::ANVELINAPRO3)
{
    setUp(conn, model);

    conn.setOcExtrasByte(0x0A);   // the hand switches, which must not show
    for (int slot = 0; slot < 5; ++slot) { conn.setReceiverFrequency(slot, hz); }
    conn.setTxFrequency(hz);
    conn.setBandOutputs(outputsFor(oc, hz, state));
    conn.setMox(state != 0);
}

int dxByte(bool p2, const OcMatrix& oc, quint64 hz, int state)
{
    if (p2) {
        P2RadioConnection conn;
        enter(conn, oc, hz, state);
        return quint8(conn.cmdHighPriorityPacketForTest().at(1397));
    }
    P1RadioConnection conn;
    enter(conn, oc, hz, state);
    quint8 out[5] = {};
    conn.composeCcForBankForTest(17, out);
    return out[1];
}

// Pins 1 to 7 as sent, pin 1 in bit 0: P2 byte 1401, P1 bank 0 C2, both one
// bit up.
int pinByte(bool p2, const OcMatrix& oc, quint64 hz, int state,
            HPSDRModel model = HPSDRModel::ANVELINAPRO3)
{
    if (p2) {
        P2RadioConnection conn;
        enter(conn, oc, hz, state, model);
        return quint8(conn.cmdHighPriorityPacketForTest().at(1401)) >> 1;
    }
    P1RadioConnection conn;
    enter(conn, oc, hz, state, model);
    quint8 out[5] = {};
    conn.composeCcForBankForTest(0, out);
    return out[2] >> 1;
}

} // namespace

class TstOutputPinWire : public QObject {
    Q_OBJECT

private slots:
    void bytesAreUnchanged_data()
    {
        QTest::addColumn<int>("model");
        QTest::addColumn<bool>("p2");
        QTest::addColumn<QByteArray>("before");
        QTest::newRow("Protocol 1, ANAN-100") << int(HPSDRModel::ANAN100) << false
            << QByteArray("143622e38631598c0be88095b7468f7b48848e1b32d9fb44c88a7b3524506457");
        QTest::newRow("Protocol 1, Hermes Lite 2") << int(HPSDRModel::HERMESLITE) << false
            << QByteArray("77e3d0359ea8d025adbf6a594bfb05c721191b1b674c202cde5a6963be6ce5f4");
        QTest::newRow("Protocol 1, Anvelina") << int(HPSDRModel::ANVELINAPRO3) << false
            << QByteArray("8335317f3667146631fc25de382b3bea1b014aaad192747555eb43643d7bcbda");
        QTest::newRow("Protocol 2, ANAN-G2") << int(HPSDRModel::ANAN_G2) << true
            << QByteArray("5c8fe0b3ffbdf3e87c1b3de630b524eef079b96b284fa13a0b9c16dc50826597");
        QTest::newRow("Protocol 2, ANAN-7000DLE") << int(HPSDRModel::ANAN7000D) << true
            << QByteArray("5c8fe0b3ffbdf3e87c1b3de630b524eef079b96b284fa13a0b9c16dc50826597");
        QTest::newRow("Protocol 2, Anvelina") << int(HPSDRModel::ANVELINAPRO3) << true
            << QByteArray("b13308cc74793d5b677498301085714b269061ec740dcbb6b9db79277ce5306b");
    }

    void bytesAreUnchanged()
    {
        QFETCH(int, model);
        QFETCH(bool, p2);
        QFETCH(QByteArray, before);
        OcMatrix oc;
        fillPins(oc);
        QCOMPARE(sent(HPSDRModel(model), p2, oc, 0x0A), before);
    }

    // The Anvelina's own ticks reach no other radio.
    void anotherRadioIgnoresTheAnvelinasTicks_data() { bytesAreUnchanged_data(); }
    void anotherRadioIgnoresTheAnvelinasTicks()
    {
        QFETCH(int, model);
        QFETCH(bool, p2);
        QFETCH(QByteArray, before);
        if (HPSDRModel(model) == HPSDRModel::ANVELINAPRO3) { return; }
        OcMatrix oc;
        fillPins(oc);
        oc.setDxFollowsBand(true);
        for (int pin = OcMatrix::kPinCount; pin < OcMatrix::kAllPinCount; ++pin) {
            oc.setPin(Band::Band20m, pin, false, true);
            oc.setPin(Band::Band20m, pin, true, true);
        }
        QCOMPARE(sent(HPSDRModel(model), p2, oc, 0x0A), before);
    }

    void theAnvelinaFollowsTheBand_data()
    {
        QTest::addColumn<bool>("p2");
        QTest::newRow("Protocol 1") << false;
        QTest::newRow("Protocol 2") << true;
    }
    void theAnvelinaFollowsTheBand()
    {
        QFETCH(bool, p2);
        OcMatrix oc;
        oc.setDxFollowsBand(true);
        // Nothing ticked: all four off, whatever the hand switches say.
        for (int state = 0; state < 4; ++state) { QCOMPARE(dxByte(p2, oc, k20m, state), 0); }

        constexpr int kOut7 = OcMatrix::kPinCount;
        constexpr int kOut9 = kOut7 + 2;
        constexpr int kOut10 = kOut7 + 3;
        oc.setPin(Band::Band20m, kOut7, false, true);
        oc.setPin(Band::Band40m, kOut10, false, true);
        oc.setPin(Band::Band20m, kOut9, true, true);
        oc.setPin(Band::Band40m, kOut10, true, true);
        oc.setPinAction(OcGroup::Hf, kOut9, OcMatrix::TXPinAction::Tune);
        // Receive, transmit, TUNE, two-tone. Bit 1 is DX OUT 7, bit 4 is 10.
        const int on20[] = {0x02, 0x00, 0x08, 0x00};
        const int on40[] = {0x10, 0x10, 0x10, 0x10};
        for (int state = 0; state < 4; ++state) {
            QCOMPARE(dxByte(p2, oc, k20m, state), on20[state]);
            QCOMPARE(dxByte(p2, oc, k40m, state), on40[state]);
            QCOMPARE(dxByte(p2, oc, k31m, state), 0);
        }
        // Back to hand switching: the hand switches, and the ticks kept.
        oc.setDxFollowsBand(false);
        QCOMPARE(dxByte(p2, oc, k20m, 0), 0x0A);
        QVERIFY(oc.pinEnabled(Band::Band20m, kOut7, false));
    }

    // An amp pin switches only with AMP on, a pin without the tick always.
    void ampPinsWaitForTheButton_data() { theAnvelinaFollowsTheBand_data(); }
    void ampPinsWaitForTheButton()
    {
        QFETCH(bool, p2);
        using Group = OcMatrix::PinGroup;
        constexpr int kOut8 = OcMatrix::kPinCount + 1;
        OcMatrix oc;
        oc.setDxFollowsBand(true);
        for (Band band : {Band::Band20m, Band::Band31m}) {
            for (int pin : {0, 1, 2, kOut8}) {
                oc.setPin(band, pin, false, true);
                oc.setPin(band, pin, true, true);
            }
        }
        // Pin 2 is the amplifier's on transmit, pin 3 on receive; DX OUT 8 on
        // both. The HF group only: 31 m is in the SWL group.
        oc.setAmpPin(Group::Hf, 1, true, true);
        oc.setAmpPin(Group::Hf, 2, false, true);
        oc.setAmpPin(Group::Hf, kOut8, false, true);
        oc.setAmpPin(Group::Hf, kOut8, true, true);
        oc.setPinAction(OcGroup::Hf, 2, OcMatrix::TXPinAction::Mox);
        // Receive, transmit, TUNE, two-tone.
        const int pinsOff[] = {0b011, 0b101, 0b001, 0b001};
        const int pinsOn[] = {0b111, 0b111, 0b011, 0b011};
        for (int state = 0; state < 4; ++state) {
            oc.setAmpOn(false);
            QCOMPARE(pinByte(p2, oc, k20m, state), pinsOff[state]);
            QCOMPARE(dxByte(p2, oc, k20m, state), 0);
            QCOMPARE(pinByte(p2, oc, k31m, state), state < 2 ? 0b111 : 0b011);
            QCOMPARE(dxByte(p2, oc, k31m, state), 0x04);
            oc.setAmpOn(true);
            QCOMPARE(pinByte(p2, oc, k20m, state), pinsOn[state]);
            QCOMPARE(dxByte(p2, oc, k20m, state), 0x04);
            QCOMPARE(pinByte(p2, oc, k31m, state), state < 2 ? 0b111 : 0b011);
        }
    }

    // Held off, every amp pin is off in every state on every radio, the pins
    // without the tick are as they were, and the choice is kept.
    void heldAmpPinsAreOffWhateverAmpSays_data() { bytesAreUnchanged_data(); }
    void heldAmpPinsAreOffWhateverAmpSays()
    {
        QFETCH(int, model);
        QFETCH(bool, p2);
        const HPSDRModel radio = HPSDRModel(model);
        const bool anvelina = radio == HPSDRModel::ANVELINAPRO3;
        using Group = OcMatrix::PinGroup;
        for (int amp = 0; amp < OcMatrix::kAllPinCount; ++amp) {
            OcMatrix oc;
            oc.setDxFollowsBand(true);
            for (int pin = 0; pin < OcMatrix::kAllPinCount; ++pin) {
                for (Band band : {Band::Band20m, Band::Band31m}) {
                    oc.setPin(band, pin, false, true);
                    oc.setPin(band, pin, true, true);
                }
            }
            for (Group group : {Group::Hf, Group::Swl}) {
                oc.setAmpPin(group, amp, false, true);
                oc.setAmpPin(group, amp, true, true);
            }
            oc.setAmpOn(true);
            const int bit = 1 << amp;
            const int pinsHeld = 0x7F & ~bit;
            const int dxHeld = ((0x780 & ~bit) >> 7) << 1;
            QSignalSpy changed(&oc, &OcMatrix::changed);
            oc.setAmpHeldOff(true);
            QCOMPARE(changed.count(), 1);
            QVERIFY(oc.ampOn());
            for (quint64 hz : {k20m, k31m}) {
                for (int state = 0; state < 4; ++state) {
                    QCOMPARE(pinByte(p2, oc, hz, state, radio), pinsHeld);
                    if (anvelina) { QCOMPARE(dxByte(p2, oc, hz, state), dxHeld); }
                }
            }
            oc.setAmpHeldOff(false);
            QCOMPARE(pinByte(p2, oc, k20m, 1, radio), 0x7F);
            if (anvelina) { QCOMPARE(dxByte(p2, oc, k31m, 0), 0x1E); }
        }
    }

    // Unticked, "Penny Ext Control enabled" turns every pin off in every
    // state, and the DX outputs that follow the band; ticked, they are back.
    void withoutExtControlEveryPinIsOff_data() { bytesAreUnchanged_data(); }
    void withoutExtControlEveryPinIsOff()
    {
        QFETCH(int, model);
        QFETCH(bool, p2);
        const HPSDRModel radio = HPSDRModel(model);
        const bool anvelina = radio == HPSDRModel::ANVELINAPRO3;
        RadioModel m;
        OcMatrix& oc = m.ocMatrixMutable();
        oc.setDxFollowsBand(true);
        for (Band band : {Band::Band20m, Band::Band31m}) {
            for (int pin = 0; pin < OcMatrix::kAllPinCount; ++pin) {
                oc.setPin(band, pin, false, true);
                oc.setPin(band, pin, true, true);
            }
        }
        oc.setAmpPin(OcMatrix::PinGroup::Hf, 0, true, true);
        oc.setAmpOn(true);
        QSignalSpy changed(&oc, &OcMatrix::changed);
        const auto check = [&](int pins, int dx) {
            for (quint64 hz : {k20m, k31m}) {
                for (int state = 0; state < 4; ++state) {
                    QCOMPARE(pinByte(p2, oc, hz, state, radio), pins);
                    if (anvelina) { QCOMPARE(dxByte(p2, oc, hz, state), dx); }
                }
            }
        };
        check(0x7F, 0x1E);
        m.pennyLaneControllerMutable().setExtCtrlEnabled(false);
        QCOMPARE(changed.count(), 1);   // what tells the connection to send
        check(0, 0);
        if (anvelina) {   // switched by hand they are left alone
            oc.setDxFollowsBand(false);
            QCOMPARE(dxByte(p2, oc, k20m, 0), 0x0A);
            oc.setDxFollowsBand(true);
        }
        m.pennyLaneControllerMutable().setExtCtrlEnabled(true);
        check(0x7F, 0x1E);
    }

    // Each SWL band sends its own row on receive and on transmit, and the
    // Anvelina's DX outputs with it; GEN's row shows if one is missed.
    void everyShortwaveBandSendsItsOwnRow_data()
    {
        QTest::addColumn<int>("model");
        QTest::addColumn<bool>("p2");
        QTest::newRow("Protocol 1, ANAN-100") << int(HPSDRModel::ANAN100) << false;
        QTest::newRow("Protocol 1, Anvelina") << int(HPSDRModel::ANVELINAPRO3) << false;
        QTest::newRow("Protocol 2, ANAN-G2") << int(HPSDRModel::ANAN_G2) << true;
        QTest::newRow("Protocol 2, Anvelina") << int(HPSDRModel::ANVELINAPRO3) << true;
    }
    void everyShortwaveBandSendsItsOwnRow()
    {
        QFETCH(int, model);
        QFETCH(bool, p2);
        const HPSDRModel radio = HPSDRModel(model);
        // 120 m to 11 m, in the order of the Band numbers.
        const quint64 onBand[] = {2'400'000,  3'300'000,  4'800'000,  6'000'000,  7'500'000,
                                  9'600'000,  11'800'000, 13'700'000, 15'400'000, 17'600'000,
                                  18'900'000, 21'600'000, 26'000'000};
        OcMatrix oc;
        oc.setDxFollowsBand(true);
        fillEveryRow(oc);
        for (int i = 0; i < kSwlBandCount; ++i) {
            const Band band = Band(int(Band::SwlFirst) + i);
            QCOMPARE(pinByte(p2, oc, onBand[i], 0, radio), rowBits(band, false));
            QCOMPARE(pinByte(p2, oc, onBand[i], 1, radio), rowBits(band, true));
            if (radio == HPSDRModel::ANVELINAPRO3) {
                QCOMPARE(dxByte(p2, oc, onBand[i], 0), 0x02 << (int(band) % 4));
            }
        }
    }

    // Everywhere else the row is the one bandFromFrequency names, as before.
    void hamWwvAndGeneralCoverageAreUnchanged_data() { everyShortwaveBandSendsItsOwnRow_data(); }
    void hamWwvAndGeneralCoverageAreUnchanged()
    {
        QFETCH(int, model);
        QFETCH(bool, p2);
        OcMatrix oc;
        fillEveryRow(oc);
        for (quint64 hz : {500'000, 1'000'000, 1'900'000, 2'500'000, 3'700'000, 5'000'000,
                           5'350'000, 7'100'000, 10'000'000, 10'120'000, 14'200'000,
                           15'000'000, 18'100'000, 20'000'000, 21'200'000, 24'900'000,
                           25'000'000, 28'400'000, 35'000'000, 50'100'000}) {
            const Band band = bandFromFrequency(double(hz));
            QCOMPARE(pinByte(p2, oc, hz, 0, HPSDRModel(model)), rowBits(band, false));
            QCOMPARE(pinByte(p2, oc, hz, 1, HPSDRModel(model)), rowBits(band, true));
        }
    }

    // With no pin ticked the button changes no byte.
    void theButtonAloneChangesNothing_data() { bytesAreUnchanged_data(); }
    void theButtonAloneChangesNothing()
    {
        QFETCH(int, model);
        QFETCH(bool, p2);
        QFETCH(QByteArray, before);
        OcMatrix oc;
        fillPins(oc);
        oc.setAmpOn(true);
        QCOMPARE(sent(HPSDRModel(model), p2, oc, 0x0A), before);
    }
};

QTEST_MAIN(TstOutputPinWire)
#include "tst_output_pin_wire.moc"
