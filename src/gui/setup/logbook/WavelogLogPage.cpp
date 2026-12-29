// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#include "WavelogLogPage.h"

#include "core/AppSettings.h"
#include "core/logbook/ServiceQueue.h"
#include "core/wavelog/WavelogCredentials.h"
#include "core/wavelog/WavelogSync.h"
#include "core/wavelog/WavelogV2Client.h"
#include "gui/logbook/FlowLayout.h"
#include "gui/logbook/LogbookLook.h"
#include "models/RadioModel.h"
#include "models/logbook/LogbookAccess.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QTimer>

#include <algorithm>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;
using Look = ServiceStrip::Look;

namespace {

const QString kWavelog = QStringLiteral("wavelog");
const QString kNotSent = QStringLiteral("doNotSend");
const QString kNotChosen = QStringLiteral("0");
constexpr auto kRadioName = "Wavelog/RadioName";
constexpr auto kRadioOn = "Wavelog/Enabled";
constexpr qsizetype kSamples = 3;

QCheckBox* makeBox(const QString& name, QWidget* parent)
{
    auto* const box = new QCheckBox(parent);
    box->setObjectName(name);
    box->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kCheckBoxStyle), box)
                       + WorkspacePreview::lookQss(Style::darkPageDisabledRules(), box));
    return box;
}

// "K1ABCD, K2EFGH and 4 more"
QString someCalls(const QJsonArray& samples, int all)
{
    QStringList calls;
    for (qsizetype i = 0; i < std::min(samples.size(), kSamples); ++i) { calls << samples.at(i).toObject().value("call").toString(); }
    if (calls.isEmpty()) { return {}; }
    return all > calls.size() ? WavelogLogPage::tr("%1 and %2 more").arg(calls.join(QStringLiteral(", "))).arg(all - calls.size())
                              : calls.join(QStringLiteral(", "));
}

} // namespace

WavelogLogPage::WavelogLogPage(RadioModel* model, WavelogSync* sync, QWidget* parent)
    : ServicePage(tr("Wavelog"), model, {kWavelog, QStringLiteral("qrz")}, parent), m_sync(sync)
{
    buildConnection();
    buildSync();
    buildLocations();
    buildFirstLook();
    buildRadio();
    refresh();
}

// ---- the address and the key ------------------------------------------------

void WavelogLogPage::buildConnection()
{
    QVBoxLayout* const column = section(tr("Connection"), runsOnCore(isRemote()));
    m_strip = strip(column, kWavelog);
    m_form = new SignInForm(kWavelog, {{QStringLiteral("server"), tr("Address"), QStringLiteral("https://log.example.org"), false},
                                       {QStringLiteral("key"), tr("Key"), tr("Starts with wl2_"), true}}, column->parentWidget());
    column->addWidget(m_form);
    connect(m_form, &SignInForm::testWanted, this, [this](const QJsonObject& entered) {
        if (entered.isEmpty()) {
            test(true);
        } else {
            trySignIn(entered);
        }
    });
    connect(m_form, &SignInForm::signOutWanted, this, [this] {
        m_form->setBusy(true);
        ask(kWavelog, QStringLiteral("signOut"), {}, [this](const QJsonObject& answer) {
            m_form->setBusy(false);
            const bool ok = answer.value("ok").toBool();
            m_form->say(ok ? tr("Wavelog is disconnected. Your log is unchanged.") : reasonIn(answer), !ok);
            if (ok) {
                m_locations = {};
                m_locationsAsked = false;
                m_seen = false;
                takeStations({});
            }
            askAgain();
        });
    });

    m_weakerLine = new QWidget(column->parentWidget());
    auto* const weaker = new QHBoxLayout(m_weakerLine);
    weaker->setContentsMargins(0, 0, 0, 0);
    QPushButton* const useIt = button(weaker, QStringLiteral("wavelogUseWeaker"), tr("Use the new key anyway"));
    weaker->addStretch(1);
    m_weakerLine->hide();
    column->addWidget(m_weakerLine);
    connect(useIt, &QPushButton::clicked, this, [this] {
        const QJsonObject key = std::exchange(m_weaker, {});
        if (!key.isEmpty()) { keep(key); }
    });
    connect(m_form, &SignInForm::edited, this, [this] {
        m_weaker = {};
        m_weakerLine->hide();
    });

    m_stationLine = new QWidget(column->parentWidget());
    auto* const line = new QHBoxLayout(m_stationLine);
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(8);
    QLabel* const label = makeLabel(QStringLiteral("fieldLabel"), 12, Style::kTextSecondary, m_stationLine);
    label->setText(tr("Wavelog location"));
    label->setMinimumWidth(120);
    line->addWidget(label);
    m_station = new QComboBox(m_stationLine);
    m_station->setObjectName(QStringLiteral("wavelogStation"));
    m_station->setAccessibleName(tr("Wavelog location for contacts that name none"));
    m_station->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle), m_station)
                             + WorkspacePreview::lookQss(Style::darkPageDisabledRules(), m_station));
    m_station->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_station->setMinimumContentsLength(26);
    line->addWidget(m_station);
    QLabel* const more = makeLabel(QStringLiteral("stationMore"), 12, Style::kTextSecondary, m_stationLine);
    more->setText(tr("for contacts that name none"));
    line->addWidget(more, 1);
    column->addWidget(m_stationLine);
    connect(m_station, &QComboBox::activated, this, [this] {
        const int station = m_station->currentData().toInt();
        if (station <= 0) { return; }
        // What is typed now, which may be another key than the one that was tested.
        if (!m_entered.isEmpty() && m_form->isEntering()) {
            trySignIn(m_form->typed());
            return;
        }
        m_seen = false;
        ask(kWavelog, QStringLiteral("set"), {{"station", station}}, [this](const QJsonObject& answer) {
            if (!answer.value("ok").toBool()) { m_form->say(reasonIn(answer), true); }
            askAgain();
        });
    });

    m_help = words(column, QStringLiteral("wavelogKeyHelp"),
                   tr("In Wavelog, open your account menu and choose API Keys. Under API Tokens (API v2), make a token and tick these five:"));
    auto* const list = new QWidget(column->parentWidget());
    auto* const flow = new FlowLayout(list, 14);
    for (const QString& scope : WavelogV2Client::neededPermissions()) {
        QLabel* const one = makeLabel(QStringLiteral("wavelogPermission"), 12, Style::kTextPrimary, list);
        flow->addWidget(one);
        m_permissions.append({scope, one});
    }
    column->addWidget(list);
    words(column, QStringLiteral("wavelogKeyOnce"), tr("Wavelog shows it only once, so copy it straight into Key above."));
    takeStations({});
}

