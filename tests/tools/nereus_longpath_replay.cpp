// no-port-check: NereusSDR-original. Offline LongPath GUI timing probe.
// Modification history (NereusSDR):
//   2026-12-16 - Exercise Roundtable tuning and mixer continuity offline.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-14 - J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include "gui/widgets/LongPathTrace.h"
#include "gui/widgets/BandwidthFilterPane.h"
#include "gui/WindowUpdatePacer.h"
#include "gui/RemoteDisplayPresenter.h"
#include "gui/NativeOverlay.h"
#include "gui/containers/MeterViewport.h"
#include <QScrollArea>
#include "gui/SpectrumWidget.h"
#include "core/session/media/SpectrumEndpoint.h"
#include "core/audio/MasterMixer.h"
#include "core/roundtable/RoundtableState.h"
#include "core/session/IStationLink.h"
#include "gui/roundtable/RoundtablePanel.h"
#include "models/RoundtableModel.h"

#include <QApplication>
#include <QBuffer>
#include <QCommandLineParser>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#ifdef NEREUS_METER_GPU
#include <QRhiWidget>
#endif
#include <algorithm>
#include <array>
#include <numbers>
#include <optional>

using namespace NereusSDR;
using LongPathTrace::Frame;

namespace {
constexpr double kCentreHz = 7200000;
constexpr int kFps = 30;
constexpr int kUsPerSecond = 1000000;
constexpr int kStallUs = 100000;

QVector<Frame> synthetic()
{
    QVector<Frame> result;
    for (int i = 0; i < 10 * kFps; ++i) {
        Frame f{i * kUsPerSecond / kFps, 10000, -3000, -100, {}};
        for (int j = 0; j < 511; ++j) {
            const double x = (j - 180 - 90 * std::sin(.08 * i)) / 10;
            f.bins.append(float(-115 + 45 * std::exp(-x * x) + 4 * std::sin(i + j * .7)));
        }
        result.append(std::move(f));
    }
    return result;
}

QJsonObject distribution(QVector<qint64> samples)
{
    if (samples.isEmpty()) { return {}; }
    std::sort(samples.begin(), samples.end());
    return {{"count", samples.size()}, {"p95Ms", samples[(samples.size() * 95 - 1) / 100] / 1000.},
            {"maxMs", samples.last() / 1000.},
            {"over100ms", samples.end() - std::upper_bound(samples.begin(), samples.end(), kStallUs)}};
}

QJsonObject gaps(const QVector<qint64>& times)
{
    QVector<qint64> deltas;
    for (qsizetype i = 1; i < times.size(); ++i) { deltas.append(times[i] - times[i - 1]); }
    return distribution(deltas);
}

// A second real Qt widget in the same top-level window. Synthetic
// main spectrum frames are independent of the recorded slice-A trace.
class PanLoad {
public:
    explicit PanLoad(QWidget* parent) : m_pan(parent)
    {
        m_pan.resize(800, 580);
        m_pan.setSampleRate(192000);
        m_pan.setDdcCenterFrequency(kCentreHz);
        m_pan.setDisplayWindowPreservingHistory(kCentreHz, 48000);
        m_pan.setDisplayFps(60);
        SpectrumEndpointContext context;
        context.codec = {43, 1, -180.f, 0.f, 800, 800, 0};
        context.exactCentreHz = kCentreHz;
        context.exactSpanHz = 48000;
        context.targetFps = 60;
        context.framesPerLine = 1;
        m_pan.setRemoteSpectrumContext(context, kCentreHz, 192000, 4096);
        m_frame.context = context.codec;
        m_frame.waterfallAdvance = true;
        m_frame.traceDbm.fill(-120.f, 800);
    }
    bool deliver()
    {
        ++m_frame.encoderSequence;
        m_frame.traceDbm.fill(-120.f);
        m_frame.traceDbm[m_frame.encoderSequence % 800] = -60.f;
        m_frame.waterfallDbm = m_frame.traceDbm;
        return m_pan.updateRemoteSpectrum(m_frame);
    }
private:
    SpectrumWidget m_pan;
    DisplayCodecFrame m_frame;
};

class Probe final : public QObject {
public:
    explicit Probe(BandwidthFilterPane& pane) : m_pane(pane)
    {
#ifdef NEREUS_METER_GPU
        if (auto* surface = pane.gpuSurfaceForTest()) {
            connect(surface, &QRhiWidget::frameSubmitted, this, [this] { observe(); });
            return;
        }
#endif
        pane.installEventFilter(this);
    }
    QElapsedTimer start() { m_clock.start(); return m_clock; }
    qint64 now() const { return m_clock.nsecsElapsed() / 1000; }
    QVector<qint64> paints;
    QVector<qint64> changes;
private:
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type() == QEvent::Paint) { observe(); }
        return false;
    }
    void observe()
    {
        if (!m_clock.isValid() || m_pane.displayedTraceForTest().isEmpty()) { return; }
        paints.append(now());
        if (m_previous != m_pane.displayedTraceForTest()) {
            changes.append(paints.last());
            m_previous = m_pane.displayedTraceForTest();
        }
    }
    BandwidthFilterPane& m_pane;
    QElapsedTimer m_clock;
    QVector<float> m_previous;
};

