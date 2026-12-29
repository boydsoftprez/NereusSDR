// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logging of contacts that WSJT-X finished.
#include "WsjtxLogging.h"

#include "core/AdifLog.h"
#include "core/AppSettings.h"
#include "core/LogCategories.h"
#include "core/WsjtxClient.h"
#include "core/logbook/Activations.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookSchema.h"
#include "core/logbook/LogbookWorker.h"
#include "models/logbook/LogbookAccess.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLockFile>
#include <QSaveFile>

#include <algorithm>
#include <optional>

namespace NereusSDR {
namespace {

constexpr auto kAutomaticKey = "WsjtxLogAutomatically";
constexpr auto kListenKey = "WsjtxAutoStart";
constexpr int kMostComing = 64;
constexpr int kMostDone = 256;
constexpr int kMostShown = 12;
constexpr qint64 kLargestFile = 8 * 1024 * 1024;
constexpr int kLockMs = 500;            // Only when closing.
constexpr int kInUseMs = 500;           // Until a list in use is tried again,
constexpr int kNotWrittenMs = 10 * 1000; // and one that could not be written.

bool settingIsOn(const char* key)
{
    return AppSettings::instance().value(QLatin1StringView(key), QStringLiteral("False")).toString() == u"True";
}

QString address()
{
    return AppSettings::instance().value(QStringLiteral("WsjtxAddress"), QStringLiteral("224.0.0.1")).toString().trimmed();
}

quint16 port()
{
    return static_cast<quint16>(AppSettings::instance().value(QStringLiteral("WsjtxPort"), 2237).toInt());
}

QMap<QString, QString> fieldsOf(const LogEntry& entry) { return LogbookStore::fieldsIn(entry.toAdifRecord().toUtf8()); }

void setFields(LogEntry& entry, const QMap<QString, QString>& fields)
{
    const QVector<LogEntry> read = AdifLog::parse(LogbookStore::recordFrom(fields));
    if (read.size() == 1) { entry = read.first(); }
}

// The first message counts where both say something.
void fillFrom(LogEntry& entry, const LogEntry& other)
{
    QMap<QString, QString> fields = fieldsOf(other);
    const QMap<QString, QString> first = fieldsOf(entry);
    // At a park or a summit, the first one was told already where this is.
    if (first.contains(QStringLiteral("MY_POTA_REF")) || first.contains(QStringLiteral("MY_SOTA_REF"))) {
        Activations::leaveOutOwnGrid(fields);
    }
    fields.insert(first);
    setFields(entry, fields);
}

// `damaged` is one that will not be read later either.
std::optional<QList<WsjtxLogging::Held>> readFile(const QString& path, bool* damaged = nullptr)
{
    QFile file(path);
    if (!file.exists()) { return QList<WsjtxLogging::Held>(); }
    if (!file.open(QIODevice::ReadOnly)) { return std::nullopt; }
    if (damaged) { *damaged = true; }
    if (file.size() > kLargestFile) { return std::nullopt; }
    QJsonParseError error;
    const QJsonDocument json = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError) { return std::nullopt; }
    if (damaged) { *damaged = false; }
    QList<WsjtxLogging::Held> out;
    for (const QJsonValue& row : json.object().value("held").toArray()) {
        const QUuid uid(row["uid"].toString());
        const QVector<LogEntry> contact = AdifLog::parse(row["adif"].toString().toUtf8());
        if (uid.isNull() || contact.size() != 1 || out.size() >= WsjtxLogging::kMostHeld) { continue; }
        out.append({uid, contact.first(), row["why"].toString()});
    }
    return out;
}

bool writeFile(const QString& path, const QList<WsjtxLogging::Held>& held)
{
    QJsonArray rows;
    for (const auto& contact : held) {
        rows.append(QJsonObject{{"uid", contact.uid.toString(QUuid::WithoutBraces)},
                                {"adif", contact.entry.toAdifRecord()}, {"why", contact.why}});
    }
    QSaveFile file(path);
    if (path.isEmpty() || !QDir().mkpath(QFileInfo(path).absolutePath()) || !file.open(QIODevice::WriteOnly)) { return false; }
    const QByteArray bytes = QJsonDocument(QJsonObject{{"version", 1}, {"held", rows}}).toJson(QJsonDocument::Compact);
    return file.write(bytes) == bytes.size() && file.commit();
}

// What the log has of a contact.
struct Found {
    bool here{false};
    QDateTime sameAt; // Of another one so close that it may be the same.
    QString problem;
};

Found look(LogbookStore& store, const QUuid& uid, const LogEntry& entry)
{
    Found out;
    out.here = store.contact(uid).has_value(); // In Deleted too: it was here.
    out.problem = store.error();
    const QString group = ContactFields::modeGroup(entry.mode, entry.submode);
    if (out.here || !out.problem.isEmpty() || entry.band.isEmpty() || group.isEmpty()) { return out; }
    LogFilter around;
    around.text = entry.call; // Also finds callsigns that contain it.
    around.bands = QStringList{entry.band};
    around.modeGroups = QStringList{group};
    around.from = entry.timeOn.addSecs(-WsjtxLogging::kSameMinutes * 60);
    around.to = entry.timeOn.addSecs(WsjtxLogging::kSameMinutes * 60);
    const LogPage page = store.page(around, {}, 0, -1);
    out.problem = store.error();
    for (const LogContact& contact : page.rows) {
        if (contact.entry.call.trimmed().compare(entry.call, Qt::CaseInsensitive) == 0) {
            out.sameAt = contact.entry.timeOn.toUTC();
            break;
        }
    }
    return out;
}

} // namespace