// The stations of a key, and what the key may do. Nothing when it is not known.
void WavelogLogPage::takeStations(const QJsonObject& answer)
{
    const QSignalBlocker quiet(m_station);
    const int before = m_station->currentData().toInt();
    m_station->clear();
    for (const QJsonValue& value : answer.value("stations").toArray()) {
        m_station->addItem(value.toObject().value("name").toString(), value.toObject().value("id").toInt());
    }
    m_station->setCurrentIndex(m_station->findData(before));
    const bool known = answer.value("permissions").isArray();
    QStringList has;
    for (const QJsonValue& value : answer.value("permissions").toArray()) { has << value.toString(); }
    for (const auto& [scope, label] : std::as_const(m_permissions)) {
        const QString name = WavelogV2Client::permissionName(scope);
        const bool allowed = has.contains(scope);
        setWords(label, !known ? QStringLiteral("•  ") + name : allowed ? QStringLiteral("✓  ") + name
                                                              : tr("✗  %1 (missing)").arg(name));
        label->setProperty("allowed", known ? QVariant(allowed) : QVariant());
        const QColor color = !known ? LogbookLook::colour(Style::kTextPrimary, "text")
                                    : ServiceStrip::colour(allowed ? Look::Working : Look::Broken);
        label->setStyleSheet(QStringLiteral("QLabel { color: %1; background: transparent; }").arg(color.name()));
    }
}

void WavelogLogPage::test(bool byOperator)
{
    m_tested = true;
    if (byOperator) {
        m_form->setBusy(true);
        m_form->say(tr("Asking Wavelog…"), false);
    }
    ask(kWavelog, QStringLiteral("test"), {}, [this, byOperator](const QJsonObject& answer) {
        const bool ok = answer.value("ok").toBool();
        if (byOperator) {
            m_form->setBusy(false);
            m_form->say(ok ? tr("It works.") : reasonIn(answer), !ok);
        }
        if (ok || answer.contains("permissions")) { takeStations(answer); }
        refresh();
        if (byOperator) { askAgain(); }
    });
}

void WavelogLogPage::failed(const QJsonObject& answer)
{
    m_form->setBusy(false);
    m_form->clearSecret();
    const bool before = stateOf(kWavelog).value("signedIn").toBool();
    m_form->say(reasonIn(answer) + (before ? u' ' + tr("The one from before is still in use.") : QString()), true);
    askAgain();
}

