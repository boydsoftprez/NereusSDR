// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original contact entry.
#include "ContactInProgress.h"
#include "StationPlaces.h"
#include "ContestInProgress.h"

#include "core/AppSettings.h"
#include "core/QrzBeam.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookWorker.h"
#include "core/wavelog/WavelogSync.h"
#include "models/logbook/ActivationInProgress.h"
#include "models/logbook/PlaceNames.h"

#include <QLocale>
#include <QTimeZone>

#include <algorithm>

namespace NereusSDR {
namespace {

// The details that an earlier contact or QRZ can give.
const QStringList& details()
{
    static const QStringList names{"NAME", "GRIDSQUARE", "QTH", "STATE", "CNTY"};
    return names;
}

QString name(const QString& adifName) { return adifName.trimmed().toUpper(); }

bool isReport(const QString& adifName) { return adifName == u"RST_SENT" || adifName == u"RST_RCVD"; }

// Worth asking QRZ about. Half a callsign is not.
bool isWhole(const QString& call)
{
    LogEntry entry;
    entry.call = call;
    entry.band = QStringLiteral("20m");
    entry.timeOn = QDateTime::fromSecsSinceEpoch(0, QTimeZone::utc());
    return ContactFields::problems(entry).isEmpty();
}

QHash<QString, QString> detailsIn(const QJsonObject& record, const QString& call)
{
    const auto text = [&record](const char* key) { return record.value(QLatin1StringView(key)).toString().trimmed(); };
    QHash<QString, QString> out{{"NAME", text("name")}};
    // The address is the home one. A portable station is somewhere else.
    const QString of = text("call").toUpper();
    if ((!of.isEmpty() && of != call) || ContactFields::isAtSeaOrInTheAir(call)) { return out; }
    const QString grid = text("grid");
    LogEntry entry;
    entry.call = call;
    const QString prefix = ContactFields::derive(entry).entityPrefix;
    const bool hasStates = prefix == u"K" || prefix == u"KL" || prefix == u"KH6";
    out.insert("GRIDSQUARE", GreatCircle::fromMaidenhead(grid) ? ContactFields::normalized("GRIDSQUARE", grid) : QString());
    out.insert("QTH", text("city"));
    out.insert("STATE", text("state").toUpper());
    if (hasStates && !text("county").isEmpty() && !text("state").isEmpty()) {
        out.insert("CNTY", text("state").toUpper() + u',' + text("county"));
    }
    return out;
}

} // namespace

RadioNow RadioNow::from(const std::optional<WavelogRadio>& radio)
{
    RadioNow out;
    if (!radio || radio->tx.hz <= 0) { return out; }
    out.known = true;
    out.hz = radio->tx.hz;
    out.band = ContactFields::bandOf(static_cast<double>(out.hz) / 1e6);
    if (radio->rx && radio->rx->hz > 0 && radio->rx->hz != out.hz) { out.rxHz = radio->rx->hz; }
    if (radio->tx.letter.isLetter()) { out.slice = radio->tx.letter; }
    // ADIF has the sidebands as submodes, and FreeDV as one of digital voice.
    const QString mode = radio->tx.mode.trimmed().toUpper();
    if (mode == u"LSB" || mode == u"USB") {
        out.mode = QStringLiteral("SSB");
        out.submode = mode;
    } else if (mode == u"DSB") { // ADIF has no name for it but this.
        out.mode = QStringLiteral("SSB");
    } else if (mode == u"CWL" || mode == u"CWU") {
        out.mode = QStringLiteral("CW");
    } else if (mode == u"SAM") {
        out.mode = QStringLiteral("AM");
    } else if (mode.startsWith(u"RADE")) {
        out.mode = QStringLiteral("DIGITALVOICE");
        out.submode = QStringLiteral("FREEDV");
    } else if (mode == u"NORA2" || mode == u"PACE" || mode == u"MONDRIAN") { // ADIF has no name for any of them.
        out.mode = QStringLiteral("DIGITALVOICE");
        out.comment = mode == u"NORA2" ? QStringLiteral("NORA V2")
            : mode == u"PACE"          ? QStringLiteral("PACE V1")
                                       : QStringLiteral("MONDRIAN 1");
    } else if (mode != u"SPEC") {
        out.mode = mode;
    }
    return out;
}

ContactInProgress::ContactInProgress(QObject* parent, std::function<QDateTime()> now)
    : QObject(parent), m_now(now ? std::move(now) : [] { return QDateTime::currentDateTimeUtc(); }),
      m_places(new PlaceNames(this)), m_activation(new ActivationInProgress(this, m_now)),
      m_contestRun(new ContestInProgress(this, m_now))
{
    connect(m_contestRun, &ContestInProgress::changed, this, &ContactInProgress::changed);
    m_radioTimer.setInterval(kRadioMs);
    connect(&m_radioTimer, &QTimer::timeout, this, &ContactInProgress::readRadio);
    m_lookupTimer.setInterval(kLookupMs);
    m_lookupTimer.setSingleShot(true);
    connect(&m_lookupTimer, &QTimer::timeout, this, [this] {
        if (m_lookupShown && !m_lookupShown()) {
            m_lookupTimer.start(); // It may be shown yet.
        } else {
            ask(m_call, false);
        }
    });
}

void ContactInProgress::setLogbook(LogbookAccess* logbook)
{
    if (m_logbook == logbook) { return; }
    if (m_logbook) { disconnect(m_logbook, nullptr, this, nullptr); }
    m_logbook = logbook;
    m_places->setLogbook(logbook);
    m_activation->setLogbook(logbook);
    m_answered.reset();
    m_asking = false;
    m_filled = QUuid();
    if (logbook) {
        connect(logbook, &LogbookAccess::changed, this, [this] {
            m_answered.reset();
            askLog();
        });
        connect(logbook, &LogbookAccess::documentChanged, this, &ContactInProgress::changed);
        connect(logbook, &LogbookAccess::stateChanged, this, [this] {
            m_answered.reset();
            askLog();
            emit changed();
        });
    }
    setLocation(m_locationId);
    m_contestRun->setLogbook(logbook);
    askLog();
    emit changed();
}

// ---- what the operator enters ---------------------------------------------

void ContactInProgress::setCall(const QString& call)
{
    const QString wanted = call.trimmed().toUpper();
    if (wanted == m_call) { return; }
    m_call = wanted;
    forgetStation();
    askLog();
    if (isWhole(m_call)) { m_lookupTimer.start(); }
    if (!m_call.isEmpty()) { m_contestRun->reserveNumber(); }
    emit changed();
}

// What was typed stays: the operator may only be correcting the callsign.
void ContactInProgress::forgetStation()
{
    ++m_turn;
    m_lookupTimer.stop();
    m_worked = {};
    m_earlier.clear();
    m_workedOn.clear();
    m_fromLog.clear();
    m_fromSpot.clear();
    m_logKnown = false;
    m_answered.reset();
    m_lookup = Lookup::None;
    m_fromCore = false;
    m_lookupProblem.clear();
    m_record = {};
    m_fromQrz.clear();
    m_photo.clear();
    m_filled = QUuid();
}

void ContactInProgress::type(const QString& adifName, const QString& value)
{
    const QString field = name(adifName);
    if (field == u"CALL") {
        setCall(value);
        return;
    }
    if (field == u"BAND" || field == u"MODE") {
        if (field == u"BAND") {
            m_band = value.trimmed().toLower();
        } else if (picksMode()) {
            m_mode = value.trimmed().toUpper();
        } else {
            const bool same = ContactFields::modeNamed(value) == qMakePair(m_radio.mode, m_radio.submode);
            m_otherMode = same ? QString() : value.trimmed().toUpper();
        }
        askLog();
        emit changed();
        return;
    }
    // Taking a value out counts. With nothing there, the field is untouched again.
    const bool expected = field == u"SRX_STRING" && !m_contestRun->expected(m_call, m_earlier).isEmpty();
    const bool named = field == u"COMMENT" && !modeComment().isEmpty();
    if (value.isEmpty() && !isReport(field) && !expected && !named && m_fromSpot.value(field).isEmpty()
        && m_fromLog.value(field).isEmpty() && m_fromQrz.value(field).isEmpty()) {
        m_typed.remove(field);
    } else {
        m_typed.insert(field, value);
    }
    if (field == u"STATE") { askLog(); }
    emit changed();
}

void ContactInProgress::setSpotted(const QString& park, const QString& summit)
{
    QHash<QString, QString> spotted;
    if (!park.isEmpty()) { spotted.insert("POTA_REF", park); }
    if (!summit.isEmpty()) { spotted.insert("SOTA_REF", summit); }
    if (spotted == m_fromSpot) { return; }
    m_fromSpot = spotted;
    emit changed();
}

void ContactInProgress::replaceWith(const QString& call)
{
    if (m_call == call.trimmed().toUpper()) { return; }
    std::optional<Replaced> before = m_replaced;
    if (!m_typed.isEmpty()) { before = {m_call, m_typed, m_fromSpot, m_otherMode}; }
    clear();
    m_replaced = before;
    setCall(call);
}

std::optional<QString> ContactInProgress::replaced() const
{
    return m_replaced ? std::optional<QString>(m_replaced->call) : std::nullopt;
}

void ContactInProgress::goBack()
{
    if (!m_replaced) { return; }
    const Replaced before = *m_replaced;
    clear();
    setCall(before.call);
    m_typed = before.typed;
    m_fromSpot = before.fromSpot;
    m_otherMode = before.otherMode;
    askLog();
    emit changed();
}

// "DIGU" says how the radio is set. Which mode that is only the operator knows.
QPair<QString, QString> ContactInProgress::modeNow() const
{
    if (picksMode()) { return {m_mode, {}}; }
    return m_otherMode.isEmpty() ? qMakePair(m_radio.mode, m_radio.submode) : ContactFields::modeNamed(m_otherMode);
}

bool ContactInProgress::picksMode() const
{
    return !m_radio.known || m_radio.mode.isEmpty() || m_radio.mode == u"DIGU" || m_radio.mode == u"DIGL";
}

QString ContactInProgress::group() const
{
    const auto [mode, submode] = modeNow();
    if (mode.isEmpty() && !m_radio.mode.isEmpty()) { return ContactFields::modeGroup(m_radio.mode, {}); }
    return ContactFields::modeGroup(mode, submode);
}

ContactInProgress::Origin ContactInProgress::origin(const QString& adifName) const
{
    const QString field = name(adifName);
    if (field == u"CALL") { return m_call.isEmpty() ? Origin::Empty : Origin::Typed; }
    if (field == u"BAND" || field == u"MODE" || field == u"SUBMODE") {
        if (value(field).isEmpty()) { return Origin::Empty; }
        const bool picked = field == u"BAND" ? !m_radio.known : picksMode() || !m_otherMode.isEmpty();
        return picked ? Origin::Typed : Origin::Radio;
    }
    if (field == u"FREQ") { return value(field).isEmpty() ? Origin::Empty : Origin::Radio; }
    if (m_typed.contains(field)) { return Origin::Typed; }
    if (isReport(field)) { return Origin::Radio; }
    if (field == u"COMMENT" && !modeComment().isEmpty()) { return Origin::Radio; }
    if (!m_fromSpot.value(field).isEmpty()) { return Origin::Spot; }
    if (!m_fromLog.value(field).isEmpty()) { return Origin::Log; }
    return m_fromQrz.value(field).isEmpty() ? Origin::Empty : Origin::Qrz;
}

QString ContactInProgress::value(const QString& adifName) const
{
    const QString field = name(adifName);
    if (field == u"CALL") { return m_call; }
    if (field == u"BAND") { return band(); }
    if (field == u"MODE") { return modeNow().first; }
    if (field == u"SUBMODE") { return modeNow().second; }
    if (field == u"FREQ") { return m_radio.known ? QString::number(static_cast<double>(m_radio.hz) / 1e6, 'f', 6) : QString(); }
    if (const auto typed = m_typed.constFind(field); typed != m_typed.cend()) { return *typed; }
    if (isReport(field)) {
        const auto [mode, submode] = modeNow();
        const QString now = ContactFields::modeName(mode, submode);
        if (now == u"FT8" || now == u"FT4") { return QStringLiteral("-10"); }
        const QString in = group();
        return in == u"CW" || in == u"DATA" ? QStringLiteral("599") : QStringLiteral("59");
    }
    if (field == u"SRX_STRING") { return m_contestRun->expected(m_call, m_earlier); }
    if (field == u"COMMENT") { return modeComment(); }
    if (const QString spotted = m_fromSpot.value(field); !spotted.isEmpty()) { return spotted; }
    const QString logged = m_fromLog.value(field);
    return logged.isEmpty() ? m_fromQrz.value(field) : logged;
}

void ContactInProgress::setRadio(const RadioNow& radio)
{
    if (radio == m_radio) { return; }
    if (radio.mode != m_radio.mode || radio.submode != m_radio.submode || radio.comment != m_radio.comment) {
        m_otherMode.clear();
        if (m_replaced) { m_replaced->otherMode.clear(); }
    }
    m_radio = radio;
    askLog();
    emit changed();
}

void ContactInProgress::setRadioReader(std::function<RadioNow()> reader)
{
    m_reader = std::move(reader);
    if (!m_reader) {
        m_radioTimer.stop();
        return;
    }
    m_radioTimer.start();
    readRadio();
}

void ContactInProgress::readRadio()
{
    if (m_reader) { setRadio(m_reader()); }
}

void ContactInProgress::setLocation(const QString& id)
{
    m_locationId = id.trimmed();
    m_location = {};
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (m_locationId.isEmpty() || !log) { return; }
    log->ask<QJsonObject>(this, [id = m_locationId](LogbookStore& store) {
        const QVector<QJsonObject> all = store.locations();
        const auto found = std::find_if(all.cbegin(), all.cend(),
                                        [&id](const QJsonObject& row) { return row.value("id").toString() == id; });
        return found == all.cend() ? QJsonObject() : *found;
    }, [this, id = m_locationId](const QJsonObject& row) {
        if (id != m_locationId) { return; }
        m_location = row;
        emit changed();
    });
}

StationPlaces* ContactInProgress::stationPlaces() const { return m_stationPlaces; }

void ContactInProgress::setStationPlaces(StationPlaces* places)
{
    m_stationPlaces = places;
    const auto follow = [this] {
        setLocation(m_stationPlaces->inUse());
        emit changed();
    };
    connect(places, &StationPlaces::changed, this, follow);
    follow();
}

void ContactInProgress::setContest(const QString& id, const QDateTime& from)
{
    m_contest = id.trimmed().toUpper();
    m_contestFrom = m_contest.isEmpty() ? QDateTime() : from;
    askLog();
    emit changed();
}

void ContactInProgress::clear()
{
    m_call.clear();
    m_typed.clear();
    m_otherMode.clear();
    m_replaced.reset();
    forgetStation();
    emit changed();
    emit cleared();
}

// ---- alerts ---------------------------------------------------------------

void ContactInProgress::setAlerts(const QVector<AlertRule>& rules)
{
    if (rules == m_alerts) { return; }
    m_alerts = rules;
    emit changed();
}

void ContactInProgress::setAlertNotice(const QString& words)
{
    if (words == m_alertNotice) { return; }
    m_alertNotice = words;
    emit changed();
}

QString ContactInProgress::alert() const
{
    if (m_call.isEmpty()) { return m_alertNotice; }
    if (!m_logKnown) { return {}; }
    RankedSpot station;
    station.call = m_call;
    station.country = m_worked.country;
    station.band = band();
    const auto [mode, submode] = modeNow();
    station.modeGroup = group();
    station.mode = station.modeGroup == u"DATA" ? ContactFields::modeName(mode, submode) : mode; // "FT4", as a spot has it.
    station.need = SpotRanking::rank(m_worked);
    for (const AlertRule& rule : m_alerts) {
        if (rule.on && rule.matches(station)) { return rule.name; }
    }
    return {};
}

// ---- logging --------------------------------------------------------------

LogEntry ContactInProgress::entryNow() const
{
    LogEntry entry;
    entry.call = m_call;
    entry.timeOn = m_now().toUTC();
    entry.band = band();
    entry.mode = modeNow().first;
    entry.freqMHz = m_radio.known ? static_cast<double>(m_radio.hz) / 1e6 : 0.0;
    entry.gridSquare = value(QStringLiteral("GRIDSQUARE")).trimmed();
    return entry;
}

QString ContactInProgress::problem() const
{
    if (!m_logbook || !m_logbook->log()) { return tr("Pair with the Core to use its logbook."); }
    const bool noMode = modeNow().first.isEmpty();
    if (m_radio.known && noMode) { return tr("Choose the mode of this contact."); }
    if (noMode || (!m_radio.known && m_band.isEmpty())) { return tr("Choose a band and mode."); }
    if (const QStringList wrong = ContactFields::problems(entryNow()); !wrong.isEmpty()) { return wrong.first(); }
    return m_contestRun->isRunning()
        ? Contests::exchangeProblem(m_contestRun->session().contest, value(QStringLiteral("SRX_STRING"))) : QString();
}

QString ContactInProgress::notice() const
{
    return m_logbook ? m_logbook->document().value("problem").toString() : QString();
}

void ContactInProgress::log()
{
    if (m_saving) { return; }
    readRadio();
    if (const QString why = problem(); !why.isEmpty()) {
        emit notLogged(why);
        return;
    }
    const QDateTime at = m_now().toUTC();
    ContactChange contact;
    contact.uid = QUuid::createUuid();
    contact.action = LogAction::Add;
    const auto put = [&contact](const QString& field, const QString& text) {
        if (!text.trimmed().isEmpty()) { contact.fields.insert(field, text.trimmed()); }
    };
    put("CALL", m_call);
    put("QSO_DATE", at.toString(QStringLiteral("yyyyMMdd")));
    put("TIME_ON", at.toString(QStringLiteral("HHmmss")));
    for (const char* field : {"FREQ", "BAND", "MODE", "SUBMODE", "RST_SENT", "RST_RCVD", "NAME", "GRIDSQUARE", "QTH",
                              "STATE", "CNTY", "POTA_REF", "SOTA_REF", "COMMENT"}) {
        put(QString::fromLatin1(field), value(QString::fromLatin1(field)));
    }
    if (picksMode()) { // Picked by the name operators use, and saved as ADIF has it.
        const auto [mode, submode] = ContactFields::modeNamed(m_mode);
        put("MODE", mode);
        put("SUBMODE", submode);
    }
    // A slice on another band is one the operator also listens to, and not where
    // this station is.
    if (m_radio.known && m_radio.rxHz > 0) {
        const double mhz = static_cast<double>(m_radio.rxHz) / 1e6;
        if (const QString on = ContactFields::bandOf(mhz); !on.isEmpty() && on == m_radio.band) { put("FREQ_RX", QString::number(mhz, 'f', 6)); }
    }
    for (auto it = m_typed.cbegin(); it != m_typed.cend(); ++it) { put(it.key(), it.value()); }
    if (contact.fields.contains("GRIDSQUARE")) {
        contact.fields["GRIDSQUARE"] = ContactFields::normalized("GRIDSQUARE", contact.fields.value("GRIDSQUARE"));
    }
    put("CONTEST_ID", m_contest);
    put(QString::fromLatin1(ContactFields::kLocation), m_locationId);
    // Without a saved location, what the settings say of the station.
    const QString from = m_location.value("callsign").toString().trimmed().toUpper();
    put("STATION_CALLSIGN", from.isEmpty() ? ActivationInProgress::ownCall() : from);
    const QString home = AppSettings::instance().value(QStringLiteral("User/GridSquare")).toString().trimmed();
    if (!m_locationId.isEmpty()) {
        put("MY_GRIDSQUARE", m_location.value("grid").toString());
    } else if (GreatCircle::fromMaidenhead(home)) {
        put("MY_GRIDSQUARE", ContactFields::normalized("MY_GRIDSQUARE", home));
    }
    const double watts = m_radio.watts > 0 ? m_radio.watts : m_location.value("watts").toDouble();
    if (watts > 0) { put("TX_PWR", QString::number(watts)); }
    // From a park or a summit: with its grid, and never with the location's.
    m_activation->addTo(contact.fields);

    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.title = tr("Logged %1").arg(m_call);
    set.madeAt = at;
    m_saving = true;
    if (!m_contestRun->isRunning()) {
        set.changes = {contact};
        emit changed();
        save(set);
        return;
    }
    const QHash<QString, QString> more = m_contestRun->fields(value(QStringLiteral("SRX_STRING")));
    for (auto it = more.cbegin(); it != more.cend(); ++it) { put(it.key(), it.value()); }
    set.changes = {contact};
    emit changed();
    m_contestRun->takeNumber([this, set](int number) mutable {
        if (number > 0) { set.changes.first().fields.insert(QStringLiteral("STX"), QString::number(number)); }
        save(set);
    });
}

void ContactInProgress::save(const ChangeSet& set)
{
    const auto failed = [this](const QString& why) {
        m_saving = false;
        emit changed();
        emit notLogged(why);
    };
    if (!m_logbook) { // It went away while the contact waited for its number.
        failed(tr("The contact could not be saved."));
        return;
    }
    const ContactChange& contact = set.changes.first();
    m_logbook->apply(set, [self = QPointer<ContactInProgress>(this), uid = contact.uid, call = contact.fields.value("CALL"),
                           typed = m_typed, otherMode = m_otherMode](const ApplyResult& result) {
        if (!self) { return; }
        self->m_saving = false;
        if (result.status == ApplyResult::Status::Refused || result.status == ApplyResult::Status::Failed) {
            emit self->changed();
            emit self->notLogged(result.reason.isEmpty() ? tr("The contact could not be saved.") : result.reason);
            return;
        }
        if (self->m_replaced && self->m_replaced->call == call) { self->m_replaced.reset(); }
        if (self->m_call == call) {
            const auto before = self->m_replaced; // Its contact is still to be logged.
            self->clear();
            self->m_replaced = before;
            if (before) { emit self->changed(); }
        } else {
            // The next callsign is there already. What belonged to this contact goes.
            for (auto it = typed.cbegin(); it != typed.cend(); ++it) {
                if (self->m_typed.value(it.key()) == it.value()) { self->m_typed.remove(it.key()); }
            }
            if (self->m_otherMode == otherMode) { self->m_otherMode.clear(); }
            self->askLog();
            emit self->changed();
        }
        emit self->logged(uid);
    });
}

// ---- what the log has -----------------------------------------------------

// One question at a time, and the latest one after it: a fast typist does not
// queue up work on the log.
void ContactInProgress::askLog()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log || m_call.isEmpty()) { return; }
    if (m_asking) {
        m_askAgain = true;
        return;
    }
    const Question question{m_call, band(), group(), m_contest, value(QStringLiteral("STATE")), m_contestFrom};
    if (m_answered == question) { return; }
    m_asking = true;
    m_askAgain = false;
    log->ask<Answer>(this, [question, now = m_now()](LogbookStore& store) {
        Answer out;
        out.worked = store.worked(question.call, question.band, question.group, now, question.contest, question.state,
                                  question.from);
        out.ok = store.error().isEmpty();
        out.earlier = store.earlierWith(question.call, -1);
        out.ok = out.ok && store.error().isEmpty();
        out.on = store.workedOn(out.worked.country);
        return out;
    }, [this, question, log = QPointer<LogbookWorker>(log)](const Answer& answer) {
        if (!m_logbook || m_logbook->log() != log) {
            m_asking = false;
            askLog();
            return;
        }
        m_asking = false;
        if (question.call == m_call) {
            m_answered = question;
            m_logKnown = answer.ok;
            m_worked = answer.worked;
            m_earlier = answer.earlier;
            m_workedOn = answer.on;
            m_fromLog.clear();
            for (const QString& field : details()) {
                for (const LogContact& contact : answer.earlier) {
                    const QString text = contact.field(field).trimmed();
                    if (text.isEmpty()) { continue; }
                    m_fromLog.insert(field, text);
                    break;
                }
            }
            emit changed();
        }
        // Also for the state that only now is known.
        askLog();
    });
}

