// no-port-check: NereusSDR-original regressions for DimCover.
// Modification history (NereusSDR):
//   2026-11-26 - Written: a dimmed panel shows opacity * panel +
//                 (1 - opacity) * background, keeps one cover that follows
//                 the panel's size and lets clicks through, and leaves no
//                 graphics effect anywhere above the panel's children.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#include <QtTest>
#include <QApplication>
#include <QImage>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QSignalSpy>
#include <QVBoxLayout>
#include <QWidget>
#include <cmath>
#include <memory>
#include "gui/widgets/DimCover.h"

using namespace NereusSDR;

namespace {

const QColor kBackground(24, 32, 48);
constexpr qreal kDimmed = 0.35;
constexpr int kTolerance = 2;

// A uniform-background panel with a white label, as the dimmed panels are.
std::unique_ptr<QWidget> makePanel()
{
    auto panel = std::make_unique<QWidget>();
    QPalette pal = panel->palette();
    pal.setColor(QPalette::Window, kBackground);
    pal.setColor(QPalette::WindowText, Qt::white);
    panel->setPalette(pal);
    panel->setAutoFillBackground(true);
    auto* box = new QVBoxLayout(panel.get());
    auto* label = new QLabel(QStringLiteral("Record is on"), panel.get());
    QFont font = label->font();
    font.setPixelSize(18);
    font.setBold(true);
    label->setFont(font);
    box->addWidget(label);
    auto* button = new QPushButton(QStringLiteral("Send"), panel.get());
    button->setObjectName(QStringLiteral("send"));
    box->addWidget(button);
    panel->resize(220, 120);
    return panel;
}

int dimCoverCount(const QWidget& w)
{
    return static_cast<int>(w.findChildren<DimCover*>().size());
}

} // namespace

class TstDimCover : public QObject {
    Q_OBJECT

private slots:
    void dimmedPixelsBlendThePanelWithItsBackground()
    {
        auto panel = makePanel();
        const QImage before = panel->grab().toImage().convertToFormat(QImage::Format_RGB32);
        DimCover::apply(panel.get(), kDimmed);
        const QImage after = panel->grab().toImage().convertToFormat(QImage::Format_RGB32);
        QCOMPARE(after.size(), before.size());

        int worst = 0;
        bool sawBright = false;
        for (int y = 0; y < before.height(); ++y) {
            for (int x = 0; x < before.width(); ++x) {
                const QColor a = before.pixelColor(x, y);
                const QColor b = after.pixelColor(x, y);
                if (a.red() > 200 && a.green() > 200 && a.blue() > 200) {
                    sawBright = true;
                }
                const auto expect = [](int original, int background) {
                    return static_cast<int>(std::lround(kDimmed * original
                                                        + (1.0 - kDimmed) * background));
                };
                worst = std::max({worst,
                                  std::abs(b.red() - expect(a.red(), kBackground.red())),
                                  std::abs(b.green() - expect(a.green(), kBackground.green())),
                                  std::abs(b.blue() - expect(a.blue(), kBackground.blue()))});
            }
        }
        QVERIFY2(sawBright, "the white label drew nothing to dim");
        QVERIFY2(worst <= kTolerance, qPrintable(QStringLiteral("worst channel error %1").arg(worst)));
    }

    void aBadgeWithItsOwnFillBlendsWithWhatIsBehindIt()
    {
        // The overload badge colors its own Window role; what shows through
        // is its parent's background, not its own fill.
        auto panel = makePanel();
        auto* badge = new QWidget(panel.get());
        QPalette pal = badge->palette();
        const QColor amber(191, 146, 85);
        pal.setColor(QPalette::Window, amber);
        badge->setPalette(pal);
        badge->setAutoFillBackground(true);
        badge->setGeometry(10, 10, 40, 20);
        DimCover::apply(badge, 0.14);
        const QImage image = panel->grab().toImage().convertToFormat(QImage::Format_RGB32);
        const QColor got = image.pixelColor(30, 20);
        const auto expect = [](int fill, int behind) {
            return static_cast<int>(std::lround(0.14 * fill + 0.86 * behind));
        };
        QVERIFY2(std::abs(got.red() - expect(amber.red(), kBackground.red())) <= kTolerance
                     && std::abs(got.green() - expect(amber.green(), kBackground.green())) <= kTolerance
                     && std::abs(got.blue() - expect(amber.blue(), kBackground.blue())) <= kTolerance,
                 qPrintable(got.name()));
    }