// `whole` has the station too. A key that can do less than the one in use is
// kept only after the operator has read what it lacks.
void WavelogLogPage::keep(const QJsonObject& whole)
{
    m_weakerLine->hide();
    m_form->setBusy(true);
    ask(kWavelog, QStringLiteral("signIn"), whole, [this, whole, station = whole.value("station").toInt()](const QJsonObject& answer) {
        if (answer.value("weaker").toBool()) {
            m_form->setBusy(false);
            m_form->say(reasonIn(answer), true); // Says that the one from before stays in use.
            m_weaker = whole;
            m_weaker.insert("weaker", true);
            m_weakerLine->show();
            return;
        }
        if (!answer.value("ok").toBool()) {
            failed(answer);
            return;
        }
        m_form->setBusy(false);
        const QString note = answer.value("note").toString();
        // A key that lacks something is of use too, so it is kept, and named.
        QStringList lacks;
        const QJsonArray has = answer.value("permissions").toArray();
        for (const auto& [scope, label] : std::as_const(m_permissions)) {
            if (answer.contains("permissions") && !has.contains(scope)) { lacks << WavelogV2Client::permissionName(scope); }
        }
        const bool isOff = !answer.value("enabled").toBool(true);
        const QString said = lacks.isEmpty() ? tr("It works, and is saved.")
                                             : tr("It is saved, but the key lacks: %1.").arg(lacks.join(QStringLiteral(", ")));
        m_form->say(said + (isOff ? u' ' + tr("Sending and receiving is still off.") : QString())
                         + (note.isEmpty() ? QString() : u' ' + note), !lacks.isEmpty());
        // Only a window of another computer's Core still needs it, for the
        // radio's frequency and mode.
        m_forHere = isRemote() ? m_entered : QJsonObject();
        m_entered = {};
        m_form->done();
        m_seen = false;
        m_locationsAsked = false;
        m_station->setCurrentIndex(m_station->findData(station));
        m_tested = false;
        askAgain();
    });
}

// Tries the key, and keeps it once a station location is chosen. When there is
// only one, or the one in use is there too, it is not asked about.
void WavelogLogPage::trySignIn(const QJsonObject& entered)
{
    const bool same = entered == m_entered;
    const int chosen = same ? m_station->currentData().toInt() : 0;
    m_entered = entered;
    m_form->setBusy(true);
    m_form->say(tr("Asking Wavelog…"), false);
    m_weaker = {};
    m_weakerLine->hide();
    const auto keepAt = [this, entered](int station) {
        QJsonObject whole = entered;
        whole.insert("station", station);
        whole.insert("enabled", true); // For the first one. After that the Core keeps what the operator chose.
        keep(whole);
    };
    if (chosen > 0) {
        keepAt(chosen);
        return;
    }
    ask(kWavelog, QStringLiteral("test"), entered, [this, keepAt](const QJsonObject& answer) {
        if (!answer.value("ok").toBool()) {
            if (answer.contains("permissions")) { takeStations(answer); }
            failed(answer);
            return;
        }
        const int now = stateOf(kWavelog).value("station").toInt();
        takeStations(answer);
        const int station = m_station->count() == 1 ? m_station->itemData(0).toInt() : m_station->findData(now) >= 0 ? now : 0;
        if (station > 0) {
            m_station->setCurrentIndex(m_station->findData(station));
            keepAt(station);
            return;
        }
        m_form->setBusy(false);
        const bool none = m_station->count() == 0;
        m_form->say(none ? tr("This key works, but this Wavelog has no location. Make one there first.")
                         : tr("This key works. Choose the Wavelog location, and it is saved."), none);
        m_station->setPlaceholderText(tr("Choose a Wavelog location"));
        refresh();
        m_stationLine->show();
        m_station->setEnabled(!none);
        m_station->setFocus();
    });
}

// ---- both logs in step ---------------------------------------------------------