WsjtxLogging::WsjtxLogging(WsjtxClient* client, std::function<LogbookAccess*()> logbook, const QString& heldPath,
                           QObject* parent, const WsjtxTimes& times)
    : QObject(parent), m_client(client), m_logbook(std::move(logbook)), m_path(heldPath), m_times(times)
{
    m_silence.setSingleShot(true);
    m_silence.setInterval(times.silentMs);
    connect(&m_silence, &QTimer::timeout, this, [this] { setHearing(Hearing::Silent); });
    m_saveAgain.setSingleShot(true);
    connect(&m_saveAgain, &QTimer::timeout, this, [this] {
        const bool saved = saveHeld();
        if (saved) { emit changed(); }
    });
    if (client) {
        m_hearing = client->isListening() ? Hearing::NotHeardYet : Hearing::Off;
        connect(client, &WsjtxClient::listening, this, [this] {
            m_couldNotListen = false;
            m_silence.stop();
            m_hearing = Hearing::NotHeardYet;
            emit changed();
        });
        connect(client, &WsjtxClient::stopped, this, [this] {
            m_silence.stop();
            setHearing(Hearing::Off);
        });
        connect(client, &WsjtxClient::heard, this, [this] {
            m_silence.start();
            setHearing(Hearing::Heard);
        });
        connect(client, &WsjtxClient::contactLogged, this, &WsjtxLogging::take);
    }
    readHeld();
}

WsjtxLogging::~WsjtxLogging()
{
    for (const Coming& contact : std::as_const(m_coming)) {
        // What was given to the log is still saved there.
        if (!contact.saving) { hold(contact.uid, contact.entry, tr("NereusSDR was closing when it came.")); }
    }
    if (m_unsaved.isEmpty() || m_path.isEmpty()) { return; }
    // The last chance. Even while another program has the list, what waits here
    // is written: a contact that is lost does not come again.
    QLockFile lock(m_path + QStringLiteral(".lock"));
    if (!lock.tryLock(kLockMs)) { qCWarning(lcLogbook) << "WSJT-X: the waiting list is in use"; }
    writeChanges();
}

QString WsjtxLogging::heldPath()
{
    const QString settings = AppSettings::instance().filePath();
    return settings.isEmpty() ? QString() : QFileInfo(settings).absoluteDir().filePath(QStringLiteral("wsjtx-waiting.json"));
}

