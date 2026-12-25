// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original names of parks.
#include "ParkNames.h"

#include "LogbookService.h"

#include <QDir>
#include <QFile>
#include <QHostAddress>
#include <QJsonDocument>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace NereusSDR {
namespace {

constexpr char kAddress[] = "https://pota.app/all_parks_ext.csv";
constexpr qint64 kMostBytes = ServiceHttp::kMaxBytes;

QString inFolder(LogbookService* logbook, const char* file)
{
    return QDir(logbook ? logbook->places().stateFolder : QString()).filePath(QLatin1StringView(file));
}

} // namespace

ParkNames::ParkNames(LogbookService* logbook, std::function<QDateTime()> now, QObject* parent)
    : PlaceList(logbook, QStringLiteral("pota"), inFolder(logbook, "parks.csv"), format(), kMostBytes, parent),
      m_now(std::move(now)), m_notes(inFolder(logbook, "parks.json")), m_address(QString::fromLatin1(kAddress))
{
}

const PlaceTable::Format& ParkNames::format()
{
    static constexpr PlaceTable::Format kFormat{"reference", "name", "latitude", "longitude", "grid", "active", "entityId",
                                                "[A-Z0-9]{1,4}-[0-9]{4,5}"};
    return kFormat;
}

QString ParkNames::parksIn(const QString& text)
{
    // Two letters, as POTA names its countries. Others have the same shape
    // with three digits, or something in front.
    static const QRegularExpression park(QStringLiteral("(?<![A-Z0-9/-])[A-Z]{2}-[0-9]{4,5}(?![A-Z0-9/-])"));
    const QString from = text.toUpper();
    QStringList out;
    for (auto it = park.globalMatch(from); it.hasNext();) {
        const QString found = it.next().captured();
        if (!out.contains(found)) { out << found; }
    }
    return out.join(u',');
}

const ParkNames::Asked& ParkNames::asked()
{
    if (!m_asked) {
        m_asked.emplace();
        if (QFile file(m_notes); file.open(QIODevice::ReadOnly)) {
            const QJsonObject json = QJsonDocument::fromJson(file.readAll()).object();
            const auto time = [&json](const char* name) {
                return QDateTime::fromString(json.value(QLatin1StringView(name)).toString(), Qt::ISODate);
            };
            *m_asked = {time("whole"), time("failed")};
        }
    }
    return *m_asked;
}

void ParkNames::remember()
{
    QSaveFile file(m_notes);
    if (!file.open(QIODevice::WriteOnly)) { return; }
    file.write(QJsonDocument(QJsonObject{{"whole", asked().whole.toUTC().toString(Qt::ISODate)},
                                         {"failed", asked().failed.toUTC().toString(Qt::ISODate)}}).toJson());
    file.commit();
}

void ParkNames::wanted()
{
    const QDateTime now = m_now();
    const auto within = [&now](const QDateTime& at, int days) {
        // A clock that was wrong does not stop it for longer.
        return at.isValid() && at <= now && at.addDays(days) > now;
    };
    if (m_fetching || within(asked().whole, kDays) || within(asked().failed, kRetryDays)) { return; }
    // A test is never let out of this computer.
    if (QStandardPaths::isTestModeEnabled() && !QHostAddress(m_address.host()).isLoopback()) { return; }
    m_fetching = true;
    QNetworkRequest request(m_address);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("NereusSDR"));
    m_http.send(request, "GET", {}, this, [this](const ServiceReply& reply) {
        if (reply.status != 200) {
            m_asked->failed = m_now();
            remember();
            m_fetching = false;
            return;
        }
        // Before it is read: a file that cannot be used is not fetched again and again.
        m_asked->whole = m_now();
        remember();
        take(reply.body, [this](const QString&) { m_fetching = false; });
    });
}

QJsonObject ParkNames::noPlaces()
{
    if (m_fetching) {
        return {{"ok", false}, {"reason", QStringLiteral("The list of parks is on its way. Try again shortly.")}, {"soon", true}};
    }
    return {{"ok", false}, {"reason", QStringLiteral("The list of parks could not be fetched. NereusSDR tries again later.")}};
}

} // namespace NereusSDR
