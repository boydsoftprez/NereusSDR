// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Backups panel of the station logbook.
#include "BackupsPanel.h"

#include "core/logbook/LogTypes.h"
#include "core/logbook/LogbookWorker.h"
#include "gui/logbook/FlowLayout.h"
#include "gui/logbook/LogChanger.h"
#include "gui/logbook/LogExporter.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "gui/logbook/PanelTable.h"
#include "models/logbook/LogbookAccess.h"
#include "models/logbook/SecondCopy.h"

#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLocale>
#include <QScrollArea>
#include <QUuid>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <tuple>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

QString whenOf(const QJsonObject& backup)
{
    return QDateTime::fromString(backup.value("at").toString(), Qt::ISODate).toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm"));
}

constexpr int kWhenWide = 124;
constexpr int kCountWide = 74;
constexpr int kQuietMs = 1500;
constexpr int kMostCalls = 6;
constexpr int kLatestGroups = 20;

QString onlyHereTitle(const LogbookAccess* logbook)
{
    const int count = logbook && logbook->log() ? logbook->document().value("onlyHere").toInt() : 0;
    return count > 0 ? BackupsPanel::tr("%1 only on this computer. The log on the Core does not have %2.")
                           .arg(contactsAreInWords(count), count == 1 ? BackupsPanel::tr("it") : BackupsPanel::tr("them"))
                     : QString();
}

QWidget* noticeBox(const char* name, const QColor& line, QWidget* parent)
{
    auto* box = new QWidget(parent);
    box->setObjectName(QLatin1String(name));
    box->setAttribute(Qt::WA_StyledBackground);
    box->setStyleSheet(QStringLiteral("QWidget#%5 { background: rgba(%1,%2,%3,0.14); border: 1px solid %4; border-radius: 4px; }")
                           .arg(line.red()).arg(line.green()).arg(line.blue()).arg(line.name(), QLatin1String(name)));
    return box;
}

} // namespace

QString BackupsPanel::title() const { return LogbookLayouts::panelTitle(id()); }

