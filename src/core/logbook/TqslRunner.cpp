// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original use of the ARRL's TQSL program. No code is taken from another program.
//
// What is known of TQSL, and from where:
//   QLog 0.55.1, service/lotw/Lotw.cpp: the usual places of the program and of
//   its file "station_data", the elements in that file, and what the exit codes
//   0 to 11 mean.
//   CQRLOG, src/dUtils.pas: the place of the program on a Mac.
//   The ARRL's page on TQSL commands, as the station logbook design cites it:
//   the options, and the last line "Final Status: <text> (<code>)".
// The words that TQSL has for an expired certificate were not seen yet.
#include "TqslRunner.h"
#include "core/LogCategories.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QXmlStreamReader>

#include <iterator>
#include <utility>

namespace NereusSDR {
namespace {

using Kind = TqslOutcome::Kind;
constexpr int kCodes = 12;                      // Those at the start of Kind.
constexpr qsizetype kMostOutput = 64 * 1024;    // The end of it is kept.
constexpr qint64 kMostLocationBytes = 4 * 1024 * 1024;
constexpr int kEndMs = 3000;

struct KindName {
    Kind kind;
    const char* name;
    const char* words;
};
constexpr KindName kKinds[] = {
    {Kind::Sent, "sent", "The contacts were sent."},
    {Kind::Cancelled, "cancelled", "The signing was cancelled in TQSL."},
    {Kind::Rejected, "rejected", "LoTW did not accept the signed contacts. Check your station location in TQSL."},
    {Kind::UnexpectedAnswer, "unexpected-answer", "LoTW sent TQSL an answer that it did not expect. NereusSDR keeps trying."},
    {Kind::ProgramError, "program-error", "TQSL stopped with an error. Open TQSL and check that it can sign with your station location."},
    {Kind::LibraryError, "library-error", "TQSL could not sign the contacts. Open TQSL and check your certificate and your station location."},
    {Kind::InputFile, "input-file", "TQSL could not open the file with the contacts."},
    {Kind::OutputFile, "output-file", "TQSL could not write its file. Check that the computer with TQSL has free disk space."},
    {Kind::AllDuplicates, "all-duplicates", "LoTW had all of the last contacts already, or they are outside the dates of the certificate."},
    {Kind::SomeDuplicates, "some-duplicates",
     "The last contacts were sent. LoTW had some of them already, or they are outside the dates of the certificate."},
    {Kind::Syntax, "syntax", "TQSL did not understand what NereusSDR asked. Update TQSL."},
    {Kind::NoConnection, "no-connection", "TQSL could not connect to LoTW. NereusSDR keeps trying. Check the network."},
    {Kind::CertificateExpired, "certificate-expired", "The LoTW certificate has expired. Renew it in TQSL."},
    {Kind::ProgramMissing, "program-missing",
     "TQSL was not found. Install it from the ARRL website, or choose where it is in Setup."},
    {Kind::NotStarted, "not-started", "TQSL could not be started. Check in Setup where it is."},
    {Kind::Crashed, "crashed", "TQSL stopped unexpectedly, so it is not known whether the contacts were sent."},
    {Kind::TooLong, "too-long", "TQSL did not finish within 5 minutes and was stopped. NereusSDR keeps trying."},
    {Kind::NoFinalLine, "no-final-line", "TQSL did not say whether the contacts were sent."},
    {Kind::Disagrees, "disagrees", "TQSL gave two different results, so the contacts are not counted as sent."},
    {Kind::UnknownCode, "unknown-code", "TQSL gave a result that NereusSDR does not know."},
};

const KindName& entryOf(Kind kind)
{
    for (const KindName& known : kKinds) {
        if (known.kind == kind) { return known; }
    }
    return kKinds[std::size(kKinds) - 1];
}

bool isProgram(const QString& path)
{
    const QFileInfo info(path);
    return info.isFile() && info.isExecutable();
}

} // namespace

bool TqslOutcome::isSent(Kind kind)
{
    return kind == Kind::Sent || kind == Kind::AllDuplicates || kind == Kind::SomeDuplicates;
}

QString TqslOutcome::words(Kind kind) { return QString::fromLatin1(entryOf(kind).words); }
QString TqslOutcome::nameOf(Kind kind) { return QString::fromLatin1(entryOf(kind).name); }

std::optional<TqslOutcome::Kind> TqslOutcome::named(const QString& name)
{
    for (const KindName& known : kKinds) {
        if (name == QLatin1StringView(known.name)) { return known.kind; }
    }
    return std::nullopt;
}

TqslOutcome TqslOutcome::read(const QByteArray& output, int exitCode)
{
    static const QRegularExpression last(QStringLiteral("(?:^|\\n)Final Status: [^\\n]*\\((\\d{1,4})\\)$"));
    static const QRegularExpression expired(QStringLiteral("certificate[^\\n]*\\bexpired\\b|\\bexpired\\b[^\\n]*certificate"),
                                            QRegularExpression::CaseInsensitiveOption);
    const QString text = QString::fromLocal8Bit(output).replace(QStringLiteral("\r\n"), QStringLiteral("\n")).trimmed();
    const QRegularExpressionMatch match = last.match(text);
    const int code = match.hasMatch() ? match.captured(1).toInt() : -1;
    // An expired certificate can be one of several, so it is only the reason
    // when nothing was sent. Code 8 is also what contacts outside the dates of
    // a certificate get.
    const bool sent = code == exitCode && (code == int(Kind::Sent) || code == int(Kind::SomeDuplicates));
    if (!sent && expired.match(text).hasMatch()) { return {Kind::CertificateExpired}; }
    if (code < 0) { return {Kind::NoFinalLine}; }
    if (code != exitCode) { return {Kind::Disagrees}; }
    return {code < kCodes ? Kind(code) : Kind::UnknownCode};
}

struct TqslRunner::Run {
    // Its own folder, which goes with everything that TQSL put there too.
    QTemporaryDir folder{QDir::temp().filePath(QStringLiteral("nereus-lotw-XXXXXX"))};
    QProcess process;
    QTimer timer;
    QByteArray output;
    bool tooLong{false};
    std::function<void(TqslOutcome)> done;
};

TqslRunner::TqslRunner(QObject* parent) : QObject(parent)
{
    if (QStandardPaths::isTestModeEnabled()) {
        m_searchPath = false;
        return;
    }
    m_programs = usualPrograms();
    m_locationFiles = usualLocationFiles();
}

TqslRunner::~TqslRunner()
{
    if (!m_run) { return; }
    m_run->process.disconnect();
    m_run->process.kill();
    // Windows does not remove a file that is in use.
    m_run->process.waitForFinished(kEndMs);
}

QStringList TqslRunner::usualPrograms()
{
    // From QLog Lotw.cpp findTQSLPath. The two TrustedQSL folders on Windows
    // are from what is generally known of its installer.
#if defined(Q_OS_WIN)
    return {QStringLiteral("C:/Program Files/ARRL/TQSL/tqsl.exe"),
            QStringLiteral("C:/Program Files (x86)/ARRL/TQSL/tqsl.exe"),
            QStringLiteral("C:/Program Files/TrustedQSL/tqsl.exe"),
            QStringLiteral("C:/Program Files (x86)/TrustedQSL/tqsl.exe"),
            QDir::home().filePath(QStringLiteral("AppData/Local/Programs/TQSL/tqsl.exe"))};
#elif defined(Q_OS_MAC)
    return {QStringLiteral("/Applications/tqsl.app/Contents/MacOS/tqsl"),
            QStringLiteral("/Applications/TrustedQSL/tqsl.app/Contents/MacOS/tqsl")};
#else
    return {QStringLiteral("/usr/bin/tqsl"), QStringLiteral("/usr/local/bin/tqsl"), QStringLiteral("/opt/tqsl/bin/tqsl")};
#endif
}

QStringList TqslRunner::usualLocationFiles()
{
    // From QLog Lotw.cpp getTQSLStationDataPath.
#if defined(Q_OS_WIN)
    return {QDir::home().filePath(QStringLiteral("AppData/Roaming/TrustedQSL/station_data"))};
#else
    return {QDir::home().filePath(QStringLiteral(".tqsl/station_data"))};
#endif
}

void TqslRunner::setPlacesForTest(const QStringList& programs, const QStringList& locationFiles)
{
    m_programs = programs;
    m_locationFiles = locationFiles;
    m_searchPath = false;
}

QString TqslRunner::programIn(const QString& choice)
{
    if (choice.trimmed().isEmpty()) { return {}; }
    if (QFileInfo(choice).isDir()) {
        const QString inside = QDir(choice).filePath(QStringLiteral("Contents/MacOS/tqsl"));
        return isProgram(inside) ? inside : QString();
    }
    return isProgram(choice) ? choice : QString();
}

QString TqslRunner::find() const
{
    if (const QString chosen = programIn(m_chosen); !chosen.isEmpty()) { return chosen; }
    for (const QString& place : m_programs) {
        if (isProgram(place)) { return place; }
    }
    return m_searchPath ? QStandardPaths::findExecutable(QStringLiteral("tqsl")) : QString();
}

QVector<TqslRunner::Location> TqslRunner::locations() const
{
    QVector<Location> out;
    for (const QString& place : m_locationFiles) {
        QFile file(place);
        if (!file.exists()) { continue; }
        if (file.size() > kMostLocationBytes || !file.open(QIODevice::ReadOnly)) {
            qCWarning(lcLogbook) << "the station locations of TQSL could not be read";
            continue;
        }
        QXmlStreamReader xml(&file);
        std::optional<Location> one;
        while (!xml.atEnd()) {
            const QXmlStreamReader::TokenType token = xml.readNext();
            const auto is = [&xml](const char* name) {
                return xml.name().compare(QLatin1StringView(name), Qt::CaseInsensitive) == 0;
            };
            if (token == QXmlStreamReader::StartElement && is("StationData")) {
                one = Location{xml.attributes().value(QLatin1StringView("name")).toString(), {}, {}};
            } else if (token == QXmlStreamReader::StartElement && one && is("CALL")) {
                one->callsign = xml.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
            } else if (token == QXmlStreamReader::StartElement && one && is("GRIDSQUARE")) {
                one->grid = xml.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
            } else if (token == QXmlStreamReader::EndElement && one && is("StationData")) {
                if (!one->name.isEmpty()) { out.append(*one); }
                one.reset();
            }
        }
        if (xml.hasError()) { qCWarning(lcLogbook) << "the station locations of TQSL are damaged"; }
        return out;
    }
    return out;
}

void TqslRunner::sign(const QByteArray& adif, const QString& location, std::function<void(TqslOutcome)> done)
{
    const auto later = [this, &done](Kind kind) {
        QMetaObject::invokeMethod(this, [done = std::move(done), kind] { done({kind}); }, Qt::QueuedConnection);
    };
    if (m_run) {
        later(Kind::NotStarted);
        return;
    }
    const QString program = find();
    if (program.isEmpty()) {
        later(Kind::ProgramMissing);
        return;
    }
    auto run = std::make_unique<Run>();
    const QString path = run->folder.filePath(QStringLiteral("contacts.adi"));
    {
        QFile file(path);
        // For this user alone from the start, on Windows too.
        const bool written = run->folder.isValid()
            && file.open(QIODevice::WriteOnly | QIODevice::NewOnly, QFileDevice::ReadOwner | QFileDevice::WriteOwner)
            && file.write(adif) == adif.size() && file.flush();
        if (!written) {
            later(Kind::InputFile);
            return;
        }
    }
    m_run = std::move(run);
    m_run->done = std::move(done);
    QProcess& process = m_run->process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.setStandardInputFile(QProcess::nullDevice());
    process.setWorkingDirectory(m_run->folder.path());
    const auto take = [this] {
        m_run->output += m_run->process.readAll();
        if (m_run->output.size() > kMostOutput) { m_run->output = m_run->output.right(kMostOutput); }
    };
    connect(&process, &QProcess::readyRead, this, take);
    connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        // Any other error is followed by finished().
        if (error == QProcess::FailedToStart) { finish(Kind::NotStarted); }
    });
    connect(&process, &QProcess::finished, this, [this, take](int exitCode, QProcess::ExitStatus status) {
        take();
        finish(m_run->tooLong                    ? Kind::TooLong
               : status != QProcess::NormalExit ? Kind::Crashed
                                                : TqslOutcome::read(m_run->output, exitCode).kind);
    });
    connect(&m_run->timer, &QTimer::timeout, this, [this] {
        m_run->tooLong = true;
        m_run->process.kill();
    });
    m_run->timer.setSingleShot(true);
    m_run->timer.start(m_longestMs);
    // Sign and send (-u) what is compliant and leave out the rest (-a), ask
    // nothing (-d), and end (-x). No shell sees any of it. On a Mac, Qt takes
    // the accents in arguments apart, and whether TQSL then finds a location
    // with an accent in its name was not tried.
    process.start(program, {QStringLiteral("-a"), QStringLiteral("compliant"), QStringLiteral("-d"), QStringLiteral("-u"),
                            QStringLiteral("-x"), QStringLiteral("-l"), location, path});
}

void TqslRunner::finish(Kind kind)
{
    if (!m_run) { return; }
    m_run->process.disconnect(this);
    m_run->timer.stop();
    qCInfo(lcLogbook) << "TQSL ended:" << TqslOutcome::nameOf(kind);
    // The process is still telling about this, so it goes a little later. The
    // file goes now.
    m_run->folder.remove();
    QMetaObject::invokeMethod(this, [this, kind] {
        const std::unique_ptr<Run> run = std::move(m_run);
        run->done({kind});
    }, Qt::QueuedConnection);
}

} // namespace NereusSDR
