// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#pragma once
#include "gui/NereusGuiExport.h"

#include <QHash>
#include <QWidget>

class QBoxLayout;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPushButton;

namespace NereusSDR {

class ContactInProgress;

// The form of the contact in progress, for the logbook window and for the main
// window. Enter logs the contact and Esc clears it, in any field.
class NEREUS_GUI_EXPORT ContactEntry final : public QWidget {
    Q_OBJECT
public:
    ContactEntry(ContactInProgress* contact, const QString& logWords, QWidget* parent);
    // Beside Clear, for the panel's own buttons.
    QHBoxLayout* buttons() const { return m_buttons; }
    void focusCall();
    // Something to say until the next callsign is typed.
    void say(const QString& words);
    // The last contact that was saved, as in "Saved W1AW on 20m".
    QString savedCall() const { return m_savedCall; }
    QString savedWords() const { return tr("Saved %1 on %2").arg(m_savedCall, m_savedBand); }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    QWidget* makeField(const QString& name, const QString& title, const QString& adifName);
    void refresh();
    void showPlaces();
    void fitPickers();
    void refreshContest();

    ContactInProgress* const m_contact;
    QLabel* m_notice;
    QLineEdit* m_call;
    QLabel* m_who;
    QLabel* m_where;
    QBoxLayout* m_choices; // The band and mode, and the location.
    QComboBox* m_band;
    QComboBox* m_mode;
    QWidget* m_from;
    QComboBox* m_place;
    QHash<QString, QLineEdit*> m_fields; // By ADIF name.
    QHash<QString, QLabel*> m_marks;
    // In a contest the exchange takes the place of the grid, and what is sent
    // that of the name and the comment.
    QWidget* m_grid;
    QWidget* m_exchange;
    QList<QWidget*> m_words;
    QLabel* m_sends;
    QPushButton* m_log;
    QHBoxLayout* m_buttons;
    QLabel* m_status;
    QPushButton* m_back;
    QString m_said;
    QString m_savedCall, m_savedBand;
    bool m_saving{false};
    bool m_failed{false};
};

} // namespace NereusSDR
