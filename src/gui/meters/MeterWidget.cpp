// =================================================================
// src/gui/meters/MeterWidget.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/MeterManager.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-13 - Animate ANAN needles between measured readings.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-16 - G2e supply fallback for the stock ANAN voltage needle.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-10 - QRhi initialize and first frame also restart the workspace
//                 switch cover's quiet period (WorkspaceSwitchCover). Brian
//                 Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.5.
//   2026-12-04 - QRhi initialize, release and first frame report to
//                 ProfileSwitchTrace during a timed profile switch.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-02 - The background layer's painter ends before its texture
//                 upload is described, so the upload shares the image
//                 instead of deep-copying it. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-11-09 - On Intel macOS meters paint with QPainter. Each GPU meter
//                 was its own Metal swapchain, and Qt waits on every other
//                 swapchain before the spectrum presents a waterfall row.
//   2026-11-09 - On Intel macOS each meter color buffer is logical pixels.
//                 Device-pixel meter frames were waiting on Metal inside the
//                 window repaint that also places waterfall rows.
//   2026-10-26 - Fix wave round 2: a click box added to the widget again is
//                 connected once (it stepped twice after a host rebuild).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Fix wave R2: a click box sets a signal text's own units
//                 (SignalTextItem::setOwnUnits), kept when the global unit
//                 setting changes. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-26 - Click focus; keyPressEvent sends a key to the item last
//                 under the pointer (MeterItem::handleKeyPress), and moving
//                 off an item or leaving the meter tells that item the
//                 pointer left; a VFO display's screens ask for a repaint.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - removeItem clears a removed LED's result from
//                 LedResultRegistry, so it never gates a text overlay.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - leaveEvent tells items the pointer left (hover boxes);
//                 unavailableReasonAt asks the item for a reason at the
//                 point first (MeterItem::reasonAt). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - An item whose variable 1 reads a data source still gets
//                 the readings it takes beside it (readingBindingsBesideMmio:
//                 a HISTORY item's axis 1). J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-10-26 - Click box actions (Thetis clsMeter.MouseUp): a click box
//                 goes to a display group, steps the group (wrapping at the
//                 highest group in use) or steps the units of the topmost
//                 item under it with units; %group% text shows the group.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Data source (MMIO) readings for every variable an item
//                 reads: index 1 and up reach setSecondaryValue, cached and
//                 replayed like index 0. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-26 - Fade on RX / TX: setItemTxState gives every item the
//                 transmit state, and clears every item's history on a
//                 change (Thetis OnMox / ZeroOut); clearItemHistory();
//                 advanceMeters steps each item's fade and repaints while it
//                 moves; drawFadeVeils on the CPU and GPU paths.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-25 - Per-item update interval: updateMeterValue skips an item
//                 whose interval has not passed (MeterItem::acceptsUpdate).
//                 Bar presets, composites and waveform faces keep their own
//                 cadence and are not throttled here. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-25 - setItemTxState gives fade covers, VFO displays and button
//                 grids the transmit state, on change and when added.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-12 - Shared accessory display readings and independent legal
//                 marker / display scale by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-10-08 - Rotor control plan Task 5: a rotator dial repaints when
//                 its rotor's heading moves (RotatorItem::repaintRequested).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-04 — Selected RX source identity and RX-only presentation reset by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-03 — Invalidate handled interaction layers by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-10-02 — Mixed container ownership, persistence and source routing by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-02 — Composite reading/replay/cadence contracts by J.J. Boyd
//                 (KG4VCF), with AI-assisted implementation via OpenAI Codex.
//   2026-09-30 - the geometry buffer is written only in a frame that binds
//                 it (drawsGeometryLayer); with no geometry pipeline (a
//                 shader failed to load) every frame's write stayed pending
//                 in Qt's Metal backend. GUI memory leak follow-up. J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-27 - Task 25: keep unbound filter/click-box and producerless
//                 PB SNR items saved but not rendered. J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//   2026-09-24 - R-R3-49: an item whose feature is not built yet
//                 (the Voice Rec/Play control) is kept and saved but not
//                 drawn and takes no clicks. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-09-24 - R-R3-49: the Discord control was removed; a saved one is
//                 dropped on load with one log line and the rest of the
//                 container loads. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-09-25 - iPhone app plan Task 39 (D14, R-IOS-13): an unavailable
//                 binding's items are drawn dimmed with the reason as their
//                 tooltip (setBindingUnavailable). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Workspace preview data colours: the default background
//                 and the unavailable veil read
//                 WorkspacePreview::dataBackground() (navy until a choice
//                 is made). J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-08 - JJ's data colour decision: the default background is the
//                 container's, the user's colour when the container has
//                 one, and is redrawn when the container's changes. J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - %group% text also reaches text overlays. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

/*  MeterManager.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2020-2026 Richard Samphire MW0LGE

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

The author can be reached by email at

mw0lge@grange-lane.co.uk
*/
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

// Modification history (NereusSDR):
//   2026-10-12 - Refresh cached text layers when the workspace floor changes.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#include "core/ControlRanges.h"
#include "MeterWidget.h"
#include "gui/containers/ContentFade.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ProfileSwitchTrace.h"
#include "gui/containers/WorkspaceSwitchCover.h"
#include "gui/containers/LegacyContainerImporter.h"
#include "MeterItem.h"
#include "core/LogCategories.h"
#include "gui/UnbuiltFeatures.h"
#include "MeterPoller.h"

// All item types for deserializeItems() registry
#include "SpacerItem.h"
#include "FadeCoverItem.h"
#include "LEDItem.h"
#include "HistoryGraphItem.h"
#include "MagicEyeItem.h"
#include "NeedleScalePwrItem.h"
#include "SignalTextItem.h"
#include "DialItem.h"
#include "TextOverlayItem.h"
#include "WebImageItem.h"
#include "FilterDisplayItem.h"
#include "RotatorItem.h"
#include "BandButtonItem.h"
#include "ModeButtonItem.h"
#include "FilterButtonItem.h"
#include "AntennaButtonItem.h"
#include "TuneStepButtonItem.h"
#include "OtherButtonItem.h"
#include "ButtonBoxItem.h"
#include "VoiceRecordPlayItem.h"
#include "VfoDisplayItem.h"
#include "ClockItem.h"
#include "ClickBoxItem.h"
#include "DataOutItem.h"
#include "WaveformMeterItem.h"
#include "presets/BarPresetItem.h"
#include "presets/CompositePresetItem.h"

#include <QElapsedTimer>
#include <QScopeGuard>
#include <QHelpEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QToolTip>
#include <QResizeEvent>
#include <algorithm>
#include <cmath>
#include <limits>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QStringList>
#include <chrono>

#ifdef NEREUS_GPU_SPECTRUM
#include <QFile>
#include <rhi/qshader.h>
#endif

namespace NereusSDR {

namespace {
// The highest display group any item is in (0: none). Thetis wraps at its
// container's group count (MeterManager.cs:31165-31174 [v2.10.3.15]);
// NereusSDR containers keep no group list, so the groups in use stand in.
int highestDisplayGroup(const QVector<MeterItem*>& items)
{
    int highest = 0;
    for (const MeterItem* item : items) {
        if (item) { highest = std::max(highest, item->displayGroup()); }
    }
    return highest;
}

// From Thetis MeterManager.cs:31165-31174 [v2.10.3.15]
// (incrementDisplayGroup / decrementDisplayGroup).
int steppedDisplayGroup(int group, int step, int highest)
{
    int next = group;
    if (step > 0) {
        next++;
        if (next > highest) { next = 0; }
    } else if (step < 0) {
        next--;
        if (next < 0) { next = highest; }
    }
    return next;
}

// An item's units as it shows them: a signal text's own units (a saved
// record sets those alone), else the item's unit mode.
MeterItem::MeterUnit shownUnit(const MeterItem* item)
{
    if (const auto* text = qobject_cast<const SignalTextItem*>(item)) {
        switch (text->units()) {
            case SignalTextItem::Units::SUnits: return MeterItem::MeterUnit::S;
            case SignalTextItem::Units::Uv:     return MeterItem::MeterUnit::uV;
            default:                            return MeterItem::MeterUnit::dBm;
        }
    }
    return item->unitMode();
}

// %group% text: the shown group's number, or nothing in a container with
// no groups (Thetis DisplayGroupText is empty with no group list,
// MeterManager.cs:31215-31224 [v2.10.3.15]). NereusSDR groups have no
// names, so the number stands in for one.
void feedDisplayGroupText(const QVector<MeterItem*>& items, int group)
{
    const QString text = (group > 0 || highestDisplayGroup(items) > 0)
        ? QString::number(group) : QString();
    for (MeterItem* item : items) {
        if (auto* textItem = qobject_cast<TextItem*>(item)) { textItem->setDisplayGroupText(text); }
        if (auto* overlay = qobject_cast<TextOverlayItem*>(item)) { overlay->setDisplayGroupText(text); }
    }
}
} // namespace

// ============================================================================
// Constructor / Destructor
// ============================================================================

MeterWidget::MeterWidget(QWidget* parent)
    : MeterBaseClass(parent)
{
    setMinimumSize(100, 80);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAutoFillBackground(false);
    setMouseTracking(true);
    // Keys reach the item under the pointer once the meter has been
    // clicked (Thetis needs only the pointer over the VFO display; a Qt
    // widget needs focus to get keys).
    setFocusPolicy(Qt::ClickFocus);

#ifdef NEREUS_GPU_SPECTRUM
    // Platform-specific QRhi backend selection.
    // Order matters: setApi() first, then WA_NativeWindow.
    // Mirrors SpectrumWidget.cpp:97-110 exactly.
#ifdef Q_OS_MAC
    setApi(QRhiWidget::Api::Metal);
    // Keep each native meter leaf isolated, like SpectrumWidget. Ancestor
    // promotion creates sibling RasterSurface windows before Qt sees their RHI.
    setAttribute(Qt::WA_DontCreateNativeAncestors);
    setAttribute(Qt::WA_NativeWindow);
#elif defined(Q_OS_WIN)
    setApi(QRhiWidget::Api::Direct3D11);
    setAttribute(Qt::WA_NativeWindow);
#endif
#else
    // CPU fallback: dark background
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, WorkspacePreview::dataBackground(QColor(0x0f, 0x0f, 0x1a), "panel"));
    setPalette(pal);
#endif