QUuid WsjtxLogging::identityOf(const LogEntry& entry)
{
    // The name that both FT4 and MFSK with submode FT4 have.
    const QString mode = entry.mode.compare(u"MFSK", Qt::CaseInsensitive) == 0 && !entry.submode.trimmed().isEmpty()
        ? entry.submode : entry.mode;
    const QStringList parts{QStringLiteral("WSJT-X"), entry.call.trimmed().toUpper(),
                            entry.timeOn.toUTC().toString(QStringLiteral("yyyyMMddHHmmss")),
                            entry.band.trimmed().toLower(), mode.trimmed().toUpper()};
    return LogbookSchema::identityFor(parts.join(u'\n').toUtf8());
}

// ---- hearing WSJT-X -------------------------------------------------------

bool WsjtxLogging::isAutomatic() const { return settingIsOn(kAutomaticKey); }

void WsjtxLogging::setAutomatic(bool on)
{
    if (on == isAutomatic()) { return; }
    AppSettings::instance().setValue(QLatin1StringView(kAutomaticKey), on ? "True" : "False");
    emit changed();
}

bool WsjtxLogging::isListening() const { return m_client && m_client->isListening(); }

void WsjtxLogging::setListening(bool on)
{
    AppSettings::instance().setValue(QLatin1StringView(kListenKey), on ? "True" : "False");
    if (!m_client) { return; }
    if (on) {
        m_client->startListening(address(), port());
        m_couldNotListen = !m_client->isListening();
    } else {
        m_couldNotListen = false;
        m_client->stopListening();
    }
    emit changed();
}

void WsjtxLogging::setHearing(Hearing hearing)
{
    if (m_hearing == hearing) { return; }
    m_hearing = hearing;
    emit changed();
}

ServiceProblem WsjtxLogging::problem() const
{
    return m_hearing == Hearing::Silent ? ServiceProblem::NotHeard : ServiceProblem::None;
}

QString WsjtxLogging::statusText() const
{
    if (m_couldNotListen) {
        return tr("NereusSDR cannot listen on port %1. Another program may be using it, or the address in the Spot Hub "
                  "is not right.").arg(port());
    }
    switch (m_hearing) {
    case Hearing::Off: return tr("Not listening for WSJT-X.");
    case Hearing::NotHeardYet: return tr("Nothing heard so far.");
    case Hearing::Heard: return tr("Hearing WSJT-X now.");
    case Hearing::Silent: return problemText(QStringLiteral("wsjtx"), ServiceProblem::NotHeard, m_held.size());
    }
    return {};
}

QString WsjtxLogging::helpText() const
{
    if (m_hearing == Hearing::Heard) { return {}; }
    const QString to = address();
    const QString server = QHostAddress(to) == QHostAddress(QHostAddress::AnyIPv4) || to.isEmpty()
        ? tr("this computer's address") : to;
    return tr("In WSJT-X, open Settings, then Reporting. Set UDP Server to %1 and its port number to %2.")
        .arg(server).arg(port());
}

QString WsjtxLogging::notice() const
{
    if (m_unwritten && !m_held.isEmpty()) {
        return tr("The contacts waiting here could not be saved to a file. Log or skip them before you close NereusSDR.");
    }
    if (m_held.size() >= kMostHeld) {
        return tr("%1 contacts are waiting, and no more fit. Log or skip some. WSJT-X keeps the newer ones in its own log.")
            .arg(m_held.size());
    }
    return {};
}

// ---- what comes in --------------------------------------------------------

void WsjtxLogging::take(const WsjtxLogged& contact)
{
    const QUuid uid = identityOf(contact.entry);
    if (m_done.contains(uid)) { return; }
    for (Coming& coming : m_coming) {
        if (coming.uid != uid) { continue; }
        if (!coming.rested) { fillFrom(coming.entry, contact.entry); }
        return;
    }
    if (m_coming.size() >= kMostComing) {
        qCWarning(lcLogbook) << "WSJT-X: too many contacts at once, so one was left out";
        return;
    }
    LogEntry entry = contact.entry;
    // Both now, as it may wait until the activation is over or the operator is
    // somewhere else.
    if (m_place) {
        QMap<QString, QString> fields = fieldsOf(entry);
        const QMap<QString, QString> place = m_place();
        for (auto it = place.cbegin(); it != place.cend(); ++it) {
            if (fields.value(it.key()).trimmed().isEmpty()) { fields.insert(it.key(), it.value()); }
        }
        setFields(entry, fields);
    }
    if (m_portable) { // After it, as the park has the last word on where this is.
        QMap<QString, QString> fields = fieldsOf(entry);
        m_portable(fields);
        setFields(entry, fields);
    }
    m_coming.append({uid, entry});
    QTimer::singleShot(m_times.pairMs, this, [this, uid] {
        for (Coming& coming : m_coming) {
            if (coming.uid == uid) { coming.rested = true; }
        }
        next();
    });
}

