// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
// Modification history (NereusSDR):
//   2026-12-26 - Created. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
// no-port-check: NereusSDR-original.
#include "gui/hotkeys/TransmitButtonGuard.h"

#include "gui/hotkeys/HotKeyDispatcher.h"

#include <QAbstractButton>
#include <QCoreApplication>
#include <QDialog>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPushButton>
#include <QVariant>

namespace NereusSDR {

namespace {

constexpr char kIdProperty[] = "transmitButtonAction";
constexpr char kWhileDownProperty[] = "transmitButtonKeysWhileDown";

QString markOf(const QAbstractButton* button)
{
    return button != nullptr ? button->property(kIdProperty).toString() : QString();
}

bool isEnter(int key) { return key == Qt::Key_Return || key == Qt::Key_Enter; }

bool isButtonKey(int key) { return key == Qt::Key_Space || key == Qt::Key_Select || isEnter(key); }

// Enter in a dialog presses its default button by itself (QDialog::keyPressEvent).
QAbstractButton* defaultButtonOf(QObject* watched)
{
    const auto* const dialog = qobject_cast<QDialog*>(watched);
    if (dialog == nullptr) {
        return nullptr;
    }
    const QList<QPushButton*> buttons = dialog->findChildren<QPushButton*>();
    for (QPushButton* const button : buttons) {
        if (button->isDefault() && button->isVisible()) {
            return button;
        }
    }
    return nullptr;
}

} // namespace

TransmitButtonGuard::TransmitButtonGuard(HotKeyDispatcher* dispatcher, QObject* parent)
    : QObject(parent)
    , m_dispatcher(dispatcher)
{
    QCoreApplication::instance()->installEventFilter(this);
}

void TransmitButtonGuard::mark(QAbstractButton* button, const QString& id, Keys keys)
{
    if (button == nullptr) {
        return;
    }
    button->setProperty(kIdProperty, id.isEmpty() ? QVariant() : QVariant(id));
    button->setProperty(kWhileDownProperty, keys == Keys::Press);
}

bool TransmitButtonGuard::taken(const QAbstractButton* button) const
{
    const QString id = markOf(button);
    if (id.isEmpty() || !button->isEnabled()) {
        return false;
    }
    // This press turns the button off, whatever another place shows.
    const bool turnsOff = id == QLatin1String("tx.twotone") && button->isChecked();
    return m_dispatcher->takesOldPress(id, turnsOff);
}

bool TransmitButtonGuard::mousePressed(QAbstractButton* button)
{
    m_taken.clear();
    if (!taken(button)) {
        return false;
    }
    m_taken = button;
    return true;
}

bool TransmitButtonGuard::keyPressed(QObject* watched, const QKeyEvent* event)
{
    if (!isButtonKey(event->key())) {
        return false;
    }
    auto* button = qobject_cast<QAbstractButton*>(watched);
    if (button == nullptr && isEnter(event->key())) {
        button = defaultButtonOf(watched);
    }
    if (button == nullptr) {
        return false;
    }
    if (event->isAutoRepeat() && m_taken == button) {
        return true;
    }
    return mousePressed(button);
}

void TransmitButtonGuard::letGo(QAbstractButton* button) const
{
    // Pressed in time, but let go in the hold-up: its click would come late.
    // A button that keys while it is down must hear its release.
    if (button->isDown() && !button->property(kWhileDownProperty).toBool() && taken(button)) {
        button->setDown(false);
    }
}

bool TransmitButtonGuard::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick: {
        auto* const button = qobject_cast<QAbstractButton*>(watched);
        return button != nullptr && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton
            && mousePressed(button);
    }
    case QEvent::KeyPress:
        return keyPressed(watched, static_cast<QKeyEvent*>(event));
    case QEvent::MouseButtonRelease: {
        auto* const button = qobject_cast<QAbstractButton*>(watched);
        const auto* const mouse = static_cast<QMouseEvent*>(event);
        if (button == nullptr || mouse->button() != Qt::LeftButton) {
            return false;
        }
        if (m_taken == button) {
            m_taken.clear();
            return true;
        }
        if (button->rect().contains(mouse->position().toPoint())) {
            letGo(button);
        }
        return false;
    }
    case QEvent::KeyRelease: {
        auto* const button = qobject_cast<QAbstractButton*>(watched);
        const auto* const key = static_cast<QKeyEvent*>(event);
        if (button == nullptr || !isButtonKey(key->key())) {
            return false;
        }
        if (m_taken == button) {
            if (!key->isAutoRepeat()) {
                m_taken.clear();
            }
            return true;
        }
        if (!key->isAutoRepeat()) {
            letGo(button);
        }
        return false;
    }
    default:
        return false;
    }
}

} // namespace NereusSDR