BackupsPanel::BackupsPanel(LogbookAccess* logbook, SecondCopy* second, QWidget* parent, std::function<QString(QWidget*)> chooseFolder,
                           ChooseFile chooseFile)
    : LogbookPanel(parent), m_logbook(logbook), m_second(second),
      m_chooseFolder(chooseFolder ? std::move(chooseFolder) : [](QWidget* over) {
          return QFileDialog::getExistingDirectory(over, tr("Folder for the second copy"));
      }),
      m_chooseFile(chooseFile ? std::move(chooseFile) : [](QWidget* over, const QString& name) {
          return QFileDialog::getSaveFileName(over, tr("Save a backup as ADIF"), name, tr("ADIF files (*.adi *.adif)"));
      })
{
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    auto* area = new QScrollArea(this);
    area->setObjectName(QStringLiteral("backupsScroll"));
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setStyleSheet(QStringLiteral("QScrollArea#backupsScroll, QWidget#backupsPage { background: transparent; }"));
    auto* page = new QWidget;
    page->setObjectName(QStringLiteral("backupsPage"));
    area->setWidget(page);
    outer->addWidget(area, 1);
    auto* column = new QVBoxLayout(page);
    column->setContentsMargins(8, 8, 8, 8);
    column->setSpacing(8);

    m_replaceBox = noticeBox("replaceLog", WorkspacePreview::statusColour(QColor(QLatin1String(Style::kRedBorder)), "danger"), page);
    auto* replace = new QVBoxLayout(m_replaceBox);
    replace->setContentsMargins(11, 9, 11, 9);
    m_replaceWords = makeLabel(QStringLiteral("replaceWords"), 12, Style::kTextPrimary, m_replaceBox);
    m_replaceWords->setWordWrap(true);
    replace->addWidget(m_replaceWords);
    m_startNew = makeButton(QStringLiteral("startNew"), tr("Start a new, empty log"), m_replaceBox);
    connect(m_startNew, &QPushButton::clicked, this, [this] {
        ask(QStringLiteral("startNew"), {}, tr("Starting a new log…"), [this](const QJsonObject&) {
            m_said->say(tr("A new log was started. The backups are still here."));
        });
    });
    replace->addWidget(m_startNew, 0, Qt::AlignLeft);
    column->addWidget(m_replaceBox);

    m_onlyBox = noticeBox("onlyHere", WorkspacePreview::statusColour(QColor(QLatin1String(Style::kAmberText)), "measured"), page);
    auto* only = new QVBoxLayout(m_onlyBox);
    only->setContentsMargins(11, 9, 11, 9);
    m_onlyWords = makeLabel(QStringLiteral("onlyHereWords"), 12, Style::kTextPrimary, m_onlyBox);
    m_onlySome = makeLabel(QStringLiteral("onlyHereSome"), 12, Style::kTextSecondary, m_onlyBox);
    for (QLabel* const label : {m_onlyWords, m_onlySome}) {
        label->setWordWrap(true);
        only->addWidget(label);
    }
    auto* choices = new FlowLayout(nullptr, 8);
    m_onlyAdd = makeButton(QStringLiteral("onlyHereAdd"), tr("Add to the log"), m_onlyBox, true);
    connect(m_onlyAdd, &QPushButton::clicked, this, &BackupsPanel::addOnlyHere);
    choices->addWidget(m_onlyAdd);
    m_onlyLeave = makeButton(QStringLiteral("onlyHereLeave"), tr("Leave out"), m_onlyBox);
    connect(m_onlyLeave, &QPushButton::clicked, this, &BackupsPanel::leaveOnlyHereOut);
    choices->addWidget(m_onlyLeave);
    only->addLayout(choices);
    column->addWidget(m_onlyBox);
    m_changer = new LogChanger(logbook, this);

    auto* top = new QHBoxLayout;
    QLabel* const words = makeLabel(QStringLiteral("backupsWords"), 12, Style::kTextSecondary, page);
    words->setText(tr("Every night, and before any big change."));
    words->setWordWrap(true);
    top->addWidget(words, 1);
    m_now = makeButton(QStringLiteral("backupNow"), tr("Back up now"), page, true);
    connect(m_now, &QPushButton::clicked, this, [this] {
        ask(QStringLiteral("make"), {}, tr("Backing up…"), [this](const QJsonObject&) { m_said->say(tr("The log is backed up.")); });
    });
    top->addWidget(m_now);
    column->addLayout(top);

    auto* card = new QWidget(page);
    card->setObjectName(QStringLiteral("secondCopy"));
    card->setAttribute(Qt::WA_StyledBackground);
    card->setStyleSheet(WorkspacePreview::lookQss(QStringLiteral("QWidget#secondCopy { background: %1; border: 1px solid %2; border-radius: 4px; }")
                                                      .arg(Style::kInsetBg, Style::kInsetBorder), card));
    auto* copy = new QHBoxLayout(card);
    copy->setContentsMargins(11, 8, 11, 8);
    auto* lines = new QVBoxLayout;
    lines->setSpacing(1);
    QLabel* const title = makeLabel(QStringLiteral("secondTitle"), 12, Style::kTextPrimary, card);
    title->setText(tr("Keep a second copy on this computer"));
    title->setWordWrap(true);
    lines->addWidget(title);
    m_secondWords = makeLabel(QStringLiteral("secondWords"), 12, Style::kTextSecondary, card);
    m_secondWords->setWordWrap(true);
    lines->addWidget(m_secondWords);
    copy->addLayout(lines, 1);
    m_secondFolder = makeButton(QStringLiteral("secondFolder"), tr("Folder…"), card);
    copy->addWidget(m_secondFolder);
    m_secondOn = makeButton(QStringLiteral("secondOn"), tr("Off"), card);
    m_secondOn->setCheckable(true);
    m_secondOn->setAccessibleName(title->text());
    copy->addWidget(m_secondOn);
    column->addWidget(card);
    const auto choose = [this] {
        const QString folder = m_chooseFolder(this);
        if (!folder.isEmpty()) { m_second->set(true, folder); }
        showSecond();
    };
    connect(m_secondFolder, &QPushButton::clicked, this, choose);
    connect(m_secondOn, &QPushButton::clicked, this, [this, choose](bool on) {
        if (on && m_second->folder().isEmpty()) {
            choose();
        } else {
            m_second->set(on, m_second->folder());
            showSecond();
        }
    });

    auto* list = new QWidget(page);
    list->setObjectName(QStringLiteral("backups"));
    list->setAttribute(Qt::WA_StyledBackground);
    list->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QWidget#backups { background: %1; border: 1px solid %2; } QWidget#backup { border-top: 1px solid %2; } "
                       "QWidget#backupLook { background: %3; }").arg(Style::kInsetBg, Style::kInsetBorder, Style::kPanelBg), list));
    m_rows = new QVBoxLayout(list);
    m_rows->setContentsMargins(1, 1, 1, 1);
    m_rows->setSpacing(0);
    auto* head = new QWidget(list);
    auto* names = new QHBoxLayout(head);
    names->setContentsMargins(9, 6, 9, 6);
    names->setSpacing(8);
    for (const auto& [text, wide] : {std::pair{tr("When (UTC)"), kWhenWide}, {tr("Why"), 0}, {tr("Contacts"), kCountWide}, {QString(), 62}}) {
        QLabel* const label = makeLabel(QStringLiteral("backupsHead"), 12, Style::kTextSecondary, head, true);
        label->setText(text);
        if (wide > 0) { label->setFixedWidth(wide); }
        names->addWidget(label, wide > 0 ? 0 : 1);
        if (wide == kCountWide) { m_countHead = label; }
    }
    m_rows->addWidget(head);
    column->addWidget(list);
    m_status = makeLabel(QStringLiteral("backupsStatus"), 12, Style::kTextSecondary, page);
    m_status->setWordWrap(true);
    column->addWidget(m_status);
    column->addStretch(1);
    m_said = new UndoBar(QStringLiteral("backupsSaid"), this);
    outer->addWidget(m_said);

    if (second) { connect(second, &SecondCopy::changed, this, &BackupsPanel::showSecond); }
    if (logbook) {
        connect(logbook, &LogbookAccess::documentChanged, this, [this] {
            const QJsonObject json = m_logbook->document();
            const QString last = json.value("backup").toObject().value("last").toString();
            const QString trouble = json.value("problem").toString() + json.value("logProblem").toString();
            if (isVisible() && (last != m_last || trouble != m_logTrouble)) { read(); }
            showOnlyHere();
        });
        connect(logbook, &LogbookAccess::stateChanged, this, [this] {
            m_cannotSave.clear(); // It may be another Core.
            if (isVisible()) { read(); }
        });
        connect(LogWork::of(logbook), &LogWork::changed, this, &BackupsPanel::showOnlyHere);
        // What a restore would do is another thing after the log has changed.
        // An import changes it many times, and each comparison reads all of it.
        m_compareAgain.setSingleShot(true);
        connect(&m_compareAgain, &QTimer::timeout, this, &BackupsPanel::compare);
        connect(logbook, &LogbookAccess::changed, this, &BackupsPanel::lookForRestore);
        connect(logbook, &LogbookAccess::changed, this, [this] {
            if (!isVisible() || m_open.isEmpty() || m_busy || m_replace) { return; }
            if (!std::exchange(m_preview, {}).isEmpty()) { refresh(); }
            m_compareAgain.start(kQuietMs);
        });
    }
    showSecond();
    refresh();
}

void BackupsPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    read();
    showOnlyHere();
}

void BackupsPanel::resizeEvent(QResizeEvent* event)
{
    LogbookPanel::resizeEvent(event);
    const bool narrow = width() < 420;
    if (std::exchange(m_narrow, narrow) != narrow) {
        m_countHead->setVisible(!narrow);
        refresh();
    }
}

QString BackupsPanel::cannot() const
{
    if (!m_logbook) { return tr("There is no logbook in this window."); }
    if (m_logbook->state() == LogbookAccess::State::Ready) { return {}; }
    return m_logbook->state() == LogbookAccess::State::NotConnected ? tr("The Core keeps the backups. Connect to it to see them.")
                                                                    : m_logbook->unavailableReason();
}

void BackupsPanel::read()
{
    if (!cannot().isEmpty()) {
        m_open.clear();
        refresh();
        return;
    }
    const QJsonObject json = m_logbook->document();
    m_last = json.value("backup").toObject().value("last").toString();
    m_logTrouble = json.value("problem").toString() + json.value("logProblem").toString();
    m_logbook->ask({{"type", "backup"}, {"action", "list"}}, [self = QPointer<BackupsPanel>(this)](const QJsonObject& answer) {
        if (!self) { return; }
        self->m_read = true;
        const bool ok = answer.value("ok").toBool();
        self->m_problem = ok ? QString() : answer.value("reason").toString(tr("The backups could not be read."));
        if (ok) {
            self->m_backups = answer.value("backups").toArray();
            self->m_replace = answer.value("replace").toBool();
            self->m_missing = answer.value("missing").toBool();
        }
        const bool there = std::any_of(self->m_backups.begin(), self->m_backups.end(), [&](const QJsonValue& one) {
            return one.toObject().value("id").toString() == self->m_open;
        });
        if (!there) { self->m_open.clear(); }
        self->refresh();
    });
}

