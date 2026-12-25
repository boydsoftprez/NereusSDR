// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. The command bytes are facts from WB0Z
// ShackControl, cited in the .cpp. None of its code is used.
// 2026-12-25 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#pragma once

#include "core/NereusCoreExport.h"

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>
#include <optional>

class QIODevice;

namespace NereusSDR {
class HfAutoMonitor;
class RadioModel;

// The HF-Auto's buttons. It sends only through a port the operator allowed,
// only when the operator clicks or while Follow is on, and never while the
// radio transmits. What the tuner did is read from its own reports.
class NEREUS_CORE_EXPORT HfAutoControl final : public QObject {
    Q_OBJECT
public:
    enum class Command { Auto, Bypass, Antenna1, Antenna2, Antenna3, SetFrequency };

    // Everything a panel shows. Each refusal is empty when the control works.
    struct View {
        bool allowed = false;
        bool following = false;
        QString allowRefusal;
        QString refusal;
        QString frequencyRefusal;
        QString status;
        bool operator==(const View&) const = default;
    };

    HfAutoControl(HfAutoMonitor* input, RadioModel* radio);

    // The bytes for a command. The frequency is in kHz.
    static QByteArray bytes(Command command, int khz = 0);

    // The operator's choice for one tuner, by its port.
    static bool allowsPort(const QString& port);

    View view() const;
    void setAllowed(bool allowed);
    void setFollowing(bool following);
    bool send(Command command);

    // The monitor's port. Null while it is closed or open for reading only.
    void attach(QIODevice* output);

    // The Core's tuner, over the station link.
    void offerCore(bool offered);
    void pollCore();
    bool beginRequest(quint32 id);
    void acceptReply(quint32 id, const QString& reply);
    QString answer(const QString& request);

signals:
    void requestCore(const QString& request);

private:
    friend class HfAutoTest;
    friend class HfAutoStationTest;
    struct Asked { Command command; int khz; qint64 atMs; };

    bool onCore() const;
    bool onAir() const;
    int transmitKhz() const;
    void tick(qint64 now);
    void follow(qint64 now);

    HfAutoMonitor* m_input;
    RadioModel* m_radio;
    QIODevice* m_output = nullptr;
    QTimer m_timer;
    QString m_status;
    std::optional<Asked> m_asked;

    bool m_firstFrequency = true;
    qint64 m_repeatAt = -1;
    int m_repeatKhz = 0;

    qint64 m_connectedAt = -1;
    qint64 m_seenAt = 0;
    int m_seenKhz = 0;
    int m_followedKhz = 0;

    bool m_coreOffered = false;
    View m_core;
    quint32 m_request = 0;
    qint64 m_sent = -1;
};

} // namespace NereusSDR
