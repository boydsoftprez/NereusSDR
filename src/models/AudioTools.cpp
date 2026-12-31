// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. J.J. Boyd (KG4VCF) with Codex, 2026-12-11.
// Stage order and measurement points follow the vendored RXA.c and TXA.c.
// Guard policy from Joe WD5Y's 5b8117fb2. Operator gains are never rewritten.
// Modification history (NereusSDR):
// 2026-12-31: The transmit levels come through TxChannel::txMeter, which in a
// digital voice mode reads the voice. J.J. Boyd (KG4VCF), AI-assisted via
// Anthropic Claude Code.
// 2026-12-12: Reject invalid RX readings and isolate host checks and trims
// across transmit handoffs. J.J. Boyd (KG4VCF) with OpenAI Codex.
// 2026-12-12: Apply the selected RX EQ when a receiver starts or resumes.
// J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include "AudioTools.h"
#include "RadioModel.h"
#include "SliceModel.h"
#include "TransmitModel.h"
#include "core/AppSettings.h"
#include "core/ParaEqCurve.h"
#include "core/RxChannel.h"
#include "core/WdspEngine.h"
#include "core/TxChannel.h"
#include "core/MoxController.h"
#include <QCoreApplication>
#include <QUuid>
#include "core/TwoToneController.h"
#include "core/wdsp_api.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <cmath>
#include <complex>
#include <algorithm>
#include <limits>
#include "core/mmio/ExternalVariableEngine.h"
#include "core/mmio/MmioEndpoint.h"
#include "core/accessories/WaveNodeUsb.h"