void BackupsPanel::ask(const QString& action, const QString& id, const QString& busy, std::function<void(const QJsonObject&)> done)
{
    if (m_busy || !cannot().isEmpty()) { return; }
    m_busy = true;
    m_said->say(busy);
    refresh();
    const QUuid restore = action == "restore" ? QUuid::createUuid() : QUuid();
    if (!restore.isNull()) { m_lateRestore = QUuid(); }
    QJsonObject request{{"type", "backup"}, {"action", action}};
    if (!id.isEmpty()) { request.insert("id", id); }
    if (!restore.isNull()) { request.insert("opId", restore.toString(QUuid::WithoutBraces)); }
    m_logbook->ask(request, [self = QPointer<BackupsPanel>(this), restore, done = std::move(done)](const QJsonObject& answer) {
        if (!self) { return; }
        self->m_busy = false;
        if (answer.value("ok").toBool()) {
            self->m_open.clear();
            done(answer);
        } else {
            self->m_said->say(answer.value("reason").toString(tr("That did not work. Nothing was changed.")));
            if (answer.value("unanswered").toBool()) {
                self->m_open.clear(); // The log may be another one soon.
                if (!restore.isNull()) {
                    self->m_lateRestore = restore;
                    self->m_lateDone = done;
                    self->lookForRestore();
                }
            }
        }
        self->read();
    });
}

// The log says it when the Core has done it after all.
void BackupsPanel::lookForRestore()
{
    if (m_lateRestore.isNull() || !m_logbook || !m_logbook->log()) { return; }
    m_logbook->log()->ask<bool>(this, [group = m_lateRestore](LogbookStore& store) {
        const auto groups = store.groups(0, kLatestGroups);
        return std::any_of(groups.cbegin(), groups.cend(), [&group](const auto& one) { return one.groupId == group; });
    }, [this, group = m_lateRestore](bool there) {
        if (!there || group != m_lateRestore) { return; }
        m_lateRestore = QUuid();
        std::exchange(m_lateDone, {})({{"groupId", group.toString(QUuid::WithoutBraces)}});
        read();
    });
}

