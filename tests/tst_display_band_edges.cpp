// no-port-check: NereusSDR-original display consumer regressions, GPLv3.
// Modification history (NereusSDR):
// 2026-10-12 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include <QtTest>
#include <QImage>
#include <QPainter>
#include <limits>
#include "core/AppSettings.h"
#include "gui/SpectrumWidget.h"
#include "models/Band.h"
#include "models/BandPlanManager.h"
using namespace NereusSDR;

class TestDisplayBandEdges : public QObject {
    Q_OBJECT
private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    void lookupUsesExistingUnionIdentityBoundaries() {
        QCOMPARE(hamBandEdgesHz(13'900'000, 14'400'000),
                 (QVector<double>{14'000'000, 14'350'000}));
        QCOMPARE(hamBandEdgesHz(6'900'000, 7'400'000),
                 (QVector<double>{7'000'000, 7'300'000}));
        QCOMPARE(hamBandEdgesHz(143'000'000, 149'000'000),
                 (QVector<double>{144'000'000, 148'000'000}));
        QVERIFY(hamBandEdgesHz(14'360'000, 14'400'000).isEmpty());
        QVERIFY(hamBandEdgesHz(5'000'000, 5'010'000).isEmpty()); // WWV is not a ham boundary
        QVERIFY(hamBandEdgesHz(std::numeric_limits<double>::quiet_NaN(), 14'400'000).isEmpty());
        QVERIFY(hamBandEdgesHz(14'400'000, 13'900'000).isEmpty());
    }

    void actualFrequencyGridDrawsBandEdgeWithItsSelectedColor() {
        SpectrumWidget pan;
        pan.setFrequencyRange(14'175'000, 500'000);
        pan.setGridColor(Qt::transparent);
        pan.setGridFineColor(Qt::transparent);
        pan.setHGridColor(Qt::transparent);
        const QColor chosen(0x9a, 0xe9, 0x45);
        pan.setBandEdgeColor(chosen);
        QImage image(400, 100, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::black);
        {
            QPainter painter(&image);
            pan.drawFrequencyGridForTest(painter, image.rect());
        }
        QCOMPARE(image.pixelColor(60, 50), chosen); // existing 20m low edge
        QCOMPARE(image.pixelColor(340, 50), chosen); // existing 20m high edge
        QCOMPARE(image.pixelColor(200, 50), QColor(Qt::black));
        const QColor next(0x12, 0x34, 0x56);
        pan.setBandEdgeColor(next);
        image.fill(Qt::black);
        {
            QPainter painter(&image);
            pan.drawFrequencyGridForTest(painter, image.rect());
        }
        QCOMPARE(image.pixelColor(60, 50), next);
        QCOMPARE(image.pixelColor(340, 50), next);

        SpectrumWidget::setShowBandEdges(false);
        QVERIFY(!AppSettings::instance().value(QStringLiteral("DisplayShowBandEdges")).toBool());
        image.fill(Qt::black);
        {
            QPainter painter(&image);
            pan.drawFrequencyGridForTest(painter, image.rect());
        }
        QCOMPARE(image.pixelColor(60, 50), QColor(Qt::black));
        QCOMPARE(image.pixelColor(340, 50), QColor(Qt::black));

        SpectrumWidget::setShowBandEdges(true);
        {
            QPainter painter(&image);
            pan.drawFrequencyGridForTest(painter, image.rect());
        }
        QCOMPARE(image.pixelColor(60, 50), next);
        QCOMPARE(image.pixelColor(340, 50), next);
    }

    void planEdgesFollowTheActivePlanAndHaveTheirOwnToggle() {
        BandPlanManager manager;
        manager.loadPlans();
        manager.setActivePlan(QStringLiteral("IARU Region 1"));
        SpectrumWidget pan;
        pan.setBandPlanManager(&manager);
        pan.setFrequencyRange(7'150'000, 500'000);
        pan.setGridColor(Qt::transparent);
        pan.setGridFineColor(Qt::transparent);
        pan.setHGridColor(Qt::transparent);
        SpectrumWidget::setShowBandEdges(false);
        // Plan edges start off (maintainer ruling, PR 839); turn them on here.
        QVERIFY(!SpectrumWidget::showBandPlanEdges());
        SpectrumWidget::setShowBandPlanEdges(true);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("DisplayShowBandPlanEdges")).toString(), QStringLiteral("True"));

        QImage image(400, 100, QImage::Format_ARGB32_Premultiplied);
        const auto redraw = [&] {
            image.fill(Qt::black);
            QPainter painter(&image);
            pan.drawFrequencyGridForTest(painter, image.rect());
        };
        const auto markerAt = [&](int x) {
            for (int y = 0; y < image.height(); ++y) {
                if (image.pixelColor(x, y) != QColor(Qt::black)) { return true; }
            }
            return false;
        };

        redraw();
        QVERIFY(markerAt(80));      // 7.000 MHz
        QVERIFY(!markerAt(112));   // 7.040 MHz, internal segment boundary
        QVERIFY(markerAt(240));    // 7.200 MHz
        QVERIFY(!markerAt(320));   // 7.300 MHz

        manager.setActivePlan(QStringLiteral("ARRL (US)"));
        redraw();
        QVERIFY(markerAt(80));
        QVERIFY(!markerAt(240));
        QVERIFY(markerAt(320));

        SpectrumWidget::setShowBandPlanEdges(false);
        QVERIFY(!AppSettings::instance().value(QStringLiteral("DisplayShowBandPlanEdges")).toBool());
        redraw();
        QVERIFY(!markerAt(80));
        QVERIFY(!markerAt(320));
    }