    qCDebug(lcMeter) << "MeterWidget created";
}

MeterWidget::~MeterWidget()
{
    emit aboutToDestroy();
    qCDebug(lcMeter) << "MeterWidget destroyed";
}

// ============================================================================
// Item Management
// ============================================================================

MeterItem* MeterWidget::itemAt(const QPoint& pos) const
{
    for (int i = m_items.size() - 1; i >= 0; --i) {
        MeterItem* item = m_items.at(i);
        if (item && item->hitTest(pos, width(), height())
            && !item->property("containerEntryId").toString().isEmpty()) {
            return item;
        }
    }
    return nullptr;
}

void MeterWidget::addItem(MeterItem* item)
{
    if (!item || m_items.contains(item)) { return; }
    if (!item->parent()) {
        item->setParent(this);
    }
    m_items.append(item);
    if (auto* face = qobject_cast<CompositePresetItem*>(item)) {
        disconnect(face, &CompositePresetItem::needleMoved, this, nullptr);
        connect(face, &CompositePresetItem::needleMoved, this, [this, face]() {
            if (isVisible()) { invalidatePresentation(face); }
        });
    }
    // Rotor control plan Task 5: the rotor's heading arrives outside the
    // meter poller; the dial asks to be repainted.
    if (auto* rotator = qobject_cast<RotatorItem*>(item)) {
        connect(rotator, &RotatorItem::repaintRequested, this,
                [this, rotator]() { invalidatePresentation(rotator); });
    }
    // A VFO display's band, mode, filter and tune step screens open on a
    // long press and close on a timer, outside the meter poller.
    if (auto* vfo = qobject_cast<VfoDisplayItem*>(item)) {
        connect(vfo, &VfoDisplayItem::repaintRequested, this,
                [this, vfo]() { invalidatePresentation(vfo); });
    }
    // Container item parity Task 47: a click box acts on the widget that
    // holds it, never on another (a preview copy acts on its own widget).
    // From Thetis MeterManager.cs:29814-29848 [v2.10.3.15] (MouseUp).
    if (auto* box = qobject_cast<ClickBoxItem*>(item)) {
        // A box taken out and added again (a host keeps an unchanged item
        // across a rebuild) is connected once: one click, one step.
        disconnect(box, &ClickBoxItem::actionRequested, this, nullptr);
        connect(box, &ClickBoxItem::actionRequested, this,
                [this, box](ClickBoxItem::Action action, int value) {
            if (!m_items.contains(box)) { return; }
            const int highest = highestDisplayGroup(m_items);
            switch (action) {
                case ClickBoxItem::Action::GoToGroup:
                    // Thetis DisplayGroup clamps to its groups
                    // (MeterManager.cs:31193-31200 [v2.10.3.15]).
                    setDisplayGroup(qBound(0, value, highest));
                    break;
                case ClickBoxItem::Action::ChangeGroup:
                    setDisplayGroup(steppedDisplayGroup(m_displayGroup, value, highest));
                    break;
                case ClickBoxItem::Action::CycleUnits: {
                    // The topmost shown item under the box with units
                    // (Thetis RelatedMeterItem, MeterManager.cs:31175-31186).
                    const QRectF boxRect(box->x(), box->y(), box->itemWidth(), box->itemHeight());
                    for (int i = m_items.size() - 1; i >= 0; --i) {
                        MeterItem* target = m_items[i];
                        if (target == box || !ClickBoxItem::supportsUnits(target) || !shouldRender(target)) { continue; }
                        const QRectF rect(target->x(), target->y(), target->itemWidth(), target->itemHeight());
                        if (!rect.intersects(boxRect)) { continue; }
                        const MeterItem::MeterUnit next = ClickBoxItem::steppedUnit(
                            shownUnit(target), value, target->bindingId() == MeterBinding::PbSnr);
                        // A signal text keeps a unit set on it (fix wave R2).
                        if (auto* text = qobject_cast<SignalTextItem*>(target)) {
                            text->setOwnUnits(SignalTextItem::unitsFor(next));
                        } else {
                            target->setUnitMode(next);
                        }
                        invalidateReadingLayers(true);
                        update();
                        break;
                    }
                    break;
                }
            }
        });
    }
    if (m_unitMode) { item->setUnitMode(*m_unitMode); }
    if (m_powerScale > 0) { if (m_explicitPowerScale) { item->setPowerScale(m_powerScale, m_powerScaleTop); } else { item->setPowerScale(m_powerScale); } }
    item->resetForTxTransition(m_mox);
    applyItemTxState(item, m_itemTxState);
    for (int binding : item->readingBindings()) {
        // With variable 1 on a data source, only the readings the item
        // takes beside it come from the radio.
        const bool radio = !item->hasMmioBinding() || item->readingBindingsBesideMmio().contains(binding);
        if (radio) { item->setBindingSupport(binding, bindingSupport(binding)); }
        if (radio) { item->setBindingUnavailable(binding, item->property("unsupportedSourceReason").toString().isEmpty()?m_unavailableBindings.value(binding):item->property("unsupportedSourceReason").toString()); }
        const auto cached = m_lastBindingValue.constFind(binding);
        if (!item->property("containerUnsupportedSource").toBool() && radio && cached != m_lastBindingValue.constEnd()) { deliverReading(item, binding, cached.value()); }
    }
#ifdef NEREUS_GPU_SPECTRUM
    markOverlayDirty();
    m_bgDirty = true;
#endif
    feedDisplayGroupText(m_items, m_displayGroup);
    update();
    if (item->hasMmioBinding()) {
        const auto cached = m_lastMmioReading.constFind(item->mmioSourceKey());
        if (cached != m_lastMmioReading.constEnd()) { updateMmioValue(item, cached->value, cached->reason, cached->support); }
    }
    for (int index = 1; index < MeterItem::kMaxMmioVariables; ++index) {
        if (!item->hasMmioBinding(index)) { continue; }
        const auto cached = m_lastMmioReading.constFind(item->mmioSourceKey(index));
        if (cached != m_lastMmioReading.constEnd()) { updateMmioValue(item, index, cached->value, cached->reason, cached->support); }
    }
    emit itemAdded(item);
}

void MeterWidget::removeItem(MeterItem* item)
{
    if (m_items.removeOne(item)) {
        m_legacyRecords.removeIf([item](const LegacyRecord& record) { return record.item == item; });
        // A removed LED's result no longer gates a text overlay.
        if (auto* led = qobject_cast<LEDItem*>(item)) {
            led->clearPublishedResult();
        }
#ifdef NEREUS_GPU_SPECTRUM
        markOverlayDirty();
        m_bgDirty = true;
#endif
        update();
        emit itemRemoved(item);
    }
}

void MeterWidget::replaceItems(const QVector<MeterItem*>& items)
{
    ContainerContentRegistry registry;
    QHash<QString, MeterItem*> replacements;
    for (MeterItem* item : items) { if (item) { replacements.insert(registry.captureMeterItem(*item).id,item); } }
    QVector<LegacyRecord> retained;
    for (const auto& record : m_legacyRecords) {
        if (!record.item) { retained.append(record); continue; }
        MeterItem* replacement = replacements.value(registry.captureMeterItem(*record.item).id,nullptr);
        if (replacement) { retained.append({record.raw,replacement}); }
    }
    // Reconciliation callers may reuse current objects. Detach those owned by
    // this widget before clearing, so clearItems cannot destroy a replacement.
    for (MeterItem* item : items) { if (item && item->parent() == this) { item->setParent(nullptr); } }
    clearItems();
    for (MeterItem* item : items) { addItem(item); }
    m_legacyRecords = retained;
}

void MeterWidget::clearItems()
{
    for (MeterItem* item : m_items) {
        if (item->parent() == this) {
            delete item;
        }
    }
    m_items.clear();
    m_legacyRecords.clear();
    emit displayVisibilityChanged();
#ifdef NEREUS_GPU_SPECTRUM
    markOverlayDirty();
    m_bgDirty = true;
#endif
    update();
}

void MeterWidget::deliverReading(MeterItem* item, int binding, double value)
{
    // Hold: keep the peaks. A reading that says "no signal" does not replace
    // what is shown; the next transmission's readings update it as usual.
    if (m_readingHold && isNoMeterReading(value)) { return; }
    if (binding == MeterBinding::HwVolts) {
        if (auto* face = qobject_cast<CompositePresetItem*>(item)) {
            face->pushHardwareVoltage(value, m_ananSupply);
            return;
        }
    }
    item->pushBindingValue(binding, value);
}

void MeterWidget::updateMeterValue(int bindingId, double value, std::optional<double> ananSupply)
{
    const bool supplyChanged = bindingId == MeterBinding::HwVolts && m_ananSupply != ananSupply;
    if (bindingId == MeterBinding::HwVolts) { m_ananSupply = ananSupply; }
    const auto old = m_lastBindingValue.constFind(bindingId);
    const bool inputChanged = supplyChanged || old == m_lastBindingValue.constEnd() || old.value() != value;
    m_lastBindingValue[bindingId] = value;
    // Delivery precedes repaint shortcuts: repeated primitive samples keep
    // smoothing, and composites retain input for the shared frame clock.
    std::optional<qint64> now;
    for (MeterItem* item : m_items) {
        if (item->property("containerUnsupportedSource").toBool() || !item->readingBindings().contains(bindingId)) { continue; }
        // Variable 1 on a data source replaces the main reading only: a
        // reading the item takes beside it still arrives (each Thetis
        // HISTORY axis reads on its own, MeterManager.cs:18101-18165 [v2.10.3.15]).
        if (item->hasMmioBinding() && !item->readingBindingsBesideMmio().contains(bindingId)) { continue; }
        // Per-item update interval. Bar presets, composites and waveform
        // faces keep their own configured cadence.
        const bool ownCadence = qobject_cast<BarPresetItem*>(item) || qobject_cast<CompositePresetItem*>(item)
            || qobject_cast<WaveformMeterItem*>(item);
        if (!ownCadence && item->updateIntervalMs() > 0) {
            if (!now) { now = monotonicNowMs(); }
            if (!item->acceptsUpdate(*now)) { continue; }
        }
        const BarItem* bar = qobject_cast<BarItem*>(item);
        const NeedleItem* needle = qobject_cast<NeedleItem*>(item);
        const double before = bar ? bar->smoothedValue() : (needle ? needle->smoothedValue() : item->value());
        const double peakBefore = bar ? bar->peakValue() : 0.0;
        deliverReading(item, bindingId, value);
        const double after = bar ? bar->smoothedValue() : (needle ? needle->smoothedValue() : item->value());
        // Legacy history polylines shift as samples arrive even after the
        // live marker settles; composite history reports changes on advance.
        const bool changed = inputChanged || before != after || (bar && peakBefore != bar->peakValue())
            || (bar && bar->showHistory()) || (needle && needle->historyEnabled());
        if (changed) { invalidateItemLayers(item); }
    }
}

