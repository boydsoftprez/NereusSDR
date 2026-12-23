// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original sending of spots.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>

#include <functional>
#include <memory>

namespace NereusSDR {

class SpotSourceHost;

// Sends a spot that the operator asked for to the DX cluster of the program
// that runs it. A spot is public and carries the station's callsign, so it goes
// once, when it is asked for, or not at all: nothing is kept to go out later
// and nothing is sent a second time.
class NEREUS_CORE_EXPORT SpotSender : public QObject {
    Q_OBJECT
public:
    static constexpr int kMostComment = 30;
    // How long the connection has to hold after the line has gone.
    static constexpr int kSettleMs = 2000;

    explicit SpotSender(SpotSourceHost* sources, QObject* parent = nullptr); // Not owned.

    // "DX 14250.0 K1ABCD comment"
    static QString clusterLine(const QString& call, qint64 hz, const QString& comment);
    // Why this cannot be sent, for the operator. Empty when it can.
    static QString problem(const QString& call, qint64 hz, const QString& comment);
    // What to paste on the page of "pota" or "sota".
    static QString pageDetails(const QString& kind, const QString& call, qint64 hz, const QString& mode,
                               const QString& reference, const QString& comment);
    // That page. The only addresses the operator is sent to with a spot.
    static QString pageAddress(const QString& kind);

    // {"call","hz","comment","to":["cluster"]}. Answers
    // {"ok":true,"results":[{"to":"cluster","ok":true,"text":""}]}, one for each
    // place. "text" says why it was not sent, or that this is not known.
    void send(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer);

    void setSettleMsForTest(int ms) { m_settleMs = ms; }

private:
    void toCluster(const QString& line, std::function<void(bool, QString)> done);

    struct Sending {
        std::function<void(bool, QString)> done;
    };
    void settle(const std::shared_ptr<Sending>& sending, bool held);

    const QPointer<SpotSourceHost> m_sources;
    int m_settleMs{kSettleMs};
    QList<std::shared_ptr<Sending>> m_sending;
};

} // namespace NereusSDR