void BackupsPanel::look(const QString& id)
{
    m_open = id;
    m_preview = {};
    ++m_comparison;
    m_comparing = false;
    refresh();
    compare();
}

void BackupsPanel::compare()
{
    m_compareAgain.stop();
    if (m_open.isEmpty() || m_busy || m_replace || !cannot().isEmpty()) { return; }
    if (m_comparing) {
        m_compareAgain.start(kQuietMs);
        return;
    }
    m_comparing = true;
    m_logbook->ask({{"type", "backup"}, {"action", "preview"}, {"id", m_open}},
                   [self = QPointer<BackupsPanel>(this), asked = ++m_comparison](const QJsonObject& answer) {
        if (!self || self->m_comparison != asked) { return; }
        self->m_comparing = false;
        if (self->m_compareAgain.isActive()) { return; } // The log has changed since.
        self->m_preview = answer;
        self->refresh();
    });
}

void BackupsPanel::showOnlyHere()
{
    const QString title = onlyHereTitle(m_logbook);
    m_onlyBox->setVisible(!title.isEmpty());
    // Another panel, now closed, may have begun it.
    const LogWork* const work = LogWork::of(m_logbook);
    const bool can = !m_busy && !(work && work->isBusy());
    m_onlyAdd->setEnabled(can);
    m_onlyLeave->setEnabled(can);
    if (title.isEmpty() || !isVisible()) { return; }
    setWords(m_onlyWords, title);
    // While they are added there are fewer after each batch.
    if (!can || title == m_onlyShown) { return; }
    m_onlyShown = title;
    m_logbook->log()->ask<QStringList>(this, [](LogbookStore& store) {
        QStringList calls;
        for (const ContactChange& one : store.onlyHere()) { calls << one.fields.value(QStringLiteral("CALL")); }
        return calls;
    }, [this](const QStringList& calls) {
        const qsizetype more = calls.size() - kMostCalls;
        setWords(m_onlySome, calls.mid(0, kMostCalls).join(QStringLiteral(", "))
                                 + (more > 0 ? tr(" and %1 more").arg(QLocale().toString(more)) : QString()));
        m_onlySome->setVisible(!m_onlySome->text().isEmpty());
    });
}

std::function<void()> BackupsPanel::undoOf(const QUuid& group)
{
    if (group.isNull()) { return {}; }
    return [this, group] {
        m_logbook->undo(group, [self = QPointer<BackupsPanel>(this)](const ApplyResult& result) {
            if (!self) { return; }
            const bool done = result.status == ApplyResult::Status::Applied || result.status == ApplyResult::Status::AlreadyApplied;
            self->m_said->say(done ? tr("Undone.") : result.reason);
        });
    };
}

void BackupsPanel::addOnlyHere()
{
    if (m_busy) { return; }
    m_busy = true;
    m_said->say(tr("Adding them to the log…"));
    refresh();
    // For the log, and not for this panel, which may be closed meanwhile.
    m_logbook->log()->ask<QVector<ContactChange>>(m_logbook, [](LogbookStore& store) { return store.onlyHere(); },
                                                  [self = QPointer<BackupsPanel>(this), log = m_logbook](const QVector<ContactChange>& contacts) {
        LogChanger::Job job;
        job.title = tr("Added %1 from this computer's older copy").arg(contactsInWords(contacts.size()));
        job.source = LogSource::Import;
        job.changes = contacts;
        job.said = [](const LogChanger::Outcome& outcome) {
            const QString added = tr("Added %1 to the log.").arg(partInWords(outcome.done, outcome.asked));
            return outcome.problem.isEmpty() ? added : outcome.done > 0 ? added + u' ' + outcome.problem : outcome.problem;
        };
        if (!self) {
            LogChanger(log, nullptr).run(job, {}); // It goes on without this one.
            return;
        }
        self->m_changer->run(job, [panel = self.data()](const LogChanger::Outcome& outcome) {
            panel->m_busy = false;
            panel->m_said->say(outcome.words, panel->undoOf(outcome.group));
            // What restoring a backup would do is another thing now.
            panel->m_open.isEmpty() ? panel->refresh() : panel->look(QString(panel->m_open));
        });
    });
}

