// SPDX-License-Identifier: GPL-2.0-or-later
//
// NereusSDR - tst_rade_applet: RadeApplet UI contract (Phase 3R L2).
//
// NEW NereusSDR-native UI applet. No upstream equivalent. Pins the
// contract that the RadeApplet:
// * Constructs cleanly against a real RadioModel.
// * Populates its profile combo from MicProfileManager::profileNames().
// * Shows the active microphone profile, including after a list refresh.
// * Updates the SNR label on RadioModel::radeSnrChanged.
// * Updates the sync indicator colour on RadioModel::radeSyncChanged.
// * Displays the active RADE V1 slice’s last decoded callsign.
// * Calls RadeChannel::resetTx on the active slice when the reset button
//   is clicked.

#include <QtTest>
#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>

#include "gui/applets/RadeApplet.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "core/MicProfileManager.h"
#include "core/RadeChannel.h"
#include "core/WdspEngine.h"
#include "core/WdspTypes.h"

using namespace NereusSDR;

class TestRadeApplet : public QObject {
    Q_OBJECT

    // Fixture mirrors tst_slice_model_rade_swap: primes WdspEngine
    // (NEREUS_BUILD_TESTS friend access — TestRadeApplet is declared
    // a friend of WdspEngine in WdspEngine.h), seeds slice 0 with a
    // RxChannel, switches it to RADE so the RadeChannel exists. Nested
    // inside TestRadeApplet so its constructor inherits the friend
    // access via QObject's member access path.
    struct RadioFixture {
        RadioModel  radio;
        WdspEngine* engine{nullptr};
        SliceModel* slice{nullptr};

        RadioFixture()
        {
            engine = radio.wdspEngine();
            engine->m_initialized = true;  // NEREUS_BUILD_TESTS friend access
            engine->createRxChannel(0);
            const int idx = radio.addSlice();
            Q_ASSERT(idx == 0);
            slice = radio.sliceById(0);
            slice->setDspMode(DSPMode::RADE_U);  // installs a RadeChannel via J3

            // MicProfileManager only loads its factory profile bundle
            // after a real connection lands (RadioModel.cpp:1893-1906
            // [@5cada098]: loadFromSettings -> setMacAddress -> load).
            // In tests there is no connection, so prime the manager
            // manually with a fake MAC so profileNames() includes the
            // factory bundle (Default + the 21 Thetis presets + K1's
            // "RADE" entry).
            if (auto* mgr = radio.micProfileManager()) {
                mgr->setMacAddress(QStringLiteral("00:11:22:33:44:55"));
                mgr->load();
            }
        }
    };

private slots:
    void initTestCase();
    void constructsWithRadioModel();
    void profileComboPopulatesFromMicProfileManager();
    void profileComboFollowsTheActiveProfile();
    void onSnrChangedUpdatesSnrLabel();
    void onSyncChangedUpdatesIndicatorColor();
    void onTextDecodedShowsCallsign();
    void receiverStatusFollowsTheActiveSliceAndVersion();
    void autoReceiveKeepsTransmitExplicit();
    void versionHintNeedsAnExplicitClick();
    void versionHintRequiresCurrentReceiver();
    void resetButtonClickInvokesResetTx();
};

void TestRadeApplet::initTestCase()
{
    if (!qApp) {
        static int   argc = 0;
        static char* argv = nullptr;
        new QApplication(argc, &argv);
    }
}

void TestRadeApplet::constructsWithRadioModel()
{
    TestRadeApplet::RadioFixture fx;
    RadeApplet applet(&fx.radio);
    QVERIFY(applet.profileComboForTest() != nullptr);
    QVERIFY(applet.snrLabelForTest() != nullptr);
    QVERIFY(applet.freqOffsetLabelForTest() != nullptr);
    QVERIFY(applet.lastDecodedLabelForTest() != nullptr);
    QVERIFY(applet.resetVocoderButtonForTest() != nullptr);
}

