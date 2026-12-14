// =================================================================
// tests/tst_spectrum_reduction_thread.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original.
//
// Screen-thread plan Task 15: the spectrum's per-frame reduction (detector,
// averaging, FFT-replan fade, visual notch, the extended view's wings and
// noise-floor row) moved off the screen thread. What a pan shows must not
// change, bit for bit.
//
// The golden hashes below were recorded from the code BEFORE the move
// (3686a157d, updateSpectrumLinear reducing on the screen thread) with
// NEREUS_DUMP_REDUCTION_GOLDEN=1. Every case feeds the same fixed linear
// FFT frames and hashes, after each frame, the drawn trace, the waterfall
// row, the undented trace the noise floor measures, and the noise-floor
// follower's two estimates.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-12 - Round the FFT fixture products before adding.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-11-26 - Spectrum reduction off the screen thread (screen-thread
//                plan Task 15). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-11-27 - A backlog drains in one round trip: 20 frames fed while the
//                screen thread is busy. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-12-02 - A screen-thread stall of about a second: the waterfall's
//                rows after it are the stall's own frames, each once, as
//                the screen-thread path draws them. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-03 - A mismatch names the first frame and part that differs
//                and, for the stall, each wrong row's pixels and levels
//                (diagnosing failures seen only on CI runners). J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-03 - A waterfall row is hashed by its pixels, not the unused
//                bytes past them, which held leftover memory and failed
//                these cases at random on CI. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QtTest>
#include <QApplication>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <optional>
#include <thread>
#include <vector>

#include "core/WidebandFftEngine.h"
#include "core/spectrum/PanSpectrumPipeline.h"
#include "gui/SpectrumWidget.h"
#include "gui/WaterfallImpulseBlanker.h"

using namespace NereusSDR;

namespace {

constexpr quint64 kFnvOffset = 1469598103934665603ULL;
constexpr quint64 kFnvPrime = 1099511628211ULL;

void hashBytes(quint64& h, const void* data, std::size_t n)
{
    const auto* p = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < n; ++i) {
        h ^= p[i];
        h *= kFnvPrime;
    }
}

void hashFloats(quint64& h, const QVector<float>& v)
{
    const qint64 n = v.size();
    hashBytes(h, &n, sizeof(n));
    if (!v.isEmpty()) {
        hashBytes(h, v.constData(), sizeof(float) * static_cast<std::size_t>(v.size()));
    }
}

void hashFloat(quint64& h, float f)
{
    hashBytes(h, &f, sizeof(f));
}

QVector<float> makeBins(int n, int frame)
{
    QVector<float> bins(n, 1.0e-12f);
    for (int i = 0; i < n; ++i) {
        const double phase = static_cast<double>(i) * 0.017 + frame * 0.31;
        // Round each product before adding, as in the recorded FFT frames.
        const float wave = static_cast<float>(std::abs(std::sin(phase))) * 1.0e-11f;
        const float ripple = static_cast<float>((i * 7 + frame * 13) % 17) * 1.0e-13f;
        bins[i] += wave + ripple;
    }
    bins[n / 2]           = 1.0e-3f * (1.0f + 0.1f * static_cast<float>(frame % 3));
    bins[n / 4 + 7]       = 3.0e-5f;
    bins[(3 * n) / 4 - 3] = 7.0e-6f * static_cast<float>(1 + frame % 4);
    return bins;
}

