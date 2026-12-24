// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#include "ContactActions.h"

#include "LogChanger.h"
#include "models/logbook/LogbookAccess.h"
#include "panels/ContactEditor.h"

#include <utility>

namespace NereusSDR {

ContactActions::ContactActions(LogbookAccess* logbook, QWidget* panel, std::function<QDateTime()> now)
    : QObject(panel), m_logbook(logbook), m_panel(panel), m_now(std::move(now)), m_changer(new LogChanger(logbook, this))
{
}

ContactEditor* ContactActions::editor()
{
    if (!m_editor) {
        m_editor = new ContactEditor(m_logbook, m_panel, m_now);
        connect(m_editor, &ContactEditor::saved, this, &ContactActions::said);
    }
    return m_editor;
}

void ContactActions::edit(const QVector<QUuid>& contacts)
{
    if (!contacts.isEmpty()) { editor()->open(contacts); }
}

void ContactActions::remove(const QVector<QUuid>& contacts)
{
    change(contacts, LogAction::Delete, tr("Deleted %1"), tr("Moved %1 to Deleted."));
}

void ContactActions::restore(const QVector<QUuid>& contacts)
{
    change(contacts, LogAction::Restore, tr("Restored %1"), tr("Restored %1."));
}

void ContactActions::change(const QVector<QUuid>& contacts, LogAction action, const QString& title, const QString& did)
{
    if (contacts.isEmpty()) { return; }
    LogChanger::Job job;
    job.title = title.arg(contactsInWords(contacts.size()));
    job.contacts = contacts;
    job.action = action;
    job.said = [did](const LogChanger::Outcome& outcome) {
        QStringList words;
        if (outcome.done > 0) { words << did.arg(partInWords(outcome.done, outcome.asked)); }
        if (!outcome.problem.isEmpty()) { words << outcome.problem; }
        return words.join(u' ');
    };
    m_changer->run(job, [this](const LogChanger::Outcome& outcome) { emit said(outcome.words, outcome.group); });
}

void ContactActions::undo(const QUuid& group)
{
    if (!m_logbook || group.isNull()) { return; }
    m_logbook->undo(group, [self = QPointer<ContactActions>(this), group](const ApplyResult& result) {
        if (!self) { return; }
        using Status = ApplyResult::Status;
        const bool done = result.status == Status::Applied || result.status == Status::AlreadyApplied;
        emit self->said(done ? tr("Undone.") : result.reason,
                        result.status == Status::Failed ? group : QUuid()); // Only that may be tried again.
    });
}

} // namespace NereusSDR
