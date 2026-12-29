// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original UI test. Synthetic frames only.
// 2026-12-12 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include "core/accessories/HfAutoControl.h"
#include "core/accessories/HfAutoMonitor.h"
#include "gui/applets/HfAutoPanel.h"
#include "gui/instruments/BarInstrument.h"
#include "gui/styles/AppTheme.h"
#include "gui/styles/WorkspacePreview.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QMenu>
#include <QLabel>
#include <QPushButton>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

using namespace NereusSDR;

namespace {
// Pictures are taken without a window on the screen.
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

class HfAutoPanelTest : public QObject {
    Q_OBJECT
private slots:
    void sharedBarsAndIsolatedPreview()
    {
        HfAutoMonitor input;
        QWidget host;
        host.setUpdatesEnabled(false); // test state and input rather than GPU presentation
        auto* dialog = hfAutoPanel(&input, true, &host);
        auto* view = hfAutoPanel(&input, false, &host);
        auto* preview = hfAutoPanel(nullptr, false, &host);
        auto* status = dialog->findChild<QLabel*>(QStringLiteral("hfAutoStatus"));
        auto* power = static_cast<BarInstrument*>(view->findChild<QWidget*>(QStringLiteral("hfAutoPower")));
        auto* swr = static_cast<BarInstrument*>(view->findChild<QWidget*>(QStringLiteral("hfAutoSwr")));
        auto* mode = dialog->findChild<QLabel*>(QStringLiteral("hfAutoMode"));
        auto* draft = preview->findChild<QLabel*>(QStringLiteral("hfAutoStatus"));
        QVERIFY(status && power && swr && mode && draft);
        QVERIFY(!preview->findChild<QPushButton*>());
        // The large watts stand clear of the scale's numbers.
        QVERIFY(power->height() >= power->sizeHint().height() + 6);
        QPushButton* demo = nullptr;
        QPushButton* stop = nullptr;
        for (auto* button : dialog->findChildren<QPushButton*>()) {
            if (button->text() == QStringLiteral("Demo")) { demo = button; }
            if (button->text() == QStringLiteral("Stop")) { stop = button; }
        }
        QVERIFY(demo && stop);
        host.show();
        demo->click();
        QTRY_VERIFY(power->hasValue() && swr->hasValue());
        QCOMPARE(power->value(), 42.0);
        QCOMPARE(swr->value(), 1.26);
        QTRY_VERIFY(status->text().contains(QStringLiteral("synthetic")));
        QVERIFY(status->text().contains(QStringLiteral("report age")));
        QVERIFY(mode->text().contains(QStringLiteral("14.180")));
        QVERIFY(draft->text().contains(QStringLiteral("Preview")));
        QVERIFY(input.snapshot().isEmpty());
        QTRY_VERIFY(stop->isEnabled());
        stop->click();
        QTRY_VERIFY(!power->hasValue() && !swr->hasValue());
        QCOMPARE(input.source(), HfAutoMonitor::Source::Idle);
    }

    void remoteOnlyOnDemand()
    {
        HfAutoMonitor input;
        input.offerCore(true);
        QWidget host;
        host.setUpdatesEnabled(false); // test state and input rather than GPU presentation
        auto* panel = hfAutoPanel(&input, true, &host);
        auto* choices = panel->findChild<QComboBox*>();
        QVERIFY(choices);
        host.show();
        choices->setCurrentIndex(1);
        QSignalSpy reads(&input, &HfAutoMonitor::readCore);
        for (auto* button : panel->findChildren<QPushButton*>()) {
            if (button->text() == QStringLiteral("Start")) { button->click(); }
        }
        QCOMPARE(input.source(), HfAutoMonitor::Source::Core);
        QTRY_VERIFY(!reads.isEmpty());
        panel->hide();
        reads.clear();
        auto* timer = panel->findChild<QTimer*>(QString(), Qt::FindDirectChildrenOnly);
        QVERIFY(timer);
        QVERIFY(QMetaObject::invokeMethod(timer, "timeout"));
        QVERIFY(reads.isEmpty());
        input.offerCore(false);
        QCOMPARE(input.source(), HfAutoMonitor::Source::Idle);
    }

