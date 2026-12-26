// =================================================================
// src/gui/widgets/NumberBoxGuard.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original. For a number box on a page that scrolls: the wheel
// changes it only when the operator has clicked or tabbed into it, so turning
// the wheel over the page scrolls the page; and a page can tell that a number
// is still being typed, so a refresh does not put the old one back.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Created. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
// =================================================================
#pragma once

#include <QAbstractSpinBox>
#include <QEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QObject>

namespace NereusSDR {

class NumberBoxGuard : public QObject {
public:
    /// Once per box, before the page connects to it, so the box no longer
    /// counts as being typed in when the page hears of the new value.
    static void attach(QAbstractSpinBox* box) { new NumberBoxGuard(box); }   // the box owns it

    /// The operator has typed in `box` and not entered it yet.
    static bool isBeingTyped(const QAbstractSpinBox* box)
    {
        return box != nullptr && box->hasFocus() && box->property(kTyping).toBool();
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Wheel && !m_box->hasFocus()) {
            event->ignore();   // the page scrolls instead
            return true;
        }
        if (entersNumber(*event)) {
            m_box->setProperty(kTyping, false);
        }
        return QObject::eventFilter(watched, event);
    }

private:
    static constexpr const char* kTyping = "nereusNumberBeingTyped";

    // What makes the box take the typed number, seen before it does: Enter, a
    // step by key, arrow or wheel, and leaving the box.
    static bool entersNumber(const QEvent& event)
    {
        switch (event.type()) {
        case QEvent::FocusIn:
        case QEvent::FocusOut:
        case QEvent::MouseButtonPress:   // the arrows; the text has its own widget
        case QEvent::Wheel:
            return true;
        case QEvent::KeyPress:
            switch (static_cast<const QKeyEvent&>(event).key()) {
            case Qt::Key_Return:
            case Qt::Key_Enter:
            case Qt::Key_Up:
            case Qt::Key_Down:
            case Qt::Key_PageUp:
            case Qt::Key_PageDown:
                return true;
            default:
                return false;
            }
        default:
            return false;
        }
    }

    explicit NumberBoxGuard(QAbstractSpinBox* box)
        : QObject(box)
        , m_box(box)
    {
        box->setFocusPolicy(Qt::StrongFocus);   // not WheelFocus, the default
        box->installEventFilter(this);
        if (auto* edit = box->findChild<QLineEdit*>()) {
            connect(edit, &QLineEdit::textEdited, this,
                    [this] { m_box->setProperty(kTyping, true); });
        }
        connect(box, &QAbstractSpinBox::editingFinished, this,
                [this] { m_box->setProperty(kTyping, false); });
    }

    QAbstractSpinBox* m_box;
};

} // namespace NereusSDR