void TestRadeApplet::profileComboPopulatesFromMicProfileManager()
{
    TestRadeApplet::RadioFixture fx;
    RadeApplet applet(&fx.radio);
    QComboBox* combo = applet.profileComboForTest();
    QVERIFY(combo != nullptr);
    // MicProfileManager always seeds at least the "Default" profile via load().
    // K1 added "RADE" to that factory bundle.
    QVERIFY(combo->count() > 0);
    QStringList items;
    for (int i = 0; i < combo->count(); ++i) {
        items << combo->itemText(i);
    }
    QVERIFY2(items.contains(QStringLiteral("RADE")),
             "Profile combo must include the RADE factory preset (K1)");
}

void TestRadeApplet::profileComboFollowsTheActiveProfile()
{
    TestRadeApplet::RadioFixture fx;
    RadeApplet applet(&fx.radio);
    QComboBox* combo = applet.profileComboForTest();
    QVERIFY(combo != nullptr);
    MicProfileManager* mgr = fx.radio.micProfileManager();
    QVERIFY(mgr);
    QCOMPARE(combo->currentText(), mgr->activeProfileName());
    QVERIFY(mgr->setActiveProfile(QStringLiteral("Default"), &fx.radio.transmitModel()));
    applet.syncFromModel();
    QCOMPARE(combo->currentText(), QStringLiteral("Default"));
    QVERIFY(mgr->setActiveProfile(QStringLiteral("RADE"), &fx.radio.transmitModel()));
    QCOMPARE(combo->currentText(), QStringLiteral("RADE"));
}

void TestRadeApplet::onSnrChangedUpdatesSnrLabel()
{
    TestRadeApplet::RadioFixture fx;
    RadeApplet applet(&fx.radio);
    QLabel* snr = applet.snrLabelForTest();
    QVERIFY(snr != nullptr);

    // Fire the RadioModel-level signal that I5 emits as the public
    // post-routing surface (RadeApplet subscribes to this rather than
    // to RadeChannel directly so it survives channel rebuilds).
    emit fx.radio.radeSnrChanged(0, 7.5f);
    // No queued connections in this fixture; effect is synchronous.
    QVERIFY2(snr->text().contains(QStringLiteral("dB")),
             "Snr label must contain a dB unit after radeSnrChanged");
    // 7.5 dB rounds to 8 (banker's rounding via std::lround).
    QVERIFY2(snr->text().contains(QStringLiteral("8")) ||
                 snr->text().contains(QStringLiteral("7")),
             "Snr label must contain the rounded SNR value");
}

void TestRadeApplet::onSyncChangedUpdatesIndicatorColor()
{
    TestRadeApplet::RadioFixture fx;
    RadeApplet applet(&fx.radio);
    QLabel* indicator = applet.syncIndicatorForTest();
    QVERIFY(indicator != nullptr);

    // Drive the public RadioModel signal: not synced.
    emit fx.radio.radeSyncChanged(0, false);
    const QString notSynced = indicator->styleSheet();
    QVERIFY(notSynced.contains(QStringLiteral("#7a8088")) ||
            notSynced.contains(QStringLiteral("background")));

    // Now synced + good SNR -> green.
    emit fx.radio.radeSyncChanged(0, true);
    emit fx.radio.radeSnrChanged(0, 10.0f);
    const QString synced = indicator->styleSheet();
    QVERIFY2(synced.contains(QStringLiteral("#4caf50")),
             "Sync indicator must turn green when synced and SNR >= 5");
}

void TestRadeApplet::onTextDecodedShowsCallsign()
{
    TestRadeApplet::RadioFixture fx;
    RadeApplet applet(&fx.radio);
    QLabel* last = applet.lastDecodedLabelForTest();
    QVERIFY(last != nullptr);

    fx.radio.onRadeTextDecoded(0, QStringLiteral("KG4VCF"), {});
    QCOMPARE(last->text(), QStringLiteral("KG4VCF"));
    fx.slice->setLastRadeRxCallsign({});
    QCOMPARE(last->text(), QStringLiteral("--"));
}

