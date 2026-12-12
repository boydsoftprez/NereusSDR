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
    void reload();
    void requestFrame(int id, bool samples, bool meters);
    void resetGuards();
    bool setCheck(bool on);
    bool checking() const { return !m_checkBlock.isNull(); }
    double trim(int stage) const { return m_guards.at(stage).trimDb(); }
    static QVector<float> spectrum(const std::vector<float>& samples);
    QJsonObject waveNode(int sensor);
    QString snapshot(int channel, int flags);
    bool beginRead(quint32 request, int channel, int flags);
    void acceptRead(quint32 request, const QString& data);
    void clearRemote();
signals:
    void remoteRead(int channel, int flags);
    void audioFrame(int id, const QVector<float>& samples, int rate, const QVector<double>& meters);
    void guardChanged();
private:
    struct Reading {
        int rate = 0;
        qint64 spectrumTime = -1;
        qint64 meterTime = -1;
        QJsonArray bins;
        QJsonArray peaks;
    };
    struct Pending { int channel; int flags; qint64 time; };
    QHash<int, Reading> m_cache;
    QHash<quint32, Pending> m_pending;
    QHash<int, QJsonObject> m_wave;
    QHash<int, qint64> m_waveTimes;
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
    quint64 m_epoch = 0;
    qint64 m_lastFrame = -1;
};
}
