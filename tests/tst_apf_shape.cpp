// tests/tst_apf_shape.cpp  (NereusSDR)
//
// no-port-check: NereusSDR-original test. The CW peak filter's type,
// bandwidth and gain in a remote window: Setup > DSP > CW and the slice flag
// set them on the Core, and an older Core leaves them disabled with the
// reason.
//
// Setting NEREUS_APF_CAPTURE_DIR saves pictures of Setup > DSP > CW, the
// flag and the searchable action list there. No window is put on the screen.
//
// Modification history (NereusSDR):
//   2026-12-25 - New test file. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.

#include <QtTest/QtTest>
#include <QLabel>
#include <QComboBox>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QLoggingCategory>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QTemporaryDir>

#include <memory>

#include "OperatorWording.h"
#include "core/AppSettings.h"
#include "core/ControlRanges.h"
#include "core/session/SessionMessages.h"
#include "core/session/StationCapabilities.h"
#include "core/session/StationClient.h"
#include "core/session/StationServer.h"
#include "core/settings/SettingsProxy.h"
#include "fakes/ConnectableRadioModel.h"
#include "fakes/LoopbackTransport.h"
#include "fakes/UpgradedCoreToken.h"
#include "gui/SetupDialog.h"
#include "gui/setup/ActionSearchCombo.h"
#include "gui/setup/DspSetupPages.h"
#include "gui/styles/AppTheme.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/widgets/VfoWidget.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;
using NereusSDR::Test::ConnectableRadioModel;
using NereusSDR::Test::LoopbackTransport;

namespace {

struct Shape {
    Shape(const QWidget& page, const char* type, const char* width, const char* gainName)
        : type(page.findChild<QComboBox*>(QLatin1String(type)))
        , bandwidth(page.findChild<QSlider*>(QLatin1String(width)))
        , gain(page.findChild<QSlider*>(QLatin1String(gainName)))
    {
    }
    bool found() const { return type && bandwidth && gain; }
    QList<QWidget*> all() const { return {type, bandwidth, gain}; }
    QComboBox* type;
    QSlider* bandwidth;
    QSlider* gain;
};

Shape onSetup(const QWidget& page)
{
    return {page, "apfTypeCombo", "apfBandwidthSlider", "apfGainSlider"};
}

Shape onFlag(const QWidget& flag)
{
    return {flag, "apfFlagTypeCombo", "apfFlagBandwidthSlider", "apfFlagGainSlider"};
}

// What an app or Core without the feature puts on the wire: a hello that
// does not name it.
QByteArray withoutApfShape(const QByteArray& wire)
{
    QJsonObject message = QJsonDocument::fromJson(wire).object();
    QJsonObject features = message.value(QStringLiteral("features")).toObject();
    if (!features.contains(QStringLiteral("apfShape"))) { return wire; }
    features.remove(QStringLiteral("apfShape"));
    message.insert(QStringLiteral("features"), features);
    return QJsonDocument(message).toJson(QJsonDocument::Compact);
}

struct Session {
    Session(RadioModel* core, const QString& securityDir, QObject* parent)
        : settings(settingsDir.filePath(QStringLiteral("NereusSDR.settings")))
    {
        server = std::make_unique<StationServer>(
            core, settings, NereusSDR::Test::seedUpgradedCoreToken(securityDir));
        client = std::make_unique<StationClient>(&window, &proxy);
        coreEnd = new LoopbackTransport(QStringLiteral("station-end"), parent);
        windowEnd = new LoopbackTransport(QStringLiteral("client-end"), parent);
        coreEnd->linkTo(windowEnd);
    }
    bool connect()
    {
        QSignalSpy completed(client.get(), &StationClient::handshakeComplete);
        client->startSession(windowEnd, server->token());
        server->acceptTransport(coreEnd);
        return completed.wait(5000) || completed.count() == 1;
    }
    QTemporaryDir settingsDir;
    AppSettings settings;
    std::unique_ptr<StationServer> server;
    RadioModel window{RadioModel::Role::Remote};
    SettingsProxy proxy;
    std::unique_ptr<StationClient> client;
    LoopbackTransport* coreEnd = nullptr;
    LoopbackTransport* windowEnd = nullptr;
};

// Keeps every window of a capture off the screen, popups included.
class KeepOffScreen final : public QObject {
public:
    KeepOffScreen() { qApp->installEventFilter(this); }
    ~KeepOffScreen() override { qApp->removeEventFilter(this); }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Polish) {
            if (auto* widget = qobject_cast<QWidget*>(watched); widget && widget->isWindow()) {
                widget->setAttribute(Qt::WA_DontShowOnScreen, true);
            }
        }
        return false;
    }
};

} // namespace