namespace NereusSDR {
namespace {
constexpr int kTx = -1;
constexpr int kSamples = 1024; // WD5Y ParametricEqWidget.cpp:2411 @5b8117fb2
constexpr int kPollMs = 100;
constexpr int kMaxAgeMs = 3 * kPollMs;
// Match the existing WaveNode station panel's source expiry and refresh.
constexpr qint64 kWaveMaxAgeMs = 2000;
constexpr int kWavePollMs = 200;
constexpr int kWaveCacheMs = 4 * kWavePollMs;
// WD5Y WaveNodeApplet.cpp @5b8117fb2, four indexed MMIO sensors.
const QStringList kWaveVariables{QStringLiteral("fwdpwr"), QStringLiteral("refpwr"), QStringLiteral("swr")};
bool checked(const QString& key)
{
    return AppSettings::instance().value(key, QStringLiteral("False")).toString() == QStringLiteral("True");
}
bool voice(DSPMode mode)
{
    return mode == DSPMode::LSB || mode == DSPMode::USB || mode == DSPMode::DSB
        || mode == DSPMode::AM || mode == DSPMode::SAM || mode == DSPMode::FM;
}
bool receiveEqAllowed(const SliceModel& slice)
{
    const auto mode = slice.dspMode();
    const bool audioMode = voice(mode) || mode == DSPMode::CWL || mode == DSPMode::CWU;
    return audioMode && !checked(AudioTools::profileKey(slice.sliceIndex()) + QStringLiteral("/Bypass"));
}

bool validMeasurements(const QJsonArray& values)
{
    // No missing row may become an apparent live reading at the floor.
    return std::all_of(values.cbegin(), values.cend(), [](const QJsonValue& value) {
        return value.isDouble() && std::isfinite(value.toDouble())
            && std::abs(value.toDouble()) <= std::numeric_limits<int>::max() / 2;
    });
}
}
// Live audio overlay (NereusSDR addition): dBFS per bin, 0..Nyquist, from the
// channel's read-only audio tap. The spectrum is drawn behind the curve so the
// operator sees the actual highs and lows while adjusting.
namespace {
constexpr double kSpectrumPi = 3.14159265358979323846;

void fftRadix2(std::vector<std::complex<double>>& a)
{
    const std::size_t n = a.size();
    if (n < 2) { return; }
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) { j ^= bit; }
        j ^= bit;
        if (i < j) { std::swap(a[i], a[j]); }
    }
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2.0 * kSpectrumPi / static_cast<double>(len);
        const std::complex<double> wlen(std::cos(ang), std::sin(ang));
        for (std::size_t i = 0; i < n; i += len) {
            std::complex<double> w(1.0, 0.0);
            for (std::size_t k = 0; k < len / 2; ++k) {
                const std::complex<double> u = a[i + k];
                const std::complex<double> v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}
} // namespace

QVector<float> AudioTools::spectrum(const std::vector<float>& samples)
{
    if (samples.size() < 64) { return {}; }
    constexpr std::size_t kN = kSamples;
    QVector<float> result;
    std::vector<std::complex<double>> buf(kN);
    const std::size_t take = std::min(kN, samples.size());
    const std::size_t offset = samples.size() - take;
    double weight = 0.0;
    for (std::size_t i = 0; i < kN; ++i) {
        const double sample = i < take ? static_cast<double>(samples[offset + i]) : 0.0;
        if (!std::isfinite(sample)) { return {}; }
        const double window = 0.5 - 0.5 * std::cos(2.0 * kSpectrumPi * static_cast<double>(i) /
                                                    static_cast<double>(kN - 1));
        if (i < take) { weight += window; }
        buf[i] = std::complex<double>(sample * window, 0.0);
    }
    fftRadix2(buf);
    const std::size_t bins = kN / 2;
    result.resize(static_cast<int>(bins));
    for (std::size_t i = 0; i < bins; ++i) {
        const double mag = std::abs(buf[i]) * (i == 0 ? 1.0 : 2.0) / weight;
        result[static_cast<int>(i)] =
            static_cast<float>(20.0 * std::log10(mag + 1e-9));
    }

    return result;
}

// Core and desktop share WD5Y's analyser. Only bin magnitudes cross a
// session. No time-domain speech, DSP channel handles or provider addresses.
int AudioTools::waveNodeSensor(const QString& variable)
{
    if (variable.isEmpty() || variable.back() < u'1' || variable.back() > u'4'
        || !kWaveVariables.contains(variable.chopped(1))) {
        return 0;
    }
    return variable.back().digitValue();
}

double AudioTools::waveNodeValue(const MmioEndpoint& source, const QString& variable, qint64* ageMs)
{
    const auto stamp = source.lastUpdate(variable);
    const qint64 age = stamp.isValid() ? stamp.msecsTo(QDateTime::currentDateTimeUtc()) : -1;
    if (ageMs) { *ageMs = age; }
    if (age < 0 || age > kWaveMaxAgeMs) { return -1.0; }
    bool ok = false;
    const double value = source.valueForName(variable).toDouble(&ok);
    const double minimum = variable.startsWith(QStringLiteral("swr")) ? 1.0 : 0.0;
    return ok && std::isfinite(value) && value >= minimum ? value : -1.0;
}

QJsonObject AudioTools::waveNode(int sensor, bool request)
{
    if (sensor < 1 || sensor > 4) { return {}; }
    if (!m_model->ownsLocalDsp()) {
        const qint64 now = m_time.elapsed();
        // Several meters with the same sensor share one station read.
        if (request && now - m_waveRequests.value(sensor, -kWavePollMs) >= kWavePollMs) {
            m_waveRequests[sensor] = now;
            emit remoteRead(-2, sensor);
        }
        const qint64 elapsed = now - m_waveTimes.value(sensor);
        const bool fresh = m_waveTimes.contains(sensor) && elapsed <= kWaveCacheMs;
        auto providers = fresh ? m_wave.value(sensor) : QJsonObject{};
        for (const auto& guid : providers.keys()) {
            auto entry = providers.value(guid).toObject();
            const auto ages = entry.value("ageMs").toObject();
            for (const auto& key : kWaveVariables) {
                if (!entry.contains(key)) { continue; }
                // Older Core versions send only the validated readings. If
                // present, age is measured at the Core. Add transit and cache
                // time conservatively without relying on synchronized clocks.
                const qint64 age = ages.value(key).toInteger(entry.contains("ageMs") ? -1 : 0);
                const double value = entry.value(key).toDouble(-1.0);
                const double minimum = key == QStringLiteral("swr") ? 1.0 : 0.0;
                if (age < 0 || age > kWaveMaxAgeMs - elapsed || !std::isfinite(value) || value < minimum) {
                    entry.insert(key, -1.0);
                }
            }
            if (entry.value("fwdpwr").toDouble(-1.0) < 0) { entry.insert("peakpwr", -1.0); }
            providers.insert(guid, entry);
        }
        // A WaveNode or a replay on this computer needs nothing from the Core.
        if (auto* usb = m_model->findChild<WaveNodeUsb*>()) { usb->addReadings(providers, sensor, true); }
        return providers;
    }
    QJsonObject providers;
    for (auto* source : ExternalVariableEngine::instance().endpoints()) {
        if (!source || source->guid().isNull()) { continue; }
        QJsonObject data;
        QJsonObject ages;
        for (const auto& prefix : kWaveVariables) {
            const QString variable = prefix + QString::number(sensor);
            qint64 age = -1;
            const double value = waveNodeValue(*source, variable, &age);
            if (age < 0) { continue; }
            data.insert(prefix, value);
            ages.insert(prefix, age);
        }
        if (!data.isEmpty()) {
            data.insert("ageMs", ages);
            data.insert("name", source->name());
            providers.insert(source->guid().toString(), data);
        }
    }
    if (auto* usb = m_model->findChild<WaveNodeUsb*>()) { usb->addReadings(providers, sensor, false); }
    return providers;
}
QString AudioTools::snapshot(int channel, int flags, quint64 session, quint64 holderEpoch)
{
    QJsonObject reply;
    if (!m_model->ownsLocalDsp()) { return {}; }
    // A local microphone check belongs to the hosting window. A paired
    // session must not obtain its measurements or a guard reset offer.
    if (channel == kTx && session && checking()) { return QStringLiteral("{}"); }
    if (channel == -2) {
        reply = waveNode(flags);
        reply.remove(WaveNodeUsb::replayId());
    } else {
        const bool spectrum = flags & 1;
        const bool meters = flags & 2;
        requestFrame(channel, spectrum, meters);
        const auto& entry = m_cache[channel];
        if (spectrum && m_time.elapsed() - entry.spectrumTime < kMaxAgeMs && !entry.bins.isEmpty()) {
            reply.insert("bins", entry.bins);
            reply.insert("rate", entry.rate);
            reply.insert("s", entry.spectrumTime);
        }
        if (meters && m_time.elapsed() - entry.meterTime < kMaxAgeMs && !entry.peaks.isEmpty()) {
            reply.insert("peaks", entry.peaks);
            reply.insert("m", entry.meterTime);
        }
        if (channel == kTx && meters) {
            QJsonArray trims;
            for (auto& guard : m_guards) { trims.append(guard.trimDb()); }
            reply.insert("trims", trims);
            // Optional v1 extension. Earlier Cores omit it and earlier clients
            // ignore it. Only the transmit holder can request a TX snapshot.
            const auto now = m_time.elapsed();
            if (session && m_lastFrame >= 0 && now - m_lastFrame <= kMaxAgeMs) {
                constexpr int kMaxOffers = 4;
                if (m_guardOffers.size() >= kMaxOffers) { m_guardOffers.removeFirst(); }
                const QString token = QUuid::createUuid().toString(QUuid::WithoutBraces);
                m_guardOffers.append(GuardOffer{token, now, session, holderEpoch});
                reply.insert("resetToken", token);
            }
        }
    }
    return QString::fromUtf8(QJsonDocument(reply).toJson(QJsonDocument::Compact));
}
bool AudioTools::beginRead(quint32 request, int channel, int flags)
{
    const qint64 now = m_time.elapsed();
    for (auto it = m_pending.begin(); it != m_pending.end();) {
        if (now - it->time > kMaxAgeMs) { it = m_pending.erase(it); continue; }
        if (it->channel == channel && it->flags == flags) { return false; }
        ++it;
    }
    if (m_pending.size() >= 16) { return false; }
    m_pending.insert(request, Pending{channel, flags, now});
    return true;
}
void AudioTools::clearRemote()
{
    finishGuardReset(false);
    m_pending.clear();
    m_cache.clear();
    m_wave.clear();
    m_waveTimes.clear();
    m_waveRequests.clear();
    resetGuards();
}
void AudioTools::acceptRead(quint32 request, const QString& data)
{
    if (!m_pending.contains(request) || m_model->ownsLocalDsp()) { return; }
    const auto pending = m_pending.take(request);
    if (data.size() > 32768 || m_time.elapsed() - pending.time > kMaxAgeMs) { return; }
    const auto obj = QJsonDocument::fromJson(data.toUtf8()).object();
    const int id = pending.channel;
    if (id == -2) {
        m_wave.insert(pending.flags, obj);
        m_waveTimes.insert(pending.flags, pending.time);
        return;
    }
    const int rate = obj.value("rate").toInt();
    auto& previous = m_cache[id];
    QVector<float> bins;
    QVector<double> meters;
    const auto db = obj.value("bins").toArray();
    const auto peaks = obj.value("peaks").toArray();
    const auto trims = obj.value("trims").toArray();
    if (id == kTx && (pending.flags & 2) && trims.size() == 4 && validMeasurements(trims)
        && pending.time >= m_guardReportTime) {
        m_guardReportTime = pending.time;
        const QString token = obj.value("resetToken").toString();
        m_remoteOffer = QUuid(token).isNull() ? GuardOffer{} : GuardOffer{token, pending.time};
        for (int i = 0; i < 4; ++i) { m_guards[i].adoptTrimDb(trims[i].toDouble(), m_time.elapsed()); }
        emit guardChanged();
    }
    const auto stamp = obj.value("s").toInteger(-1);
    if ((pending.flags & 1) && db.size() == kSamples / 2 && rate > 0 && stamp > previous.spectrumTime
        && validMeasurements(db)) {
        for (const auto& val : db) { bins.append(float(val.toDouble(-180.0))); }
        previous.spectrumTime = stamp;
    }
    const auto measured = obj.value("m").toInteger(-1);
    if ((pending.flags & 2) && peaks.size() == (id == kTx ? 6 : 5) && measured > previous.meterTime
        && validMeasurements(peaks)) {
        for (const auto& val : peaks) { meters.append(val.toDouble(-240.0)); }
        previous.meterTime = measured;
    }
    if (!bins.isEmpty() || !meters.isEmpty()) { emit audioFrame(id, bins, rate, meters); }
}

QString AudioTools::profileKey(int id)
{
    return id < 0 ? QStringLiteral("AudioTools/RxEq/Default") : QStringLiteral("AudioTools/RxEq/Slice%1").arg(id);
}
QString AudioTools::guardKey(int index)
{
    static constexpr const char* keys[] = {"Drive", "Eq", "Cfc", "Compressor"};
    return QStringLiteral("AudioTools/Guard/") + QLatin1String(keys[index]);
}
bool AudioTools::overridden(int id)
{
    return id >= 0 && checked(profileKey(id) + QStringLiteral("/Override"));
}
QString AudioTools::selectedProfile(int id)
{
    return profileKey(overridden(id) ? id : -1);
}
bool AudioTools::receiveEqActive(const SliceModel& slice)
{
    if (!receiveEqAllowed(slice)) { return false; }
    const QString key = selectedProfile(slice.sliceIndex());
    const auto data = AppSettings::instance().value(key).toString().toUtf8();
    return QJsonDocument::fromJson(data).object().value("Enabled").toBool();
}
void AudioTools::inheritReceiveEq(int target, int seed)
{
    if (target < 0 || target == seed) { return; }
    auto& settings = AppSettings::instance();
    const QString source = profileKey(seed);
    const QString destination = profileKey(target);
    const bool independent = overridden(seed);
    const auto copyFlag = [&](const QString& name, bool enabled) {
        const QString key = destination + name;
        if (checked(key) != enabled) {
            settings.setValue(key, enabled ? QStringLiteral("True") : QStringLiteral("False"));
        }
    };
    // Follow the shared default by reference. Copy an explicit override by
    // value, so editing the source later does not also edit its new sibling.
    // Leave dormant profiles intact when turning their override off.
    const bool bypass = seed >= 0 && checked(source + QStringLiteral("/Bypass"));
    if (independent) {
        const auto data = settings.value(source).toString();
        const bool late = checked(source + QStringLiteral("/Late"));
        if (settings.value(destination).toString() != data) { settings.setValue(destination, data); }
        copyFlag(QStringLiteral("/Late"), late);
    }
    copyFlag(QStringLiteral("/Override"), independent);
    copyFlag(QStringLiteral("/Bypass"), bypass);
}

QString AudioTools::encode(const TransmitModel& eq)
{
    const QJsonObject obj{{"Enabled", eq.txEqEnabled()}, {"Graphic", eq.txEqUseLegacy()},
        {"Preamp", eq.txEqPreamp()}, {"Bands", eq.txEqBandsJson()}, {"Frequencies", eq.txEqFreqsJson()},
        {"Curve", eq.txEqParaEqData()}};
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}
void AudioTools::decode(TransmitModel& eq, const QString& value)
{
    const auto obj = QJsonDocument::fromJson(value.toUtf8()).object();
    if (obj.isEmpty()) { eq.setTxEqEnabled(false); return; }
    const auto batch = eq.scopedTxEqProfileUpdate();
    eq.setTxEqUseLegacy(obj.value("Graphic").toBool(true));
    eq.setTxEqPreamp(obj.value("Preamp").toInt());
    eq.setTxEqBandsJson(obj.value("Bands").toString());
    eq.setTxEqFreqsJson(obj.value("Frequencies").toString());
    eq.setTxEqParaEqData(obj.value("Curve").toString());
    eq.setTxEqEnabled(obj.value("Enabled").toBool());
}
AudioTools::AudioTools(RadioModel* model) : QObject(model), m_model(model)
{
    m_time.start();
    if (!model->ownsLocalDsp()) { return; }
    // MOX pauses only its bound receiver. Settings and mode changes can
    // arrive while it is stopped. Recheck that slice when the channel
    // resumes, without reloading the transmit guards or other receivers.
    connect(model->wdspEngine(), &WdspEngine::rxChannelCreated, this, [this](int id) {
        if (auto* rx = m_model->rxChannelForSlice(id)) {
            connect(rx, &RxChannel::activeChanged, this, [this, id, rx](bool active) {
                if (active && m_model->rxChannelForSlice(id) == rx) { apply(m_model->sliceById(id)); }
            });
        }
    });
    m_guardTimer.setInterval(kPollMs);
    connect(&m_guardTimer, &QTimer::timeout, this, [this] {
        if (!m_model->isTransmitting() && !checking()) { return; }
        if (m_lastFrame >= 0 && m_time.elapsed() - m_lastFrame > kMaxAgeMs) { resetGuards(); }
        poll(kTx, false, true, true);
    });
    connect(model, &RadioModel::transmittingChanged, this, [this](bool on) {
        // The check's transmit block refuses every key, so this is a
        // backstop: a transmission, however it began, ends the check.
        if (on && checking()) { setCheck(false); }
        resetGuards();
        if (on) { reload(); } else { m_guardTimer.stop(); }
    });
    connect(&model->transmitModel(), &TransmitModel::voxEnabledChanged, this, [this](bool enabled) {
        if (enabled && checking()) { setCheck(false); }
    });
    connect(model, &RadioModel::transmitHolderChanged, this, [this] {
        // Like station VOX, a local check ends when someone else takes
        // transmit. Its ordinary stop invalidates queued frames and trims.
        if (checking() && !m_model->otherDeviceHoldsRefusal().isEmpty()) { setCheck(false); }
    });
    connect(model, &RadioModel::connectionStateChanged, this, [this] {
        m_guardTimer.stop();
        if (checking()) { setCheck(false); }
        resetGuards();
        m_applied.clear();
        m_channels.clear();
        m_cache.clear();
        m_seen.clear();
        m_spectra.clear();
        m_peaks.clear();
        if (m_model->isConnected()) { reload(); }
    });
    connect(model, &RadioModel::sliceAdded, this, [this](int id) {
        if (auto* slice = m_model->sliceById(id)) {
            connect(slice, &SliceModel::dspModeChanged, this, [this, slice] { apply(slice); });
            apply(slice);
        }
    });
    connect(model, &RadioModel::sliceRemoved, this, [this](int id) {
        m_seen.remove(id);
        m_spectra.remove(id);
        m_channels.remove(id);
        m_cache.remove(id);
        m_peaks.remove(id);
        m_applied.remove(id);
    });
}
void AudioTools::reload()
{
    if (!m_model->ownsLocalDsp()) { return; }
    for (auto* slice : m_model->slices()) { apply(slice); }
    bool any = false;
    bool changed = false;
    for (int i = 0; i < 4; ++i) {
        const bool enabled = checked(guardKey(i));
        any |= enabled;
        if (m_enabled[i] != enabled) {
            // A disabled stage may have hot confirmations without a trim.
            // Those must not count towards a later activation.
            m_enabled[i] = enabled;
            m_guards[i].reset();
            if (m_tx && !m_tx->isRetired()) { m_tx->setGuardTrim(i, 0); }
            changed = true;
        }
    }
    if (changed) {
        ++m_epoch;
        m_seen.remove(kTx);
        emit guardChanged();
    }
    if (any && (m_model->isTransmitting() || checking())) { m_guardTimer.start(); }
    else { m_guardTimer.stop(); resetGuards(); }
}
void AudioTools::apply(SliceModel* slice)
{
#ifdef HAVE_WDSP
    if (!slice || !m_model->isConnected() || !m_model->ownsLocalDsp()) { return; }
    const int id = slice->sliceIndex();
    auto* ch = m_model->rxChannelForSlice(id);
    // WdspEngine::createRxChannel posts the OpenChannel barrier before
    // emitting rxChannelCreated. runOrdered below follows that barrier and
    // checks readiness on the lane. An early return here loses a saved EQ.
    if (!ch || !ch->isActive() || (!ch->controlLane() && !ch->isWdspReady())) { return; }
    const QString key = selectedProfile(id);
    const QString data = AppSettings::instance().value(key).toString();
    const bool late = checked(key + QStringLiteral("/Late"));
    const QString state = !receiveEqAllowed(*slice) || data.isEmpty() ? QString() : data + QString::number(late);
    if (m_channels.value(id) == ch && m_applied.value(id) == state) { return; }

    m_channels[id] = ch;
    m_applied[id] = state;

    TransmitModel eq;
    decode(eq, data);
    const bool enabled = !state.isEmpty() && eq.txEqEnabled();
    ParaEqCurve::TxEqProfile profile;
    if (enabled && eq.txEqUseLegacy()) {
        std::array<int,10> f{}, g{};
        for (int i = 0; i < 10; ++i) { f[i] = eq.txEqFreq(i); g[i] = eq.txEqBand(i); }
        profile = ParaEqCurve::legacyTxEqProfile(eq.txEqPreamp(), g, f);
    } else if (enabled) {
        profile = ParaEqCurve::txEqProfileFromPoints(ParaEqCurve::txEqPointsFromParaEqData(eq.txEqParaEqData()));
    }
    ch->runOrdered([ch, profile = std::move(profile), enabled, late]() mutable {
        if (!ch->isWdspReady()) { return; }
        const int channel = ch->channelId();
        const auto n = profile.f.size();
        // Same limit as TxChannel::setTxEqProfile and WDSP EQ_MAXIMUM_CONTROL_POINTS.
        if (enabled && n >= 2 && n <= 257 && profile.g.size() == n && (profile.q.empty() || profile.q.size() == n)) {
            NereusRxEqProfile(channel, int(n) - 1, profile.f.data(), profile.g.data(),
                              profile.q.empty() ? nullptr : profile.q.data());
            NereusSetRxEqPosition(channel, late);
            SetRXAEQRun(channel, 1);
        } else {
            SetRXAEQRun(channel, 0);
            NereusSetRxEqPosition(channel, 0);
        }
    });
#else
    Q_UNUSED(slice);
#endif
}
// Local check only, based on WD5Y 5b8117fb2. Require VOX off.
// TxChannel::driveOneTxBlockFromInterleaved returns before any radio write
// for listen-only blocks. The independent MOX gate spans the whole check.
// While it runs the operator hears those blocks as MON plays them, whether
// or not MON is on. Never saved. No receiver, MON or VOX setting is changed.
bool AudioTools::setCheck(bool on)
{
    if (!m_model->ownsLocalDsp()) { return false; }
    if (on && !m_model->otherDeviceHoldsRefusal().isEmpty()) { return false; }
    if (on == checking()) { return true; }
    if (on) {
        auto* channel = m_model->txChannel();
        auto* block = m_model->moxController();
        if (!channel || !block || !m_model->isConnected() || m_model->isTransmitting()
            || m_model->isTune() || m_model->transmitModel().voxEnabled()
            || channel->isRunning() || !channel->isWdspReady() || !channel->txaOpenAtOnce()
            || !block->setAudioCheckBlocked(true)) { return false; }
        m_checkBlock = block;
        m_checkChannel = channel;
    }
    if (m_checkChannel && !m_checkChannel->isRetired()) {
        // The sound stops first and starts last.
        if (!on) { m_checkChannel->setCheckMonitor(false); }
        QMetaObject::invokeMethod(m_checkChannel,
            [ch = m_checkChannel, listen = on || m_model->transmitModel().voxEnabled()] {
                if (ch) { ch->setVoxListening(listen); }
            }, Qt::AutoConnection);
        if (on) { m_checkChannel->setCheckMonitor(true); }
    }
    if (!on) {
        m_checkChannel.clear();
        m_checkBlock->setAudioCheckBlocked(false);
        m_checkBlock.clear();
    }
    resetGuards();
    if (on) { reload(); }
    else { m_guardTimer.stop(); }
    return true;
}
bool AudioTools::canRequestGuardReset() const
{
    if (m_model->ownsLocalDsp()) { return m_model->otherDeviceHoldsRefusal().isEmpty(); }
    return !m_guardResetPending && !m_remoteOffer.token.isEmpty()
        && m_time.elapsed() - m_remoteOffer.issued <= kMaxAgeMs;
}

void AudioTools::requestGuardReset()
{
    if (!canRequestGuardReset()) { return; }
    if (m_model->ownsLocalDsp()) {
        resetGuards();
        return;
    }
    const QString token = m_remoteOffer.token;
    m_remoteOffer = {};
    m_guardResetPending = true;
    emit guardChanged();
    emit remoteGuardReset(token);
}

void AudioTools::finishGuardReset(bool accepted)
{
    if (!m_guardResetPending) { return; }
    m_guardResetPending = false;
    m_remoteOffer = {};
    emit guardResetFinished(accepted);
    emit guardChanged();
}

bool AudioTools::applyGuardReset(const QString& token, quint64 session, quint64 holderEpoch)
{
    if (!m_model->ownsLocalDsp() || token.isEmpty()) { return false; }
    const auto now = m_time.elapsed();
    if (!session || m_lastFrame < 0 || now - m_lastFrame > kMaxAgeMs) { return false; }
    const bool offered = std::any_of(m_guardOffers.cbegin(), m_guardOffers.cend(),
        [&](const GuardOffer& offer) {
            return offer.session == session && offer.holderEpoch == holderEpoch
                && offer.token == token && now - offer.issued <= kMaxAgeMs;
        });
    if (!offered) { return false; }
    resetGuards();
    return true;
}

bool AudioTools::guardReportFresh() const
{
    // Remote guard panels request every 200 ms. Retire missing replies
    // after two panel refreshes, measured from request, including transit.
    constexpr int kRemoteExpiryMs = 400;
    return m_model->ownsLocalDsp() || (m_guardReportTime >= 0
        && m_time.elapsed() - m_guardReportTime < kRemoteExpiryMs);
}
void AudioTools::resetGuards()
{
    m_guardOffers.clear();
    m_remoteOffer = {};
    ++m_epoch;
    m_guardReportTime = -1;
    m_lastFrame = -1;
    m_seen.remove(kTx);
    m_peaks.remove(kTx);
    m_cache.remove(kTx);
    m_spectra.remove(kTx);
    for (int i = 0; i < 4; ++i) {
        m_guards[i].reset();
        if (m_tx && !m_tx->isRetired()) { m_tx->setGuardTrim(i, 0); }
    }
    emit guardChanged();
}
void AudioTools::drive(const QVector<double>& levels)
{
    if (!m_guardTimer.isActive() || !m_tx || (!m_model->isTransmitting() && !checking()) || levels.size() < 4) { return; }
    const auto* slice = m_model->txBoundSlice();
    const auto* twoTone = m_model->twoToneController();
    const bool allowed = slice && voice(slice->dspMode()) && !m_model->isTune()
        && !(twoTone && twoTone->isActive());
    const auto& model = m_model->transmitModel();
    const bool stages[] = {true, model.txEqEnabled(), model.cfcEnabled(), model.cpdrOn()};
    m_lastFrame = m_time.elapsed();
    for (int i = 0; i < 4; ++i) {
        auto& guard = m_guards[i];
        if (!allowed || !m_enabled[i] || !stages[i] || !std::isfinite(levels[i])) {
            guard.reset();
        } else {
            guard.step(levels[i], m_lastFrame);
        }
        m_tx->setGuardTrim(i, guard.trimDb());
    }
    emit guardChanged();
}
void AudioTools::requestFrame(int id, bool samples, bool meters)
{
    if (!m_model->ownsLocalDsp()) {
        emit remoteRead(id, int(samples) + 2 * int(meters));
        return;
    }
    poll(id, samples, meters, false);
}
void AudioTools::poll(int id, bool samples, bool meters, bool guard)
{
#ifdef HAVE_WDSP
    if (!m_model->ownsLocalDsp() || !m_model->isConnected()) { return; }
    const bool tx = id == kTx;
    auto* rx = tx ? nullptr : m_model->rxChannelForSlice(id);
    auto* out = tx ? m_model->txChannel() : nullptr;
    if (tx) {
        if (!out || !out->isWdspReady() || !out->txaOpenAtOnce()) { return; }
        if (m_tx != out) { resetGuards(); m_tx = out; }
        if (!m_model->isTransmitting() && !checking()) { return; }
    } else if (!rx || !rx->isActive() || !rx->isWdspReady()) { return; }
    const auto epoch = m_epoch;
    const auto start = m_time.elapsed();
    QObject* context = QCoreApplication::instance();
    const auto job = [this, self = QPointer<AudioTools>(this), context, guard, tx, rx, out, id, samples, meters, epoch, start] {
        if (tx ? !out->txaOpenLive() : !rx->isWdspReady()) { return; }
        const int channel = tx ? out->channelId() : rx->channelId();
        QVector<float> buffer(samples ? kSamples : 0);
        int rate = 0;
        const unsigned seq = NereusAudioFrame(channel, tx, buffer.data(), int(buffer.size()), &rate);
        QVector<double> levels;
        unsigned peaks = 0;
        if (meters && tx) {
            for (auto type : {TxMeterType::MicPeak, TxMeterType::EqPeak, TxMeterType::CfcPeak,
                              TxMeterType::CompPeak, TxMeterType::LevelerPeak, TxMeterType::AlcPeak}) {
                levels.append(out->txMeter(type));
            }
        } else if (meters) {
            levels.resize(5);
            peaks = NereusRequestRxPeaks(channel, levels.data());
            for (double& level : levels) {
                if (std::isfinite(level)) {
                    level = 20.0 * std::log10(std::max(level, 1e-12));
                }
            }
        }
        QMetaObject::invokeMethod(context, [this, self, guard, tx, rx, out, id, seq, peaks, epoch, start, rate, buffer, levels] {
            if (!self || epoch != m_epoch || m_time.elapsed() - start > kMaxAgeMs || !seq) { return; }
            if (tx ? m_model->txChannel() != out : m_model->rxChannelForSlice(id) != rx) { return; }
            const auto now = m_time.elapsed();
            if (guard && !levels.isEmpty() && m_seen.value(id) != seq) {
                // A queued reply can win the race with the expiry timer.
                // Baseline it instead of combining separated hot readings.
                if (m_lastFrame >= 0 && now - m_lastFrame > kMaxAgeMs) {
                    resetGuards();
                    m_seen[id] = seq;
                    return;
                }
                if (m_seen.contains(id)) { drive(levels); }
                m_seen[id] = seq;
            }
            auto& cache = m_cache[id];
            const unsigned stamp = tx ? seq : peaks;
            // The first read after opening or resuming is a baseline. In
            // particular RX reads return the previous on-demand measurement.
            const bool freshMeters = !levels.isEmpty() && stamp && m_peaks.value(id) != stamp
                && cache.lastMeterRequest >= 0 && now - cache.lastMeterRequest <= kMaxAgeMs
                && std::all_of(levels.cbegin(), levels.cend(), [](double x) { return std::isfinite(x); });
            const bool freshAudio = !buffer.isEmpty() && rate > 0 && m_spectra.value(id) != seq
                && cache.lastSpectrumRequest >= 0 && now - cache.lastSpectrumRequest <= kMaxAgeMs;
            if (!levels.isEmpty()) {
                m_peaks[id] = stamp;
                cache.lastMeterRequest = now;
            }
            if (!buffer.isEmpty()) {
                m_spectra[id] = seq;
                cache.lastSpectrumRequest = now;
            }
            if (freshAudio || freshMeters) {
                QVector<float> bins;
                if (freshAudio) {
                    bins = spectrum(std::vector<float>(buffer.begin(), buffer.end()));
                    cache.bins = QJsonArray{};
                    for (float value : bins) { cache.bins.append(qRound(value * 10.0) / 10.0); }
                    cache.spectrumTime = bins.isEmpty() ? -1 : now;
                    cache.rate = rate;
                }
                if (freshMeters) {
                    cache.peaks = QJsonArray{};
                    for (double value : levels) { cache.peaks.append(value); }
                    cache.meterTime = m_time.elapsed();
                }
                if (!freshMeters && bins.isEmpty()) { return; }
                emit audioFrame(id, bins, rate,
                                freshMeters ? levels : QVector<double>{});
            }
        }, Qt::QueuedConnection);
    };
    if (tx) { out->postRefresh(0x415544494fULL + unsigned(samples) + 2 * unsigned(meters) + 4 * unsigned(guard), job); }
    else { rx->runOrdered(job); }
#else
    Q_UNUSED(id);
    Q_UNUSED(samples);
    Q_UNUSED(meters);
    Q_UNUSED(guard);
#endif
}
}
