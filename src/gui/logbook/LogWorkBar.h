// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original changes to many logged contacts.
#pragma once
#include "gui/NereusGuiExport.h"

#include <QPointer>
#include <QTimer>
#include <QWidget>

class QLabel;
class QPushButton;

namespace NereusSDR {

class LogbookAccess;
class LogWork;

// How far a large change to the log is, with Stop. When it ends after the panel
// that asked for it was closed, what came of it stands here, with Undo. It is
// hidden while there is nothing of either.
class NEREUS_GUI_EXPORT LogWorkBar final : public QWidget {
    Q_OBJECT
public:
    // A change that takes less than this is not worth a line of its own.
    static constexpr int kPatienceMs = 400;

    explicit LogWorkBar(LogbookAccess* logbook, QWidget* parent);

private:
    void refresh();

    const QPointer<LogWork> m_work;
    QTimer m_patience;
    bool m_long{false};
    QLabel* m_words;
    QPushButton* m_stop;
    QPushButton* m_undo;
    QPushButton* m_close;
};

} // namespace NereusSDR
