// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original contest log files.
#pragma once
#include "core/logbook/Cabrillo.h"
#include "gui/NereusGuiExport.h"

#include <QDialog>
#include <QPointer>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

namespace NereusSDR {

class LogbookAccess;

// What stands above the contacts of a contest log, and where to save it.
class NEREUS_GUI_EXPORT CabrilloDialog final : public QDialog {
    Q_OBJECT
public:
    // Without a known contest it is the newest in the log. Deletes itself.
    static CabrilloDialog* open(LogbookAccess* logbook, const ContestSession& contest, QWidget* parent);
    CabrilloDialog(LogbookAccess* logbook, const ContestSession& contest, QWidget* parent);

    void saveTo(const QString& path);

signals:
    void exported(const QString& words); // Or why it was not.

private:
    void take(const ContestSession& session, const ContestScore& score);
    CabrilloHeader header() const;
    void check();

    const QPointer<LogbookAccess> m_logbook;
    ContestSession m_session;
    ContestScore m_score;
    QLabel* m_title;
    QComboBox* m_operator;
    QComboBox* m_assisted;
    QComboBox* m_band;
    QComboBox* m_power;
    QComboBox* m_transmitter;
    QLabel* m_noCategories;
    QLineEdit* m_location;
    QLineEdit* m_club;
    QLineEdit* m_operators;
    QLineEdit* m_name;
    QPlainTextEdit* m_address;
    QLineEdit* m_email;
    QPlainTextEdit* m_soapbox;
    QLabel* m_problem;
    QPushButton* m_save{nullptr};
    bool m_known{false};
    bool m_busy{false};
};

} // namespace NereusSDR