void WavelogLogPage::buildSync()
{
    QVBoxLayout* const column = section(tr("Keeping both logs in step"));
    m_both = new ServiceSwitch(QStringLiteral("wavelogBoth"), tr("Send and receive contacts by itself"), {}, column->parentWidget());
    column->addWidget(m_both);
    connect(m_both, &ServiceSwitch::pressed, this, [this](bool on) {
        ask(kWavelog, QStringLiteral("set"), {{"enabled", on}}, [this](const QJsonObject& answer) {
            const bool ok = answer.value("ok").toBool();
            setWords(m_said, ok ? QString() : reasonIn(answer));
            m_locationsAsked = false;
            if (!ok) { refresh(); }
            askAgain();
        });
    });
    words(column, QStringLiteral("wavelogRules"),
          tr("If the same detail was changed in both places, you pick. Something deleted in Wavelog is never deleted here until you say so."));
    auto* const line = new QHBoxLayout;
    line->setSpacing(6);
    m_check = button(line, QStringLiteral("wavelogCheckNow"), tr("Check now"));
    m_retry = button(line, QStringLiteral("wavelogRetry"), tr("Try again now"));
    m_questions = button(line, QStringLiteral("wavelogQuestions"), {}, true);
    line->addStretch(1);
    column->addLayout(line);
    m_checked = words(column, QStringLiteral("wavelogChecked"));
    m_said = words(column, QStringLiteral("wavelogSyncSaid"), {}, false);
    connect(m_questions, &QPushButton::clicked, this, [this] { emit panelWanted(QStringLiteral("sync")); });
    connect(m_retry, &QPushButton::clicked, this, [this] {
        ask(kWavelog, QStringLiteral("retry"), {}, [this](const QJsonObject& answer) {
            setWords(m_said, answer.value("ok").toBool() ? answer.value("note").toString() : reasonIn(answer));
            askAgain();
        });
    });
    connect(m_check, &QPushButton::clicked, this, [this] {
        m_checking = true;
        setWords(m_said, tr("Reading Wavelog's log…"));
        refresh();
        ask(kWavelog, QStringLiteral("checkNow"), {}, [this](const QJsonObject& answer) {
            m_checking = false;
            QStringList came;
            const auto add = [&came, &answer](const char* name, const QString& one, const QString& many) {
                const int count = answer.value(QLatin1String(name)).toInt();
                if (count > 0) { came << (count == 1 ? one : many.arg(count)); }
            };
            add("added", tr("1 contact added."), tr("%1 contacts added."));
            add("corrected", tr("1 contact corrected."), tr("%1 contacts corrected."));
            add("broughtBack", tr("1 contact brought back."), tr("%1 contacts brought back."));
            add("questions", tr("1 new question for you."), tr("%1 new questions for you."));
            if (const QString note = answer.value("note").toString(); !note.isEmpty()) { came << note; }
            setWords(m_said, !answer.value("ok").toBool() ? reasonIn(answer)
                             : came.isEmpty() ? tr("Nothing new.") : came.join(u' '));
            askAgain();
            refresh();
        });
    });
}

// ---- locations -------------------------------------------------------------------

void WavelogLogPage::buildLocations()
{
    QVBoxLayout* const column = section(tr("Locations"));
    m_places = new LocationTable(QStringLiteral("wavelogPlaces"), tr("It goes to"), column->parentWidget());
    column->addWidget(m_places);
    m_placesSaid = words(column, QStringLiteral("wavelogPlacesSaid"), {}, false);
    m_placesHelp = words(column, QStringLiteral("wavelogPlacesHelp"));
    auto* const line = new QHBoxLayout;
    QPushButton* const edit = button(line, QStringLiteral("wavelogEditPlaces"), tr("Edit locations…"));
    line->addStretch(1);
    column->addLayout(line);
    connect(edit, &QPushButton::clicked, this, [this] { emit panelWanted(QStringLiteral("locations")); });
    connect(m_places, &LocationTable::chosen, this, [this](const QString& id, const QVariant& value) {
        const QString to = value.toString();
        const QJsonValue sent = to == kNotChosen ? QJsonValue() : to == kNotSent ? QJsonValue(to) : QJsonValue(to.toInt());
        ask(kWavelog, QStringLiteral("mapLocations"), {{"map", QJsonObject{{id, sent}}}}, [this](const QJsonObject& answer) {
            const bool ok = answer.value("ok").toBool();
            setWords(m_placesSaid, ok ? tr("Saved.") : reasonIn(answer));
            m_seen = false; // Which contacts go has changed.
            askLocations();
            refresh();
        });
    });
}

void WavelogLogPage::askLocations()
{
    m_locationsAsked = true;
    ask(kWavelog, QStringLiteral("locations"), {}, [this](const QJsonObject& answer) {
        if (answer.value("ok").toBool()) {
            m_locations = answer;
        } else {
            setWords(m_placesSaid, reasonIn(answer));
        }
        refresh();
    });
}

// ---- the first look -----------------------------------------------------------------

void WavelogLogPage::buildFirstLook()
{
    QVBoxLayout* const column = section(tr("First look at both logs"));
    m_lookBox = column->parentWidget();
    words(column, QStringLiteral("wavelogLookHelp"),
          tr("Counts what is the same and what is not. Looking changes nothing, here or there."));
    auto* line = new QHBoxLayout;
    m_look = button(line, QStringLiteral("wavelogLook"), tr("Look at both logs"));
    line->addStretch(1);
    column->addLayout(line);
    m_lookSaid = words(column, QStringLiteral("wavelogLookSaid"), {}, false);
    m_counts = words(column, QStringLiteral("wavelogCounts"), {}, false);
    m_bringIn = makeBox(QStringLiteral("wavelogBringIn"), m_lookBox);
    m_send = makeBox(QStringLiteral("wavelogSendThere"), m_lookBox);
    column->addWidget(m_bringIn);
    column->addWidget(m_send);
    line = new QHBoxLayout;
    m_match = button(line, QStringLiteral("wavelogMatch"), tr("Match the logs"), true);
    line->addStretch(1);
    column->addLayout(line);
    words(column, QStringLiteral("wavelogMatchHelp"), tr("Your log is backed up first. What differs becomes a question for you."));
    connect(m_look, &QPushButton::clicked, this, &WavelogLogPage::lookNow);
    connect(m_match, &QPushButton::clicked, this, &WavelogLogPage::match);
}

