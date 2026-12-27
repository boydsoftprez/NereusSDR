// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original sending of contacts to LoTW through TQSL.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/TqslRunner.h"

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QUuid>

#include <functional>

namespace NereusSDR {

class LogbookAccess;

// The part of LoTW that needs the operator's own computer. It borrows contacts
// from the Core (LotwService), has TQSL sign and send them, and says how that
// went. It looks for TQSL only when LoTW is turned on and contacts wait.
class NEREUS_CORE_EXPORT LotwSigner final : public QObject {
    Q_OBJECT
public:
    // Settings key of the operator's own choice of the program.
    static constexpr auto kProgramKey = "Lotw/TqslPath";

    explicit LotwSigner(LogbookAccess* logbook, QObject* parent = nullptr);

    // For Setup. Where TQSL is, or empty, and its station locations.
    QString program() const { return m_runner.find(); }
    QVector<TqslRunner::Location> locations() const { return m_runner.locations(); }
    // Keeps the operator's choice: the program or, on a Mac, the TQSL app. An
    // empty one goes back to the usual places. False, and nothing is changed,
    // when it is no program.
    bool choose(const QString& path);
    bool isSigning() const { return m_runner.busy(); }
    // Asks the Core for contacts now. Setup calls this after a change.
    void work();

    TqslRunner& runnerForTest() { return m_runner; }

signals:
    void changed(); // The program, or whether it is signing.

private:
    void step();
    void take();
    void sign(const QJsonObject& lot);
    void report();
    void sleep(int seconds);
    // The answer to what was asked last. An earlier one is left.
    void ask(QJsonObject request, std::function<void(QJsonObject)> done);

    QPointer<LogbookAccess> m_logbook;
    TqslRunner m_runner;
    QTimer m_timer;
    bool m_asking{false};
    int m_turn{0};
    QUuid m_lease;     // What was signed and not reported.
    QString m_outcome;
    int m_reports{0};  // That the Core did not take.
};

} // namespace NereusSDR