qint64 MeterWidget::monotonicNowMs() const
{
    if (m_monotonicClock) { return m_monotonicClock(); }
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

void MeterWidget::updateMmioValue(MeterItem* item, double value, const QString& unavailableReason,
                                  MeterItem::BindingSupport support)
{
    if (!item || !m_items.contains(item)) { return; }
    // Hold: while off-air the power/reflected/SWR faces keep the last reading
    // received (the peak of the last transmission). New values are not stored
    // then; the item stays available (no veil) and keeps painting.
    QString reason = unavailableReason;
    const QString key = item->mmioSourceKey();
    const bool holdOffAir = m_readingHold && !m_itemTxState
        && qobject_cast<CompositePresetItem*>(item) != nullptr;
    if (holdOffAir) {
        const auto held = m_lastMmioReading.constFind(key);
        if (held != m_lastMmioReading.constEnd()) { value = held->value; }
        reason.clear();
    } else {
        m_lastMmioReading[key] = {value, reason, support};
    }
    const BarItem* bar = qobject_cast<BarItem*>(item);
    const NeedleItem* needle = qobject_cast<NeedleItem*>(item);
    const double before = bar ? bar->smoothedValue() : (needle ? needle->smoothedValue() : item->value());
    const double oldPeak = bar ? bar->peakValue() : 0.0;
    const bool availabilityChanged = item->bindingUnavailableReason(item->bindingId()) != reason;
    const bool supportChanged = item->bindingSupport(item->bindingId()) != support;
    QSet<int> bindings = item->readingBindings(); bindings.subtract(item->readingBindingsBesideMmio()); bindings.insert(item->bindingId());
    for (int binding : bindings) { item->setBindingSupport(binding, support); item->setBindingUnavailable(binding, reason); }
    const bool inputChanged = item->value() != value;
    item->setValue(value);
    if (supportChanged) { invalidateReadingLayers(true); }
    const double after = bar ? bar->smoothedValue() : (needle ? needle->smoothedValue() : item->value());
    if (availabilityChanged || inputChanged || before != after || (bar && oldPeak != bar->peakValue())
        || (bar && bar->showHistory()) || (needle && needle->historyEnabled())) {
        invalidateItemLayers(item);
    }
}

void MeterWidget::updateMmioValue(MeterItem* item, int index, double value, const QString& unavailableReason,
                                  MeterItem::BindingSupport support)
{
    if (index == 0) { updateMmioValue(item, value, unavailableReason, support); return; }
    if (!item || !m_items.contains(item) || !item->hasMmioBinding(index)) { return; }
    // Hold: the secondary readings are SWR and reflected power. Same rule as
    // the main reading — off-air the last received value is shown, not stored.
    QString reason = unavailableReason;
    const QString key = item->mmioSourceKey(index);
    const bool holdOffAir = m_readingHold && !m_itemTxState
        && qobject_cast<CompositePresetItem*>(item) != nullptr;
    if (holdOffAir) {
        const auto held = m_lastMmioReading.constFind(key);
        if (held != m_lastMmioReading.constEnd()) { value = held->value; }
        reason.clear();
    } else {
        m_lastMmioReading[key] = {value, reason, support};
    }
    // A reading the source does not have hides the variable's marker.
    item->setSecondaryValue(index, reason.isEmpty() ? value : std::numeric_limits<double>::quiet_NaN());
    invalidateItemLayers(item);
}

void MeterWidget::invalidatePresentation(const MeterItem* item)
{
    if (!item || !m_items.contains(const_cast<MeterItem*>(item))) { return; }
    invalidateItemLayers(item);
    update();
}

void MeterWidget::invalidateItemLayers(const MeterItem* item)
{
    ++m_readingInvalidations;
#ifdef NEREUS_GPU_SPECTRUM
    // Legacy Background-only dynamic items need their cached texture rebuilt.
    // A complete face keeps its backdrop static and paints moving parts in
    // OverlayDynamic/Geometry, so normal readings preserve its static caches.
    const bool hasDynamicLayer = item->participatesIn(MeterItem::Layer::OverlayDynamic)
        || item->participatesIn(MeterItem::Layer::Geometry);
    if (!hasDynamicLayer && item->participatesIn(MeterItem::Layer::Background)) { m_bgDirty = true; }
    if (!hasDynamicLayer && item->participatesIn(MeterItem::Layer::OverlayStatic)) { m_overlayStaticDirty = true; }
    markDynamicDirty();
#else
    Q_UNUSED(item);
    update();
#endif
}

void MeterWidget::invalidateReadingLayers(bool staticLayers)
{
#ifdef NEREUS_GPU_SPECTRUM
    if (staticLayers) { m_bgDirty = true; markOverlayDirty(); }
    else { markDynamicDirty(); }
#else
    Q_UNUSED(staticLayers);
    update();
#endif
}

void MeterWidget::invalidateGeometry()
{
    invalidateReadingLayers(true);
}

void MeterWidget::advanceMeters(qint64 monotonicMs)
{
    for (MeterItem* item : m_items) {
        if (item->advanceMeter(monotonicMs)) { invalidateItemLayers(item); }
        if (item->takeStaticPresentationChange()) { invalidateReadingLayers(true); }
        // Fade on RX / TX: repaint while the item's fade moves (its veil, or
        // a fade cover, is drawn on the dynamic layer).
        if (item->advanceFade(monotonicMs)) { invalidateReadingLayers(false); }
    }
}

void MeterWidget::setReadingHold(bool on)
{
    if (on == m_readingHold) { return; }
    m_readingHold = on;
    // Text overlays freeze their resolved tokens with the readings.
    for (MeterItem* item : m_items) {
        if (item) { item->setReadingHold(on && !m_itemTxState); }
    }
    invalidateReadingLayers(true);
    update();
}

void MeterWidget::resetForTxTransition(bool inTx)
{
    setMox(inTx);
    for (auto it = m_lastBindingValue.begin(); it != m_lastBindingValue.end();) {
        if (it.key() >= MeterBinding::TxPower && it.key() < MeterBinding::HwVolts) { it = m_lastBindingValue.erase(it); }
        else { ++it; }
    }
    for (MeterItem* item : m_items) { item->resetForTxTransition(inTx); }
    invalidateReadingLayers(true);
}

void MeterWidget::clearReadingCache()
{
    m_lastBindingValue.clear();
    m_ananSupply.reset();
}

void MeterWidget::resetRxSource()
{
    for (int binding = MeterBinding::SignalPeak; binding <= MeterBinding::PbSnr; ++binding) {
        m_lastBindingValue.remove(binding);
    }
    for (MeterItem* item : m_items) {
        if (!item->hasMmioBinding()) { item->resetRxSource(); }
    }
    invalidateReadingLayers(true);
}

void MeterWidget::setUnitMode(MeterItem::MeterUnit unit)
{
    m_unitMode = unit;
    for (MeterItem* item : m_items) { item->setUnitMode(unit); }
    invalidateReadingLayers(true);
}

MeterItem::MeterUnit MeterWidget::unitMode() const
{
    // Legacy MultimeterPage still applies units directly to items.
    if (!m_items.isEmpty()) { return m_items.first()->unitMode(); }
    return m_unitMode.value_or(MeterItem::MeterUnit::dBm);
}

void MeterWidget::rescalePowerMeters(int paMaxWatts)
{
    if (paMaxWatts <= 0) { return; }
    m_powerScale = paMaxWatts;
    m_powerScaleTop = paMaxWatts * ControlRanges::kRfPowerGaugeHeadroom;
    m_explicitPowerScale = false;
    for (MeterItem* item : m_items) { item->setPowerScale(paMaxWatts); }
    invalidateReadingLayers(true);
}

void MeterWidget::rescalePowerMeters(int visualLimitWatts, double topWatts)
{
    if (visualLimitWatts <= 0 || topWatts <= 0.0) { return; }
    m_powerScale = visualLimitWatts;
    m_powerScaleTop = topWatts;
    m_explicitPowerScale = true;
    for (MeterItem* item : m_items) { item->setPowerScale(visualLimitWatts, topWatts); }
    invalidateReadingLayers(true);
}

// ============================================================================
// Serialization
// ============================================================================

QString MeterWidget::serializeItems() const
{
    QStringList lines;
    QSet<const MeterItem*> emitted;
    for (const auto& record : m_legacyRecords) {
        if (!record.item) { lines.append(record.raw); continue; }
        if (!m_items.contains(record.item)) { continue; }
        QString current = record.item->serialize();
        const QStringList rawFields = record.raw.split(QLatin1Char('|'));
        const int knownCount = current.split(QLatin1Char('|')).size();
        if (!record.raw.trimmed().startsWith(QLatin1Char('{')) && rawFields.size() > knownCount) { current += QLatin1Char('|') + rawFields.mid(knownCount).join(QLatin1Char('|')); }
        lines.append(current); emitted.insert(record.item);
    }
    for (const MeterItem* item : m_items) { if (!emitted.contains(item)) { lines.append(item->serialize()); } }
    return lines.join(QLatin1Char('\n'));
}

bool MeterWidget::deserializeItems(const QString& data)
{
    if (data.isEmpty()) { return false; }
    const DocumentResult imported = LegacyContainerImporter::fromClipboard(data);
    if (!imported.ok || imported.document.containers.size() != 1) { return false; }
    const QVector<ContentEntry> entries = imported.document.containers.first().contents;
    ContainerContentRegistry registry;
    QVector<MeterItem*> decoded;
    for (const auto& entry : entries) {
        if (MeterItem* item = registry.createMeterItem(entry,nullptr,ContentRenderMode::Validation)) { decoded.append(item); }
    }
    // Validate the entire payload before touching live content or fetching URLs.
    if (entries.isEmpty()) { return false; }
    if (decoded.isEmpty() && !m_items.isEmpty()) {
        bool allMalformed = true;
        for (const auto& entry : entries) { allMalformed = allMalformed && entry.extensions.value(QStringLiteral("legacyMalformed")).toBool(); }
        if (allMalformed) { return false; }
    }
    qDeleteAll(decoded);
    clearItems();
    for (const auto& entry : entries) {
        MeterItem* item = registry.createMeterItem(entry,nullptr);
        if (item) { addItem(item); }
        m_legacyRecords.append({entry.config.value(QStringLiteral("legacyRecord")).toString(),item});
    }
    return true;
}

// ============================================================================
// Paint / Resize Events
// ============================================================================

void MeterWidget::paintEvent(QPaintEvent* event)
{
#ifdef NEREUS_GPU_SPECTRUM
    // GPU path: delegate to QRhiWidget base class
    MeterBaseClass::paintEvent(event);
#else
    Q_UNUSED(event);
    QPainter p(this);
    if (!m_backgroundTransparent) {
        p.fillRect(rect(), WorkspacePreview::dataBackground(QColor(0x0f, 0x0f, 0x1a), "panel", this));
    }
    drawItems(p);
#endif
}

void MeterWidget::resizeEvent(QResizeEvent* event)
{
    MeterBaseClass::resizeEvent(event);
    reflowStackedItems();
#ifdef NEREUS_GPU_SPECTRUM
    markOverlayDirty();
    m_bgDirty = true;
#endif
}

void MeterWidget::reflowStackedItems()
{
    const int h = height();
    if (h <= 0) { return; }

    // Stack rows share the vertical band (bandTop .. 1.0) equally,
    // so N stacked rows always fill the available space under the
    // composite band. Thetis uses a fixed 5% per row because its
    // meter containers are fixed-aspect (MeterManager.cs:21266) —
    // NereusSDR's containers are freely resizable, so a fixed 5%
    // would leave an empty gap below the stack whenever the user
    // sizes the container larger than N × 5%. A 24px pixel floor
    // keeps rows readable when the container is small enough that
    // the per-slot share would otherwise drop below that; in that
    // case the bottom rows overflow the widget (same as Thetis).
    constexpr int kMinRowHeightPx = 24;

    float bandTop = 0.0f;
    int maxSlot = -1;
    for (const MeterItem* item : m_items) {
        if (!item) { continue; }
        if (qobject_cast<const TextOverlayItem*>(item) != nullptr) { continue; }
        if (item->itemHeight() > 0.30f) {
            const float bottom = item->y() + item->itemHeight();
            if (bottom > bandTop) { bandTop = bottom; }
        }
        if (item->stackSlot() >= 0) {
            maxSlot = qMax(maxSlot, item->stackSlot());
        }
    }

    const int numSlots = maxSlot + 1;
    int slotHeightPx = kMinRowHeightPx;
    if (numSlots > 0) {
        const int availablePx = static_cast<int>((1.0f - bandTop)
                                                 * static_cast<float>(h));
        slotHeightPx = qMax(availablePx / numSlots, kMinRowHeightPx);
    }

    for (MeterItem* item : m_items) {
        if (!item) { continue; }
        // Free-positioned labels never ride a stack row.
        if (qobject_cast<TextOverlayItem*>(item) != nullptr) { continue; }
        item->layoutInStackSlot(h, slotHeightPx, bandTop);
    }
}

void MeterWidget::inferStackFromGeometry()
{
    // Walk deserialized items, cluster non-composite, non-background
    // items into rows by overlapping y-intervals, and assign stack
    // metadata so resize reflow works on loaded containers too. The
    // clustering is deliberately forgiving: any item with
    // itemHeight() < 0.15 counts as a stack candidate, and clusters
    // whose y-intervals touch get merged.
    //
    // "Composite" detection stays loose — we only care that big
    // needle panels (h > 0.3) are excluded from the stack tagging
    // so they don't get pulled into the reflow path.
    //
    // The stack band top is inferred from the topmost cluster's
    // y-min, rounded to the nearest standard band start (0.0 or
    // 0.70). This lets bar rows that were saved under a compressed
    // ANAN MM come back with the correct bandTop.
    if (m_items.isEmpty()) { return; }
    const int widgetH = height();
    if (widgetH <= 0) { return; }

    struct Cluster {
        float yMin;
        float yMax;
        QVector<MeterItem*> members;
    };
    // Cluster only when y-intervals genuinely OVERLAP by more than an
    // epsilon. Touching boundaries (yMax of row N == yMin of row N+1,
    // the normal stack-row layout) or sub-ULP floating-point drift from
    // repeated serialize/deserialize cycles must NOT merge: if adjacent
    // rows collapse into one cluster they all collapse onto stack slot
    // 0, cramming N rows into one row's height and visibly compressing
    // the meter a little more on every reparent trip.
    constexpr float kOverlapEps = 0.002f;
    QVector<Cluster> clusters;
    for (MeterItem* item : m_items) {
        if (!item) { continue; }
        // Text overlays are free-positioned labels, not bar rows. Clustering
        // them into a stack slot made a dragged label snap back on the next
        // resize/rebuild; leave them out of stack inference.
        if (qobject_cast<TextOverlayItem*>(item) != nullptr) { continue; }
        const float h = item->itemHeight();
        if (h <= 0.0f || h >= 0.30f) { continue; }  // skip composites + backgrounds
        const float yMin = item->y();
        const float yMax = item->y() + h;
        bool placed = false;
        for (Cluster& c : clusters) {
            if (yMin + kOverlapEps < c.yMax && yMax > c.yMin + kOverlapEps) {
                c.yMin = qMin(c.yMin, yMin);
                c.yMax = qMax(c.yMax, yMax);
                c.members.append(item);
                placed = true;
                break;
            }
        }
        if (!placed) {
            clusters.append({yMin, yMax, {item}});
        }
    }
    if (clusters.isEmpty()) { return; }

    std::sort(clusters.begin(), clusters.end(),
              [](const Cluster& a, const Cluster& b) { return a.yMin < b.yMin; });

    // No per-item bandTop to set — reflowStackedItems() detects
    // the composite band dynamically on every call.
    for (int i = 0; i < clusters.size(); ++i) {
        Cluster& c = clusters[i];
        const float oldYMin  = c.yMin;
        const float oldSlotH = c.yMax - c.yMin;
        if (oldSlotH <= 0.0f) { continue; }
        for (MeterItem* mi : c.members) {
            const float localY = (mi->y() - oldYMin) / oldSlotH;
            const float localH = mi->itemHeight() / oldSlotH;
            mi->setSlotLocalY(qBound(0.0f, localY, 1.0f));
            mi->setSlotLocalH(qBound(0.0f, localH, 1.0f));
            mi->setStackSlot(i);
        }
    }

    reflowStackedItems();
}

void MeterWidget::contextMenuEvent(QContextMenuEvent* event)
{
    if (m_legacyEdit) {
        const int w = width();
        const int h = height();
        MeterItem* best = nullptr;
        double bestArea = 0.0;
        for (MeterItem* item : m_items) {
            if (!item || !item->hitTest(event->pos(), w, h)) { continue; }
            if (item->property("containerEntryId").toString().isEmpty()) { continue; }
            const double area = double(item->itemWidth()) * double(item->itemHeight());
            if (area >= bestArea) { bestArea = area; best = item; }
        }
        if (best) {
            emit legacyContextMenuRequested(best->property("containerEntryId").toString(),
                                            event->globalPos());
            event->accept();
            return;
        }
    }
    MeterWidget::contextMenuEvent(event);
}

void MeterWidget::setSelectedEntry(const QString& id)
{
    if (m_selectedEntry == id) { return; }
    m_selectedEntry = id;
    markOverlayDirty();
    update();
}

void MeterWidget::setBackgroundTransparent(bool on)
{
    if (m_backgroundTransparent == on) { return; }
    m_backgroundTransparent = on;
    update();
}

void MeterWidget::setLegacyEditEnabled(bool on)
{
    if (on == m_legacyEdit) {
        // Keep the cursor truthful even when the state did not change (a
        // stale hand from an earlier unlock must not survive a lock).
        setCursor(on ? Qt::OpenHandCursor : Qt::ArrowCursor);
        markOverlayDirty();
        update();
        return;
    }
    m_legacyEdit = on;
    if (!on) {
        m_legacyDragging = false;
        m_legacyDragItem = nullptr;
        m_legacyDragGroup.clear();
        m_legacyResizing = false;
        m_legacyResizeItem = nullptr;
        m_selectedEntry.clear();
    }
    setCursor(on ? Qt::OpenHandCursor : Qt::ArrowCursor);
    markOverlayDirty();
    update();
}

void MeterWidget::mousePressEvent(QMouseEvent* event){
    const int w = width();
    const int h = height();
    const QPointF pos = event->position();

    if (m_legacyEdit && event->button() == Qt::LeftButton) {
        // Every block under the pointer, largest first: a composite block
        // contains needle/scale items that hit-test too, and grabbing a needle
        // must move the block. Ctrl+click steps to the next block in that
        // order, so a small overlay lying on a larger block is still reachable
        // on the face.
        QVector<MeterItem*> hits;
        for (MeterItem* item : m_items) {
            if (!item || !item->hitTest(pos, w, h)) { continue; }
            if (item->property("containerEntryId").toString().isEmpty()) { continue; }
            hits.append(item);
        }
        std::sort(hits.begin(), hits.end(), [](MeterItem* a, MeterItem* b) {
            // The topmost item wins: a movable numeric block or caption sits
            // over the meter, so clicking it must not grab the larger dial.
            if (a->zOrder() != b->zOrder()) { return a->zOrder() > b->zOrder(); }
            const double areaA = double(a->itemWidth()) * double(a->itemHeight());
            const double areaB = double(b->itemWidth()) * double(b->itemHeight());
            return areaA > areaB;
        });
        MeterItem* overlay = nullptr;
        for (MeterItem* item : hits) {
            if (qobject_cast<TextOverlayItem*>(item) == nullptr) { continue; }
            if (overlay == nullptr || item->zOrder() >= overlay->zOrder()) {
                overlay = item;
            }
        }
        MeterItem* best = hits.isEmpty() ? nullptr : hits.first();
        if (overlay != nullptr && !(event->modifiers() & Qt::ControlModifier)) {
            // A text overlay is a free label on top of the face: a plain click
            // must grab the label, not the larger meter block underneath it.
            best = overlay;
            m_legacyCycleLast = nullptr;
            m_legacyCyclePos = pos;
        } else if (best && hits.size() > 1 && (event->modifiers() & Qt::ControlModifier)) {
            // Same spot: step through the stack; a fresh spot: start largest.
            const bool sameSpot = !m_legacyCyclePos.isNull()
                && (pos - m_legacyCyclePos).manhattanLength() < 6.0;
            int index = 0;
            if (sameSpot) {
                index = hits.indexOf(m_legacyCycleLast.data());
                index = index < 0 ? 0 : (index + 1) % hits.size();
            }
            best = hits.at(index);
            m_legacyCycleLast = best;
            m_legacyCyclePos = pos;
        } else {
            m_legacyCycleLast = nullptr;
            m_legacyCyclePos = pos;
        }
        // A menu-selected item wins over the overlapping dial/caption.
        if (!m_selectedEntry.isEmpty()) {
            for (MeterItem* item : hits) {
                if (item->property("containerEntryId").toString() == m_selectedEntry) {
                    best = item;
                    break;
                }
            }
        }
        // Lower-right corner: resize this block instead of moving it. The
        // grip is inset so a block sitting on the canvas edge (the bottom
        // button set) can still be grabbed, and the scan uses every movable
        // item so a button box's own hit test cannot swallow the grip.
        constexpr double kCornerInset = 12.0;
        MeterItem* cornerItem = nullptr;
        double cornerDistance = 16.0;
        for (MeterItem* item : m_items) {
            if (!item || item->property("containerEntryId").toString().isEmpty()) { continue; }
            const QRectF r(item->x() * w, item->y() * h,
                           item->itemWidth() * w, item->itemHeight() * h);
            const double dx = std::abs(pos.x() - (r.right() - kCornerInset));
            const double dy = std::abs(pos.y() - (r.bottom() - kCornerInset));
            if (dx <= 12.0 && dy <= 12.0 && dx + dy < cornerDistance) {
                cornerItem = item;
                cornerDistance = dx + dy;
            }
        }
        if (cornerItem) {
            cornerItem->clearStackMetadata();
            m_legacyResizing = true;
            m_legacyResizeItem = cornerItem;
            m_legacyResizeStart = QRectF(cornerItem->x(), cornerItem->y(),
                                         cornerItem->itemWidth(), cornerItem->itemHeight());
            m_legacyResizeStartPos = pos;
            setCursor(Qt::SizeFDiagCursor);
            return;
        }
        if (best) {
            MeterItem* item = best;
            // A manual move takes the block out of any stack row; otherwise a
            // resize after the commit re-lays it to its old slot.
            item->clearStackMetadata();
            m_legacyDragItem = item;
            m_legacyDragStart = pos;
            m_legacyDragging = true;
            m_legacyStartRect = QRectF(item->x(), item->y(),
                                       item->itemWidth(), item->itemHeight());
            // Everything that moves with this block: a move group (several
            // blocks moved as one, e.g. a cross meter and its readouts) or the
            // single linked partner older workspaces stored.
            m_legacyDragGroup.clear();
            const QString group = item->property("legacyMoveGroup").toString();
            const QString partnerId = item->property("legacyMovePartner").toString();
            for (MeterItem* other : m_items) {
                if (!other || other == item) { continue; }
                const QString otherId = other->property("containerEntryId").toString();
                if (otherId.isEmpty()) { continue; }
                const bool member = (!group.isEmpty()
                                     && other->property("legacyMoveGroup").toString() == group)
                    || (!partnerId.isEmpty() && otherId == partnerId);
                if (member) {
                    other->clearStackMetadata();
                    m_legacyDragGroup.append({other, QRectF(other->x(), other->y(),
                                                            other->itemWidth(), other->itemHeight())});
                }
            }
            setCursor(Qt::ClosedHandCursor);
            m_legacyPaintClock.restart();
            return;
        }
    }

    for (int i = m_items.size() - 1; i >= 0; --i) {
        MeterItem* item = m_items[i];
        if (itemFeatureBuilt(item) && item->hitTest(pos, w, h)) {
            if (item->handleMousePress(event, w, h)) {
                invalidatePresentation(item);
                return;
            }
        }
    }
    MeterBaseClass::mousePressEvent(event);
}

void MeterWidget::mouseReleaseEvent(QMouseEvent* event)
{
    const int w = width();
    const int h = height();
    const QPointF pos = event->position();

    if (m_legacyResizing && event->button() == Qt::LeftButton) {
        m_legacyResizing = false;
        if (m_legacyResizeItem) {
            const QString id = m_legacyResizeItem->property("containerEntryId").toString();
            if (!id.isEmpty()) {
                emit legacyGeometryEdited(id,
                    QRectF(m_legacyResizeItem->x(), m_legacyResizeItem->y(),
                           m_legacyResizeItem->itemWidth(), m_legacyResizeItem->itemHeight()),
                    m_legacyResizeItem->serialize());
            }
        }
        m_legacyResizeItem = nullptr;
        setCursor(Qt::OpenHandCursor);
        invalidateGeometry();
        return;
    }

    if (m_legacyDragging && event->button() == Qt::LeftButton) {
        m_legacyDragging = false;
        const auto report = [this](MeterItem* item) {
            if (!item) { return; }
            const QString id = item->property("containerEntryId").toString();
            if (id.isEmpty()) { return; }
            emit legacyGeometryEdited(id,
                QRectF(item->x(), item->y(), item->itemWidth(), item->itemHeight()),
                item->serialize());
        };
        report(m_legacyDragItem);
        for (const auto& member : m_legacyDragGroup) { report(member.first.data()); }
        m_legacyDragItem = nullptr;
        m_legacyDragGroup.clear();
        setCursor(Qt::OpenHandCursor);
        // The drop's final position must dirty every cached layer even when
        // the commit takes the geometry-only path (no rebuild).
        invalidateGeometry();
        return;
    }

    for (int i = m_items.size() - 1; i >= 0; --i) {
        MeterItem* item = m_items[i];
        if (itemFeatureBuilt(item) && item->hitTest(pos, w, h)) {
            if (item->handleMouseRelease(event, w, h)) {
                invalidatePresentation(item);
                return;
            }
        }
    }
    MeterBaseClass::mouseReleaseEvent(event);
}

void MeterWidget::mouseMoveEvent(QMouseEvent* event)
{
    const int w = width();
    const int h = height();
    const QPointF pos = event->position();

    if (m_legacyResizing && m_legacyResizeItem && (event->buttons() & Qt::LeftButton)) {
        const double dx = (pos.x() - m_legacyResizeStartPos.x()) / std::max(1, w);
        const double dy = (pos.y() - m_legacyResizeStartPos.y()) / std::max(1, h);
        const double x = m_legacyResizeStart.x();
        const double y = m_legacyResizeStart.y();
        const double minW = 24.0 / std::max(1, w);
        const double minH = 24.0 / std::max(1, h);
        const double width = std::clamp(m_legacyResizeStart.width() + dx, minW,
                                        std::max(minW, 1.0 - x));
        const double height = std::clamp(m_legacyResizeStart.height() + dy, minH,
                                         std::max(minH, 1.0 - y));
        m_legacyResizeItem->setRect(static_cast<float>(x), static_cast<float>(y),
                                    static_cast<float>(width), static_cast<float>(height));
        if (!m_legacyPaintClock.isValid() || m_legacyPaintClock.elapsed() >= 40) {
            invalidateGeometry();
            m_legacyPaintClock.restart();
        }
        return;
    }

    if (m_legacyDragging && m_legacyDragItem && (event->buttons() & Qt::LeftButton)) {
        const QPointF delta = pos - m_legacyDragStart;
        const double dx = delta.x() / std::max(1, w);
        const double dy = delta.y() / std::max(1, h);
        const auto moveTo = [](MeterItem* item, const QRectF& start, double ddx, double ddy) {
            if (!item) { return; }
            // Imported layouts can be wider than the canvas (a Thetis overlay
            // stored 1.0 wide at an offset). Clamping such a block to
            // 1 - width pinned it to x = 0, so it could only move vertically.
            const double width = std::max(0.01, static_cast<double>(start.width()));
            const double height = std::max(0.01, static_cast<double>(start.height()));
            const double maxX = width < 1.0 ? 1.0 - width : 1.0;
            const double maxY = height < 1.0 ? 1.0 - height : 1.0;
            const double x = std::clamp(static_cast<double>(start.x()) + ddx, 0.0, maxX);
            const double y = std::clamp(static_cast<double>(start.y()) + ddy, 0.0, maxY);
            item->setRect(static_cast<float>(x), static_cast<float>(y),
                          static_cast<float>(width), static_cast<float>(height));
        };
        moveTo(m_legacyDragItem, m_legacyStartRect, dx, dy);
        for (const auto& member : m_legacyDragGroup) {
            moveTo(member.first.data(), member.second, dx, dy);
        }
        // The GPU path (NEREUS_GPU_SPECTRUM) caches each face's background and
        // static overlay. A move changes where they are drawn, so all layers
        // are invalidated; invalidatePresentation keeps a face's static cache
        // for a reading change, which is why only the needles followed the
        // pointer before. At most ~25 fps.
        if (!m_legacyPaintClock.isValid() || m_legacyPaintClock.elapsed() >= 40) {
            invalidateGeometry();
            m_legacyPaintClock.restart();
        }
        return;
    }

    // The item now under the pointer; the one it left hears so.
    MeterItem* hovered = nullptr;
    for (int i = m_items.size() - 1; i >= 0; --i) {
        if (itemFeatureBuilt(m_items[i]) && m_items[i]->hitTest(pos, w, h)) {
            hovered = m_items[i];
            break;
        }
    }
    if (m_hoverItem && m_hoverItem != hovered && m_items.contains(m_hoverItem.data())) {
        if (m_hoverItem->handleMouseLeave()) {
            invalidatePresentation(m_hoverItem);
        }
    }
    const bool hoverChanged = (m_hoverItem.data() != hovered);
    m_hoverItem = hovered;
    if (m_legacyEdit && hoverChanged) {
        markOverlayDirty();
        update();
    }
    if (m_legacyEdit && !m_legacyDragging && !m_legacyResizing) {
        constexpr double kCornerInset = 12.0;
        bool corner = false;
        for (MeterItem* item : m_items) {
            if (!item || item->property("containerEntryId").toString().isEmpty()) { continue; }
            const QRectF rect(item->x() * w, item->y() * h,
                              item->itemWidth() * w, item->itemHeight() * h);
            if (std::abs(pos.x() - (rect.right() - kCornerInset)) <= 12.0
                && std::abs(pos.y() - (rect.bottom() - kCornerInset)) <= 12.0) {
                corner = true;
                break;
            }
        }
        setCursor(corner ? Qt::SizeFDiagCursor : Qt::OpenHandCursor);
    }

    for (int i = m_items.size() - 1; i >= 0; --i) {
        MeterItem* item = m_items[i];
        if (itemFeatureBuilt(item) && item->hitTest(pos, w, h)) {
            if (item->handleMouseMove(event, w, h)) {
                invalidatePresentation(item);
                return;
            }
        }
    }
    MeterBaseClass::mouseMoveEvent(event);
}

void MeterWidget::leaveEvent(QEvent* event)
{
    // Items that draw a hover box drop it when the pointer leaves.
    for (MeterItem* item : std::as_const(m_items)) {
        if (item->handleMouseLeave()) {
            invalidatePresentation(item);
        }
    }
    m_hoverItem.clear();
    MeterBaseClass::leaveEvent(event);
}

void MeterWidget::keyPressEvent(QKeyEvent* event)
{
    // The key goes to the item last under the pointer.
    MeterItem* item = m_hoverItem.data();
    if (item && m_items.contains(item) && itemFeatureBuilt(item) && item->handleKeyPress(event)) {
        event->accept();
        invalidatePresentation(item);
        return;
    }
    MeterBaseClass::keyPressEvent(event);
}

void MeterWidget::wheelEvent(QWheelEvent* event)
{
    const int w = width();
    const int h = height();
    const QPointF pos = event->position();

    for (int i = m_items.size() - 1; i >= 0; --i) {
        MeterItem* item = m_items[i];
        if (itemFeatureBuilt(item) && item->hitTest(pos, w, h)) {
            if (item->handleWheel(event, w, h)) {
                update();
                return;
            }
        }
    }
    MeterBaseClass::wheelEvent(event);
}

void MeterWidget::drawArrangeChrome(QPainter& p, int w, int h)
{
    // Arrange mode: outline every movable item and show its lower-right grip,
    // then clear all of it when Arrange is turned off. Shared by the CPU and
    // GPU paths so the grips are visible in both.
    if (!m_legacyEdit) { return; }
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    for (MeterItem* item : m_items) {
        if (!item || !shouldRender(item)) { continue; }
        if (item->property("containerEntryId").toString().isEmpty()) { continue; }
        const QRect rect(static_cast<int>(item->x() * w),
                         static_cast<int>(item->y() * h),
                         static_cast<int>(item->itemWidth() * w),
                         static_cast<int>(item->itemHeight() * h));
        if (rect.width() < 4 || rect.height() < 4) { continue; }
        const bool selected =
            (item->property("containerEntryId").toString() == m_selectedEntry);
        const bool hot = selected || (item == m_hoverItem.data());
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(selected ? QColor(0x4f, 0xd0, 0xff)
                               : hot ? QColor(0x4f, 0xd0, 0xff)
                                     : QColor(0x9a, 0x9a, 0x9a, 190),
                      hot ? 1.8 : 1.0, Qt::DashLine));
        p.drawRect(rect.adjusted(0, 0, -1, -1));

        // Grip inset 12 px so an item on the canvas edge is still grabbable.
        const QRect handle(rect.right() - 17, rect.bottom() - 17, 10, 10);
        p.fillRect(handle, QColor(0xF2, 0xF2, 0xF2, 235));
        p.setPen(QPen(QColor(0x20, 0x20, 0x20, 235), 1));
        p.drawRect(handle.adjusted(0, 0, -1, -1));
    }
    p.restore();
}

