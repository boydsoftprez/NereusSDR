// Modification history (NereusSDR):
//   2026-12-16 - G2e supply fallback for the stock ANAN voltage needle.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-10-12 - Track the approved workspace text minimum in paint caches.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#pragma once
#include <optional>

// =================================================================
// src/gui/meters/MeterWidget.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/MeterManager.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-10-26 - Click focus and keyPressEvent: a key goes to the item last
//                 under the pointer (MeterItem::handleKeyPress); moving off
//                 an item tells it the pointer left (handleMouseLeave).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - updateMmioValue(item, index, ...): a data source reading
//                 for each of an item's variables. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Fade on RX / TX for every item: setItemTxState reaches
//                 every item and clears history on a change;
//                 clearItemHistory(); drawFadeVeils(). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - lastBindingValues(): the latest value of each binding, for
//                 data out. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-25 - Per-item update interval: updateMeterValue delivers a
//                 reading to an item only when its interval has passed
//                 (MeterItem::acceptsUpdate), on a monotonic clock a test
//                 can replace. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-25 - setItemTxState: the transmit state ContainerManager
//                 receives reaches fade covers, VFO displays and button
//                 grids, including items added later. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-12 - Shared accessory display readings and independent legal
//                 marker / display scale by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-10-04 — Selected RX source identity and RX-only presentation reset by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-02 — Mixed container ownership, persistence and source routing by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-02 — Composite reading/replay/cadence contracts by J.J. Boyd
//                 (KG4VCF), with AI-assisted implementation via OpenAI Codex.
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//   2026-09-25 - iPhone app plan Task 39 (D14, R-IOS-13): a binding can be
//                 marked unavailable with a plain reason; its items are
//                 drawn dimmed and the reason is their tooltip (a meter a
//                 remote window cannot show yet is disabled, never hidden).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-30 - drawsGeometryLayer(): the geometry buffer is written only
//                 in a frame that binds it (GUI memory leak follow-up).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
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

#include "MeterItem.h"
#include <QWidget>
#include <QHash>
#include <QImage>
#include <QVector>
#include <QPair>
#include <QPointer>
#include <QElapsedTimer>
#include <functional>

// Intel macOS meters stay on QPainter. Each QRhiWidget is its own Metal
// swapchain, and Qt's beginFrame waits for every other swapchain before
// the waterfall can present. A screen full of meter swapchains held the
// row clock. The spectrum remains the one Metal surface. Apple silicon
// keeps GPU meters.
//
// The GPU instrument surfaces (the filter pane's surface and the
// texture-painted meters, scope and dial) need NEREUS_METER_GPU.
// NEREUS_GPU_METERS is a build option, off on Windows by default because
// several QRhiWidgets in one window crash current AMD drivers. The meters
// in this header keep drawing through QRhi whenever NEREUS_GPU_SPECTRUM is
// on, as they did before this release.
#if defined(NEREUS_GPU_METERS) && defined(NEREUS_GPU_SPECTRUM) \
    && !(defined(Q_OS_MACOS) && defined(Q_PROCESSOR_X86_64))
#define NEREUS_METER_GPU 1
#endif

#ifdef NEREUS_GPU_SPECTRUM
#include <QRhiWidget>
#include <rhi/qrhi.h>
using MeterBaseClass = QRhiWidget;
#else
using MeterBaseClass = QWidget;
#endif

namespace NereusSDR {

class MeterItem;

class MeterWidget : public MeterBaseClass {
    Q_OBJECT

public:
    explicit MeterWidget(QWidget* parent = nullptr);
    ~MeterWidget() override;

    QSize sizeHint() const override { return {260, 300}; }

    void addItem(MeterItem* item);
    void removeItem(MeterItem* item);
    void clearItems();
    // Replace live items while retaining inert legacy siblings and source order.
    void replaceItems(const QVector<MeterItem*>& items);
    QVector<MeterItem*> items() const { return m_items; }
MeterItem* itemAt(const QPoint& pos) const;
// Arrange mode: pick one item from the menu; clicks then prefer it.
void setSelectedEntry(const QString& id);
QString selectedEntry() const { return m_selectedEntry; }
    // Legacy-canvas editing: while enabled, a drag on an item moves it (and
    // its linked partner) in normalized canvas space and reports the result.
    void setLegacyEditEnabled(bool on);
// A helper face may keep its container's panel colour instead of the normal
// meter background.
void setBackgroundTransparent(bool on);
    bool legacyEditEnabled() const { return m_legacyEdit; }

