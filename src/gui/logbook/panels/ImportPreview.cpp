// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original import of contacts from a file.
#include "ImportPreview.h"

#include "core/LogbookStore.h"
#include "core/logbook/LogbookWorker.h"
#include "gui/logbook/LogbookLook.h"
#include "models/logbook/LogbookAccess.h"

#include <QCheckBox>
#include <QFile>
#include <QFileInfo>
#include <QHeaderView>
#include <QLocale>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {
constexpr qint64 kLargestFile = 512LL * 1024 * 1024;
}

ImportPreview::ImportPreview(LogbookAccess* logbook, QWidget* parent)
    : QDialog(parent)
    , m_logbook(logbook)
    , m_changer(new LogChanger(logbook, this))
    , m_dropped(std::make_shared<std::atomic<bool>>(false))
{
    setObjectName(QStringLiteral("importPreview"));
    connect(m_changer, &LogChanger::progressed, this, [this](int done, int asked) {
        m_words->setText(tr("Added %1 of %2…").arg(QLocale().toString(done), contactsInWords(asked)));
    });
    setWindowTitle(tr("Import contacts"));
    setStyleSheet(WorkspacePreview::lookQss(QStringLiteral("QDialog#importPreview { background: %1; }").arg(Style::kAppBg), this));
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(16, 12, 16, 12);
    column->setSpacing(8);
    m_title = makeLabel(QStringLiteral("importTitle"), 18, Style::kTextPrimary, this, true);
    m_title->setWordWrap(true);
    column->addWidget(m_title);
    m_words = makeLabel(QStringLiteral("importWords"), 13, Style::kTextPrimary, this);
    m_words->setWordWrap(true);
    column->addWidget(m_words);
    m_counts = makeLabel(QStringLiteral("importCounts"), 13, Style::kTextPrimary, this);
    m_counts->setWordWrap(true);
    column->addWidget(m_counts);
    m_items = new QTreeWidget(this);
    m_items->setObjectName(QStringLiteral("importItems"));
    m_items->setAccessibleName(tr("Contacts that are not simply new"));
    m_items->setHeaderLabels({tr("Callsign"), tr("Date, time (UTC)"), tr("Band"), tr("Mode")});
    m_items->setSelectionMode(QAbstractItemView::NoSelection);
    m_items->header()->setStretchLastSection(true);
    m_items->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QTreeWidget { background: %1; color: %2; border: 1px solid %3; }"
                       "QHeaderView::section { background: %4; color: %2; border: none; padding: 3px 4px; }")
            .arg(Style::kPanelBg, Style::kTextPrimary, Style::kInsetBorder, Style::kButtonBg), m_items));
    column->addWidget(m_items, 1);
    m_similar = new QCheckBox(this);
    m_similar->setObjectName(QStringLiteral("importSimilar"));
    m_similar->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kCheckBoxStyle), m_similar));
    connect(m_similar, &QCheckBox::toggled, this, [this] { showPlan(); });
    column->addWidget(m_similar);
    m_services = makeLabel(QStringLiteral("importServices"), 12, Style::kTextSecondary, this);
    m_services->setWordWrap(true);
    column->addWidget(m_services);
    m_room = new QWidget(this); // Below the words, while there is no list to take it.
    column->addWidget(m_room, 1);

    auto* buttons = new QHBoxLayout;
    const auto button = [this, buttons](const char* name, const QString& words, bool main = false) {
        QPushButton* const out = makeButton(QString::fromLatin1(name), words, this, main);
        out->setAutoDefault(false);
        buttons->addWidget(out);
        return out;
    };
    m_add = button("importAdd", {}, true);
    connect(m_add, &QPushButton::clicked, this, &ImportPreview::add);
    m_send = button("importSend", tr("Send these to my services"));
    connect(m_send, &QPushButton::clicked, this, &ImportPreview::sendToServices);
    m_undo = button("importUndo", tr("Undo"));
    connect(m_undo, &QPushButton::clicked, this, [this] {
        m_undo->setEnabled(false);
        m_send->setEnabled(false);
        if (!m_logbook) { return; }
        m_logbook->undo(m_group, [self = QPointer<ImportPreview>(this)](const ApplyResult& result) {
            if (!self) { return; }
            using Status = ApplyResult::Status;
            if (result.status == Status::Applied || result.status == Status::AlreadyApplied) {
                self->m_group = QUuid();
                self->m_added.clear();
                self->m_told = tr("The import was undone.");
                self->m_words->setText(self->m_told);
                self->m_services->clear();
            } else {
                self->m_words->setText(result.reason);
                self->m_undo->setEnabled(result.status == Status::Failed);
            }
            self->showSend();
        });
    });
    buttons->addStretch(1);
    m_close = button("importClose", tr("Cancel"));
    connect(m_close, &QPushButton::clicked, this, [this] {
        if (m_step == Step::Adding) {
            m_changer->stop();
            m_close->setEnabled(false);
        } else {
            reject();
        }
    });
    column->addLayout(buttons);
    if (m_logbook) {
        connect(m_logbook, &LogbookAccess::stateChanged, this, [this] {
            if (m_sending) { return; } // It is answered when that is over.
            showSend();
            nameServices();
        });
    }
    resize(560, 440);
}

