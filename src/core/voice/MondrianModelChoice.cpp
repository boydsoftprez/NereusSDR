// no-port-check: NereusSDR-original. See MondrianModelChoice.h.
// =================================================================
// src/core/voice/MondrianModelChoice.cpp  (NereusSDR)
// =================================================================
//
// Modification history (NereusSDR):
//   2026-12-31  J.J. Boyd (KG4VCF)  Created (R-DV-17). AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#include "core/voice/MondrianModelChoice.h"

#include "core/AppSettings.h"
#include "core/ModelPaths.h"
#include "core/voice/MondrianTimingClip.h"
#include "core/voice/VoiceCodec.h"

#include <QLoggingCategory>
#include <QMetaObject>
#include <QThread>

#include <algorithm>
#include <iterator>
#include <utility>

#if defined(Q_OS_WIN)
#include <windows.h>
#elif defined(Q_OS_MAC)
#include <pthread.h>
#include <time.h>
#elif defined(Q_OS_LINUX)
#include <sys/resource.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#endif

namespace NereusSDR {

namespace {

Q_LOGGING_CATEGORY(lcMondrianModel, "nereus.mondrianmodel")

constexpr double kMostShareForFull = 0.5;

// SettingsScope.cpp keeps both keys the Core's own.
const QString kModelKey = QStringLiteral("MondrianModel");
const QString kVersionKey = QStringLiteral("MondrianModelVersion");
const QString kFull = QStringLiteral("Full");
const QString kLite = QStringLiteral("Lite");

// The library puts up to about 90 kB on the stack in one call; the same room
// as NeuralVoiceChannel's threads have.
constexpr unsigned kThreadStackBytes = 2u * 1024u * 1024u;

// Windows counts a thread's time in steps of about 15.6 ms. The clip is
// repeated until the total is far above one, so that a step is 3% at most.
constexpr double kLeastSeconds = 0.5;
constexpr int kMostPasses = 10;
// Less speech than this from the clip, which gives 2.61 s, means that the
// receiver did not follow the signal, and its time then says nothing.
constexpr double kLeastSpeechSeconds = 2.0;

std::optional<double> threadSeconds()
{
#if defined(Q_OS_WIN)
    FILETIME created;
    FILETIME ended;
    FILETIME kernel;
    FILETIME user;
    if (GetThreadTimes(GetCurrentThread(), &created, &ended, &kernel, &user) == 0) {
        return std::nullopt;
    }
    const auto seconds = [](const FILETIME& time) {
        ULARGE_INTEGER ticks;  // of 100 ns
        ticks.LowPart = time.dwLowDateTime;
        ticks.HighPart = time.dwHighDateTime;
        return double(ticks.QuadPart) * 1e-7;
    };
    return seconds(kernel) + seconds(user);
#elif defined(Q_OS_MAC) || defined(Q_OS_LINUX)
    timespec time{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time) != 0) {
        return std::nullopt;
    }
    return double(time.tv_sec) + double(time.tv_nsec) * 1e-9;
#else
    return std::nullopt;
#endif
}

// Behind everything a listener would notice. On Windows start() does it. When
// it fails, the measurement is as good, so nothing is reported.
void lowerOwnPriority()
{
#if defined(Q_OS_MAC)
    // Not utility or background: those can be put on the slow cores, where the
    // time would be several times what the receiver takes in use, and a fast
    // Mac would get the small model. This is the last of the ordinary class.
    (void)pthread_set_qos_class_self_np(QOS_CLASS_DEFAULT, QOS_MIN_RELATIVE_PRIORITY);
#elif defined(Q_OS_LINUX)
    // Linux has a nice value for each thread; QThread's priorities do nothing
    // there.
    constexpr int kNice = 10;
    (void)setpriority(PRIO_PROCESS, id_t(syscall(SYS_gettid)), kNice);
#endif
}

}  // namespace

MondrianModelChoice::Sources MondrianModelChoice::realSources()
{
    return {&ModelPaths::mondrianBin, &ModelPaths::mondrianLiteBin,
            [](const QString& path) { return VoiceCodec::open(DSPMode::MONDRIAN, path); },
            &threadSeconds};
}

MondrianModelChoice::MondrianModelChoice(AppSettings& settings, QObject* parent)
    : MondrianModelChoice(settings, realSources(), parent)
{
}

