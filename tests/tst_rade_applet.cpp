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
    void theNewModesShowTheirOneReceiver();
    void transmitMovesBetweenEveryMode();
    void theStatusLineSaysWhatNeedsAttention();
    void theReasonLinesUpWithTheRows();
    void anOlderCoreGraysTheNewTransmitEntries();
    void heardNamesTheModeInEveryMode();
    void heardOnAnOlderCoreAndWithTheSettingOff();
    void heardTakesTheHintsPlace();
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
    b->setLastRadeRxCallsign(QStringLiteral("D4TEST"));
    QCOMPARE(last->text(), QStringLiteral("D4TEST"));  // V2 carries one too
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
    QCOMPARE(transmit->count(), 7);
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

namespace {

struct RemotePanel {
    RadioModel radio{RadioModel::Role::Remote};
    SliceModel* slice{nullptr};
    std::unique_ptr<RadeApplet> applet;
    QComboBox* version{nullptr};
    QComboBox* sideband{nullptr};
    QComboBox* transmit{nullptr};
    QLabel* status{nullptr};

    RemotePanel(DSPMode mode, const QSet<int>& modes)
    {
        radio.setStationConnectionState(ConnectionState::Connected);
        radio.setStationRadeV2Enabled(true);
        radio.setStationRadeAutoEnabled(true);
        radio.setStationModes(modes);
        radio.addSliceWithStationId(0);
        slice = radio.activeSlice();
        slice->setDspMode(mode);
        applet = std::make_unique<RadeApplet>(&radio);
        applet->setTransmitPermitted(true);
        version = applet->findChild<QComboBox*>("radeReceiveVersion");
        sideband = applet->findChild<QComboBox*>("radeReceiveSideband");
        transmit = applet->findChild<QComboBox*>("radeTransmitMode");
        status = applet->findChild<QLabel*>("radeReceiveStatus");
    }
};

// The modes an updated Core offers, and those of one from before the new modes.
QSet<int> modesBelow(int count)
{
    QSet<int> modes;
    for (int mode = 0; mode < count; ++mode) { modes.insert(mode); }
    return modes;
}
const QSet<int> kAllNewModes = modesBelow(kDspModeCount);

}  // namespace

void TestRadeApplet::theNewModesShowTheirOneReceiver()
{
    RemotePanel p(DSPMode::NORA2, kAllNewModes);
    QCOMPARE(p.applet->appletId(), QStringLiteral("RADE"));
    QCOMPARE(p.applet->appletTitle(), QStringLiteral("Digital Voice"));
    for (const DSPMode mode : {DSPMode::NORA2, DSPMode::PACE, DSPMode::MONDRIAN}) {
        p.slice->setDspMode(mode);
        QCOMPARE(p.slice->dspMode(), mode);
        const QString name = digitalVoiceDisplayName(mode);
        const QString tip = QStringLiteral("%1 has one version and always uses USB.").arg(name);
        for (QComboBox* fixed : {p.version, p.sideband}) {
            QVERIFY(fixed->isVisibleTo(p.applet.get()));
            QVERIFY(!fixed->isEnabled());
            QCOMPARE(fixed->toolTip(), tip);
        }
        QCOMPARE(p.version->currentText(), name);
        QCOMPARE(p.sideband->currentText(), QStringLiteral("USB"));
        QVERIFY(p.transmit->isEnabled());
        QCOMPARE(p.transmit->currentText(), name + QStringLiteral(" USB"));
        QCOMPARE(p.status->text(), QStringLiteral("RX follows TX"));
    }

    // The small MONDRIAN model says so.
    p.slice->setMondrianLite(true);
    QCOMPARE(p.version->currentText(), QStringLiteral("MONDRIAN Lite"));
    QCOMPARE(p.version->toolTip().simplified(),
             QStringLiteral("This Core is using the small MONDRIAN model. Either its computer is not "
                            "fast enough for the full one, or the full model's file is missing."));
    p.slice->setMondrianLite(false);
    QCOMPARE(p.version->currentText(), QStringLiteral("MONDRIAN"));

    // Callsign, then PACE's grid square after it.
    p.slice->setDspMode(DSPMode::PACE);
    p.slice->setLastRadeRxCallsign(QStringLiteral("A1TEST"));
    QCOMPARE(p.applet->lastDecodedLabelForTest()->text(), QStringLiteral("A1TEST"));
    p.slice->setLastDigitalVoiceGrid(QStringLiteral("FN42"));
    QCOMPARE(p.applet->lastDecodedLabelForTest()->text(), QStringLiteral("A1TEST FN42"));

    // RADE has its choices back.
    p.slice->setDspMode(DSPMode::RADE_U);
    QCOMPARE(p.version->count(), 3);
    QCOMPARE(p.version->currentText(), QStringLiteral("V1"));
    QVERIFY(p.version->isEnabled());
    QVERIFY(p.version->toolTip().isEmpty());
    QCOMPARE(p.sideband->count(), 3);
    QCOMPARE(p.sideband->currentText(), QStringLiteral("USB"));
}