void WavelogLogPage::startFirstLook()
{
    m_lookSoon = true;
    refresh();
    // Once the page is laid out.
    QTimer::singleShot(0, this, [this] {
        if (auto* const area = findChild<QScrollArea*>()) { area->ensureWidgetVisible(m_lookBox, 0, 0); }
    });
}

void WavelogLogPage::lookNow()
{
    m_lookSoon = false;
    m_looking = true;
    m_seen = false;
    setWords(m_lookSaid, tr("Reading both logs. A large log takes a minute or more."));
    refresh();
    ask(kWavelog, QStringLiteral("firstLook"), {}, [this](const QJsonObject& answer) {
        m_looking = false;
        if (answer.value("ok").toBool()) {
            setWords(m_lookSaid, {});
            showLook(answer);
        } else {
            setWords(m_lookSaid, reasonIn(answer));
            if (answer.value("unanswered").toBool()) { askAgain(); }
        }
        refresh();
    });
}

void WavelogLogPage::showLook(const QJsonObject& look)
{
    m_seen = true;
    m_seenFor = stateOf(kWavelog).value("address").toString() + u'#' + QString::number(stateOf(kWavelog).value("station").toInt());
    const QJsonObject samples = look.value("samples").toObject();
    const auto count = [&look](const char* name) { return look.value(QLatin1String(name)).toInt(); };
    QStringList lines{tr("Your log has %1. Wavelog has %2.").arg(contacts(count("here")), contacts(count("wavelog"))),
                      tr("The same in both: %1").arg(contacts(count("same")))};
    const auto line = [&lines, &samples](const QString& words, int number, const char* name) {
        const QString some = someCalls(samples.value(QLatin1String(name)).toArray(), number);
        lines << words.arg(contacts(number)) + (some.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(some));
    };
    line(tr("Only in Wavelog: %1"), count("onlyWavelog"), "onlyWavelog");
    line(tr("Only here: %1"), count("onlyHere"), "onlyHere");
    line(tr("Different: %1"), count("different"), "different");
    const QJsonObject unsure = look.value("unsure").toObject();
    if (const int here = unsure.value("here").toInt(), there = unsure.value("wavelog").toInt(); here + there > 0) {
        lines << tr("Not certain enough to match, and left alone: %1 here, %2 in Wavelog").arg(here).arg(there);
    }
    if (count("doNotSend") > 0) { lines << tr("From a location you do not send: %1").arg(contacts(count("doNotSend"))); }
    QStringList unmapped;
    for (const QJsonValue& value : look.value("unmapped").toArray()) {
        const QJsonObject one = value.toObject();
        unmapped << tr("%1 (%2)").arg(one.value("name").toString(), contacts(one.value("contacts").toInt()));
    }
    if (!unmapped.isEmpty()) { lines << tr("Not in the Locations table, so these wait: %1").arg(unmapped.join(QStringLiteral(", "))); }
    setWords(m_counts, lines.join(u'\n'));
    m_bringIn->setText(tr("Bring in the %1 that only Wavelog has, and fill blanks here").arg(contacts(count("onlyWavelog"))));
    m_send->setText(tr("Send the %1 that only your log has, and fill blanks in Wavelog").arg(contacts(count("onlyHere"))));
    m_bringIn->setChecked(true);
    m_send->setChecked(true);
}

void WavelogLogPage::match()
{
    if (!m_seen || m_matching) { return; }
    m_matching = true;
    setWords(m_lookSaid, tr("Backing up your log, then matching…"));
    refresh();
    ask(kWavelog, QStringLiteral("match"), {{"bringIn", m_bringIn->isChecked()}, {"send", m_send->isChecked()}}, [this](const QJsonObject& answer) {
        m_matching = false;
        if (!answer.value("ok").toBool()) {
            setWords(m_lookSaid, reasonIn(answer));
            if (answer.value("look").isObject()) { showLook(answer.value("look").toObject()); }
            if (answer.value("unanswered").toBool()) {
                m_seen = false; // It may have been done, and then both logs are different.
                askAgain();
            }
            refresh();
            return;
        }
        m_seen = false;
        QStringList came{tr("Done. %1 matched.").arg(contacts(answer.value("linked").toInt()))};
        if (const int in = answer.value("broughtIn").toInt(); in > 0) { came << tr("%1 brought in.").arg(contacts(in)); }
        if (const int out = answer.value("queued").toInt(); out > 0) { came << tr("%1 on the way to Wavelog.").arg(contacts(out)); }
        if (const int asks = answer.value("questions").toInt(); asks > 0) {
            came << (asks == 1 ? tr("1 question for you, in Sync and history.") : tr("%1 questions for you, in Sync and history.").arg(asks));
        }
        if (const QString note = answer.value("note").toString(); !note.isEmpty()) { came << note; }
        setWords(m_lookSaid, came.join(u' '));
        askAgain();
        refresh();
    });
}

