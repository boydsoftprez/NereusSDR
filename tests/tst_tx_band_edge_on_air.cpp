// no-port-check: NereusSDR-original.
// =================================================================
// tests/tst_tx_band_edge_on_air.cpp  (NereusSDR)
// =================================================================
//
// A band edge passed on the air: tuning, XIT, the transmit filter or the mode
// that carries the signal past it ends the key, with the reason a key pressed
// there is given, before any of the change reaches the transmitter.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-27: the same during an end-of-over tail, and the radio's keyer
//               off ahead of a frequency it may not send on. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-27: original implementation for NereusSDR by J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalSpy>

#include "TransmitStation.h"
#include "core/TxSliceArbiter.h"

using namespace NereusSDR;
using namespace NereusSDR::TransmitStationTest;

class TestTxBandEdgeOnAir : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    // An ordinary band's edge on the air: past it the key ends before
    // anything of the change goes to the transmitter.
    void thePassingOfABandEdgeEndsTheKey_data()
    {
        QTest::addColumn<QString>("change");
        QTest::addColumn<DSPMode>("mode");
        QTest::addColumn<bool>("extended");
        QTest::addColumn<bool>("ends");
        for (const bool extended : {false, true}) {
            const auto row = [extended](const char* change, DSPMode mode, bool past) {
                const QString name = QStringLiteral("%1, %2, extended %3")
                    .arg(QString::fromLatin1(change), SliceModel::modeName(mode),
                         extended ? QStringLiteral("on") : QStringLiteral("off"));
                QTest::newRow(qPrintable(name))
                    << QString::fromLatin1(change) << mode << extended << (past && !extended);
            };
            row("tuning", DSPMode::USB, true);
            row("xit", DSPMode::USB, true);
            row("filter", DSPMode::USB, true);
            row("mode", DSPMode::USB, true);
            row("TUNE tuning", DSPMode::USB, true);
            // As at key-down, TUNE is its carrier alone.
            row("TUNE filter", DSPMode::USB, false);
            row("tuning", DSPMode::CWU, true);
            row("xit", DSPMode::CWU, true);
            row("filter", DSPMode::CWU, false);
            row("mode", DSPMode::CWU, true);
        }
    }
    void thePassingOfABandEdgeEndsTheKey()
    {
        QFETCH(QString, change);
        QFETCH(DSPMode, mode);
        QFETCH(bool, extended);
        QFETCH(bool, ends);
        SilentTxChannel channel;
        Station s;
        QVERIFY(s.slice);
        s.model.wireTransmitChainForTest(&channel);
        const auto detach = qScopeGuard([&s] { s.model.injectTxChannelForTest(nullptr); });
        AppSettings::instance().setValue(QStringLiteral("ExtendedTransmit"),
                                         extended ? QStringLiteral("True") : QStringLiteral("False"));
        MoxController* const mox = s.model.moxController();
        TransmitModel& tx = s.model.transmitModel();
        tx.setFilterLow(100);
        tx.setFilterHigh(2900);
        const bool cw = mode == DSPMode::CWU;
        const bool tuning = change.startsWith(QLatin1String("TUNE"));
        const bool modeChange = change == QLatin1String("mode");
        s.slice->setDspMode(modeChange && !cw ? DSPMode::LSB : mode);
        // The edge itself is inside: 14.350 for the CW and TUNE carrier and
        // for the top of the SSB filter.
        const double start = modeChange ? 14349000.0 : cw || tuning ? 14350000.0 : 14347100.0;
        s.slice->setFrequency(start);
        s.slice->setXitHz(10);
        pump();
        if (tuning) {
            s.model.setTune(true);
            QTRY_VERIFY(s.at(QStringLiteral("mox 1")) >= 0);
            QTRY_COMPARE(mox->state(), MoxState::Tx);
        } else {
            QVERIFY2(s.key(), qPrintable(mox->lastRefusal().text));
        }
        pump();
        s.connection.log.clear();
        QSignalSpy rejected(mox, &MoxController::moxRejected);
        QSignalSpy filters(&s.model, &RadioModel::txFilterRequest);
        QSignalSpy modes(&s.model, &RadioModel::txModeAndBandpassPushed);
        if (change.endsWith(QLatin1String("tuning"))) {
            s.slice->setFrequency(start + 10.0);
        } else if (change == QLatin1String("xit")) {
            s.slice->setXitEnabled(true);
        } else if (change.endsWith(QLatin1String("filter"))) {
            tx.setFilterHigh(3500);
        } else {
            s.slice->setDspMode(DSPMode::USB);
        }
        QCOMPARE(mox->isMox(), !ends);
        if (!ends) {
            pump();
            QCOMPARE(rejected.size(), 0);
            QVERIFY(mox->isMox());
            QVERIFY(s.model.isTransmitting());
        } else {
            // Nothing of the change, the antenna relays included, before RF
            // is down.
            QVERIFY2(s.connection.log.filter(QRegularExpression(
                         QStringLiteral("^(freq|antenna)"))).isEmpty(),
                     qPrintable(s.sent()));
            // In the words of a key pressed there.
            QCOMPARE(rejected.size(), 1);
            const QString told = rejected.last().at(0).toString();
            QVERIFY2(told.contains(QStringLiteral("outside the transmit bands for your region")),
                     qPrintable(told));
            QCOMPARE(told.contains(QStringLiteral("with the transmit filter")),
                     !tuning && (!cw || modeChange));
            QVERIFY(s.model.isTransmitting());
            QCOMPARE(filters.size(), 0);
            QCOMPARE(modes.size(), 0);
            QVERIFY(s.settled());
            const int off = s.at(QStringLiteral("mox 0"));
            QVERIFY(off >= 0);
            const QStringList sent = s.connection.log.filter(QStringLiteral("freq "));
            QVERIFY(!sent.isEmpty());
            QVERIFY2(s.at(sent.first()) > off,
                     qPrintable(s.sent()));
            QVERIFY(!modes.isEmpty());
            QTRY_VERIFY(!s.model.isTune());
            s.model.setMoxFromButton(true);
            QVERIFY(!mox->isMox());
            // TUNE went by its carrier; this key goes by the filter too.
            if (!tuning) { QCOMPARE(rejected.last().at(0).toString(), told); }
            return;
        }
        if (tuning) {
            s.model.setTune(false);
            QTRY_VERIFY(!s.model.isTune());
        } else {
            QVERIFY(s.unkey());
        }
    }

    // From one band straight to another the key stays on, as in Thetis; the
    // different-band setting and FM are asked about at the next key only.
    void anotherAllowedBandKeepsTheKey()
    {
        Station s;
        QVERIFY(s.slice);
        s.model.configureStreamPoolForTest(4, 4, 192000);
        const int other = s.model.addSlice(QStringLiteral("pan-1"));
        QVERIFY(s.model.sliceById(other));
        AppSettings::instance().setValue(
            QString::fromLatin1(RadioModel::kPreventTxOnDifferentBandKey), QStringLiteral("True"));
        const auto restore = qScopeGuard([] {
            AppSettings::instance().remove(
                QString::fromLatin1(RadioModel::kPreventTxOnDifferentBandKey));
        });
        s.model.sliceById(other)->setFrequency(k20mHz);
        s.model.setActiveSlice(other);
        pump();
        MoxController* const mox = s.model.moxController();
        QVERIFY(s.model.txBoundSlice() == s.slice);
        QVERIFY2(s.key(), qPrintable(mox->lastRefusal().text));
        s.slice->setFrequency(k10mHz);
        pump();
        QVERIFY(mox->isMox());
        QVERIFY(s.at(QStringLiteral("freq 28400000")) >= 0);
        s.slice->setDspMode(DSPMode::FM);
        pump();
        QVERIFY(mox->isMox());
        s.slice->setDspMode(DSPMode::USB);
        QVERIFY(s.unkey());
        QVERIFY(s.settled());
        s.model.setMoxFromButton(true);
        QVERIFY(!mox->isMox());
        QVERIFY(mox->lastRefusal().text.contains(QStringLiteral("different band")));
    }

    // Tuned out of the band for receive as a key is released: nothing waits,
    // and the next key inside the band is taken at once.
    void tuningOutDuringTheReleaseIsNotHeld()
    {
        Station s;
        QVERIFY(s.slice);
        QVERIFY(s.key());
        QVERIFY(s.releaseHalfway());
        s.connection.log.clear();
        s.slice->setFrequency(14400000.0);
        pump();
        QVERIFY(s.model.isTransmitting());
        QVERIFY(s.at(QStringLiteral("freq 14400000")) >= 0);
        s.slice->setFrequency(14200000.0);
        s.model.setMox(true);
        QVERIFY(s.model.moxController()->isMox());
        s.model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        s.model.setMox(false);
        QTRY_COMPARE(s.model.moxController()->state(), MoxState::Rx);
    }

    // A RADE over's end is sent with MOX already off and the radio still
    // keyed. Past an edge, or on another band, it ends, and nothing of the
    // change is sent before receive; inside the band it goes on.
    void aChangeDuringTheEndOfOverTail_data()
    {
        QTest::addColumn<QString>("change");
        QTest::addColumn<bool>("ends");
        QTest::newRow("tuning past the edge") << QStringLiteral("tune out") << true;
        QTest::newRow("xit past the edge") << QStringLiteral("xit") << true;
        QTest::newRow("filter past the edge") << QStringLiteral("filter") << true;
        QTest::newRow("mode past the edge") << QStringLiteral("mode") << true;
        QTest::newRow("another band") << QStringLiteral("band") << true;
        QTest::newRow("inside the band") << QStringLiteral("tune in") << false;
        QTest::newRow("inside the band changed to on the air")
            << QStringLiteral("band before, tune in") << false;
    }
    void aChangeDuringTheEndOfOverTail()
    {
        QFETCH(QString, change);
        QFETCH(bool, ends);
        SilentTxChannel channel;
        Station s;
        QVERIFY(s.slice);
        s.model.wireTransmitChainForTest(&channel);
        const auto detach = qScopeGuard([&s] { s.model.injectTxChannelForTest(nullptr); });
        s.setPowers();
        MoxController* const mox = s.model.moxController();
        mox->setEndOfOverTail([] { return true; });
        mox->setEndOfOverTailMaxMsForTest(5000);
        TransmitModel& tx = s.model.transmitModel();
        tx.setFilterLow(100);
        tx.setFilterHigh(2900);
        s.slice->setDspMode(change == QLatin1String("mode") ? DSPMode::LSB : DSPMode::USB);
        s.slice->setFrequency(change == QLatin1String("mode") ? 14349000.0 : 14347000.0);
        s.slice->setXitHz(1000);
        pump();
        QVERIFY2(s.key(), qPrintable(mox->lastRefusal().text));
        if (change.startsWith(QLatin1String("band before"))) {
            s.slice->setFrequency(k10mHz);
        }
        pump();
        s.model.setMoxFromButton(false);
        QVERIFY(!mox->isMox());
        QVERIFY(s.model.endOfOverTailActive());
        pump();
        s.connection.log.clear();
        s.connection.drives.clear();
        QSignalSpy rejected(mox, &MoxController::moxRejected);
        QSignalSpy filters(&s.model, &RadioModel::txFilterRequest);
        QSignalSpy modes(&s.model, &RadioModel::txModeAndBandpassPushed);
        if (change == QLatin1String("tune out")) {
            s.slice->setFrequency(14400000.0);
        } else if (change == QLatin1String("xit")) {
            s.slice->setXitEnabled(true);
        } else if (change == QLatin1String("filter")) {
            tx.setFilterHigh(3500);
        } else if (change == QLatin1String("mode")) {
            s.slice->setDspMode(DSPMode::USB);
        } else if (change == QLatin1String("band")) {
            s.slice->setFrequency(k10mHz);
        } else {
            s.slice->setFrequency(s.slice->frequency() - 100.0);
        }
        const auto changes = [&s] {
            return s.connection.log.filter(QRegularExpression(
                QStringLiteral("^(freq|drive|antenna)")));
        };
        if (!ends) {
            QVERIFY(s.model.endOfOverTailActive());
            QCOMPARE(changes().filter(QStringLiteral("freq")).size(), 1);
            QVERIFY(s.connection.drives.isEmpty());
            mox->onEndOfOverTailDone();
            QVERIFY(s.settled());
            return;
        }
        QVERIFY(!s.model.endOfOverTailActive());
        QVERIFY(s.model.isTransmitting());
        QVERIFY2(changes().isEmpty(), qPrintable(s.sent()));
        QCOMPARE(filters.size(), 0);
        QCOMPARE(modes.size(), 0);
        QVERIFY(s.settled());
        qInfo().noquote() << "sent:" << s.sent();
        const int off = s.at(QStringLiteral("mox 0"));
        QVERIFY(off >= 0);
        const QStringList sent = changes().filter(QStringLiteral("freq"));
        QVERIFY(!sent.isEmpty());
        QVERIFY2(s.at(sent.first()) > off, qPrintable(s.sent()));
        QCOMPARE(modes.size(), 1);
        QCOMPARE(rejected.size(), 0);
        if (change == QLatin1String("band")) {
            QVERIFY(s.at(QStringLiteral("drive")) > off);
            QVERIFY(s.driveIs(s.drive10m()));
        }
    }

    // Break-in CW: the radio keys itself, without asking.
    void theKeyerGoesOffAheadOfAFrequencyOutsideTheBand_data()
    {
        QTest::addColumn<bool>("xit");
        QTest::newRow("tuning") << false;
        QTest::newRow("xit") << true;
    }
    void theKeyerGoesOffAheadOfAFrequencyOutsideTheBand()
    {
        QFETCH(bool, xit);
        Station s;
        QVERIFY(s.slice);
        s.slice->setDspMode(DSPMode::CWU);
        s.slice->setFrequency(14349900.0);
        s.slice->setXitHz(500);
        pump();
        QVERIFY(s.keyerOn());
        const auto move = [&s, xit](bool out) {
            s.connection.log.clear();
            if (xit) {
                s.slice->setXitEnabled(out);
            } else {
                s.slice->setFrequency(out ? 14350400.0 : 14349900.0);
            }
            pump();
        };
        move(true);
        qInfo().noquote() << "out:" << s.sent();
        QVERIFY(!s.keyerOn());
        const int off = s.at(QStringLiteral("keyer 0"));
        QVERIFY(off >= 0);
        QVERIFY2(off < s.at(QStringLiteral("freq 14350400")), qPrintable(s.sent()));
        move(false);
        qInfo().noquote() << "back:" << s.sent();
        QVERIFY(s.keyerOn());
        const int back = s.at(QStringLiteral("freq 14349900"));
        QVERIFY(back >= 0);
        QVERIFY2(back < s.at(QStringLiteral("keyer 1")), qPrintable(s.sent()));
    }
};

QTEST_MAIN(TestTxBandEdgeOnAir)
#include "tst_tx_band_edge_on_air.moc"