    void updateMeterValue(int bindingId, double value,
                          std::optional<double> ananSupply = std::nullopt);
    // Hold: keep the last readings while no signal is present (the next
    // transmission updates them). Values that mean "no reading" are dropped
    // while it is on; real readings pass through.
    void setReadingHold(bool on);
    bool readingHold() const { return m_readingHold; }
    // The latest value of each binding this meter has received (data out
    // sends them).
    QHash<int, double> lastBindingValues() const { return m_lastBindingValue; }
    // MMIO remains an individual item's cached endpoint source.
    void updateMmioValue(MeterItem* item, double value, const QString& unavailableReason = {},
                         MeterItem::BindingSupport support = MeterItem::BindingSupport::Supported);
    // A reading for data source variable `index` (Thetis MeterVariables).
    // Index 0 is the call above; index 1 and up reach setSecondaryValue.
    void updateMmioValue(MeterItem* item, int index, double value, const QString& unavailableReason = {},
                         MeterItem::BindingSupport support = MeterItem::BindingSupport::Supported);
    void advanceMeters(qint64 monotonicMs);
#ifdef NEREUS_BUILD_TESTS
    quint64 readingInvalidationsForTest() const { return m_readingInvalidations; }
    // Replaces the monotonic ms clock updateMeterValue throttles on.
    void setMonotonicClockForTest(std::function<qint64()> clock) { m_monotonicClock = std::move(clock); }
    // The fade veils drawItems and the GPU overlay draw.
    void drawFadeVeilsForTest(QPainter& p) const { drawFadeVeils(p); }
#ifdef NEREUS_GPU_SPECTRUM
    void clearReadingLayerDirtyFlagsForTest() { m_bgDirty = m_overlayStaticDirty = m_overlayDynamicDirty = false; }
    bool backgroundDirtyForTest() const { return m_bgDirty; }
    bool overlayStaticDirtyForTest() const { return m_overlayStaticDirty; }
    bool overlayDynamicDirtyForTest() const { return m_overlayDynamicDirty; }
#endif
#endif
    void resetForTxTransition(bool inTx);
    void resetRxSource();
    // Source changes discard old samples before the new source is replayed.
    void clearReadingCache();
    int powerScale() const { return m_powerScale; }
    double powerScaleTop() const { return m_powerScaleTop; }
    // GUI model adapters notify the actual owning face after child state changes.
    void invalidatePresentation(const MeterItem* item);
    void invalidateGeometry();
    void setUnitMode(MeterItem::MeterUnit unit);
    MeterItem::MeterUnit unitMode() const;


    // iPhone app plan Task 39 (NereusSDR-native): the items bound to
    // `bindingId` cannot show a reading here (a remote window's Core does
    // not send it). They stay where they are, drawn dimmed, and hovering
    // one shows `reason`. An empty reason makes the binding available
    // again.
    void setBindingUnavailable(int bindingId, const QString& reason);
    void setBindingSupport(int bindingId, MeterItem::BindingSupport support);
    MeterItem::BindingSupport bindingSupport(int bindingId) const
    { return m_bindingSupport.value(bindingId, MeterItem::BindingSupport::Unknown); }
    QString bindingUnavailableReason(int bindingId) const
    {
        return m_unavailableBindings.value(bindingId);
    }
    // The reason for the unavailable item under `pos`, or empty.
    QString unavailableReasonAt(const QPointF& pos) const;

    // Rescale the Power BarItem + ScaleItem pair (objectName "PowerBar" /
    // "PowerScale") for the connected SKU's PA ceiling.  20% headroom
    // past the red zone, sub-watt tick resolution for QRP radios.
    // Bench-reported #167 follow-up: 0-120 W default made HL2 (5 W max)
    // and ANAN-G2-1K (1000 W max) both unreadable on the same scale.
    // Subscribed by MainWindow to RadioModel::currentRadioChanged.
    void rescalePowerMeters(int paMaxWatts);
    void rescalePowerMeters(int limitWatts, double topWatts);

    // Container-level mode state, consumed by the Thetis visibility filter
    // rule (MeterManager.cs:31366-31368). mox == true means TX active;
    // displayGroup selects which TX group is currently visible. Both default
    // to the Thetis "RX, no group restriction" state.
    void setMox(bool mox);
    bool mox() const { return m_mox; }
    void setDisplayGroup(int group);
    int  displayGroup() const { return m_displayGroup; }

