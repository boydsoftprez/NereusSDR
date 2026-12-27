// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original sending of spots.
#include "SpotSender.h"

#include "core/SpotSourceHost.h"
#include "core/logbook/ContactFields.h"

#include <QJsonArray>
#include <QRegularExpression>
#include <QTimer>

#include <algorithm>
#include <utility>

namespace NereusSDR {
namespace {

constexpr int kMostCall = 20;

QString mhzOf(qint64 hz) { return QString::number(static_cast<double>(hz) / 1.0e6, 'f', 4); }
QString khzOf(qint64 hz) { return QString::number(static_cast<double>(hz) / 1.0e3, 'f', 1); }

bool hasControl(const QString& text)
{
    return std::any_of(text.cbegin(), text.cend(), [](QChar c) {
        return c.category() == QChar::Other_Control || c.category() == QChar::Separator_Line
            || c.category() == QChar::Separator_Paragraph;
    });
}

} // namespace

SpotSender::SpotSender(SpotSourceHost* sources, QObject* parent) : QObject(parent), m_sources(sources)
{
    connect(sources, &SpotSourceHost::sourceChanged, this, [this](const QString& source) {
        if (source != SpotSourceHost::kDxCluster || m_sources->state(source) == SpotSourceHost::kConnected) { return; }
        const QList<std::shared_ptr<Sending>> lost = m_sending;
        for (const std::shared_ptr<Sending>& sending : lost) { settle(sending, false); }
    });
}

QString SpotSender::clusterLine(const QString& call, qint64 hz, const QString& comment)
{
    return QStringLiteral("DX %1 %2 %3").arg(khzOf(hz), call.trimmed().toUpper(), comment.trimmed()).trimmed();
}

QString SpotSender::problem(const QString& call, qint64 hz, const QString& comment)
{
    static const QRegularExpression callsign(
        QStringLiteral("\\A(?=.*[A-Z])(?=.*[0-9])[A-Z0-9]+(/[A-Z0-9]+)*\\z"));
    const QString station = call.trimmed().toUpper();
    if (station.isEmpty()) { return tr("Enter a callsign."); }
    if (hasControl(call) || station.size() > kMostCall || !callsign.match(station).hasMatch()) {
        return tr("Check the callsign.");
    }
    if (hz <= 0 || ContactFields::bandOf(static_cast<double>(hz) / 1.0e6).isEmpty()) {
        return tr("This frequency is outside the amateur bands.");
    }
    if (hasControl(comment)) { return tr("The comment has to be one line of plain text."); }
    if (comment.contains(u';')) { return tr("The comment cannot have a semicolon. The cluster would read a command after it."); }
    if (std::any_of(comment.cbegin(), comment.cend(), [](QChar c) { return c.unicode() < 0x20 || c.unicode() > 0x7e; })) {
        return tr("The cluster only takes plain English letters, numbers and signs in a comment.");
    }
    if (comment.trimmed().size() > kMostComment) {
        return tr("The comment is too long. The cluster takes %1 characters.").arg(kMostComment);
    }
    return {};
}

QString SpotSender::pageDetails(const QString& kind, const QString& call, qint64 hz, const QString& mode,
                                const QString& reference, const QString& comment)
{
    // Named, because each goes in a box of its own on the page.
    const bool summit = kind == u"sota";
    QStringList lines{tr("Callsign: %1").arg(call.trimmed().toUpper()),
                      summit ? tr("Summit: %1").arg(reference.trimmed().toUpper()) : tr("Park: %1").arg(reference.trimmed().toUpper()),
                      summit ? tr("Frequency: %1 MHz").arg(mhzOf(hz)) : tr("Frequency: %1 kHz").arg(khzOf(hz))};
    if (!mode.trimmed().isEmpty()) { lines << tr("Mode: %1").arg(mode.trimmed().toUpper()); }
    if (!comment.trimmed().isEmpty()) { lines << tr("Comment: %1").arg(comment.trimmed()); }
    return lines.join(u'\n');
}

QString SpotSender::pageAddress(const QString& kind)
{
    return kind == u"pota" ? QStringLiteral("https://pota.app/#/")
        : kind == u"sota"  ? QStringLiteral("https://sotawatch.sota.org.uk/en/")
                           : QString();
}

void SpotSender::send(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    const auto refuse = [&answer](const QString& reason) { answer({{"ok", false}, {"reason", reason}}); };
    const QString call = request.value("call").toString();
    const qint64 hz = request.value("hz").toInteger();
    const QString comment = request.value("comment").toString();
    if (device.isRemoved()) {
        refuse(tr("This device is no longer paired with the Core."));
        return;
    }
    if (const QString why = problem(call, hz, comment); !why.isEmpty()) {
        refuse(why);
        return;
    }
    QStringList places;
    for (const QJsonValue& to : request.value("to").toArray()) {
        if (!places.contains(to.toString())) { places << to.toString(); }
    }
    if (places.isEmpty()) {
        refuse(tr("Choose where to send the spot."));
        return;
    }
    QJsonArray results;
    for (const QString& to : std::as_const(places)) {
        if (to != u"cluster") {
            results.append(QJsonObject{{"to", to}, {"ok", false}, {"text", tr("This Core cannot send spots there.")}});
        }
    }
    if (!places.contains(u"cluster")) {
        answer({{"ok", true}, {"results", results}});
        return;
    }
    toCluster(clusterLine(call, hz, comment), [results, answer = std::move(answer)](bool ok, const QString& text) {
        QJsonArray all = results;
        all.prepend(QJsonObject{{"to", "cluster"}, {"ok", ok}, {"text", text}});
        answer({{"ok", true}, {"results", all}});
    });
}

void SpotSender::toCluster(const QString& line, std::function<void(bool, QString)> done)
{
    const auto sending = std::make_shared<Sending>(Sending{std::move(done)});
    // Before the line goes, so that a connection that ends with it counts.
    m_sending.append(sending);
    QString reason;
    if (!m_sources || !m_sources->sendSpot(line, &reason)) {
        m_sending.removeOne(sending);
        sending->done(false, reason.isEmpty() ? tr("The DX cluster is not connected.") : reason);
        return;
    }
    QTimer::singleShot(m_settleMs, this, [this, sending] { settle(sending, true); });
}

void SpotSender::settle(const std::shared_ptr<Sending>& sending, bool held)
{
    if (!m_sending.removeOne(sending)) { return; }
    sending->done(held, held ? QString()
                             : tr("The DX cluster's connection dropped while sending. The spot may have been sent."));
}

} // namespace NereusSDR