void BackupsPanel::leaveOnlyHereOut()
{
    if (m_busy) { return; }
    using Left = std::pair<QVector<QUuid>, QString>;
    m_logbook->log()->ask<Left>(this, [](LogbookStore& store) {
        Left out;
        for (const ContactChange& one : store.onlyHere()) { out.first.append(one.uid); }
        if (!store.leaveOut(out.first, true)) { out.second = store.error(); }
        return out;
    }, [this](const Left& left) {
        m_logbook->wake();
        if (!left.second.isEmpty()) {
            m_said->say(left.second);
            return;
        }
        m_said->say(tr("Left out. The older copy is still kept on this computer."), [this, contacts = left.first] {
            m_logbook->log()->ask<bool>(this, [contacts](LogbookStore& store) { return store.leaveOut(contacts, false); }, [this](bool) {
                m_logbook->wake();
                m_said->say(tr("Undone."));
            });
        });
    });
}

void BackupsPanel::refresh()
{
    const QString cannot = this->cannot();
    const bool can = cannot.isEmpty() && !m_busy;
    m_replaceBox->setVisible(m_replace && cannot.isEmpty());
    showOnlyHere();
    setWords(m_replaceWords, m_missing
        ? tr("The log file is missing or empty. Nothing was made in its place. Choose a backup below and press Look, or start a new, empty log.")
        : tr("The log file is damaged. It was left as it is. Choose a backup below and press Look. The damaged file is kept beside the log."));
    m_startNew->setVisible(m_missing);
    m_startNew->setEnabled(can);
    m_now->setEnabled(can && !m_replace);
    m_now->setToolTip(!cannot.isEmpty() ? cannot : m_replace ? tr("There is no log to back up.") : QString());
    while (m_rows->count() > 1) {
        const std::unique_ptr<QLayoutItem> item(m_rows->takeAt(1));
        if (QWidget* const row = item->widget()) {
            row->hide();
            row->deleteLater();
        }
    }
    const bool list = cannot.isEmpty() && m_problem.isEmpty();
    if (list) {
        for (const QJsonValue& value : std::as_const(m_backups)) {
            const QJsonObject backup = value.toObject();
            m_rows->addWidget(makeRow(backup));
            if (backup.value("id").toString() == m_open) { m_rows->addWidget(makeLook(backup)); }
        }
    }
    const QString trouble = m_logbook ? m_logbook->document().value("backup").toObject().value("problem").toString() : QString();
    setWords(m_status, !cannot.isEmpty() ? cannot : !m_problem.isEmpty() ? m_problem : !m_read ? tr("Asking for the backups…")
                       : m_backups.isEmpty() ? tr("No backups so far. The first one is made tonight.") : trouble);
    m_status->setVisible(!m_status->text().isEmpty());
}

QWidget* BackupsPanel::makeRow(const QJsonObject& backup)
{
    const QString id = backup.value("id").toString();
    auto* row = new QWidget(this);
    row->setObjectName(QStringLiteral("backup"));
    row->setAttribute(Qt::WA_StyledBackground);
    auto* line = new QHBoxLayout(row);
    line->setContentsMargins(9, 4, 9, 4);
    line->setSpacing(8);
    const auto add = [&](const char* name, const QString& words, int wide) {
        QLabel* const label = makeLabel(QLatin1String(name), 12, Style::kTextPrimary, row);
        label->setText(words);
        label->setWordWrap(wide == 0);
        if (wide > 0) { label->setFixedWidth(wide); }
        line->addWidget(label, wide > 0 ? 0 : 1);
    };
    add("backupWhen", whenOf(backup), kWhenWide);
    const qint64 contacts = backup.value("contacts").toInteger();
    const QString why = backup.value("why").toString();
    add("backupWhy", m_narrow ? tr("%1, %2").arg(why, contactsInWords(contacts)) : why, 0);
    if (!m_narrow) { add("backupContacts", QLocale().toString(contacts), kCountWide); }
    const bool open = id == m_open;
    QPushButton* const look = makeButton(QStringLiteral("backupLookAt"), open ? tr("Close") : tr("Look…"), row);
    look->setFixedWidth(62);
    look->setEnabled(!m_busy);
    look->setAccessibleName(open ? tr("Close the backup of %1").arg(whenOf(backup)) : tr("Look at the backup of %1").arg(whenOf(backup)));
    // The row goes with the press.
    connect(look, &QPushButton::clicked, this, [this, id = open ? QString() : id] { this->look(id); }, Qt::QueuedConnection);
    line->addWidget(look);
    return row;
}

