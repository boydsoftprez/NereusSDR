// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once

#include "core/logbook/LogTypes.h"
#include "gui/NereusGuiExport.h"

#include <QObject>
#include <QPointer>
#include <QUuid>
#include <QVector>
#include <QWidget>

#include <functional>

class QMessageBox;

namespace NereusSDR {

class ContactEditor;
class LogbookAccess;
class LogChanger;

// What the operator can do with contacts in the log, the same from every panel:
// change them in the editor, delete and restore them, and take that back.
class NEREUS_GUI_EXPORT ContactActions final : public QObject {
    Q_OBJECT
public:
    // For `panel`, which owns the editor's window. Without a `now` the editor
    // goes by this computer's clock.
    ContactActions(LogbookAccess* logbook, QWidget* panel, std::function<QDateTime()> now = {});

    ContactEditor* editor(); // Made when it is first asked for.
    void edit(const QVector<QUuid>& contacts);
    void remove(const QVector<QUuid>& contacts); // To Deleted. Many only after a question.
    void restore(const QVector<QUuid>& contacts);
    void undo(const QUuid& group);

signals:
    // What came of it, in words. With a group, Undo takes that back.
    void said(const QString& words, const QUuid& undoGroup);

private:
    void askToRemove(const QVector<QUuid>& contacts);
    void change(const QVector<QUuid>& contacts, LogAction action, const QString& title, const QString& did);

    const QPointer<LogbookAccess> m_logbook;
    QWidget* const m_panel;
    const std::function<QDateTime()> m_now;
    LogChanger* m_changer;
    QPointer<ContactEditor> m_editor;
    QPointer<QMessageBox> m_question;
};

} // namespace NereusSDR
