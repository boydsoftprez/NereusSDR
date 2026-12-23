// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original names of summits.
#include "SummitList.h"

#include "LogbookService.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QtEndian>

namespace NereusSDR {
namespace {

constexpr int kForgetMs = 5 * 60 * 1000;

QString damaged() { return QStringLiteral("The file is damaged or not complete."); }
QString tooLarge() { return QStringLiteral("The file is too large to be the list of summits."); }

} // namespace

SummitList::SummitList(LogbookService* logbook, QObject* parent)
    : PlaceList(logbook, QStringLiteral("sota"),
                QDir(logbook ? logbook->places().stateFolder : QString()).filePath(QStringLiteral("summits.csv")), format(),
                kMostFileBytes, parent)
{
    m_forget.setSingleShot(true);
    m_forget.setInterval(kForgetMs);
    connect(&m_forget, &QTimer::timeout, this, [this] {
        m_putId.clear();
        m_put.clear();
    });
}

const PlaceTable::Format& SummitList::format()
{
    static constexpr PlaceTable::Format kFormat{"SummitCode", "SummitName", "Latitude", "Longitude", nullptr, nullptr, nullptr,
                                                "[A-Z0-9]{1,8}/[A-Z]{2}-[0-9]{3}"};
    return kFormat;
}

QString SummitList::summitIn(const QString& text)
{
    static const QRegularExpression summit(
        QStringLiteral("(?<![A-Z0-9/-])[A-Z0-9]{1,4}/[A-Z]{2}-[0-9]{3}(?![A-Z0-9/-])"));
    return summit.match(text.toUpper()).captured();
}

QString SummitList::spotsReason() { return tr("SOTAwatch has not given NereusSDR permission yet."); }

QByteArray SummitList::packed(const QString& path, QString* problem)
{
    const auto fail = [problem](const QString& why) {
        if (problem) { *problem = why; }
        return QByteArray();
    };
    QFile file(path);
    if (file.size() > kMostFileBytes) { return fail(tooLarge()); }
    if (!file.open(QIODevice::ReadOnly)) { return fail(tr("The file could not be opened: %1").arg(file.errorString())); }
    const QByteArray small = PlaceTable::reduced(file.readAll(), format(), problem);
    return small.isEmpty() ? QByteArray() : qCompress(small);
}

bool SummitList::other(const QJsonObject& request, const LogDevice& device,
                       const std::function<void(QJsonObject)>& answer)
{
    if (request.value("do").toString() != "put") { return false; }
    const auto refuse = [&](const QString& reason) {
        m_putId.clear();
        m_put.clear();
        answer({{"ok", false}, {"reason", reason}});
        return true;
    };
    const QString id = request.value("id").toString();
    const int part = request.value("part").toInt(-1);
    const int parts = request.value("parts").toInt();
    const QByteArray data = QByteArray::fromBase64(request.value("data").toString().toLatin1());
    if (part == 0) {
        m_putId = id;
        m_put.clear();
        m_nextPart = 0;
    }
    if (id.isEmpty() || data.isEmpty() || part < 0 || part >= parts || id != m_putId || part != m_nextPart) {
        return refuse(tr("The list did not arrive whole. Choose the file again."));
    }
    if (m_put.size() + data.size() > kMostPackedBytes) { return refuse(tooLarge()); }
    m_put += data;
    ++m_nextPart;
    m_forget.start();
    if (part + 1 < parts) {
        answer({{"ok", true}});
        return true;
    }
    const QByteArray whole = std::exchange(m_put, {});
    m_putId.clear();
    m_forget.stop();
    if (device.isRemoved()) { return refuse(tr("This device is no longer paired with the Core.")); }
    // It begins with how large it gets.
    if (whole.size() < 4 || qFromBigEndian<quint32>(whole.constData()) > kMostFileBytes) { return refuse(damaged()); }
    const QByteArray csv = qUncompress(whole);
    if (csv.isEmpty()) { return refuse(damaged()); }
    take(csv, [this, answer](const QString& why) {
        answer(why.isEmpty() ? QJsonObject{{"ok", true}, {"count", table()->size()}}
                             : QJsonObject{{"ok", false}, {"reason", why}});
    });
    return true;
}

QJsonObject SummitList::noPlaces()
{
    return {{"ok", false}, {"reason", tr("Choose the summits file in Setup to see the names of summits.")}};
}

} // namespace NereusSDR
