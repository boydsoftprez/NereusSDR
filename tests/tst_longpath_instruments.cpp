// no-port-check: NereusSDR-original checks for the ported Longpath
// instruments and their container-content registration (workspace preview).
// Modification history (NereusSDR):
//   2026-12-14 - Check the first fresh trace after a presentation pause.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-14 - Retain detail and smooth pan fallback frames in the dock.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-14 - Exercise the filter with a partial pan and interrupted detail.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13 - Pace detailed filter display updates independently of delivery.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-11-26 - footerSetsItsValueSheetOnlyWhenTheColourChanges. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Final review fix wave (I9): a saved frequency instrument
//                 keeps its first other slice; a new one follows transmit.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Picker names without the "(Longpath)" suffix. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-07 - Written for the workspace visual review by J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - frequencyRowUsesSliceLetters. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Needles read their own context through the poller's
//                 reading consumers. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-08 - frequencyFollowsASliceAddedLater,
//                 barFooterMakesRoomForTheSecondTrough and
//                 noMeterReadingClearsTheSecondary. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-08 - previewNeedleIsInertAndSeeded and
//                 registrationReplayReachesOnlyTheNewWidget. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - editorShowsDeclaredProperties,
//                 compactAndLabelReachTheWidgets and
//                 sourceMenuCommitsTheContainerSource. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Review C: the source menu tick for a sliceId config,
//                 Advanced disabled for an unavailable declared type, named
//                 reading ids. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-11 - The source chip case no longer calls the removed header
//                 preview seam; its header is shown. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-11 - barFormsShowTheSameTextForNoReading. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-20 - Frequency (Custom) font, colour, centering and slice lines.
//                 Brian Sutton, AI-assisted via xAI Grok.
//   2026-10-22 - filterPaneCentreDragKeepsTheWidthAtTheCap. J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Claude Code.
//   2026-10-23 - frequencyShowsAfterTheStationAdoptsTheSlice. Brian Sutton,
//                 AI-assisted via xAI Grok.
//   2026-10-24 - frequencyShowsWhenRemoteSliceAccessArrives. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-25 - everyThetisReadingHasItsThetisScale,
//                 readingsThetisDoesNotScaleStayUnscaled,
//                 newReadingsDriveNeedleAndBar,
//                 reversePowerBarFollowsThePowerScale,
//                 editorListsEveryScaledReading and
//                 alreadyScaledReadingsAreUnchanged. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-25 - The second frequency line shows the transmit slice by
//                 default or the slice picked in "Second line":
//                 secondLinePicksItsSlice, secondLineFollowsTheTransmitSlice,
//                 frequencyEditorsNameSlices; the slice-letter, follow and
//                 Custom cases set a transmit slice. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - The VHF S9 rule on needles and bars, per slice:
//                 signalReadingsTakeTheVhfS9RuleOfTheirSlice,
//                 vhfS9RuleFollowsTheSliceAcross30MHz,
//                 secondReadingTakesTheVhfS9RuleOfItsBinding and
//                 previewTakesTheVhfS9RuleOnce. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Fade on RX / Fade on TX on the five types:
//                 everyTypeDeclaresTheFadeToggles,
//                 fadeFollowsTransmitOnEveryType,
//                 rowMadeWhileTransmittingStartsInTheTransmitLook,
//                 fadedRowsStillTakeTheMouse and
//                 previewRowTakesTheTransmitState; a needle's editor now
//                 has the fade rows. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
#include <QtTest>
#include <cstring>
#include <limits>
#include <optional>
#include <QAbstractButton>
#include <QApplication>
#include <QMouseEvent>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLineEdit>
#include <QMenu>
#include <QPaintDevice>
#include <QPaintEngine>
#include <QPainter>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QTimer>
#include <QLabel>
#include <QLayout>
#include <QPushButton>
#include <QSizePolicy>
#include <QSpinBox>
#include <QLoggingCategory>
#include <QScopeGuard>
#include <QSplitter>
#include <QTemporaryDir>
#include <QWheelEvent>
#include <QWindow>
#include "core/AppSettings.h"
#include "core/SliceOwnership.h"
#include "core/antenna/AmateurBands.h"
#include "core/session/SliceAccessPolicy.h"
#include "gui/containers/ContainerContentHost.h"
#include "gui/containers/ContentEntryMigration.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ContainerManager.h"
#include "gui/containers/ContainerPreviewWidget.h"
#include "gui/containers/ContainerWidget.h"
#include "gui/containers/ContainerWorkspaceStore.h"
#include "gui/containers/ContentFade.h"
#include "gui/containers/ContentPropertyEditor.h"
#include "gui/containers/WorkspaceHeader.h"
#include "gui/instruments/BarInstrument.h"
#include "gui/instruments/FrequencyInstrument.h"
#include "gui/instruments/InstrumentFooter.h"
#include "gui/instruments/LongpathContent.h"
#include "gui/instruments/NeedleInstrument.h"
#include "gui/instruments/ReadingSource.h"
#include "gui/meters/MeterPoller.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/SpectrumWidget.h"
#include "gui/widgets/BandwidthFilterPane.h"
#include "models/MainPowerMeter.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;

namespace {

void settle()
{
    for (int pass = 0; pass < 6; ++pass) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        QCoreApplication::processEvents(QEventLoop::AllEvents);
    }
}

// The rich text of the instrument's VFO row (the only label with two
// <font> runs).
QString vfoRowText(const QWidget& w)
{
    for (const QLabel* l : w.findChildren<QLabel*>()) {
        if (l->text().count(QStringLiteral("<font")) == 2) { return l->text(); }
    }
    return {};
}

// A paint device that keeps the text drawn on it and nothing else.
class TextObserverEngine final : public QPaintEngine {
public:
    TextObserverEngine() : QPaintEngine(AllFeatures) {}
    QStringList texts;
    bool begin(QPaintDevice* device) override
    {
        setPaintDevice(device);
        setActive(true);
        return true;
    }
    bool end() override
    {
        setActive(false);
        return true;
    }
    void updateState(const QPaintEngineState&) override {}
    Type type() const override { return User; }
    void drawPixmap(const QRectF&, const QPixmap&, const QRectF&) override {}
    void drawImage(const QRectF&, const QImage&, const QRectF&, Qt::ImageConversionFlags) override {}
    void drawPath(const QPainterPath&) override {}
    void drawPolygon(const QPointF*, int, PolygonDrawMode) override {}
    void drawTextItem(const QPointF&, const QTextItem& item) override { texts.append(item.text()); }
};
class TextObserverDevice final : public QPaintDevice {
public:
    explicit TextObserverDevice(QSize size) : m_size(size) {}
    QPaintEngine* paintEngine() const override { return &m_engine; }
    const QStringList& texts() const { return m_engine.texts; }

protected:
    int metric(PaintDeviceMetric metric) const override
    {
        switch (metric) {
        case PdmWidth: return m_size.width();
        case PdmHeight: return m_size.height();
        case PdmDpiX: case PdmDpiY: case PdmPhysicalDpiX: case PdmPhysicalDpiY: return 96;
        case PdmDepth: return 32;
        case PdmDevicePixelRatio: return 1;
        case PdmDevicePixelRatioScaled: return int(devicePixelRatioFScale());
        default: return QPaintDevice::metric(metric);
        }
    }

private:
    QSize m_size;
    mutable TextObserverEngine m_engine;
};

// The text a bar draws at `size` (its footer is a child widget and draws
// its own).
QStringList textsDrawnBy(BarInstrument& bar, QSize size)
{
    TextObserverDevice device(size);
    QPainter painter(&device);
    bar.paintInto(painter, size, false);
    painter.end();
    return device.texts();
}

// The value at the right of an instrument's footer: the last label in it.
QString footerValueText(const QWidget& instrument)
{
    const auto* footer = instrument.findChild<InstrumentFooter*>();
    if (!footer || !footer->layout() || footer->layout()->count() == 0) { return {}; }
    const auto* value = qobject_cast<QLabel*>(footer->layout()->itemAt(footer->layout()->count() - 1)->widget());
    return value ? value->text() : QString();
}


// One reading Thetis draws on a calibrated bar or needle: its binding,
// picker label and calibration (key, position). The red threshold is the
// HighPoint key; none for the ANANMM volts and amps needles (linear).
struct ThetisScaleCase {
    int binding;
    const char* label;
    QList<QPair<double, double>> calibration;
    std::optional<double> threshold;
};

QList<ThetisScaleCase> thetisScaleCases()
{
    // Thetis MeterManager.cs [v2.10.3.15] ScaleCalibration and HighPoint.
    const QList<QPair<double, double>> adc{{-120.0, 0.0}, {-20.0, 0.8333}, {0.0, 0.99}};
    const QList<QPair<double, double>> agc{{-125.0, 0.0}, {0.0, 0.5}, {125.0, 0.99}};
    const QList<QPair<double, double>> agcGain{{-50.0, 0.0}, {100.0, 0.857}, {125.0, 0.99}};
    const QList<QPair<double, double>> pbSnr{{0.0, 0.0}, {50.0, 0.8333}, {60.0, 0.99}};
    const QList<QPair<double, double>> power{{0.0, 0.0}, {5.0, 0.1875}, {10.0, 0.375},
                                             {50.0, 0.5625}, {100.0, 0.75}, {120.0, 0.99}};
    const QList<QPair<double, double>> stage{{-30.0, 0.0}, {0.0, 0.665}, {12.0, 0.99}};
    const QList<QPair<double, double>> gain{{0.0, 0.0}, {20.0, 0.8}, {25.0, 0.99}};
    const QList<QPair<double, double>> group{{-30.0, 0.0}, {0.0, 0.5}, {25.0, 0.99}};
    const QList<QPair<double, double>> volts{{10.0, 0.0}, {12.5, 0.5}, {15.0, 1.0}};
    const QList<QPair<double, double>> amps{{0.0, 0.0}, {10.0, 0.5}, {20.0, 1.0}};
    return {
        {MeterBinding::AdcPeak, "RX: ADC Peak", adc, -20.0},
        {MeterBinding::AdcAvg, "RX: ADC Avg", adc, -20.0},
        {MeterBinding::AgcPeak, "RX: AGC Peak", agc, 0.0},
        {MeterBinding::AgcAvg, "RX: AGC Avg", agc, 0.0},
        {MeterBinding::AgcGain, "RX: AGC Gain", agcGain, 100.0},
        {MeterBinding::PbSnr, "RX: PB SNR", pbSnr, 50.0},
        // AddPWRBar's HighPoint is ElementAt(4), 100 W.
        {MeterBinding::TxReversePower, "TX: Reverse Power", power, 100.0},
        {MeterBinding::TxMic, "TX: Mic", stage, 0.0},
        {MeterBinding::TxMicPeak, "TX: Mic Peak", stage, 0.0},
        {MeterBinding::TxEq, "TX: EQ", stage, 0.0},
        {MeterBinding::TxEqPeak, "TX: EQ Peak", stage, 0.0},
        {MeterBinding::TxLeveler, "TX: Leveler", stage, 0.0},
        {MeterBinding::TxLevelerPeak, "TX: Leveler Peak", stage, 0.0},
        {MeterBinding::TxAlcPeak, "TX: ALC Peak", stage, 0.0},
        {MeterBinding::TxCfc, "TX: CFC", stage, 0.0},
        {MeterBinding::TxCfcPeak, "TX: CFC Peak", stage, 0.0},
        {MeterBinding::TxComp, "TX: Compressor", stage, 0.0},
        {MeterBinding::TxCompPeak, "TX: Compressor Peak", stage, 0.0},
        {MeterBinding::TxLevelerGain, "TX: Leveler Gain", gain, 20.0},
        {MeterBinding::TxAlcGain, "TX: ALC Gain", gain, 20.0},
        {MeterBinding::TxCfcGain, "TX: CFC Gain", gain, 20.0},
        {MeterBinding::TxAlcGroup, "TX: ALC Group", group, 0.0},
        {MeterBinding::HwVolts, "HW: Volts", volts, std::nullopt},
        {MeterBinding::HwAmps, "HW: Amps", amps, std::nullopt},
    };
}

} // namespace

// Longpath's NoiseFloor and RadeSnr reading ids, kept local in
// ReadingSource.cpp (LongpathBinding); MeterBinding has neither.
constexpr int kNoiseFloorReading = 9;
constexpr int kRadeSnrReading = 10;

// The five Longpath widget types.
constexpr const char* kLongpathTypes[] = {LongpathContent::kFrequencyType, LongpathContent::kFrequencyCustomType,
                                          LongpathContent::kNeedleType, LongpathContent::kBarType,
                                          LongpathContent::kFilterType};

// A container manager over a workspace store, as the app has one.
struct FadeHarness {
    explicit FadeHarness(ContainerContentRegistry& registry)
    {
        dock.resize(900, 900);
        manager.setWorkspaceAdapter(&store, &registry);
    }
    bool commit(const QVector<ContainerDocument>& containers)
    {
        WorkspaceDocument document;
        for (const ContainerDocument& c : containers) { document.containers.append(c); }
        document.mainContainerId = containers.constFirst().id;
        const auto committed = manager.commitWorkspace(document, store.snapshot().revision);
        settle();
        return committed.status == CommitStatus::Saved;
    }
    QTemporaryDir directory;
    AppSettings settings{directory.filePath(QStringLiteral("fade.xml"))};
    ContainerWorkspaceStore store{settings};
    QWidget dock;
    QSplitter splitter;
    ContainerManager manager{&dock, &splitter};
};

ContainerDocument fadeContainer(const QString& id, ContentLayout layout)
{
    ContainerDocument c;
    c.id = id;
    c.name = id;
    c.layout = layout;
    c.dockMode = DockMode::OverlayDocked;
    c.geometry = QRect(10, 10, 380, 860);
    return c;
}

ContentEntry fadeEntry(const ContainerContentRegistry& registry, const QString& typeId, const QString& id,
                       bool fadeOnRx, bool fadeOnTx)
{
    ContentEntry entry = registry.makeEntry(typeId);
    entry.id = id;
    if (fadeOnRx) { entry.config.insert(QString::fromLatin1(ContentFade::kFadeOnRxKey), true); }
    if (fadeOnTx) { entry.config.insert(QString::fromLatin1(ContentFade::kFadeOnTxKey), true); }
    return entry;
}

QWidget* rowWidget(const ContainerContentHost& host, const QString& entryId)
{
    for (const auto& row : host.entryRows()) {
        if (row.entryId == entryId) { return row.widget; }
    }
    return nullptr;
}