// One at a time and in order, so that each is compared with those before it.
void WsjtxLogging::next()
{
    if (m_deciding || m_coming.isEmpty() || !m_coming.first().rested) { return; }
    m_deciding = true;
    decide(Coming(m_coming.first()));
}

void WsjtxLogging::finish(const QUuid& uid)
{
    m_coming.removeIf([&uid](const Coming& c) { return c.uid == uid; });
    m_done.append(uid);
    if (m_done.size() > kMostDone) { m_done.removeFirst(); }
    m_deciding = false;
    next();
}

void WsjtxLogging::decide(const Coming& contact)
{
    const auto isHeld = std::any_of(m_held.cbegin(), m_held.cend(), [&](const Held& h) { return h.uid == contact.uid; });
    if (isHeld) {
        finish(contact.uid);
        return;
    }
    LogbookAccess* const logbook = m_logbook ? m_logbook() : nullptr;
    LogbookWorker* const log = logbook ? logbook->log() : nullptr;
    if (!log) {
        hold(contact.uid, contact.entry, tr("There is no logbook here to save it in."));
        finish(contact.uid);
        return;
    }
    log->ask<Found>(this, [uid = contact.uid, entry = contact.entry](LogbookStore& store) {
        return look(store, uid, entry);
    }, [this, contact](const Found& found) {
        QString why = ContactFields::problems(contact.entry).value(0);
        if (found.sameAt.isValid()) {
            why = tr("Already logged at %1 UTC, so it was not logged again.")
                      .arg(found.sameAt.toString(QStringLiteral("HH:mm")));
        } else if (!found.problem.isEmpty()) {
            why = found.problem;
        } else if (why.isEmpty() && !isAutomatic()) {
            why = tr("Automatic logging is off.");
        }
        if (found.here || !why.isEmpty()) {
            // One that is in the log came from another window that heard it too.
            if (!found.here) { hold(contact.uid, contact.entry, why); }
            finish(contact.uid);
            return;
        }
        for (Coming& coming : m_coming) {
            if (coming.uid == contact.uid) { coming.saving = true; }
        }
        save(contact.uid, contact.entry, [this, contact](const QString& problem) {
            if (!problem.isEmpty()) { hold(contact.uid, contact.entry, problem); }
            finish(contact.uid);
        });
    });
}

void WsjtxLogging::save(const QUuid& uid, const LogEntry& entry, std::function<void(QString)> done)
{
    LogbookAccess* const logbook = m_logbook ? m_logbook() : nullptr;
    if (!logbook) {
        done(tr("There is no logbook here to save it in."));
        return;
    }
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.title = tr("Logged %1 from WSJT-X").arg(entry.call);
    set.source = LogSource::Wsjtx;
    set.madeAt = QDateTime::currentDateTimeUtc();
    set.changes = {{uid, LogAction::Add, 0, fieldsOf(entry)}};
    logbook->apply(set, [self = QPointer<WsjtxLogging>(this), uid, entry, done = std::move(done)](const ApplyResult& result) {
        if (!self) { return; }
        if (result.status == ApplyResult::Status::Refused || result.status == ApplyResult::Status::Failed) {
            done(result.reason.isEmpty() ? tr("It could not be saved.") : result.reason);
            return;
        }
        done({});
        LogbookAccess* const saved = self->m_logbook ? self->m_logbook() : nullptr;
        LogbookWorker* const log = saved ? saved->log() : nullptr;
        if (!log) {
            self->addLogged({entry, {}, {}});
            return;
        }
        log->ask<Logged>(self, [uid, entry](LogbookStore& store) {
            return Logged{entry, ContactFields::derive(entry).country, store.firstOf(uid)};
        }, [self](const Logged& contact) {
            if (self) { self->addLogged(contact); }
        });
    });
}