QString ContactInProgress::sentence() const
{
    if (m_call.isEmpty() || !m_logKnown) { return {}; }
    const QString now = band();
    if (m_earlier.isEmpty()) {
        return m_worked.newCountry && !m_worked.country.isEmpty()
            ? tr("Your first contact with %1.").arg(m_worked.country) : tr("Your first contact with them.");
    }
    const auto same = [&](const LogContact& contact, bool withMode) {
        return ContactFields::normalized("BAND", contact.field("BAND")) == now
            && (!withMode || ContactFields::modeGroup(contact.entry.mode, contact.entry.submode) == group());
    };
    const auto any = [&](bool withMode) {
        return std::any_of(m_earlier.cbegin(), m_earlier.cend(), [&](const LogContact& c) { return same(c, withMode); });
    };
    const QString last = QLocale().toString(m_earlier.first().entry.timeOn.toUTC().date(), QStringLiteral("d MMM yyyy"));
    const QString before = m_earlier.size() == 1
        ? tr("Worked once, on %1.").arg(last) : tr("Worked %1 times, last on %2.").arg(m_earlier.size()).arg(last);
    if (now.isEmpty() || group().isEmpty()) { return before; }
    if (!any(false)) { return tr("Your first %1 contact with them. %2").arg(now, before); }
    if (!any(true)) {
        const QString in = group() == u"PHONE" ? tr("phone") : group() == u"CW" ? tr("CW") : tr("data");
        return tr("Your first %1 %2 contact with them. %3").arg(now, in, before);
    }
    return before;
}