QJsonArray timestamps(const QVector<qint64>& times)
{
    QJsonArray values;
    for (qint64 t : times) { values.append(t); }
    return values;
}

// Use the same station seam as tst_roundtable_panel. Every read resolves
// locally to a preloaded frequency view, even when the GUI falls behind.
class OfflineLink final : public IStationLink {
public:
    CommandOutcome requestAddSlice(const QString&) override { return {}; }
    CommandOutcome requestAddSliceOnPan(const QString&) override { return {}; }
    CommandOutcome requestRemoveSlice(int) override { return {}; }
    CommandOutcome requestActiveSlice(int) override { return {}; }
    CommandOutcome requestSliceSampleRate(int, int) override { return {}; }
    bool roundtableAvailable() const override { return true; }
    bool roundtableFrequencyAvailable() const override { return true; }
    CommandOutcome requestRoundtableReadAt(qint64, const QString&) override { return {true, {}}; }
    CommandOutcome requestRoundtableUnreadAt(qint64, const QString&) override { return {true, {}}; }
};

// The GUI republishes an already streaming slice on every step. Keep the
// mixer's initial fade intact, completing it before the first measured block.
class ToneProbe final : public QThread {
public:
    ToneProbe()
    {
        m_mixer.setSliceGain(0, 1.f, 0.f);
        announce();
        // Cover the longest allowed capture plus time to settle.
        constexpr int kCapacity = (LongPathTrace::kMaxTimeUs + 10 * kUsPerSecond) / kPeriodUs;
        completions.reserve(kCapacity);
        errors.reserve(kCapacity);
        mix();
        mix();
    }
    void announce() { m_mixer.setSliceStreaming(0, true); }
    void begin(QElapsedTimer clock)
    {
        m_clock = clock;
        start();
    }
    void finish()
    {
        requestInterruption();
        wait();
    }

    // Read only after finish().
    QVector<qint64> completions;
    QVector<qint64> errors;
    int missedDeadlines = 0;
    int shortBlocks = 0;
    int badSamples = 0;

private:
    static constexpr int kRate = 48000;
    static constexpr int kFrames = 240;
    static constexpr int kPeriodUs = kFrames * kUsPerSecond / kRate;
    MasterMixer m_mixer;
    QElapsedTimer m_clock;
    std::array<float, 2 * kFrames> m_input{}, m_output{};
    int m_phase = 0;

    int mix()
    {
        // 997 Hz, continuous across blocks. Quadrature makes a fade
        // visible in at least one channel even at a zero crossing.
        for (int i = 0; i < kFrames; ++i) {
            const double angle = 2 * std::numbers::pi * m_phase / kRate;
            m_input[2 * i] = float(.25 * std::cos(angle));
            m_input[2 * i + 1] = float(.25 * std::sin(angle));
            m_phase = (m_phase + 997) % kRate;
        }
        m_mixer.accumulate(0, m_input.data(), kFrames);
        return m_mixer.tryDrain(m_output.data(), kFrames);
    }