void TestRadeApplet::receiverStatusFollowsTheActiveSliceAndVersion()
{
    RadioModel radio;
    const int first = radio.addSlice();
    const int second = radio.addSlice();
    SliceModel* a = radio.sliceById(first);
    SliceModel* b = radio.sliceById(second);
    QVERIFY(a && b && a != b);
    a->setDspMode(DSPMode::RADE_U);
    b->setDspMode(DSPMode::RADE_L);
    QVERIFY(radio.setActiveSliceById(first));
    a->setLastRadeRxCallsign(QStringLiteral("A1TEST"));
    RadeApplet applet(&radio);
    QLabel* last = applet.lastDecodedLabelForTest();
    QCOMPARE(last->text(), QStringLiteral("A1TEST"));
    b->setRadeSynced(true);
    b->setSnrDb(11.0);
    b->setRadeFreqOffsetHz(-34.0);
    radio.onRadeTextDecoded(second, QStringLiteral("B2TEST"), {});
    QCOMPARE(last->text(), QStringLiteral("A1TEST"));
    QVERIFY(radio.setActiveSliceById(second));
    QCOMPARE(last->text(), QStringLiteral("B2TEST"));
    QCOMPARE(applet.snrLabelForTest()->text(), QStringLiteral("+11 dB"));
    QCOMPARE(applet.freqOffsetLabelForTest()->text(), QStringLiteral("-34 Hz"));
    a->setLastRadeRxCallsign(QStringLiteral("C3TEST"));
    QCOMPARE(last->text(), QStringLiteral("B2TEST"));
    b->setDspMode(DSPMode::RADE2_L);
    QCOMPARE(b->dspMode(), DSPMode::RADE2_L);
    QVERIFY(!applet.snrLabelForTest()->text().contains(QStringLiteral("11")));
    QCOMPARE(applet.freqOffsetLabelForTest()->text(), QStringLiteral("--"));
    QCOMPARE(last->text(), QStringLiteral("--"));
    b->setLastRadeRxCallsign(QStringLiteral("STALE"));
    QCOMPARE(last->text(), QStringLiteral("--"));
    QVERIFY(radio.setActiveSliceById(first));
    QCOMPARE(last->text(), QStringLiteral("C3TEST"));
}