QStringList ContactInProgress::blanksOf(const LogContact& contact) const
{
    QStringList out;
    for (const QString& field : details()) {
        if (contact.field(field).trimmed().isEmpty() && !value(field).trimmed().isEmpty()) { out.append(field); }
    }
    return out;
}

void ContactInProgress::fill(const LogContact& contact, std::function<void(ApplyResult)> done)
{
    const QStringList blanks = blanksOf(contact);
    if (blanks.isEmpty() || !m_logbook) { return; }
    ContactChange change;
    change.uid = contact.uid;
    change.baseRev = contact.rev;
    for (const QString& field : blanks) { change.fields.insert(field, value(field).trimmed()); }
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.groupId = set.opId;
    set.title = tr("Filled in details of %1").arg(contact.entry.call);
    set.madeAt = m_now().toUTC();
    set.changes = {change};
    m_logbook->apply(set, [self = QPointer<ContactInProgress>(this), group = set.groupId, turn = m_turn,
                           done = std::move(done)](const ApplyResult& result) {
        if (!self) { return; }
        if (result.status != ApplyResult::Status::Refused && result.status != ApplyResult::Status::Failed
            && turn == self->m_turn) {
            self->m_filled = group;
            emit self->changed();
        }
        if (done) { done(result); }
    });
}