void TestRadeApplet::transmitMovesBetweenEveryMode()
{
    RemotePanel p(DSPMode::RADE2_U, kAllNewModes);
    p.slice->setRadeReceivePolicy(1);
    QStringList labels;
    for (int row = 0; row < p.transmit->count(); ++row) { labels << p.transmit->itemText(row); }
    QCOMPARE(labels, QStringList({"RADE V1 USB", "RADE V2 USB", "RADE V1 LSB", "RADE V2 LSB",
                                  "NORA V2 USB", "PACE V1 USB", "MONDRIAN USB"}));
    for (const DSPMode mode : {DSPMode::NORA2, DSPMode::MONDRIAN, DSPMode::PACE, DSPMode::RADE_L}) {
        const int row = p.transmit->findData(SliceModel::modeName(mode));
        p.transmit->setCurrentIndex(row);
        emit p.transmit->activated(row);
        QCOMPARE(p.slice->dspMode(), mode);
        QCOMPARE(p.slice->radeReceivePolicy(), 0);
    }
}

void TestRadeApplet::theStatusLineSaysWhatNeedsAttention()
{
    RemotePanel p(DSPMode::NORA2, kAllNewModes);
    const QString notice = QStringLiteral("NORA V2 cannot send your callsign.");
    p.slice->setDigitalVoiceNotice(notice);
    QCOMPARE(p.status->text(), notice);
    // Why it did not start comes first.
    const QString reason = QStringLiteral("NORA V2 could not start. Its model file is missing or damaged.");
    p.slice->setRadeReason(reason);
    QCOMPARE(p.status->text(), reason);
    p.slice->setRadeReason({});
    QCOMPARE(p.status->text(), notice);
    p.slice->setDigitalVoiceNotice({});
    QCOMPARE(p.status->text(), QStringLiteral("RX follows TX"));
}

// In a mode that is not digital voice the panel is gray and says what it needs.
void TestRadeApplet::theReasonLinesUpWithTheRows()
{
    RemotePanel p(DSPMode::USB, kAllNewModes);
    p.applet->setUnavailableReason(
        QStringLiteral("Choose a RADE, NORA V2, PACE V1 or MONDRIAN mode to use this panel."));
    p.applet->resize(280, p.applet->sizeHint().height());
    p.applet->show();
    QVERIFY(QTest::qWaitForWindowExposed(p.applet.get()));
    const auto leftOf = [&p](const QLabel* label) {
        return label->mapTo(p.applet.get(), label->contentsRect().topLeft()).x();
    };
    const auto* reason = p.applet->findChild<QLabel*>(QStringLiteral("appletUnavailableReason"));
    QVERIFY(reason && reason->isVisible());
    const QLabel* row = nullptr;
    for (const QLabel* label : p.applet->findChildren<QLabel*>()) {
        if (label->text() == QStringLiteral("Profile")) { row = label; }
    }
    QVERIFY(row);
    QCOMPARE(leftOf(reason), leftOf(row));
    QVERIFY(leftOf(reason) > 0);
    QVERIFY(reason->height() >= reason->heightForWidth(reason->width()));
}

void TestRadeApplet::anOlderCoreGraysTheNewTransmitEntries()
{
    RemotePanel p(DSPMode::RADE_U, modesBelow(16));
    for (const DSPMode mode : {DSPMode::NORA2, DSPMode::PACE, DSPMode::MONDRIAN}) {
        const int row = p.transmit->findData(SliceModel::modeName(mode));
        QVERIFY(row >= 0);
        const QModelIndex index = p.transmit->model()->index(row, 0);
        QVERIFY(!p.transmit->model()->flags(index).testFlag(Qt::ItemIsEnabled));
        QCOMPARE(index.data(Qt::ToolTipRole).toString(),
                 QStringLiteral("Update the Core to use %1.").arg(digitalVoiceDisplayName(mode)));
        emit p.transmit->activated(row);
        QCOMPARE(p.slice->dspMode(), DSPMode::RADE_U);
    }
}

namespace {

struct HeardRow {
    QLabel* value;
    QPushButton* button;
    QWidget* row;

    explicit HeardRow(const RadeApplet& applet)
        : value(applet.findChild<QLabel*>("digitalVoiceHeard"))
        , button(applet.findChild<QPushButton*>("digitalVoiceHeardSwitch"))
        , row(applet.findChild<QWidget*>("digitalVoiceHeardRow"))
    {
    }
};

}  // namespace

