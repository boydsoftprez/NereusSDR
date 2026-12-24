// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original second copy of the station log.
#pragma once
#include "core/NereusCoreExport.h"

#include <QDateTime>
#include <QObject>
#include <QPointer>

namespace NereusSDR {

class LogbookAccess;

// Keeps the newest backup in a folder on this computer too. Each time the Core
// has made one, the log is written there from the copy this computer has, and
// takes the place of the one before once it is whole and checked. One that has
// contacts the new one lacks, or many more outside Deleted, stays there too.
//
// Settings: Logbook/SecondCopy, Logbook/SecondCopyFolder,
// Logbook/SecondCopyFile, the one this made last, and
// Logbook/SecondCopyOlder, the last one that stayed.
class NEREUS_CORE_EXPORT SecondCopy final : public QObject {
    Q_OBJECT
public:
    explicit SecondCopy(LogbookAccess* logbook, QObject* parent = nullptr);

    bool isOn() const;
    QString folder() const;
    // Turning it on needs a folder, and writes one at once.
    void set(bool on, const QString& folder);
    // The one that is there, and why the last try failed. Empty when it did not.
    QString file() const;
    // One with more in it that was kept beside it. Empty when there is none.
    QString olderFile() const;
    QString problem() const { return m_problem; }
    bool isWriting() const { return m_writing; }

signals:
    void changed();

private:
    void look();
    void write();

    const QPointer<LogbookAccess> m_logbook;
    QString m_problem;
    bool m_writing{false};
    bool m_again{false};
};

} // namespace NereusSDR