    // NereusSDR: the transmit state for items (MeterItem::setTransmitting:
    // every item's Fade on RX / TX; fade covers, VFO displays and button
    // grids also change on transmit). ContainerManager::setTransmitting
    // feeds it; every item added later takes it at once. Applied to every
    // item on each call (an item's own default need not match), then the
    // widget repaints. A change of state clears every item's history
    // (clearItemHistory), as Thetis does on MOX.
    void setItemTxState(bool tx);
    bool itemTxState() const { return m_itemTxState; }
    // Every item's ClearHistory (Thetis ZeroOut): on a transmit change and
    // on a band change (ContainerManager::clearItemHistory).
    void clearItemHistory();

    // Returns true if an item should paint under the current mode/group.
    // Mirrors Thetis MeterManager.cs:31366-31368 verbatim.
    bool shouldRender(const MeterItem* item) const;

    // R-R3-49: false for an item that fronts a feature not built yet
    // (UnbuiltFeatures). Such an item loads and is saved with its
    // container, but is not drawn, takes no clicks and is not offered.
    static bool itemFeatureBuilt(const MeterItem* item);

    // Whether a GPU frame writes and binds the geometry vertex buffer: only
    // with a geometry pipeline to draw it and vertices to draw. The write
    // and the draw both take it, because Qt's Metal backend keeps a partial
    // dynamic-buffer write pending until the buffer is bound, so a buffer
    // written every frame and never bound (the pipeline failed to build,
    // for example a missing shader) keeps every frame's copy.
    static bool drawsGeometryLayer(bool hasPipeline, int vertCount)
    {
        return hasPipeline && vertCount > 0;
    }

    QString serializeItems() const;
    bool deserializeItems(const QString& data);

    // Thetis-parity stack layout with a NereusSDR pixel floor
    // (Phase 3G-9 post-revert).
    //
    // reflowStackedItems() is called on every resize. It computes a
    // per-reflow slot height (0.05 * widgetH normalized, floored at
    // 24 px) and a bandTop (max of y+h over composite items with
    // itemHeight > 0.30), then re-lays every stacked item.
    //
    // inferStackFromGeometry() rebuilds m_stackSlot + m_slotLocalY/H
    // after a deserialize from the saved geometry so existing
    // containers keep participating in reflow-on-resize without a
    // persistence format bump.
    void reflowStackedItems();
    void inferStackFromGeometry();

signals:
    void legacyGeometryEdited(const QString& entryId, const QRectF& rect, const QString& record);
    void legacyContextMenuRequested(const QString& entryId, const QPoint& globalPosition);
    // Emitted while derived members still exist; QWidget::destroyed may run
    // later while a QPointer still appears live on some Qt backends.
    void aboutToDestroy();
    // R-R3-21: an item was added (restore, a preset, Container settings
    // Apply), so MainWindow can give it the saved meter settings and the
    // active slice's state.
    void itemAdded(NereusSDR::MeterItem* item);
    void itemRemoved(NereusSDR::MeterItem* item);
    void displayVisibilityChanged();

protected:
#ifdef NEREUS_GPU_SPECTRUM
    void initialize(QRhiCommandBuffer* cb) override;
    void render(QRhiCommandBuffer* cb) override;
    void releaseResources() override;
#endif
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool event(QEvent* event) override;

private:
    friend class ItemGroup; // Legacy preset transfer retains inert serialized siblings.
    void drawItems(QPainter& p);
    void drawArrangeChrome(QPainter& p, int w, int h);
    static bool applyItemTxState(MeterItem* item, bool tx);
    // Task 39: dims each drawn item whose binding is unavailable.
    void drawUnavailableVeils(QPainter& p) const;
    // Fade on RX / TX: each item's fade veil (ContentFade).
    void drawFadeVeils(QPainter& p) const;
    QHash<int, QString> m_unavailableBindings;
    QHash<int, MeterItem::BindingSupport> m_bindingSupport;
    QVector<MeterItem*> m_items;
    // The item last under the pointer: keys go to it, and it hears that
    // the pointer left when the pointer moves off it or leaves the meter.
    QPointer<MeterItem> m_hoverItem;
    // Legacy-canvas drag state (see setLegacyEditEnabled).
    bool m_legacyEdit{false};
bool m_backgroundTransparent{false};
QString m_selectedEntry;
    // Hold: see setReadingHold. A property of the surface, not an item, so
    // the power/reflected/SWR faces hold together.
    bool m_readingHold{false};
    bool m_legacyDragging{false};
    QPointer<MeterItem> m_legacyDragItem;
    QPointF m_legacyDragStart;
    QRectF m_legacyStartRect;
    // Lower-right corner drag: the same arrange mode also resizes the block.
    bool m_legacyResizing{false};
    QPointer<MeterItem> m_legacyResizeItem;
    QPointF m_legacyResizeStartPos;
    QRectF m_legacyResizeStart;
    // Members moving with the grabbed block: a move group (legacyMoveGroup)
    // or a single linked partner (legacyMovePartner, older workspaces).
    QVector<QPair<QPointer<MeterItem>, QRectF>> m_legacyDragGroup;
    // Ctrl+click cycles the blocks that overlap at the pointer, so a small
    // overlay lying on a larger block can be picked on the face. The cycle
    // restarts when the pointer moves away from where it last cycled.
    QPointer<MeterItem> m_legacyCycleLast;
    QPointF m_legacyCyclePos;
    // Drag repaints are throttled: a cross-meter canvas takes tens of
    // milliseconds to paint, and repainting it for every mouse move starved
    // the rest of the GUI (the panadapter stopped updating until the release).
    QElapsedTimer m_legacyPaintClock;
    struct LegacyRecord { QString raw; QPointer<MeterItem> item; };
    QVector<LegacyRecord> m_legacyRecords;

