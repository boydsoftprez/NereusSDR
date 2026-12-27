// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once
#include "gui/NereusGuiExport.h"

#include <QMap>
#include <QObject>
#include <QSet>
#include <QString>
#include <QWidget>

#include <functional>

namespace NereusSDR {

// The panels of the logbook window that are in the main window for now, and
// the layout each was sent from. A panel is in one of the two windows, never in
// both. Kept in Logbook/InMainWindow, as
// {"<panel>":{"layout":"<layout>","stays":true}}.
class NEREUS_GUI_EXPORT SentPanels final : public QObject {
    Q_OBJECT
public:
    explicit SentPanels(QObject* parent = nullptr);
    void send(const QString& id, const QString& layout);
    // It was in the main window already, so it stays there when it goes back.
    void setStays(const QString& id);
    void takeBack(const QString& id);
    bool isAway(const QString& id) const { return m_away.contains(id); }
    QString layoutOf(const QString& id) const { return m_away.value(id).layout; }
    QSet<QString> ids() const { return QSet<QString>(m_away.keyBegin(), m_away.keyEnd()); }

signals:
    void sent(const QString& id);
    void returned(const QString& id, bool stays);

private:
    void save();
    struct Away {
        QString layout;
        bool stays{false};
    };
    QMap<QString, Away> m_away;
};

// Shown at the top of a panel in the main window while it is there on loan.
class NEREUS_GUI_EXPORT PutBackBar final : public QWidget {
public:
    PutBackBar(SentPanels* sent, const QString& id, std::function<void()> putBack, QWidget* parent);
};

} // namespace NereusSDR
