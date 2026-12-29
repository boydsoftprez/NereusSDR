// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original use of the ARRL's TQSL program.
#pragma once
#include "core/NereusCoreExport.h"

#include <QByteArray>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTimer>
#include <QVector>

#include <functional>
#include <memory>
#include <optional>

namespace NereusSDR {

// How a run of TQSL ended.
struct NEREUS_CORE_EXPORT TqslOutcome {
    enum class Kind {
        // The codes that TQSL ends with, 0 to 11 in this order.
        Sent, Cancelled, Rejected, UnexpectedAnswer, ProgramError, LibraryError, InputFile, OutputFile,
        AllDuplicates, SomeDuplicates, Syntax, NoConnection,
        // What can be told without one of them, or beside it.
        CertificateExpired, ProgramMissing, NotStarted, Crashed, TooLong, NoFinalLine, Disagrees, UnknownCode
    };
    Kind kind{Kind::NoFinalLine};

    // LoTW has the contacts, from now or from before.
    static bool isSent(Kind kind);
    // For the operator. The only place where it is written.
    static QString words(Kind kind);
    // As a report to the Core spells it.
    static QString nameOf(Kind kind);
    static std::optional<Kind> named(const QString& name);
    // `output` is all that TQSL printed, and `exitCode` what it ended with.
    static TqslOutcome read(const QByteArray& output, int exitCode);
};

// Runs TQSL on this computer, which holds the operator's certificate. TQSL signs
// the contacts and sends them to LoTW. One run at a time.
class NEREUS_CORE_EXPORT TqslRunner final : public QObject {
    Q_OBJECT
public:
    static constexpr int kLongestMs = 5 * 60 * 1000;

    explicit TqslRunner(QObject* parent = nullptr);
    // Ends a run that is still going, and removes its file.
    ~TqslRunner() override;

    // The operator's own choice: the program or, on a Mac, the TQSL app. An
    // empty one looks in the usual places only.
    void setChosen(const QString& path) { m_chosen = path; }
    // The program behind such a choice. Empty when it is none.
    static QString programIn(const QString& choice);
    // Where TQSL is, or empty: the choice, and then the usual places.
    QString find() const;

    // A station location in TQSL.
    struct Location {
        QString name, callsign, grid;
    };
    // Those that TQSL has on this computer. Its certificates are not read.
    QVector<Location> locations() const;

    // Signs and sends the contacts in `adif` with that location. `done` runs
    // later on this thread, and not at all when this is gone. While one is
    // being done another is NotStarted.
    void sign(const QByteArray& adif, const QString& location, std::function<void(TqslOutcome)> done);
    bool busy() const { return m_run != nullptr; }

    // The usual places for this system.
    static QStringList usualPrograms();
    static QStringList usualLocationFiles();
    // Used in their place. A test never looks at the real ones: without this it
    // finds nothing.
    void setPlacesForTest(const QStringList& programs, const QStringList& locationFiles);
    void setLongestForTest(int ms) { m_longestMs = ms; }

private:
    struct Run;
    void finish(TqslOutcome::Kind kind);

    QString m_chosen;
    QStringList m_programs;
    QStringList m_locationFiles;
    bool m_searchPath{true};
    int m_longestMs{kLongestMs};
    std::unique_ptr<Run> m_run;
};

} // namespace NereusSDR