void MeterWidget::drawItems(QPainter& p)
{
    const int w = width();
    const int h = height();
    for (MeterItem* item : m_items) {
        if (!shouldRender(item)) { continue; }
        item->paint(p, w, h);
    }
    drawArrangeChrome(p, w, h);
    drawUnavailableVeils(p);
    drawFadeVeils(p);
}

// Fade on RX / TX: each item's veil, the container background at alpha
// 255 - fadeValue() over the item's cover rect (Thetis renderFadeCover,
// MeterManager.cs:37826-37845 [v2.10.3.15]). A fade cover draws its own
// fade and gets no veil.
void MeterWidget::drawFadeVeils(QPainter& p) const
{
    const int w = width();
    const int h = height();
    QColor colour;
    for (const MeterItem* item : m_items) {
        if (!shouldRender(item) || qobject_cast<const FadeCoverItem*>(item) != nullptr) { continue; }
        const int alpha = ContentFade::kUndimmedLevel - item->fadeValue();
        if (alpha <= 0) { continue; }
        if (!colour.isValid()) { colour = ContentFade::coverColour(this); }
        QColor fill = colour;
        fill.setAlpha(alpha);
        // The item's own rectangle (MeterItem::pixelRect's arithmetic).
        const QRectF rect(static_cast<int>(item->x() * w), static_cast<int>(item->y() * h),
                          static_cast<int>(item->itemWidth() * w),
                          static_cast<int>(item->itemHeight() * h));
        p.fillRect(ContentFade::coverRect(rect), fill);
    }
}