ImportPreview::~ImportPreview() { m_dropped->store(true); }

void ImportPreview::show(Step step, const QString& words)
{
    m_step = step;
    m_words->setText(words);
    m_counts->setVisible(step == Step::Plan);
    m_items->setVisible(step == Step::Plan && !m_plan.items.isEmpty());
    m_room->setVisible(step != Step::Plan || m_plan.items.isEmpty());
    m_similar->setVisible(step == Step::Plan && m_plan.similar > 0);
    m_services->setVisible(step == Step::Plan || step == Step::Done);
    m_add->setVisible(step == Step::Plan);
    m_send->setVisible(step == Step::Done);
    m_undo->setVisible(step == Step::Done);
    m_close->setEnabled(true);
    m_close->setText(step == Step::Adding ? tr("Stop") : step == Step::Done || step == Step::Problem ? tr("Close") : tr("Cancel"));
}

void ImportPreview::start(const QString& path)
{
    m_file = QFileInfo(path).fileName();
    m_title->setText(tr("Import %1").arg(m_file));
    show(Step::Reading, tr("Reading the file and comparing it with your log…"));
    QDialog::open();
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) {
        show(Step::Problem, tr("There is no logbook in this window."));
        return;
    }
    struct Reading {
        std::unique_ptr<LogFiles::Planner> planner;
        QString problem;
    };
    const auto reading = std::make_shared<Reading>();
    log->inBatches(this, [reading, path, dropped = m_dropped](LogbookStore& store) {
        if (dropped->load()) { return false; }
        if (!reading->planner) {
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly)) {
                reading->problem = file.errorString();
                return false;
            }
            if (file.size() > kLargestFile) {
                reading->problem = tr("It is larger than 512 MB.");
                return false;
            }
            const QByteArray adif = file.readAll();
            if (file.error() != QFileDevice::NoError) {
                reading->problem = file.errorString();
                return false;
            }
            reading->planner = std::make_unique<LogFiles::Planner>(adif);
        }
        return reading->planner->next(store);
    }, [this, reading, dropped = m_dropped] {
        if (dropped->load()) { return; }
        if (reading->planner) { m_plan = reading->planner->plan(); }
        const QString problem = reading->problem.isEmpty() ? m_plan.problem : reading->problem;
        if (!problem.isEmpty()) {
            show(Step::Problem, tr("%1 could not be read. %2").arg(m_file, problem));
            return;
        }
        if (m_plan.fresh + m_plan.duplicate + m_plan.similar + m_plan.unreadable == 0) {
            show(Step::Problem, tr("There are no contacts in %1. An ADIF file is needed.").arg(m_file));
            return;
        }
        using Kind = ImportPlan::Kind;
        const auto group = [this](Kind kind, int count, const QString& title) {
            if (count == 0) { return; }
            auto* const top = new QTreeWidgetItem(m_items, {title});
            top->setFirstColumnSpanned(true);
            int shown = 0;
            for (const ImportPlan::Item& item : std::as_const(m_plan.items)) {
                if (item.kind != kind) { continue; }
                new QTreeWidgetItem(top, {item.call.isEmpty() ? tr("No callsign") : item.call,
                                          item.utc.isValid() ? item.utc.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm"))
                                                             : tr("No valid time"),
                                          item.band, item.mode});
                ++shown;
            }
            if (shown < count) {
                (new QTreeWidgetItem(top, {tr("and %1 more").arg(contactsInWords(count - shown))}))->setFirstColumnSpanned(true);
            }
            top->setExpanded(kind != Kind::Duplicate);
        };
        group(Kind::Similar, m_plan.similar, tr("Close to one in your log: same callsign, band and mode within two minutes"));
        group(Kind::Unreadable, m_plan.unreadable, tr("Cannot be read"));
        group(Kind::Duplicate, m_plan.duplicate, tr("Already in your log or in Deleted"));
        m_items->resizeColumnToContents(1);
        m_items->setColumnWidth(0, 150);
        show(Step::Plan, tr("Nothing has been added so far."));
        showPlan();
    });
}

