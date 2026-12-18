// no-port-check: NereusSDR-original.
// =================================================================
// src/models/RoundtableReadMarks.cpp  (NereusSDR)
// =================================================================
//
// See RoundtableReadMarks.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-18 - Saved read point and Clear for the Roundtable chat.
//                Brian Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.5.

#include "models/RoundtableReadMarks.h"

#include "core/AppSettings.h"
#include "models/RoundtableModel.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <utility>
#include <vector>

namespace NereusSDR::RoundtableReadMarks {

namespace {

// The marks of one room, as they stand in the saved object.
struct Marks {
    qint64 read = 0;
    qint64 cleared = 0;
    qint64 usedMs = 0;
};

QJsonObject load()
{
    const QByteArray text = AppSettings::instance().value(QLatin1String(kSettingsKey)).toString().toUtf8();
    if (text.isEmpty()) {
        return {};
    }
    const QJsonDocument doc = QJsonDocument::fromJson(text);
    return doc.isObject() ? doc.object() : QJsonObject();
}

Marks marksOf(const QJsonObject& all, const QString& roomId)
{
    const QJsonArray row = all.value(roomId).toArray();
    Marks marks;
    marks.read = std::max<qint64>(0, row.at(0).toInteger());
    marks.cleared = std::max<qint64>(0, row.at(1).toInteger());
    marks.usedMs = std::max<qint64>(0, row.at(2).toInteger());
    return marks;
}

void store(QJsonObject all, const QString& roomId, const Marks& marks)
{
    all.insert(roomId, QJsonArray{marks.read, marks.cleared, marks.usedMs});
    // Past kMaxRooms the rooms used longest ago go.
    if (all.size() > kMaxRooms) {
        std::vector<std::pair<qint64, QString>> byUse;
        byUse.reserve(static_cast<size_t>(all.size()));
        for (auto it = all.constBegin(); it != all.constEnd(); ++it) {
            byUse.emplace_back(it.value().toArray().at(2).toInteger(), it.key());
        }
        std::sort(byUse.begin(), byUse.end());
        const qsizetype extra = all.size() - kMaxRooms;
        for (qsizetype i = 0; i < extra; ++i) {
            all.remove(byUse[static_cast<size_t>(i)].second);
        }
    }
    auto& settings = AppSettings::instance();
    settings.setValue(QLatin1String(kSettingsKey),
                      QString::fromUtf8(QJsonDocument(all).toJson(QJsonDocument::Compact)));
    settings.saveInBackground();
}

} // namespace

bool hasReadMark(const QString& roomId)
{
    return !roomId.isEmpty() && load().contains(roomId);
}

qint64 readThrough(const QString& roomId)
{
    return roomId.isEmpty() ? 0 : marksOf(load(), roomId).read;
}

qint64 clearedThrough(const QString& roomId)
{
    return roomId.isEmpty() ? 0 : marksOf(load(), roomId).cleared;
}

bool markRead(const QString& roomId, qint64 messageId)
{
    if (roomId.isEmpty() || messageId <= 0) {
        return false;
    }
    const QJsonObject all = load();
    Marks marks = marksOf(all, roomId);
    if (all.contains(roomId) && messageId <= marks.read) {
        return false;
    }
    marks.read = std::max(marks.read, messageId);
    marks.usedMs = RoundtableModel::nowMs();
    store(all, roomId, marks);
    return true;
}

bool clearThrough(const QString& roomId, qint64 messageId)
{
    if (roomId.isEmpty() || messageId <= 0) {
        return false;
    }
    const QJsonObject all = load();
    Marks marks = marksOf(all, roomId);
    if (all.contains(roomId) && messageId <= marks.cleared && messageId <= marks.read) {
        return false;
    }
    marks.read = std::max(marks.read, messageId);
    marks.cleared = std::max(marks.cleared, messageId);
    marks.usedMs = RoundtableModel::nowMs();
    store(all, roomId, marks);
    return true;
}

} // namespace NereusSDR::RoundtableReadMarks
