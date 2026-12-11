// =================================================================
// tests/tst_button_colours.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test infrastructure.
//
// ButtonColours: the operator's button colours laid over an item's buttons,
// kept through the buttons' own restyling, taken off exactly, and living
// beside container zoom without either rescaling the other.
//
// Modification history (NereusSDR):
//   2026-12-05 - Written for NereusSDR by J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
// =================================================================
#include <QtTest/QtTest>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QPushButton>
#include "gui/containers/ButtonColours.h"
#include "gui/containers/WidgetZoom.h"
#include "gui/containers/ContainerWidget.h"
#include "gui/meters/MeterWidget.h"
#include "gui/meters/NereusBandButtonItem.h"
#include <QImage>
#include <QPainter>

using namespace NereusSDR;

class TestButtonColours : public QObject {
    Q_OBJECT
private slots:
    void configHoldsOnlyChosenColours()
    {
        const ButtonColours::Set none = ButtonColours::fromConfig({});
        QVERIFY(none.isEmpty());
        QVERIFY(ButtonColours::block(none).isEmpty());
        const ButtonColours::Set set = ButtonColours::fromConfig(
            QJsonObject{{"buttonText", "#ffeedd"}, {"selectedTop", "#00aa00"}});
        QCOMPARE(set.text, QColor("#ffeedd"));
        QCOMPARE(set.selectedTop, QColor("#00aa00"));
        QVERIFY(!set.restingTop.isValid());
        const QString block = ButtonColours::block(set);
        QVERIFY(block.contains(QStringLiteral("color: #ffeedd")));
        QVERIFY(block.contains(QStringLiteral(":checked { background: #00aa00")));
        QVERIFY(!block.contains(QStringLiteral("px")));   // zoom never touches it
        QCOMPARE(ButtonColours::properties().size(), 5);
    }

    void coloursGoOnAndComeOffExactly()
    {
        QWidget item;
        auto* layout = new QHBoxLayout(&item);
        auto* mox = new QPushButton(QStringLiteral("MOX"), &item);
        mox->setStyleSheet(QStringLiteral("QPushButton { padding: 2px; }"));
        layout->addWidget(mox);
        const ButtonColours::Set set = ButtonColours::fromConfig(
            QJsonObject{{"backgroundTop", "#112233"}, {"backgroundBottom", "#223344"}});

        ButtonColours::apply(&item, set);
        QVERIFY(mox->styleSheet().startsWith(QStringLiteral("QPushButton { padding: 2px; }")));
        QVERIFY(mox->styleSheet().contains(QStringLiteral("#112233")));

        ButtonColours::apply(&item, {});
        QCOMPARE(mox->styleSheet(), QStringLiteral("QPushButton { padding: 2px; }"));
    }

    // MOX restyles itself (red while keyed): the colours come back on top.
    void aButtonThatRestylesItselfKeepsTheColours()
    {
        QWidget item;
        auto* mox = new QPushButton(QStringLiteral("MOX"), &item);
        mox->setStyleSheet(QStringLiteral("QPushButton { font-size: 10px; }"));
        ButtonColours::apply(&item, ButtonColours::fromConfig(QJsonObject{{"buttonText", "#abcdef"}}));
        mox->setStyleSheet(QStringLiteral("QPushButton { font-size: 10px; color: red; }"));
        QTRY_VERIFY(mox->styleSheet().endsWith(ButtonColours::block(
            ButtonColours::fromConfig(QJsonObject{{"buttonText", "#abcdef"}}))));
        QVERIFY(mox->styleSheet().startsWith(QStringLiteral("QPushButton { font-size: 10px; color: red; }")));
    }

    void aButtonAddedLaterIsColoured()
    {
        QWidget item;
        ButtonColours::apply(&item, ButtonColours::fromConfig(QJsonObject{{"buttonText", "#abcdef"}}));
        auto* late = new QPushButton(QStringLiteral("B"), &item);
        QTRY_VERIFY(late->styleSheet().contains(QStringLiteral("#abcdef")));
    }

    // Colours and zoom on the same buttons, through a drag's worth of zoom
    // steps: the px values follow the zoom, nothing compounds, and taking
    // both off restores the button.
    void coloursAndZoomLiveSideBySide()
    {
        QWidget item;
        auto* button = new QPushButton(QStringLiteral("VOX"), &item);
        const QString own = QStringLiteral("QPushButton { font-size: 10px; }");
        button->setStyleSheet(own);
        ButtonColours::apply(&item, ButtonColours::fromConfig(QJsonObject{{"selectedTop", "#00ff00"}}));
        for (int i = 1; i <= 20; ++i) {
            WidgetZoom::apply(&item, 1.0 + 0.05 * i);
            QCoreApplication::processEvents();
        }
        QTRY_VERIFY(button->styleSheet().contains(QStringLiteral("font-size: 20px")));
        QVERIFY(button->styleSheet().contains(QStringLiteral("#00ff00")));
        WidgetZoom::apply(&item, 1.0);
        ButtonColours::apply(&item, {});
        QCoreApplication::processEvents();
        QTRY_COMPARE(button->styleSheet(), own);
    }

    // The panel-style band buttons sit on the container's backdrop, like the
    // TX Filter buttons, not on the meter panel: the slice of the backdrop
    // the meter surface covers shows where no button is (here, the rounded
    // corner of the first button).
    void bandButtonsPaintTheContainerBackdrop()
    {
        QWidget container;
        container.resize(300, 400);
        container.setProperty(ContainerWidget::kBackdropTopProperty, QColor(QStringLiteral("#203040")));
        container.setProperty(ContainerWidget::kBackdropBottomProperty, QColor(QStringLiteral("#405060")));
        auto* meter = new MeterWidget(&container);
        meter->setGeometry(0, 100, 300, 200);
        auto* band = new NereusBandButtonItem(meter);
        band->setRect(0, 0, 1, 1);
        meter->addItem(band);

        QImage image(300, 200, QImage::Format_ARGB32);
        image.fill(Qt::magenta);
        {
            QPainter painter(&image);
            band->paint(painter, 300, 200);
        }
        // Container y 100 of 400: a quarter of the way from top to bottom.
        const QColor corner = image.pixelColor(0, 0);
        const QColor expected(0x28, 0x38, 0x48);
        QVERIFY2(qAbs(corner.red() - expected.red()) <= 2 && qAbs(corner.green() - expected.green()) <= 2
                     && qAbs(corner.blue() - expected.blue()) <= 2,
                 qPrintable(corner.name()));

        // No backdrop published (a clear background, the classic look):
        // nothing painted behind the buttons.
        container.setProperty(ContainerWidget::kBackdropTopProperty, QVariant());
        container.setProperty(ContainerWidget::kBackdropBottomProperty, QVariant());
        image.fill(Qt::magenta);
        {
            QPainter painter(&image);
            band->paint(painter, 300, 200);
        }
        QCOMPARE(image.pixelColor(0, 0), QColor(Qt::magenta));
    }
};

QTEST_MAIN(TestButtonColours)
#include "tst_button_colours.moc"