    void buttonsSayWhyTheyAreOff()
    {
        HfAutoMonitor input;
        QWidget host;
        host.setUpdatesEnabled(false);
        auto* panel = hfAutoPanel(&input, true, &host);
        // The container meter keeps to the readings.
        QVERIFY(!hfAutoPanel(&input, false, &host)->findChild<QCheckBox*>());
        const auto* untried = panel->findChild<QLabel*>(QStringLiteral("hfAutoUntried"));
        QVERIFY(untried && untried->text().contains(QStringLiteral("not been tried on a real tuner")));
        const QStringList names{QStringLiteral("hfAutoAllow"), QStringLiteral("hfAutoAuto"),
            QStringLiteral("hfAutoBypass"), QStringLiteral("hfAutoAnt1"), QStringLiteral("hfAutoAnt2"),
            QStringLiteral("hfAutoAnt3"), QStringLiteral("hfAutoSetFrequency"), QStringLiteral("hfAutoFollow")};
        host.show();
        const auto allSay = [&](const QString& words, const QStringList& except = {}) {
            for (const auto& name : names) {
                auto* control = panel->findChild<QWidget*>(name);
                if (!control || control->isEnabled() != except.contains(name)
                    || (!except.contains(name) && !control->toolTip().contains(words))) {
                    return false;
                }
            }
            return true;
        };
        QVERIFY(allSay(QStringLiteral("click Start")));
        input.demo();
        QTRY_VERIFY(allSay(QStringLiteral("recorded data")));
        input.offerCore(true);
        input.chooseCore();
        QTRY_VERIFY(allSay(QStringLiteral("Update the Core")));
        // A Core that offers its tuner, with control still off there.
        input.control()->offerCore(true);
        const auto reply = [&](const char* json) {
            QVERIFY(input.control()->beginRequest(9));
            input.control()->acceptReply(9, QString::fromLatin1(json));
        };
        reply(R"({"allowed":false,"following":false,"refusal":"Turn on Allow control first.",)"
              R"("frequencyRefusal":"Turn on Allow control first.","status":""})");
        QTRY_VERIFY(allSay(QStringLiteral("Allow control"), {names.first()}));
        QVERIFY(input.control()->beginRequest(10));
        input.control()->acceptReply(10, QStringLiteral(
            R"({"allowed":true,"following":false,"refusal":"","frequencyRefusal":"","status":""})"));
        QTRY_VERIFY(allSay({}, names));
        QSignalSpy requests(input.control(), &HfAutoControl::requestCore);
        panel->findChild<QPushButton*>(QStringLiteral("hfAutoAnt2"))->click();
        QVERIFY(!requests.isEmpty());
        QVERIFY(requests.last().at(0).toString().contains(QStringLiteral("antenna2")));
    }

    // The dialog in the black look, for looking at. NEREUS_GEAR_CAPTURE_DIR
    // names the folder; run with QT_QPA_PLATFORM=windows for real fonts.
    void captures()
    {
        const QString dir = qEnvironmentVariable("NEREUS_GEAR_CAPTURE_DIR");
        if (dir.isEmpty()) { QSKIP("set NEREUS_GEAR_CAPTURE_DIR to save pictures"); }
        QVERIFY(QDir().mkpath(dir));
        const KeepOffScreen offScreen;
        WorkspacePreview::setEnabledForTest(true);
        applyWorkspacePalette(*qApp);
        // The Core's side of the link, played here.
        QJsonObject tuner{{"allowed", true}, {"following", false}, {"refusal", ""},
                          {"frequencyRefusal", ""}, {"status", ""}};
        QByteArray frame = QByteArray::fromHex("77013764000400802a007ec1");
        const auto shoot = [&](HfAutoMonitor& input, const char* name, const QString& error = {}) {
            QWidget owner;
            QMenu menu;
            registerHfAutoTools(&menu, &input, &owner);
            menu.actions().first()->trigger();
            auto* dialog = owner.findChild<QDialog*>();
            QVERIFY(dialog);
            QTest::qWait(900);
            if (!error.isEmpty()) {
                // The words a busy port gives, without opening a real port.
                auto* note = dialog->findChild<QLabel*>(QStringLiteral("hfAutoNote"));
                QVERIFY(note);
                note->setText(error);
                QCoreApplication::sendPostedEvents();
            }
            QVERIFY(dialog->grab().save(QDir(dir).filePath(QStringLiteral("hfauto-%1.png").arg(QLatin1String(name)))));
        };
        HfAutoMonitor input;
        quint32 id = 0;
        connect(&input, &HfAutoMonitor::readCore, &input, [&] {
            if (input.beginRequest(++id)) {
                input.acceptReply(id, QStringLiteral("20 ") + QString::fromLatin1(frame.toHex()));
            }
        });
        connect(input.control(), &HfAutoControl::requestCore, &input, [&] {
            if (input.control()->beginRequest(++id)) {
                input.control()->acceptReply(id, QString::fromUtf8(QJsonDocument(tuner).toJson()));
            }
        });
        shoot(input, "idle");
        shoot(input, "port-busy", QStringLiteral("Could not open /dev/cu.usbserial-AB0123CD. If another tuner program "
                                                 "is running, close it. Only one program can use the tuner's cable "
                                                 "at a time."));
        input.offerCore(true);
        input.chooseCore();
        shoot(input, "older-core");
        input.control()->offerCore(true);
        shoot(input, "on");
        tuner["following"] = true;
        tuner["status"] = QStringLiteral("Waiting for the tuner to confirm.");
        shoot(input, "waiting");
        tuner["status"] = QStringLiteral("The tuner did not confirm.");
        frame = QByteArray::fromHex("77031b8a000800806400bc39");
        shoot(input, "bypass-unconfirmed");
        tuner["status"] = QString();
        tuner["refusal"] = tuner["frequencyRefusal"] = QStringLiteral("Wait until the radio stops transmitting.");
        shoot(input, "transmitting");
        tuner["allowed"] = false;
        tuner["refusal"] = tuner["frequencyRefusal"] = QStringLiteral("Turn on Allow control first.");
        shoot(input, "read-only");
        input.demo();
        shoot(input, "demo");
        WorkspacePreview::setEnabledForTest(false);
    }
};

QTEST_MAIN(HfAutoPanelTest)
#include "tst_hf_auto_panel.moc"
