// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. J.J. Boyd (KG4VCF) with Codex, 2026-12-11.
// Stage order and measurement points follow the vendored RXA.c and TXA.c.
// Guard policy from Joe WD5Y's 5b8117fb2. Operator gains are never rewritten.
#include "AudioTools.h"
#include "RadioModel.h"
#include "SliceModel.h"
#include "TransmitModel.h"
#include "core/AppSettings.h"
#include "core/ParaEqCurve.h"
#include "core/RxChannel.h"
#include "core/TxChannel.h"
#include "core/TwoToneController.h"
#include "core/wdsp_api.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>

namespace NereusSDR {
namespace {
constexpr int kTx = -1;
constexpr int kSamples = 1024; // WD5Y ParametricEqWidget.cpp:2411 @5b8117fb2
constexpr int kPollMs = 100;
constexpr int kMaxAgeMs = 3 * kPollMs;
bool checked(const QString& key)
{
    return AppSettings::instance().value(key, QStringLiteral("False")).toString() == QStringLiteral("True");
}
bool voice(DSPMode mode)
{
    return mode == DSPMode::LSB || mode == DSPMode::USB || mode == DSPMode::DSB
        || mode == DSPMode::AM || mode == DSPMode::SAM || mode == DSPMode::FM;
}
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
    m_guardTimer.setInterval(kPollMs);
    connect(&m_guardTimer, &QTimer::timeout, this, [this] {
        if (!m_model->isTransmitting()) { return; }
        if (m_lastFrame >= 0 && m_time.elapsed() - m_lastFrame > kMaxAgeMs) { resetGuards(); }
        poll(kTx, false, true, true);
    });
    connect(model, &RadioModel::transmittingChanged, this, [this](bool on) {
        resetGuards();
        if (on) { reload(); }
    });
    connect(model, &RadioModel::connectionStateChanged, this, [this] {
        resetGuards();
        m_applied.clear();
        m_channels.clear();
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
        m_peaks.remove(id);
        m_applied.remove(id);
    });
}
void AudioTools::reload()
{
    if (!m_model->ownsLocalDsp()) { return; }
    for (auto* slice : m_model->slices()) { apply(slice); }
    bool any = false;
    for (int i = 0; i < 4; ++i) {
        m_enabled[i] = checked(guardKey(i));
        any |= m_enabled[i];
        if (!m_enabled[i] && m_guards[i].trimDb() != 0) {
            m_guards[i].reset();
            if (m_tx) { m_tx->setGuardTrim(i, 0); }
        }
    }
    if (any && m_model->isTransmitting()) { m_guardTimer.start(); }
    else { m_guardTimer.stop(); resetGuards(); }
}
void AudioTools::apply(SliceModel* slice)
{
#ifdef HAVE_WDSP
    if (!slice || !m_model->isConnected() || !m_model->ownsLocalDsp()) { return; }
    const int id = slice->sliceIndex();
    auto* ch = m_model->rxChannelForSlice(id);
    if (!ch || !ch->isWdspReady() || !ch->isActive()) { return; }
    const QString key = selectedProfile(id);
    const QString data = AppSettings::instance().value(key).toString();
    const bool late = checked(key + QStringLiteral("/Late"));
    const bool bypass = checked(profileKey(id) + QStringLiteral("/Bypass"));
    const bool digital = !voice(slice->dspMode()) && slice->dspMode() != DSPMode::CWL && slice->dspMode() != DSPMode::CWU;
    const QString state = (bypass || digital || data.isEmpty()) ? QString() : data + QString::number(late);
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
void AudioTools::resetGuards()
{
    ++m_epoch;
    m_lastFrame = -1;
    m_seen.remove(kTx);
    m_peaks.remove(kTx);
    for (int i = 0; i < 4; ++i) {
        m_guards[i].reset();
        if (m_tx && !m_tx->isRetired()) { m_tx->setGuardTrim(i, 0); }
    }
    emit guardChanged();
}
void AudioTools::drive(const QVector<double>& levels)
{
    if (!m_guardTimer.isActive() || !m_tx || !m_model->isTransmitting() || levels.size() < 4) { return; }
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
    } else if (!rx || !rx->isActive() || !rx->isWdspReady()) { return; }
    const auto epoch = m_epoch;
    const auto start = m_time.elapsed();
    QObject* context = tx ? static_cast<QObject*>(out) : static_cast<QObject*>(rx);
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
                levels.append(GetTXAMeter(channel, wdspTxaMeterIndex(type)));
            }
        } else if (meters) {
            levels.resize(5);
            peaks = NereusRequestRxPeaks(channel, levels.data());
            for (double& level : levels) { level = 20.0 * std::log10(std::max(level, 1e-12)); }
        }
        QMetaObject::invokeMethod(context, [this, self, guard, tx, rx, out, id, seq, peaks, epoch, start, rate, buffer, levels] {
            if (!self || epoch != m_epoch || m_time.elapsed() - start > kMaxAgeMs || !seq) { return; }
            if (tx ? m_model->txChannel() != out : m_model->rxChannelForSlice(id) != rx) { return; }
            if (guard && !levels.isEmpty() && m_seen.value(id) != seq) {
                if (m_seen.contains(id)) { drive(levels); }
                m_seen[id] = seq;
            }
            const unsigned stamp = tx ? seq : peaks;
            const bool freshMeters = !levels.isEmpty() && stamp && m_peaks.value(id) != stamp;
            const bool freshAudio = !buffer.isEmpty() && m_spectra.value(id) != seq;
            if (freshMeters) { m_peaks[id] = stamp; }
            if (freshAudio) { m_spectra[id] = seq; }
            if (freshAudio || freshMeters) {
                emit audioFrame(id, freshAudio ? buffer : QVector<float>{}, rate,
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