// iPhone app plan Task 39: an unavailable binding's items, dimmed by the
// widget's own background colour over them.
void MeterWidget::drawUnavailableVeils(QPainter& p) const
{
    const int w = width();
    const int h = height();
    for (const MeterItem* item : m_items) {
        if (!shouldRender(item)) { continue; }
        QSet<int> bindings = item->readingBindings();
        if (item->hasMmioBinding()) { bindings.insert(item->bindingId()); }
        bool allUnavailable = !bindings.isEmpty();
        for (int binding : bindings) { allUnavailable = allUnavailable && !item->bindingUnavailableReason(binding).isEmpty(); }
        if (!allUnavailable) { continue; }
        // The item's own rectangle (MeterItem::pixelRect's arithmetic).
        const QRect rect(static_cast<int>(item->x() * w), static_cast<int>(item->y() * h),
                         static_cast<int>(item->itemWidth() * w),
                         static_cast<int>(item->itemHeight() * h));
        p.fillRect(rect, WorkspacePreview::dataBackground(QColor(0x0f, 0x0f, 0x1a, 170), "panel", this));
    }
}

void MeterWidget::setBindingUnavailable(int bindingId, const QString& reason)
{
    for (MeterItem* item : m_items) {
        const bool radio = !item->hasMmioBinding() || item->readingBindingsBesideMmio().contains(bindingId);
        if (radio && item->readingBindings().contains(bindingId)) { item->setBindingUnavailable(bindingId, item->property("unsupportedSourceReason").toString().isEmpty()?reason:item->property("unsupportedSourceReason").toString()); }
    }
    const auto it = m_unavailableBindings.constFind(bindingId);
    const bool unavailable = it != m_unavailableBindings.constEnd();
    if ((!unavailable && reason.isEmpty()) || (unavailable && it.value() == reason)) {
        return;
    }
    if (reason.isEmpty()) {
        m_unavailableBindings.remove(bindingId);
    } else {
        m_unavailableBindings.insert(bindingId, reason);
    }
#ifdef NEREUS_GPU_SPECTRUM
    markOverlayDirty();
#else
    update();
#endif
}

