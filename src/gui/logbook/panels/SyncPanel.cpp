// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Sync and history panel of the station logbook.
#include "SyncPanel.h"

#include "core/LogbookStore.h"
#include "core/logbook/LogbookWorker.h"
#include "core/logbook/ServiceQueue.h"
#include "gui/logbook/ContactActions.h"
#include "gui/logbook/FlowLayout.h"
#include "gui/logbook/LogChanger.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "gui/logbook/PanelTable.h"
#include "gui/logbook/ServiceStates.h"
#include "models/logbook/LogbookAccess.h"
#include "models/logbook/RemoteLogbookAccess.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLocale>
#include <QRegularExpression>
#include <QScrollArea>
#include <QVBoxLayout>

#include <memory>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr int kSettleMs = 150;
constexpr int kNarrow = 620;     // Below this a change takes two lines.
constexpr int kWhenWide = 128;
constexpr int kMadeOnWide = 170;
constexpr int kUndoWide = 250;

QString ago(const QDateTime& at, const QDateTime& now)
{
    const qint64 minutes = at.secsTo(now) / 60;
    return minutes < 1      ? SyncPanel::tr("just now")
        : minutes == 1      ? SyncPanel::tr("1 minute ago")
        : minutes < 60      ? SyncPanel::tr("%1 minutes ago").arg(minutes)
        : minutes < 2 * 60  ? SyncPanel::tr("1 hour ago")
        : minutes < 24 * 60 ? SyncPanel::tr("%1 hours ago").arg(minutes / 60)
                            : SyncPanel::tr("on %1").arg(at.toUTC().toString(QStringLiteral("yyyy-MM-dd")));
}

QDateTime timeIn(const QJsonValue& value) { return QDateTime::fromString(value.toString(), Qt::ISODate); }

QStringList countsIn(const QJsonObject& answer)
{
    QStringList out;
    const auto add = [&](const char* name, const QString& words) {
        const int count = answer.value(QLatin1StringView(name)).toInt();
        if (count > 0) { out << words.arg(QLocale().toString(count)); }
    };
    add("added", SyncPanel::tr("%1 added"));
    add("corrected", SyncPanel::tr("%1 corrected"));
    add("broughtBack", SyncPanel::tr("%1 brought back"));
    add("questions", SyncPanel::tr("%1 to ask you about"));
    add("unsure", SyncPanel::tr("%1 not matched"));
    add("notTakenCount", SyncPanel::tr("%1 not taken"));
    return out;
}

} // namespace

// One service: what there is to do, how it goes, and its buttons.
class SyncPanel::Tile final : public QWidget {
public:
    Tile(const QString& service, QWidget* parent) : QWidget(parent), service(service)
    {
        setObjectName(QStringLiteral("tile_") + service);
        setAttribute(Qt::WA_StyledBackground);
        setStyleSheet(WorkspacePreview::lookQss(QStringLiteral("QWidget#%1 { background: %2; border: 1px solid %3; border-radius: 4px; }")
                                                    .arg(objectName(), Style::kInsetBg, Style::kInsetBorder), this));
        auto* column = new QVBoxLayout(this);
        column->setContentsMargins(11, 9, 11, 9);
        column->setSpacing(4);
        QLabel* const name = makeLabel(QStringLiteral("tileName"), 12, Style::kTextSecondary, this, true);
        name->setText(serviceName(service));
        column->addWidget(name);
        big = makeLabel(QStringLiteral("tileBig"), 26, Style::kTextPrimary, this, true);
        column->addWidget(big);
        sub = makeLabel(QStringLiteral("tileSub"), 12, Style::kTextPrimary, this);
        dim = makeLabel(QStringLiteral("tileDim"), 12, Style::kTextSecondary, this);
        for (QLabel* const label : {sub, dim}) {
            label->setWordWrap(true);
            column->addWidget(label);
        }
        column->addStretch(1);
        auto* line = new QWidget(this);
        buttons = new FlowLayout(line, 5);
        column->addWidget(line);
    }
    QPushButton* add(const QString& name, const QString& words)
    {
        QPushButton* const button = makeButton(name, words, this);
        buttons->addWidget(button);
        return button;
    }

    const QString service;
    QLabel* big;
    QLabel* sub;
    QLabel* dim;
    FlowLayout* buttons;
    QPushButton* check{nullptr};
    QPushButton* send{nullptr};
    QPushButton* fix{nullptr};
    QString said; // What the last request came to.
    bool busy{false};
};

