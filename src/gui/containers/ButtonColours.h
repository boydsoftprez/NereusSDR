#pragma once
// =================================================================
// src/gui/containers/ButtonColours.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. The operator's button colours for a
// container item (TX Keying, TX VOX, TX Chain, Roundtable controls): text,
// resting gradient and selected gradient, the five choices the RX Filter
// item already offers, laid over every button in the item.
// =================================================================
// Modification history (NereusSDR):
//   2026-12-05 - Written for NereusSDR by J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include "gui/NereusGuiExport.h"
#include "gui/containers/ContainerContentRegistry.h"

#include <QColor>
#include <QJsonObject>
#include <QString>
#include <QVector>

class QWidget;

namespace NereusSDR::ButtonColours {

/// The colours chosen for an item; an invalid colour is "not chosen" and
/// leaves that part of the buttons' own look alone.
struct Set {
    QColor text;
    QColor restingTop;
    QColor restingBottom;
    QColor selectedTop;
    QColor selectedBottom;
    bool isEmpty() const
    {
        return !text.isValid() && !restingTop.isValid() && !restingBottom.isValid()
            && !selectedTop.isValid() && !selectedBottom.isValid();
    }
};

/// The colours an entry's config holds: "buttonText", "backgroundTop",
/// "backgroundBottom", "selectedTop", "selectedBottom" (the RX Filter
/// item's keys). A key that is absent is not chosen.
NEREUS_GUI_EXPORT Set fromConfig(const QJsonObject& config);

/// The five colour properties for an item's settings, under those keys.
NEREUS_GUI_EXPORT QVector<ContentProperty> properties();

/// Lays `colours` over every push and tool button under `root` (root
/// included), and keeps it there when a button restyles itself (MOX going
/// red) or a button is added later. An empty set takes it off again. The
/// buttons' own style sheets are kept: the colours are one marked block
/// appended to each, so they win, and removing the block restores the
/// button exactly. The block has no px values, so container zoom
/// (WidgetZoom) and these colours never rescale each other.
NEREUS_GUI_EXPORT void apply(QWidget* root, const Set& colours);

/// The block apply() appends for `colours` (empty for an empty set).
/// Public for tests.
NEREUS_GUI_EXPORT QString block(const Set& colours);

} // namespace NereusSDR::ButtonColours
