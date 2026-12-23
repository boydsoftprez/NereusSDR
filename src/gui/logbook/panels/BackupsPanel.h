// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Backups panel of the station logbook.
#pragma once
#include "gui/logbook/LogbookPanel.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QPointer>

#include <functional>

class QLabel;
class QPushButton;
class QVBoxLayout;

namespace NereusSDR {

class LogbookAccess;
class SecondCopy;
class UndoBar;

// The backups of the log. Look says what one would change before it can be
// restored. When the log itself is missing or damaged, one of them can take its
// place.
class NEREUS_GUI_EXPORT BackupsPanel final : public LogbookPanel {
    Q_OBJECT
public:
    // `chooseFolder` asks the operator for a folder, and answers with none when
    // it was closed.
    // `chooseFile` does so for the ADIF file of a backup, with a name to start from.
    using ChooseFile = std::function<QString(QWidget* over, const QString& name)>;
    BackupsPanel(LogbookAccess* logbook, SecondCopy* second, QWidget* parent, std::function<QString(QWidget*)> chooseFolder = {},
                 ChooseFile chooseFile = {});
    QString id() const override { return QStringLiteral("backups"); }
    QString title() const override;
    QSize usableMinimum() const override { return {320, 180}; }

protected:
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void read();
    void refresh();
    void look(const QString& id);
    void ask(const QString& action, const QString& id, const QString& busy, std::function<void(const QJsonObject&)> done);
    QWidget* makeRow(const QJsonObject& backup);
    QWidget* makeLook(const QJsonObject& backup);
    void saveAsAdif(const QJsonObject& backup);
    void showSecond();
    QString cannot() const;

    const QPointer<LogbookAccess> m_logbook;
    const QPointer<SecondCopy> m_second;
    const std::function<QString(QWidget*)> m_chooseFolder;
    const ChooseFile m_chooseFile;
    QWidget* m_replaceBox;
    QLabel* m_replaceWords;
    QPushButton* m_startNew;
    QPushButton* m_now;
    QLabel* m_secondWords;
    QPushButton* m_secondOn;
    QPushButton* m_secondFolder;
    QVBoxLayout* m_rows;
    QLabel* m_countHead{nullptr};
    bool m_narrow{false}; // The count stands with the reason then.
    QLabel* m_status;
    UndoBar* m_said;
    QJsonArray m_backups;
    QString m_problem;  // Why there is no list.
    QString m_open;     // The backup that is looked at.
    QJsonObject m_preview;
    QString m_cannotSave; // Why this Core gives no backup as ADIF, once it has said so.
    QString m_last;     // The Core's newest, when the list was asked for.
    QString m_logTrouble;
    bool m_replace{false};
    bool m_missing{false};
    bool m_busy{false};
    bool m_read{false};
};

} // namespace NereusSDR