    void run() override
    {
        for (qint64 due = 0; !isInterruptionRequested(); due += kPeriodUs) {
            const qint64 delay = due - m_clock.nsecsElapsed() / 1000;
            if (delay > 0) { usleep(static_cast<unsigned long>(delay)); }
            const int frames = mix();
            completions.append(m_clock.nsecsElapsed() / 1000);
            if (completions.last() > due + kPeriodUs) { ++missedDeadlines; }
            if (frames != kFrames) {
                ++shortBlocks;
                errors.append(completions.last());
                continue;
            }
            const int before = badSamples;
            for (int i = 0; i < 2 * frames; ++i) {
                if (!std::isfinite(m_output[i]) || std::abs(m_output[i] - m_input[i]) > 1.e-5f) {
                    ++badSamples;
                }
            }
            if (badSamples != before) { errors.append(completions.last()); }
        }
    }
};

class RetuneLoad {
public:
    explicit RetuneLoad(QWidget* parent) : m_panel(&m_model, parent)
    {
        m_model.attachStation(&m_link, &m_state);
        m_state.applyStationValue("linkState", static_cast<int>(RoundtableModel::LinkState::Live));
        m_model.applyRooms({{"frequencyVersion", 1}, {"rooms", QJsonArray{}}});
        const qint64 now = RoundtableModel::nowMs();
        const QJsonObject who{{"ref", "a"}, {"callsign", "W4ABC"}, {"nth", 1}};
        for (int i = 0; i < kContexts; ++i) {
            const qint64 hz = frequency(i);
            QJsonArray earlier;
            for (int j = 0; j < kTurns; ++j) {
                const qint64 end = now - (j + 1) * 60000;
                earlier.append(QJsonObject{{"id", hz + j}, {"kind", "talking"}, {"talkers", QJsonArray{who}},
                                           {"start", end - 30000}, {"end", end}, {"names", QJsonArray{}}});
            }
            QJsonObject message = who;
            message.insert("id", i + 1);
            message.insert("t", now - 60000 + i);
            message.insert("state", "shown");
            message.insert("text", QStringLiteral("Good copy at %1 Hz").arg(hz));
            m_model.applyRoom({{"type", "room"}, {"view", "frequency"}, {"family", "lsb"}, {"hz", hz},
                               {"id", QStringLiteral("lsb-%1").arg(hz)}, {"members", QJsonArray{who}},
                               {"earlier", earlier}, {"messages", QJsonArray{message}}});
        }
        m_panel.followSlice(0);
        m_panel.setSliceContext(kCentreHz, QStringLiteral("lsb"));
        m_earlier = m_panel.findChild<QWidget*>(QStringLiteral("roundtableEarlier"));
    }

    static qint64 frequency(qsizetype index) { return kCentreHz + (index % kContexts) * 100; }
    void place(int x, int height) { m_panel.setGeometry(x, 0, 340, height); }
    void step(qint64 hz)
    {
        m_hz = hz;
        audio.announce();
        m_panel.setSliceContext(hz, QStringLiteral("lsb"));
        if (m_earlier && m_earlier->isHidden()) { ++m_deferred; }
        if (m_panel.roomId() != RoundtableModel::frequencyContextId(hz, QStringLiteral("lsb"))
            || m_model.readingRoomId() != m_panel.roomId()) { ++m_wrongRooms; }
    }

    bool report(QJsonObject& result, bool timeline) const
    {
        QSet<qint64> turns;
        for (QFrame* row : m_panel.findChildren<QFrame*>(QStringLiteral("roundtableTurnRow"))) {
            const qint64 id = row->property("turnId").toLongLong();
            if (row->isVisibleTo(&m_panel) && id >= m_hz && id < m_hz + kTurns) { turns.insert(id); }
        }
        result.insert("retune", QJsonObject{{"steps", costs.size()}, {"stepCost", distribution(costs)},
                                            {"wrongRooms", m_wrongRooms}, {"deferredSteps", m_deferred},
                                            {"finalTurns", turns.size()}, {"finalHz", m_hz}});
        result.insert("audio", QJsonObject{{"blocks", audio.completions.size()}, {"gaps", gaps(audio.completions)},
                                           {"missedDeadlines", audio.missedDeadlines}, {"shortBlocks", audio.shortBlocks},
                                           {"badSamples", audio.badSamples}, {"badBlocks", audio.errors.size()}});
        if (timeline) {
            result.insert("stepCostUs", timestamps(costs));
            result.insert("audioUs", timestamps(audio.completions));
            result.insert("badAudioUs", timestamps(audio.errors));
        }
        return m_wrongRooms == 0 && turns.size() == kTurns && !audio.completions.isEmpty()
               && audio.errors.isEmpty();
    }