struct PanCase {
    QString name;
    int width{1280};
    double centreHz{14'200'000.0};
    double spanHz{192'000.0};
    double ddcHz{14'200'000.0};
    double rateHz{192'000.0};
    SpectrumDetector specDet{SpectrumDetector::Peak};
    SpectrumAveraging specAvg{SpectrumAveraging::None};
    SpectrumDetector wfDet{SpectrumDetector::Peak};
    SpectrumAveraging wfAvg{SpectrumAveraging::None};
    int specTimeMs{650};
    int wfTimeMs{120};
    bool notch{false};
    bool replan{false};
    bool extended{false};
    bool blanker{false};
    int frames{10};
};

QVector<PanCase> allCases()
{
    QVector<PanCase> cases;
    // Every detector with every averaging mode on the trace, the
    // waterfall on a different pair so the two planes' settings are
    // independent.
    for (int d = 0; d < int(SpectrumDetector::Count); ++d) {
        for (int a = 0; a < int(SpectrumAveraging::Count); ++a) {
            PanCase c;
            c.name = QStringLiteral("det%1-avg%2").arg(d).arg(a);
            c.specDet = static_cast<SpectrumDetector>(d);
            c.specAvg = static_cast<SpectrumAveraging>(a);
            c.wfDet = static_cast<SpectrumDetector>((d + 2) % int(SpectrumDetector::Count));
            c.wfAvg = static_cast<SpectrumAveraging>((a + 1) % int(SpectrumAveraging::Count));
            c.width = 900 + 97 * d + 31 * a;
            c.specTimeMs = 100 + 150 * a;
            c.wfTimeMs = 60 + 40 * d;
            cases.append(c);
        }
    }
    {
        PanCase c;
        c.name = QStringLiteral("zoom-notch");
        c.centreHz = 14'212'345.0;
        c.spanHz = 24'000.0;
        c.rateHz = 768'000.0;
        c.specDet = SpectrumDetector::Average;
        c.specAvg = SpectrumAveraging::LogRecursive;
        c.wfDet = SpectrumDetector::Peak;
        c.wfAvg = SpectrumAveraging::Recursive;
        c.notch = true;
        cases.append(c);
    }
    {
        PanCase c;
        c.name = QStringLiteral("replan-fade");
        c.specDet = SpectrumDetector::Peak;
        c.specAvg = SpectrumAveraging::Recursive;
        c.wfDet = SpectrumDetector::RMS;
        c.wfAvg = SpectrumAveraging::TimeWindow;
        c.replan = true;
        c.frames = 14;
        cases.append(c);
    }
    {
        PanCase c;
        c.name = QStringLiteral("replan-notch-offcentre");
        c.centreHz = 14'250'000.0;
        c.spanHz = 96'000.0;
        c.specDet = SpectrumDetector::Rosenfell;
        c.specAvg = SpectrumAveraging::TimeWindow;
        c.wfDet = SpectrumDetector::Sample;
        c.wfAvg = SpectrumAveraging::LogRecursive;
        c.replan = true;
        c.notch = true;
        c.frames = 14;
        cases.append(c);
    }
    for (int d = 0; d < int(SpectrumDetector::Count); ++d) {
        PanCase c;
        c.name = QStringLiteral("extended-det%1").arg(d);
        c.width = 1024;
        c.spanHz = 1'920'000.0;
        c.specDet = static_cast<SpectrumDetector>(d);
        c.specAvg = (d % 2 == 0) ? SpectrumAveraging::LogRecursive
                                 : SpectrumAveraging::Recursive;
        c.wfDet = static_cast<SpectrumDetector>((d + 1) % int(SpectrumDetector::Count));
        c.wfAvg = SpectrumAveraging::TimeWindow;
        c.extended = true;
        cases.append(c);
    }
    {
        PanCase c;
        c.name = QStringLiteral("extended-no-island");
        c.width = 1024;
        c.centreHz = 18'000'000.0;
        c.spanHz = 1'920'000.0;
        c.specAvg = SpectrumAveraging::LogRecursive;
        c.wfAvg = SpectrumAveraging::Recursive;
        c.extended = true;
        cases.append(c);
    }
    {
        PanCase c;
        c.name = QStringLiteral("blanker");
        c.specAvg = SpectrumAveraging::None;
        c.wfAvg = SpectrumAveraging::None;
        c.blanker = true;
        c.frames = 16;
        cases.append(c);
    }
    return cases;
}

void configure(SpectrumWidget& w, const PanCase& c, qint64* clock)
{
    w.setDisplayClockForTest([clock] { return *clock; });
    w.resize(c.width, 600);
    if (c.extended) {
        w.setExtendedViewAllowed(true);
    }
    w.setSampleRate(c.rateHz);
    w.setDisplayFps(30);
    w.setDdcCenterFrequency(c.ddcHz);
    w.setFrequencyRange(c.centreHz, c.spanHz);
    w.setSpectrumDetector(c.specDet);
    w.setSpectrumAveraging(c.specAvg);
    w.setWaterfallDetector(c.wfDet);
    w.setWaterfallAveraging(c.wfAvg);
    w.setSpectrumAverageTimeMs(c.specTimeMs);
    w.setWaterfallAverageTimeMs(c.wfTimeMs);
    if (c.extended) {
        QVector<float> adc(WidebandFftEngine::kOutputBins);
        for (int i = 0; i < adc.size(); ++i) {
            adc[i] = float(i % 23) - 110.0f;
        }
        w.setWidebandBins(0, adc);
    }
    if (c.notch) {
        SpectrumWidget::NotchMarker a;
        a.id = 1;
        a.freqMhz = (c.centreHz - c.spanHz * 0.2) / 1e6;
        a.widthHz = 300.0;
        SpectrumWidget::NotchMarker b;
        b.id = 2;
        b.freqMhz = (c.centreHz + c.spanHz * 0.1) / 1e6;
        b.widthHz = 900.0;
        SpectrumWidget::NotchMarker off;
        off.id = 3;
        off.freqMhz = c.centreHz / 1e6;
        off.active = false;
        w.setNotchGlobalEnabled(true);
        w.setNotchMarkers({a, b, off});
        w.setVisualNotchEnabled(true);
    }
    if (c.blanker) {
        // The blanker judges rows as the waterfall draws them, so the
        // waterfall has to exist; a calibration offset is on, as on a radio.
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.setWfAgcEnabled(false);
        // Rows go in only when the test ticks, on both paths (the reduction
        // thread's path runs the event loop while it waits).
        w.setWaterfallTickerPausedForTest(true);
        w.setStationCalOffsetDb(3.25f);
        w.setWaterfallBlankingEnabled(true);
        w.setWaterfallBlankingThresholdDb(6);
    }
}

// One waterfall row's pixels. The image is a view on a buffer whose lines
// are longer than the image is wide (BucketedImage keeps spare width and
// does not clear it), so the bytes past the last pixel are whatever that
// memory held before; hashing them made these cases fail at random on CI.
// Only the pixels are hashed, and the rest of the line counts as zeros, as
// it was when the recorded hashes were taken.
void hashWaterfallRow(quint64& h, const QImage& image, int row)
{
    const std::size_t visible = static_cast<std::size_t>(image.width()) * sizeof(QRgb);
    hashBytes(h, image.constScanLine(row), visible);
    const std::vector<uchar> spare(static_cast<std::size_t>(image.bytesPerLine()) - visible, 0);
    hashBytes(h, spare.data(), spare.size());
}

// The newest waterfall row as drawn.
void hashNewestWaterfallRow(quint64& h, const SpectrumWidget& w)
{
    const QImage& image = w.liveWaterfallForTest();
    const int row = w.liveWaterfallWriteRowForTest();
    if (image.isNull() || row < 0 || row >= image.height()) {
        return;
    }
    hashWaterfallRow(h, image, row);
}

int binCountFor(const PanCase& c, int frame)
{
    return (c.replan && frame >= 5) ? 8192 : 4096;
}

QVector<float> framesBins(const PanCase& c, int frame)
{
    QVector<float> bins = makeBins(binCountFor(c, frame), frame);
    if (c.blanker && (frame == 11 || frame == 12)) {
        for (float& b : bins) { b *= 1000.0f; }   // an impulse row
    }
    return bins;
}

constexpr double kWindowEnb = 1.5;
constexpr double kDbmOffset = -12.5;

void hashFrame(quint64& h, const SpectrumWidget& w)
{
    hashFloats(h, w.renderedPixels());
    hashFloats(h, w.wfRenderedPixels());
    hashFloats(h, w.undentedPixelsForTest());
    hashFloat(h, w.nfFftBinAverageForTest());
    hashFloat(h, w.nfLerpAverageForTest());
}

// One frame's parts, hashed apart, so a case that draws something else
// says which frame and which part first differs, and with which
// waterfall levels (CI diagnosis of a hosted-runner-only failure).
struct FrameParts {
    quint64 trace{0};
    quint64 wf{0};
    quint64 undented{0};
    quint64 nf{0};
    quint64 row{0};
    float low{0.0f};
    float high{0.0f};
    int writeRow{-1};
    int width{0};
};

quint64 hashOf(const QVector<float>& v)
{
    quint64 h = kFnvOffset;
    hashFloats(h, v);
    return h;
}

FrameParts framePartsOf(const SpectrumWidget& w)
{
    FrameParts parts;
    parts.trace = hashOf(w.renderedPixels());
    parts.wf = hashOf(w.wfRenderedPixels());
    parts.undented = hashOf(w.undentedPixelsForTest());
    parts.nf = kFnvOffset;
    hashFloat(parts.nf, w.nfFftBinAverageForTest());
    hashFloat(parts.nf, w.nfLerpAverageForTest());
    const auto levels = w.effectiveWaterfallLevelsForTest();
    parts.low = levels.first;
    parts.high = levels.second;
    parts.writeRow = w.liveWaterfallWriteRowForTest();
    parts.width = w.liveWaterfallForTest().width();
    return parts;
}

QString describeFirstDifference(const std::vector<FrameParts>& expected,
                                const std::vector<FrameParts>& drawn)
{
    if (expected.size() != drawn.size()) {
        return QStringLiteral("%1 frames drawn, %2 expected").arg(drawn.size()).arg(expected.size());
    }
    const auto describe = [](const FrameParts& p) {
        return QStringLiteral("levels %1..%2 dBm, write row %3, width %4")
            .arg(double(p.low), 0, 'g', 9).arg(double(p.high), 0, 'g', 9)
            .arg(p.writeRow).arg(p.width);
    };
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const FrameParts& e = expected[i];
        const FrameParts& d = drawn[i];
        QStringList parts;
        if (e.trace != d.trace) { parts << QStringLiteral("trace"); }
        if (e.wf != d.wf) { parts << QStringLiteral("waterfall pixels"); }
        if (e.undented != d.undented) { parts << QStringLiteral("undented trace"); }
        if (e.nf != d.nf) { parts << QStringLiteral("noise floor"); }
        if (e.row != d.row) { parts << QStringLiteral("waterfall row"); }
        if (e.low != d.low || e.high != d.high) { parts << QStringLiteral("levels"); }
        if (e.writeRow != d.writeRow || e.width != d.width) { parts << QStringLiteral("image"); }
        if (!parts.isEmpty()) {
            return QStringLiteral("frame %1 differs in %2; expected %3; drawn %4")
                .arg(i).arg(parts.join(QStringLiteral(", ")), describe(e), describe(d));
        }
    }
    return QStringLiteral("every frame's parts match");
}

// The golden hash per case, from the screen-thread reduction (3686a157d).
struct Golden { const char* name; quint64 hash; };
const Golden kGolden[] = {
    {"det0-avg0", 0x24e850d7ba037d2cULL}, // dented 0 extended 0 blanked 0
    {"det0-avg1", 0x9126228e33ccfd51ULL}, // dented 0 extended 0 blanked 0
    {"det0-avg2", 0xa4089bb53a2487e1ULL}, // dented 0 extended 0 blanked 0
    {"det0-avg3", 0x4e881a8bb0e4165cULL}, // dented 0 extended 0 blanked 0
    {"det1-avg0", 0xf80430fb6877b10dULL}, // dented 0 extended 0 blanked 0
    {"det1-avg1", 0xf0152510cbca4362ULL}, // dented 0 extended 0 blanked 0
    {"det1-avg2", 0x569a2554cbee5f57ULL}, // dented 0 extended 0 blanked 0
    {"det1-avg3", 0x6a5df079e6e2058cULL}, // dented 0 extended 0 blanked 0
    {"det2-avg0", 0x8ce5f5283f26b889ULL}, // dented 0 extended 0 blanked 0
    {"det2-avg1", 0xe2995e04c6c2dc3aULL}, // dented 0 extended 0 blanked 0
    {"det2-avg2", 0x8e32598930751794ULL}, // dented 0 extended 0 blanked 0
    {"det2-avg3", 0xb11cfb4a42b430e2ULL}, // dented 0 extended 0 blanked 0
    {"det3-avg0", 0xc0b1e0a8e6f4f400ULL}, // dented 0 extended 0 blanked 0
    {"det3-avg1", 0x8204754c7e43c033ULL}, // dented 0 extended 0 blanked 0
    {"det3-avg2", 0xa0cc1dd17a510d31ULL}, // dented 0 extended 0 blanked 0
    {"det3-avg3", 0x081b0a3779785617ULL}, // dented 0 extended 0 blanked 0
    {"det4-avg0", 0xa0316cfbbcd67b1cULL}, // dented 0 extended 0 blanked 0
    {"det4-avg1", 0x8a9ee4ef4bb4c1e8ULL}, // dented 0 extended 0 blanked 0
    {"det4-avg2", 0xfa75850532aa13daULL}, // dented 0 extended 0 blanked 0
    {"det4-avg3", 0x7599e1525a31df36ULL}, // dented 0 extended 0 blanked 0
    {"zoom-notch", 0x9d74891a8e29d128ULL}, // dented 10 extended 0 blanked 0
    {"replan-fade", 0x90ff281d1523e350ULL}, // dented 0 extended 0 blanked 0
    {"replan-notch-offcentre", 0x074ee3213ac54ea2ULL}, // dented 14 extended 0 blanked 0
    {"extended-det0", 0x12ab4af50c9410e2ULL}, // dented 0 extended 1 blanked 0
    {"extended-det1", 0xca66321f96923c61ULL}, // dented 0 extended 1 blanked 0
    {"extended-det2", 0x95a28032a6ac4cb8ULL}, // dented 0 extended 1 blanked 0
    {"extended-det3", 0xf9e7109b7931dfaeULL}, // dented 0 extended 1 blanked 0
    {"extended-det4", 0xeaf07d2e919d2341ULL}, // dented 0 extended 1 blanked 0
    {"extended-no-island", 0xedfde1b5e1d2a073ULL}, // dented 0 extended 1 blanked 0
    {"blanker", 0x8341c03e0e500109ULL}, // dented 0 extended 0 blanked 2
};

quint64 goldenFor(const QString& name, bool* found)
{
    for (const Golden& g : kGolden) {
        if (name == QLatin1String(g.name)) {
            *found = true;
            return g.hash;
        }
    }
    *found = false;
    return 0;
}

}  // namespace

