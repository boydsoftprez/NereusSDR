// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook.
#pragma once
#include "gui/NereusGuiExport.h"

#include <QWidget>

#include <functional>

class QLabel;
class QMenu;
class QPushButton;

namespace NereusSDR {

class ContactInProgress;

// The park, the summit and the contest that go on every contact now, on one
// line, with a way to finish. It is hidden while there is none. At the top of
// the logbook it is as wide as its words, and in a form as wide as that is.
class NEREUS_GUI_EXPORT RunningBar final : public QWidget {
    Q_OBJECT
public:
    RunningBar(ContactInProgress* contact, bool inHeader, QWidget* parent);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    struct Run {
        QString words;  // "Activating US-9004"
        QString finish; // "Finish US-9004"
        QString cannot; // Why not now. Empty when it can.
        std::function<void()> end;
    };
    QList<Run> runs();
    void refresh();
    void fit();

    ContactInProgress* const m_contact;
    const bool m_inHeader;
    QLabel* m_words;
    QPushButton* m_finish;
    QMenu* m_menu; // For more than one.
    QString m_all;
    QString m_problem;
};

} // namespace NereusSDR