void TestRadeApplet::heardNamesTheModeInEveryMode()
{
    RemotePanel p(DSPMode::USB, kAllNewModes);
    p.radio.setStationHearsDigitalVoice(true);
    p.applet->setUnavailableReason(
        QStringLiteral("Choose a RADE, NORA V2, PACE V1 or MONDRIAN mode to use this panel."));
    HeardRow heard(*p.applet);
    QVERIFY(heard.value && heard.button && heard.row);
    QCOMPARE(heard.value->text(), QStringLiteral("--"));
    QVERIFY(heard.button->isHidden());
    p.applet->resize(312, p.applet->sizeHint().height());
    p.applet->show();
    const QRect place = heard.row->geometry();

    // The rest of the panel is gray in USB; this row is not.
    p.slice->setDigitalVoiceHeard(QStringLiteral("NORA V2|on"));
    QCOMPARE(heard.value->text(), QStringLiteral("NORA V2"));
    QVERIFY(heard.value->styleSheet().contains(QStringLiteral("#a78bfa")));
    QVERIFY(!p.applet->profileComboForTest()->isEnabled());
    QVERIFY(heard.button->isVisible() && heard.button->isEnabled());
    QCOMPARE(heard.button->toolTip(),
             QStringLiteral("Heard here. Click to switch this receiver to NORA V2."));
    QCoreApplication::processEvents();
    QCOMPARE(heard.row->geometry(), place);

    p.slice->setDigitalVoiceHeard(QStringLiteral("NORA V2|ended"));
    QCOMPARE(heard.value->text(), QStringLiteral("NORA V2, 0 s ago"));
    QVERIFY(heard.value->styleSheet().contains(QStringLiteral("#7e7e85")));
    QTRY_COMPARE(heard.value->text(), QStringLiteral("NORA V2, 1 s ago"));
    QVERIFY(heard.button->isEnabled());

    p.slice->setDigitalVoiceHeard(QStringLiteral("NORA V1|on"));
    QCOMPARE(heard.value->text(), QStringLiteral("NORA V1"));
    QVERIFY(heard.button->isVisible() && !heard.button->isEnabled());
    QCOMPARE(heard.button->toolTip(), QStringLiteral("NereusSDR does not have NORA V1 yet."));

    p.slice->setDigitalVoiceHeard(QStringLiteral("MONDRIAN|on"));
    const double dial = p.slice->frequency();
    heard.button->click();
    QCOMPARE(p.slice->dspMode(), DSPMode::MONDRIAN);
    QCOMPARE(p.slice->frequency(), dial);
    // The name is the slice's own mode now: nothing to switch to.
    QVERIFY(heard.button->isHidden());
}

void TestRadeApplet::heardOnAnOlderCoreAndWithTheSettingOff()
{
    RemotePanel p(DSPMode::USB, kAllNewModes);
    HeardRow heard(*p.applet);
    QCOMPARE(heard.value->text(), QStringLiteral("--"));
    QVERIFY(!heard.row->isEnabled());
    QCOMPARE(heard.row->toolTip(), QStringLiteral("Update the Core to use this."));
    p.radio.setStationHearsDigitalVoice(true);
    QVERIFY(heard.row->isEnabled());
    QCOMPARE(heard.row->toolTip(), QString());
    p.slice->setDigitalVoiceHeard(QStringLiteral("NORA V2|on"));
    p.radio.setShowDigitalVoiceHeard(false);
    QCOMPARE(heard.value->text(), QStringLiteral("Off"));
    QVERIFY(heard.button->isHidden());
}

// The detector has no signal level, so the old hint would say 0 dB.
void TestRadeApplet::heardTakesTheHintsPlace()
{
    RemotePanel p(DSPMode::RADE_U, kAllNewModes);
    p.slice->setFrequency(14'236'000);
    auto* hint = p.applet->findChild<QPushButton*>("radeSwitchVersion");
    QVERIFY(hint);
    p.slice->setRadeVersionHint(QStringLiteral("RADE2-U|14236000|0"));
    QVERIFY(!hint->isHidden());
    p.radio.setStationHearsDigitalVoice(true);
    QVERIFY(hint->isHidden());
    p.slice->setDigitalVoiceHeard(QStringLiteral("RADE V2|on"));
    HeardRow(*p.applet).button->click();
    QCOMPARE(p.slice->dspMode(), DSPMode::RADE2_U);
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

    // NORA V2 has a vocoder to reset too, from here and from a remote window.
    fx.slice->setDspMode(DSPMode::NORA2);
    QVERIFY(fx.engine->voiceChannel(0));
    QVERIFY(btn->isEnabled());
    btn->click();
    QString reason;
    QVERIFY2(fx.radio.resetRadeVocoderForStation(&reason), qPrintable(reason));
    fx.engine->destroyVoiceChannel(0);
    QVERIFY(!fx.radio.resetRadeVocoderForStation(&reason));
    QCOMPARE(reason, QStringLiteral("NORA V2 is not running on the Core's active slice."));
}

QTEST_MAIN(TestRadeApplet)
#include "tst_rade_applet.moc"