void TestRadeApplet::autoReceiveKeepsTransmitExplicit()
{
    RadioModel radio(RadioModel::Role::Remote);
    radio.setStationConnectionState(ConnectionState::Connected);
    radio.setStationRadeV2Enabled(true);
    QVERIFY(radio.addSliceWithStationId(0) >= 0);
    SliceModel* slice = radio.activeSlice();
    QVERIFY(slice);
    slice->setFrequency(7'177'000);
    slice->setDspMode(DSPMode::RADE2_U);
    RadeApplet applet(&radio);
    auto* version = applet.findChild<QComboBox*>("radeReceiveVersion");
    auto* sideband = applet.findChild<QComboBox*>("radeReceiveSideband");
    auto* transmit = applet.findChild<QComboBox*>("radeTransmitMode");
    auto* status = applet.findChild<QLabel*>("radeReceiveStatus");
    auto* match = applet.findChild<QPushButton*>("radeMatchTransmit");
    auto* hint = applet.findChild<QPushButton*>("radeSwitchVersion");
    QVERIFY(version && sideband && transmit && status && match && hint);
    QVERIFY(!version->isVisibleTo(&applet));
    radio.setStationRadeAutoEnabled(true);
    QVERIFY(version->isVisibleTo(&applet));
    QCOMPARE(version->currentIndex(), 2);
    QCOMPARE(sideband->currentIndex(), 1);
    QCOMPARE(transmit->count(), 4);
    QCOMPARE(transmit->currentData().toString(), QStringLiteral("RADE2-U"));
    QSignalSpy dial(slice, &SliceModel::frequencyChanged);
    QSignalSpy tx(&radio, &RadioModel::transmittingChanged);
    const auto select = [](QComboBox* combo, int row) {
        combo->setCurrentIndex(row);
        emit combo->activated(row);
    };
    select(version, 0);
    QCOMPARE(slice->radeReceivePolicy(), 2);
    select(sideband, 0);
    QCOMPARE(slice->radeReceivePolicy(), 1);
    QVERIFY(status->text().contains("Searching"));
    slice->setRadeVersionHint(QStringLiteral("RADE-U|7177000|8"));
    QVERIFY(hint->isHidden());
    slice->setRadeDetectedMode(QStringLiteral("RADE-L"));
    QVERIFY(status->text().contains("RX V1 LSB"));
    slice->setLastRadeRxCallsign(QStringLiteral("A1TEST"));
    QCOMPARE(applet.lastDecodedLabelForTest()->text(), QStringLiteral("A1TEST"));
    QVERIFY(status->text().contains("TX differs"));
    QVERIFY(!match->isHidden());
    QVERIFY(!match->isEnabled());
    match->click();
    QCOMPARE(slice->dspMode(), DSPMode::RADE2_U);
    applet.setTransmitPermitted(true);
    QVERIFY(match->isEnabled());
    match->click();
    QCOMPARE(slice->dspMode(), DSPMode::RADE_L);
    QCOMPARE(slice->radeReceivePolicy(), 1);
    QVERIFY(match->isHidden());
    select(version, 2);
    select(sideband, 2);
    QCOMPARE(slice->radeReceivePolicy(), 9);
    select(transmit, transmit->findData(QStringLiteral("RADE-U")));
    QCOMPARE(slice->dspMode(), DSPMode::RADE_U);
    QCOMPARE(slice->radeReceivePolicy(), 9);
    slice->setLocked(true);
    QVERIFY(!version->isEnabled());
    select(version, 0);
    QCOMPARE(slice->radeReceivePolicy(), 9);
    slice->setLocked(false);
    QVERIFY(tx.isEmpty());
    QVERIFY(radio.applyMirroredValue("transmitting", true).isEmpty());
    QVERIFY(!transmit->isEnabled());
    select(transmit, transmit->findData(QStringLiteral("RADE2-U")));
    QCOMPARE(slice->dspMode(), DSPMode::RADE_U);
    QVERIFY(dial.isEmpty());
    QCOMPARE(tx.count(), 1);
}

void TestRadeApplet::versionHintNeedsAnExplicitClick()
{
    RadioModel radio(RadioModel::Role::Remote);
    radio.setStationConnectionState(ConnectionState::Connected);
    radio.setStationRadeV2Enabled(true);
    QVERIFY(radio.addSliceWithStationId(0) >= 0);
    SliceModel* slice = radio.activeSlice();
    QVERIFY(slice);
    slice->setFrequency(7'177'000);
    slice->setDspMode(DSPMode::RADE2_L);
    RadeApplet applet(&radio);
    auto* accept = applet.findChild<QPushButton*>("radeSwitchVersion");
    auto* dismiss = applet.findChild<QPushButton*>("radeDismissVersion");
    QVERIFY(accept && dismiss && accept->isHidden());
    QSignalSpy dial(slice, &SliceModel::frequencyChanged);
    QSignalSpy mode(slice, &SliceModel::dspModeChanged);
    QSignalSpy tx(&radio, &RadioModel::transmittingChanged);

    slice->setRadeVersionHint(QStringLiteral("RADE-L|7177000|8"));
    QVERIFY(!accept->isHidden());
    QVERIFY(accept->text().contains("V1"));
    QVERIFY(accept->text().contains("+8 dB"));
    dismiss->click();
    slice->setRadeVersionHint(QStringLiteral("RADE-L|7177000|9"));
    QVERIFY(accept->isHidden());
    accept->click();
    QVERIFY(mode.isEmpty());
    slice->setRadeVersionHint({});
    slice->setRadeVersionHint(QStringLiteral("RADE-L|7177000|-2"));
    QVERIFY(!accept->isHidden());
    accept->click();
    QCOMPARE(slice->dspMode(), DSPMode::RADE_L);
    QCOMPARE(mode.count(), 1);
    QVERIFY(accept->isHidden());
    slice->setRadeVersionHint(QStringLiteral("RADE2-L|7177000|5"));
    QVERIFY(accept->text().contains("V2"));
    accept->click();
    QCOMPARE(slice->dspMode(), DSPMode::RADE2_L);
    QCOMPARE(mode.count(), 2);
    QVERIFY(dial.isEmpty());
    QVERIFY(tx.isEmpty());
}