void MeterWidget::setBindingSupport(int bindingId, MeterItem::BindingSupport support)
{
    const bool changed = bindingSupport(bindingId) != support;
    m_bindingSupport[bindingId] = support;
    if (changed) { m_lastBindingValue.remove(bindingId); }
    for (MeterItem* item : m_items) {
        const bool radio = !item->hasMmioBinding() || item->readingBindingsBesideMmio().contains(bindingId);
        if (radio && item->readingBindings().contains(bindingId)) { item->setBindingSupport(bindingId, support); }
    }
    if (changed) { invalidateReadingLayers(true); }
}

QString MeterWidget::unavailableReasonAt(const QPointF& pos) const
{
    const int w = width();
    const int h = height();
    for (int i = m_items.size() - 1; i >= 0; --i) {
        const MeterItem* item = m_items.at(i);
        if (!shouldRender(item) || !item->hitTest(pos, w, h)) {
            continue;
        }
        const QString partReason = item->reasonAt(pos, w, h);
        if (!partReason.isEmpty()) { return partReason; }
        QStringList reasons;
        QSet<int> bindings = item->readingBindings();
        if (item->hasMmioBinding()) { bindings.insert(item->bindingId()); }
        for (int binding : bindings) {
            const QString reason = item->bindingUnavailableReason(binding);
            if (!reason.isEmpty() && !reasons.contains(reason)) { reasons.append(reason); }
        }
        if (!reasons.isEmpty()) { return reasons.join(QLatin1Char('\n')); }
    }
    return {};
}

bool MeterWidget::event(QEvent* event)
{
    // Workspace preview: the default background follows the container
    // around the meter (dataBackground()); a container that changes its
    // background re-polishes its children, and a meter can move into
    // another container.
    if ((event->type() == QEvent::StyleChange || event->type() == QEvent::ParentChange)
        && WorkspacePreview::enabled()) {
#ifdef NEREUS_GPU_SPECTRUM
        m_bgDirty = true;
#endif
        update();
    }
    if (event->type() == QEvent::ToolTip) {
        auto* help = static_cast<QHelpEvent*>(event);
        const QString reason = unavailableReasonAt(help->pos());
        if (!reason.isEmpty()) {
            QToolTip::showText(help->globalPos(), reason, this);
            return true;
        }
    }
    return MeterBaseClass::event(event);
}

// R-R3-49: false for an item that fronts a feature not built yet (the
// Voice Rec/Play control while the voice recorder is not built).
bool MeterWidget::itemFeatureBuilt(const MeterItem* item)
{
    if (qobject_cast<const VoiceRecordPlayItem*>(item) != nullptr) {
        return UnbuiltFeatures::isBuilt(UnbuiltFeature::Voice);
    }
    if (qobject_cast<const FilterDisplayItem*>(item) != nullptr) {
        return UnbuiltFeatures::isBuilt(UnbuiltFeature::ContainerFilterDisplay);
    }
    if (qobject_cast<const ClickBoxItem*>(item) != nullptr) {
        return UnbuiltFeatures::isBuilt(UnbuiltFeature::ContainerClickBox);
    }
    if (item->bindingId() == MeterBinding::PbSnr) {
        return UnbuiltFeatures::isBuilt(UnbuiltFeature::PbSnr);
    }
    return true;
}