class TstLongpathInstruments : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { WorkspacePreview::setEnabledForTest(true); }
    void cleanupTestCase() { WorkspacePreview::setEnabledForTest(false); }

    void frequencyInstrumentSizesAtDefaultForm()
    {
        FrequencyInstrument w;
        QCOMPARE(w.form(), FrequencyInstrument::Form::NumberOnly);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        settle();
        QVERIFY(w.vfoRowVisible());
        // Longpath FrequencyInstrument.cpp:194-216: {max(240, digit row at
        // 12 px + 28), 74} with the A/B row shown. At 12 px the digit row
        // is well under 212 px, so the documented floor holds.
        QCOMPARE(w.minimumSizeHint(), QSize(240, 74));
        // FrequencyInstrument.cpp:218-253: {max(360, layout), max(40, layout)}.
        const QSize fromLayout = w.layout()->sizeHint();
        QCOMPARE(w.sizeHint(), QSize(qMax(360, fromLayout.width()), qMax(40, fromLayout.height())));
        QCOMPARE(w.sizeHint().width(), 360);
        // Hiding the A/B row gives its height back to the minimum.
        w.setVfoRowVisible(false);
        QVERIFY(w.minimumSizeHint().height() < 74);
        QVERIFY(w.minimumSizeHint().height() >= 40);
    }

    void stripFormsReserveTheirStripAtMinimum()
    {
        // NereusSDR fix: the BandStrip / FlatArc reservation is part of the
        // minimum height, so the digit row is not squeezed at the minimum.
        FrequencyInstrument number;
        FrequencyInstrument strip;
        strip.setForm(FrequencyInstrument::Form::BandStrip);
        FrequencyInstrument arc;
        arc.setForm(FrequencyInstrument::Form::FlatArc);
        for (FrequencyInstrument* w : {&number, &strip, &arc}) {
            w->show();
            QVERIFY(QTest::qWaitForWindowExposed(w));
        }
        settle();
        QVERIFY(strip.minimumSizeHint().height() > number.minimumSizeHint().height());
        QVERIFY(arc.minimumSizeHint().height() > strip.minimumSizeHint().height());
        QVERIFY(strip.minimumSizeHint().height() <= strip.sizeHint().height());
        QVERIFY(arc.minimumSizeHint().height() <= arc.sizeHint().height());
    }

    // The bar and needle set the footer's value colour on every reading.
    // Setting a style sheet re-polishes the label even when it is the
    // same sheet, so the footer sets it only when the colour changes.
    void footerSetsItsValueSheetOnlyWhenTheColourChanges()
    {
        InstrumentFooter footer;
        const int afterConstruction = footer.valueStyleSheetSetsForTest();
        QCOMPARE(afterConstruction, 1);
        const QColor red(QStringLiteral("#ff3030"));
        footer.setValueColour(red);
        QCOMPARE(footer.valueStyleSheetSetsForTest(), afterConstruction + 1);
        for (int reading = 0; reading < 100; ++reading) {
            footer.setValueColour(red);
        }
        QCOMPARE(footer.valueStyleSheetSetsForTest(), afterConstruction + 1);
        footer.setValueColour(QColor(QStringLiteral("#30ff30")));
        QCOMPARE(footer.valueStyleSheetSetsForTest(), afterConstruction + 2);

        // Through the bar: 100 readings of one colour set it once at most.
        BarInstrument bar;
        QVERIFY(bar.setPrimary(MeterBinding::TxSwr));
        bar.onReading(MeterBinding::TxSwr, 1.25);
        auto* barFooter = bar.findChild<InstrumentFooter*>();
        QVERIFY(barFooter);
        const int afterFirst = barFooter->valueStyleSheetSetsForTest();
        for (int reading = 0; reading < 100; ++reading) {
            bar.onReading(MeterBinding::TxSwr, 1.25);
        }
        QCOMPARE(barFooter->valueStyleSheetSetsForTest(), afterFirst);
    }

    void barFooterOnlyWhenItFits()
    {
        // NereusSDR fix: the footer shows at the preferred size and is
        // hidden at the minimum instead of covering the trough.
        BarInstrument bar;
        bar.setPrimary(MeterBinding::TxSwr);
        bar.onReading(MeterBinding::TxSwr, 1.25);
        bar.resize(bar.sizeHint());
        bar.show();
        QVERIFY(QTest::qWaitForWindowExposed(&bar));
        settle();
        auto* footer = bar.findChild<InstrumentFooter*>();
        QVERIFY(footer);
        QVERIFY(footer->isVisible());
        QVERIFY(bar.sizeHint().height() >= 74);
        bar.resize(bar.minimumSizeHint());
        settle();
        QVERIFY(!footer->isVisible());
        bar.resize(bar.sizeHint());
        settle();
        QVERIFY(footer->isVisible());
    }

    void barFormsShowTheSameTextForNoReading()
    {
        // Forward power large beside reflected power and SWR slim: with
        // nothing measured the full form's footer and the compact form's
        // value line show the same single dash, the one the needle's
        // footer shows too.
        const QString dash(QChar(0x2013));
        BarInstrument full;
        QVERIFY(full.setPrimary(MeterBinding::TxSwr));
        BarInstrument compact;
        compact.setCompact(true);
        QVERIFY(compact.setPrimary(MeterBinding::TxSwr));
        QVERIFY(compact.setSecondary(MeterBinding::TxPower));
        NeedleInstrument needle;
        QVERIFY(needle.setPrimary(MeterBinding::SignalPeak));
        const QSize slim(320, compact.sizeHint().height());

        const auto compactPlaceholders = [&] {
            QStringList drawn = textsDrawnBy(compact, slim);
            // What is left beside the two names is the two values.
            const int before = drawn.size();
            drawn.removeAll(readingFor(MeterBinding::TxSwr)->thetisName());
            drawn.removeAll(readingFor(MeterBinding::TxPower)->thetisName());
            return before - drawn.size() == 2 ? drawn : QStringList{QStringLiteral("names not drawn")};
        };
        QVERIFY(!full.hasValue() && !compact.hasValue() && !compact.hasSecondValue());
        QCOMPARE(footerValueText(full), dash);
        QCOMPARE(footerValueText(needle), dash);
        QCOMPARE(compactPlaceholders(), (QStringList{dash, dash}));

        // With readings each shows its value; cleared, the dash again.
        full.onReading(MeterBinding::TxSwr, 1.25);
        compact.onReading(MeterBinding::TxSwr, 1.25);
        compact.onReading(MeterBinding::TxPower, 50.0);
        const QString swr = readingFor(MeterBinding::TxSwr)->textWithUnit(1.25);
        QVERIFY(swr != dash);
        QCOMPARE(footerValueText(full), swr);
        QCOMPARE(compactPlaceholders(), (QStringList{swr, readingFor(MeterBinding::TxPower)->textWithUnit(50.0)}));
        full.clearValue();
        compact.clearValue();
        QCOMPARE(footerValueText(full), dash);
        QCOMPARE(compactPlaceholders(), (QStringList{footerValueText(full), footerValueText(full)}));
    }

    void barFooterMakesRoomForTheSecondTrough()
    {
        // NereusSDR fix: with a secondary reading the second trough takes
        // part of the height, so the footer needs more to fit. Setting the
        // secondary at a fixed size hides the footer at once.
        BarInstrument bar;
        bar.setPrimary(MeterBinding::TxSwr);
        bar.onReading(MeterBinding::TxSwr, 1.25);
        bar.show();
        QVERIFY(QTest::qWaitForWindowExposed(&bar));
        auto* footer = bar.findChild<InstrumentFooter*>();
        QVERIFY(footer);
        bar.resize(bar.sizeHint());
        settle();
        QVERIFY(footer->isVisible());
        QVERIFY(bar.setSecondary(MeterBinding::TxPower));
        settle();
        QVERIFY(!footer->isVisible());
        bar.resize(bar.minimumSizeHint());
        settle();
        QVERIFY(!footer->isVisible());
        bar.resize(bar.sizeHint());
        settle();
        QVERIFY(footer->isVisible());
        QVERIFY(bar.setSecondary(-1));
        settle();
        QVERIFY(footer->isVisible());
    }

    void frequencyGroupingAndParsing()
    {
        FrequencyInstrument w;
        w.setFrequency(14225000.0);
        QCOMPARE(w.groupedText(), QStringLiteral("14.225.000"));
        w.setFrequency(7185000.0);
        QCOMPARE(w.groupedText(), QStringLiteral("7.185.000"));
        QCOMPARE(FrequencyInstrument::parseUserFrequency(QStringLiteral("7.230.000")), 7230000.0);
        QCOMPARE(FrequencyInstrument::parseUserFrequency(QStringLiteral("7230")), 7230000.0);
        QCOMPARE(AmateurBands::containing(14225000.0).name, QStringLiteral("20 m"));
    }

    void miniTraceAndResponseFollowSpan()
    {
        BandwidthFilterPane pane;
        pane.resize(460, 180);
        pane.setVfoFrequency(14200000);
        pane.setHasFrequency(true);
        pane.setFilter(100, 2800);
        QVector<float> bins(1024, -115);
        bins[600] = -50;
        pane.setMiniTrace(bins, 14200000, 20000);
        QCOMPARE(pane.traceForTest().size(), 512);
        QCOMPARE(pane.traceForTest().at(344), -50.0f);
        const QImage plain = pane.grab().toImage();
        pane.setResponse({-100, 0, 0, -100}, 0, 1000);
        const QImage overlay = pane.grab().toImage();
        QVERIFY(plain != overlay);
        const auto moveTo = [&](int x) {
            const QPointF pos(x,90);
            QMouseEvent hover(QEvent::MouseMove,pos,pos,Qt::NoButton,Qt::NoButton,Qt::NoModifier);
            QApplication::sendEvent(&pane,&hover);
        };
        // At 10 kHz span the 100 Hz edge is just right of centre. Its
        // magnified WDSP response should appear on the opposite side.
        moveTo(234);
        const QImage detail = pane.grab().toImage();
        const QRect inset(20,50,130,75);
        QVERIFY(detail.copy(inset) != overlay.copy(inset));
        moveTo(12);
        QCOMPARE(pane.grab().toImage(),overlay);
        pane.setResponse({}, 0, 0);
        QCOMPARE(plain, pane.grab().toImage());
        pane.setSpan(4000);
        QVERIFY(pane.traceForTest().isEmpty());
        pane.setMiniTrace(bins, 14200000, 20000);
        QCOMPARE(pane.traceForTest().size(), 205);
        QCOMPARE(*std::max_element(pane.traceForTest().cbegin(), pane.traceForTest().cend()), -50.0f);
    }

    void settledMiniTraceWakesOnFirstFreshFrame()
    {
        BandwidthFilterPane pane;
        pane.setVfoFrequency(7180000);
        pane.show();
        QVERIFY(QTest::qWaitForWindowExposed(&pane));
        QVector<float> bins(1024, -110);
        pane.setMiniTrace(bins, 7180000, 20000);
        bins[512] = -100;
        pane.setMiniTrace(bins, 7180000, 20000);
        QTRY_VERIFY(!pane.movingForTest());
        const float settled = pane.displayedTraceForTest().at(256);
        QTest::qWait(40);
        bins[512] = -50;
        pane.setMiniTrace(bins, 7180000, 20000);
        // No event loop turn between delivering the fresh frame and checking.
        QVERIFY(pane.displayedTraceForTest().at(256) > settled);
        QVERIFY(pane.displayedTraceForTest().at(256) <= pane.traceForTest().at(256));
        const auto target = pane.traceForTest();
        QTRY_VERIFY(!pane.movingForTest());
        QCOMPARE(pane.displayedTraceForTest(), target);
    }

    void detailedTraceMovesWithoutResamplingOrReplaying()
    {
        BandwidthFilterPane pane;
        pane.setVfoFrequency(7180000);
        pane.show();
        QVERIFY(QTest::qWaitForWindowExposed(&pane));
        QVector<float> bins(1024, -110);
        pane.setMiniTrace(bins, 7180000, 20000);
        QCOMPARE(pane.displayedTraceForTest(), pane.traceForTest());
        bins[512] = -50;
        pane.setMiniTrace(bins, 7180000, 20000);
        const QVector<float> target = pane.traceForTest();
        const QVector<float> average = pane.averageForTest();
        QVERIFY(pane.movingForTest());
        QVERIFY(pane.displayedTraceForTest().at(256) < target.at(256));
        QTRY_VERIFY(!pane.movingForTest());
        QCOMPARE(pane.displayedTraceForTest(), target);
        QCOMPARE(pane.traceForTest(), target);
        QCOMPARE(pane.averageForTest(), average);

        bins[512] = -100;
        pane.setMiniTrace(bins, 7180000, 20000);
        pane.setMiniTrace(bins, 7180000, 40000, true);
        QCOMPARE(pane.displayedTraceForTest(), pane.traceForTest());
        QCOMPARE(pane.displayedTraceForTest().size(), 256);
        QVERIFY(!pane.movingForTest());
        pane.setMiniTrace(bins, 7180000, 40000, true);
        pane.setVfoFrequency(7190000);
        QVERIFY(!pane.movingForTest());
        QVERIFY(pane.displayedTraceForTest().isEmpty());
        pane.setMiniTrace(bins, 7190000, 20000);
        pane.setMiniTrace(bins, 7190000, 20000);
        pane.hide();
        QTRY_VERIFY(!pane.movingForTest());
        pane.setMiniTrace({}, 0, 0);
        QVERIFY(pane.displayedTraceForTest().isEmpty());
    }

    void filterFallsBackToVisiblePanAndRecoversDetail()
    {
        RadioModel model;
        model.addSlice();
        SliceModel* slice = model.slices().at(0);
        slice->setFrequency(7160000);
        SpectrumWidget pan;
        pan.setFrequencyRange(7159000, 10000);
        QVector<float> pixels(1000, -120);
        pixels[600] = -65; // At the VFO, with the rightmost 1 kHz off screen.
        pan.setRenderedPixelsForTest(pixels);
        LongpathContent::Sources sources;
        sources.radio = &model;
        sources.sliceForContext = [slice](const QJsonObject&) { return slice; };
        sources.spectrumForSlice = [&pan](SliceModel*) { return &pan; };
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, sources);
        const ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kFilterType));
        QWidget parent;
        std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
        auto* pane = qobject_cast<BandwidthFilterPane*>(widget.get());
        QVERIFY(pane);
        parent.show();
        QVERIFY(QTest::qWaitForWindowExposed(&parent));
        const QVector<float> bins(1024, -98);
        pane->setMiniTrace(bins, 7160000, 20000);
        QVERIFY(pane->hasMiniTrace());
        pane->setMiniTrace({}, 0, 0);
        QTRY_VERIFY_WITH_TIMEOUT(!pane->traceForTest().isEmpty(), 500);
        const auto& trace = pane->traceForTest();
        QCOMPARE(*std::max_element(trace.cbegin(), trace.cend()), -65.0f);
        // The pan already contains 900 samples across the visible 9 kHz.
        // Do not decimate this to the old 58-point fallback on a narrow dock.
        QVERIFY(trace.size() >= 300);
        QTRY_VERIFY(pane->movingForTest());
        const QVector<float> fallback = trace;
        pane->setMiniTrace({}, 0, 0);
        QCOMPARE(trace, fallback);
        pan.setFrequencyRange(7161000, 10000);
        pixels.fill(-113.0f);
        pan.setRenderedPixelsForTest(pixels);
        QTRY_COMPARE(trace, QVector<float>(fallback.size(), -113.0f));
        pane->setMiniTrace(bins, 7160000, 20000);
        QVERIFY(pane->hasMiniTrace());
        QCOMPARE(pane->traceForTest(), QVector<float>(512, -98));
        QTRY_VERIFY_WITH_TIMEOUT(!pane->hasMiniTrace() && !trace.isEmpty(), 2000);
        pan.setFrequencyRange(7180000, 10000);
        pan.setRenderedPixelsForTest(pixels);
        QTRY_VERIFY(trace.isEmpty());
        pane->setMiniTrace(bins, 7160000, 20000);
        QCOMPARE(pane->traceForTest(), QVector<float>(512, -98));
    }

    void bandwidthFilterPaneSizes()
    {
        BandwidthFilterPane pane;
        QCOMPARE(pane.minimumSize(), QSize(180, 84));
        QCOMPARE(pane.sizeHint(), QSize(360, 140));
    }

    // R-CW-24: a CW receiver sits one pitch off its dial, so the pane draws
    // the passband around the VFO line, where a carrier on the dial is, and
    // a drag still reports baseband filter numbers.
    void filterPaneDrawsACwPassbandAroundTheDial()
    {
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false"));
        const auto restoreRules = qScopeGuard([] { QLoggingCategory::setFilterRules(QString()); });
        RadioModel model;
        model.addSlice();
        SliceModel* slice = model.slices().at(0);
        const int savedPitch = model.cwPitchHz();
        const auto restorePitch = qScopeGuard([&] { model.setCwPitchHz(savedPitch); });
        model.setCwPitchHz(600);
        slice->setFrequency(10108000.0);
        slice->setDspMode(DSPMode::CWU);
        slice->setFilter(400, 800);

        LongpathContent::Sources sources;
        sources.radio = &model;
        sources.sliceForContext = [slice](const QJsonObject&) { return slice; };
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, sources);
        const ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kFilterType));
        QWidget parent;
        std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
        auto* pane = qobject_cast<BandwidthFilterPane*>(widget.get());
        QVERIFY(pane);
        QCOMPARE(pane->vfoFrequency(), 10108000.0);
        QCOMPARE(pane->passbandOffset(), -600);

        // 10 kHz across: the middle of the pane is the dial. Before the
        // shift was drawn the passband sat at 540..580 of 1000 pixels.
        pane->resize(1000, 140);
        const int mid = pane->width() / 2;
        const auto press = [&](QEvent::Type type, int x, Qt::MouseButtons buttons) {
            const QPointF pos(x, 60);
            QMouseEvent event(type, pos, pos, type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                              buttons, Qt::NoModifier);
            QApplication::sendEvent(pane, &event);
        };
        QSignalSpy centre(pane, &BandwidthFilterPane::filterCentreChanged);
        QSignalSpy edges(pane, &BandwidthFilterPane::filterChanged);
        press(QEvent::MouseButtonPress, mid, Qt::LeftButton);
        press(QEvent::MouseMove, mid, Qt::LeftButton);
        press(QEvent::MouseButtonRelease, mid, Qt::NoButton);
        QCOMPARE(centre.count(), 1);
        QCOMPARE(centre.at(0).at(0).toInt(), 600);
        QCOMPARE(edges.count(), 0);
        QCOMPARE(slice->filterLow(), 400);
        QCOMPARE(slice->filterHigh(), 800);

        model.setCwPitchHz(700);
        QCOMPARE(pane->passbandOffset(), -700);
        slice->setDspMode(DSPMode::CWL);
        QCOMPARE(pane->passbandOffset(), 700);
        slice->setDspMode(DSPMode::USB);
        QCOMPARE(pane->passbandOffset(), 0);
    }

    // The pane's centre drag moves the whole passband through
    // SliceModel::shiftFilter: at the 10 kHz cap the width is kept, as
    // Thetis's whole-filter drag does (console.cs:50630-50636 [v2.10.3.15]).
    void filterPaneCentreDragKeepsTheWidthAtTheCap()
    {
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false"));
        const auto restoreRules = qScopeGuard([] { QLoggingCategory::setFilterRules(QString()); });
        RadioModel model;
        model.addSlice();
        SliceModel* slice = model.slices().at(0);
        slice->setDspMode(DSPMode::USB);
        slice->setFilter(100, 3100);

        LongpathContent::Sources sources;
        sources.radio = &model;
        sources.sliceForContext = [slice](const QJsonObject&) { return slice; };
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, sources);
        const ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kFilterType));
        QWidget parent;
        std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
        auto* pane = qobject_cast<BandwidthFilterPane*>(widget.get());
        QVERIFY(pane);

        emit pane->editRequested();
        const auto controls = pane->findChildren<QSpinBox*>();
        QCOMPARE(controls.size(), 4);
        controls[1]->setValue(2751);
        QCOMPARE(slice->filterLow(), 100);
        QCOMPARE(slice->filterHigh(), 2851);
        controls[2]->setValue(2900);
        controls[1]->setValue(2500);
        QCOMPARE(slice->filterLow(), 400);
        QCOMPARE(slice->filterHigh(), 2900);
        slice->setLimitFiltersToSidebands(false);
        controls[0]->setValue(-200);
        controls[1]->setValue(3000);
        QCOMPARE(slice->filterLow(), -200);
        QCOMPARE(slice->filterHigh(), 2800);
        slice->setLimitFiltersToSidebands(true);
        controls[1]->setValue(3001);
        QCOMPARE(slice->filterLow(), 0);
        QCOMPARE(slice->filterHigh(), 3001);
        slice->setLimitFiltersToSidebands(false);
        slice->setDspMode(DSPMode::LSB);
        slice->setFilter(-3000, -100);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        emit pane->editRequested();
        const auto lowerControls = pane->findChildren<QSpinBox*>();
        QCOMPARE(lowerControls.size(), 4);
        lowerControls[1]->setValue(2401);
        QCOMPARE(slice->filterLow(), -2501);
        QCOMPARE(slice->filterHigh(), -100);
        QCOMPARE(lowerControls[3]->value(), -1301);
        lowerControls[2]->setValue(200);
        lowerControls[1]->setValue(3000);
        QCOMPARE(slice->filterLow(), -2800);
        QCOMPARE(slice->filterHigh(), 200);
        slice->setDspMode(DSPMode::FM);
        slice->setFilter(-8000, 8000);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        emit pane->editRequested();
        const auto fm = pane->findChildren<QSpinBox*>();
        QCOMPARE(fm.size(), 4);
        for (int centre : {5000, -5000, 0}) {
            fm[3]->setValue(centre);
            QCOMPARE(slice->filterLow(), centre - 8000);
            QCOMPARE(slice->filterHigh(), centre + 8000);
            QCOMPARE(fm[0]->value(), centre - 8000);
            QCOMPARE(fm[1]->value(), 16000);
            QCOMPARE(fm[2]->value(), centre + 8000);
        }
        fm[0]->setValue(9000);
        QCOMPARE(slice->filterLow(), 8000 - SliceModel::kMinFilterWidthHz);
        QCOMPARE(slice->filterHigh(), 8000);
        slice->setFilter(-8000, 8000);
        fm[2]->setValue(-9000);
        QCOMPARE(slice->filterLow(), -8000);
        QCOMPARE(slice->filterHigh(), -8000 + SliceModel::kMinFilterWidthHz);
        slice->setDspMode(DSPMode::USB);
        slice->setFilter(100, 3100);
        // Centre 9500 for a 3000 Hz passband asks for 8000..11000.
        emit pane->filterCentreChanged(9500);
        QCOMPARE(slice->filterLow(), 7000);
        QCOMPARE(slice->filterHigh(), 10000);
    }

    void needleWithoutReadingIsOffline()
    {
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, {});
        const ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType));
        QWidget parent;
        std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
        auto* needle = qobject_cast<NeedleInstrument*>(widget.get());
        QVERIFY(needle);
        QCOMPARE(needle->primary(), int(MeterBinding::SignalPeak));
        QVERIFY(!needle->hasValue());
        QVERIFY(needle->isOffline());
    }

    void readingsWithoutProducerAreUnavailable()
    {
        // NoiseFloor (9) and RadeSnr (10) keep their descriptors but have no
        // NereusSDR producer.
        for (int id : {kNoiseFloorReading, kRadeSnrReading}) {
            const ReadingDescriptor* d = readingFor(id);
            QVERIFY(d);
            QVERIFY(d->hasScale);
            QVERIFY(!d->available);
        }
        QVERIFY(readingFor(MeterBinding::SignalPeak)->available);
        QVERIFY(readingFor(MeterBinding::TxSwr)->available);

        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, {});
        ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType));
        entry.config.insert(QString::fromLatin1(LongpathContent::kBindingKey), 9);
        QWidget parent;
        std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
        auto* needle = qobject_cast<NeedleInstrument*>(widget.get());
        QVERIFY(needle);
        QVERIFY(needle->isOffline());
    }

    void txAlcHasThetisScale()
    {
        // NereusSDR addition: Thetis's ALC bar calibration (MeterManager.cs
        // AddALCBar): -30 dB at 0, 0 dB at 0.665, +12 dB at 0.99, red from 0.
        const ReadingDescriptor* d = readingFor(MeterBinding::TxAlc);
        QVERIFY(d);
        QVERIFY(d->hasScale);
        QVERIFY(d->available);
        QCOMPARE(d->unit, QStringLiteral("dB"));
        QCOMPARE(d->min, -30.0);
        QCOMPARE(d->max, 12.0);
        QVERIFY(d->threshold.has_value());
        QCOMPARE(*d->threshold, 0.0);
        QVERIFY(qAbs(d->fraction(-30.0)) < 1e-9);
        QVERIFY(qAbs(d->fraction(0.0) - 0.665) < 1e-9);
        QVERIFY(qAbs(d->fraction(12.0) - 0.99) < 1e-9);
        QVERIFY(qAbs(d->fraction(-15.0) - 0.3325) < 1e-9);
        QCOMPARE(d->ticks.size(), 6);
        QCOMPARE(d->minorTicks.size(), 6);

        BarInstrument bar;
        QVERIFY(bar.setPrimary(MeterBinding::TxAlc));
        bar.onReading(MeterBinding::TxAlc, -3.0);
        QVERIFY(bar.hasValue());
    }

    void everyThetisReadingHasItsThetisScale()
    {
        for (const ThetisScaleCase& c : thetisScaleCases()) {
            const ReadingDescriptor* d = readingFor(c.binding);
            QVERIFY2(d, c.label);
            QCOMPARE(d->label, QString::fromLatin1(c.label));
            QVERIFY2(d->hasScale, c.label);
            QVERIFY2(d->available, c.label);
            QCOMPARE(d->min, c.calibration.first().first);
            QCOMPARE(d->max, c.calibration.last().first);
            for (const auto& point : c.calibration) {
                QVERIFY2(qAbs(d->fraction(point.first) - point.second) < 1e-9,
                         qPrintable(QStringLiteral("%1 at %2: %3, expected %4")
                                        .arg(QString::fromLatin1(c.label)).arg(point.first)
                                        .arg(d->fraction(point.first)).arg(point.second)));
            }
            QCOMPARE(d->threshold.has_value(), c.threshold.has_value());
            if (c.threshold) { QCOMPARE(*d->threshold, *c.threshold); }
            QVERIFY2(!d->ticks.isEmpty(), c.label);
            QVERIFY2(readingsWithScale().contains(d), c.label);
        }
        // Between two calibration points the bar moves linearly, and it
        // stays at the end positions outside them.
        const ReadingDescriptor* agcGain = readingFor(MeterBinding::AgcGain);
        QVERIFY(qAbs(agcGain->fraction(25.0) - 0.857 / 2.0) < 1e-9);
        QVERIFY(qAbs(agcGain->fraction(112.5) - (0.857 + 0.99) / 2.0) < 1e-9);
        QVERIFY(qAbs(agcGain->fraction(-80.0)) < 1e-9);
        QVERIFY(qAbs(agcGain->fraction(200.0) - 0.99) < 1e-9);
        // generalScale's labels (MeterManager.cs:33442, 33689).
        QStringList agcLabels;
        for (const ReadingTick& tick : readingFor(MeterBinding::AgcPeak)->ticks) { agcLabels.append(tick.label); }
        QCOMPARE(agcLabels, (QStringList{QStringLiteral("-100"), QStringLiteral("-75"), QStringLiteral("-50"),
                                         QStringLiteral("-25"), QStringLiteral("0"), QStringLiteral("25"),
                                         QStringLiteral("50"), QStringLiteral("75"), QStringLiteral("100"),
                                         QStringLiteral("125")}));
        QCOMPARE(readingFor(MeterBinding::TxAlcGain)->ticks.last().label, QStringLiteral("25+"));
        // The TX stage readings share the TX: ALC scale's ticks.
        const ReadingDescriptor* alc = readingFor(MeterBinding::TxAlc);
        const ReadingDescriptor* mic = readingFor(MeterBinding::TxMicPeak);
        QCOMPARE(mic->ticks.size(), alc->ticks.size());
        for (int i = 0; i < alc->ticks.size(); ++i) {
            QCOMPARE(mic->ticks.at(i).value, alc->ticks.at(i).value);
            QCOMPARE(mic->ticks.at(i).label, alc->ticks.at(i).label);
        }
        QCOMPARE(mic->minorTicks, alc->minorTicks);
    }

    void readingsThetisDoesNotScaleStayUnscaled()
    {
        for (int binding : {int(MeterBinding::HwTemperature), int(MeterBinding::RotatorAz),
                            int(MeterBinding::RotatorEle)}) {
            const ReadingDescriptor* d = readingFor(binding);
            QVERIFY(d);
            QVERIFY(!d->hasScale);
            QVERIFY(!readingsWithScale().contains(d));
            NeedleInstrument needle;
            QVERIFY(!needle.setPrimary(binding));
            BarInstrument bar;
            QVERIFY(!bar.setPrimary(binding));
        }
    }

    void newReadingsDriveNeedleAndBar()
    {
        MeterPoller poller;
        ContainerContentRegistry registry;
        LongpathContent::Sources sources;
        sources.poller = &poller;
        LongpathContent::registerAll(registry, sources);
        QWidget parent;
        for (const ThetisScaleCase& c : thetisScaleCases()) {
            const double value = c.calibration.at(1).first;
            ContentEntry needleEntry = registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType));
            needleEntry.config.insert(QString::fromLatin1(LongpathContent::kBindingKey), c.binding);
            needleEntry.context = QJsonObject{{QStringLiteral("rxSource"), 1}};
            std::unique_ptr<QWidget> a(registry.createWidget(needleEntry, &parent));
            auto* needle = qobject_cast<NeedleInstrument*>(a.get());
            QVERIFY2(needle, c.label);
            QCOMPARE(needle->primary(), c.binding);
            QVERIFY2(needle->isOffline(), c.label);
            emit poller.readingUpdated(needleEntry.context, c.binding, value);
            QVERIFY2(needle->hasValue(), c.label);
            QVERIFY2(!needle->isOffline(), c.label);

            ContentEntry barEntry = registry.makeEntry(QString::fromLatin1(LongpathContent::kBarType));
            barEntry.config.insert(QString::fromLatin1(LongpathContent::kBindingKey), c.binding);
            barEntry.context = needleEntry.context;
            std::unique_ptr<QWidget> b(registry.createWidget(barEntry, &parent));
            auto* bar = qobject_cast<BarInstrument*>(b.get());
            QVERIFY2(bar, c.label);
            QVERIFY2(!bar->hasValue(), c.label);
            emit poller.readingUpdated(barEntry.context, c.binding, value);
            QVERIFY2(bar->hasValue(), c.label);
            QCOMPARE(bar->value(), value);
        }
    }

    void reversePowerBarFollowsThePowerScale()
    {
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false"));
        const auto restoreRules = qScopeGuard([] { QLoggingCategory::setFilterRules(QString()); });
        RadioModel model;
        MainPowerMeter* meter = model.mainPowerMeter();
        QVERIFY(meter);
        meter->setHardwareModel(HPSDRModel::ANAN8000D);
        LongpathContent::Sources sources;
        sources.radio = &model;
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, sources);
        QWidget parent;
        ContentEntry forwardEntry = registry.makeEntry(QString::fromLatin1(LongpathContent::kBarType));
        forwardEntry.config.insert(QString::fromLatin1(LongpathContent::kBindingKey), int(MeterBinding::TxPower));
        ContentEntry reverseEntry = registry.makeEntry(QString::fromLatin1(LongpathContent::kBarType));
        reverseEntry.config.insert(QString::fromLatin1(LongpathContent::kBindingKey),
                                   int(MeterBinding::TxReversePower));
        std::unique_ptr<QWidget> a(registry.createWidget(forwardEntry, &parent));
        std::unique_ptr<QWidget> b(registry.createWidget(reverseEntry, &parent));
        auto* forward = qobject_cast<BarInstrument*>(a.get());
        auto* reverse = qobject_cast<BarInstrument*>(b.get());
        QVERIFY(forward && reverse);
        QCOMPARE(reverse->primary(), int(MeterBinding::TxReversePower));
        QCOMPARE(reverse->reading()->max, double(meter->scaleTopW()));
        QCOMPARE(reverse->reading()->max, forward->reading()->max);
        QCOMPARE(*reverse->reading()->threshold, double(meter->visualLimitW()));
        QCOMPARE(reverse->reading()->bindingId, int(MeterBinding::TxReversePower));
        QCOMPARE(reverse->reading()->label, QStringLiteral("TX: Reverse Power"));
        QCOMPARE(reverse->reading()->thetisName(), readingFor(MeterBinding::TxReversePower)->thetisName());

        const double before = reverse->reading()->max;
        meter->setHardwareModel(HPSDRModel::HERMESLITE);
        QVERIFY(meter->scaleTopW() != before);
        QCOMPARE(reverse->reading()->max, double(meter->scaleTopW()));
        QCOMPARE(reverse->reading()->max, forward->reading()->max);
        QCOMPARE(*reverse->reading()->threshold, double(meter->visualLimitW()));
        QCOMPARE(reverse->reading()->bindingId, int(MeterBinding::TxReversePower));
    }

    void editorListsEveryScaledReading()
    {
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, {});
        ContentPropertyEditor editor(registry);
        for (const char* type : {LongpathContent::kNeedleType, LongpathContent::kBarType}) {
            editor.setEntry(registry.makeEntry(QString::fromLatin1(type)));
            auto* binding = editor.findChild<QComboBox*>(QStringLiteral("property_binding"));
            QVERIFY(binding);
            auto* model = qobject_cast<QStandardItemModel*>(binding->model());
            QVERIFY(model);
            for (const ThetisScaleCase& c : thetisScaleCases()) {
                const int row = binding->findData(c.binding);
                QVERIFY2(row >= 0, c.label);
                QCOMPARE(binding->itemText(row), QString::fromLatin1(c.label));
                QVERIFY2(model->item(row)->isEnabled(), c.label);
            }
            for (int binding_id : {int(MeterBinding::HwTemperature), int(MeterBinding::RotatorAz),
                                   int(MeterBinding::RotatorEle)}) {
                QCOMPARE(binding->findData(binding_id), -1);
            }
        }
    }

    void alreadyScaledReadingsAreUnchanged()
    {
        // A saved needle or bar on a reading that already had a scale draws
        // as before: the descriptors keep their range, red zone and shape.
        const ReadingDescriptor* sig = readingFor(MeterBinding::SignalPeak);
        QCOMPARE(sig->min, kS0Dbm);
        QCOMPARE(sig->max, kSMaxDbm);
        QVERIFY(!sig->threshold.has_value());
        QCOMPARE(sig->fraction(kS9Dbm), kS9Fraction);
        const ReadingDescriptor* fwd = readingFor(MeterBinding::TxPower);
        QCOMPARE(fwd->min, 0.0);
        QCOMPARE(fwd->max, 120.0);
        QCOMPARE(*fwd->threshold, 100.0);
        QVERIFY(fwd->fractionOf == nullptr);
        QCOMPARE(fwd->ticks.size(), 5);
        const ReadingDescriptor* swr = readingFor(MeterBinding::TxSwr);
        QCOMPARE(swr->min, 1.0);
        QCOMPARE(swr->max, 3.0);
        QCOMPARE(*swr->threshold, 2.5);
        QVERIFY(swr->fractionOf == nullptr);
        const ReadingDescriptor* noise = readingFor(kNoiseFloorReading);
        QCOMPARE(noise->min, -140.0);
        QCOMPARE(noise->max, -40.0);
        QVERIFY(!noise->available);
        const ReadingDescriptor* rade = readingFor(kRadeSnrReading);
        QCOMPARE(rade->min, -21.0);
        QCOMPARE(rade->max, 30.0);
        QVERIFY(!rade->available);

        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, {});
        QWidget parent;
        ContentEntry saved = registry.makeEntry(QString::fromLatin1(LongpathContent::kBarType));
        saved.config.insert(QString::fromLatin1(LongpathContent::kBindingKey), int(MeterBinding::TxSwr));
        std::unique_ptr<QWidget> widget(registry.createWidget(saved, &parent));
        auto* bar = qobject_cast<BarInstrument*>(widget.get());
        QVERIFY(bar);
        QCOMPARE(bar->reading(), swr);
    }

    void registryRoundTripCreatesTwoNeedles()
    {
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, {});
        QStringList names;
        for (const auto& d : registry.descriptors()) {
            if (d.typeId.startsWith(QLatin1String("longpath."))) {
                QVERIFY(!d.singleton);
                QVERIFY(d.available);
                names.append(d.title);
            }
        }
        QCOMPARE(names, (QStringList{QStringLiteral("Frequency"), QStringLiteral("Custom frequency"),
                                     QStringLiteral("Needle meter"), QStringLiteral("Bar meter"),
                                     QStringLiteral("Filter passband")}));

        ContentEntry rx = registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType));
        ContentEntry tx = registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType));
        QCOMPARE(rx.name, QStringLiteral("Needle meter"));
        QVERIFY(rx.id != tx.id);
        QVERIFY(registry.validateEntry(rx).isEmpty());
        tx.config.insert(QString::fromLatin1(LongpathContent::kDirectionKey), QStringLiteral("tx"));

        QWidget parent;
        std::unique_ptr<QWidget> a(registry.createWidget(rx, &parent));
        std::unique_ptr<QWidget> b(registry.createWidget(tx, &parent));
        auto* first = qobject_cast<NeedleInstrument*>(a.get());
        auto* second = qobject_cast<NeedleInstrument*>(b.get());
        QVERIFY(first && second && first != second);
        QCOMPARE(first->primary(), int(MeterBinding::SignalPeak));
        QCOMPARE(second->primary(), int(MeterBinding::TxPower));
        QCOMPARE(a->property("containerEntryId").toString(), rx.id);
        QCOMPARE(b->property("containerEntryId").toString(), tx.id);

        // Through a container host: one widget per entry, never shared.
        QTemporaryDir directory;
        AppSettings settings{directory.filePath("longpath.xml")};
        ContainerWorkspaceStore store{settings};
        QWidget dock;
        dock.resize(900, 900);
        QSplitter splitter;
        ContainerManager manager{&dock, &splitter};
        manager.setWorkspaceAdapter(&store, &registry);
        ContainerDocument c;
        c.id = QStringLiteral("station");
        c.name = QStringLiteral("Station");
        c.layout = ContentLayout::VerticalStack;
        c.dockMode = DockMode::OverlayDocked;
        c.geometry = QRect(10, 10, 380, 700);
        rx.id = QStringLiteral("station-rx");
        tx.id = QStringLiteral("station-tx");
        c.contents = {rx, tx};
        WorkspaceDocument document;
        document.containers.append(c);
        document.mainContainerId = c.id;
        const auto committed = manager.commitWorkspace(document, 0);
        QVERIFY2(committed.status == CommitStatus::Saved, qPrintable(committed.error));
        dock.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dock));
        settle();
        auto* host = manager.contentHost(c.id);
        QVERIFY(host);
        const auto needles = host->findChildren<NeedleInstrument*>();
        QCOMPARE(needles.size(), 2);
        QSet<int> primaries;
        for (auto* n : needles) { primaries.insert(n->primary()); }
        QCOMPARE(primaries, (QSet<int>{MeterBinding::SignalPeak, MeterBinding::TxPower}));
    }

    void frequencyRowUsesSliceLetters()
    {
        // Upstream defaults: A for this instrument, B for the other.
        FrequencyInstrument plain;
        QCOMPARE(plain.ownLetter(), QLatin1Char('A'));
        QCOMPARE(plain.otherLetter(), QLatin1Char('B'));

        // No radio here: a slice's frequency change warns that the TX
        // frequency is not pushed. Expected, so kept out of the output.
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false"));
        const auto restoreRules = qScopeGuard([] { QLoggingCategory::setFilterRules(QString()); });
        RadioModel model;
        model.addSlice();
        model.addSlice();
        QCOMPARE(model.slices().size(), 2);
        SliceModel* sliceA = model.slices().at(0);
        SliceModel* sliceB = model.slices().at(1);
        QCOMPARE(sliceA->sliceLetter(), QLatin1Char('A'));
        QCOMPARE(sliceB->sliceLetter(), QLatin1Char('B'));
        sliceA->setFrequency(7185000.0);
        sliceB->setFrequency(14225000.0);
        // The second line shows the transmit slice (the default).
        sliceA->setTxSlice(true);
        sliceB->setTxSlice(false);

        SliceModel* target = sliceB;
        LongpathContent::Sources sources;
        sources.radio = &model;
        sources.sliceForContext = [&target](const QJsonObject&) { return target; };
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, sources);
        const ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kFrequencyType));

        QWidget parent;
        std::unique_ptr<QWidget> onB(registry.createWidget(entry, &parent));
        auto* freqB = qobject_cast<FrequencyInstrument*>(onB.get());
        QVERIFY(freqB);
        QCOMPARE(freqB->ownLetter(), QLatin1Char('B'));
        QCOMPARE(freqB->otherLetter(), QLatin1Char('A'));
        const QString rowB = vfoRowText(*freqB);
        QVERIFY2(rowB.contains(QStringLiteral(">B 14.225.000<")), qPrintable(rowB));
        QVERIFY2(rowB.contains(QStringLiteral(">A 7.185.000<")), qPrintable(rowB));
        QVERIFY(rowB.indexOf(QStringLiteral(">B ")) < rowB.indexOf(QStringLiteral(">A ")));

        // On A, B transmitting: A's own letter first, then B.
        sliceA->setTxSlice(false);
        sliceB->setTxSlice(true);
        target = sliceA;
        std::unique_ptr<QWidget> onA(registry.createWidget(entry, &parent));
        auto* freqA = qobject_cast<FrequencyInstrument*>(onA.get());
        QVERIFY(freqA);
        const QString rowA = vfoRowText(*freqA);
        QVERIFY2(rowA.contains(QStringLiteral(">A 7.185.000<")), qPrintable(rowA));
        QVERIFY2(rowA.contains(QStringLiteral(">B 14.225.000<")), qPrintable(rowA));
        QVERIFY(rowA.indexOf(QStringLiteral(">A ")) < rowA.indexOf(QStringLiteral(">B ")));
    }

    void frequencyFollowsASliceAddedLater()
    {
        // Built on slice A before slice B exists: adding B wires the other
        // row, and switching the active slice moves the active marker,
        // although the instrument's own slice never changes.
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false"));
        const auto restoreRules = qScopeGuard([] { QLoggingCategory::setFilterRules(QString()); });
        RadioModel model;
        model.addSlice();
        QCOMPARE(model.slices().size(), 1);
        SliceModel* sliceA = model.slices().at(0);
        sliceA->setFrequency(7185000.0);
        sliceA->setTxSlice(false);

        LongpathContent::Sources sources;
        sources.radio = &model;
        sources.sliceForContext = [sliceA](const QJsonObject&) { return sliceA; };
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, sources);
        const ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kFrequencyType));
        QWidget parent;
        std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
        auto* freq = qobject_cast<FrequencyInstrument*>(widget.get());
        QVERIFY(freq);
        QCOMPARE(freq->otherFrequency(), 0.0);
        QVERIFY(freq->activeIsThis());

        model.addSlice();
        QCOMPARE(model.slices().size(), 2);
        SliceModel* sliceB = model.slices().at(1);
        QCOMPARE(sliceB->sliceLetter(), QLatin1Char('B'));
        // B transmits, so the second line shows it.
        // The transmit arbiter binds A again when B is added.
        sliceA->setTxSlice(false);
        sliceB->setTxSlice(true);
        sliceB->setFrequency(14225000.0);
        QCOMPARE(freq->otherFrequency(), 14225000.0);
        QCOMPARE(freq->ownLetter(), QLatin1Char('A'));
        QCOMPARE(freq->otherLetter(), QLatin1Char('B'));
        QCOMPARE(freq->frequency(), 7185000.0);

        model.setActiveSlice(1);
        QVERIFY(sliceB->isActiveSlice());
        QVERIFY(!freq->activeIsThis());
        model.setActiveSlice(0);
        QVERIFY(sliceA->isActiveSlice());
        QVERIFY(freq->activeIsThis());

        // The own slice's binding survives the refreshes.
        sliceA->setFrequency(7190000.0);
        QCOMPARE(freq->frequency(), 7190000.0);
    }

    void secondLineFollowsTheTransmitSlice()
    {
        // Slices A and B, the item on B. The second line shows the
        // transmit slice while that is not B, and nothing otherwise.
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false"));
        const auto restoreRules = qScopeGuard([] { QLoggingCategory::setFilterRules(QString()); });
        RadioModel model;
        model.addSlice();
        model.addSlice();
        SliceModel* sliceA = model.slices().at(0);
        SliceModel* sliceB = model.slices().at(1);
        sliceA->setFrequency(7185000.0);
        sliceB->setFrequency(14225000.0);
        model.setActiveSlice(0);
        sliceA->setTxSlice(true);
        sliceB->setTxSlice(false);

        LongpathContent::Sources sources;
        sources.radio = &model;
        sources.sliceForContext = [sliceB](const QJsonObject&) { return sliceB; };
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, sources);
        for (const char* type : {LongpathContent::kFrequencyType, LongpathContent::kFrequencyCustomType}) {
            sliceA->setTxSlice(true);
            sliceB->setTxSlice(false);
            const ContentEntry entry = registry.makeEntry(QString::fromLatin1(type));
            QWidget parent;
            std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
            auto* freq = qobject_cast<FrequencyInstrument*>(widget.get());
            QVERIFY(freq);
            QVERIFY(freq->ownSliceLineVisible());
            QVERIFY(freq->otherSliceLineVisible());
            QCOMPARE(freq->otherLetter(), QLatin1Char('A'));
            QCOMPARE(freq->otherFrequency(), 7185000.0);
            const QString row = vfoRowText(*freq);
            QVERIFY2(row.contains(QStringLiteral(">A 7.185.000<")), qPrintable(row));
            // A is active and shown, so this line is the dim one.
            QVERIFY(!freq->activeIsThis());

            // B becomes the transmit slice: it is the item's own slice.
            sliceA->setTxSlice(false);
            sliceB->setTxSlice(true);
            QVERIFY(freq->ownSliceLineVisible());
            QVERIFY(!freq->otherSliceLineVisible());
            // The active marker compares with the slice shown: none.
            QVERIFY(freq->activeIsThis());

            // No transmit slice: hidden.
            sliceB->setTxSlice(false);
            QVERIFY(!freq->otherSliceLineVisible());

            // A transmits again: shown, and it follows A's frequency.
            sliceA->setTxSlice(true);
            QVERIFY(freq->otherSliceLineVisible());
            sliceA->setFrequency(7190000.0);
            QCOMPARE(freq->otherFrequency(), 7190000.0);
            sliceA->setFrequency(7185000.0);
        }
    }

    void secondLinePicksItsSlice()
    {
        // Slices A, B and C, the item on B, A transmitting.
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false"));
        const auto restoreRules = qScopeGuard([] { QLoggingCategory::setFilterRules(QString()); });
        RadioModel model;
        model.addSlice();
        model.addSlice();
        model.addSlice();
        QCOMPARE(model.slices().size(), 3);
        SliceModel* sliceA = model.slices().at(0);
        SliceModel* sliceB = model.slices().at(1);
        SliceModel* sliceC = model.slices().at(2);
        QCOMPARE(sliceC->sliceLetter(), QLatin1Char('C'));
        sliceA->setTxSlice(true);
        sliceB->setTxSlice(false);
        sliceC->setTxSlice(false);
        sliceC->setFrequency(21300000.0);

        LongpathContent::Sources sources;
        sources.radio = &model;
        sources.sliceForContext = [sliceB](const QJsonObject&) { return sliceB; };
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, sources);
        const QString key = QString::fromLatin1(LongpathContent::kSecondSliceKey);
        QCOMPARE(key, QStringLiteral("secondSlice"));
        QWidget parent;
        const auto build = [&](const char* type, const QJsonObject& extra) {
            ContentEntry entry = registry.makeEntry(QString::fromLatin1(type));
            for (auto it = extra.constBegin(); it != extra.constEnd(); ++it) { entry.config.insert(it.key(), it.value()); }
            return std::unique_ptr<QWidget>(registry.createWidget(entry, &parent));
        };

        for (const char* type : {LongpathContent::kFrequencyType, LongpathContent::kFrequencyCustomType}) {
            // "Slice C" with C open shows C, not the transmit slice.
            std::unique_ptr<QWidget> onC = build(type, {{key, QStringLiteral("C")}});
            auto* freqC = qobject_cast<FrequencyInstrument*>(onC.get());
            QVERIFY(freqC);
            QVERIFY(freqC->otherSliceLineVisible());
            QCOMPARE(freqC->otherLetter(), QLatin1Char('C'));
            QCOMPARE(freqC->otherFrequency(), 21300000.0);

            // The item's own letter hides the line.
            std::unique_ptr<QWidget> onOwn = build(type, {{key, QStringLiteral("B")}});
            auto* freqOwn = qobject_cast<FrequencyInstrument*>(onOwn.get());
            QVERIFY(freqOwn);
            QVERIFY(freqOwn->ownSliceLineVisible());
            QVERIFY(!freqOwn->otherSliceLineVisible());

            // "None" hides it.
            std::unique_ptr<QWidget> none = build(type, {{key, QStringLiteral("none")}});
            auto* freqNone = qobject_cast<FrequencyInstrument*>(none.get());
            QVERIFY(freqNone);
            QVERIFY(!freqNone->otherSliceLineVisible());

            // A slice that is not open hides it.
            std::unique_ptr<QWidget> onD = build(type, {{key, QStringLiteral("D")}});
            auto* freqD = qobject_cast<FrequencyInstrument*>(onD.get());
            QVERIFY(freqD);
            QVERIFY(!freqD->otherSliceLineVisible());
        }

        // Custom: "Show the second line" off hides it whatever the picker says.
        for (const QJsonValue pick : {QJsonValue(QStringLiteral("C")), QJsonValue(QJsonValue::Undefined)}) {
            QJsonObject extra{{QString::fromLatin1(LongpathContent::kShowOtherKey), false}};
            if (!pick.isUndefined()) { extra.insert(key, pick); }
            std::unique_ptr<QWidget> off = build(LongpathContent::kFrequencyCustomType, extra);
            auto* freqOff = qobject_cast<FrequencyInstrument*>(off.get());
            QVERIFY(freqOff);
            QVERIFY(freqOff->ownSliceLineVisible());
            QVERIFY(!freqOff->otherSliceLineVisible());
        }

        // C closes: hidden; C opens again: shown.
        std::unique_ptr<QWidget> follows = build(LongpathContent::kFrequencyType, {{key, QStringLiteral("C")}});
        auto* freq = qobject_cast<FrequencyInstrument*>(follows.get());
        QVERIFY(freq);
        QVERIFY(freq->otherSliceLineVisible());
        model.removeSlice(2);
        QCOMPARE(model.slices().size(), 2);
        QVERIFY(!freq->otherSliceLineVisible());
        model.addSlice();
        QCOMPARE(model.slices().size(), 3);
        QCOMPARE(model.slices().at(2)->sliceLetter(), QLatin1Char('C'));
        QVERIFY(freq->otherSliceLineVisible());
        QCOMPARE(freq->otherLetter(), QLatin1Char('C'));
    }

    void frequencyShowsAfterTheStationAdoptsTheSlice()
    {
        // Direct connect, desktop hosting. The instrument is built before
        // the radio connects, so its sliceAdded slot is connected first.
        // The slice is published while nobody owns it. The station adopts
        // it from a later sliceAdded slot (StationSliceOwnershipPolicy).
        // That adoption does not emit activeSliceChanged: the slice is
        // already the active one. windowRxSlice only returns a slice the
        // station may change, so the first look finds nothing and the
        // digits stay on the empty reading unless ownership is followed.
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false"));
        const auto restoreRules = qScopeGuard([] { QLoggingCategory::setFilterRules(QString()); });
        RadioModel model;
        const QByteArray station = SliceOwnership::stationDevice();
        auto stationSlice = [&model, station](const QJsonObject&) -> SliceModel* {
            SliceOwnership* ownership = model.sliceOwnership();
            if (!ownership) { return nullptr; }
            const auto controlled = [&](int id) {
                return id >= 0
                    && SliceAccessPolicy::mayChange(*ownership, station, id)
                    && !ownership->mark(id).isHeld();
            };
            const int rx = ownership->activeRxFor(station);
            if (controlled(rx)) { return model.sliceById(rx); }
            const int chosen = ownership->activeFor(station);
            if (controlled(chosen)) { return model.sliceById(chosen); }
            for (SliceModel* slice : model.slices()) {
                if (slice && controlled(slice->sliceIndex())) { return slice; }
            }
            return nullptr;
        };
        LongpathContent::Sources sources;
        sources.radio = &model;
        sources.sliceForContext = stationSlice;
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, sources);
        const ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kFrequencyCustomType));
        QWidget parent;
        std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
        auto* freq = qobject_cast<FrequencyInstrument*>(widget.get());
        QVERIFY(freq);
        QCOMPARE(freq->frequency(), 0.0);

        // Connected after the instrument, as the station policy is.
        connect(&model, &RadioModel::sliceAdded, &model, [&model, station](int) {
            model.sliceOwnership()->adoptUnowned(station);
        });
        model.addSlice();
        QCOMPARE(model.slices().size(), 1);
        SliceModel* slice = model.slices().at(0);
        QCOMPARE(model.sliceOwnership()->mark(slice->sliceIndex()).owner, station);
        QCOMPARE(freq->frequency(), 14225000.0);

        slice->setFrequency(7240000.0);
        QCOMPARE(freq->frequency(), 7240000.0);
    }

    void frequencyShowsWhenRemoteSliceAccessArrives()
    {
        // A remote window: the snapshot's slice arrives first, and the
        // window finds its slice only once the Core's slice access entry
        // for it is in (SliceAccessMirror::changed). No RadioModel or
        // SliceOwnership signal fires then, so the instrument follows the
        // access change through Sources::watchSliceAccess.
        RadioModel model;
        model.addSlice();
        QCOMPARE(model.slices().size(), 1);
        SliceModel* slice = model.slices().at(0);
        bool accessIn = false;
        QObject access;  // objectNameChanged stands in for SliceAccessMirror::changed
        LongpathContent::Sources sources;
        sources.radio = &model;
        sources.sliceForContext = [&accessIn, slice](const QJsonObject&) -> SliceModel* {
            return accessIn ? slice : nullptr;
        };
        sources.watchSliceAccess = [&access](QObject* context, std::function<void()> changed) {
            QObject::connect(&access, &QObject::objectNameChanged, context,
                             [changed = std::move(changed)](const QString&) { changed(); });
        };
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, sources);
        const ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kFrequencyCustomType));
        QWidget parent;
        std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
        auto* freq = qobject_cast<FrequencyInstrument*>(widget.get());
        QVERIFY(freq);
        QCOMPARE(freq->frequency(), 0.0);

        accessIn = true;
        access.setObjectName(QStringLiteral("entry for slice 0"));
        QCOMPARE(freq->frequency(), 14225000.0);
        slice->setFrequency(7240000.0);
        QCOMPARE(freq->frequency(), 7240000.0);
    }

    void barDefaultsAndReadings()
    {
        ContainerContentRegistry registry;
        MeterPoller poller;
        LongpathContent::Sources sources;
        sources.poller = &poller;
        LongpathContent::registerAll(registry, sources);
        ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kBarType));
        entry.context.insert(QStringLiteral("sliceId"), 0);
        QWidget parent;
        std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
        auto* bar = qobject_cast<BarInstrument*>(widget.get());
        QVERIFY(bar);
        QVERIFY(bar->isCompact());
        QCOMPARE(bar->primary(), int(MeterBinding::TxSwr));
        QVERIFY(!bar->hasValue());
        // Another context's reading is not this bar's.
        emit poller.readingUpdated(QJsonObject{{"sliceId", 1}}, MeterBinding::TxSwr, 1.25);
        QVERIFY(!bar->hasValue());
        emit poller.readingUpdated(entry.context, MeterBinding::TxSwr, 1.25);
        QVERIFY(bar->hasValue());
        emit poller.readingUpdated(entry.context, MeterBinding::TxSwr, kNoMeterReadingDbm);
        QVERIFY(!bar->hasValue());
    }

    void noMeterReadingClearsTheSecondary()
    {
        // A no-meter reading on the secondary binding drops the secondary
        // value, as one on the primary drops the primary.
        MeterPoller poller;
        ContainerContentRegistry registry;
        LongpathContent::Sources sources;
        sources.poller = &poller;
        LongpathContent::registerAll(registry, sources);
        for (const char* type : {LongpathContent::kNeedleType, LongpathContent::kBarType}) {
            ContentEntry entry = registry.makeEntry(QString::fromLatin1(type));
            const int primary = std::strcmp(type, LongpathContent::kBarType) == 0
                                    ? int(MeterBinding::TxSwr) : int(MeterBinding::SignalPeak);
            const int secondary = std::strcmp(type, LongpathContent::kBarType) == 0
                                      ? int(MeterBinding::TxPower) : int(MeterBinding::SignalAvg);
            entry.config.insert(QString::fromLatin1(LongpathContent::kSecondaryKey), secondary);
            entry.context = QJsonObject{{QStringLiteral("rxSource"), 1}};
            QWidget parent;
            std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
            auto* needle = qobject_cast<NeedleInstrument*>(widget.get());
            auto* bar = qobject_cast<BarInstrument*>(widget.get());
            QVERIFY(needle || bar);
            const auto hasSecond = [&] { return needle ? needle->hasSecondValue() : bar->hasSecondValue(); };
            const auto hasPrimary = [&] { return needle ? needle->hasValue() : bar->hasValue(); };
            emit poller.readingUpdated(entry.context, primary, primary == MeterBinding::TxSwr ? 1.5 : -80.0);
            emit poller.readingUpdated(entry.context, secondary, secondary == MeterBinding::TxPower ? 50.0 : -85.0);
            QVERIFY(hasPrimary());
            QVERIFY(hasSecond());
            emit poller.readingUpdated(entry.context, secondary, kNoMeterReadingDbm);
            QVERIFY(!hasSecond());
            QVERIFY(hasPrimary());
        }
    }

    void needleReadsItsSliceWithoutAMeterWidget()
    {
        // Slice B has no MeterWidget target: only the needle asks for it.
        MeterPoller poller;
        QList<QJsonObject> polled;
        poller.setRxReadingSource([&](const QJsonObject& context, int) {
            polled.append(context);
            return context.value(QStringLiteral("rxSource")).toInt() == 2 ? -73.0 : -93.0;
        });
        ContainerContentRegistry registry;
        LongpathContent::Sources sources;
        sources.poller = &poller;
        LongpathContent::registerAll(registry, sources);
        ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType));
        const QJsonObject sliceB{{QStringLiteral("rxSource"), 2}};
        entry.context = sliceB;
        QWidget parent;
        std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
        auto* needle = qobject_cast<NeedleInstrument*>(widget.get());
        QVERIFY(needle);
        QCOMPARE(poller.targetCountForTest(), 0);
        QCOMPARE(poller.readingConsumerCountForTest(), 1);

        // The poller's own frame produces slice B's reading for the needle.
        QList<double> delivered;
        connect(&poller, &MeterPoller::readingUpdated, this, [&](const QJsonObject& context, int binding, double value) {
            if (context == sliceB && binding == MeterBinding::SignalPeak) { delivered.append(value); }
        });
        polled.clear();
        QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
        QVERIFY(polled.contains(sliceB));
        QCOMPARE(delivered, (QList<double>{-73.0}));
        QVERIFY(needle->hasValue());
        QVERIFY(!needle->isOffline());

        // Destroying the needle drops its context from the poll set.
        widget.reset();
        QCOMPARE(poller.readingConsumerCountForTest(), 0);
        polled.clear();
        delivered.clear();
        QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
        QVERIFY(!polled.contains(sliceB));
        QVERIFY(delivered.isEmpty());
    }

    void reRegisteringMovesTheContext()
    {
        MeterPoller poller;
        QList<QJsonObject> polled;
        poller.setRxReadingSource([&](const QJsonObject& context, int) { polled.append(context); return -80.0; });
        const QJsonObject a{{QStringLiteral("rxSource"), 1}};
        const QJsonObject b{{QStringLiteral("rxSource"), 2}};
        QObject owner;
        poller.addReadingConsumer(&owner, a, {MeterBinding::SignalPeak});
        poller.addReadingConsumer(&owner, b, {MeterBinding::SignalPeak});
        QCOMPARE(poller.readingConsumerCountForTest(), 1);
        polled.clear();
        QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
        QCOMPARE(polled, (QList<QJsonObject>{b}));
        poller.removeReadingConsumer(&owner);
        polled.clear();
        QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
        QVERIFY(polled.isEmpty());
    }

    void sourceChangeMovesTheRegistration()
    {
        MeterPoller poller;
        QList<QJsonObject> polled;
        poller.setRxReadingSource([&](const QJsonObject& context, int) { polled.append(context); return -80.0; });
        ContainerContentRegistry registry;
        LongpathContent::Sources sources;
        sources.poller = &poller;
        LongpathContent::registerAll(registry, sources);

        QTemporaryDir directory;
        AppSettings settings{directory.filePath("longpath-source.xml")};
        ContainerWorkspaceStore store{settings};
        QWidget dock;
        dock.resize(900, 900);
        QSplitter splitter;
        ContainerManager manager{&dock, &splitter};
        manager.setWorkspaceAdapter(&store, &registry);
        ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType));
        entry.id = QStringLiteral("station-needle");
        entry.context = QJsonObject{{QStringLiteral("rxSource"), 1}};
        ContainerDocument c;
        c.id = QStringLiteral("station");
        c.name = QStringLiteral("Station");
        c.layout = ContentLayout::VerticalStack;
        c.dockMode = DockMode::OverlayDocked;
        c.geometry = QRect(10, 10, 380, 700);
        c.contents = {entry};
        WorkspaceDocument document;
        document.containers.append(c);
        document.mainContainerId = c.id;
        auto committed = manager.commitWorkspace(document, 0);
        QVERIFY2(committed.status == CommitStatus::Saved, qPrintable(committed.error));
        dock.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dock));
        settle();
        auto* host = manager.contentHost(c.id);
        QVERIFY(host);
        auto needles = host->findChildren<NeedleInstrument*>();
        QCOMPARE(needles.size(), 1);
        const QJsonObject before = needles.first()->property("containerSourceContext").toJsonObject();
        QCOMPARE(poller.readingConsumerCountForTest(), 1);

        document.containers[0].contents[0].context = QJsonObject{{QStringLiteral("rxSource"), 2}};
        committed = manager.commitWorkspace(document, committed.revision);
        QVERIFY2(committed.status == CommitStatus::Saved, qPrintable(committed.error));
        settle();
        host = manager.contentHost(c.id);
        QVERIFY(host);
        needles = host->findChildren<NeedleInstrument*>();
        QCOMPARE(needles.size(), 1);
        const QJsonObject after = needles.first()->property("containerSourceContext").toJsonObject();
        QVERIFY(after != before);
        QCOMPARE(poller.readingConsumerCountForTest(), 1);
        polled.clear();
        QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
        QVERIFY(polled.contains(after));
        QVERIFY(!polled.contains(before));
    }

    void sliceSwitchDropsTheOldPeak()
    {
        // A follow-selected context: the slice behind it is the selected one.
        MeterPoller poller;
        QByteArray selected("slice-a");
        poller.setRxSourceIdentitySource([&](const QJsonObject&) { return selected; });
        poller.setRxReadingSource([&](const QJsonObject&, int) {
            return selected == "slice-a" ? -60.0 : -90.0;
        });
        const QJsonObject followsSelected{{QStringLiteral("rxSource"), 0}};
        // Connected before the needle exists, so it runs before the needle
        // takes each reading.
        bool checkedFirstB = false;
        NeedleInstrument* needle = nullptr;
        connect(&poller, &MeterPoller::readingUpdated, this, [&](const QJsonObject& context, int binding, double value) {
            if (!needle || checkedFirstB || context != followsSelected || binding != MeterBinding::SignalPeak || value != -90.0) { return; }
            checkedFirstB = true;
            QVERIFY(!needle->hasValue());
            QVERIFY(needle->peakHold().value() != -60.0);
        });
        ContainerContentRegistry registry;
        LongpathContent::Sources sources;
        sources.poller = &poller;
        LongpathContent::registerAll(registry, sources);
        ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType));
        entry.context = followsSelected;
        QWidget parent;
        std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
        needle = qobject_cast<NeedleInstrument*>(widget.get());
        QVERIFY(needle);
        QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
        QCOMPARE(needle->peakHold().value(), -60.0);

        selected = "slice-b";
        QSignalSpy reset(&poller, &MeterPoller::rxSourceChanged);
        QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
        QCOMPARE(reset.count(), 1);
        QVERIFY(checkedFirstB);
        QVERIFY(needle->hasValue());
        QCOMPARE(needle->peakHold().value(), -90.0);
        // The same slice again: no further reset.
        QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
        QCOMPARE(reset.count(), 1);
    }

    void unavailableReadingShowsNoValue()
    {
        // No transmit source: the poller names the reason, as a MeterWidget
        // shows the ALC binding disabled, and the bar shows no value.
        MeterPoller poller;
        ContainerContentRegistry registry;
        LongpathContent::Sources sources;
        sources.poller = &poller;
        LongpathContent::registerAll(registry, sources);
        ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kBarType));
        entry.config.insert(QString::fromLatin1(LongpathContent::kBindingKey), MeterBinding::TxAlc);
        entry.context = QJsonObject{{QStringLiteral("rxSource"), 2}};
        QWidget parent;
        std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
        auto* bar = qobject_cast<BarInstrument*>(widget.get());
        QVERIFY(bar);
        emit poller.readingUpdated(entry.context, MeterBinding::TxAlc, -3.0);
        QVERIFY(bar->hasValue());
        poller.setTxChannel(nullptr);
        QVERIFY(!poller.bindingUnavailableReason(MeterBinding::TxAlc).isEmpty());
        QVERIFY(!bar->hasValue());
        emit poller.readingUpdated(entry.context, MeterBinding::TxAlc, -3.0);
        QVERIFY(!bar->hasValue());
    }

    void previewNeedleIsInertAndSeeded()
    {
        // Container Settings preview: the needle shows the cached reading
        // for the entry's effective context (slice B from the container
        // default) and registers nothing with the poller.
        MeterPoller poller;
        QJsonObject effective;
        poller.setRxReadingSource([&effective](const QJsonObject& context, int) {
            return context == effective ? -73.0 : -93.0;
        });
        ContainerContentRegistry registry;
        LongpathContent::Sources sources;
        sources.poller = &poller;
        LongpathContent::registerAll(registry, sources);

        ContainerDocument document;
        document.id = QStringLiteral("preview-container");
        document.layout = ContentLayout::VerticalStack;
        document.config.insert(QStringLiteral("rxSource"), 2);
        ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType));
        entry.id = QStringLiteral("preview-needle");
        entry.context = {};
        document.contents.append(entry);
        effective = ContainerContentHost::effectiveContext(document, entry);
        QVERIFY(effective != entry.context);

        ContainerPreviewWidget preview(registry, poller);
        preview.setDocument(document);
        const auto needles = preview.findChildren<NeedleInstrument*>();
        QCOMPARE(needles.size(), 1);
        NeedleInstrument* needle = needles.constFirst();
        QCOMPARE(poller.readingConsumerCountForTest(), 0);
        QVERIFY(needle->hasValue());
        QCOMPARE(needle->peakHold().value(), -73.0);
        QVERIFY(!needle->isOffline());

        // Inert: a live reading for its context does not move it.
        emit poller.readingUpdated(effective, MeterBinding::SignalPeak, -40.0);
        QCOMPARE(needle->peakHold().value(), -73.0);

        // The frequency and filter previews follow no slice and run no timer.
        for (const char* type : {LongpathContent::kFrequencyType, LongpathContent::kFrequencyCustomType,
                                 LongpathContent::kFilterType}) {
            const ContentEntry other = registry.makeEntry(QString::fromLatin1(type));
            QWidget parent;
            std::unique_ptr<QWidget> view(registry.createPreview(other, &parent, document.config));
            QVERIFY(view);
            QVERIFY(view->findChildren<QTimer*>().isEmpty());
            for (QObject* child : view->findChildren<QObject*>(Qt::FindDirectChildrenOnly)) {
                QVERIFY2(std::strcmp(child->metaObject()->className(), "QObject") != 0,
                         "a preview holds no slice follower");
            }
        }
    }

    void signalReadingsTakeTheVhfS9RuleOfTheirSlice()
    {
        // At or above 30 MHz Thetis raises Signal Strength and Avg Signal
        // Strength 20 dB before positioning them (getPerc), so -93 dBm
        // shows S9. Max Bin and the TX readings are not raised.
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false"));
        const auto restoreRules = qScopeGuard([] { QLoggingCategory::setFilterRules(QString()); });
        RadioModel model;
        model.addSlice();
        SliceModel* slice = model.slices().at(0);
        MeterPoller poller;
        ContainerContentRegistry registry;
        LongpathContent::Sources sources;
        sources.poller = &poller;
        sources.radio = &model;
        sources.sliceForContext = [slice](const QJsonObject&) { return slice; };
        LongpathContent::registerAll(registry, sources);
        const QJsonObject context{{QStringLiteral("sliceId"), 0}};
        const auto entryFor = [&](const char* type, int binding) {
            ContentEntry entry = registry.makeEntry(QString::fromLatin1(type));
            entry.config.insert(QString::fromLatin1(LongpathContent::kBindingKey), binding);
            entry.context = context;
            return entry;
        };
        const ReadingDescriptor* signal = readingFor(MeterBinding::SignalPeak);
        QVERIFY(signal);
        QCOMPARE(signal->textWithUnit(kS9Dbm), QStringLiteral("S9"));
        QWidget parent;

        struct Case {
            double hz;
            double shown;
        };
        // 50.1 MHz and exactly 30.000000 MHz are shifted; 14.2 MHz is not.
        for (const Case& c : {Case{50.1e6, -73.0}, Case{30.0e6, -73.0}, Case{14.2e6, -93.0}}) {
            slice->setFrequency(c.hz);
            const QByteArray where = QByteArray::number(c.hz, 'f', 0);
            std::unique_ptr<QWidget> n(registry.createWidget(entryFor(LongpathContent::kNeedleType, MeterBinding::SignalPeak), &parent));
            auto* needle = qobject_cast<NeedleInstrument*>(n.get());
            QVERIFY(needle);
            emit poller.readingUpdated(context, MeterBinding::SignalPeak, -93.0);
            QVERIFY2(needle->hasValue(), where.constData());
            QCOMPARE(needle->peakHold().value(), c.shown);
            QCOMPARE(footerValueText(*needle), signal->textWithUnit(c.shown));
            QCOMPARE(footerValueText(*needle) == QStringLiteral("S9"), c.shown == -73.0);

            const auto barValue = [&](int binding, double fed) -> double {
                std::unique_ptr<QWidget> b(registry.createWidget(entryFor(LongpathContent::kBarType, binding), &parent));
                auto* bar = qobject_cast<BarInstrument*>(b.get());
                if (!bar) { return std::numeric_limits<double>::quiet_NaN(); }
                emit poller.readingUpdated(context, binding, fed);
                return bar->hasValue() ? bar->value() : std::numeric_limits<double>::quiet_NaN();
            };
            QCOMPARE(barValue(MeterBinding::SignalPeak, -93.0), c.shown);
            QCOMPARE(barValue(MeterBinding::SignalAvg, -93.0), c.shown);
            QCOMPARE(barValue(MeterBinding::SignalMaxBin, -93.0), -93.0);
            QCOMPARE(barValue(MeterBinding::TxPower, 50.0), 50.0);
            QCOMPARE(barValue(MeterBinding::TxSwr, 1.5), 1.5);
        }
    }

    void vhfS9RuleFollowsTheSliceAcross30MHz()
    {
        // A band change takes effect on the next reading, without a
        // rebuild; a Follow selected RX entry takes the newly selected
        // slice's rule and drops the old slice's.
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false"));
        const auto restoreRules = qScopeGuard([] { QLoggingCategory::setFilterRules(QString()); });
        RadioModel model;
        model.addSlice();
        model.addSlice();
        SliceModel* sliceA = model.slices().at(0);
        SliceModel* sliceB = model.slices().at(1);
        sliceA->setFrequency(14.2e6);
        sliceB->setFrequency(144.2e6);
        model.setActiveSlice(0);
        QCOMPARE(model.activeSlice(), sliceA);

        MeterPoller poller;
        LongpathContent::Sources sources;
        sources.poller = &poller;
        sources.radio = &model;
        // Follow selected RX: the context names whichever slice is active.
        sources.sliceForContext = [&model](const QJsonObject&) { return model.activeSlice(); };
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, sources);
        ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kBarType));
        entry.config.insert(QString::fromLatin1(LongpathContent::kBindingKey), MeterBinding::SignalAvg);
        entry.context = QJsonObject{{QStringLiteral("rxSource"), 0}};
        QWidget parent;
        std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
        auto* bar = qobject_cast<BarInstrument*>(widget.get());
        QVERIFY(bar);
        const auto feed = [&] { emit poller.readingUpdated(entry.context, MeterBinding::SignalAvg, -93.0); };

        feed();
        QCOMPARE(bar->value(), -93.0);
        sliceA->setFrequency(50.1e6);
        QCOMPARE(bar->value(), -93.0);
        feed();
        QCOMPARE(bar->value(), -73.0);
        sliceA->setFrequency(29.999999e6);
        feed();
        QCOMPARE(bar->value(), -93.0);

        // Slice B (144.2 MHz) becomes the selected RX.
        model.setActiveSlice(1);
        QCOMPARE(model.activeSlice(), sliceB);
        feed();
        QCOMPARE(bar->value(), -73.0);
        // The old slice's band no longer counts; the new one's does.
        sliceA->setFrequency(7.1e6);
        feed();
        QCOMPARE(bar->value(), -73.0);
        sliceB->setFrequency(21.2e6);
        feed();
        QCOMPARE(bar->value(), -93.0);
    }

    void secondReadingTakesTheVhfS9RuleOfItsBinding()
    {
        // Each trough of a compact bar takes the rule for its own reading:
        // on 50.1 MHz the same -93 dBm is S9 on Signal Peak or Avg and S6
        // on Max Bin.
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false"));
        const auto restoreRules = qScopeGuard([] { QLoggingCategory::setFilterRules(QString()); });
        RadioModel model;
        model.addSlice();
        SliceModel* slice = model.slices().at(0);
        slice->setFrequency(50.1e6);
        MeterPoller poller;
        ContainerContentRegistry registry;
        LongpathContent::Sources sources;
        sources.poller = &poller;
        sources.radio = &model;
        sources.sliceForContext = [slice](const QJsonObject&) { return slice; };
        LongpathContent::registerAll(registry, sources);
        const QString s9 = readingFor(MeterBinding::SignalPeak)->textWithUnit(-73.0);
        const QString s6 = readingFor(MeterBinding::SignalMaxBin)->textWithUnit(-93.0);
        QVERIFY(s9 != s6);

        struct Case {
            int primary;
            int secondary;
            QStringList shown;
        };
        const QList<Case> cases{
            {MeterBinding::SignalMaxBin, MeterBinding::SignalAvg, {s6, s9}},
            {MeterBinding::SignalPeak, MeterBinding::SignalMaxBin, {s9, s6}},
        };
        QWidget parent;
        for (const Case& c : cases) {
            ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kBarType));
            entry.config.insert(QString::fromLatin1(LongpathContent::kBindingKey), c.primary);
            entry.config.insert(QString::fromLatin1(LongpathContent::kSecondaryKey), c.secondary);
            entry.context = QJsonObject{{QStringLiteral("sliceId"), 0}};
            std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
            auto* bar = qobject_cast<BarInstrument*>(widget.get());
            QVERIFY(bar);
            QVERIFY(bar->isCompact());
            emit poller.readingUpdated(entry.context, c.primary, -93.0);
            emit poller.readingUpdated(entry.context, c.secondary, -93.0);
            QVERIFY(bar->hasValue() && bar->hasSecondValue());
            QStringList drawn = textsDrawnBy(*bar, QSize(320, bar->sizeHint().height()));
            const int before = drawn.size();
            drawn.removeAll(readingFor(c.primary)->thetisName());
            drawn.removeAll(readingFor(c.secondary)->thetisName());
            QCOMPARE(before - drawn.size(), 2);
            QCOMPARE(drawn, c.shown);
        }
    }

    void previewTakesTheVhfS9RuleOnce()
    {
        // An inert preview reads its slice once, when it is built: the
        // cached -93 dBm shows S9 for a 50.1 MHz slice, and a later band
        // change does not move it.
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false"));
        const auto restoreRules = qScopeGuard([] { QLoggingCategory::setFilterRules(QString()); });
        RadioModel model;
        model.addSlice();
        SliceModel* slice = model.slices().at(0);
        slice->setFrequency(50.1e6);
        MeterPoller poller;
        poller.setRxReadingSource([](const QJsonObject&, int) { return -93.0; });
        ContainerContentRegistry registry;
        LongpathContent::Sources sources;
        sources.poller = &poller;
        sources.radio = &model;
        sources.sliceForContext = [slice](const QJsonObject&) { return slice; };
        LongpathContent::registerAll(registry, sources);
        ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType));
        entry.context = QJsonObject{{QStringLiteral("rxSource"), 1}};
        QWidget parent;

        std::unique_ptr<QWidget> view(registry.createPreview(entry, &parent));
        auto* needle = qobject_cast<NeedleInstrument*>(view.get());
        QVERIFY(needle);
        QCOMPARE(poller.readingConsumerCountForTest(), 0);
        QVERIFY(needle->hasValue());
        QCOMPARE(needle->peakHold().value(), -73.0);
        QCOMPARE(footerValueText(*needle), QStringLiteral("S9"));
        for (QObject* child : needle->findChildren<QObject*>(Qt::FindDirectChildrenOnly)) {
            QVERIFY2(std::strcmp(child->metaObject()->className(), "QObject") != 0,
                     "a preview holds no slice follower");
        }

        slice->setFrequency(14.2e6);
        emit poller.readingUpdated(entry.context, MeterBinding::SignalPeak, -93.0);
        QCOMPARE(needle->peakHold().value(), -73.0);
        QCOMPARE(footerValueText(*needle), QStringLiteral("S9"));

        // Built again on 14.2 MHz, the same reading sits 20 dB lower.
        std::unique_ptr<QWidget> rebuilt(registry.createPreview(entry, &parent));
        auto* hf = qobject_cast<NeedleInstrument*>(rebuilt.get());
        QVERIFY(hf);
        QCOMPARE(hf->peakHold().value(), -93.0);
        QCOMPARE(footerValueText(*hf), readingFor(MeterBinding::SignalPeak)->textWithUnit(-93.0));
    }

    void registrationReplayReachesOnlyTheNewWidget()
    {
        // Two TX power needles on one context. Building the second replays
        // the cache (no TX power reading: none) to it alone; the first
        // keeps its value.
        MeterPoller poller;
        ContainerContentRegistry registry;
        LongpathContent::Sources sources;
        sources.poller = &poller;
        LongpathContent::registerAll(registry, sources);
        ContentEntry entry = registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType));
        entry.config.insert(QString::fromLatin1(LongpathContent::kDirectionKey), QStringLiteral("tx"));
        entry.context = QJsonObject{{QStringLiteral("rxSource"), 1}};
        QWidget parent;
        std::unique_ptr<QWidget> first(registry.createWidget(entry, &parent));
        auto* held = qobject_cast<NeedleInstrument*>(first.get());
        QVERIFY(held);
        QCOMPARE(held->primary(), int(MeterBinding::TxPower));
        emit poller.readingUpdated(entry.context, MeterBinding::TxPower, 50.0);
        QVERIFY(held->hasValue());

        QSignalSpy shared(&poller, &MeterPoller::readingUpdated);
        std::unique_ptr<QWidget> second(registry.createWidget(entry, &parent));
        auto* fresh = qobject_cast<NeedleInstrument*>(second.get());
        QVERIFY(fresh);
        QCOMPARE(shared.count(), 0);
        QVERIFY(held->hasValue());
        QVERIFY(!fresh->hasValue());
        QCOMPARE(poller.readingConsumerCountForTest(), 2);

        // An RX needle's replay still seeds the new widget.
        poller.setRxReadingSource([](const QJsonObject&, int) { return -81.0; });
        shared.clear();
        ContentEntry rx = registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType));
        rx.context = entry.context;
        std::unique_ptr<QWidget> third(registry.createWidget(rx, &parent));
        auto* seeded = qobject_cast<NeedleInstrument*>(third.get());
        QVERIFY(seeded);
        QVERIFY(seeded->hasValue());
        QCOMPARE(seeded->peakHold().value(), -81.0);
        QCOMPARE(shared.count(), 0);
    }

    void editorShowsDeclaredProperties()
    {
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, {});
        ContentPropertyEditor editor(registry);
        QSignalSpy edited(&editor, &ContentPropertyEditor::entryEdited);

        // Needle: the reading bindings ReadingSource offers; the two with no
        // NereusSDR producer are listed but disabled.
        editor.setEntry(registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType)));
        auto* binding = editor.findChild<QComboBox*>(QStringLiteral("property_binding"));
        QVERIFY(binding);
        QCOMPARE(binding->currentData().toInt(), int(MeterBinding::SignalPeak));
        QVERIFY(binding->isEnabled());
        auto* model = qobject_cast<QStandardItemModel*>(binding->model());
        QVERIFY(model);
        for (int id : {kNoiseFloorReading, kRadeSnrReading}) {
            const int row = binding->findData(id);
            QVERIFY(row >= 0);
            QVERIFY(!model->item(row)->isEnabled());
        }
        QVERIFY(model->item(binding->findData(int(MeterBinding::TxSwr)))->isEnabled());
        auto* secondary = editor.findChild<QComboBox*>(QStringLiteral("property_secondaryBinding"));
        QVERIFY(secondary);
        QVERIFY(secondary->currentData().isNull());
        for (const QLabel* l : editor.findChildren<QLabel*>()) {
            QVERIFY(!l->text().startsWith(QStringLiteral("Unsupported configuration")));
        }
        binding->setCurrentIndex(binding->findData(int(MeterBinding::TxSwr)));
        QCOMPARE(edited.size(), 1);
        auto entry = edited.takeLast().at(0).value<ContentEntry>();
        QCOMPARE(entry.config.value(QString::fromLatin1(LongpathContent::kBindingKey)).toInt(),
                 int(MeterBinding::TxSwr));

        // Frequency form.
        editor.setEntry(registry.makeEntry(QString::fromLatin1(LongpathContent::kFrequencyType)));
        auto* form = editor.findChild<QComboBox*>(QStringLiteral("property_form"));
        QVERIFY(form);
        QCOMPARE(form->currentData().toString(), QStringLiteral("numberOnly"));
        QCOMPARE(form->count(), 3);
        edited.clear();
        form->setCurrentIndex(form->findData(QStringLiteral("bandStrip")));
        QCOMPARE(edited.size(), 1);
        entry = edited.takeLast().at(0).value<ContentEntry>();
        QCOMPARE(entry.config.value(QString::fromLatin1(LongpathContent::kFormKey)).toString(),
                 QStringLiteral("bandStrip"));

        // Bar compact, on by default.
        editor.setEntry(registry.makeEntry(QString::fromLatin1(LongpathContent::kBarType)));
        auto* compact = editor.findChild<QCheckBox*>(QStringLiteral("property_compact"));
        QVERIFY(compact);
        QVERIFY(compact->isChecked());
        edited.clear();
        compact->setChecked(false);
        QCOMPARE(edited.size(), 1);
        entry = edited.takeLast().at(0).value<ContentEntry>();
        QCOMPARE(entry.config.value(QString::fromLatin1(LongpathContent::kCompactKey)), QJsonValue(false));

        // Filter label; empty removes the key.
        editor.setEntry(registry.makeEntry(QString::fromLatin1(LongpathContent::kFilterType)));
        auto* label = editor.findChild<QLineEdit*>(QStringLiteral("property_label"));
        QVERIFY(label);
        QVERIFY(label->text().isEmpty());
        edited.clear();
        label->setText(QStringLiteral("Main"));
        emit label->editingFinished();
        QCOMPARE(edited.size(), 1);
        entry = edited.takeLast().at(0).value<ContentEntry>();
        QCOMPARE(entry.config.value(QString::fromLatin1(LongpathContent::kLabelKey)).toString(), QStringLiteral("Main"));
        label->clear();
        emit label->editingFinished();
        entry = edited.takeLast().at(0).value<ContentEntry>();
        QVERIFY(!entry.config.contains(QString::fromLatin1(LongpathContent::kLabelKey)));
        QVERIFY(editor.findChild<QGroupBox*>(QStringLiteral("declaredProperties")));

        // A needle declares its readings and the fade toggles: the
        // appearance group holds only the toggles.
        editor.setEntry(registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType)));
        auto* needleGroup = editor.findChild<QGroupBox*>(QStringLiteral("declaredProperties"));
        QVERIFY(needleGroup);
        QCOMPARE(needleGroup->findChildren<QCheckBox*>().size(), 2);
        QVERIFY(!needleGroup->findChild<QComboBox*>());
        const auto advancedGroup = [&editor]() -> QGroupBox* {
            for (QGroupBox* g : editor.findChildren<QGroupBox*>()) {
                if (g->title() == QStringLiteral("Advanced bindings")) { return g; }
            }
            return nullptr;
        };
        QVERIFY(advancedGroup() && advancedGroup()->isEnabled());

        // An unavailable declared type: Advanced bindings disabled, not hidden.
        ContentEntry unavailable = registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType));
        unavailable.extensions.insert(QStringLiteral("unavailableReason"), QStringLiteral("Not in this build."));
        editor.setEntry(unavailable);
        QGroupBox* advanced = advancedGroup();
        QVERIFY(advanced);
        QVERIFY(!advanced->isEnabled());
        QVERIFY(!advanced->isHidden());
        QCOMPARE(advanced->toolTip(), QStringLiteral("Not in this build."));
    }

    void customFrequencyEditorWritesDisplayConfig()
    {
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, {});
        ContentPropertyEditor editor(registry);
        QSignalSpy edited(&editor, &ContentPropertyEditor::entryEdited);

        editor.setEntry(registry.makeEntry(QString::fromLatin1(LongpathContent::kFrequencyCustomType)));
        auto* form = editor.findChild<QComboBox*>(QStringLiteral("property_form"));
        QVERIFY(form);
        QCOMPARE(form->count(), 3);
        auto* size = editor.findChild<QSpinBox*>(QStringLiteral("property_fontSize"));
        QVERIFY(size);
        QCOMPARE(size->value(), 26);
        QCOMPARE(size->minimum(), 12);
        QCOMPARE(size->maximum(), 160);
        auto* fit = editor.findChild<QCheckBox*>(QStringLiteral("property_fitWidth"));
        QVERIFY(fit);
        QVERIFY(!fit->isChecked());
        auto* color = editor.findChild<QPushButton*>(QStringLiteral("property_fontColor"));
        QVERIFY(color);
        QCOMPARE(color->text(), QStringLiteral("#d8a55f"));
        auto* center = editor.findChild<QCheckBox*>(QStringLiteral("property_center"));
        QVERIFY(center);
        QVERIFY(!center->isChecked());
        auto* own = editor.findChild<QCheckBox*>(QStringLiteral("property_showOwnSlice"));
        auto* other = editor.findChild<QCheckBox*>(QStringLiteral("property_showOtherSlice"));
        QVERIFY(own && other);
        QVERIFY(own->isChecked());
        QVERIFY(other->isChecked());

        edited.clear();
        size->setValue(48);
        QCOMPARE(edited.size(), 1);
        auto entry = edited.takeLast().at(0).value<ContentEntry>();
        QCOMPARE(entry.config.value(QString::fromLatin1(LongpathContent::kFontSizeKey)).toInt(), 48);
        fit->setChecked(true);
        entry = edited.takeLast().at(0).value<ContentEntry>();
        QCOMPARE(entry.config.value(QString::fromLatin1(LongpathContent::kFitWidthKey)), QJsonValue(true));
        center->setChecked(true);
        entry = edited.takeLast().at(0).value<ContentEntry>();
        QCOMPARE(entry.config.value(QString::fromLatin1(LongpathContent::kCenterKey)), QJsonValue(true));
        own->setChecked(false);
        entry = edited.takeLast().at(0).value<ContentEntry>();
        QCOMPARE(entry.config.value(QString::fromLatin1(LongpathContent::kShowOwnKey)), QJsonValue(false));

        // The original object keeps its single form control.
        editor.setEntry(registry.makeEntry(QString::fromLatin1(LongpathContent::kFrequencyType)));
        QVERIFY(editor.findChild<QComboBox*>(QStringLiteral("property_form")));
        QVERIFY(!editor.findChild<QSpinBox*>(QStringLiteral("property_fontSize")));
        QVERIFY(!editor.findChild<QCheckBox*>(QStringLiteral("property_center")));
    }

    // Fix wave I9 (D5): a frequency instrument saved before the second-line
    // pick (no "secondSlice" key) loads as "first" and keeps showing the
    // first other open slice, even while its own slice transmits; a new
    // one stores "tx" and shows the transmit slice.
    void savedFrequencyKeepsItsFirstOtherSlice()
    {
        RadioModel model;
        model.addSlice();
        model.addSlice();
        model.addSlice();
        SliceModel* sliceA = model.slices().at(0);
        SliceModel* sliceB = model.slices().at(1);
        SliceModel* sliceC = model.slices().at(2);
        sliceA->setFrequency(14074000.0);
        sliceB->setFrequency(7074000.0);
        sliceC->setFrequency(21300000.0);
        // The item's own slice B transmits; C is not the first other slice.
        sliceA->setTxSlice(false);
        sliceB->setTxSlice(true);
        sliceC->setTxSlice(false);
        LongpathContent::Sources sources;
        sources.radio = &model;
        sources.sliceForContext = [sliceB](const QJsonObject&) { return sliceB; };
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, sources);
        const QString key = QString::fromLatin1(LongpathContent::kSecondSliceKey);
        QWidget parent;
        for (const char* type : {LongpathContent::kFrequencyType, LongpathContent::kFrequencyCustomType}) {
            ContentEntry saved = registry.makeEntry(QString::fromLatin1(type));
            saved.config.remove(key);   // as written before the pick existed
            migrateEntryOnLoad(saved);
            QCOMPARE(saved.config.value(key).toString(), QStringLiteral("first"));
            ContentEntry again = saved;
            migrateEntryOnLoad(again);
            QCOMPARE(again, saved);
            std::unique_ptr<QWidget> legacy(registry.createWidget(saved, &parent));
            auto* old = qobject_cast<FrequencyInstrument*>(legacy.get());
            QVERIFY(old);
            QVERIFY(old->otherSliceLineVisible());
            QCOMPARE(old->otherLetter(), QLatin1Char('A'));
            QCOMPARE(old->otherFrequency(), 14074000.0);

            // A new instrument: "tx", unchanged by the load migration; its
            // own slice transmits, so the second line is hidden.
            ContentEntry fresh = registry.makeEntry(QString::fromLatin1(type));
            QCOMPARE(fresh.config.value(key).toString(), QStringLiteral("tx"));
            ContentEntry loaded = fresh;
            migrateEntryOnLoad(loaded);
            QCOMPARE(loaded, fresh);
            std::unique_ptr<QWidget> made(registry.createWidget(fresh, &parent));
            auto* neu = qobject_cast<FrequencyInstrument*>(made.get());
            QVERIFY(neu);
            QVERIFY(!neu->otherSliceLineVisible());
            // Transmit moves to C: the new one shows C, the old one still A.
            sliceB->setTxSlice(false);
            sliceC->setTxSlice(true);
            QTRY_VERIFY(neu->otherSliceLineVisible());
            QCOMPARE(neu->otherLetter(), QLatin1Char('C'));
            QCOMPARE(old->otherLetter(), QLatin1Char('A'));
            sliceC->setTxSlice(false);
            sliceB->setTxSlice(true);
        }
    }

    void frequencyEditorsNameSlices()
    {
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, {});
        ContentPropertyEditor editor(registry);
        QSignalSpy edited(&editor, &ContentPropertyEditor::entryEdited);
        for (const char* type : {LongpathContent::kFrequencyType, LongpathContent::kFrequencyCustomType}) {
            editor.setEntry(registry.makeEntry(QString::fromLatin1(type)));
            auto* second = editor.findChild<QComboBox*>(QStringLiteral("property_secondSlice"));
            QVERIFY(second);
            QStringList items;
            for (int i = 0; i < second->count(); ++i) { items.append(second->itemText(i)); }
            QCOMPARE(items, (QStringList{QStringLiteral("Transmit slice"),
                                         QStringLiteral("First other slice"), QStringLiteral("None"),
                                         QStringLiteral("Slice A"), QStringLiteral("Slice B"),
                                         QStringLiteral("Slice C"), QStringLiteral("Slice D")}));
            QCOMPARE(second->currentIndex(), 0);

            edited.clear();
            second->setCurrentIndex(second->findText(QStringLiteral("Slice C")));
            QCOMPARE(edited.size(), 1);
            auto entry = edited.takeLast().at(0).value<ContentEntry>();
            QCOMPARE(entry.config.value(QString::fromLatin1(LongpathContent::kSecondSliceKey)).toString(),
                     QStringLiteral("C"));
            second->setCurrentIndex(second->findText(QStringLiteral("None")));
            entry = edited.takeLast().at(0).value<ContentEntry>();
            QCOMPARE(entry.config.value(QString::fromLatin1(LongpathContent::kSecondSliceKey)).toString(),
                     QStringLiteral("none"));
            // Back to the transmit slice: stored as "tx", so a reload does
            // not take it for a record saved before the pick (fix wave I9).
            second->setCurrentIndex(0);
            entry = edited.takeLast().at(0).value<ContentEntry>();
            QCOMPARE(entry.config.value(QString::fromLatin1(LongpathContent::kSecondSliceKey)).toString(),
                     QStringLiteral("tx"));

            QStringList texts = items;
            for (const QLabel* l : editor.findChildren<QLabel*>()) { texts.append(l->text()); }
            for (const QAbstractButton* b : editor.findChildren<QAbstractButton*>()) { texts.append(b->text()); }
            for (const QComboBox* c : editor.findChildren<QComboBox*>()) {
                for (int i = 0; i < c->count(); ++i) { texts.append(c->itemText(i)); }
            }
            for (const QString& text : std::as_const(texts)) {
                for (const char* banned : {"A/B", "VFO A", "VFO B", "RX1", "RX2"}) {
                    QVERIFY2(!text.contains(QLatin1String(banned)), qPrintable(text));
                }
            }
            if (QLatin1String(type) == QLatin1String(LongpathContent::kFrequencyCustomType)) {
                QVERIFY2(texts.contains(QStringLiteral("Show this slice's line")), qPrintable(texts.join('|')));
                QVERIFY2(texts.contains(QStringLiteral("Show the second line")), qPrintable(texts.join('|')));
            }
        }
    }

    void customFrequencyHonorsFontColorCenterAndSliceLines()
    {
        // The item is on slice B and A transmits, so both lines have a
        // slice to show (the second line is the transmit slice).
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false"));
        const auto restoreRules = qScopeGuard([] { QLoggingCategory::setFilterRules(QString()); });
        RadioModel model;
        model.addSlice();
        model.addSlice();
        SliceModel* sliceA = model.slices().at(0);
        SliceModel* sliceB = model.slices().at(1);
        sliceA->setFrequency(7185000.0);
        sliceB->setFrequency(14200000.0);
        sliceA->setTxSlice(true);
        sliceB->setTxSlice(false);
        LongpathContent::Sources sources;
        sources.radio = &model;
        sources.sliceForContext = [sliceB](const QJsonObject&) { return sliceB; };
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, sources);
        QWidget parent;

        ContentEntry plain = registry.makeEntry(QString::fromLatin1(LongpathContent::kFrequencyCustomType));
        std::unique_ptr<QWidget> plainWidget(registry.createWidget(plain, &parent));
        auto* stock = qobject_cast<FrequencyInstrument*>(plainWidget.get());
        QVERIFY(stock);
        QVERIFY(stock->digitFontLocked());
        QCOMPARE(stock->digitFontPx(), 26);
        QVERIFY(!stock->contentCentered());
        QCOMPARE(stock->sizePolicy().verticalPolicy(), QSizePolicy::Maximum);
        QVERIFY(stock->ownSliceLineVisible());
        QVERIFY(stock->otherSliceLineVisible());
        // isVisible() is false while the parent is hidden, even when the
        // slice line was not turned off.
        parent.resize(800, 600);
        parent.show();
        QVERIFY(QTest::qWaitForWindowExposed(&parent));
        settle();
        QVERIFY(stock->vfoRowVisible());
        QVERIFY(!stock->digitColor().isValid());

        ContentEntry entry = plain;
        entry.config.insert(QString::fromLatin1(LongpathContent::kFontSizeKey), 36);
        entry.config.insert(QString::fromLatin1(LongpathContent::kFitWidthKey), false);
        entry.config.insert(QString::fromLatin1(LongpathContent::kFontColorKey), QStringLiteral("#44aaff"));
        entry.config.insert(QString::fromLatin1(LongpathContent::kCenterKey), true);
        entry.config.insert(QString::fromLatin1(LongpathContent::kShowOwnKey), false);
        std::unique_ptr<QWidget> widget(registry.createWidget(entry, &parent));
        auto* freq = qobject_cast<FrequencyInstrument*>(widget.get());
        QVERIFY(freq);
        freq->setFrequency(14200000.0);
        freq->setOtherFrequency(7185000.0);
        QCOMPARE(freq->digitFontPx(), 36);
        QVERIFY(freq->digitFontLocked());
        QCOMPARE(freq->digitColor(), QColor(QStringLiteral("#44aaff")));
        QVERIFY(freq->contentCentered());
        QCOMPARE(freq->sizePolicy().verticalPolicy(), QSizePolicy::Expanding);
        QVERIFY(!freq->ownSliceLineVisible());
        QVERIFY(freq->otherSliceLineVisible());
        freq->show();
        settle();
        QVERIFY(freq->vfoRowVisible());
        // The slice's frequency built the digit row before the font size
        // rebuilt it; drop the replaced labels (deleteLater) first.
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

        QLabel* digit = nullptr;
        QString row;
        for (QLabel* label : freq->findChildren<QLabel*>()) {
            if (!digit && label->text() == QLatin1String("1")) {
                digit = label;
            }
            if (label->text().contains(QLatin1String("<font"))) {
                row = label->text();
            }
        }
        QVERIFY(digit);
        QCOMPARE(digit->font().pixelSize(), 36);
        QVERIFY(digit->styleSheet().contains(QStringLiteral("#44aaff")));
        // This slice's line (B) is off; the second line shows A.
        QVERIFY2(row.contains(QStringLiteral(">A ")), qPrintable(row));
        QVERIFY2(!row.contains(QStringLiteral(">B ")), qPrintable(row));

        freq->setParent(nullptr);
        freq->resize(720, 260);
        freq->show();
        QVERIFY(QTest::qWaitForWindowExposed(freq));
        settle();
        const QPoint origin = digit->mapTo(freq, QPoint(0, 0));
        QVERIFY2(origin.x() > 60, qPrintable(QString::number(origin.x())));
        QVERIFY2(origin.y() > 30, qPrintable(QString::number(origin.y())));

        ContentEntry hidden = plain;
        hidden.config.insert(QString::fromLatin1(LongpathContent::kShowOwnKey), false);
        hidden.config.insert(QString::fromLatin1(LongpathContent::kShowOtherKey), false);
        std::unique_ptr<QWidget> hiddenWidget(registry.createWidget(hidden, &parent));
        auto* bothOff = qobject_cast<FrequencyInstrument*>(hiddenWidget.get());
        QVERIFY(bothOff);
        bothOff->show();
        settle();
        QVERIFY(!bothOff->vfoRowVisible());
        QVERIFY(bothOff->minimumSizeHint().height() < stock->minimumSizeHint().height());

        ContentEntry fitting = plain;
        fitting.config.insert(QString::fromLatin1(LongpathContent::kFontSizeKey), 48);
        fitting.config.insert(QString::fromLatin1(LongpathContent::kFitWidthKey), true);
        std::unique_ptr<QWidget> fitWidget(registry.createWidget(fitting, &parent));
        auto* fitted = qobject_cast<FrequencyInstrument*>(fitWidget.get());
        QVERIFY(fitted);
        QVERIFY(!fitted->digitFontLocked());
        fitted->setParent(nullptr);
        fitted->resize(180, 120);
        fitted->show();
        QVERIFY(QTest::qWaitForWindowExposed(fitted));
        settle();
        QVERIFY(fitted->digitFontPx() < 48);
        QVERIFY(fitted->digitFontPx() >= 12);
    }

    void compactAndLabelReachTheWidgets()
    {
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, {});
        QWidget parent;
        ContentEntry barEntry = registry.makeEntry(QString::fromLatin1(LongpathContent::kBarType));
        barEntry.config.insert(QString::fromLatin1(LongpathContent::kCompactKey), false);
        std::unique_ptr<QWidget> bar(registry.createWidget(barEntry, &parent));
        QVERIFY(qobject_cast<BarInstrument*>(bar.get()));
        QVERIFY(!qobject_cast<BarInstrument*>(bar.get())->isCompact());

        ContentEntry filterEntry = registry.makeEntry(QString::fromLatin1(LongpathContent::kFilterType));
        filterEntry.config.insert(QString::fromLatin1(LongpathContent::kLabelKey), QStringLiteral("Main"));
        std::unique_ptr<QWidget> pane(registry.createWidget(filterEntry, &parent));
        settle();
        QVERIFY(qobject_cast<BandwidthFilterPane*>(pane.get()));
        QCOMPARE(qobject_cast<BandwidthFilterPane*>(pane.get())->label(), QStringLiteral("Main"));
    }

    void sourceMenuCommitsTheContainerSource()
    {
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, {});
        QTemporaryDir directory;
        AppSettings settings{directory.filePath("source.xml")};
        ContainerWorkspaceStore store{settings};
        QWidget dock;
        dock.resize(900, 900);
        QSplitter splitter;
        ContainerManager manager{&dock, &splitter};
        manager.setWorkspaceAdapter(&store, &registry);
        // Slices A and B are open.
        manager.setSliceAvailability([](int sliceId) { return sliceId >= 0 && sliceId < 2; });
        ContainerDocument c;
        c.id = QStringLiteral("meters");
        c.name = QStringLiteral("Meters");
        c.layout = ContentLayout::VerticalStack;
        c.dockMode = DockMode::OverlayDocked;
        c.geometry = QRect(10, 10, 380, 300);
        c.config.insert(QStringLiteral("rxSource"), 1);
        ContentEntry needle = registry.makeEntry(QString::fromLatin1(LongpathContent::kNeedleType));
        needle.id = QStringLiteral("meters-needle");
        c.contents = {needle};
        WorkspaceDocument document;
        document.containers.append(c);
        document.mainContainerId = c.id;
        QVERIFY(manager.commitWorkspace(document, 0).status == CommitStatus::Saved);
        settle();
        ContainerWidget* widget = manager.container(c.id);
        QVERIFY(widget && widget->workspaceHeader());
        QCOMPARE(widget->workspaceHeader()->sourceText(), QStringLiteral("RX A"));

        const auto config = [&store] { return store.snapshot().containers.constFirst().config; };
        const auto menuActions = [widget] {
            auto menu = std::make_unique<QMenu>();
            widget->populateSourceMenu(*menu);
            QList<QAction*> actions;
            for (QAction* a : menu->actions()) {
                if (!a->isSeparator()) { actions.append(a); }
            }
            return std::make_pair(std::move(menu), actions);
        };
        {
            auto [menu, actions] = menuActions();
            QCOMPARE(actions.size(), 5);
            QStringList texts;
            for (QAction* a : actions) { texts.append(a->text()); }
            QCOMPARE(texts, (QStringList{QStringLiteral("RX A"), QStringLiteral("RX B"), QStringLiteral("RX C"),
                                         QStringLiteral("RX D"), QStringLiteral("Active slice")}));
            QVERIFY(actions.at(0)->isEnabled() && actions.at(0)->isChecked());
            QVERIFY(actions.at(1)->isEnabled() && !actions.at(1)->isChecked());
            // Slices that do not exist are disabled, not hidden.
            QVERIFY(!actions.at(2)->isEnabled());
            QVERIFY(!actions.at(3)->isEnabled());
            QVERIFY(actions.at(4)->isEnabled() && !actions.at(4)->isChecked());
            actions.at(1)->trigger();
        }
        settle();
        QCOMPARE(config().value("rxSource").toInt(), 2);
        QVERIFY(!config().contains("rxSourceMode"));
        QCOMPARE(widget->workspaceHeader()->sourceText(), QStringLiteral("RX B"));

        // Active slice follows the selected receiver and keeps the slice.
        {
            auto [menu, actions] = menuActions();
            QVERIFY(actions.at(1)->isChecked());
            actions.at(4)->trigger();
        }
        settle();
        QCOMPARE(config().value("rxSourceMode").toString(), QStringLiteral("followSelectedRx"));
        QCOMPARE(config().value("rxSource").toInt(), 2);
        QCOMPARE(widget->workspaceHeader()->sourceText(), QStringLiteral("Active"));
        {
            auto [menu, actions] = menuActions();
            QVERIFY(actions.at(4)->isChecked());
            QVERIFY(!actions.at(1)->isChecked());
            actions.at(0)->trigger();
        }
        settle();
        QVERIFY(!config().contains("rxSourceMode"));
        QCOMPARE(config().value("rxSource").toInt(), 1);
        QCOMPARE(widget->workspaceHeader()->sourceText(), QStringLiteral("RX A"));

        // A saved sliceId keeps its key, as Container Settings writes it.
        QVERIFY(manager.commitContainerSource(c.id, 2));
        WorkspaceDocument withSliceId = store.snapshot();
        withSliceId.containers.first().config.remove("rxSource");
        withSliceId.containers.first().config.insert("sliceId", 0);
        QVERIFY(manager.commitWorkspace(withSliceId, withSliceId.revision).status == CommitStatus::Saved);
        QVERIFY(manager.commitContainerSource(c.id, 2));
        QCOMPARE(config().value("sliceId").toInt(), 1);
        QVERIFY(!config().contains("rxSource"));
        settle();
        // The menu ticks the slice the chip shows (sliceId), not a stale
        // rxSource.
        QCOMPARE(widget->workspaceHeader()->sourceText(), QStringLiteral("RX B"));
        {
            auto [menu, actions] = menuActions();
            QVERIFY(!actions.at(0)->isChecked());
            QVERIFY(actions.at(1)->isChecked());
        }

        // A click on the chip opens the menu.
        dock.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dock));
        settle();
        WorkspaceSourceChip* chip = widget->workspaceHeader()->sourceChip();
        QVERIFY(chip && chip->isVisible());
        QStringList shown;
        QTimer::singleShot(0, [&shown] {
            if (auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget())) {
                for (QAction* a : menu->actions()) { shown.append(a->text()); }
                menu->close();
            }
        });
        QTest::mouseClick(chip, Qt::LeftButton);
        QVERIFY(shown.contains(QStringLiteral("Active slice")));
    }

    // --- Fade on RX / Fade on TX (Thetis fade(), ContentFade) ----------

    // The five Longpath types show the two toggles and write them to the
    // entry config.
    void everyTypeDeclaresTheFadeToggles()
    {
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, {});
        ContentPropertyEditor editor(registry);
        QSignalSpy edited(&editor, &ContentPropertyEditor::entryEdited);
        for (const char* type : kLongpathTypes) {
            const QString typeId = QString::fromLatin1(type);
            QStringList keys;
            for (const ContentProperty& p : registry.declaredProperties(typeId)) { keys.append(p.key); }
            QVERIFY2(keys.contains(QString::fromLatin1(ContentFade::kFadeOnRxKey)), type);
            QVERIFY2(keys.contains(QString::fromLatin1(ContentFade::kFadeOnTxKey)), type);

            editor.setEntry(registry.makeEntry(typeId));
            auto* group = editor.findChild<QGroupBox*>(QStringLiteral("declaredProperties"));
            QVERIFY2(group, type);
            auto* fields = qobject_cast<QFormLayout*>(group->layout());
            QVERIFY(fields);
            for (const auto& [key, label] : {std::pair{ContentFade::kFadeOnRxKey, "Fade on RX"},
                                             std::pair{ContentFade::kFadeOnTxKey, "Fade on TX"}}) {
                auto* check = editor.findChild<QCheckBox*>(QStringLiteral("property_") + QString::fromLatin1(key));
                QVERIFY2(check, type);
                QVERIFY(!check->isChecked());
                auto* shown = qobject_cast<QLabel*>(fields->labelForField(check));
                QVERIFY(shown);
                QCOMPARE(shown->text(), QString::fromLatin1(label));
                edited.clear();
                check->setChecked(true);
                QCOMPARE(edited.size(), 1);
                const auto entry = edited.takeLast().at(0).value<ContentEntry>();
                QCOMPARE(entry.config.value(QString::fromLatin1(key)), QJsonValue(true));
            }
        }
    }

    // Fade on RX dims a row while receiving and lifts it on transmit; Fade
    // on TX is the reverse; with both off the row has no overlay, so an
    // entry saved without the keys looks as it did. Both host layouts.
    void fadeFollowsTransmitOnEveryType()
    {
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, {});
        FadeHarness h(registry);
        ContainerDocument stack = fadeContainer(QStringLiteral("stack"), ContentLayout::VerticalStack);
        ContainerDocument canvas = fadeContainer(QStringLiteral("canvas"), ContentLayout::FreeCanvas);
        canvas.geometry = QRect(400, 10, 380, 300);
        for (const char* type : kLongpathTypes) {
            const QString typeId = QString::fromLatin1(type);
            stack.contents.append(fadeEntry(registry, typeId, QStringLiteral("rx-") + typeId, true, false));
            stack.contents.append(fadeEntry(registry, typeId, QStringLiteral("tx-") + typeId, false, true));
            stack.contents.append(fadeEntry(registry, typeId, QStringLiteral("off-") + typeId, false, false));
        }
        canvas.contents.append(fadeEntry(registry, QString::fromLatin1(LongpathContent::kNeedleType),
                                         QStringLiteral("canvas-rx"), true, false));
        canvas.contents.append(fadeEntry(registry, QString::fromLatin1(LongpathContent::kNeedleType),
                                         QStringLiteral("canvas-off"), false, false));
        QVERIFY(h.commit({stack, canvas}));
        ContainerContentHost* stackHost = h.manager.contentHost(stack.id);
        ContainerContentHost* canvasHost = h.manager.contentHost(canvas.id);
        QVERIFY(stackHost && canvasHost);

        QVector<ContentFadeOverlay*> receive, transmit;
        for (const char* type : kLongpathTypes) {
            const QString typeId = QString::fromLatin1(type);
            QWidget* rx = rowWidget(*stackHost, QStringLiteral("rx-") + typeId);
            QWidget* tx = rowWidget(*stackHost, QStringLiteral("tx-") + typeId);
            QWidget* off = rowWidget(*stackHost, QStringLiteral("off-") + typeId);
            QVERIFY2(rx && tx && off, type);
            QCOMPARE(rx->property("containerFactoryType").toString(), typeId);
            QVERIFY2(ContentFade::overlayFor(rx), type);
            QVERIFY2(ContentFade::overlayFor(tx), type);
            QVERIFY2(!ContentFade::overlayFor(off), type);
            QVERIFY(off->findChildren<ContentFadeOverlay*>().isEmpty());
            receive.append(ContentFade::overlayFor(rx));
            transmit.append(ContentFade::overlayFor(tx));
        }
        QWidget* canvasRx = rowWidget(*canvasHost, QStringLiteral("canvas-rx"));
        QWidget* canvasOff = rowWidget(*canvasHost, QStringLiteral("canvas-off"));
        QVERIFY(canvasRx && canvasOff);
        QVERIFY(ContentFade::overlayFor(canvasRx));
        QVERIFY(!ContentFade::overlayFor(canvasOff));
        receive.append(ContentFade::overlayFor(canvasRx));

        const auto steps = [](const QVector<ContentFadeOverlay*>& overlays) {
            for (int i = 0; i < 5; ++i) {
                for (ContentFadeOverlay* o : overlays) { o->advance(); }
            }
        };
        steps(receive);
        steps(transmit);
        for (ContentFadeOverlay* o : std::as_const(receive)) { QCOMPARE(o->value(), ContentFade::kDimmedLevel); }
        for (ContentFadeOverlay* o : std::as_const(transmit)) { QCOMPARE(o->value(), 255); }

        h.manager.setTransmitting(true);
        QVERIFY(stackHost->transmitting());
        for (ContentFadeOverlay* o : std::as_const(receive)) { QVERIFY(o->transmitting()); }
        steps(receive);
        steps(transmit);
        for (ContentFadeOverlay* o : std::as_const(receive)) { QCOMPARE(o->value(), 255); }
        for (ContentFadeOverlay* o : std::as_const(transmit)) { QCOMPARE(o->value(), ContentFade::kDimmedLevel); }

        h.manager.setTransmitting(false);
        steps(receive);
        steps(transmit);
        for (ContentFadeOverlay* o : std::as_const(receive)) { QCOMPARE(o->value(), ContentFade::kDimmedLevel); }
        for (ContentFadeOverlay* o : std::as_const(transmit)) { QCOMPARE(o->value(), 255); }
    }

    // A row made while the radio transmits is in the transmit look at
    // once, without waiting for the next transmit change; a row on another
    // session's radio stays in the receive state.
    void rowMadeWhileTransmittingStartsInTheTransmitLook()
    {
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, {});
        MeterPoller poller;
        poller.setSessionIdSource([] { return QStringLiteral("this-radio"); });
        FadeHarness h(registry);
        h.manager.setPreviewPoller(&poller);
        h.manager.setTransmitting(true);
        ContainerDocument c = fadeContainer(QStringLiteral("late"), ContentLayout::VerticalStack);
        const QString needle = QString::fromLatin1(LongpathContent::kNeedleType);
        c.contents.append(fadeEntry(registry, needle, QStringLiteral("own"), false, true));
        ContentEntry local = fadeEntry(registry, needle, QStringLiteral("local"), false, true);
        local.context.insert(QStringLiteral("sessionId"), QStringLiteral("this-radio"));
        ContentEntry foreign = fadeEntry(registry, needle, QStringLiteral("foreign"), false, true);
        foreign.context.insert(QStringLiteral("sessionId"), QStringLiteral("other-radio"));
        c.contents << local << foreign;
        QVERIFY(h.commit({c}));
        ContainerContentHost* host = h.manager.contentHost(c.id);
        QVERIFY(host);
        QVERIFY(host->transmitting());
        ContentFadeOverlay* own = ContentFade::overlayFor(rowWidget(*host, QStringLiteral("own")));
        ContentFadeOverlay* onThis = ContentFade::overlayFor(rowWidget(*host, QStringLiteral("local")));
        ContentFadeOverlay* onOther = ContentFade::overlayFor(rowWidget(*host, QStringLiteral("foreign")));
        QVERIFY(own && onThis && onOther);
        QVERIFY(own->transmitting());
        QVERIFY(onThis->transmitting());
        QVERIFY(!onOther->transmitting());
        for (int i = 0; i < 5; ++i) {
            own->advance();
            onOther->advance();
        }
        QCOMPARE(own->value(), ContentFade::kDimmedLevel);
        QCOMPARE(onOther->value(), 255);

        // The other session's row does not follow this window's MOX.
        h.manager.setTransmitting(false);
        h.manager.setTransmitting(true);
        QVERIFY(!onOther->transmitting());
        QVERIFY(onThis->transmitting());
        QVERIFY(ContainerContentHost::foreignSession(foreign.context, QStringLiteral("this-radio")));
        QVERIFY(!ContainerContentHost::foreignSession(local.context, QStringLiteral("this-radio")));
        QVERIFY(!ContainerContentHost::foreignSession(QJsonObject{}, QStringLiteral("this-radio")));
    }

    // A faded row still takes the mouse: the wheel on a frequency digit
    // tunes the slice and a filter edge drag moves the slice's filter.
    void fadedRowsStillTakeTheMouse()
    {
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false"));
        const auto restoreRules = qScopeGuard([] { QLoggingCategory::setFilterRules(QString()); });
        RadioModel model;
        model.addSlice();
        SliceModel* slice = model.slices().at(0);
        slice->setFrequency(7185000.0);
        slice->setDspMode(DSPMode::USB);
        slice->setFilter(100, 3100);
        LongpathContent::Sources sources;
        sources.radio = &model;
        sources.sliceForContext = [slice](const QJsonObject&) { return slice; };
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, sources);
        FadeHarness h(registry);
        ContainerDocument c = fadeContainer(QStringLiteral("input"), ContentLayout::VerticalStack);
        c.contents.append(fadeEntry(registry, QString::fromLatin1(LongpathContent::kFrequencyType),
                                    QStringLiteral("freq"), true, false));
        c.contents.append(fadeEntry(registry, QString::fromLatin1(LongpathContent::kFilterType),
                                    QStringLiteral("filter"), true, false));
        QVERIFY(h.commit({c}));
        h.dock.show();
        QVERIFY(QTest::qWaitForWindowExposed(&h.dock));
        settle();
        ContainerContentHost* host = h.manager.contentHost(c.id);
        QVERIFY(host);
        auto* frequency = qobject_cast<FrequencyInstrument*>(rowWidget(*host, QStringLiteral("freq")));
        auto* pane = qobject_cast<BandwidthFilterPane*>(rowWidget(*host, QStringLiteral("filter")));
        QVERIFY(frequency && pane);
        for (QWidget* w : {static_cast<QWidget*>(frequency), static_cast<QWidget*>(pane)}) {
            ContentFadeOverlay* overlay = ContentFade::overlayFor(w);
            QVERIFY(overlay);
            for (int i = 0; i < 5; ++i) { overlay->advance(); }
            QCOMPARE(overlay->value(), ContentFade::kDimmedLevel);
            QVERIFY(overlay->isVisible());
            QCOMPARE(overlay->geometry(), w->rect());
        }

        // Wheel: the window's hit test passes the veil and finds a digit.
        QWidget* window = h.dock.window();
        QLabel* digit = nullptr;
        for (QLabel* l : frequency->findChildren<QLabel*>()) {
            if (l->isVisible() && l->text().size() == 1 && l->text().at(0).isDigit()) {
                digit = l;
                break;
            }
        }
        QVERIFY(digit);
        const QPoint digitAt = digit->mapTo(window, digit->rect().center());
        QCOMPARE(window->childAt(digitAt), static_cast<QWidget*>(digit));
        const double before = slice->frequency();
        QWheelEvent wheel(QPointF(digit->rect().center()), QPointF(digit->mapToGlobal(digit->rect().center())),
                          QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(window->childAt(digitAt), &wheel);
        QVERIFY(slice->frequency() > before);

        // Filter edge: hover finds it through the veil, then a drag moves it.
        QWindow* handle = window->windowHandle();
        QVERIFY(handle);
        const int y = pane->height() / 2;
        int edgeX = -1;
        for (int x = 2; x < pane->width() - 2 && edgeX < 0; ++x) {
            const QPoint at = pane->mapTo(window, QPoint(x, y));
            QCOMPARE(window->childAt(at), static_cast<QWidget*>(pane));
            QTest::mouseMove(handle, at);
            if (pane->cursor().shape() == Qt::SizeHorCursor) { edgeX = x; }
        }
        QVERIFY(edgeX >= 0);
        const int lowBefore = slice->filterLow();
        const int highBefore = slice->filterHigh();
        const QPoint from = pane->mapTo(window, QPoint(edgeX, y));
        const QPoint to = pane->mapTo(window, QPoint(edgeX + 30, y));
        QTest::mousePress(handle, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(handle, to);
        QTest::mouseRelease(handle, Qt::LeftButton, Qt::NoModifier, to);
        QVERIFY(slice->filterLow() != lowBefore || slice->filterHigh() != highBefore);
        QCOMPARE(pane->filterLow(), slice->filterLow());
    }

    // The settings preview shows the transmit look of a faded widget row,
    // read only.
    void previewRowTakesTheTransmitState()
    {
        ContainerContentRegistry registry;
        LongpathContent::registerAll(registry, {});
        MeterPoller poller;
        ContainerDocument c = fadeContainer(QStringLiteral("preview"), ContentLayout::VerticalStack);
        c.contents.append(fadeEntry(registry, QString::fromLatin1(LongpathContent::kBarType),
                                    QStringLiteral("bar"), false, true));
        c.contents.append(fadeEntry(registry, QString::fromLatin1(LongpathContent::kBarType),
                                    QStringLiteral("plain"), false, false));
        poller.setInTx(true);
        ContainerPreviewWidget preview(registry, poller);
        preview.setDocument(c);
        QVector<ContentFadeOverlay*> overlays = preview.findChildren<ContentFadeOverlay*>();
        QCOMPARE(overlays.size(), 1);
        ContentFadeOverlay* overlay = overlays.constFirst();
        QVERIFY(overlay->transmitting());
        QVERIFY(overlay->testAttribute(Qt::WA_TransparentForMouseEvents));
        for (int i = 0; i < 5; ++i) { overlay->advance(); }
        QCOMPARE(overlay->value(), ContentFade::kDimmedLevel);

        poller.setInTx(false);
        emit poller.frameAdvanced(1000);
        QVERIFY(!overlay->transmitting());
        for (int i = 0; i < 5; ++i) { overlay->advance(); }
        QCOMPARE(overlay->value(), 255);
    }

    void traceFromRenderedTakesBucketMaxima()
    {
        // 100 pixels over 10 kHz centred on 14.200 MHz: 100 Hz per pixel.
        QVector<float> pixels(100, -120.0f);
        pixels[55] = -60.0f;   // 14.200500 .. 14.200600 MHz
        const auto trace = LongpathContent::traceFromRendered(pixels, 14200000.0, 10000.0,
                                                              14200000.0, 14201000.0, 5);
        QCOMPARE(trace.size(), 5);
        QCOMPARE(trace.at(2), -60.0f);
        QCOMPARE(trace.at(0), -120.0f);
        // Off the pan: no trace rather than a partial one.
        QVERIFY(LongpathContent::traceFromRendered(pixels, 14200000.0, 10000.0,
                                                   14190000.0, 14201000.0, 5).isEmpty());
    }
};

QTEST_MAIN(TstLongpathInstruments)
#include "tst_longpath_instruments.moc"
