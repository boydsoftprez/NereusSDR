// no-port-check: NereusSDR-original.
// =================================================================
// tests/tst_tx_slice_closed_on_air.cpp  (NereusSDR)
// =================================================================
//
// The transmit slice closed under a key: nothing of the next one goes to the
// radio before receive, and nothing keys until it is the transmit slice.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-27: original implementation for NereusSDR by J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QScopeGuard>
#include <QSignalSpy>

#include "TransmitStation.h"
#include <QRegularExpression>

using namespace NereusSDR;
using namespace NereusSDR::TransmitStationTest;

class TestTxSliceClosedOnAir : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    void closingTheTransmitSliceOnTheAirWaitsForReceive()
    {
        Station s;
        QVERIFY(s.slice);
        s.setPowers();
        s.model.configureStreamPoolForTest(4, 4, 192000);
        SliceModel* const next = s.model.sliceById(s.model.addSlice(QStringLiteral("pan-1")));
        QVERIFY(next);
        next->setFrequency(k10mHz);
        pump();
        QCOMPARE(s.model.txBoundSlice(), s.slice);
        QVERIFY(s.key());
        s.connection.log.clear();
        s.connection.drives.clear();
        s.model.moxController()->setTimerIntervals(0, 0, 0, kReleaseMs, kReleaseMs, 0);
        s.model.removeSlice(s.slice->sliceIndex());
        QVERIFY(!s.model.moxController()->isMox());
        const auto quiet = [&s] {
            return s.connection.log.filter(QRegularExpression(
                QStringLiteral("^(freq|drive|antenna)"))).isEmpty();
        };
        pump();
        QVERIFY2(quiet(), qPrintable(s.sent()));
        QCOMPARE(s.at(QStringLiteral("mox 0")), -1);
        // No key before there is a slice to transmit on.
        s.model.setMoxFromButton(true);
        QVERIFY(!s.model.moxController()->isMox());
        QTRY_VERIFY(s.at(QStringLiteral("mox 0")) >= 0);
        QCOMPARE(s.model.moxController()->state(), MoxState::TxToRxFlush);
        QVERIFY2(s.connection.log.filter(QRegularExpression(
                     QStringLiteral("^(freq|drive)"))).isEmpty(), qPrintable(s.sent()));
        QVERIFY(s.settled());
        QTRY_COMPARE(s.model.txBoundSlice(), next);
        QVERIFY(next->isTxSlice());
        pump();
        QVERIFY2(s.at(QStringLiteral("freq 28400000")) > s.at(QStringLiteral("mox 0")),
                 qPrintable(s.sent()));
        QVERIFY(s.driveIs(s.drive10m()));
        s.model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        QVERIFY(s.key());
        QVERIFY(s.driveIs(s.drive10m()));
        QVERIFY(s.unkey());
    }
};

QTEST_MAIN(TestTxSliceClosedOnAir)
#include "tst_tx_slice_closed_on_air.moc"
