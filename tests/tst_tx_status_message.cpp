// no-port-check: NereusSDR-original.
// =================================================================
// tests/tst_tx_status_message.cpp  (NereusSDR)
// =================================================================
//
// The transmit status the Core sends on the "tx" data channel: its 23
// bytes, what decode() turns away, and which command it names when a
// command arrives in several copies.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-28: original implementation for NereusSDR by J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code.
// =================================================================

#include <QtTest>

#include "core/session/TxStatusMessage.h"

using namespace NereusSDR;

class TstTxStatusMessage : public QObject {
    Q_OBJECT

private slots:
    // Device A on the air at key epoch 7 by command 420, as A is told.
    void theDeviceOnTheAir()
    {
        TxStatusMessage status;
        status.serial = 0x0102030405060708ULL;
        status.keyed = true;
        status.held = true;
        status.heldHere = true;
        status.commandAccepted = true;
        status.commandAnswered = true;
        status.holderEpoch = 0x0A0B0C0D;
        status.keyEpoch = 7;
        status.commandId = 420;
        const QByteArray bytes = status.encode();
        QCOMPARE(bytes.toHex(), QByteArray("0301" "0102030405060708" "6d" "0a0b0c0d"
                                           "00000007" "000001a4"));
        QCOMPARE(bytes.size(), 23);
        const auto back = TxStatusMessage::decode(bytes);
        QVERIFY(back.has_value());
        QCOMPARE(back->serial, status.serial);
        QVERIFY(back->sameStateAs(status));
    }

    // The same moment, as device B is told.
    void anotherDevice()
    {
        TxStatusMessage status;
        status.serial = 1;
        status.keyed = true;
        status.held = true;
        status.holderEpoch = 3;
        QCOMPARE(status.encode().toHex(), QByteArray("0301" "0000000000000001" "05" "00000003"
                                                     "00000000" "00000000"));
    }

    void eachFlagHasItsBit()
    {
        const QList<std::pair<bool TxStatusMessage::*, quint8>> bits{
            {&TxStatusMessage::keyed, 0x01},           {&TxStatusMessage::endOfOverTail, 0x02},
            {&TxStatusMessage::held, 0x04},            {&TxStatusMessage::heldHere, 0x08},
            {&TxStatusMessage::rfHeld, 0x10},          {&TxStatusMessage::commandAccepted, 0x20},
            {&TxStatusMessage::commandAnswered, 0x40}};
        for (const auto& [flag, bit] : bits) {
            TxStatusMessage status;
            status.*flag = true;
            const QByteArray bytes = status.encode();
            QCOMPARE(static_cast<quint8>(bytes.at(10)), bit);
            const auto back = TxStatusMessage::decode(bytes);
            QVERIFY(back && back->sameStateAs(status));
            QVERIFY(!back->sameStateAs(TxStatusMessage{}));
        }
    }

    void anotherKindVersionOrLengthIsTurnedAway()
    {
        const QByteArray good = TxStatusMessage{}.encode();
        QVERIFY(TxStatusMessage::decode(good));
        QByteArray kind = good;
        kind[0] = 1;
        QVERIFY(!TxStatusMessage::decode(kind));
        QByteArray version = good;
        version[1] = 2;
        QVERIFY(!TxStatusMessage::decode(version));
        QVERIFY(!TxStatusMessage::decode(good.left(22)));
        QVERIFY(!TxStatusMessage::decode(good + '\0'));
        QVERIFY(!TxStatusMessage::decode(QByteArray()));
    }

    // Three copies are one command, and its first answer is its answer.
    void copiesChangeNothing()
    {
        LastKeyingCommand last;
        QCOMPARE(last.id(), 0U);
        QVERIFY(!last.isRecent(0));
        QVERIFY(!last.noteRead("tx.key", 0, 0));
        QVERIFY(last.noteRead("tx.key", 420, 1000));
        QVERIFY(!last.noteRead("tx.key", 420, 1500));
        QCOMPARE(last.id(), 420U);
        QVERIFY(!last.isAnswered() && !last.isAccepted());
        QVERIFY(last.noteAnswered("tx.key", 420, true));
        QVERIFY(!last.noteAnswered("tx.key", 420, false));
        QVERIFY(last.isAnswered() && last.isAccepted());
        QVERIFY(last.isRecent(3999));
        QVERIFY(!last.isRecent(4000));

        // The release, then a late copy of the key and its refusal.
        QVERIFY(last.noteRead("tx.unkey", 459, 2000));
        QVERIFY(!last.isAnswered() && !last.isAccepted());
        QVERIFY(!last.noteRead("tx.key", 420, 2100));
        QVERIFY(!last.noteAnswered("tx.key", 420, false));
        QCOMPARE(last.id(), 459U);
        QVERIFY(!last.isAnswered());
        QVERIFY(last.noteAnswered("tx.unkey", 459, false));
        QVERIFY(last.isAnswered() && !last.isAccepted());
    }
};

QTEST_GUILESS_MAIN(TstTxStatusMessage)
#include "tst_tx_status_message.moc"