void ContactInProgress::undoFill(std::function<void(ApplyResult)> done)
{
    if (!m_logbook || m_filled.isNull()) { return; }
    m_logbook->undo(std::exchange(m_filled, {}), std::move(done));
    emit changed();
}

// ---- what QRZ has ---------------------------------------------------------

void ContactInProgress::lookUpNow()
{
    m_lookupTimer.stop();
    if (!m_call.isEmpty() && m_lookup != Lookup::Found) { ask(m_call, true); }
}

void ContactInProgress::ask(const QString& call, bool byHand)
{
    if (call.isEmpty()) { return; }
    m_lookup = Lookup::Waiting;
    m_lookupProblem.clear();
    emit changed();
    const auto elsewhere = [this, call, byHand](const QString& why) {
        m_fromCore = false;
        if (m_fallback && m_fallback(call, byHand)) { return; }
        answerLookup(call, false, {}, why);
    };
    if (!m_logbook || m_logbook->state() != LogbookAccess::State::Ready) {
        elsewhere(m_logbook ? m_logbook->unavailableReason() : QString());
        return;
    }
    m_logbook->ask({{"type", "lookup"}, {"call", call}, {"photo", false}},
                   [self = QPointer<ContactInProgress>(this), call, turn = m_turn, elsewhere](const QJsonObject& reply) {
        if (!self || turn != self->m_turn) { return; }
        if (!reply.value("ok").toBool()) {
            elsewhere(reply.value("reason").toString());
            return;
        }
        self->m_fromCore = true;
        const bool found = reply.value("found").toBool();
        self->answerLookup(call, found, reply.value("record").toObject(), reply.value("problem").toString());
        if (found && !self->m_record.value("photoUrl").toString().isEmpty()) { self->askPhoto(call); }
    });
}

