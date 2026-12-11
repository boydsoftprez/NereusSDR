// =================================================================
// tests/tst_widget_zoom.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test infrastructure.
//
// WidgetZoom: a widget tree zoomed by its style-sheet px values, fonts,
// fixed sizes and layout spacing, put back exactly at 1.0, and kept zoomed
// when its own code changes a style or adds a widget later.
//
// Modification history (NereusSDR):
//   2026-12-05 - Written for NereusSDR by J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
// =================================================================
#include <QtTest/QtTest>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QFontInfo>
#include "gui/containers/WidgetZoom.h"

using namespace NereusSDR;

class TestWidgetZoom : public QObject {
    Q_OBJECT
private slots:
    void styleSheetPixelsScale()
    {
        QCOMPARE(WidgetZoom::scaledStyleSheet(QStringLiteral("QLabel { font-size: 11px; border: 0px; width: 1.5px; }"), 2.0),
                 QStringLiteral("QLabel { font-size: 22px; border: 0px; width: 3px; }"));
        QCOMPARE(WidgetZoom::scaledStyleSheet(QStringLiteral("margin: 1px"), 0.5), QStringLiteral("margin: 1px"));
        QCOMPARE(WidgetZoom::scaledStyleSheet(QStringLiteral("color: #102030;"), 2.0), QStringLiteral("color: #102030;"));
    }

    void aTreeZoomsAndComesBackExactly()
    {
        QWidget root;
        root.setStyleSheet(QStringLiteral("QLabel { font-size: 10px; }"));
        auto* layout = new QHBoxLayout(&root);
        layout->setContentsMargins(4, 2, 4, 2);
        layout->setSpacing(3);
        auto* label = new QLabel(QStringLiteral("RX"), &root);
        auto* button = new QPushButton(QStringLiteral("A"), &root);
        button->setFixedSize(20, 14);
        QFont font = button->font();
        font.setPixelSize(9);
        button->setFont(font);
        layout->addWidget(label);
        layout->addWidget(button);

        WidgetZoom::apply(&root, 2.0);

        QCOMPARE(root.styleSheet(), QStringLiteral("QLabel { font-size: 20px; }"));
        QCOMPARE(button->minimumSize(), QSize(40, 28));
        QCOMPARE(button->maximumSize(), QSize(40, 28));
        QCOMPARE(button->font().pixelSize(), 18);
        QCOMPARE(layout->contentsMargins(), QMargins(8, 4, 8, 4));
        QCOMPARE(layout->spacing(), 6);
        QCOMPARE(WidgetZoom::zoomOf(button), 2.0);
        // A label with no size or font of its own keeps them unset.
        QCOMPARE(label->minimumSize(), QSize(0, 0));

        WidgetZoom::apply(&root, 1.0);

        QCOMPARE(root.styleSheet(), QStringLiteral("QLabel { font-size: 10px; }"));
        QCOMPARE(button->minimumSize(), QSize(20, 14));
        QCOMPARE(button->maximumSize(), QSize(20, 14));
        QCOMPARE(button->font().pixelSize(), 9);
        QCOMPARE(layout->contentsMargins(), QMargins(4, 2, 4, 2));
        QCOMPARE(layout->spacing(), 3);
        QVERIFY(!root.testAttribute(Qt::WA_SetFont) || root.font() == QFont());
    }

    void zoomIsRelativeToTheBuiltSizeNotTheLastZoom()
    {
        QWidget root;
        auto* child = new QWidget(&root);
        child->setFixedHeight(10);
        WidgetZoom::apply(&root, 2.0);
        WidgetZoom::apply(&root, 1.5);
        QCOMPARE(child->minimumHeight(), 15);
        WidgetZoom::apply(&root, 3.0);
        QCOMPARE(child->minimumHeight(), 30);
    }

