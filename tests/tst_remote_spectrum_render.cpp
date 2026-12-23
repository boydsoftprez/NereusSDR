// no-port-check: NereusSDR-original. Remote display rendering contract.
// Modification history (NereusSDR):
//   2026-12-22: the offset is on rawToY(), not the scale. J.J. Boyd (KG4VCF),
//                 AI-assisted via Claude Code.
//   2026-10-11  J.J. Boyd / KG4VCF. R-DISP-RETUNE (third wave): the Core's
//                 word decides whether a picture carried on.
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-01  J.J. Boyd / KG4VCF. Opt-in history trace regression.
//                 AI-assisted via OpenAI Codex.
//   2026-10-05  J.J. Boyd / KG4VCF. Exercise captured RF history losslessness.
//                 AI-assisted via OpenAI Codex.
#include <QTest>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QMouseEvent>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QSlider>
#include <QSpinBox>
#include <QTemporaryDir>
#include <cmath>
#include "core/AppSettings.h"
#include "core/FFTEngine.h"
#include "core/spectrum/FftEnginePool.h"
#include "models/RadioModel.h"
#define private public
#include "gui/SpectrumWidget.h"
#include "gui/setup/DisplaySetupPages.h"
#undef private
#include "core/session/media/SpectrumEndpoint.h"
#include "core/spectrum/SpectrumReducer.h"

using namespace NereusSDR;

class TestRemoteSpectrumRender : public QObject {
    Q_OBJECT
private slots:
    void localStreamIdentity_restartsPartialAtTheActualFftInput()
    {
        SpectrumWidget widget;
        widget.m_waterfall = QImage(8, 2, QImage::Format_RGB32);
        widget.setSpectrumRenderMode(int(SpectrumRenderMode::Mode3D));
        widget.setDssRowDivider(2);
        widget.m_bandwidthHz = 24000;
        const QVector<float> bins(4096, 1e-12f);
        widget.updateSpectrumLinear(0, bins, 2.0, -10.0);
        widget.pushWaterfallRow(QVector<float>(8, -40));
        QCOMPARE(widget.m_dssFoldCount, 1);
        widget.updateSpectrumLinear(1, bins, 2.0, -10.0);
        widget.pushWaterfallRow(QVector<float>(8, -130));
        QCOMPARE(widget.m_dssFoldCount, 1);
        QCOMPARE(widget.dssRowsPushedForTest(), 0);
        widget.pushWaterfallRow(QVector<float>(8, -130));
        QCOMPARE(widget.dssRowsPushedForTest(), 1);
        const int ring = widget.m_dss.headRing();
        QCOMPARE(widget.m_dss.rowDataRing(ring)[widget.m_dss.cols() / 2], -130.0f);
    }

    void moxEdges_retirePartialReceiveFoldEvenWhenNoTxRowAdvances()
    {
        SpectrumWidget widget;
        widget.m_waterfall = QImage(8, 2, QImage::Format_RGB32);
        widget.setSpectrumRenderMode(int(SpectrumRenderMode::Mode3D));
        widget.setDssRowDivider(2);
        widget.setDisplayDuplex(true); // The visible axes do not change on either edge.
        widget.setWaterfallStopOnTx(true);
        widget.pushWaterfallRow(QVector<float>(8, -40));
        QCOMPARE(widget.m_dssFoldCount, 1);
        widget.setMoxOverlay(true);
        QCOMPARE(widget.m_dssFoldCount, 0);
        widget.pushWaterfallRow(QVector<float>(8, -30));
        QCOMPARE(widget.dssRowsPushedForTest(), 0);
        widget.setMoxOverlay(false);
        widget.pushWaterfallRow(QVector<float>(8, -130));
        QCOMPARE(widget.m_dssFoldCount, 1);
        QCOMPARE(widget.dssRowsPushedForTest(), 0);
        widget.pushWaterfallRow(QVector<float>(8, -130));
        QCOMPARE(widget.dssRowsPushedForTest(), 1);
        const int ring = widget.m_dss.headRing();
        QCOMPARE(widget.m_dss.rowDataRing(ring)[widget.m_dss.cols() / 2], -130.0f);
    }

