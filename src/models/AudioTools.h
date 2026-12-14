// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. J.J. Boyd (KG4VCF) with Codex, 2026-12-11.
#pragma once
#include "core/StageGuard.h"
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QElapsedTimer>
#include <QHash>
#include <QVector>
#include <QJsonObject>
#include <QJsonArray>
#include <vector>
#include <array>

namespace NereusSDR {
class RadioModel;
class MmioEndpoint;
class SliceModel;
class RxChannel;
class TxChannel;
class MoxController;
class TransmitModel;

class NEREUS_CORE_EXPORT AudioTools final : public QObject {
    Q_OBJECT
public:
    explicit AudioTools(RadioModel* model);
    static QString profileKey(int id);
    static QString guardKey(int index);
    static QString encode(const TransmitModel& eq);
    static void decode(TransmitModel& eq, const QString& value);
    static QString selectedProfile(int id);
    static bool overridden(int id);
    static bool receiveEqActive(const SliceModel& slice);
    static void inheritReceiveEq(int target, int seed);
    void reload();
    void requestFrame(int id, bool samples, bool meters);
    void resetGuards();
    bool canRequestGuardReset() const;
    void requestGuardReset();
    bool applyGuardReset(const QString& token, quint64 session, quint64 holderEpoch);
    void finishGuardReset(bool accepted);
    bool setCheck(bool on);
    bool checking() const { return !m_checkBlock.isNull(); }
    bool guardReportFresh() const;
    double trim(int stage) const { return m_guards.at(stage).trimDb(); }
    static QVector<float> spectrum(const std::vector<float>& samples);
    // The station panel and independently bound container meters share
    // the provider's age limit. Reading a cached preview sends no request.
    static int waveNodeSensor(const QString& variable);
    static double waveNodeValue(const MmioEndpoint& source, const QString& variable,
                                qint64* ageMs = nullptr);
    QJsonObject waveNode(int sensor, bool request = true);
    QString snapshot(int channel, int flags, quint64 session = 0, quint64 holderEpoch = 0);
    bool beginRead(quint32 request, int channel, int flags);
    void acceptRead(quint32 request, const QString& data);
    void clearRemote();
signals:
    void remoteRead(int channel, int flags);
    void remoteGuardReset(const QString& token);
    void guardResetFinished(bool accepted);
    void audioFrame(int id, const QVector<float>& samples, int rate, const QVector<double>& meters);
    void guardChanged();
private:
    struct Reading {
        int rate = 0;
        qint64 spectrumTime = -1;
        qint64 meterTime = -1;
        qint64 lastMeterRequest = -1;
        qint64 lastSpectrumRequest = -1;
        QJsonArray bins;
        QJsonArray peaks;
    };
    struct Pending { int channel; int flags; qint64 time; };
    QHash<int, Reading> m_cache;
    QHash<quint32, Pending> m_pending;
    QHash<int, QJsonObject> m_wave;
    QHash<int, qint64> m_waveTimes;
    QHash<int, qint64> m_waveRequests;
    void poll(int id, bool samples, bool meters, bool guard);
    QHash<int, unsigned> m_spectra;
    void apply(SliceModel* slice);
    void drive(const QVector<double>& levels);
    RadioModel* m_model;
    QElapsedTimer m_time;
    QTimer m_guardTimer;
    QPointer<TxChannel> m_tx;
    QPointer<TxChannel> m_checkChannel;
    QPointer<MoxController> m_checkBlock;
    std::array<StageGuard, 4> m_guards;
    std::array<bool, 4> m_enabled{};
    QHash<int, unsigned> m_seen;
    QHash<int, unsigned> m_peaks;
    QHash<int, QPointer<RxChannel>> m_channels;
    QHash<int, QString> m_applied;
    // Each TX meter reply offers one short-lived reset for the current
    // transmission. Keep overlapping requests bounded, including on slow links.
    friend class GuardSnapshotFixture;
    struct GuardOffer {
        QString token;
        qint64 issued = 0;
        quint64 session = 0;
        quint64 holderEpoch = 0;
    };
    bool m_guardResetPending = false;
    QList<GuardOffer> m_guardOffers;
    GuardOffer m_remoteOffer{};
    quint64 m_epoch = 0;
    qint64 m_lastFrame = -1;
    qint64 m_guardReportTime = -1;
};
}