// From Thetis MeterManager.cs:31366-31368 — the per-item render gate
// evaluated by the container's paint loop for every meter item.
bool MeterWidget::shouldRender(const MeterItem* item) const
{
    if (!item) { return false; }
    // NereusSDR R-R3-49 (not in Thetis): an item whose feature is not built
    // yet stays in the container, and is saved with it, but is not drawn.
    if (!itemFeatureBuilt(item)) { return false; }
    const bool baseOk =
        ((m_mox && item->onlyWhenTx()) || (!m_mox && item->onlyWhenRx()))
        || (!item->onlyWhenTx() && !item->onlyWhenRx());
    if (!baseOk) { return false; }
    const int ig = item->displayGroup();
    return (m_displayGroup == 0 || ig == 0 || ig == m_displayGroup);
}

void MeterWidget::setMox(bool mox)
{
    if (m_mox == mox) { return; }
    m_mox = mox;
#ifdef NEREUS_GPU_SPECTRUM
    markOverlayDirty();
    m_bgDirty = true;
#endif
    update();
    emit displayVisibilityChanged();
}

// NereusSDR: hands the transmit state to an item (MeterItem::setTransmitting:
// the fade on every item; fade covers, VFO displays and button grids also
// change their look or clicks). Returns true when there was an item.
bool MeterWidget::applyItemTxState(MeterItem* item, bool tx)
{
    if (!item) { return false; }
    item->setTransmitting(tx);
    return true;
}

void MeterWidget::setItemTxState(bool tx)
{
    const bool transition = tx != m_itemTxState;
    m_itemTxState = tx;
    // Thetis zeroes every meter, history included, on each MOX change
    // (OnMox, MeterManager.cs:5252-5275 [v2.10.3.15], calling ZeroOut,
    // MeterManager.cs:26398-26406, which calls mi.ClearHistory()).
    if (transition) { clearItemHistory(); }
    bool any = false;
    for (MeterItem* item : m_items) {
        if (item) { item->setReadingHold(m_readingHold && !tx); }
        any = applyItemTxState(item, tx) || any;
    }
    if (any) {
        invalidateReadingLayers(true);
        update();
    }
}

// From Thetis MeterManager.cs:26398-26406 [v2.10.3.15] (ZeroOut: every
// item's ClearHistory()).
void MeterWidget::clearItemHistory()
{
    for (MeterItem* item : m_items) {
        if (item) { item->clearHistory(); }
    }
    invalidateReadingLayers(false);
}

void MeterWidget::setDisplayGroup(int group)
{
    if (m_displayGroup == group) { return; }
    m_displayGroup = group;
    feedDisplayGroupText(m_items, m_displayGroup);
#ifdef NEREUS_GPU_SPECTRUM
    markOverlayDirty();
    m_bgDirty = true;
#endif
    update();
    emit displayVisibilityChanged();
}

// ============================================================================
// GPU Rendering Path (QRhiWidget)
// Mirrors SpectrumWidget.cpp:1257-1765 exactly.
// ============================================================================

#ifdef NEREUS_GPU_SPECTRUM

// Fullscreen quad: position (x,y) + texcoord (u,v)
// From AetherSDR SpectrumWidget.cpp:1779 / SpectrumWidget.cpp:1266
static const float kMeterQuadData[] = {
    -1, -1,  0, 1,   // bottom-left
     1, -1,  1, 1,   // bottom-right
    -1,  1,  0, 0,   // top-left
     1,  1,  1, 0,   // top-right
};

static QShader loadMeterShader(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        qCWarning(lcMeter) << "MeterWidget: failed to load shader" << path;
        return {};
    }
    QShader s = QShader::fromSerialized(f.readAll());
    if (!s.isValid()) {
        qCWarning(lcMeter) << "MeterWidget: invalid shader" << path;
    }
    return s;
}

void MeterWidget::initBackgroundPipeline()
{
    QRhi* r = rhi();

    m_bgVbo = r->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, sizeof(kMeterQuadData));
    m_bgVbo->create();

    const qreal dpr = devicePixelRatioF();
    const int w = qMax(qRound(width() * dpr), 64);
    const int h = qMax(qRound(height() * dpr), 64);
    m_bgGpuTex = r->newTexture(QRhiTexture::RGBA8, QSize(w, h));
    m_bgGpuTex->create();

    m_bgSampler = r->newSampler(QRhiSampler::Linear, QRhiSampler::Linear,
                                 QRhiSampler::None,
                                 QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge);
    m_bgSampler->create();

    m_bgSrb = r->newShaderResourceBindings();
    m_bgSrb->setBindings({
        QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, m_bgGpuTex, m_bgSampler),
    });
    m_bgSrb->create();

    QShader vs = loadMeterShader(QStringLiteral(":/shaders/resources/shaders/meter_textured.vert.qsb"));
    QShader fs = loadMeterShader(QStringLiteral(":/shaders/resources/shaders/meter_textured.frag.qsb"));
    if (!vs.isValid() || !fs.isValid()) { return; }

    m_bgPipeline = r->newGraphicsPipeline();
    m_bgPipeline->setShaderStages({
        {QRhiShaderStage::Vertex, vs},
        {QRhiShaderStage::Fragment, fs},
    });

    QRhiVertexInputLayout layout;
    layout.setBindings({{4 * sizeof(float)}});
    layout.setAttributes({
        {0, 0, QRhiVertexInputAttribute::Float2, 0},
        {0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float)},
    });
    m_bgPipeline->setVertexInputLayout(layout);
    m_bgPipeline->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    m_bgPipeline->setShaderResourceBindings(m_bgSrb);
    m_bgPipeline->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
    m_bgPipeline->create();

    // Initialize backing QImage
    m_bgImage = QImage(w, h, QImage::Format_RGBA8888);
    m_bgImage.setDevicePixelRatio(dpr);
    m_bgDirty = true;
}

void MeterWidget::initGeometryPipeline()
{
    QRhi* r = rhi();

    m_geomVbo = r->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::VertexBuffer,
                              kMaxGeomVerts * kGeomVertStride * sizeof(float));
    m_geomVbo->create();

    m_geomSrb = r->newShaderResourceBindings();
    m_geomSrb->setBindings({});
    m_geomSrb->create();

    QShader vs = loadMeterShader(QStringLiteral(":/shaders/resources/shaders/meter_geometry.vert.qsb"));
    QShader fs = loadMeterShader(QStringLiteral(":/shaders/resources/shaders/meter_geometry.frag.qsb"));
    if (!vs.isValid() || !fs.isValid()) { return; }

    QRhiVertexInputLayout layout;
    layout.setBindings({{kGeomVertStride * sizeof(float)}});
    layout.setAttributes({
        {0, 0, QRhiVertexInputAttribute::Float2, 0},
        {0, 1, QRhiVertexInputAttribute::Float4, 2 * sizeof(float)},
    });

    QRhiGraphicsPipeline::TargetBlend blend;
    blend.enable = true;
    blend.srcColor = QRhiGraphicsPipeline::SrcAlpha;
    blend.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    blend.srcAlpha = QRhiGraphicsPipeline::One;
    blend.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;

    m_geomPipeline = r->newGraphicsPipeline();
    m_geomPipeline->setShaderStages({
        {QRhiShaderStage::Vertex, vs},
        {QRhiShaderStage::Fragment, fs},
    });
    m_geomPipeline->setVertexInputLayout(layout);
    m_geomPipeline->setTopology(QRhiGraphicsPipeline::Triangles);
    m_geomPipeline->setShaderResourceBindings(m_geomSrb);
    m_geomPipeline->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
    m_geomPipeline->setTargetBlends({blend});
    m_geomPipeline->create();
}

void MeterWidget::initOverlayPipeline()
{
    // Mirrors SpectrumWidget.cpp:1338-1397 exactly.
    QRhi* r = rhi();

    m_ovVbo = r->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, sizeof(kMeterQuadData));
    m_ovVbo->create();

    const int w = qMax(width(), 64);
    const int h = qMax(height(), 64);
    const qreal dpr = devicePixelRatioF();
    const int pw = static_cast<int>(w * dpr);
    const int ph = static_cast<int>(h * dpr);
    m_ovGpuTex = r->newTexture(QRhiTexture::RGBA8, QSize(pw, ph));
    m_ovGpuTex->create();

    m_ovSampler = r->newSampler(QRhiSampler::Linear, QRhiSampler::Linear,
                                 QRhiSampler::None,
                                 QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge);
    m_ovSampler->create();

    m_ovSrb = r->newShaderResourceBindings();
    m_ovSrb->setBindings({
        QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, m_ovGpuTex, m_ovSampler),
    });
    m_ovSrb->create();

    QShader vs = loadMeterShader(QStringLiteral(":/shaders/resources/shaders/meter_textured.vert.qsb"));
    QShader fs = loadMeterShader(QStringLiteral(":/shaders/resources/shaders/meter_textured.frag.qsb"));
    if (!vs.isValid() || !fs.isValid()) { return; }

    m_ovPipeline = r->newGraphicsPipeline();
    m_ovPipeline->setShaderStages({
        {QRhiShaderStage::Vertex, vs},
        {QRhiShaderStage::Fragment, fs},
    });

    QRhiVertexInputLayout layout;
    layout.setBindings({{4 * sizeof(float)}});
    layout.setAttributes({
        {0, 0, QRhiVertexInputAttribute::Float2, 0},
        {0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float)},
    });
    m_ovPipeline->setVertexInputLayout(layout);
    m_ovPipeline->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    m_ovPipeline->setShaderResourceBindings(m_ovSrb);
    m_ovPipeline->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());

    // Alpha blending for overlay compositing
    QRhiGraphicsPipeline::TargetBlend blend;
    blend.enable = true;
    // QPainter overlay images already contain premultiplied RGB.
    // Multiply only the destination by remaining alpha, matching CPU composition.
    blend.srcColor = QRhiGraphicsPipeline::One;
    blend.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    blend.srcAlpha = QRhiGraphicsPipeline::One;
    blend.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    m_ovPipeline->setTargetBlends({blend});
    m_ovPipeline->create();

    m_overlayStatic = QImage(pw, ph, QImage::Format_RGBA8888_Premultiplied);
    m_overlayStatic.setDevicePixelRatio(dpr);
    m_overlayDynamic = QImage(pw, ph, QImage::Format_RGBA8888_Premultiplied);
    m_overlayDynamic.setDevicePixelRatio(dpr);
}