// ---- the radio's frequency and mode ------------------------------------------------------

void WavelogLogPage::buildRadio()
{
    QVBoxLayout* const column = section(tr("Your radio in Wavelog"), runsHere(isRemote()));
    m_radio = new ServiceSwitch(QStringLiteral("wavelogRadio"), tr("Send the radio's frequency and mode"),
                                isRemote() ? tr("Fills in Wavelog's own logging page. It goes from %1, which keeps the key too.").arg(thisMachine())
                                           : tr("Fills in Wavelog's own logging page."), column->parentWidget());
    column->addWidget(m_radio);
    auto* const line = new QHBoxLayout;
    line->setSpacing(6);
    QLabel* const label = makeLabel(QStringLiteral("fieldLabel"), 12, Style::kTextSecondary, this);
    label->setText(tr("Name in Wavelog"));
    line->addWidget(label);
    m_radioName = new QLineEdit(AppSettings::instance().value(QLatin1String(kRadioName), QStringLiteral("NereusSDR")).toString(), this);
    m_radioName->setObjectName(QStringLiteral("wavelogRadioName"));
    m_radioName->setAccessibleName(label->text());
    dressField(m_radioName);
    m_radioName->setMaximumWidth(220);
    line->addWidget(m_radioName);
    m_radioOnce = button(line, QStringLiteral("wavelogRadioOnce"), tr("Send once now"));
    m_radioForget = button(line, QStringLiteral("wavelogRadioForget"), tr("Remove the key from %1").arg(thisMachine()));
    line->addStretch(1);
    column->addLayout(line);
    m_radioStatus = words(column, QStringLiteral("wavelogRadioStatus"));
    connect(m_radio, &ServiceSwitch::pressed, this, &WavelogLogPage::switchRadio);
    connect(m_radioName, &QLineEdit::editingFinished, this, [this] {
        const QString name = m_radioName->text().trimmed();
        if (!m_sync || name.isEmpty() || name == m_sync->name()) { return; }
        AppSettings::instance().setValue(QLatin1String(kRadioName), name);
        if (!m_sync->key().isEmpty()) { m_sync->configure(m_sync->server(), name, m_sync->key(), m_sync->wanted()); }
    });
    connect(m_radioOnce, &QPushButton::clicked, this, [this] {
        if (m_sync) { m_sync->sendTest(); }
    });
    connect(m_radioForget, &QPushButton::clicked, this, [this] {
        if (!m_sync) { return; }
        m_radioForget->setEnabled(false);
        WavelogCredentials::forget(*m_sync, [self = QPointer<WavelogLogPage>(this)](bool ok) {
            if (!self || !self->m_sync) { return; }
            if (ok) { self->m_sync->configure({}, self->m_sync->name(), {}, false); }
            self->m_forHere = {};
            self->showRadio();
            if (!ok) { setWords(self->m_radioStatus, tr("The key could not be removed. Unlock your keychain and try again.")); }
        });
    });
    if (m_sync) { connect(m_sync, &WavelogSync::statusChanged, this, &WavelogLogPage::showRadio); }
}

void WavelogLogPage::switchRadio(bool on)
{
    if (!m_sync) { return; }
    const QString name = m_radioName->text().trimmed().isEmpty() ? QStringLiteral("NereusSDR") : m_radioName->text().trimmed();
    AppSettings::instance().setValue(QLatin1String(kRadioName), name);
    const bool fresh = m_sync->key().isEmpty();
    const QString server = fresh ? m_forHere.value("server").toString() : m_sync->server();
    const QString key = fresh ? m_forHere.value("key").toString() : m_sync->key();
    m_sync->configure(server, name, key, on);
    m_forHere = {};
    if (!isRemote() || !fresh) {
        AppSettings::instance().setValue(QLatin1String(kRadioOn), on ? QStringLiteral("True") : QStringLiteral("False"));
        showRadio();
        return;
    }
    WavelogCredentials::save(*m_sync, [self = QPointer<WavelogLogPage>(this)](bool ok) {
        if (!self) { return; }
        self->showRadio();
        if (!ok) { setWords(self->m_radioStatus, tr("This works until you close NereusSDR. The key could not be saved in your keychain.")); }
    });
    showRadio();
}

