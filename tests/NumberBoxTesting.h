#pragma once
// =================================================================
// tests/NumberBoxTesting.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original test helper.
//
// The mouse wheel and the keyboard over a Setup page's number box, for the
// boxes src/gui/widgets/NumberBoxGuard.h guards.
//
// Modification history (NereusSDR):
//   2026-12-25: Created. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QAbstractSpinBox>
#include <QApplication>
#include <QWheelEvent>

namespace NumberBoxTesting {

// One wheel step up over the box. Sent to the box itself: a sent event does
// not climb from its text to it, as the mouse's own does.
inline void wheelOver(QAbstractSpinBox* box)
{
    const QPointF at(4.0, 4.0);
    QWheelEvent event(at, box->mapToGlobal(at), QPoint(), QPoint(0, 120), Qt::NoButton,
                      Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(box, &event);
}

// Shows the page as the active window, so a box in it can have focus.
inline bool activate(QWidget& page)
{
    page.show();
    page.activateWindow();
    return QTest::qWaitForWindowActive(&page);
}

// Puts the cursor in the box, with its number selected for typing over.
inline void enter(QAbstractSpinBox* box)
{
    box->setFocus();
    box->selectAll();
}

} // namespace NumberBoxTesting