void MeterWidget::initialize(QRhiCommandBuffer* cb)
{
    if (m_rhiInitialized) { return; }
    QElapsedTimer initTimer;
    initTimer.start();
    const auto reportInit = qScopeGuard([&initTimer, this] {
        if (m_rhiInitialized) {
            ProfileSwitchTrace::meterInitialized(initTimer.nsecsElapsed() / 1.0e6);
            m_traceFirstRenderPending = true;
            WorkspaceSwitchCover::noteGpuActivity();
        }
    });

    QRhi* r = rhi();
    if (!r) {
        qCWarning(lcMeter) << "MeterWidget: QRhi init failed — no GPU backend";
        return;
    }
    qCDebug(lcMeter) << "MeterWidget: QRhi backend:" << r->backendName();

    auto* batch = r->nextResourceUpdateBatch();

    initBackgroundPipeline();
    initGeometryPipeline();
    initOverlayPipeline();

    // Upload quad VBO data for textured pipelines
    batch->uploadStaticBuffer(m_bgVbo, kMeterQuadData);
    batch->uploadStaticBuffer(m_ovVbo, kMeterQuadData);

    cb->resourceUpdate(batch);
    m_rhiInitialized = true;
}

void MeterWidget::renderGpuFrame(QRhiCommandBuffer* cb)
{
    const bool readableText = WorkspacePreview::enabled();
    if (m_readableTextCache != readableText) {
        m_readableTextCache = readableText;
        markOverlayDirty();
        m_bgDirty = true;
    }

    QRhi* r = rhi();
    const int w = width();
    const int h = height();
    if (w <= 0 || h <= 0) { return; }

    auto* batch = r->nextResourceUpdateBatch();

    // ---- Pipeline 1: Background ----
    // Repaint if dirty (size change or items changed)
    {
        const qreal dpr = devicePixelRatioF();
        const QSize bgSize(qMax(qRound(w * dpr), 64), qMax(qRound(h * dpr), 64));
        if (m_bgImage.size() != bgSize || !qFuzzyCompare(m_bgImage.devicePixelRatio(), dpr)) {
            m_bgImage = QImage(bgSize, QImage::Format_RGBA8888);
            m_bgImage.setDevicePixelRatio(dpr);
            m_bgGpuTex->setPixelSize(bgSize);
            m_bgGpuTex->create();
            m_bgSrb->setBindings({
                QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, m_bgGpuTex, m_bgSampler),
            });
            m_bgSrb->create();
            m_bgDirty = true;
        }

        if (m_bgDirty) {
            m_bgImage.fill(WorkspacePreview::dataBackground(QColor(0x0f, 0x0f, 0x1a), "panel", this));
            QPainter p(&m_bgImage);
            p.setRenderHint(QPainter::Antialiasing, false);
            for (MeterItem* item : m_items) {
                if (!shouldRender(item)) { continue; }
                if (item->participatesIn(MeterItem::Layer::Background)) {
                    item->paintForLayer(p, w, h, MeterItem::Layer::Background);
                }
            }
            // Ended first: QImage's copy constructor deep-copies an image a
            // painter is still open on.
            p.end();
            batch->uploadTexture(m_bgGpuTex, QRhiTextureUploadEntry(0, 0,
                QRhiTextureSubresourceUploadDescription(m_bgImage)));
            m_bgDirty = false;
        }
    }

    // ---- Pipeline 2: Geometry ----
    // Build vertex array from all Geometry items
    {
        QVector<float> verts;
        verts.reserve(kMaxGeomVerts * kGeomVertStride);
        for (MeterItem* item : m_items) {
            if (!shouldRender(item)) { continue; }
            if (item->participatesIn(MeterItem::Layer::Geometry)) {
                item->emitVertices(verts, w, h);
            }
        }
        m_geomVertCount = qMin(verts.size() / kGeomVertStride, kMaxGeomVerts);
        if (drawsGeometryLayer(m_geomPipeline != nullptr, m_geomVertCount)) {
            batch->updateDynamicBuffer(m_geomVbo, 0,
                m_geomVertCount * kGeomVertStride * sizeof(float), verts.constData());
        }
    }

    // ---- Pipeline 3: Overlay ----
    {
        const qreal dpr = devicePixelRatioF();
        const int pw = static_cast<int>(w * dpr);
        const int ph = static_cast<int>(h * dpr);

        // Handle resize
        if (m_overlayStatic.size() != QSize(pw, ph)) {
            m_overlayStatic = QImage(pw, ph, QImage::Format_RGBA8888_Premultiplied);
            m_overlayStatic.setDevicePixelRatio(dpr);
            m_overlayDynamic = QImage(pw, ph, QImage::Format_RGBA8888_Premultiplied);
            m_overlayDynamic.setDevicePixelRatio(dpr);
            m_ovGpuTex->setPixelSize(QSize(pw, ph));
            m_ovGpuTex->create();
            m_ovSrb->setBindings({
                QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, m_ovGpuTex, m_ovSampler),
            });
            m_ovSrb->create();
            m_overlayStaticDirty = true;
            m_overlayDynamicDirty = true;
        }

        if (m_overlayStaticDirty) {
            m_overlayStatic.fill(Qt::transparent);
            QPainter p(&m_overlayStatic);
            p.setRenderHint(QPainter::Antialiasing, false);
            for (MeterItem* item : m_items) {
                if (!shouldRender(item)) { continue; }
                if (item->participatesIn(MeterItem::Layer::OverlayStatic)) {
                    item->paintForLayer(p, w, h, MeterItem::Layer::OverlayStatic);
                }
            }
            m_overlayStaticDirty = false;
            m_overlayDynamicDirty = true;
        }

        if (m_overlayDynamicDirty) {
            // Copy static into dynamic, then paint dynamic items on top
            m_overlayDynamic = m_overlayStatic.copy();
            QPainter p(&m_overlayDynamic);
            p.setRenderHint(QPainter::Antialiasing, false);
            for (MeterItem* item : m_items) {
                if (!shouldRender(item)) { continue; }
                if (item->participatesIn(MeterItem::Layer::OverlayDynamic)) {
                    item->paintForLayer(p, w, h, MeterItem::Layer::OverlayDynamic);
                }
            }
            // Task 39: over everything drawn so far (the overlay is the top
            // layer), so an unavailable item's bar is dimmed too.
            drawUnavailableVeils(p);
            drawFadeVeils(p);
            drawArrangeChrome(p, w, h);
            m_overlayDynamicDirty = false;
            m_overlayNeedsUpload = true;
        }

        if (m_overlayNeedsUpload) {
            batch->uploadTexture(m_ovGpuTex, QRhiTextureUploadEntry(0, 0,
                QRhiTextureSubresourceUploadDescription(m_overlayDynamic)));
            m_overlayNeedsUpload = false;
        }
    }

    cb->resourceUpdate(batch);

    // ---- Begin render pass ----
    const QColor clearColor = WorkspacePreview::dataBackground(QColor(0x0f, 0x0f, 0x1a), "panel", this);
    cb->beginPass(renderTarget(), clearColor, {1.0f, 0});

    const QSize outputSize = renderTarget()->pixelSize();

    // Draw background
    if (m_bgPipeline) {
        cb->setGraphicsPipeline(m_bgPipeline);
        cb->setShaderResources(m_bgSrb);
        cb->setViewport({0, 0,
            static_cast<float>(outputSize.width()),
            static_cast<float>(outputSize.height())});
        const QRhiCommandBuffer::VertexInput vbuf(m_bgVbo, 0);
        cb->setVertexInput(0, 1, &vbuf);
        cb->draw(4);
    }

    // Draw geometry
    if (drawsGeometryLayer(m_geomPipeline != nullptr, m_geomVertCount)) {
        cb->setGraphicsPipeline(m_geomPipeline);
        cb->setShaderResources(m_geomSrb);
        cb->setViewport({0, 0,
            static_cast<float>(outputSize.width()),
            static_cast<float>(outputSize.height())});
        const QRhiCommandBuffer::VertexInput vbuf(m_geomVbo, 0);
        cb->setVertexInput(0, 1, &vbuf);
        cb->draw(m_geomVertCount);
    }

    // Draw overlay
    if (m_ovPipeline) {
        cb->setGraphicsPipeline(m_ovPipeline);
        cb->setShaderResources(m_ovSrb);
        cb->setViewport({0, 0,
            static_cast<float>(outputSize.width()),
            static_cast<float>(outputSize.height())});
        const QRhiCommandBuffer::VertexInput vbuf(m_ovVbo, 0);
        cb->setVertexInput(0, 1, &vbuf);
        cb->draw(4);
    }

    cb->endPass();
}

void MeterWidget::render(QRhiCommandBuffer* cb)
{
    if (!m_rhiInitialized) { return; }
    renderGpuFrame(cb);
    if (m_traceFirstRenderPending) {
        m_traceFirstRenderPending = false;
        ProfileSwitchTrace::meterFirstRender();
        WorkspaceSwitchCover::noteGpuActivity();
    }
}

void MeterWidget::releaseResources()
{
    if (m_rhiInitialized) {
        ProfileSwitchTrace::meterReleased();
    }
    delete m_bgPipeline;    m_bgPipeline = nullptr;
    delete m_bgSrb;         m_bgSrb = nullptr;
    delete m_bgVbo;         m_bgVbo = nullptr;
    delete m_bgGpuTex;      m_bgGpuTex = nullptr;
    delete m_bgSampler;     m_bgSampler = nullptr;

    delete m_geomPipeline;  m_geomPipeline = nullptr;
    delete m_geomSrb;       m_geomSrb = nullptr;
    delete m_geomVbo;       m_geomVbo = nullptr;

    delete m_ovPipeline;    m_ovPipeline = nullptr;
    delete m_ovSrb;         m_ovSrb = nullptr;
    delete m_ovVbo;         m_ovVbo = nullptr;
    delete m_ovGpuTex;      m_ovGpuTex = nullptr;
    delete m_ovSampler;     m_ovSampler = nullptr;

    m_rhiInitialized = false;
}

#endif // NEREUS_GPU_SPECTRUM

} // namespace NereusSDR