    void aStyleSetLaterIsZoomedToo()
    {
        QWidget root;
        auto* button = new QPushButton(&root);
        button->setStyleSheet(QStringLiteral("font-size: 10px;"));
        WidgetZoom::apply(&root, 2.0);
        QCOMPARE(button->styleSheet(), QStringLiteral("font-size: 20px;"));

        // The applet's own code restyles it (an active state, say).
        button->setStyleSheet(QStringLiteral("font-size: 12px; color: red;"));
        QTRY_COMPARE(button->styleSheet(), QStringLiteral("font-size: 24px; color: red;"));

        WidgetZoom::apply(&root, 1.0);
        QCOMPARE(button->styleSheet(), QStringLiteral("font-size: 12px; color: red;"));
    }

    // Code that edits the sheet it finds (a colour swapped in) carries the
    // zoomed values over. They must map back, not be zoomed again: a TX
    // label reached font-size 130px from 11px that way on the bench.
    void editingTheZoomedSheetDoesNotCompound()
    {
        QWidget root;
        auto* label = new QLabel(&root);
        label->setStyleSheet(QStringLiteral("QLabel { font-size: 11px; color: #111111; }"));
        WidgetZoom::apply(&root, 2.0);
        QCOMPARE(label->styleSheet(), QStringLiteral("QLabel { font-size: 22px; color: #111111; }"));
        for (int i = 0; i < 20; ++i) {
            QString sheet = label->styleSheet();
            sheet.replace(i % 2 ? QStringLiteral("#222222") : QStringLiteral("#111111"),
                          i % 2 ? QStringLiteral("#111111") : QStringLiteral("#222222"));
            label->setStyleSheet(sheet);
            QCoreApplication::processEvents();
            WidgetZoom::apply(&root, 2.0 + 0.01 * i);   // a drag in progress
        }
        // 11px x 2.19 (the last step's zoom), not compounded.
        QTRY_VERIFY(label->styleSheet().contains(QStringLiteral("font-size: 24px")));
        WidgetZoom::apply(&root, 1.0);
        QVERIFY(label->styleSheet().contains(QStringLiteral("font-size: 11px")));
    }

    // Twenty steps of a drag leave every font at base x zoom, not compounded.
    void repeatedZoomStepsDoNotCompoundFonts()
    {
        QWidget root;
        auto* button = new QPushButton(&root);
        QFont font = button->font();
        font.setPixelSize(10);
        button->setFont(font);
        auto* plain = new QLabel(&root);
        const int plainBefore = QFontInfo(plain->font()).pixelSize();
        for (int i = 1; i <= 20; ++i) {
            WidgetZoom::apply(&root, 1.0 + 0.05 * i);
            QCoreApplication::processEvents();
        }
        QCOMPARE(button->font().pixelSize(), 20);
        QVERIFY(qAbs(QFontInfo(plain->font()).pixelSize() - 2 * plainBefore) <= 1);
    }

    void aWidgetAddedLaterIsZoomed()
    {
        QWidget root;
        WidgetZoom::apply(&root, 2.0);
        auto* late = new QPushButton(&root);
        late->setFixedSize(10, 10);
        QTRY_COMPARE(late->minimumSize(), QSize(20, 20));
    }

    void anExemptSubtreeIsLeftAlone()
    {
        QWidget root;
        auto* meter = new QWidget(&root);
        meter->setProperty("zoomExempt", true);
        meter->setFixedHeight(50);
        auto* inside = new QWidget(meter);
        inside->setFixedHeight(5);
        WidgetZoom::apply(&root, 2.0);
        QCOMPARE(meter->minimumHeight(), 50);
        QCOMPARE(inside->minimumHeight(), 5);
    }

    void zoomIsClamped()
    {
        QWidget root;
        auto* child = new QWidget(&root);
        child->setFixedHeight(10);
        WidgetZoom::apply(&root, 10.0);
        QCOMPARE(WidgetZoom::zoomOf(&root), WidgetZoom::kMaximum);
        QCOMPARE(child->minimumHeight(), 30);
    }
};

QTEST_MAIN(TestWidgetZoom)
#include "tst_widget_zoom.moc"