class TstSpectrumReductionThread : public QObject
{
    Q_OBJECT

private:
    // What the last run exercised, so a case that stops reaching its
    // feature fails rather than passing on an unchanged hash.
    int m_dentedFrames{0};
    bool m_lastExtended{false};
    quint64 m_lastBlanked{0};
    // Each frame's parts in the last run, for the failure message.
    std::vector<FrameParts> m_lastParts;

    enum class Path {
        // updateSpectrumLinear: reduced in the call, on this thread.
        Direct,
        // submitSpectrumLinear: reduced on the pan's reduction thread, each
        // frame drawn before the next is fed.
        ReductionThread,
    };

    static bool waitIdle(SpectrumWidget& w)
    {
        return QTest::qWaitFor([&w] { return w.localReductionIdleForTest(); }, 10'000);
    }

    // Every frame emits spectrumFrameRendered once it is drawn; the hash is
    // taken there, so both paths hash the same moments.
    quint64 run(const PanCase& c, Path path)
    {
        qint64 clock = 1'000'000;
        m_dentedFrames = 0;
        m_lastParts.clear();
        SpectrumWidget w;
        configure(w, c, &clock);
        quint64 h = kFnvOffset;
        int rendered = 0;
        connect(&w, &SpectrumWidget::spectrumFrameRendered, &w, [&] {
            hashFrame(h, w);
            m_lastParts.push_back(framePartsOf(w));
            ++rendered;
            if (!w.undentedPixelsForTest().isEmpty()
                && w.undentedPixelsForTest() != w.renderedPixels()) {
                ++m_dentedFrames;
            }
        });
        for (int f = 0; f < c.frames; ++f) {
            clock += 33;
            if (path == Path::Direct) {
                w.updateSpectrumLinear(0, framesBins(c, f), kWindowEnb, kDbmOffset);
            } else {
                w.submitSpectrumLinear(0, framesBins(c, f), kWindowEnb, kDbmOffset);
                if (!waitIdle(w)) {
                    qWarning("%s: the reduction thread did not finish", qPrintable(c.name));
                    return 0;
                }
            }
            if (c.blanker) {
                w.tickWaterfallForTest();
                hashNewestWaterfallRow(h, w);
                if (!m_lastParts.empty()) {
                    quint64 row = kFnvOffset;
                    hashNewestWaterfallRow(row, w);
                    FrameParts& last = m_lastParts.back();
                    last.row = row;
                    const auto levels = w.effectiveWaterfallLevelsForTest();
                    last.low = levels.first;
                    last.high = levels.second;
                    last.writeRow = w.liveWaterfallWriteRowForTest();
                    last.width = w.liveWaterfallForTest().width();
                }
            }
        }
        m_lastExtended = w.extendedMode();
        m_lastBlanked = w.waterfallRowsBlanked();
        const qint64 count = rendered;
        hashBytes(h, &count, sizeof(count));
        if (c.blanker) {
            const quint64 blanked = w.waterfallRowsBlanked();
            hashBytes(h, &blanked, sizeof(blanked));
        }
        return h;
    }

    void checkExercised(const PanCase& c)
    {
        if (c.notch) {
            QVERIFY2(m_dentedFrames == c.frames, qPrintable(c.name + QStringLiteral(": not dented")));
        }
        QVERIFY2(m_lastExtended == c.extended, qPrintable(c.name + QStringLiteral(": extended view")));
        if (c.blanker) {
            QVERIFY2(m_lastBlanked == 2, qPrintable(c.name + QStringLiteral(": rows blanked")));
        }
    }

private slots:
    void initTestCase()
    {
        if (qEnvironmentVariableIsSet("NEREUS_DUMP_REDUCTION_GOLDEN")) {
            for (const PanCase& c : allCases()) {
                const quint64 h = run(c, Path::Direct);
                std::printf("    {\"%s\", 0x%016llxULL}, // dented %d extended %d blanked %llu\n",
                            qPrintable(c.name), static_cast<unsigned long long>(h),
                            m_dentedFrames, int(m_lastExtended),
                            static_cast<unsigned long long>(m_lastBlanked));
            }
            std::fflush(stdout);
        }
    }

    // The screen-thread path still gives what it gave before the move.
    void directPathMatchesTheRecordedOutput()
    {
        for (const PanCase& c : allCases()) {
            bool found = false;
            const quint64 golden = goldenFor(c.name, &found);
            QVERIFY2(found, qPrintable(QStringLiteral("no golden for ") + c.name));
            const quint64 h = run(c, Path::Direct);
            QVERIFY2(h == golden, qPrintable(c.name));
            checkExercised(c);
        }
    }

    // Reduced on the pan's own thread, every case draws what the screen
    // thread drew before the move, bit for bit: every detector with every
    // averaging mode, the notch, the replan fade, the extended view, and
    // the impulse blanker judging the rows the thread reduced.
    void reductionThreadMatchesTheRecordedOutput()
    {
        for (const PanCase& c : allCases()) {
            bool found = false;
            const quint64 golden = goldenFor(c.name, &found);
            QVERIFY2(found, qPrintable(QStringLiteral("no golden for ") + c.name));
            const quint64 h = run(c, Path::ReductionThread);
            if (h != golden) {
                const std::vector<FrameParts> drawn = m_lastParts;
                run(c, Path::Direct);
                QFAIL(qPrintable(c.name + QStringLiteral(": ")
                                 + describeFirstDifference(m_lastParts, drawn)));
            }
            checkExercised(c);
        }
    }

    // Several pans with different settings, their frames fed back to back
    // without waiting, so frames queue behind each other and the pans'
    // threads run at once. Each pan draws its own recorded output.
    void severalPansKeepTheirOwnSettings()
    {
        const QStringList names{
            QStringLiteral("det0-avg3"), QStringLiteral("det2-avg1"),
            QStringLiteral("det4-avg2"), QStringLiteral("zoom-notch"),
            QStringLiteral("replan-notch-offcentre"), QStringLiteral("extended-det2"),
        };
        QVector<PanCase> cases;
        for (const PanCase& c : allCases()) {
            if (names.contains(c.name)) { cases.append(c); }
        }
        QCOMPARE(cases.size(), names.size());

        struct Pan {
            std::unique_ptr<SpectrumWidget> widget;
            quint64 hash{kFnvOffset};
            int rendered{0};
            qint64 clock{1'000'000};
            bool started{false};
        };
        std::vector<Pan> pans(static_cast<std::size_t>(cases.size()));
        for (int i = 0; i < cases.size(); ++i) {
            Pan& pan = pans[static_cast<std::size_t>(i)];
            pan.widget = std::make_unique<SpectrumWidget>();
            configure(*pan.widget, cases[i], &pan.clock);
            // The frame's clock as the screen thread read it before the
            // move: one step per frame, read when the frame is drawn.
            pan.widget->setDisplayClockForTest([&pan] {
                return pan.started ? 1'000'000 + 33 * qint64(pan.rendered + 1) : 1'000'000;
            });
            pan.started = true;
            SpectrumWidget* w = pan.widget.get();
            connect(w, &SpectrumWidget::spectrumFrameRendered, w, [&pan, w] {
                hashFrame(pan.hash, *w);
                ++pan.rendered;
            });
        }
        int most = 0;
        for (const PanCase& c : cases) { most = std::max(most, c.frames); }
        for (int f = 0; f < most; ++f) {
            for (int i = 0; i < cases.size(); ++i) {
                if (f < cases[i].frames) {
                    pans[static_cast<std::size_t>(i)].widget->submitSpectrumLinear(
                        0, framesBins(cases[i], f), kWindowEnb, kDbmOffset);
                }
            }
        }
        for (Pan& pan : pans) {
            QVERIFY(waitIdle(*pan.widget));
        }
        for (int i = 0; i < cases.size(); ++i) {
            Pan& pan = pans[static_cast<std::size_t>(i)];
            const qint64 count = pan.rendered;
            hashBytes(pan.hash, &count, sizeof(count));
            bool found = false;
            QVERIFY2(pan.hash == goldenFor(cases[i].name, &found) && found,
                     qPrintable(cases[i].name));
        }
    }

    // A setting changed on the screen thread while frames wait applies from
    // the next frame fed, exactly as it did when the screen thread reduced:
    // the same sequence of frames and changes draws the same on both paths.
    void aChangeAppliesFromTheNextFrame()
    {
        const auto sequence = [](SpectrumWidget& w, Path path) {
            quint64 h = kFnvOffset;
            QObject::connect(&w, &SpectrumWidget::spectrumFrameRendered, &w,
                             [&] { hashFrame(h, w); });
            PanCase c;
            c.specAvg = SpectrumAveraging::LogRecursive;
            c.wfAvg = SpectrumAveraging::Recursive;
            const auto feed = [&](int f) {
                if (path == Path::Direct) {
                    w.updateSpectrumLinear(0, framesBins(c, f), kWindowEnb, kDbmOffset);
                } else {
                    w.submitSpectrumLinear(0, framesBins(c, f), kWindowEnb, kDbmOffset);
                }
            };
            for (int f = 0; f < 4; ++f) { feed(f); }
            w.setSpectrumDetector(SpectrumDetector::RMS);
            w.setSpectrumAveraging(SpectrumAveraging::TimeWindow);
            w.setWaterfallAveraging(SpectrumAveraging::LogRecursive);
            for (int f = 4; f < 7; ++f) { feed(f); }
            w.setFrequencyRange(14'230'000.0, 48'000.0);
            w.clearAvengers();
            for (int f = 7; f < 12; ++f) { feed(f); }
            if (path == Path::ReductionThread && !waitIdle(w)) {
                return quint64(0);
            }
            hashFloats(h, w.renderedPixels());
            return h;
        };
        PanCase c;
        c.specAvg = SpectrumAveraging::LogRecursive;
        c.wfAvg = SpectrumAveraging::Recursive;
        qint64 clockA = 1'000'000;
        qint64 clockB = 1'000'000;
        SpectrumWidget direct;
        configure(direct, c, &clockA);
        SpectrumWidget threaded;
        configure(threaded, c, &clockB);
        const quint64 a = sequence(direct, Path::Direct);
        const quint64 b = sequence(threaded, Path::ReductionThread);
        QVERIFY(a != 0);
        QCOMPARE(b, a);
    }

    // NB Blank judging a row on the middle values the reduction thread took
    // decides as judging the row itself, with and without a calibration
    // offset, odd and even counts, and rows with bins that are not finite.
    void blankerOnTheThreadsMedianDecidesTheSame()
    {
        WaterfallImpulseBlanker onRow;
        WaterfallImpulseBlanker onMiddle;
        quint32 seed = 12345;
        const auto next = [&seed] {
            seed = seed * 1664525u + 1013904223u;
            return seed;
        };
        for (int row = 0; row < 400; ++row) {
            const int n = 50 + static_cast<int>(next() % 7);
            QVector<float> dbm(n);
            for (float& v : dbm) {
                v = -120.0f + static_cast<float>(next() % 4000) / 97.0f;
            }
            if (row % 37 == 5) {
                for (float& v : dbm) { v += 25.0f; }   // a burst
            }
            if (row % 11 == 3) { dbm[2] = std::numeric_limits<float>::quiet_NaN(); }
            if (row % 13 == 4) { dbm[5] = std::numeric_limits<float>::infinity(); }
            if (row == 200) {
                dbm.fill(std::numeric_limits<float>::quiet_NaN());
            }
            const float offset = (row % 3 == 0) ? 0.0f : 3.25f * static_cast<float>(row % 5);
            const WaterfallRowMiddle middle = waterfallRowMiddle(dbm.constData(), n);
            QVector<float> calibrated = dbm;
            if (offset != 0.0f) {
                for (float& v : calibrated) { v += offset; }
            }
            std::optional<float> median;
            if (middle.finiteCount > 0) {
                float lower = middle.lower;
                float upper = middle.upper;
                if (offset != 0.0f) {
                    lower += offset;
                    upper += offset;
                }
                median = (middle.finiteCount % 2 == 1) ? upper : 0.5f * (lower + upper);
            }
            const auto a = onRow.judge(calibrated.constData(),
                                       static_cast<std::size_t>(n), 6.0f);
            const auto b = onMiddle.judgeMedian(median, 6.0f);
            QCOMPARE(int(b.verdict), int(a.verdict));
            QVERIFY(std::memcmp(&a.rowDb, &b.rowDb, sizeof(float)) == 0);
            QVERIFY(std::memcmp(&a.baselineDb, &b.baselineDb, sizeof(float)) == 0);
        }
    }

    void diversitySwitchRetiresQueuedRowsAndPreservesCommittedHistory()
    {
        PanCase c;
        c.specAvg = SpectrumAveraging::TimeWindow;
        c.wfAvg = SpectrumAveraging::TimeWindow;
        qint64 clock = 1'000'000;
        SpectrumWidget w;
        configure(w, c, &clock);
        w.resize(800, 400);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.setWaterfallTickerPausedForTest(true);
        w.setCtunEnabled(true);
        const bool ctun = w.ctunEnabled();
        w.submitSpectrumLinear(0, framesBins(c, 0), kWindowEnb, kDbmOffset);
        QVERIFY(waitIdle(w));
        w.tickWaterfallForTest();
        const int row = w.liveWaterfallWriteRowForTest();
        quint64 history = kFnvOffset;
        hashNewestWaterfallRow(history, w);
        QVERIFY(history != kFnvOffset);
        const double lo = c.centreHz - 2000.0;
        const double hi = c.centreHz + 2000.0;
        const double previous = w.peakDbmInPassband(lo, hi);
        QVERIFY(previous > -400.0);

        int rendered = 0;
        connect(&w, &SpectrumWidget::spectrumFrameRendered, &w, [&] { ++rendered; });
        // No event loop turn. One job is in flight, another queued, and
        // the ticker is waiting on them both.
        w.submitSpectrumLinear(0, framesBins(c, 1), kWindowEnb, kDbmOffset);
        w.submitSpectrumLinear(0, framesBins(c, 2), kWindowEnb, kDbmOffset);
        w.tickWaterfallForTest();
        w.resetLocalSpectrumInput();
        QVERIFY(waitIdle(w));
        w.tickWaterfallForTest();
        QCOMPARE(rendered, 0);
        QCOMPARE(w.peakDbmInPassband(lo, hi), -400.0);
        QCOMPARE(w.ctunEnabled(), ctun);
        QCOMPARE(w.liveWaterfallWriteRowForTest(), row);
        quint64 kept = kFnvOffset;
        hashNewestWaterfallRow(kept, w);
        QCOMPARE(kept, history);

        // A clean first frame at one hundredth the power reads 20 dB
        // lower immediately, with no contribution from the old average.
        auto bins = framesBins(c, 0);
        for (float& bin : bins) { bin *= 0.01f; }
        w.submitSpectrumLinear(0, bins, kWindowEnb, kDbmOffset);
        QVERIFY(waitIdle(w));
        QCOMPARE(rendered, 1);
        QVERIFY(std::abs(w.peakDbmInPassband(lo, hi) - previous + 20.0) < 0.01);
        w.tickWaterfallForTest();
        QVERIFY(w.liveWaterfallWriteRowForTest() != row);
    }

    // A frame that arrived before a key edge and comes back from the thread
    // after it is from before the edge: the waterfall goes on holding, as
    // it did when that frame was drawn before the edge.
    void aFrameFromBeforeAKeyEdgeDoesNotEndTheHold()
    {
        qint64 clock = 1'000'000;
        PanCase c;
        SpectrumWidget w;
        configure(w, c, &clock);
        w.resize(800, 400);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.setWaterfallTickerPausedForTest(true);
        w.submitSpectrumLinear(0, framesBins(c, 0), kWindowEnb, kDbmOffset);
        QVERIFY(waitIdle(w));
        int row = w.liveWaterfallWriteRowForTest();
        w.tickWaterfallForTest();
        QVERIFY(w.liveWaterfallWriteRowForTest() != row);

        w.submitSpectrumLinear(0, framesBins(c, 1), kWindowEnb, kDbmOffset);
        w.setDisplayKeyed(true, 3000, 0);
        QVERIFY(waitIdle(w));
        row = w.liveWaterfallWriteRowForTest();
        w.tickWaterfallForTest();
        QCOMPARE(w.liveWaterfallWriteRowForTest(), row);

        // A frame that arrives after the edge ends the hold.
        w.submitSpectrumLinear(0, framesBins(c, 2), kWindowEnb, kDbmOffset);
        QVERIFY(waitIdle(w));
        w.tickWaterfallForTest();
        QVERIFY(w.liveWaterfallWriteRowForTest() != row);
    }

    // Frames fed while the screen thread is busy (it does not return to its
    // event loop between them) wait together and go to the thread as one
    // job: 20 frames take at most 2 round trips, the first frame's and the
    // backlog's, and draw what the screen thread drew, frame by frame.
    void aBacklogDrainsInOneRoundTrip()
    {
        constexpr int kFrames = 20;
        PanCase c;
        c.frames = kFrames;
        c.specAvg = SpectrumAveraging::LogRecursive;
        c.wfAvg = SpectrumAveraging::Recursive;
        const auto hashAll = [&c](SpectrumWidget& w, Path path, int* rendered) {
            quint64 h = kFnvOffset;
            QObject::connect(&w, &SpectrumWidget::spectrumFrameRendered, &w, [&] {
                hashFrame(h, w);
                ++*rendered;
            });
            for (int f = 0; f < kFrames; ++f) {
                if (path == Path::Direct) {
                    w.updateSpectrumLinear(0, framesBins(c, f), kWindowEnb, kDbmOffset);
                } else {
                    w.submitSpectrumLinear(0, framesBins(c, f), kWindowEnb, kDbmOffset);
                    if (f == 0) {
                        // Busy: the first frame's reply waits for the loop.
                        QThread::msleep(50);
                    }
                }
            }
            if (path == Path::ReductionThread && !waitIdle(w)) {
                return quint64(0);
            }
            return h;
        };
        qint64 clockA = 1'000'000;
        qint64 clockB = 1'000'000;
        SpectrumWidget direct;
        configure(direct, c, &clockA);
        SpectrumWidget threaded;
        configure(threaded, c, &clockB);
        int directRendered = 0;
        int threadedRendered = 0;
        const quint64 a = hashAll(direct, Path::Direct, &directRendered);
        QCOMPARE(threaded.localReductionRoundTripsForTest(), 0);
        const quint64 b = hashAll(threaded, Path::ReductionThread, &threadedRendered);
        QCOMPARE(directRendered, kFrames);
        QCOMPARE(threadedRendered, kFrames);
        QVERIFY2(threaded.localReductionRoundTripsForTest() <= 2,
                 qPrintable(QString::number(threaded.localReductionRoundTripsForTest())));
        QVERIFY(a != kFnvOffset);
        QCOMPARE(b, a);
    }

    // QA 2026-12-01 (S-Meter toggle, Anvelina, 80 m): a screen-thread
    // stall of about a second left a band of vertical streaks in the
    // waterfall. During the stall the FFT frames and the waterfall ticks
    // queue on the screen thread in the order they come; after it each
    // frame goes to the reduction thread and comes back behind every
    // queued tick, so each tick wrote the last row from before the stall
    // again. Here frames and ticks are posted from another thread, a row
    // period apart, while the screen thread sleeps for about a second.
    // The rows written after it are the stall's frames, each once, and
    // the same rows the screen-thread path writes for that order.
    void aStallsRowsAreItsOwnFrames()
    {
        static constexpr int kStallFrames = 30;     // 30 rows of 33 ms: ~1 s
        static constexpr int kRowPeriodMs = 33;
        PanCase c;
        c.specAvg = SpectrumAveraging::Recursive;
        c.wfAvg = SpectrumAveraging::None;
        const auto rowHash = [](const SpectrumWidget& w, int age) {
            const QImage& image = w.liveWaterfallForTest();
            const int row = (w.liveWaterfallWriteRowForTest() + age) % image.height();
            quint64 h = kFnvOffset;
            hashWaterfallRow(h, image, row);
            return h;
        };
        const auto prepare = [&c](SpectrumWidget& w, qint64* clock) {
            configure(w, c, clock);
            w.resize(800, 400);
            w.show();
            w.setWaterfallTickerPausedForTest(true);
        };

        // The screen-thread path: frame, then tick, one row period apart.
        qint64 clockA = 1'000'000;
        SpectrumWidget direct;
        prepare(direct, &clockA);
        QVERIFY(QTest::qWaitForWindowExposed(&direct));
        std::vector<quint64> expected;
        // Each expected row's pixels and levels, for the failure message.
        std::vector<QVector<QRgb>> expectedPixels;
        std::vector<std::pair<float, float>> expectedLevels;
        const auto rowPixels = [](const SpectrumWidget& w, int age) {
            const QImage& image = w.liveWaterfallForTest();
            const int row = (w.liveWaterfallWriteRowForTest() + age) % image.height();
            const auto* p = reinterpret_cast<const QRgb*>(image.constScanLine(row));
            return QVector<QRgb>(p, p + image.width());
        };
        for (int f = 0; f <= kStallFrames; ++f) {
            direct.updateSpectrumLinear(0, framesBins(c, f), kWindowEnb, kDbmOffset);
            direct.tickWaterfallForTest();
            expected.push_back(rowHash(direct, 0));
            expectedPixels.push_back(rowPixels(direct, 0));
            expectedLevels.push_back(direct.effectiveWaterfallLevelsForTest());
        }

        qint64 clockB = 1'000'000;
        SpectrumWidget threaded;
        prepare(threaded, &clockB);
        QVERIFY(QTest::qWaitForWindowExposed(&threaded));
        threaded.submitSpectrumLinear(0, framesBins(c, 0), kWindowEnb, kDbmOffset);
        QVERIFY(waitIdle(threaded));
        threaded.tickWaterfallForTest();
        QVERIFY2(rowHash(threaded, 0) == expected[0],
                 qPrintable(QStringLiteral("frame 0's row differs; levels %1..%2 not %3..%4")
                                .arg(double(threaded.effectiveWaterfallLevelsForTest().first), 0, 'g', 9)
                                .arg(double(threaded.effectiveWaterfallLevelsForTest().second), 0, 'g', 9)
                                .arg(double(expectedLevels[0].first), 0, 'g', 9)
                                .arg(double(expectedLevels[0].second), 0, 'g', 9)));

        // The stall: the screen thread does not return to its event loop
        // while the frames and ticks of about a second are posted to it.
        SpectrumWidget* target = &threaded;
        // The levels each threaded tick wrote its row with, in tick order
        // (only the poster's ticks; filled on this thread).
        std::vector<std::pair<float, float>> drawnLevels;
        std::vector<std::pair<float, float>>* levelsOut = &drawnLevels;
        std::thread poster([target, &c, levelsOut] {
            for (int f = 1; f <= kStallFrames; ++f) {
                const QVector<float> bins = framesBins(c, f);
                QMetaObject::invokeMethod(target, [target, bins] {
                    target->submitSpectrumLinear(0, bins, kWindowEnb, kDbmOffset);
                }, Qt::QueuedConnection);
                QMetaObject::invokeMethod(target, [target, levelsOut] {
                    target->tickWaterfallForTest();
                    levelsOut->push_back(target->effectiveWaterfallLevelsForTest());
                }, Qt::QueuedConnection);
                std::this_thread::sleep_for(std::chrono::milliseconds(kRowPeriodMs));
            }
        });
        poster.join();
        // The stall ends: what queued meanwhile runs, in its order.
        QCoreApplication::processEvents();
        QVERIFY(QTest::qWaitFor([&threaded] {
            return threaded.localReductionIdleForTest()
                && threaded.deferredWaterfallTicksForTest() == 0;
        }, 10'000));

        // The newest row is the last frame's; each older row the frame
        // before, back to the row from before the stall.
        // Which frame each row is (-1: none), newest first, for the message.
        QStringList drawn;
        for (int age = 0; age <= kStallFrames + 2; ++age) {
            const auto at = std::find(expected.cbegin(), expected.cend(), rowHash(threaded, age));
            drawn << QString::number(at == expected.cend() ? -1 : int(at - expected.cbegin()));
        }
        QString drawnRows = drawn.join(QLatin1Char(' '));
        // How each wrong row differs from the frame it should be: pixels
        // that differ, the first one, and the levels at each tick.
        QStringList detail;
        for (int age = 0; age <= kStallFrames; ++age) {
            const int frame = kStallFrames - age;
            const QVector<QRgb> got = rowPixels(threaded, age);
            const QVector<QRgb>& want = expectedPixels[static_cast<std::size_t>(frame)];
            if (got == want) { continue; }
            int differ = 0;
            int first = -1;
            for (int x = 0; x < std::min(got.size(), want.size()); ++x) {
                if (got[x] != want[x]) {
                    ++differ;
                    if (first < 0) { first = x; }
                }
            }
            const auto& e = expectedLevels[static_cast<std::size_t>(frame)];
            const QString tickLevels = (frame >= 1 && frame - 1 < int(drawnLevels.size()))
                ? QStringLiteral("%1..%2").arg(double(drawnLevels[std::size_t(frame - 1)].first), 0, 'g', 9)
                      .arg(double(drawnLevels[std::size_t(frame - 1)].second), 0, 'g', 9)
                : QStringLiteral("?");
            detail << QStringLiteral("frame %1: %2 of %3 pixels differ, first x %4 (%5 not %6); levels %7 not %8..%9")
                          .arg(frame).arg(differ).arg(want.size()).arg(first)
                          .arg(first >= 0 ? got[first] : 0u, 8, 16, QLatin1Char('0'))
                          .arg(first >= 0 ? want[first] : 0u, 8, 16, QLatin1Char('0'))
                          .arg(tickLevels).arg(double(e.first), 0, 'g', 9).arg(double(e.second), 0, 'g', 9);
        }
        if (!detail.isEmpty()) {
            drawnRows += QStringLiteral("; ") + detail.join(QStringLiteral("; "));
        }
        QSet<quint64> distinct;
        for (int age = 0; age <= kStallFrames; ++age) {
            const quint64 h = rowHash(threaded, age);
            distinct.insert(h);
            QVERIFY2(h == expected[static_cast<std::size_t>(kStallFrames - age)],
                     qPrintable(QStringLiteral("row %1 rows old is not frame %2; rows, newest first: %3")
                                    .arg(age).arg(kStallFrames - age).arg(drawnRows)));
        }
        QCOMPARE(distinct.size(), kStallFrames + 1);
    }

    // The pan's reduction runs on its own thread, not the screen thread,
    // and the rows are drawn back on the screen thread.
    void theReductionRunsOffTheScreenThread()
    {
        qint64 clock = 1'000'000;
        PanCase c;
        SpectrumWidget w;
        configure(w, c, &clock);
        QThread* drawnOn = nullptr;
        connect(&w, &SpectrumWidget::spectrumFrameRendered, &w, [&] {
            drawnOn = QThread::currentThread();
        });
        QCOMPARE(w.reductionThreadForTest(), static_cast<QThread*>(nullptr));
        w.submitSpectrumLinear(0, framesBins(c, 0), kWindowEnb, kDbmOffset);
        // Nothing is drawn in the call: the frame went to the thread.
        QVERIFY(!w.localReductionIdleForTest());
        QCOMPARE(drawnOn, static_cast<QThread*>(nullptr));
        QThread* thread = w.reductionThreadForTest();
        QVERIFY(thread != nullptr);
        QVERIFY(thread != QThread::currentThread());
        QVERIFY(thread->isRunning());
        QVERIFY(waitIdle(w));
        QCOMPARE(drawnOn, QThread::currentThread());
        QVERIFY(!w.renderedPixels().isEmpty());
    }
};

QTEST_MAIN(TstSpectrumReductionThread)
#include "tst_spectrum_reduction_thread.moc"