void BackupsPanel::saveAsAdif(const QJsonObject& backup)
{
    if (m_busy || !cannot().isEmpty()) { return; }
    m_busy = true;
    m_said->say(tr("Reading the backup…"));
    refresh();
    const QString name = QStringLiteral("logbook-backup-%1.adi").arg(whenOf(backup).remove(u':').replace(u' ', u'-'));
    LogExporter::saveBackup(m_logbook, this, backup.value("id").toString(), [this, name] { return m_chooseFile(this, name); },
                            [this](LogExporter::Saved saved, const QString& words) {
        m_busy = false;
        if (saved == LogExporter::Saved::CoreTooOld) { m_cannotSave = words; }
        m_said->say(words);
        refresh();
    });
}

QWidget* BackupsPanel::makeLook(const QJsonObject& backup)
{
    const QString id = backup.value("id").toString();
    auto* box = new QWidget(this);
    box->setObjectName(QStringLiteral("backupLook"));
    box->setAttribute(Qt::WA_StyledBackground);
    auto* column = new QVBoxLayout(box);
    column->setContentsMargins(11, 9, 11, 9);
    column->setSpacing(4);
    const auto add = [&](const char* name, const QString& words, const char* color) {
        QLabel* const label = makeLabel(QLatin1String(name), 12, color, box);
        label->setText(words);
        label->setWordWrap(true);
        column->addWidget(label);
    };
    // The buttons come last. A file needs no log here, so it can always be asked for.
    const auto finish = [&](QPushButton* first) {
        auto* buttons = new FlowLayout(nullptr, 8);
        if (first) { buttons->addWidget(first); }
        QPushButton* const save = makeButton(QStringLiteral("backupSave"), tr("Save as ADIF…"), box);
        save->setEnabled(!m_busy && m_cannotSave.isEmpty());
        connect(save, &QPushButton::clicked, this, [this, backup] { saveAsAdif(backup); }, Qt::QueuedConnection);
        buttons->addWidget(save);
        column->addLayout(buttons);
        if (!m_cannotSave.isEmpty()) { add("lookCannotSave", m_cannotSave, Style::kTextSecondary); }
        return box;
    };
    if (m_replace) {
        add("lookTitle", tr("This backup has %1. It takes the place of the log.").arg(contactsInWords(backup.value("contacts").toInteger())),
            Style::kTextPrimary);
        add("lookNote", tr("Contacts logged after %1 UTC are not in it.").arg(whenOf(backup)), Style::kTextSecondary);
        QPushButton* const use = makeButton(QStringLiteral("backupUse"), tr("Use this backup"), box, true);
        use->setEnabled(!m_busy);
        connect(use, &QPushButton::clicked, this, [this, id, count = backup.value("contacts").toInteger()] {
            ask(QStringLiteral("useInstead"), id, tr("Putting the backup in place…"), [this, count](const QJsonObject&) {
                m_said->say(tr("The backup is your log now, with %1.").arg(contactsInWords(count)));
            });
        }, Qt::QueuedConnection);
        return finish(use);
    }
    if (m_preview.isEmpty()) {
        add("lookTitle", tr("Comparing this backup with your log…"), Style::kTextSecondary);
        return finish(nullptr);
    }
    if (!m_preview.value("ok").toBool()) {
        add("lookTitle", m_preview.value("reason").toString(tr("This backup could not be read.")), Style::kAmberText);
        return finish(nullptr);
    }
    const int back = m_preview.value("bringsBack").toInt();
    const int away = m_preview.value("movesToDeleted").toInt();
    const int changed = m_preview.value("changes").toInt();
    const int left = m_preview.value("leftOut").toInt();
    if (back + away + changed == 0) {
        add("lookTitle", tr("This backup is the same as your log now. There is nothing to restore."), Style::kTextPrimary);
    } else {
        add("lookTitle", tr("Restoring this backup will:"), Style::kTextPrimary);
        // A few of each stand in the answer, in this order.
        const QJsonArray samples = m_preview.value("sampleWords").toArray();
        const int most = 7;
        const bool fits = samples.size() == std::min(back, most) + std::min(away, most) + std::min(changed, most);
        qsizetype at = 0;
        for (const auto& [name, count, words] : {std::tuple{"lookBack", back, tr("bring back %1")},
                                                 {"lookAway", away, tr("move %1 to Deleted")}, {"lookChanged", changed, tr("undo edits to %1")}}) {
            add(name, QStringLiteral("• ") + words.arg(contactsInWords(count)), Style::kTextPrimary);
            QStringList some;
            for (int i = 0; fits && i < std::min(count, most); ++i) { some << samples.at(at++).toString(); }
            if (!some.isEmpty()) {
                add("lookSamples", QStringLiteral("    ") + some.join(QStringLiteral("; ")) + (count > most ? tr("; and more") : QString()),
                    Style::kTextSecondary);
            }
        }
    }
    if (left > 0) {
        add("lookLeft", tr("%1 in it have no callsign or no time and are left out.").arg(contactsInWords(left)), Style::kTextSecondary);
    }
    const bool same = back + away + changed == 0;
    if (!same) { add("lookNote", tr("Your log is backed up first, and you can undo this. Wavelog gets the same changes."), Style::kTextSecondary); }
    QPushButton* const restore = makeButton(QStringLiteral("backupRestore"), tr("Restore"), box, true);
    restore->setEnabled(!m_busy && !same);
    connect(restore, &QPushButton::clicked, this, [this, id, when = whenOf(backup)] {
        ask(QStringLiteral("restore"), id, tr("Restoring…"), [this, when](const QJsonObject& answer) {
            const QUuid group(answer.value("groupId").toString());
            m_said->say(tr("The log is as it was on %1 UTC.").arg(when), undoOf(group));
        });
    }, Qt::QueuedConnection);
    return finish(restore);
}

void BackupsPanel::showSecond()
{
    const bool log = m_second && m_logbook && m_logbook->log();
    const bool on = log && m_second->isOn();
    m_secondOn->setChecked(on);
    m_secondOn->setText(on ? tr("On") : tr("Off"));
    m_secondOn->setEnabled(log);
    m_secondFolder->setEnabled(log);
    QString words = tr("The Core always keeps its own.");
    if (!log) {
        words = tr("There is no logbook in this window.");
    } else if (on) {
        words = !m_second->problem().isEmpty() ? m_second->problem()
            : m_second->isWriting()            ? tr("Saving it in %1…").arg(QDir::toNativeSeparators(m_second->folder()))
                                               : tr("The newest one is in %1").arg(QDir::toNativeSeparators(m_second->folder()));
        if (const QString older = m_second->olderFile(); m_second->problem().isEmpty() && !older.isEmpty()) {
            words += tr(". An older one is kept too, as the log has lost many contacts since: %1").arg(QFileInfo(older).fileName());
        }
    }
    setWords(m_secondWords, words);
}

} // namespace NereusSDR
