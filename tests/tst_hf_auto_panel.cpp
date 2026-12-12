// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original UI test. Synthetic frames only.
// 2026-12-12 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include "core/accessories/HfAutoMonitor.h"
#include "gui/applets/HfAutoPanel.h"
#include "gui/instruments/BarInstrument.h"

#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QtTest>

using namespace NereusSDR;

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
};

QTEST_MAIN(HfAutoPanelTest)
#include "tst_hf_auto_panel.moc"