void ContactInProgress::askPhoto(const QString& call)
{
    m_logbook->ask({{"type", "lookup"}, {"call", call}, {"photo", true}},
                   [self = QPointer<ContactInProgress>(this), call, turn = m_turn](const QJsonObject& reply) {
        if (!self || turn != self->m_turn) { return; }
        self->setPhoto(call, QByteArray::fromBase64(reply.value("photo").toString().toLatin1()));
    });
}

void ContactInProgress::answerLookup(const QString& call, bool found, const QJsonObject& record, const QString& problem)
{
    if (call.trimmed().toUpper() != m_call || m_call.isEmpty()) { return; }
    m_lookup = found ? Lookup::Found : problem.isEmpty() ? Lookup::NotFound : Lookup::Failed;
    m_lookupProblem = problem;
    m_record = found ? record : QJsonObject();
    m_fromQrz = found ? detailsIn(record, m_call) : QHash<QString, QString>();
    askLog(); // The state may be news.
    emit changed();
}

void ContactInProgress::setPhoto(const QString& call, const QByteArray& image)
{
    if (call.trimmed().toUpper() != m_call || image.isEmpty()) { return; }
    m_photo = image;
    emit changed();
}

std::optional<GeoPosition> ContactInProgress::position() const
{
    if (m_call.isEmpty()) { return std::nullopt; }
    const QString grid = QStringLiteral("GRIDSQUARE");
    if (origin(grid) == Origin::Typed) {
        if (const auto at = GreatCircle::fromMaidenhead(value(grid).trimmed())) { return at; }
    }
    // QRZ has where the station lives.
    if (ContactFields::isAtSeaOrInTheAir(m_call)) { return std::nullopt; }
    const auto text = [this](const char* key) { return m_record.value(QLatin1StringView(key)).toString(); };
    if (const auto at = QrzBeam::position({text("lat"), text("lon"), text("grid")})) { return at; }
    if (const auto at = GreatCircle::fromMaidenhead(value(grid).trimmed())) { return at; }
    return ContactFields::positionOf(m_call);
}

} // namespace NereusSDR