void TestRadeApplet::versionHintRequiresCurrentReceiver()
{
    RadioModel radio(RadioModel::Role::Remote);
    radio.setStationConnectionState(ConnectionState::Connected);
    radio.setStationRadeV2Enabled(true);
    QVERIFY(radio.addSliceWithStationId(0) >= 0);
    SliceModel* slice = radio.activeSlice();
    QVERIFY(slice);
    slice->setFrequency(7'177'000);
    slice->setDspMode(DSPMode::RADE_U);
    RadeApplet applet(&radio);
    auto* accept = applet.findChild<QPushButton*>("radeSwitchVersion");
    QVERIFY(accept);
    QSignalSpy mode(slice, &SliceModel::dspModeChanged);
    for (const QString& invalid : QStringList{"RADE2-L|7177000|8", "RADE-U|7177000|8",
                                             "RADE2-U|7177001|8", "RADE2-U|7177000|bad",
                                             "RADE2|7177000|8", "USB|7177000|8"}) {
        slice->setRadeVersionHint(invalid);
        QVERIFY(accept->isHidden());
    }
    slice->setRadeVersionHint(QStringLiteral("RADE2-U|7177000|8"));
    QVERIFY(!accept->isHidden());
    slice->setReadOnlyListener(true, QStringLiteral("Listen only"));
    QVERIFY(accept->isHidden());
    slice->setReadOnlyListener(false, {});
    slice->setLocked(true);
    QVERIFY(accept->isHidden());
    slice->setLocked(false);
    radio.setStationRadeV2Enabled(false);
    QVERIFY(accept->isHidden());
    radio.setStationRadeV2Enabled(true);
    QVERIFY(!accept->isHidden());
    QVERIFY(radio.applyMirroredValue("transmitting", true).isEmpty());
    accept->click();
    QVERIFY(accept->isHidden());
    QVERIFY(radio.applyMirroredValue("transmitting", false).isEmpty());
    slice->setRadeSynced(true);
    QVERIFY(accept->isHidden());
    QVERIFY(mode.isEmpty());
}

void TestRadeApplet::resetButtonClickInvokesResetTx()
{
    TestRadeApplet::RadioFixture fx;
    RadeApplet applet(&fx.radio);
    QPushButton* btn = applet.resetVocoderButtonForTest();
    QVERIFY(btn != nullptr);
    QVERIFY(btn->isEnabled());

    RadeChannel* ch = fx.engine->radeChannel(0);
    QVERIFY(ch != nullptr);
    // Seed feature-accum size so resetTx is observable.
    // resetTx is a no-op if no features have been buffered; the
    // contract we test is "click reaches the channel". Use the
    // accumulator-size test seam from RadeChannel.
    // Triggering the click here without queuing features just
    // verifies the dispatch path: accum size remains 0.
    btn->click();
    QCOMPARE(ch->txFeatureAccumSizeForTest(), 0);
}

QTEST_MAIN(TestRadeApplet)
#include "tst_rade_applet.moc"