bool SyncPanel::Group::operator==(const Group& other) const
{
    const LogGroup& a = group;
    const LogGroup& b = other.group;
    return a.groupId == b.groupId && a.title == b.title && a.device == b.device && a.contacts == b.contacts && a.undone == b.undone
        && a.cannotUndo == b.cannotUndo && reachesWavelog == other.reachesWavelog;
}

QString SyncPanel::title() const { return LogbookLayouts::panelTitle(id()); }

SyncPanel::SyncPanel(LogbookAccess* logbook, QWidget* parent, std::function<QDateTime()> now)
    : LogbookPanel(parent), m_logbook(logbook), m_now(now ? std::move(now) : [] { return QDateTime::currentDateTimeUtc(); })
{
    m_services = new ServiceStates(logbook, {QStringLiteral("wavelog"), QStringLiteral("lotw"), QStringLiteral("qrzLogbook"),
                                             QStringLiteral("eqsl")}, this);
    m_actions = new ContactActions(logbook, this, m_now);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    auto* area = new QScrollArea(this);
    area->setObjectName(QStringLiteral("syncScroll"));
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setStyleSheet(QStringLiteral("QScrollArea#syncScroll, QWidget#syncPage { background: transparent; }"));
    auto* page = new QWidget;
    page->setObjectName(QStringLiteral("syncPage"));
    area->setWidget(page);
    outer->addWidget(area, 1);
    auto* column = new QVBoxLayout(page);
    column->setContentsMargins(8, 8, 8, 8);
    column->setSpacing(9);

    auto* tiles = new QWidget(page);
    tiles->setObjectName(QStringLiteral("tiles"));
    auto* grid = new QGridLayout(tiles);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(8);
    for (const char* const service : {"wavelog", "lotw", "qrzLogbook", "eqsl"}) {
        auto* tile = new Tile(QLatin1String(service), tiles);
        if (tile->service == u"wavelog") {
            tile->check = tile->add(QStringLiteral("wavelogCheck"), tr("Check now"));
            connect(tile->check, &QPushButton::clicked, this, [this, tile] { askService(tile, QStringLiteral("checkNow"), tr("Looking at Wavelog…")); });
        } else {
            // The request that brings confirmations now has a name of its own at each.
            const bool lotw = tile->service == u"lotw";
            const bool eqsl = tile->service == u"eqsl";
            const QString look = lotw ? QStringLiteral("since") : eqsl ? QStringLiteral("checkInbox") : QStringLiteral("checkConfirmations");
            tile->send = tile->add(tile->service + QStringLiteral("Send"), tr("Send"));
            connect(tile->send, &QPushButton::clicked, this, [this, tile] { askService(tile, QStringLiteral("retry"), tr("Sending…")); });
            tile->check = tile->add(tile->service + QStringLiteral("Check"), tr("Check for confirmations"));
            connect(tile->check, &QPushButton::clicked, this, [this, tile, look, lotw] {
                // LoTW is asked from the day that is set already.
                const QString date = m_services->of(tile->service).value("since").toString().left(10);
                askService(tile, look, tr("Asking %1…").arg(serviceName(tile->service)), lotw ? QJsonObject{{"date", date}} : QJsonObject());
            });
        }
        tile->fix = tile->add(QStringLiteral("fix_") + tile->service, tr("Fix…"));
        connect(tile->fix, &QPushButton::clicked, this, [this, tile] { emit fixRequested(tile->service); });
        m_tiles.append(tile);
    }
    column->addWidget(tiles);

    m_refusedBox = new QWidget(page);
    auto* refused = new QHBoxLayout(m_refusedBox);
    refused->setContentsMargins(0, 0, 0, 0);
    m_refusedWords = makeLabel(QStringLiteral("refusedWords"), 12, Style::kAmberText, m_refusedBox);
    m_refusedWords->setWordWrap(true);
    refused->addWidget(m_refusedWords, 1);
    QPushButton* const show = makeButton(QStringLiteral("refusedShow"), tr("Show in log"), m_refusedBox);
    connect(show, &QPushButton::clicked, this, [this] {
        LogFilter filter;
        filter.contacts = m_refused;
        emit contactsWanted(filter);
    });
    refused->addWidget(show, 0, Qt::AlignTop);
    column->addWidget(m_refusedBox);

    m_questions = new QuestionView(logbook, page);
    connect(m_questions, &QuestionView::contactsWanted, this, &LogbookPanel::contactsWanted);
    connect(m_questions, &QuestionView::answered, this, [this](const QString& words) {
        if (!words.isEmpty()) { m_said->say(words); }
        m_settle.start();
    });
    connect(m_questions, &QuestionView::compareWanted, this, &SyncPanel::compareWanted);
    column->addWidget(m_questions);

    QLabel* const heading = makeLabel(QStringLiteral("historyTitle"), 13, Style::kTextPrimary, page, true);
    heading->setText(tr("Changes to your log"));
    column->addWidget(heading);
    auto* history = new QWidget(page);
    history->setObjectName(QStringLiteral("history"));
    history->setAttribute(Qt::WA_StyledBackground);
    history->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QWidget#history { background: %1; border: 1px solid %2; } QWidget#change { border-top: 1px solid %2; }")
            .arg(Style::kInsetBg, Style::kInsetBorder), history));
    m_rows = new QVBoxLayout(history);
    m_rows->setContentsMargins(1, 1, 1, 1);
    m_rows->setSpacing(0);
    m_head = new QWidget(history);
    auto* head = new QHBoxLayout(m_head);
    head->setContentsMargins(9, 6, 9, 6);
    head->setSpacing(8);
    for (const auto& [words, wide] : {std::pair{tr("When (UTC)"), kWhenWide}, {tr("Change"), 0}, {tr("Made on"), kMadeOnWide}, {QString(), kUndoWide}}) {
        QLabel* const label = makeLabel(QStringLiteral("historyHead"), 12, Style::kTextSecondary, m_head, true);
        label->setText(words);
        if (wide > 0) { label->setFixedWidth(wide); }
        head->addWidget(label, wide > 0 ? 0 : 1);
    }
    m_rows->addWidget(m_head);
    m_empty = makeLabel(QStringLiteral("historyEmpty"), 12, Style::kTextSecondary, history);
    m_empty->setWordWrap(true);
    m_empty->setMargin(9);
    m_rows->addWidget(m_empty);
    column->addWidget(history);
    m_older = makeButton(QStringLiteral("historyOlder"), tr("Show older changes"), page);
    connect(m_older, &QPushButton::clicked, this, [this] {
        m_wanted += kPage;
        read();
    });
    m_older->hide();
    column->addWidget(m_older, 0, Qt::AlignLeft);
    column->addStretch(1);
    m_said = new UndoBar(QStringLiteral("syncSaid"), this);
    outer->addWidget(m_said);
    connect(m_actions, &ContactActions::said, this, [this](const QString& words, const QUuid& group) {
        m_said->say(words, group.isNull() ? std::function<void()>() : [this, group] { m_actions->undo(group); });
        showHistory(); // The button that was pressed works again if nothing came of it.
    });

    m_settle.setSingleShot(true);
    m_settle.setInterval(kSettleMs);
    connect(&m_settle, &QTimer::timeout, this, &SyncPanel::read);
    connect(m_services, &ServiceStates::changed, this, &SyncPanel::refreshTiles);
    if (logbook) {
        const auto again = [this] {
            if (isVisible()) { m_settle.start(); }
        };
        connect(logbook, &LogbookAccess::changed, this, again);
        connect(logbook, &LogbookAccess::documentChanged, this, again);
        connect(logbook, &LogbookAccess::stateChanged, this, again);
    }
    refreshTiles();
    showHistory();
}

void SyncPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    m_services->watch(true);
    read();
}

void SyncPanel::hideEvent(QHideEvent* event)
{
    LogbookPanel::hideEvent(event);
    m_services->watch(false);
    m_settle.stop();
}

void SyncPanel::resizeEvent(QResizeEvent* event)
{
    LogbookPanel::resizeEvent(event);
    auto* const tiles = findChild<QWidget*>(QStringLiteral("tiles"));
    auto* const grid = qobject_cast<QGridLayout*>(tiles->layout());
    const int columns = width() < 420 ? 1 : width() < 760 ? 2 : 4;
    if (grid->property("columns").toInt() != columns) {
        grid->setProperty("columns", columns);
        for (int i = 0; i < m_tiles.size(); ++i) {
            grid->removeWidget(m_tiles.at(i));
            grid->addWidget(m_tiles.at(i), i / columns, i % columns);
        }
        for (int i = 0; i < 4; ++i) { grid->setColumnStretch(i, i < columns ? 1 : 0); }
    }
    if (const bool narrow = width() < kNarrow; narrow != m_narrow) {
        m_narrow = narrow;
        showHistory();
    }
}

void SyncPanel::refreshTiles()
{
    const bool ready = m_logbook && m_logbook->state() == LogbookAccess::State::Ready;
    const QString away = m_logbook ? m_logbook->unavailableReason() : tr("There is no logbook in this window.");
    for (Tile* const tile : std::as_const(m_tiles)) {
        const QJsonObject json = m_services->of(tile->service);
        const QString state = json.value("state").toString();
        const QString problem = json.value("problem").toString();
        const int waiting = json.value("waiting").toInt();
        const bool wavelog = tile->service == u"wavelog";
        const bool off = state == "off";
        const QString waits = QLocale().toString(waiting);
        QString big = QStringLiteral("–");
        QString sub = tr("Not known now");
        QStringList dim;
        if (wavelog && m_open > 0) {
            big = QLocale().toString(m_open);
            sub = m_open == 1 ? tr("question for you") : tr("questions for you");
        } else if (off) {
            sub = tr("Not set up");
        } else if (!state.isEmpty()) {
            big = waiting > 0 ? waits : state == "ok" ? QStringLiteral("✓") : QStringLiteral("!");
            sub = waiting > 0 ? tr("waiting to be sent") : state == "ok" ? tr("All sent") : tr("Not working");
        }
        if (wavelog && m_open > 0 && waiting > 0 && problem.isEmpty()) { dim << tr("%1 waiting to be sent.").arg(contactsInWords(waiting)); }
        if (!off && json.value("confirmed").toInt() > 0) { sub += tr(" · %1 confirmed").arg(QLocale().toString(json.value("confirmed").toInt())); }
        if (!problem.isEmpty()) {
            dim << problem;
        } else if (wavelog && !off && !state.isEmpty()) {
            const QJsonObject check = json.value("check").toObject();
            const QDateTime looked = timeIn(check.value("lastLook"));
            const QString note = json.value("note").toString();
            dim << (!note.isEmpty() ? (note.endsWith(u'.') ? note : note + u'.') : tr("Changes go both ways."));
            if (looked.isValid()) { dim << tr("Wavelog checked %1.").arg(ago(looked, m_now())); }
        } else if (const QDateTime inbox = timeIn(json.value(tile->service == u"eqsl" ? "inboxAt" : "confirmationsAt")); inbox.isValid()) {
            dim << tr("Confirmations checked %1.").arg(ago(inbox, m_now()));
        }
        if (!tile->said.isEmpty()) { dim << tile->said; }
        // What the buttons wait for stands in the tile, not only over them.
        if (!ready && !away.isEmpty()) { dim << away; }
        setWords(tile->big, big);
        setWords(tile->sub, sub);
        setWords(tile->dim, dim.join(u' '));
        tile->dim->setVisible(!dim.isEmpty());
        const QString why = !ready ? away : off || state.isEmpty() ? tr("%1 is not set up on this Core.").arg(serviceName(tile->service)) : QString();
        const bool addsOnly = wavelog && !json.value("note").toString().isEmpty();
        if (tile->check) {
            tile->check->setEnabled(why.isEmpty() && !tile->busy && !addsOnly);
            tile->check->setToolTip((!why.isEmpty() ? why : addsOnly ? json.value("note").toString() : QString()).toHtmlEscaped());
        }
        if (tile->send) {
            tile->send->setText(waiting > 0 ? tr("Send %1").arg(waits) : tr("Send"));
            tile->send->setEnabled(why.isEmpty() && !tile->busy && waiting > 0);
            tile->send->setToolTip((!why.isEmpty() ? why : waiting == 0 ? tr("Everything is sent.") : QString()).toHtmlEscaped());
        }
        tile->fix->setText(off ? tr("Set up…") : tr("Fix…"));
        tile->fix->setVisible(off || !problem.isEmpty() || state == "broken");
    }
    m_questions->setWavelog(m_services->of(QStringLiteral("wavelog")));
    showRefused();
}