    void onlyManualZoomOutWithBandZoomOffRequestsMaximumRate() {
        BandPlanManager manager;
        manager.loadPlans();
        SpectrumWidget pan;
        pan.setBandPlanManager(&manager);
        pan.setFrequencyRange(7'150'000, 100'000);
        pan.setVfoFrequency(7'150'000);
        QSignalSpy requests(&pan, &SpectrumWidget::manualZoomOutRequested);

        pan.zoomBy(0.8);
        QCOMPARE(requests.size(), 0);
        pan.zoomBy(1.25);
        QCOMPARE(requests.size(), 1);
        pan.zoomToBand();
        QCOMPARE(pan.zoomPreset(), SpectrumWidget::ZoomPreset::Band);
        pan.zoomBy(1.25);
        QCOMPARE(requests.size(), 1);
    }

    void bandRestorePublishesTheViewWithoutRequestingATune() {
        BandPlanManager manager;
        manager.loadPlans();
        SpectrumWidget pan;
        pan.setBandPlanManager(&manager);
        pan.setCtunEnabled(false);
        pan.setFrequencyRange(7'150'000, 100'000);
        QSignalSpy centres(&pan, &SpectrumWidget::centerChanged);
        QSignalSpy display(&pan, &SpectrumWidget::centerFrequencyChanged);
        QSignalSpy presets(&pan, &SpectrumWidget::zoomPresetChanged);
        QSignalSpy preferences(&pan, &SpectrumWidget::bandZoomPreferenceChanged);
        QSignalSpy requests(&pan, &SpectrumWidget::bandwidthChangeRequested);
        pan.restoreBandZoom(14'030'000);
        QCOMPARE(pan.vfoFrequency(), 14'030'000.0);
        QCOMPARE(pan.zoomPreset(), SpectrumWidget::ZoomPreset::Band);
        QCOMPARE(centres.size(), 0);
        QCOMPARE(display.size(), 1);
        QCOMPARE(presets.size(), 1);
        QCOMPARE(requests.size(), 1);

        pan.zoomToBand();
        QCOMPARE(pan.zoomPreset(), SpectrumWidget::ZoomPreset::None);
        pan.zoomToBand();
        QCOMPARE(centres.size(), 1);
        QCOMPARE(presets.size(), 3);
        QCOMPARE(requests.size(), 2);
        QCOMPARE(preferences.size(), 2);
        QCOMPARE(preferences.at(0).at(0).toBool(), false);
        QCOMPARE(preferences.at(1).at(0).toBool(), true);

        pan.clearBandZoom();
        QCOMPARE(pan.zoomPreset(), SpectrumWidget::ZoomPreset::None);
        pan.restoreBandZoom(14'030'000);
        QCOMPARE(pan.zoomPreset(), SpectrumWidget::ZoomPreset::Band);
        QCOMPARE(preferences.size(), 2);
    }

    void bandZoomPreservesGlobalPreferences() {
        BandPlanManager manager;
        manager.loadPlans();
        SpectrumWidget pan;
        pan.setBandPlanManager(&manager);
        pan.setFrequencyRange(7'150'000, 500'000);
        pan.setVfoFrequency(7'150'000);

        const bool edges = BandPlanManager::showEdges();
        QVERIFY(!BandPlanManager::limitTuning());
        pan.zoomToBand();
        QCOMPARE(pan.zoomPreset(), SpectrumWidget::ZoomPreset::Band);
        QCOMPARE(BandPlanManager::showEdges(), edges);
        QVERIFY(!BandPlanManager::limitTuning());

        const double span = pan.bandwidth();
        pan.zoomToBand();
        QCOMPARE(pan.zoomPreset(), SpectrumWidget::ZoomPreset::None);
        QVERIFY(!BandPlanManager::limitTuning());
        QCOMPARE(pan.bandwidth(), span);
    }

    void boundariesAtBothViewportEndsRemainVisible() {
        SpectrumWidget pan;
        pan.setFrequencyRange(14'175'000, 350'000);
        pan.setGridColor(Qt::transparent);
        pan.setGridFineColor(Qt::transparent);
        pan.setHGridColor(Qt::transparent);
        const QColor chosen(0x9a, 0xe9, 0x45);
        pan.setBandEdgeColor(chosen);
        QImage image(400, 100, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::black);
        QPainter painter(&image);
        pan.drawFrequencyGridForTest(painter, image.rect());
        painter.end();
        QCOMPARE(image.pixelColor(0, 50), chosen);
        QCOMPARE(image.pixelColor(399, 50), chosen);
    }

    void noBoundaryIsInventedOutsideHamCoverage() {
        SpectrumWidget pan;
        pan.setFrequencyRange(5'000'000, 10'000);
        pan.setGridColor(Qt::transparent);
        pan.setGridFineColor(Qt::transparent);
        pan.setHGridColor(Qt::transparent);
        pan.setBandEdgeColor(QColor(Qt::red));
        QImage image(400, 100, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::black);
        QPainter painter(&image);
        pan.drawFrequencyGridForTest(painter, image.rect());
        painter.end();
        for (int x = 0; x < image.width(); ++x) {
            QCOMPARE(image.pixelColor(x, 50), QColor(Qt::black));
        }
    }
};
QTEST_MAIN(TestDisplayBandEdges)
#include "tst_display_band_edges.moc"