void WsjtxLogging::addLogged(const Logged& contact)
{
    m_logged.prepend(contact);
    if (m_logged.size() > kMostShown) { m_logged.removeLast(); }
    emit changed();
}

// ---- waiting for the operator ---------------------------------------------

void WsjtxLogging::logHeld(const QUuid& uid)
{
    const auto held = std::find_if(m_held.cbegin(), m_held.cend(), [&uid](const Held& h) { return h.uid == uid; });
    if (held == m_held.cend() || isSaving(uid)) { return; }
    const LogEntry entry = held->entry;
    m_saving.append(uid);
    emit changed();
    save(uid, entry, [this, uid](const QString& problem) {
        m_saving.removeAll(uid);
        changeHeld([uid, problem](QList<Held>& all) {
            if (problem.isEmpty()) {
                all.removeIf([&uid](const Held& h) { return h.uid == uid; });
                return;
            }
            for (Held& one : all) {
                if (one.uid == uid) { one.why = problem; }
            }
        });
    });
}

void WsjtxLogging::skip(const QUuid& uid)
{
    if (isSaving(uid)) { return; }
    changeHeld([uid](QList<Held>& all) { all.removeIf([&uid](const Held& h) { return h.uid == uid; }); });
}

void WsjtxLogging::hold(const QUuid& uid, const LogEntry& entry, const QString& why)
{
    changeHeld([uid, entry, why](QList<Held>& all) {
        const bool known = std::any_of(all.cbegin(), all.cend(), [&uid](const Held& h) { return h.uid == uid; });
        if (known) { return; }
        if (all.size() >= kMostHeld) {
            qCWarning(lcLogbook) << "WSJT-X: the list of waiting contacts is full, so one was left out";
            return;
        }
        all.prepend({uid, entry, why});
    });
}

void WsjtxLogging::readHeld()
{
    if (!m_unsaved.isEmpty()) { return; }
    if (const auto held = readFile(m_path)) {
        m_held = *held;
    } else {
        qCWarning(lcLogbook) << "WSJT-X: the list of waiting contacts could not be read";
    }
    emit changed();
}

// Every window on this computer has the same list, so each change is made to
// what the file has now.
// It may be made again later, so it holds copies of what it needs.
void WsjtxLogging::changeHeld(const std::function<void(QList<Held>&)>& change)
{
    change(m_held);
    m_unsaved.append(change);
    saveHeld();
    emit changed();
}

// This thread may be the radio's, so it never waits for another program that
// has the list. It is tried again instead.
bool WsjtxLogging::saveHeld()
{
    if (m_unsaved.isEmpty()) { return true; }
    if (m_path.isEmpty()) {
        m_unwritten = true;
        return false;
    }
    QLockFile lock(m_path + QStringLiteral(".lock"));
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    if (!lock.tryLock(0)) {
        m_saveAgain.start(kInUseMs);
        return false;
    }
    if (!writeChanges()) {
        m_saveAgain.start(kNotWrittenMs);
        return false;
    }
    return true;
}

bool WsjtxLogging::writeChanges()
{
    bool damaged = false;
    std::optional<QList<Held>> all = readFile(m_path, &damaged);
    if (damaged) {
        // The contacts in it may still be told by a person.
        const QString aside = m_path + QStringLiteral(".unreadable-")
            + QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
        qCWarning(lcLogbook) << "WSJT-X: the list of waiting contacts could not be read. It is kept as" << aside;
        if (QFile::rename(m_path, aside)) { all = m_held; }
    }
    m_unwritten = !all;
    if (!all) { return false; }
    for (const auto& change : std::as_const(m_unsaved)) { change(*all); }
    m_unwritten = !writeFile(m_path, *all);
    if (m_unwritten) { return false; }
    m_held = *all;
    m_unsaved.clear();
    return true;
}

} // namespace NereusSDR