void WavelogLogPage::showRadio()
{
    const bool hasKey = m_sync && (!m_sync->key().isEmpty() || m_forHere.contains("key"));
    const QString why = !m_sync ? tr("There is no radio in this window.")
        : hasKey   ? QString()
        : isRemote() && stateOf(kWavelog).value("signedIn").toBool() ? tr("The key stays on the Core. To send this too, press Replace… above and enter the address and key again, so %1 has them as well.")
                           .arg(thisMachine())
                     : tr("Enter the address and key above first.");
    m_radio->set(m_sync && m_sync->wanted());
    m_radio->setBlocked(why);
    m_radioName->setEnabled(why.isEmpty());
    disable(m_radioOnce, !why.isEmpty() ? why : m_sync->key().isEmpty() ? tr("Turn it on first.") : QString());
    m_radioForget->setVisible(isRemote() && m_sync && !m_sync->key().isEmpty());
    m_radioForget->setEnabled(true);
    setWords(m_radioStatus, !why.isEmpty() || !m_sync ? QString() : QString(m_sync->status() + u' ' + m_sync->lastUpdate()).trimmed());
}

// ---- all of it ---------------------------------------------------------------------------------

void WavelogLogPage::showEvent(QShowEvent* event)
{
    m_tested = false;
    m_locationsAsked = false;
    ServicePage::showEvent(event);
}

void WavelogLogPage::hideEvent(QHideEvent* event)
{
    m_forHere = {};
    m_entered = {};
    m_weaker = {};
    m_weakerLine->hide();
    ServicePage::hideEvent(event);
}

QString WavelogLogPage::placesBlocked() const
{
    if (const QString why = blocked(kWavelog); !why.isEmpty()) { return why; }
    const QJsonObject json = stateOf(kWavelog);
    if (!json.value("signedIn").toBool()) { return tr("Enter the address and key first."); }
    return json.value("enabled").toBool() ? QString() : tr("Turn on sending and receiving first.");
}

QString WavelogLogPage::lookBlocked() const
{
    const QJsonObject json = stateOf(kWavelog);
    if (blocked(kWavelog).isEmpty() && json.value("signedIn").toBool() && !json.value("check").isObject()) { return tr("This key can only add contacts. Make a newer one in Wavelog and enter it above."); }
    return placesBlocked();
}