void SyncPanel::showRefused()
{
    constexpr int kNamed = 3;
    m_refused.clear();
    QStringList words;
    for (const Tile* const tile : std::as_const(m_tiles)) {
        const QJsonArray refused = m_services->of(tile->service).value("refused").toArray();
        if (refused.isEmpty()) { continue; }
        QStringList some;
        for (const QJsonValue& value : refused) {
            const QJsonObject one = value.toObject();
            m_refused.append(QUuid(one.value("uid").toString()));
            if (some.size() < kNamed) { some << tr("%1: %2").arg(one.value("call").toString(), one.value("reason").toString()); }
        }
        words << tr("%1 did not take %2. They are safe in your log. %3").arg(serviceName(tile->service), contactsInWords(refused.size()),
                                                                             some.join(QStringLiteral(" ")));
    }
    setWords(m_refusedWords, words.join(u'\n'));
    m_refusedBox->setVisible(!words.isEmpty());
}

void SyncPanel::askService(Tile* tile, const QString& what, const QString& busy, const QJsonObject& more)
{
    if (!m_logbook) { return; }
    tile->busy = true;
    tile->said = busy;
    refreshTiles();
    QJsonObject request{{"type", "service"}, {"service", tile->service}, {"do", what}};
    for (auto it = more.begin(); it != more.end(); ++it) { request.insert(it.key(), it.value()); }
    m_logbook->ask(request,
                   [self = QPointer<SyncPanel>(this), tile, what](const QJsonObject& reply) {
        if (!self) { return; }
        tile->busy = false;
        QJsonObject answer = reply;
        answer.insert("notTakenCount", reply.value("notTakenCount").toInt(reply.value("notTaken").toArray().size()));
        const QStringList counts = countsIn(answer);
        const QString note = reply.value("note").toString();
        if (!reply.value("ok").toBool()) {
            const QString reason = reply.value("reason").toString();
            tile->said = reason.isEmpty() ? tr("That did not work. Try again in a moment.") : reason;
        } else if (!note.isEmpty()) {
            tile->said = note;
        } else if (what == u"checkNow") {
            tile->said = counts.isEmpty() ? tr("Nothing new.") : counts.join(QStringLiteral(", ")) + u'.';
        } else {
            tile->said.clear(); // The state says how it goes.
        }
        self->refreshTiles();
        self->m_services->refresh();
    });
}