    void opacityOneRemovesTheCoverAndApplyingTwiceKeepsOne()
    {
        auto panel = makePanel();
        DimCover::apply(panel.get(), kDimmed);
        DimCover::apply(panel.get(), 0.5);
        QCOMPARE(dimCoverCount(*panel), 1);
        QVERIFY(DimCover::coverFor(panel.get()) != nullptr);
        QCOMPARE(DimCover::coverFor(panel.get())->opacity(), 0.5);

        DimCover::apply(panel.get(), 1.0);
        QCOMPARE(dimCoverCount(*panel), 0);
        QVERIFY(DimCover::coverFor(panel.get()) == nullptr);
        // Undimmed stays undimmed.
        DimCover::apply(panel.get(), 1.0);
        QCOMPARE(dimCoverCount(*panel), 0);
    }

    void theCoverFollowsResizeAndStaysOnTop()
    {
        auto panel = makePanel();
        panel->show();
        QVERIFY(QTest::qWaitForWindowExposed(panel.get()));
        DimCover::apply(panel.get(), kDimmed);
        DimCover* cover = DimCover::coverFor(panel.get());
        QVERIFY(cover);
        QCOMPARE(cover->geometry(), panel->rect());
        QVERIFY(cover->isVisible());

        panel->resize(310, 190);
        // No event loop pass between the two: the same resize.
        QCOMPARE(cover->geometry(), panel->rect());

        auto* late = new QLabel(QStringLiteral("late"), panel.get());
        late->show();
        QWidget* top = nullptr;
        for (QObject* child : panel->children()) {
            if (child->isWidgetType()) {
                top = static_cast<QWidget*>(child);
            }
        }
        QCOMPARE(top, static_cast<QWidget*>(cover));
    }

    void clicksGoThroughToTheChildren()
    {
        auto panel = makePanel();
        panel->show();
        QVERIFY(QTest::qWaitForWindowExposed(panel.get()));
        DimCover::apply(panel.get(), kDimmed);
        auto* send = panel->findChild<QPushButton*>(QStringLiteral("send"));
        QVERIFY(send);
        const QPoint center = send->mapTo(panel.get(), send->rect().center());
        QCOMPARE(panel->childAt(center), static_cast<QWidget*>(send));

        QSignalSpy clicked(send, &QPushButton::clicked);
        QTest::mouseClick(panel->windowHandle(), Qt::LeftButton, Qt::NoModifier, center);
        QCOMPARE(clicked.count(), 1);
    }

    void noGraphicsEffectAboveADimmedPanelsChildren()
    {
        QWidget window;
        auto panel = makePanel();
        panel->setParent(&window);
        QWidget* panelPtr = panel.release();   // owned by window (Qt parent)
        DimCover::apply(panelPtr, kDimmed);
        auto* label = panelPtr->findChild<QLabel*>();
        QVERIFY(label);
        // A child repaint renders the whole panel offscreen only through a
        // QGraphicsEffect on the panel or above it; there is none.
        for (QWidget* w = label; w != nullptr; w = w->parentWidget()) {
            QVERIFY2(w->graphicsEffect() == nullptr, qPrintable(w->metaObject()->className()));
        }
        QVERIFY(DimCover::coverFor(panelPtr)->graphicsEffect() == nullptr);
    }
};

QTEST_MAIN(TstDimCover)
#include "tst_dim_cover.moc"