void WavelogLogPage::refresh()
{
    const QJsonObject json = stateOf(kWavelog);
    const QString why = blocked(kWavelog);
    const bool signedIn = json.value("signedIn").toBool();
    const bool enabled = json.value("enabled").toBool();
    const bool addsOnly = signedIn && !json.value("check").isObject();
    const QString address = json.value("address").toString();
    showStrip(m_strip, kWavelog, address.isEmpty() ? QString() : tr("%1 answers. Reading, adding, correcting and deleting all work.").arg(address),
              tr("Your online log. Changes go both ways."));
    if (why.isEmpty() && addsOnly && json.value("problem").toString().isEmpty()) {
        m_strip->tell(Look::Waiting, tr("This key can only add contacts"),
                      tr("It is Wavelog's older kind of key. New contacts still go. Corrections and deletions stay here, and nothing comes "
                         "back. To change that, make a token in Wavelog as shown below and enter it here."));
    }
    showForm(m_form, kWavelog);
    m_form->setKept(QStringLiteral("server"), address);
    if (isVisible() && signedIn && why.isEmpty() && !m_tested
        && problemIn(kWavelog, json.value("problem").toString()) != ServiceProblem::KeyRefused) { test(false); }
    if (signedIn && !m_form->isEntering()) {
        const QSignalBlocker quiet(m_station);
        m_station->setCurrentIndex(m_station->findData(json.value("station").toInt()));
    }
    m_stationLine->setVisible(m_station->count() > 0);
    m_station->setEnabled(why.isEmpty());

    const QString need = !why.isEmpty() ? why : signedIn ? QString() : tr("Enter the address and key first.");
    m_both->setMore(addsOnly ? tr("New contacts go as soon as you log them.")
                             : tr("New contacts, corrections and deletions go within seconds. New contacts in Wavelog come here within 5 "
                                  "minutes, and corrections within the hour."));
    m_both->set(enabled);
    m_both->setBlocked(need);
    const QString look = lookBlocked();
    const QJsonObject check = json.value("check").toObject();
    const bool compared = check.value("compared").toBool();
    disable(m_check, !look.isEmpty() ? look : !compared ? tr("Look at both logs first, below.") : m_checking ? tr("Reading…") : QString());
    m_check->setText(m_checking ? tr("Checking…") : tr("Check now"));
    disable(m_retry, !need.isEmpty() ? need : enabled ? QString() : tr("Turn on sending and receiving first."));
    const int asks = logbook() ? logbook()->document().value("questions").toInt() : 0;
    m_questions->setText(asks == 1 ? tr("1 question waiting") : tr("%1 questions waiting").arg(asks));
    m_questions->setVisible(asks > 0);
    QStringList known;
    if (const QString last = when(check.value("lastReading").toString()); !last.isEmpty()) { known << tr("Wavelog was last read %1.").arg(last); }
    if (const QString bad = check.value("problem").toString(); !bad.isEmpty() && bad != json.value("problem").toString()) { known << bad; }
    if (const int unsure = check.value("unsure").toInt(); unsure > 0) {
        known << (unsure == 1 ? tr("1 contact in Wavelog could be more than one of yours, and is left alone.")
                              : tr("%1 contacts in Wavelog could be more than one of yours, and are left alone.").arg(unsure));
    }
    if (const int elsewhere = json.value("waitingElsewhere").toInt(); elsewhere > 0) {
        known << (elsewhere == 1 ? tr("1 contact waits for another address or location.")
                                 : tr("%1 contacts wait for another address or location.").arg(elsewhere));
    }
    setWords(m_checked, known.join(u' '));
    m_checked->setVisible(!known.isEmpty());
    m_said->setVisible(!m_said->text().isEmpty());

    const QString places = placesBlocked();
    if (isVisible() && places.isEmpty() && !m_locationsAsked) { askLocations(); }
    QVector<LocationTable::Choice> choices{{tr("Choose…"), kNotChosen}};
    for (const QJsonValue& value : m_locations.value("stations").toArray()) {
        const QJsonObject one = value.toObject();
        const QString name = one.value("name").toString();
        const QString callsign = one.value("callsign").toString();
        choices.append({callsign.isEmpty() ? name : tr("%1 (%2)").arg(name, callsign), QString::number(one.value("id").toInt())});
    }
    choices.append({tr("Do not send"), kNotSent});
    QVector<LocationTable::Row> rows;
    for (const QJsonValue& value : m_locations.value("locations").toArray()) {
        const QJsonObject one = value.toObject();
        const QJsonValue to = one.value("wavelog");
        rows.append({one.value("id").toString(), one.value("name").toString(),
                     QStringList{one.value("callsign").toString(), one.value("grid").toString()}.filter(QRegularExpression(QStringLiteral("."))).join(QStringLiteral(" ")),
                     to.isString() ? kNotSent : QString::number(to.toInt()), {}});
    }
    m_places->setVisible(!rows.isEmpty());
    if (!rows.isEmpty()) { m_places->fill(rows, choices); }
    m_places->setEnabled(places.isEmpty());
    setWords(m_placesHelp, !addsOnly
        ? tr("Contacts coming in use the same table the other way around. A Wavelog location that is not listed is added the first "
             "time a contact comes in from it.")
        : m_locations.value("listed").toBool(true)
        ? tr("With this key contacts only go out, so the table only says where yours go.")
        : tr("This key could not get the names of Wavelog's locations. Only the ones known from before are listed. A newer key lists them all."));
    // The reason from before is over.
    const auto over = [](QLabel* label, QString& before, const QString& now) {
        if (before != now && label->text() == before) { label->clear(); }
        before = now;
    };
    over(m_lookSaid, m_why, look);
    over(m_placesSaid, m_placesWhy, places);
    if (!places.isEmpty()) {
        setWords(m_placesSaid, places);
    } else if (rows.isEmpty() && m_placesSaid->text().isEmpty()) {
        setWords(m_placesSaid, tr("Your log has no locations."));
    } else if (!rows.isEmpty() && m_placesSaid->text() != tr("Saved.")) {
        setWords(m_placesSaid, {});
    }
    m_placesSaid->setVisible(!m_placesSaid->text().isEmpty());

    // Counts about another Wavelog are not shown for this one.
    if (m_seen && m_seenFor != address + u'#' + QString::number(json.value("station").toInt())) { m_seen = false; }
    if (m_lookSoon && look.isEmpty() && !m_looking && !m_matching) {
        lookNow();
        return;
    }
    disable(m_look, !look.isEmpty() ? look : m_looking || m_matching ? tr("Reading…") : QString());
    m_look->setText(m_looking ? tr("Looking…") : compared ? tr("Look at both logs again") : tr("Look at both logs"));
    m_lookSaid->setVisible(!m_lookSaid->text().isEmpty());
    if (!look.isEmpty() && !m_looking) {
        setWords(m_lookSaid, look);
        m_lookSaid->show();
    }
    for (QWidget* const one : {static_cast<QWidget*>(m_counts), static_cast<QWidget*>(m_bringIn), static_cast<QWidget*>(m_send)}) { one->setVisible(m_seen); }
    m_bringIn->setEnabled(!m_matching);
    m_send->setEnabled(!m_matching);
    disable(m_match, !look.isEmpty() ? look : !m_seen ? tr("Look at both logs first.") : m_matching ? tr("Matching…") : QString());
    showRadio();
}

} // namespace NereusSDR