MondrianModelChoice::MondrianModelChoice(AppSettings& settings, Sources sources, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
    , m_sources(std::move(sources))
{
}

MondrianModelChoice::~MondrianModelChoice()
{
    m_stop = true;
    if (m_thread) {
        m_thread->wait();
    }
}

MondrianModelChoice::Model MondrianModelChoice::decide(double shareOfCore)
{
    return shareOfCore <= kMostShareForFull ? Model::Full : Model::Lite;
}

std::optional<MondrianModelChoice::Model> MondrianModelChoice::known() const
{
    // The files first: an answer from before one went missing is of no use.
    if (m_sources.litePath().isEmpty()) {
        return Model::Full;
    }
    if (m_sources.fullPath().isEmpty()) {
        return Model::Lite;
    }
    if (m_answer) {
        return m_answer;
    }
    if (m_settings.value(kVersionKey).toString() == QStringLiteral(NEREUSSDR_VERSION)) {
        const QString saved = m_settings.value(kModelKey).toString();
        if (saved == kFull) {
            return Model::Full;
        }
        if (saved == kLite) {
            return Model::Lite;
        }
    }
    return std::nullopt;
}

void MondrianModelChoice::request(std::function<void(Model)> ready)
{
    if (const std::optional<Model> model = known()) {
        ready(*model);
        return;
    }
    m_waiting.push_back(std::move(ready));
    if (!m_thread) {
        start(m_sources.fullPath());
    }
}

void MondrianModelChoice::start(const QString& path)
{
    m_thread.reset(QThread::create([this, path] {
        lowerOwnPriority();
        const Timing timing = measure(m_sources, path, m_stop);
        // The destructor waits for this thread, so the object is still there.
        QMetaObject::invokeMethod(this, [this, timing] { finish(timing); }, Qt::QueuedConnection);
    }));
    m_thread->setObjectName(QStringLiteral("MondrianTiming"));
    m_thread->setStackSize(kThreadStackBytes);
#if defined(Q_OS_WIN)
    m_thread->start(QThread::LowPriority);
#else
    m_thread->start();
#endif
}

MondrianModelChoice::Timing MondrianModelChoice::measure(const Sources& sources,
                                                         const QString& path,
                                                         const std::atomic<bool>& stop)
{
    Timing timing;
    const std::unique_ptr<VoiceCodec> codec = sources.open(path);
    if (!codec) {
        return timing;
    }
    timing.opened = true;

    constexpr float kFullScale = 32768.0f;
    std::vector<float> clip(std::size(kMondrianTimingClip));
    std::transform(std::begin(kMondrianTimingClip), std::end(kMondrianTimingClip), clip.begin(),
                   [](std::int16_t sample) { return float(sample) / kFullScale; });

    // Decodes the clip once and returns the seconds of speech it gave.
    std::vector<float> speech;
    const auto pass = [&] {
        size_t samples = 0;
        codec->resetRx();
        for (size_t at = 0; at < clip.size() && !stop; at += VoiceCodec::kStepModem8k) {
            const size_t n = std::min(clip.size() - at, size_t(VoiceCodec::kStepModem8k));
            codec->decode(clip.data() + at, int(n), speech);
            samples += speech.size();
        }
        return double(samples) / VoiceCodec::kSpeechRate;
    };

    pass();  // the first one also fills caches and brings the clock speed up
    const std::optional<double> before = sources.threadSeconds();
    if (!before) {
        return timing;
    }
    double speechSeconds = 0.0;
    double used = 0.0;
    for (int passes = 0; passes < kMostPasses && used < kLeastSeconds; ++passes) {
        const double got = pass();
        const std::optional<double> now = sources.threadSeconds();
        if (stop || !now || got < kLeastSpeechSeconds) {
            return timing;
        }
        speechSeconds += got;
        used = *now - *before;
    }
    // For each second of speech, not of the clip: the receiver gives nothing
    // for the start of a signal, and in an over it never rests.
    timing.shareOfCore = used / speechSeconds;
    return timing;
}

void MondrianModelChoice::finish(const Timing& timing)
{
    m_thread->wait();  // its last act was to post this
    m_thread.reset();

    Model model = Model::Full;
    if (timing.shareOfCore) {
        model = decide(*timing.shareOfCore);
        m_settings.setValue(kModelKey, model == Model::Full ? kFull : kLite);
        m_settings.setValue(kVersionKey, QStringLiteral(NEREUSSDR_VERSION));
        qCInfo(lcMondrianModel).nospace()
            << "The full MONDRIAN receiver takes " << qRound(*timing.shareOfCore * 1000.0) / 10.0
            << "% of a core here; using the " << (model == Model::Full ? "full" : "small")
            << " model";
    } else if (!timing.opened) {
        model = Model::Lite;
        qCWarning(lcMondrianModel) << "The full MONDRIAN model does not open; using the small one";
    } else {
        qCWarning(lcMondrianModel)
            << "The full MONDRIAN receiver could not be timed; using the full model for now";
    }
    m_answer = model;

    // Last, because one of them may delete this object.
    const std::vector<std::function<void(Model)>> waiting = std::exchange(m_waiting, {});
    for (const std::function<void(Model)>& ready : waiting) {
        ready(model);
    }
}

}  // namespace NereusSDR