    ToneProbe audio;
    QVector<qint64> costs;
private:
    static constexpr int kContexts = 20;
    static constexpr int kTurns = 12;
    OfflineLink m_link;
    RoundtableState m_state;
    RoundtableModel m_model;
    RoundtablePanel m_panel;
    QWidget* m_earlier = nullptr;
    qint64 m_hz = 0;
    int m_wrongRooms = 0;
    int m_deferred = 0;
};
} // namespace

int main(int argc, char** argv)
{
    QTemporaryDir home;
    if (!home.isValid()) { return 2; }
    for (const char* key : {"NEREUS_TEST_HOME", "HOME", "CFFIXED_USER_HOME", "XDG_CONFIG_HOME"}) {
        qputenv(key, home.path().toUtf8());
    }
    QStandardPaths::setTestModeEnabled(true);
    qunsetenv("NEREUS_CAPTURE_QUEUE");
    qunsetenv("NEREUS_CAPTURE_LONGPATH");
#ifdef Q_OS_MAC
    // Match main.cpp before creating any native Metal views.
    QCoreApplication::setAttribute(Qt::AA_DontCreateNativeWidgetSiblings);
#endif
    QApplication app(argc, argv);
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({"input", "LPT1 pane or LPT2 queue recording (default is a synthetic ten-second sweep)", "file"});
    parser.addOption({"busy", "Also hold the replay GUI during recorded owner waits of at least 35 ms"});
    parser.addOption({"ingress", "Bypass captured GUI waits, keeping arrival times and presentation deadlines"});
    parser.addOption({"regular", "Retime the same bins at 30 fps"});
    parser.addOption({"pan", "Also drive the main spectrum at 60 fps"});
    parser.addOption({"dock", "Use the desktop dock viewport and native pane policy"});
    parser.addOption({"paced", "Enable the desktop window repaint pacer"});
    parser.addOption({"retune", "Step RX A and Roundtable at each presentation and check a continuous mixer tone"});
    parser.addOption({"stall", "Inject a 150 ms GUI stall after one second"});
    parser.addOption({"timeline", "Include raw timestamps in microseconds"});
    parser.process(app);
    QVector<Frame> frames;
    if (parser.isSet("input")) {
        QFile file(parser.value("input"));
        if (file.open(QIODevice::ReadOnly)) { frames = LongPathTrace::read(file); }
        if (frames.isEmpty()) { fprintf(stderr, "Invalid or unreadable LongPath capture (expected LPT1 or LPT2)\n"); return 2; }
    } else {
        frames = synthetic();
    }
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    LongPathTrace::write(buffer, frames);
    const QByteArray hash = QCryptographicHash::hash(buffer.data(), QCryptographicHash::Sha256).toHex();
    const bool queue = frames.first().ownerUs >= 0;
    const bool regular = parser.isSet("regular");
    const bool ingress = parser.isSet("ingress");
    const bool busy = parser.isSet("busy");
    if (busy && (!queue || regular || ingress)) {
        fprintf(stderr, "--busy requires the original queue schedule\n");
        return 2;
    }
    if (ingress && (!queue || regular)) {
        fprintf(stderr, "--ingress needs a queue recording and its original timestamps\n");
        return 2;
    }
    QVector<qint64> scheduled, delivered, late, arrivals, waits, deadlines, presented;
    for (const auto& f : frames) {
        const qint64 ideal = scheduled.size() * kUsPerSecond / kFps;
        const qint64 arrival = regular ? ideal : f.us;
        const qint64 dispatch = queue && !regular && !ingress ? f.ownerUs : arrival;
        scheduled.append(dispatch);
        arrivals.append(arrival);
        waits.append(dispatch - arrival);
        deadlines.append(queue && !regular ? f.dueUs : arrival);
    }
    RemoteDisplayPresenter presenter;
    // Only relative due times are needed. Shift to positive producer
    // timestamps, then undo this shift with a fixed synthetic clock map.
    constexpr qint64 kMapNs = -LongPathTrace::kMaxTimeUs * 1000;

    QWidget window(nullptr, Qt::Window | Qt::WindowDoesNotAcceptFocus);
    window.setAttribute(Qt::WA_ShowWithoutActivating);
    window.setWindowTitle("LongPath replay (offline)");
    std::optional<WindowUpdatePacer> pacer;
    if (parser.isSet("paced")) { pacer.emplace(&window); }
    std::optional<QScrollArea> dock;
    std::optional<QWidget> body;
    if (parser.isSet("dock")) {
        dock.emplace(&window);
        dock->setFrameShape(QFrame::NoFrame);
        dock->setWidgetResizable(true);
        body.emplace();
        dock->setWidget(&*body);
    }
    BandwidthFilterPane pane(body ? &*body : &window);
    if (dock) {
#ifdef NEREUS_METER_GPU
        stackAboveNativeViews(&pane);
        prepareMeterViewport(&*dock);
#endif
    }
    std::optional<PanLoad> pan;
    if (parser.isSet("pan")) { pan.emplace(&window); }
    pane.resize(320, 112);
    QWidget* host = dock ? static_cast<QWidget*>(&*dock) : &pane;
    host->setGeometry(0, pan ? 580 : 0, pane.width(), pane.height());
    window.resize(pan ? 800 : pane.width(), host->geometry().bottom() + 1);
    std::optional<RetuneLoad> retune;
    if (parser.isSet("retune")) {
        retune.emplace(&window);
        const int height = std::max(window.height(), 580);
        retune->place(window.width(), height);
        window.resize(window.width() + 340, height);
    }
    pane.setSourceSlice(0);
    pane.setLabel("RX A");
    pane.setVfoFrequency(kCentreHz);
    pane.setHasFrequency(true);
    Probe probe(pane);
    QTimer timer;
    timer.setSingleShot(true);
    timer.setTimerType(Qt::PreciseTimer);
    bool inject = parser.isSet("stall");
    int panFrames = 0;
    qsizetype block = 0;
    // A delivery delay alone leaves the animation timer free to run. Model
    // the alternative where the GUI is blocked for the observed wait.
    // Overlapping waits share a single interval. Never add the waits.
    constexpr qint64 kBlockThresholdUs = 35000;
    const auto skipShortWaits = [&] {
        while (block < frames.size() && waits[block] < kBlockThresholdUs) { ++block; }
    };
    if (busy) { skipShortWaits(); }
    QObject::connect(&timer, &QTimer::timeout, &app, [&] {
        // Absolute deadlines. A late wake drains all due inputs in order.
        if (busy && block < frames.size() && arrivals[block] <= probe.now()) {
            qint64 until = scheduled[block++];
            skipShortWaits();
            while (block < frames.size() && arrivals[block] <= until) {
                until = std::max(until, scheduled[block++]);
                skipShortWaits();
            }
            const auto remaining = until - probe.now();
            if (remaining > 0) { QThread::usleep(static_cast<unsigned long>(remaining)); }
        }
        const qint64 now = probe.now();
        if (inject && now >= kUsPerSecond) {
            inject = false;
            QThread::msleep(150);
        }
        if (pan && now >= qint64(panFrames) * kUsPerSecond / 60) {
            if (!pan->deliver()) { app.exit(3); return; }
            ++panFrames;
        }
        while (delivered.size() < frames.size() && scheduled[delivered.size()] <= now) {
            const auto i = delivered.size();
            const auto& frame = frames[i];
            delivered.append(probe.now());
            late.append(delivered.last() - scheduled[i]);
            DisplayCodecFrame decoded;
            decoded.encoderSequence = quint32(i);
            decoded.producerTimestamp = quint64(deadlines[i] * 1000 - kMapNs);
            decoded.traceDbm = frame.bins;
            decoded.waterfallAdvance = false;
            presenter.push(decoded, retune ? RetuneLoad::frequency(i + 1) : kCentreHz, frame.span);
        }
        const qint64 ready = probe.now() * 1000;
        for (const auto& item : presenter.takeDue(ready, kMapNs)) {
            const auto& frame = frames.at(item.frame.encoderSequence);
            presented.append(probe.now());
            if (retune) {
                pane.setVfoFrequency(item.centreHz);
                retune->step(qRound64(item.centreHz));
                retune->costs.append(probe.now() - presented.last());
            }
            // Match the 10 kHz RX dock view inside the 20 kHz mini feed.
            constexpr int kDockSpanHz = 10000;
            pane.setSpan(queue ? std::min(kDockSpanHz, int(frame.span)) : frame.span);
            pane.setFilter(frame.low, frame.high);
            pane.setMiniTrace(item.frame.traceDbm, item.centreHz, frame.span);
            if (!pane.hasMiniTrace()) { app.exit(4); return; }
        }
        const auto due = presenter.nextDueNs(ready, kMapNs);
        if (delivered.size() == frames.size() && !due) {
            // Allow the panel's 200 ms tuning quiet timer to restore history.
            QTimer::singleShot(retune ? 350 : 160, &app, &QApplication::quit);
            return;
        }
        qint64 next = delivered.size() < frames.size() ? scheduled[delivered.size()] : *due / 1000;
        if (due) { next = std::min(next, *due / 1000); }
        if (busy && block < frames.size()) { next = std::min(next, arrivals[block]); }
        if (pan) { next = std::min(next, qint64(panFrames) * kUsPerSecond / 60); }
        timer.start(int(std::max<qint64>(0, next - probe.now() + 999) / 1000));
    });
    window.show();
    QTimer::singleShot(500, &app, [&] {
        const QElapsedTimer clock = probe.start();
        if (retune) { retune->audio.begin(clock); }
        timer.start(0);
    });
    const int status = app.exec();
    if (retune) { retune->audio.finish(); }
    if (status || delivered.size() != frames.size() || presented.size() != frames.size()
        || probe.paints.isEmpty()) {
        fprintf(stderr, "Incomplete replay, status %d, frames %lld, delivered %lld, presented %lld, draws %lld\n",
                status, static_cast<long long>(frames.size()), static_cast<long long>(delivered.size()),
                static_cast<long long>(presented.size()), static_cast<long long>(probe.paints.size()));
        return status ? status : 5;
    }
    // An occluded Metal surface can stop submitting while the timer still
    // drains every frame. A short prefix must never pass for a smooth run.
    if (probe.paints.last() < presented.last()) {
        fprintf(stderr, "No draw after the last delivery. Keep the replay window visible.\n");
        return 6;
    }
    QJsonObject result{
        {"sha256", QString::fromLatin1(hash)}, {"frames", frames.size()}, {"panFrames", panFrames},
        {"dock", bool(dock)}, {"paced", bool(pacer)}, {"regular", parser.isSet("regular")}, {"stall", parser.isSet("stall")},
        {"gpu", pane.drawsOnGpuForTest()}, {"inputGaps", gaps(arrivals)},
        {"queue", queue}, {"busy", busy}, {"ingress", ingress}, {"ownerWait", distribution(waits)},
        {"presentationGaps", gaps(presented)}, {"points", pane.traceForTest().size()}, {"deliveryGaps", gaps(delivered)},
        {"wakeLateness", distribution(late)}, {"drawGaps", gaps(probe.paints)},
        {"motionGaps", gaps(probe.changes)}, {"firstDrawMs", probe.paints.first() / 1000.}};
    if (parser.isSet("timeline")) {
        result.insert("inputUs", timestamps(arrivals));
        result.insert("scheduledUs", timestamps(scheduled));
        result.insert("dueUs", timestamps(deadlines));
        result.insert("presentedUs", timestamps(presented));
        result.insert("deliveryUs", timestamps(delivered));
        result.insert("drawUs", timestamps(probe.paints));
        result.insert("motionUs", timestamps(probe.changes));
    }
    const bool passed = !retune || retune->report(result, parser.isSet("timeline"));
    puts(QJsonDocument(result).toJson(QJsonDocument::Compact).constData());
    if (!passed) {
        fprintf(stderr, "Retune context, final history or mixer continuity check failed. See JSON counters.\n");
        return 7;
    }
    return 0;
}
