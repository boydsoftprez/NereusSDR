#pragma once
// =================================================================
// src/gui/containers/PanadapterContent.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. A panadapter as container content:
// the container item borrows a live pan from PanadapterStack and gives it
// back. No upstream client puts its panadapter in a meter container.
// Design: docs/architecture/2026-12-04-pan-container-workspace-plan.md.
// =================================================================
// Modification history (NereusSDR):
//   2026-12-04 - Pan container plan phase 1. Written for NereusSDR by
//                 J.J. Boyd (KG4VCF), with AI-assisted implementation via
//                 Anthropic Claude Code.
//   2026-12-04 - A closed (hidden) container sends its pan home after
//                 kReturnDelayMs and takes it back when reopened. Bench
//                 report: closing it made the pan vanish with it. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "gui/NereusGuiExport.h"

#include <QPointer>
#include <QString>
#include <QWidget>

class QLabel;
class QTimer;

namespace NereusSDR {

class ContainerContentRegistry;
class PanadapterStack;

namespace PanadapterContent {

/// The content type. Deliberately not "applet:": workspace migration and
/// reset treat every "applet:" entry as a one-of-a-kind applet.
inline constexpr const char* kTypeId = "view:panadapter";
/// Config key naming the pan ("pan-0" .. "pan-4").
inline constexpr const char* kPanIdKey = "panId";
/// The most pans a layout holds (3h2), so the most the property offers.
inline constexpr int kMaxPans = 5;

/// Register the panadapter item. `stack` may be null (a session with no pan
/// stack): the item is then listed as unavailable.
NEREUS_GUI_EXPORT void registerContent(ContainerContentRegistry& registry,
                                       PanadapterStack* stack);

/// "pan-1" -> "Panadapter 2", for the placeholder and property labels.
NEREUS_GUI_EXPORT QString displayName(const QString& panId);

} // namespace PanadapterContent

/// A container item that shows one pan of the stack.
///
/// The stack keeps owning the applet; the slot borrows it while it is shown
/// (PanadapterStack::lendPanadapter) and gives it back when it is destroyed.
/// It also gives it back the moment any of its ancestors is about to be
/// reparented -- a container popping out, docking, or a workspace reconcile
/// moving it -- because the spectrum's native GPU surface may only change
/// windows through the stack's teardown. It borrows again once it is shown in
/// the new place.
///
/// Closing the container (a hide: the workspace never deletes on close), or
/// hiding the item, sends the pan back to the console after kReturnDelayMs;
/// showing it again takes the pan back. The delay is shorter than the
/// stack's hidden grace, so the pan is never judged shown nowhere for it,
/// and it lets a container that hides for a moment during a move or rebuild
/// keep its pan. A minimized window is not a hide (isVisible stays true).
///
/// With no stack (preview tiles) it is an inert placeholder.
class NEREUS_GUI_EXPORT PanadapterSlot : public QWidget {
    Q_OBJECT
public:
    PanadapterSlot(PanadapterStack* stack, const QString& panId, QWidget* parent = nullptr);
    ~PanadapterSlot() override;

    QString panId() const { return m_panId; }
    /// Whether the stack currently lends this slot its pan.
    bool holdsPan() const;
    /// The placeholder text shown while the pan is not here (test seam).
    QString placeholderText() const;

    /// How long the slot stays hidden before its pan goes home.
    static constexpr int kReturnDelayMs = 400;

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void tryBorrow();
    void giveBack();
    void watchAncestors();
    void refreshPlaceholder();

    QPointer<PanadapterStack> m_stack;
    QString m_panId;
    QLabel* m_placeholder {nullptr};
    QList<QPointer<QWidget>> m_watched;
    QTimer* m_returnTimer {nullptr};
};

} // namespace NereusSDR