    void queuedCapture_keepsWideAxesAndConsumesSuppressedWide()
    {
        SpectrumWidget widget;
        widget.m_waterfall = QImage(8, 2, QImage::Format_RGB32);
        widget.m_waterfallTickerPausedForTest = true;
        widget.setSpectrumRenderMode(int(SpectrumRenderMode::Mode3D));
        widget.setDssRowDivider(1);
        SpectrumEndpointContext context;
        context.codec = {43, 1, -180, 0, 8, 8, 8};
        context.exactCentreHz = 14225000;
        context.exactSpanHz = 24000;
        context.wideCentreHz = 14225000;
        context.wideSpanHz = 96000;
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000);
        const RemoteSpectrumCapture accepted = widget.m_remoteCapture;
        DisplayCodecFrame frame;
        frame.context = context.codec;
        frame.traceDbm = QVector<float>(8, -100);
        frame.waterfallDbm = QVector<float>(8, -110);
        frame.wideDbm = QVector<float>(8, -120);
        frame.waterfallAdvance = true;
        QVERIFY(widget.updateRemoteSpectrum(frame, accepted));
        ++context.codec.contextGeneration;
        context.wideCentreHz += 1000;
        context.wideSpanHz *= 2;
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000);
        QVERIFY(widget.m_remoteRowQueue.front().capture == accepted);
        widget.drainRemoteWaterfallRows();
        QCOMPARE(widget.m_dss.rowWideCenterMhzAtAge(0), 14.225);
        QCOMPARE(widget.m_dss.rowWideBandwidthMhzAtAge(0), 0.096);
        QVERIFY(widget.m_pendingRemoteWide.isEmpty());
        QVERIFY(!widget.updateRemoteSpectrum(frame, accepted));
        widget.setWaterfallStopOnTx(true);
        widget.setMoxOverlay(true);
        QVERIFY(widget.enqueueRemoteWaterfallRow(frame.waterfallDbm, frame.wideDbm, accepted));
        widget.drainRemoteWaterfallRows();
        QVERIFY(widget.m_pendingRemoteWide.isEmpty());
        QCOMPARE(widget.dssRowsPushedForTest(), 1);
        widget.setMoxOverlay(false);
        QVERIFY(widget.enqueueRemoteWaterfallRow(frame.waterfallDbm, {}, widget.m_remoteCapture));
        widget.drainRemoteWaterfallRows();
        QCOMPARE(widget.dssRowsPushedForTest(), 2);
        QCOMPARE(widget.m_dss.rowWideBandwidthMhzAtAge(0), 0.0);
        widget.clearRemoteSpectrum();
        QVERIFY(widget.m_remoteRowQueue.isEmpty());
        QCOMPARE(widget.m_dssFoldCount, 0);
    }

    void partialFoldIdentity_resetsWithoutBlankingPaintedHistory_data()
    {
        QTest::addColumn<int>("change");
        QTest::newRow("codec-generation") << 0;
        QTest::newRow("source-generation") << 1;
        QTest::newRow("source-stream") << 2;
        QTest::newRow("wide-axis") << 3;
        QTest::newRow("source-axis") << 4;
        QTest::newRow("adc-generation") << 5;
    }
    void partialFoldIdentity_resetsWithoutBlankingPaintedHistory()
    {
        QFETCH(int, change);
        SpectrumWidget widget;
        widget.m_waterfall = QImage(8, 2, QImage::Format_RGB32);
        widget.m_waterfallTickerPausedForTest = true;
        widget.setSpectrumRenderMode(int(SpectrumRenderMode::Mode3D));
        widget.setDssRowDivider(2);
        SpectrumEndpointContext context;
        context.codec = {42, 1, -180, 0, 8, 8, 8};
        context.source.streamIndex = 0;
        context.sourceGeneration = 10;
        context.exactCentreHz = 14225000;
        context.exactSpanHz = 24000;
        context.wideCentreHz = context.exactCentreHz;
        context.wideSpanHz = 96000;
        double sourceCentre = context.exactCentreHz;
        widget.setRemoteSpectrumContext(context, sourceCentre, 192000);
        const auto row = [&](float level) {
            DisplayCodecFrame frame;
            frame.context = context.codec;
            frame.traceDbm = QVector<float>(8, level);
            frame.waterfallDbm = QVector<float>(8, level);
            frame.wideDbm = QVector<float>(8, level);
            frame.waterfallAdvance = true;
            QVERIFY(widget.updateRemoteSpectrum(frame));
            widget.drainRemoteWaterfallRows();
        };
        row(-120); row(-120);
        QCOMPARE(widget.dssRowsPushedForTest(), 1);
        row(-40);
        switch (change) {
        case 0: ++context.codec.contextGeneration; break;
        case 1: ++context.sourceGeneration; break;
        case 2: ++context.source.streamIndex; break;
        case 3: context.wideCentreHz += 1000; break;
        case 4: sourceCentre += 1000; break;
        case 5: ++context.wideband.sourceGeneration; break;
        }
        widget.setRemoteSpectrumContext(context, sourceCentre, 192000);
        QCOMPARE(widget.dssRowsPushedForTest(), 1);
        row(-130);
        QCOMPARE(widget.dssRowsPushedForTest(), 1);
        QCOMPARE(widget.m_dssFoldCount, 1);
        row(-130);
        QCOMPARE(widget.dssRowsPushedForTest(), 2);
        const int ring = widget.m_dss.headRing();
        QCOMPARE(widget.m_dss.rowDataRing(ring)[widget.m_dss.cols() / 2], -130.0f);
        row(-30);
        widget.clearRemoteSpectrum();
        QCOMPARE(widget.m_dssFoldCount, 0);
    }

    void localPeakFold_calibratesEachActualPlaneBeforeMaximum()
    {
        SpectrumWidget widget;
        widget.m_waterfall = QImage(8, 2, QImage::Format_RGB32);
        widget.setSpectrumRenderMode(int(SpectrumRenderMode::Mode3D));
        widget.setDssRowDivider(2);
        widget.m_bandwidthHz = 24000;
        widget.setDbmCalOffset(18);
        widget.m_lastFullBinsDbm = QVector<float>(4096, -100);
        widget.pushWaterfallRow(QVector<float>(8, -100));
        widget.setDbmCalOffset(0);
        widget.m_lastFullBinsDbm.fill(-90);
        widget.pushWaterfallRow(QVector<float>(8, -90));
        QCOMPARE(widget.dssRowsPushedForTest(), 1);
        const int ring = widget.m_dss.headRing();
        QCOMPARE(widget.m_dss.rowDataRing(ring)[widget.m_dss.cols() / 2], -82.0f);
        bool sawWide = false;
        for (int c = 0; c < widget.m_dss.cols(); ++c) {
            if (widget.m_dss.rowWideCoverageRing(ring)[c]) {
                QCOMPARE(widget.m_dss.rowWideDataRing(ring)[c], -82.0f);
                sawWide = true;
            }
        }
        QVERIFY(sawWide);
    }

    void suppliedWidePeakFold_keepsFirstTickAndResetsOnRenewal()
    {
        SpectrumWidget widget;
        widget.m_waterfall = QImage(8, 2, QImage::Format_RGB32);
        widget.m_waterfallTickerPausedForTest = true;
        widget.setSpectrumRenderMode(int(SpectrumRenderMode::Mode3D));
        widget.setDssRowDivider(3);
        widget.setDbmCalOffset(18.0f); // Supplied remote planes are calibrated already.
        SpectrumEndpointContext context;
        context.codec = {41, 1, -180, 0, 8, 8, 8};
        context.exactCentreHz = 14225000;
        context.exactSpanHz = 24000;
        context.wideCentreHz = context.exactCentreHz;
        context.wideSpanHz = 96000;
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000);
        const auto row = [&](float exact, float wide) {
            DisplayCodecFrame frame;
            frame.context = context.codec;
            frame.traceDbm = QVector<float>(8, -80);
            frame.waterfallDbm = QVector<float>(8, exact);
            frame.wideDbm = QVector<float>(8, wide);
            frame.waterfallAdvance = true;
            QVERIFY(widget.updateRemoteSpectrum(frame));
            widget.drainRemoteWaterfallRows();
        };
        row(-60, -50);
        row(-130, -120);
        row(-130, -120);
        QCOMPARE(widget.dssRowsPushedForTest(), 1);
        const int ring = widget.m_dss.headRing();
        bool sawWide = false;
        for (int c = 0; c < widget.m_dss.cols(); ++c) {
            if (widget.m_dss.rowWideCoverageRing(ring)[c]) {
                QCOMPARE(widget.m_dss.rowWideDataRing(ring)[c], -50.0f);
                sawWide = true;
            }
        }
        QVERIFY(sawWide);
        QCOMPARE(widget.m_dss.rowDataRing(ring)[widget.m_dss.cols() / 2], -60.0f);
        row(-40, -30); // A partial fold must not cross a generation renewal.
        ++context.codec.contextGeneration;
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000);
        row(-130, -120);
        QCOMPARE(widget.m_dssFoldCount, 1);
        row(-130, -120);
        row(-130, -120);
        QCOMPARE(widget.dssRowsPushedForTest(), 2);
        const int renewed = widget.m_dss.headRing();
        QCOMPARE(widget.m_dss.rowDataRing(renewed)[widget.m_dss.cols() / 2], -130.0f);
        widget.clearRemoteSpectrum();
        QCOMPARE(widget.m_dssFoldCount, 0);
    }

    void remoteHistoryTraceIsOptInAndKeepsClearSemantics()
    {
        const QByteArray previous = qgetenv("NEREUS_TRACE_RX_HISTORY");
        const bool wasSet = qEnvironmentVariableIsSet("NEREUS_TRACE_RX_HISTORY");
        const auto restore = qScopeGuard([previous, wasSet]() {
            if (wasSet) { qputenv("NEREUS_TRACE_RX_HISTORY", previous); }
            else { qunsetenv("NEREUS_TRACE_RX_HISTORY"); }
        });
        SpectrumWidget widget;
        qputenv("NEREUS_TRACE_RX_HISTORY", "1");
        QTest::ignoreMessage(QtInfoMsg, QRegularExpression(QStringLiteral("^RX_HISTORY reason=1 pan=")));
        widget.clearRemoteSpectrum();
        QCOMPARE(widget.dssRowsPushedForTest(), 0);
        QCOMPARE(widget.waterfallHistoryRowsForTest(), 0);
        QCOMPARE(widget.peakDbmInPassband(9996000, 9998000), -400.0);
    }

    void remoteFrequencyScaleDragStopsAtAvailableSourceBandwidth()
    {
        SpectrumWidget widget;
        widget.resize(1000, 700);
        widget.show();
        QVERIFY(QTest::qWaitForWindowExposed(&widget));
        widget.setConnectionState(ConnectionState::Connected);
        widget.setExtendedViewAllowed(true); // Keep the operator's saved preference.
        widget.setVfoFrequency(14225000);
        SpectrumEndpointContext context;
        context.codec = {31, 1, -180, 0, 128, 128, 0};
        context.exactCentreHz = 14225000;
        context.exactSpanHz = 180000;
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000);
        QSignalSpy spans(&widget, &SpectrumWidget::bandwidthChangeRequested);
        const int y = widget.notchSpecRect().height() + widget.kDividerH
            + widget.kFreqScaleH / 2;
        const auto mouse = [&](QEvent::Type type, int x, Qt::MouseButton button,
                               Qt::MouseButtons buttons) {
            const QPointF pos(x, y);
            QMouseEvent event(type, pos, widget.mapToGlobal(pos), button, buttons,
                              Qt::NoModifier);
            QCoreApplication::sendEvent(&widget, &event);
        };
        mouse(QEvent::MouseButtonPress, 800, Qt::LeftButton, Qt::LeftButton);
        mouse(QEvent::MouseMove, 300, Qt::NoButton, Qt::LeftButton);
        QCOMPARE(widget.bandwidth(), 192000.0); // Clamp during drag, before any ACK.
        mouse(QEvent::MouseButtonRelease, 300, Qt::LeftButton, Qt::NoButton);
        QCOMPARE(spans.size(), 1);
        QCOMPARE(spans.first().first().toDouble(), 192000.0);
        context.codec.contextGeneration++;
        context.exactSpanHz = 192000;
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000);
        QCOMPARE(widget.bandwidth(), 192000.0); // Accepted source cannot snap it narrower.
        QVERIFY(widget.extendedViewAllowed());
        QVERIFY(!widget.extendedMode());

        SpectrumWidget local;
        local.setSampleRate(192000);
        local.setExtendedViewAllowed(true);
        QVERIFY(local.maxZoomOutBandwidthHz() > 192000.0);
    }

    void remoteMaxBinUsesEachRequestedPassbandAndClearsWithContext()
    {
        SpectrumWidget widget;
        SpectrumEndpointContext context;
        context.codec = {29, 1, -180, 0, 11, 11, 0};
        context.exactCentreHz = 10000000;
        context.exactSpanHz = 10000;
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000);
        DisplayCodecFrame frame;
        frame.context = context.codec;
        frame.traceDbm = QVector<float>(11, -120);
        frame.traceDbm[2] = -62;
        frame.traceDbm[8] = -43;
        frame.waterfallDbm = QVector<float>(11, -110);
        QVERIFY(widget.updateRemoteSpectrum(frame));
        QCOMPARE(widget.peakDbmInPassband(9996000, 9998000), -62.0);
        QCOMPARE(widget.peakDbmInPassband(10002000, 10004000), -43.0);
        QCOMPARE(widget.peakDbmInPassband(11000000, 11002000), -400.0);
        widget.clearRemoteSpectrum();
        QCOMPARE(widget.peakDbmInPassband(9996000, 9998000), -400.0);
    }

    void independentPlanesAndSuppliedWideCoverage()
    {
        SpectrumWidget widget;
        widget.resize(500, 300);
        widget.show();
        QVERIFY(QTest::qWaitForWindowExposed(&widget));
        widget.setSpectrumRenderMode(int(SpectrumRenderMode::Mode3D));
        widget.setDssRowDivider(1);
        widget.setDbmCalOffset(18.0f); // A remote client-local value is ignored.
        widget.setWfUpdatePeriodMs(20);
        widget.setActivePeakHoldEnabled(true);
        SpectrumEndpointContext context;
        context.codec = {1, 1, -180, 0, 128, 128, 96};
        context.exactCentreHz = 14225000;
        context.exactSpanHz = 24000;
        context.wideCentreHz = context.exactCentreHz;
        context.wideSpanHz = 96000;
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000);
        DisplayCodecFrame frame;
        frame.context = context.codec;
        frame.traceDbm = QVector<float>(128, -80);
        frame.waterfallDbm = QVector<float>(128, -130);
        frame.wideDbm = QVector<float>(96, -110);
        frame.waterfallAdvance = true;
        QVERIFY(widget.updateRemoteSpectrum(frame));
        QCOMPARE(widget.renderedPixels(), frame.traceDbm);
        QCOMPARE(widget.wfRenderedPixels(), frame.waterfallDbm);
        QCOMPARE(widget.activePeakHoldPeaksForTest().size(), frame.traceDbm.size());
        // The first frame's reset starts the 500 ms display delay (Thetis
        // display.cs:859-877 [v2.10.3.15]): the trace is held back.
        QVERIFY(!widget.activePeakHoldActive());
        QTRY_COMPARE(widget.dssRowsPushedForTest(), 1);
        QCOMPARE(widget.dssNewestRowWideBandwidthForTest(), 0.096);
        // A display pause must not replay the last received waterfall row.
        QTest::qWait(100);
        QCOMPARE(widget.dssRowsPushedForTest(), 1);
        frame.waterfallAdvance = false;
        frame.traceDbm.fill(-70);
        QVERIFY(widget.updateRemoteSpectrum(frame));
        QTest::qWait(70);
        QCOMPARE(widget.dssRowsPushedForTest(), 1);
        QCOMPARE(widget.renderedPixels(), frame.traceDbm);
    }

    void remoteFramesIgnoreClientCalibrationWhileLocalRenderingKeepsIt()
    {
        SpectrumWidget local;
        SpectrumWidget remote;
        SpectrumWidget uncalibrated;
        uncalibrated.setDbmCalOffset(0.0f);
        local.setDbmCalOffset(18.0f);
        remote.setDbmCalOffset(18.0f); // Deliberately wrong for the station.

        SpectrumEndpointContext context;
        context.codec = {19, 1, -180, 0, 64, 64, 0};
        context.exactCentreHz = 14225000;
        context.exactSpanHz = 24000;
        remote.setRemoteSpectrumContext(context, context.exactCentreHz, 192000);

        const QRect plot(0, 0, 640, 240);
        constexpr float stationCalibratedDbm = -120.0f;
        QCOMPARE(remote.rawToY(stationCalibratedDbm, plot),
                 uncalibrated.rawToY(stationCalibratedDbm, plot));
        QCOMPARE(remote.rawToYf(stationCalibratedDbm, plot),
                 uncalibrated.rawToYf(stationCalibratedDbm, plot));
        QVERIFY(local.rawToY(stationCalibratedDbm, plot)
                 < remote.rawToY(stationCalibratedDbm, plot));
    }

    void receiveWaterfallCalibratesLocalRowsOnly()
    {
        const QVector<float> rawRow(8, -100.0f);
        const auto renderedColor = [&](float rowDbm, float offset, bool remote) {
            SpectrumWidget widget;
            widget.m_waterfall = QImage(8, 2, QImage::Format_RGB32);
            widget.m_waterfall.fill(Qt::black);
            widget.setWfLowThreshold(-130.0f);
            widget.setWfHighThreshold(-60.0f);
            widget.setWfAgcEnabled(false);
            widget.setWaterfallNFAGCEnabled(false);
            widget.setDbmCalOffset(offset);
            widget.m_remoteSpectrum = remote;
            widget.pushWaterfallRow(QVector<float>(8, rowDbm));
            return widget.m_waterfall.pixel(0, widget.m_wfWriteRow);
        };

        QCOMPARE(renderedColor(-100.0f, 18.0f, false),
                 renderedColor(-82.0f, 0.0f, false));
        QCOMPARE(renderedColor(-100.0f, -18.0f, false),
                 renderedColor(-118.0f, 0.0f, false));
        // The Core has already calibrated a remote row. The client setting
        // belongs to its own radio and must not shift that row a second time.
        QCOMPARE(renderedColor(-100.0f, 18.0f, true),
                 renderedColor(-100.0f, 0.0f, true));

        for (float offset : {18.0f, -18.0f}) {
            SpectrumWidget local;
            SpectrumWidget alreadyCalibrated;
            local.m_waterfall = QImage(8, 2, QImage::Format_RGB32);
            alreadyCalibrated.m_waterfall = QImage(8, 2, QImage::Format_RGB32);
            local.setDbmCalOffset(offset);
            local.setWaterfallNFAGCEnabled(true);
            alreadyCalibrated.setWaterfallNFAGCEnabled(true);
            // Fix wave I1: each pan's noise floor is measured on the pixels
            // it is given, before its own calibration. The local pan sees
            // the raw row; the other sees a row that already carries the
            // offset. (Neither floor was set before, and NF-AGC used the
            // uncalibrated floor against a calibrated row, so both pans
            // agreed whatever the offset.)
            local.setMeasuredNoiseFloorForTest(-100.0f);
            alreadyCalibrated.setMeasuredNoiseFloorForTest(-100.0f + offset);
            local.pushWaterfallRow(rawRow);
            alreadyCalibrated.pushWaterfallRow(QVector<float>(8, -100.0f + offset));
            QCOMPARE(local.wfActiveLowThreshold(), alreadyCalibrated.wfActiveLowThreshold());
            QCOMPARE(local.wfActiveHighThreshold(), alreadyCalibrated.wfActiveHighThreshold());
        }

        const auto txColor = [](float rowDbm, float offset) {
            SpectrumWidget widget;
            widget.m_waterfall = QImage(8, 2, QImage::Format_RGB32);
            widget.setTxDisplayCalOffsetDb(offset);
            widget.setMoxOverlay(true);
            widget.pushTxWaterfallRow(0, QVector<float>(8, rowDbm));
            return widget.m_waterfall.pixel(0, widget.m_wfWriteRow);
        };
        QCOMPARE(txColor(-40.0f, 18.0f), txColor(-22.0f, 0.0f));

        SpectrumWidget local3d;
        SpectrumWidget reference3d;
        for (SpectrumWidget* widget : {&local3d, &reference3d}) {
            widget->m_waterfall = QImage(8, 2, QImage::Format_RGB32);
            widget->setSpectrumRenderMode(int(SpectrumRenderMode::Mode3D));
            widget->m_bandwidthHz = 24000;
        }
        local3d.setDbmCalOffset(18.0f);
        local3d.m_lastFullBinsDbm = QVector<float>(4096, -100.0f);
        reference3d.m_lastFullBinsDbm = QVector<float>(4096, -82.0f);
        local3d.pushWaterfallRow(rawRow);
        reference3d.pushWaterfallRow(QVector<float>(8, -82.0f));
        QVERIFY(local3d.m_dss.rowWideBandwidthMhzAtAge(0) > 0.0);
        const int localRing = local3d.m_dss.headRing();
        const int referenceRing = reference3d.m_dss.headRing();
        bool comparedWideBin = false;
        for (int c = 0; c < local3d.m_dss.cols(); ++c) {
            if (!local3d.m_dss.rowWideCoverageRing(localRing)[c]) {
                continue;
            }
            QCOMPARE(local3d.m_dss.rowWideDataRing(localRing)[c],
                     reference3d.m_dss.rowWideDataRing(referenceRing)[c]);
            comparedWideBin = true;
        }
        QVERIFY(comparedWideBin);
    }

    void acceptedGeometryReprojectsPaintedHistory()
    {
        SpectrumWidget widget;
        widget.setWaterfallTickerPausedForTest(true);
        SpectrumEndpointContext context;
        context.codec = {7, 1, -180, 0, 128, 128, 0};
        context.exactCentreHz = 14225000;
        context.exactSpanHz = 24000;
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000);
        // A previously painted RF marker captured at 14.225 MHz.
        // At 50 Hz/pixel a 1 kHz view correction moves it 20 pixels left.
        QImage painted(480, 2, QImage::Format_RGB32);
        painted.fill(Qt::black);
        painted.setPixel(240, 0, qRgb(255, 0, 0));
        widget.m_waterfall = painted;
        // Allocate ordinary history capacity and record the original RF window,
        // as real painted rows do. Projection changes only the live viewport.
        widget.ensureWaterfallHistory();
        widget.appendHistoryRow(reinterpret_cast<const QRgb*>(painted.constScanLine(0)), 1234);
        QCOMPARE(widget.m_wfHistoryRowCount, 1);
        const QImage capturedHistory = widget.m_waterfallHistory;
        const QVector<qint64> capturedTimestamps = widget.m_wfHistoryTimestamps;
        const auto capturedWindows = widget.m_wfHistoryWindows;
        const int capturedWriteRow = widget.m_wfHistoryWriteRow;
        const int capturedOffsetRows = widget.m_wfHistoryOffsetRows;
        const bool capturedLive = widget.m_wfLive;
        QVERIFY(capturedWriteRow >= 0 && capturedWriteRow < capturedHistory.height());
        QCOMPARE(capturedHistory.pixel(240, capturedWriteRow), qRgb(255, 0, 0));
        QCOMPARE(capturedTimestamps[capturedWriteRow], qint64(1234));
        QCOMPARE(capturedWindows[capturedWriteRow].centerHz, 14225000.0);
        QCOMPARE(capturedWindows[capturedWriteRow].bandwidthHz, 24000.0);
        for (int view = 0; view < 2; ++view) {
            ++context.codec.contextGeneration;
            context.exactCentreHz = view == 0 ? 14226000.0 : 14225000.0;
            widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000);
            if (view == 0) {
                QCOMPARE(widget.m_waterfall.pixel(220, 0), qRgb(255, 0, 0));
                QCOMPARE(widget.m_waterfall.pixel(240, 0), qRgb(0, 0, 0));
            } else {
                // Returning to the captured window restores the original pixels.
                QCOMPARE(widget.m_waterfall.pixel(240, 0), qRgb(255, 0, 0));
                QCOMPARE(widget.m_waterfall.pixel(220, 0), qRgb(0, 0, 0));
                QCOMPARE(widget.m_waterfall, painted);
            }
            QCOMPARE(widget.m_waterfallHistory, capturedHistory);
            QCOMPARE(widget.m_wfHistoryRowCount, 1);
            QCOMPARE(widget.m_wfHistoryTimestamps, capturedTimestamps);
            QCOMPARE(widget.m_wfHistoryWriteRow, capturedWriteRow);
            QCOMPARE(widget.m_wfHistoryOffsetRows, capturedOffsetRows);
            QCOMPARE(widget.m_wfLive, capturedLive);
            QCOMPARE(widget.m_wfHistoryWindows.size(), capturedWindows.size());
            for (int row = 0; row < capturedWindows.size(); ++row) {
                QCOMPARE(widget.m_wfHistoryWindows[row].centerHz, capturedWindows[row].centerHz);
                QCOMPARE(widget.m_wfHistoryWindows[row].bandwidthHz, capturedWindows[row].bandwidthHz);
            }
        }
    }

    void contextRenewalPreservesHistoryWhileRejectingOldData_data()
    {
        QTest::addColumn<bool>("moveView");
        QTest::newRow("fixed-view-source-retune") << false;
        QTest::newRow("small-view-tune") << true;
    }

    void contextRenewalPreservesHistoryWhileRejectingOldData()
    {
        QFETCH(bool, moveView);
        SpectrumWidget widget;
        widget.resize(500, 300);
        widget.show();
        QVERIFY(QTest::qWaitForWindowExposed(&widget));
        widget.setSpectrumRenderMode(int(SpectrumRenderMode::Mode3D));
        widget.setDssRowDivider(1);
        widget.setWfUpdatePeriodMs(20);
        SpectrumEndpointContext context;
        context.codec = {7, 1, -180, 0, 128, 128, 0};
        context.exactCentreHz = 14225000;
        context.exactSpanHz = 24000;
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000);
        DisplayCodecFrame frame;
        frame.context = context.codec;
        frame.traceDbm = QVector<float>(128, -90);
        frame.waterfallDbm = QVector<float>(128, -120);
        frame.waterfallAdvance = true;
        QVERIFY(widget.updateRemoteSpectrum(frame));
        QTRY_COMPARE(widget.dssRowsPushedForTest(), 1);
        QCOMPARE(widget.m_wfHistoryRowCount, 1);
        if (moveView) {
            context.exactCentreHz += 500;
            widget.setCenterFrequency(context.exactCentreHz);
        }
        const QImage paintedHistory = widget.m_waterfallHistory;
        const QImage paintedViewport = widget.m_waterfall;
        const auto timestamps = widget.m_wfHistoryTimestamps;
        ++context.codec.contextGeneration;
        widget.setRemoteSpectrumContext(context, 14225500, 192000);
        QCOMPARE(widget.dssRowsPushedForTest(), 1);
        QCOMPARE(widget.m_dss.rowCenterMhzAtAge(0), 14.225);
        QCOMPARE(widget.m_wfHistoryRowCount, 1);
        QCOMPARE(widget.m_waterfallHistory, paintedHistory);
        QCOMPARE(widget.m_waterfall, paintedViewport);
        QCOMPARE(widget.m_wfHistoryTimestamps, timestamps);
        // R-R3-21: the old trace stays, drawn at the frequency it was
        // captured at, until the new context's first frame; old data is
        // still refused.
        QCOMPARE(widget.renderedPixels().size(), 128);
        QCOMPARE(widget.renderedPixels().at(64), -90.0f);
        QVERIFY(!widget.updateRemoteSpectrum(frame));
        QTest::qWait(80);
        QCOMPARE(widget.dssRowsPushedForTest(), 1); // No replay of the old pending row.
        frame.context = context.codec;
        QVERIFY(widget.updateRemoteSpectrum(frame));
        QTRY_COMPARE(widget.dssRowsPushedForTest(), 2);
        QCOMPARE(widget.m_dss.rowCenterMhzAtAge(1), 14.225);
        QCOMPARE(widget.m_wfHistoryRowCount, 2);
        widget.setCenterFrequency(context.exactCentreHz + 200000);
        // Nothing captured lies in the new window: no trace.
        QVERIFY(widget.renderedPixels().isEmpty());
        QVERIFY(!widget.updateRemoteSpectrum(frame));
        widget.clearRemoteSpectrum();
        QVERIFY(!widget.updateRemoteSpectrum(frame));
        QTest::qWait(80);
        QCOMPARE(widget.dssRowsPushedForTest(), 0);
        QCOMPARE(widget.m_wfHistoryRowCount, 0);
    }

    // Parity Task 17 (B3.2): a remote pan's bin width, Hz/bin readout and
    // normalise shift follow the FFT size the Core granted, not this
    // window's idle engine (4096), and follow a new grant after a zoom.
    void remoteBinWidthFollowsTheCoresGrantedFftSize()
    {
        SpectrumWidget widget;
        widget.setDispNormalize(true);
        // Normalise applies with the Average, Sample and RMS detectors only.
        widget.setSpectrumDetector(SpectrumDetector::Average);
        SpectrumEndpointContext context;
        context.codec = {41, 1, -180, 0, 128, 128, 0};
        context.exactCentreHz = 14225000;
        context.exactSpanHz = 96000;
        context.targetFps = 30;
        QSignalSpy grants(&widget, &SpectrumWidget::remoteSpectrumGrantChanged);
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000, 16384);
        QCOMPARE(widget.remoteGrantedFftSize(), 16384);
        QCOMPARE(widget.binWidthHz(), 192000.0 / 16384.0);
        // No 6 dB error from a 4096-point guess: -10 log10(11.71875 Hz).
        QVERIFY(std::abs(widget.normalizeShiftDb()
                         - float(-10.0 * std::log10(192000.0 / 16384.0))) < 1.0e-4f);
        QCOMPARE(grants.size(), 1);

        // A zoom the Core answers with a finer engine.
        context.codec.contextGeneration++;
        context.exactSpanHz = 12000;
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000, 65536);
        QCOMPARE(widget.binWidthHz(), 192000.0 / 65536.0);
        QCOMPARE(grants.size(), 2);
        // The same grant again moves nothing.
        context.codec.contextGeneration++;
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000, 65536);
        QCOMPARE(grants.size(), 2);

        // Without a grant (0) the old guess stands until one arrives, and a
        // retired binding forgets the grant.
        widget.clearRemoteSpectrum();
        QCOMPARE(widget.remoteGrantedFftSize(), 0);
        QCOMPARE(widget.binWidthHz(), 192000.0 / 4096.0);
    }

    // R-DISP-RETUNE (third wave): the Core states which picture a context
    // continues and the window decides by that word alone. The span the Core
    // answers with is its crop, cut at FFT bin edges
    // (SpectrumReducer::visibleBinRange), a bin wider or narrower as the
    // view moves over the bins; the contexts here are built with that rule.
    // The window compares none of it: a picture the Core carried on is the
    // same picture where nothing the pan holds per pixel changed and a moved
    // one otherwise, and a picture the Core started again is a new one even
    // when every number in its context is the one before.
    void theCoresWordDecidesWhetherAPictureCarriedOn()
    {
        constexpr int kFftSize = 4096;
        constexpr double kRateHz = 192000.0;
        constexpr double kBinHz = kRateHz / kFftSize;
        constexpr double kSourceHz = 14'225'000.0;
        constexpr double kAskedSpanHz = 96000.0;
        quint32 generation = 0;
        const auto answer = [&generation](double sourceHz, double viewCenterHz,
                                          double askedSpanHz) {
            ReducerConfig crop;
            crop.centreHz = viewCenterHz;
            crop.spanHz = askedSpanHz;
            crop.streamCentreHz = sourceHz;
            crop.sampleRateHz = kRateHz;
            const std::pair<int, int> bins = SpectrumReducer::visibleBinRange(kFftSize, crop);
            SpectrumEndpointContext context;
            context.codec = {41, ++generation, -180, 0, 128, 128, 0};
            context.exactCentreHz = sourceHz - kRateHz * 0.5
                + (bins.first + bins.second + 1) * kBinHz * 0.5;
            context.exactSpanHz = (bins.second - bins.first + 1) * kBinHz;
            context.targetFps = 30;
            return context;
        };
        using Picture = SpectrumWidget::RemoteContextPicture;
        SpectrumWidget widget;
        const SpectrumEndpointContext first = answer(kSourceHz, kSourceHz, kAskedSpanHz);
        widget.setRemoteSpectrumContext(first, kSourceHz, kRateHz, kFftSize, false);
        QCOMPARE(widget.remoteContextPicture(), Picture::New);

        // The view dragged 12 010 Hz, 256.2 bins: the crop is one bin wider.
        const SpectrumEndpointContext dragged =
            answer(kSourceHz, kSourceHz + 12010.0, kAskedSpanHz);
        QCOMPARE(dragged.exactSpanHz - first.exactSpanHz, kBinHz);
        widget.setRemoteSpectrumContext(dragged, kSourceHz, kRateHz, kFftSize, true);
        QCOMPARE(widget.remoteContextPicture(), Picture::Moved);

        // Three bins narrower at another center under a retuned receiver. No
        // rule of the window's own would call this the same picture moved;
        // the Core carried it on, and that is all the window asks.
        SpectrumEndpointContext narrower =
            answer(kSourceHz + 1010.0, kSourceHz + 2020.0, kAskedSpanHz - 3.0 * kBinHz);
        QVERIFY(std::abs(narrower.exactSpanHz - dragged.exactSpanHz) >= 2.0 * kBinHz);
        widget.setRemoteSpectrumContext(narrower, kSourceHz + 1010.0, kRateHz, kFftSize, true);
        QCOMPARE(widget.remoteContextPicture(), Picture::Moved);

        // The same context again but for its generation, carried on: the
        // picture the pan shows.
        narrower.codec.contextGeneration = ++generation;
        widget.setRemoteSpectrumContext(narrower, kSourceHz + 1010.0, kRateHz, kFftSize, true);
        QCOMPARE(widget.remoteContextPicture(), Picture::Same);

        // And again, started afresh at the Core (its source restarted, say):
        // every number is the one before and it is a new picture.
        narrower.codec.contextGeneration = ++generation;
        widget.setRemoteSpectrumContext(narrower, kSourceHz + 1010.0, kRateHz, kFftSize, false);
        QCOMPARE(widget.remoteContextPicture(), Picture::New);

        // A Core that states no picture: the rule before this one. A context
        // that differs only in its dBm range or frame rate is the picture
        // shown; anything else, a move included, is a new one.
        SpectrumWidget plain;
        plain.setRemoteSpectrumContext(first, kSourceHz, kRateHz, kFftSize);
        QCOMPARE(plain.remoteContextPicture(), Picture::New);
        SpectrumEndpointContext ranged = first;
        ranged.codec.contextGeneration = ++generation;
        ranged.codec.minDbm = -150;
        ranged.codec.maxDbm = -20;
        ranged.targetFps = 15;
        plain.setRemoteSpectrumContext(ranged, kSourceHz, kRateHz, kFftSize);
        QCOMPARE(plain.remoteContextPicture(), Picture::Same);
        // Moved by a whole number of bins, so the span answered is the same.
        const SpectrumEndpointContext moved =
            answer(kSourceHz, kSourceHz + 256.0 * kBinHz, kAskedSpanHz);
        QCOMPARE(moved.exactSpanHz, first.exactSpanHz);
        plain.setRemoteSpectrumContext(moved, kSourceHz, kRateHz, kFftSize);
        QCOMPARE(plain.remoteContextPicture(), Picture::New);
        const SpectrumEndpointContext retuned =
            answer(kSourceHz + 256.0 * kBinHz, kSourceHz + 256.0 * kBinHz, kAskedSpanHz);
        plain.setRemoteSpectrumContext(retuned, kSourceHz + 256.0 * kBinHz, kRateHz, kFftSize);
        QCOMPARE(plain.remoteContextPicture(), Picture::New);
    }

    // Parity Task 17 (B3.10): the active peak hold falls at its rate per
    // second at the frame rate the Core sends (the context's, after the
    // display budget), not at this window's display timer.
    void remotePeakHoldDecaysAtTheCoresFrameRate()
    {
        SpectrumWidget widget;
        widget.setDisplayFps(30);
        widget.setActivePeakHoldEnabled(true);
        widget.setActivePeakHoldDurationMs(100);
        widget.setActivePeakHoldDropDbPerSec(60.0);
        SpectrumEndpointContext context;
        context.codec = {43, 1, -180, 0, 4, 4, 0};
        context.exactCentreHz = 10000000;
        context.exactSpanHz = 10000;
        context.targetFps = 10; // the budget lowered this pan to 10 frames a second
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000, 4096);
        QCOMPARE(widget.remoteFrameRate(), 10);
        DisplayCodecFrame frame;
        frame.context = context.codec;
        frame.traceDbm = QVector<float>(4, -50.0f);
        frame.waterfallDbm = QVector<float>(4, -110.0f);
        // Frames 100 ms apart at 10 a second. The first frame's reset holds
        // the trace back 500 ms (Thetis display.cs:859-877 [v2.10.3.15]):
        // the frame starting at 600 ms ends the delay, so the one at 700 ms
        // is the first to raise the peak. (At the window's 30 a frame the
        // delay would last 16 frames, not 7.)
        for (int i = 0; i < 7; ++i) {
            QVERIFY(widget.updateRemoteSpectrum(frame));
            QVERIFY(!widget.activePeakHoldActive());
        }
        QVERIFY(widget.updateRemoteSpectrum(frame));
        QVERIFY(widget.activePeakHoldActive());
        QCOMPARE(widget.activePeakHoldPeaksForTest().first(), -50.0f);
        frame.traceDbm = QVector<float>(4, -100.0f);
        QVERIFY(widget.updateRemoteSpectrum(frame));
        QVERIFY(widget.updateRemoteSpectrum(frame));
        // The peak raised at 700 ms holds through 800 ms (not more than the
        // 100 ms hold), then the frame at 900 ms drops it 60 dB/s / 10 = 6 dB.
        QCOMPARE(widget.activePeakHoldPeaksForTest().size(), 4);
        QVERIFY(std::abs(widget.activePeakHoldPeaksForTest().first() - -56.0f) < 1.0e-3f);
    }

    // Thetis display.cs:5011 [v2.10.3.15]: a transmitting pan's peak hold is
    // off unless "Update during TX" is on. The pan's MOX overlay is the
    // transmitting state, for a remote pan as for a local one.
    void peakHoldStopsWhileThePanTransmitsUnlessUpdateDuringTx()
    {
        SpectrumWidget widget;
        widget.setActivePeakHoldEnabled(true);
        widget.setActivePeakHoldDurationMs(100);
        widget.setActivePeakHoldDropDbPerSec(60.0);
        SpectrumEndpointContext context;
        context.codec = {44, 1, -180, 0, 4, 4, 0};
        context.exactCentreHz = 10000000;
        context.exactSpanHz = 10000;
        context.targetFps = 10;
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000, 4096);
        DisplayCodecFrame frame;
        frame.context = context.codec;
        frame.traceDbm = QVector<float>(4, -50.0f);
        frame.waterfallDbm = QVector<float>(4, -110.0f);
        // Past the 500 ms display delay after the first frame's reset.
        for (int i = 0; i < 8; ++i) {
            QVERIFY(widget.updateRemoteSpectrum(frame));
        }
        QVERIFY(widget.activePeakHoldActive());
        QCOMPARE(widget.activePeakHoldPeaksForTest().first(), -50.0f);

        widget.setDisplayDuplex(true);   // keep the receive axis and trace
        widget.setMoxOverlay(true);
        QVERIFY(!widget.activePeakHoldActive());
        frame.traceDbm = QVector<float>(4, -20.0f);
        QVERIFY(widget.updateRemoteSpectrum(frame));
        QVERIFY(widget.updateRemoteSpectrum(frame));
        QVERIFY(widget.updateRemoteSpectrum(frame));
        QCOMPARE(widget.activePeakHoldPeaksForTest().first(), -50.0f);

        widget.setActivePeakHoldOnTx(true);
        QVERIFY(widget.activePeakHoldActive());
        QVERIFY(widget.updateRemoteSpectrum(frame));
        QCOMPARE(widget.activePeakHoldPeaksForTest().first(), -20.0f);

        widget.setActivePeakHoldOnTx(false);
        widget.setMoxOverlay(false);
        QVERIFY(widget.activePeakHoldActive());
    }

    // Parity Task 17 (B3.9, C10, C11): in a remote window Spectrum Defaults
    // opens on the Core's stored FFT size, window, Hz/bin target and FPS
    // (the station keys this window holds from the Core), its readouts show
    // the Core's grant for the pan, and Cal Offset and Display Thread
    // Priority are disabled with their reasons.
    void spectrumDefaultsInARemoteWindowShowTheCoresSpectrum()
    {
        auto& settings = AppSettings::instance();
        const QStringList keys{QStringLiteral("DisplayFftSize"), QStringLiteral("DisplayFftWindow"),
                               QStringLiteral("DisplayHzPerBinTarget"),
                               QStringLiteral("DisplaySpectrumFps")};
        QHash<QString, QVariant> saved;
        for (const QString& key : keys) {
            if (settings.contains(key)) { saved.insert(key, settings.value(key)); }
        }
        const auto restore = qScopeGuard([&] {
            for (const QString& key : keys) {
                if (saved.contains(key)) { settings.setValue(key, saved.value(key)); }
                else { settings.remove(key); }
            }
        });
        settings.setValue(QStringLiteral("DisplayFftSize"), QStringLiteral("16384"));
        settings.setValue(QStringLiteral("DisplayFftWindow"), QStringLiteral("2"));
        settings.setValue(QStringLiteral("DisplayHzPerBinTarget"), QStringLiteral("3.5"));
        settings.setValue(QStringLiteral("DisplaySpectrumFps"), QStringLiteral("25"));

        RadioModel remote(RadioModel::Role::Remote);
        SpectrumWidget widget;
        NereusSDR::FFTEngine idle(-1); // A remote window's own engine does not run.
        remote.setSpectrumWidget(&widget);
        remote.setFftEngine(&idle);
        SpectrumDefaultsPage page(&remote);
        page.setStationSettingsAvailable(true, QString());

        QCOMPARE(page.m_fftSizeSlider->value(), 2);        // 4096 << 2
        QCOMPARE(page.m_windowCombo->currentIndex(), 2);   // Hann
        QCOMPARE(page.m_hzPerBinTargetSpin->value(), 3.5);
        QCOMPARE(page.m_fpSlider->value(), 25);
        QCOMPARE(page.m_fpSpin->value(), 25);
        // No grant yet: the stored size, no bin width.
        QCOMPARE(page.m_fftSizeReadout->text(), QStringLiteral("16384"));
        QCOMPARE(page.m_binWidthLabel->text(), QStringLiteral("0.000"));

        // The Core grants this pan 65536 points on a 192 kHz receiver.
        SpectrumEndpointContext context;
        context.codec = {51, 1, -180, 0, 128, 128, 0};
        context.exactCentreHz = 14225000;
        context.exactSpanHz = 12000;
        context.targetFps = 25;
        widget.setRemoteSpectrumContext(context, context.exactCentreHz, 192000, 65536);
        QCOMPARE(page.m_fftSizeReadout->text(), QStringLiteral("65536"));
        QCOMPARE(page.m_binWidthLabel->text(), QString::number(192000.0 / 65536.0, 'f', 3));
        QCOMPARE(page.m_binWidthReadout->text(),
                 QStringLiteral("%1 Hz/bin").arg(192000.0 / 65536.0, 0, 'f', 3));

        QVERIFY(!page.m_calOffsetSpin->isEnabled());
        QCOMPARE(page.m_calOffsetSpin->toolTip(),
                 QStringLiteral("The Core calibrates the display for its radio."));
        QVERIFY(!page.m_threadPriorityCombo->isEnabled());
        QCOMPARE(page.m_threadPriorityCombo->toolTip(),
                 QStringLiteral("The Core sets its own display thread priority."));
        // The Core's settings going away and coming back keeps them disabled.
        page.setStationSettingsAvailable(false, QStringLiteral("Waiting for the Core."));
        page.setStationSettingsAvailable(true, QString());
        QVERIFY(!page.m_calOffsetSpin->isEnabled());
        QVERIFY(!page.m_threadPriorityCombo->isEnabled());

        // A local window keeps both.
        RadioModel local;
        SpectrumWidget localWidget;
        NereusSDR::FFTEngine localEngine(-1);
        local.setSpectrumWidget(&localWidget);
        local.setFftEngine(&localEngine);
        SpectrumDefaultsPage localPage(&local);
        QVERIFY(localPage.m_calOffsetSpin->isEnabled());
        QVERIFY(localPage.m_threadPriorityCombo->isEnabled());
        remote.setSpectrumWidget(nullptr);
        remote.setFftEngine(nullptr);
        local.setSpectrumWidget(nullptr);
        local.setFftEngine(nullptr);
    }

    // Parity Task 17 follow-up (R-R3-01): Rendering > Decimation applies to
    // every pan in a local window, not only stream 0's engine: every engine
    // the pool has, and every engine it makes afterwards, as a remote window
    // sends it for every pan.
    void localDecimationReachesEveryPansEngine()
    {
        RadioModel local;
        SpectrumWidget widget;
        NereusSDR::FftEnginePool pool;
        NereusSDR::FFTEngine* stream0 = pool.engineForStream(0);
        NereusSDR::FFTEngine* stream1 = pool.engineForStream(1);
        QVERIFY(stream0 && stream1);
        local.setSpectrumWidget(&widget);
        local.setFftEngine(stream0);
        local.setFftEnginePool(&pool);
        SpectrumDefaultsPage page(&local);
        page.m_decimationSpin->setValue(6);
        QCOMPARE(stream0->decimation(), 6);
        QCOMPARE(stream1->decimation(), 6);
        NereusSDR::FFTEngine* stream2 = pool.engineForStream(2);
        QVERIFY(stream2);
        QCOMPARE(stream2->decimation(), 6);
        local.setSpectrumWidget(nullptr);
        local.setFftEngine(nullptr);
        local.setFftEnginePool(nullptr);
    }
};
QTEST_MAIN(TestRemoteSpectrumRender)
#include "tst_remote_spectrum_render.moc"