class TstApfShape : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.*.debug=false"));
        QVERIFY(m_securityDir.isValid());
    }

    void init() { AppSettings::instance().clear(); }

    void aRemoteWindowSetsTheCoresPeakFilter()
    {
        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        SliceModel* coreSlice = harness->model().sliceById(0);
        QVERIFY(coreSlice);
        coreSlice->setApfBandwidthHz(80);
        Session s(&harness->model(), m_securityDir.path(), this);
        QVERIFY(s.connect());
        QCOMPARE(s.client->capabilities().apfShapeVersion, 1);
        QTRY_VERIFY(s.window.activeSlice() != nullptr);
        QTRY_COMPARE(s.window.activeSlice()->apfBandwidthHz(), 80);

        CwSetupPage page(&s.window);
        const Shape shape = onSetup(page);
        QVERIFY(shape.found());
        for (QWidget* w : shape.all()) { QVERIFY(w->isEnabled()); }
        QCOMPARE(shape.type->currentIndex(), ControlRanges::kApfTypeDefault);
        shape.type->setCurrentIndex(1);
        shape.bandwidth->setValue(35);
        shape.gain->setValue(60);
        QTRY_COMPARE(coreSlice->apfType(), 1);
        QTRY_COMPARE(coreSlice->apfBandwidthHz(), 35);
        QTRY_COMPARE(coreSlice->apfGain(), 60);

        coreSlice->setApfBandwidthHz(120);
        QTRY_COMPARE(shape.bandwidth->value(), 120);
    }

    // Neither side can use them when one is older: the window's controls are
    // disabled with the reason and it writes nothing; the Core refuses a
    // write from an app that did not ask for them.
    void anOlderCoreLeavesThemDisabledWithTheReason()
    {
        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        SliceModel* coreSlice = harness->model().sliceById(0);
        QVERIFY(coreSlice);
        coreSlice->setApfBandwidthHz(80);
        Session s(&harness->model(), m_securityDir.path(), this);
        s.coreEnd->setRewritesIncoming(withoutApfShape);
        QVERIFY(s.connect());
        QCOMPARE(s.client->capabilities().apfShapeVersion, 0);
        QTRY_VERIFY(s.window.activeSlice() != nullptr);
        // What an older Core runs: the bi-quad, at no gain.
        QCOMPARE(s.window.activeSlice()->apfType(), ControlRanges::kApfTypeBiQuad);
        QCOMPARE(s.window.activeSlice()->apfGain(), 0);

        CwSetupPage page(&s.window);
        VfoWidget flag;
        flag.setRadioModel(&s.window);
        const Shape setup = onSetup(page);
        const Shape onTheFlag = onFlag(flag);
        QVERIFY(setup.found());
        QVERIFY(onTheFlag.found());
        const QString reason = s.window.apfShapeUnavailableReason();
        QVERIFY(OperatorWording::isPlain(reason));
        for (QWidget* w : setup.all() + onTheFlag.all()) {
            QVERIFY(!w->isEnabled());
            QCOMPARE(w->toolTip(), reason);
        }
        // And in the page, not only on hover.
        auto* note = page.findChild<QLabel*>(QStringLiteral("apfUnavailableNote"));
        QVERIFY(note && !note->isHidden());
        QCOMPARE(note->text(), reason);
        CwSetupPage current(&harness->model());
        QVERIFY(current.findChild<QLabel*>(QStringLiteral("apfUnavailableNote"))->isHidden());
        // The switch and the center still work there.
        auto* enable = page.findChild<QPushButton*>(QStringLiteral("apfEnableButton"));
        auto* center = page.findChild<QSlider*>(QStringLiteral("apfCenterSlider"));
        QVERIFY(enable && enable->isEnabled());
        QVERIFY(center && center->isEnabled());

        s.window.activeSlice()->setApfBandwidthHz(50);
        enable->setChecked(true);
        QTRY_VERIFY(coreSlice->apfEnabled());
        QCOMPARE(coreSlice->apfBandwidthHz(), 80);
        QCOMPARE(coreSlice->apfType(), ControlRanges::kApfTypeDefault);

        const MirrorUpdate write{0, "apfGain", MirrorWireKind::Int64, QVariant(qlonglong(50))};
        s.windowEnd->sendText(SessionMessages::encode(
            SessionMessages::propertyWrite("slice:0", {write}, 9001)));
        const auto answer = [&s]() -> QString {
            for (const QByteArray& wire : s.windowEnd->received()) {
                SessionMessage message;
                if (SessionMessages::decode(wire, &message)
                    && message.kind == SessionMessageKind::PropertyResult
                    && message.writeId == 9001 && !message.propertyResults.isEmpty()
                    && !message.propertyResults.first().accepted) {
                    return message.propertyResults.first().reason;
                }
            }
            return {};
        };
        QTRY_COMPARE(answer(),
                     QStringLiteral("Update this app to change the CW peak filter settings on this Core."));
        QCOMPARE(coreSlice->apfGain(), 0);

        // The same window on an updated Core opens them, without a rebuild.
        StationCapabilities caps = s.client->capabilities();
        caps.apfShapeVersion = 1;
        s.window.applyStationCapabilities(caps);
        for (QWidget* w : setup.all() + onTheFlag.all()) {
            QVERIFY(w->isEnabled());
            QVERIFY(w->toolTip() != reason);
        }
    }

    void captures()
    {
        const QString dir = qEnvironmentVariable("NEREUS_APF_CAPTURE_DIR");
        if (dir.isEmpty()) { QSKIP("set NEREUS_APF_CAPTURE_DIR to save pictures"); }
        QVERIFY(QDir().mkpath(dir));
        const KeepOffScreen offScreen;
        WorkspacePreview::setEnabledForTest(true);
        applyWorkspacePalette(*qApp);
        const auto save = [&dir](QWidget& widget, const QString& name) {
            return widget.grab().save(QDir(dir).filePath(name + QStringLiteral(".png")));
        };
        RadioModel local;
        local.addSlice();
        RadioModel older(RadioModel::Role::Remote);
        older.addSliceWithStationId(0);
        older.applyStationCapabilities(StationCapabilities{});
        // As StationClient shows an older Core's peak filter.
        older.activeSlice()->setApfType(ControlRanges::kApfTypeBiQuad);
        const struct { RadioModel* model; const char* name; } shots[] = {
            {&local, "local"}, {&older, "older-core"}};
        for (const auto& shot : shots) {
            const QString name = QLatin1String(shot.name);
            shot.model->activeSlice()->setApfEnabled(true);
            SetupDialog dialog(shot.model);
            dialog.selectPage(QStringLiteral("CW"));
            dialog.show();
            auto* page = dialog.findChild<CwSetupPage*>();
            QVERIFY(page);
            QTest::qWait(200);
            if (auto* area = page->findChild<QScrollArea*>()) {
                area->ensureWidgetVisible(onSetup(*page).gain);
            }
            QTest::qWait(100);
            QVERIFY(save(dialog, QStringLiteral("setup-cw-") + name));

            QWidget behind;
            behind.setStyleSheet(QStringLiteral("background: #101010;"));
            auto* flag = new VfoWidget(&behind);
            flag->setRadioModel(shot.model);
            flag->setMode(DSPMode::CWU);
            flag->setApfEnabled(true);
            flag->showTab(VfoWidget::Tab::Dsp);
            behind.show();
            QTest::qWait(200);
            flag->adjustSize();
            behind.resize(flag->size());
            QTest::qWait(100);
            QVERIFY(save(behind, QStringLiteral("flag-cw-apf-") + name));
        }

        SetupDialog midi(&local);
        midi.selectPage(QStringLiteral("MIDI"));
        midi.show();
        QTest::qWait(200);
        QVERIFY(save(midi, QStringLiteral("setup-midi")));
        ActionSearchCombo* combo = midi.findChild<ActionSearchCombo*>();
        QVERIFY(combo);
        combo->showPopup();
        QTest::qWait(100);
        auto* search = combo->findChild<QLineEdit*>(QStringLiteral("actionSearchField"));
        QVERIFY(search);
        QVERIFY(save(*search->window(), QStringLiteral("action-list-all")));
        search->setText(QStringLiteral("break"));
        QTest::qWait(100);
        QVERIFY(save(*search->window(), QStringLiteral("action-list-search")));
        combo->hidePopup();
    }

private:
    QTemporaryDir m_securityDir;
};

QTEST_MAIN(TstApfShape)
#include "tst_apf_shape.moc"