qsizetype ImportPreview::wanted() const
{
    return m_plan.toAdd.size() + (m_similar->isChecked() ? m_plan.toAddToo.size() : 0);
}

void ImportPreview::showPlan()
{
    if (m_step != Step::Plan) { return; }
    QStringList lines{tr("New: %1").arg(contactsInWords(m_plan.fresh)),
                      tr("Already in your log or in Deleted: %1").arg(contactsInWords(m_plan.duplicate))};
    if (m_plan.similar > 0) { lines << tr("Close to one in your log: %1").arg(contactsInWords(m_plan.similar)); }
    if (m_plan.unreadable > 0) { lines << tr("Cannot be read: %1").arg(contactsInWords(m_plan.unreadable)); }
    m_counts->setText(lines.join(u'\n'));
    m_similar->setText(tr("Also add the %1 close to one in your log").arg(contactsInWords(m_plan.similar)));
    const qsizetype count = wanted();
    m_add->setText(count > 0 ? tr("Add %1").arg(contactsInWords(count)) : tr("Nothing to add"));
    m_add->setEnabled(count > 0);
    m_services->setText(tr("The log is backed up first. Nothing goes to your logging services unless you choose it afterwards."));
}

void ImportPreview::add()
{
    if (m_step != Step::Plan || wanted() == 0) { return; }
    LogChanger::Job job;
    job.source = LogSource::Import;
    job.title = tr("Imported contacts from %1").arg(m_file);
    job.changes = m_plan.toAdd;
    if (m_similar->isChecked()) { job.changes += m_plan.toAddToo; }
    QVector<QUuid> contacts;
    for (const ContactChange& change : std::as_const(job.changes)) { contacts.append(change.uid); }
    show(Step::Adding, tr("Adding %1…").arg(contactsInWords(contacts.size())));
    m_changer->run(job, [this, contacts](const LogChanger::Outcome& outcome) {
        m_added = contacts.mid(0, outcome.done); // They are added in this order.
        m_group = outcome.group;
        m_told = outcome.done == outcome.asked
            ? tr("Added %1 from %2.").arg(contactsInWords(outcome.done), m_file)
            : tr("Added %1 of %2 from %3. %4").arg(QLocale().toString(outcome.done), contactsInWords(outcome.asked), m_file, outcome.problem);
        show(Step::Done, m_told);
        showSend();
        nameServices();
    });
}

void ImportPreview::showSend()
{
    if (m_step != Step::Done) { return; }
    const bool ready = m_logbook && m_logbook->state() == LogbookAccess::State::Ready;
    m_undo->setEnabled(!m_group.isNull());
    const bool none = ready && m_on && m_on->isEmpty();
    m_send->setEnabled(ready && !none && !m_sent && !m_added.isEmpty());
    if (!m_added.isEmpty() && !m_sent) {
        m_services->setText(none ? tr("They are in your log only. No logging service is turned on in Setup, so they cannot be sent to one.")
            : ready && m_on ? tr("They are in your log only. The button sends them to %1.").arg(servicesInWords(*m_on))
            : ready ? tr("They are in your log only. Nothing was sent to a logging service.")
                                  : tr("They cannot be sent to your services now. %1").arg(m_logbook ? m_logbook->unavailableReason() : QString()));
    }
}

// Again when the Core is back, because another device may have changed it.
void ImportPreview::nameServices()
{
    if (m_step != Step::Done || m_added.isEmpty() || m_sent || m_naming || !m_logbook || m_logbook->state() != LogbookAccess::State::Ready) { return; }
    m_naming = true;
    LogChanger::askServices(m_logbook, this, [this](const std::optional<QStringList>& names) {
        m_naming = false;
        m_on = names;
        if (!m_sending) { showSend(); }
    });
}

void ImportPreview::sendToServices()
{
    if (m_step != Step::Done || m_added.isEmpty() || m_sent) { return; }
    m_sent = true;
    m_sending = true;
    m_send->setEnabled(false);
    m_services->setText(tr("Asking the Core…"));
    LogChanger::sendToServices(m_logbook, this, m_added, [this](bool ok, const QString& words) {
        m_sent = ok;
        m_sending = false;
        showSend();
        m_services->setText(words);
    });
}

void ImportPreview::done(int result)
{
    if (m_step == Step::Adding) { return; } // Stop first. It takes no time.
    m_dropped->store(true);
    QDialog::done(result);
    if (!m_told.isEmpty()) { emit added(m_told, m_group); }
}

} // namespace NereusSDR