void SyncPanel::read()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) { return; }
    struct Found {
        QVector<Group> groups;
        QVector<QuestionView::Item> questions;
        int open{0};
    };
    log->ask<Found>(this, [wanted = m_wanted](LogbookStore& store) {
        Found out;
        for (const LogGroup& group : store.groups(0, wanted + 1)) {
            out.groups.append({group, group.source == LogSource::Wavelog && store.undoReachesWavelog(group.groupId)});
        }
        const QVector<LogQuestion> open = store.openQuestions();
        out.open = int(open.size());
        for (const LogQuestion& question : open.mid(0, QuestionView::kMostShown)) {
            QuestionView::Item item{question, {}};
            for (const QUuid& uid : question.contacts.mid(0, 2)) {
                if (const std::optional<LogContact> contact = store.contact(uid)) { item.contacts.append(*contact); }
            }
            out.questions.append(item);
        }
        return out;
    }, [this](Found found) {
        const bool more = found.groups.size() > m_wanted;
        if (more) { found.groups.resize(m_wanted); }
        const bool counted = std::exchange(m_open, found.open) != found.open;
        m_questions->setQuestions(found.questions, found.open);
        if (counted) { refreshTiles(); }
        if (m_shown && found.groups == m_groups && more == m_more) { return; }
        m_groups = found.groups;
        m_more = more;
        m_shown = true;
        showHistory();
    });
}

void SyncPanel::showHistory()
{
    while (m_rows->count() > 2) {
        const std::unique_ptr<QLayoutItem> item(m_rows->takeAt(2));
        if (QWidget* const row = item->widget()) {
            row->hide();
            row->deleteLater();
        }
    }
    m_head->setVisible(!m_narrow && !m_groups.isEmpty());
    setWords(m_empty, m_shown || !m_logbook || !m_logbook->log()
                          ? tr("No changes so far. Edit, delete or log something and it shows up here.") : tr("Reading the log…"));
    m_empty->setVisible(m_groups.isEmpty());
    for (const Group& group : std::as_const(m_groups)) { m_rows->addWidget(makeRow(group)); }
    m_older->setVisible(m_more);
}

