// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
// Modification history (NereusSDR):
//   2026-12-26 - Created: a click on a transmit button made while the window
//                was held up keys nothing. J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
// no-port-check: NereusSDR-original.
// Clicks, and Space or Enter on a focused button, wait in the event loop as
// hot keys do. Each button that can key the radio is marked with what it does,
// and one application filter asks HotKeyDispatcher::takesOldPress about it
// before the button sees the press. The buttons drawn inside meters are no
// widgets: MainWindow::onContainerOtherButtonClicked asks for those.
#pragma once

#include "gui/NereusGuiExport.h"

#include <QObject>
#include <QPointer>
#include <QString>

class QAbstractButton;
class QKeyEvent;
class QMouseEvent;

namespace NereusSDR {

class HotKeyDispatcher;

class NEREUS_GUI_EXPORT TransmitButtonGuard final : public QObject {
    Q_OBJECT

public:
    // Click: keys when it is let go. Press: keys while it is down.
    enum class Keys { Click, Press };

    explicit TransmitButtonGuard(HotKeyDispatcher* dispatcher, QObject* parent = nullptr);

    // `button` keys the radio, as the hot key action `id` does where there is
    // one. An empty id takes the mark off.
    static void mark(QAbstractButton* button, const QString& id, Keys keys = Keys::Click);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool mousePressed(QAbstractButton* button);
    bool keyPressed(QObject* watched, const QKeyEvent* event);
    // True when the press was an old one that may not key.
    bool taken(const QAbstractButton* button) const;
    // A press the button already has, let go now.
    void letGo(QAbstractButton* button) const;

    HotKeyDispatcher* const m_dispatcher;
    // Its press was taken, so its release is too.
    QPointer<QAbstractButton> m_taken;
};

} // namespace NereusSDR