    // Visibility filter state — see setMox/setDisplayGroup doc.
    bool m_mox{false};
    int  m_displayGroup{0};
    // See setItemTxState.
    bool m_itemTxState{false};

    // Raw latest values seed new items; delivery still occurs on each poll.
    void deliverReading(MeterItem* item, int binding, double value);
    std::optional<double> m_ananSupply;
    QHash<int, double> m_lastBindingValue;
    struct MmioReading { double value; QString reason; MeterItem::BindingSupport support; };
    QHash<QString, MmioReading> m_lastMmioReading;
    quint64 m_readingInvalidations{0};
    // Per-item update interval clock; empty means the steady clock.
    std::function<qint64()> m_monotonicClock;
    qint64 monotonicNowMs() const;
    void invalidateItemLayers(const MeterItem* item);
    int m_powerScale{0};
    double m_powerScaleTop{0.0};
    bool m_explicitPowerScale{false};
    std::optional<MeterItem::MeterUnit> m_unitMode;
    void invalidateReadingLayers(bool staticLayers = false);

#ifdef NEREUS_GPU_SPECTRUM
    bool m_rhiInitialized{false};
    bool m_traceFirstRenderPending{false}; // ProfileSwitchTrace: first frame after GPU init

    void initBackgroundPipeline();
    void initGeometryPipeline();
    void initOverlayPipeline();
    void renderGpuFrame(QRhiCommandBuffer* cb);

    // Pipeline 1: Background (textured quad, cached)
    QRhiGraphicsPipeline*       m_bgPipeline{nullptr};
    QRhiShaderResourceBindings* m_bgSrb{nullptr};
    QRhiBuffer*                 m_bgVbo{nullptr};
    QRhiTexture*                m_bgGpuTex{nullptr};
    QRhiSampler*                m_bgSampler{nullptr};
    QImage m_bgImage;
    bool   m_bgDirty{true};

    // Pipeline 2: Geometry (vertex-colored, per-frame)
    QRhiGraphicsPipeline*       m_geomPipeline{nullptr};
    QRhiShaderResourceBindings* m_geomSrb{nullptr};
    QRhiBuffer*                 m_geomVbo{nullptr};
    static constexpr int kMaxGeomVerts = 4096;
    static constexpr int kGeomVertStride = 6;  // x, y, r, g, b, a
    int m_geomVertCount{0};

    // Pipeline 3: Overlay (QPainter → texture, split static/dynamic)
    QRhiGraphicsPipeline*       m_ovPipeline{nullptr};
    QRhiShaderResourceBindings* m_ovSrb{nullptr};
    QRhiBuffer*                 m_ovVbo{nullptr};
    QRhiTexture*                m_ovGpuTex{nullptr};
    QRhiSampler*                m_ovSampler{nullptr};
    QImage m_overlayStatic;
    bool   m_readableTextCache{false};
    bool   m_overlayStaticDirty{true};
    QImage m_overlayDynamic;
    bool   m_overlayDynamicDirty{true};
    bool   m_overlayNeedsUpload{true};

    void markOverlayDirty() {
        m_overlayStaticDirty = true;
        m_overlayDynamicDirty = true;
        update();
    }
    void markDynamicDirty() {
        m_overlayDynamicDirty = true;
        update();
    }
#endif
};

} // namespace NereusSDR