QString SyncPanel::madeOn(const LogGroup& group) const
{
    QString device = group.device;
    if (device.isEmpty()) {
        // A change that the Core has not confirmed has no name on it yet.
        const bool core = qobject_cast<const RemoteLogbookAccess*>(m_logbook.data()) && m_logbook->waiting() == 0;
        device = core ? tr("The Core") : tr("This computer");
    }
    switch (group.source) {
    case LogSource::Wavelog: return tr("%1, from Wavelog").arg(device);
    case LogSource::QrzLogbook: return tr("%1, from QRZ").arg(device);
    case LogSource::Eqsl: return tr("%1, from eQSL").arg(device);
    case LogSource::Lotw: return tr("%1, from LoTW").arg(device);
    case LogSource::Wsjtx: return tr("%1, from WSJT-X").arg(device);
    case LogSource::Import: return tr("%1, from a file").arg(device);
    case LogSource::Backup: return tr("%1, from a backup").arg(device);
    case LogSource::OldDevice: return tr("%1, an older version").arg(device);
    case LogSource::Operator: break;
    }
    return device;
}

QWidget* SyncPanel::makeRow(const Group& one)
{
    const LogGroup& group = one.group;
    auto* row = new QWidget(this);
    row->setObjectName(QStringLiteral("change"));
    row->setAttribute(Qt::WA_StyledBackground);
    const auto label = [row](const char* name, const QString& words, const char* color) {
        QLabel* const out = makeLabel(QLatin1String(name), 12, color, row);
        out->setText(words);
        out->setWordWrap(true);
        return out;
    };
    QLabel* const when = label("changeWhen", group.at.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm")), Style::kTextSecondary);
    QString title = group.title.trimmed().isEmpty() ? tr("Changed the log") : group.title.trimmed();
    // Most titles say how many. One that does not gets the count.
    static const QRegularExpression number(QStringLiteral("[0-9]+ contacts?"));
    if (group.contacts > 1 && !QString(title).remove(u',').contains(number)) { title += tr(" (%1)").arg(contactsInWords(group.contacts)); }
    QLabel* const what = label("changeWhat", title, Style::kTextPrimary);
    QLabel* const where = label("changeWhere", madeOn(group), Style::kTextSecondary);
    const QString effect = group.source != LogSource::Wavelog || !group.cannotUndo.isEmpty() || group.undone ? QString()
        : one.reachesWavelog ? tr("Undo puts your value back and sends it to Wavelog.")
                             : tr("Undo puts your log back as it was. Nothing is sent to Wavelog.");
    QLabel* const note = label("changeNote", group.undone ? tr("Undone") : !group.cannotUndo.isEmpty() ? group.cannotUndo : effect,
                               Style::kTextSecondary);
    QPushButton* const undo = makeButton(QStringLiteral("changeUndo"), tr("Undo"), row);
    undo->setEnabled(!group.undone && group.cannotUndo.isEmpty() && m_logbook);
    undo->setAccessibleName(tr("Undo: %1").arg(title));
    undo->setAccessibleDescription(note->text());
    connect(undo, &QPushButton::clicked, this, [this, undo, id = group.groupId] {
        undo->setEnabled(false);
        m_actions->undo(id);
    });
    if (m_narrow) {
        auto* grid = new QGridLayout(row);
        grid->setContentsMargins(9, 6, 9, 6);
        grid->setHorizontalSpacing(8);
        grid->setVerticalSpacing(2);
        grid->addWidget(what, 0, 0);
        grid->addWidget(undo, 0, 1, Qt::AlignTop);
        when->setText(tr("%1 UTC · %2").arg(when->text(), where->text()));
        where->hide();
        grid->addWidget(when, 1, 0, 1, 2);
        grid->addWidget(note, 2, 0, 1, 2);
        note->setVisible(!note->text().isEmpty());
        grid->setColumnStretch(0, 1);
        return row;
    }
    auto* line = new QHBoxLayout(row);
    line->setContentsMargins(9, 4, 9, 4);
    line->setSpacing(8);
    when->setFixedWidth(kWhenWide);
    where->setFixedWidth(kMadeOnWide);
    line->addWidget(when);
    line->addWidget(what, 1);
    line->addWidget(where);
    auto* end = new QWidget(row);
    end->setFixedWidth(kUndoWide);
    auto* box = new QHBoxLayout(end);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(6);
    note->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    box->addWidget(note, 1);
    box->addWidget(undo);
    line->addWidget(end);
    return row;
}

} // namespace NereusSDR
