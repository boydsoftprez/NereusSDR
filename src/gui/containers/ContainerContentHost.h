#pragma once
// no-port-check: NereusSDR-original committed mixed-content projection.
// Modification history (NereusSDR):
//   2026-12-13 - Isolate the docked filter pane on Metal.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13 - Per-meter ANAN menu and focused settings.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-10 - Container zoom (the corner grip, and Scale to Window)
//                 scales a free canvas's objects too. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-05 - Button colours for container items (ButtonColours): TX
//                 Keying, VOX and Chain and Roundtable controls take the RX
//                 Filter item's five colour choices. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-05 - Container zoom: a Place Free container's applets zoom
//                 with it (WidgetZoom), set by the Arrange corner grip and
//                 saved per container (config "zoom"). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-05 - Free sizing: a free container on a Blank Canvas (main pan
//                 area off) resizes freely, narrower than its content, which
//                 scrolls. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-01 - containsTypeId reports a reconciled entry's type without
//                 walking meter items. Brian Sutton (W4KZO), AI-assisted
//                 via xAI Grok.
//   2026-10-26 - Fade on RX / Fade on TX for widget-factory rows: each row
//                 gets ContentFade's overlay, setTransmitting hands it the
//                 transmit state (a row created later starts in it), and a
//                 row on another session's radio stays in the receive
//                 state. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-26 - A meter item's own config edits (ContentConfigNotifier,
//                 the other buttons' reorder) are committed to its entry
//                 the same way. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-11 - The container header mode is Shown or Hidden. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-09 - Workspace preview only: setTopOverlayInset keeps overlaid
//                 entry headers below the container's overlaid group
//                 header. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-08 - Workspace preview only: a factory widget's own config
//                 edits (ContentConfigNotifier) are committed through the
//                 arrange controller, and a widget already showing the new
//                 config is kept. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-08 - The host's minimum width is what its contents need (the
//                 widest visible row, the body margins and the vertical bar)
//                 and contentMinimumWidthChanged tells the container; in the
//                 workspace preview the body gives its right margin to the
//                 bar while the bar shows. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-10-08 - Workspace preview only: popOutEntry for the entry header's
//                 pop-out button. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-07 - Workspace preview only: entry headers in place of the
//                 left gutter grips, Arrange and the container's header
//                 mode by J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-04 — Runtime responsive stack projection by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-10-02 — Mixed container ownership, persistence and source routing by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include "ContainerDocument.h"
#include "ContainerTypes.h"
#include "gui/NereusGuiExport.h"
#include <QHash>
#include <QWidget>
#include <QPointer>
#include <QVector>
#include <functional>
class QVBoxLayout;
class QScrollArea;
class QTabBar;
class QMenu;
class QLabel;
namespace NereusSDR {
class ContainerArrangeController;
class ContainerContentRegistry;
class MeterWidget;
class MeterItem;
class FreeCanvasSurface;
class WorkspaceEntryHeader;
class NEREUS_GUI_EXPORT ContainerContentHost : public QWidget {
    Q_OBJECT
public:
    struct EntryRow {
        QString entryId;
        QPointer<QWidget> widget;
        QPointer<MeterItem> item;
        QJsonObject context;
        int offset = 0, height = 0;
        int baseHeight = 0; // configured calibration, never a projected size
        // Fill height (vertical stack): the row's natural size hint and the
        // constraints it had before the fit fixed its height, so the fit can
        // grow/shrink it without ratcheting and be undone when turned off.
        int naturalHeight = 0;
        int naturalMin = 0;
        int naturalMax = QWIDGETSIZE_MAX;
        int fillFloor = 0;
        bool heightFitted = false;
        bool effectiveVisible = false;
        bool presentationVisible = false; // includes a visible unavailable placeholder
    };
    explicit ContainerContentHost(ContainerContentRegistry& registry, QWidget* parent = nullptr);
    ~ContainerContentHost() override;
    void reconcile(const ContainerDocument& document);
    /// Free sizing (ContainerWidget::setFreeSizing): content wider than the
    /// container scrolls sideways instead of setting its width.
    void setFreeSizing(bool on);
    /// Container zoom: the stacked rows (applets and widget items) zoomed by
    /// `zoom` (WidgetZoom). Meter runs are left out; their heights are the
    /// host's own. A free canvas is not zoomed; its objects are shown
    /// scaled by `zoom` instead (FreeCanvasSurface::setScale).
    void setContentZoom(double zoom);
    double contentZoom() const { return m_zoom; }
    bool needsReconcile(const ContainerDocument& document) const;
    // Fill height: share the container's height across the stack's applet
    // rows (see ContainerDocument::fillHeight). Re-run when the container
    // resizes or an applet is added, removed or hidden.
    void setFillHeight(bool fill);
    // Show the "Pallet too small" flag when this content scrolls (the main
    // panel's plain container uses it; groups have their own host flag).
    void setOverflowFlagEnabled(bool enabled);
    QVector<MeterWidget*> meterSurfaces() const;
    // Enables/disables the meter items' own drag (OpenHand cursor). The
    // container's Lock items checkbox drives this, including a live toggle
    // before the workspace document is reconciled.
    void setItemEditEnabled(bool enabled);
    const QVector<EntryRow>& entryRows() const { return m_rows; }
    // True when the reconciled document has an entry of this typeId.
    bool containsTypeId(const QString& typeId) const;
    QRect entryBoundary(const QString& entryId) const;
    QJsonObject sourceContext(const MeterWidget* meter) const;
    ContainerDocument captureDocument() const;
    void releaseViews(); // synchronous native meter teardown before window reparent
    void setBannerMenu(QMenu* menu);
    void setArrangeController(ContainerArrangeController* controller);
    void addContentsMenu(QMenu& menu);
    void addSingleMeterActions(QMenu& menu);
    int insertionIndex(const QPoint& position) const;
    int preferredContentHeight() const;
    QRect gripGeometry(const QString& entryId) const;
    // Workspace preview: Arrange shows every entry header; the container's
    // header mode decides whether they show outside Arrange (Always only).
    void setArrangeActive(bool active);
    void revealApplet(const QString& typeId);
    bool arrangeActive() const { return m_arrangeActive; }
    void setContainerHeaderMode(HeaderMode mode);
    // Workspace preview: the height, from the host's top, that the
    // container's overlaid group header covers (0 when it is in the layout
    // or hidden). An overlaid entry header sits below it, so the group
    // header never covers an entry header's buttons.
    void setTopOverlayInset(int px);
    // Workspace preview: the entry header of one entry, or nullptr.
    WorkspaceEntryHeader* entryHeader(const QString& entryId) const;
    static QJsonObject effectiveContext(const ContainerDocument& document, const ContentEntry& entry);
    // Fade on RX / TX (ContentFade): the transmit state every widget row's
    // overlay follows; a row created later starts in it. Read only: it
    // never keys the radio.
    void setTransmitting(bool transmitting);
    bool transmitting() const { return m_transmitting; }
    // The scroll surface behind the entries is clear, so a floating window
    // can show the desktop around a meter. The entries still paint themselves.
    void setClearBackground(bool clear);
    // This window's session (radio) id. A row whose context names another
    // session stays in the receive state, as a meter item does
    // (MeterItem::setForeignSession).
    void setSessionIdSource(std::function<QString()> source);
    // Whether `context` names a session other than `localSessionId`.
    static bool foreignSession(const QJsonObject& context, const QString& localSessionId);
    // The width the contents need: the scrolled body's minimum (the widest
    // visible row and the body margins) and the vertical bar's extent. A
    // free canvas needs none. Also the host's own minimum width.
    int contentMinimumWidth() const { return qMax(0, m_contentMinimumWidth); }
    // The body's right margin with no vertical bar beside it (it matches the
    // 8 px bar of the legacy applet panel).
    static constexpr int kBodyRightMarginPx = 8;
signals:
    void meterSurfaceReady(MeterWidget* meter, const QJsonObject& context);
    void meterSettingsRequested(const QString& entryId);
    void reconciled();
    void preferredContentHeightChanged();
    // The content's minimum width changed (contentMinimumWidth()).
    void contentMinimumWidthChanged(int width);
protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
private:
    void reconcileFreeCanvas(const ContainerDocument&);
    void connectConfigNotifier(QWidget* widget, const QString& entryId);
    // A meter item with a ContentConfigNotifier child: the keys it emits
    // replace those of its entry's config, committed like a widget's.
    void connectItemConfigNotifier(MeterItem* item, const QString& entryId);
    // A legacy-canvas meter: while Lock items is off, its items are the
    // move handles (OpenHand cursor). The released geometry is committed
    // through the arrange controller, queued so the meter survives the
    // signal that reports it.
    void connectLegacyMeter(MeterWidget* meter);
    void updateLegacyEdit();
    // Gives a widget row its fade overlay (ContentFade::attach) in the
    // row's transmit state.
    void attachFade(QWidget* widget, const ContentEntry& entry, const QJsonObject& context);
    bool rowTransmitting(const QJsonObject& context) const;
    void updateGrips();
    void scheduleStackProjection();
    bool needsMeterViewport() const;
    void projectStackRows();
    void refreshAppletTabs();
    void addEntryActions(QMenu& menu, const QString& entryId);
    void addAnanActions(QMenu& menu, const EntryRow& row);
    void popOutEntry(const QString& entryId);
    void hideEntry(const QString& entryId);
    void updateEntryHeaders();
    int entryHeaderReserve() const;
    QString entryTitle(const ContentEntry& entry) const;
    void updateContentMinimumWidth();
    void updateOverflowFlag();
    int verticalBarExtent() const;
    void applyPreviewRightMargin();
    QHash<QString, QPointer<WorkspaceEntryHeader>> m_entryHeaders;
    HeaderMode m_containerHeaderMode = HeaderMode::Shown;
    bool m_arrangeActive = false;
    int m_topOverlayInset = 0;
    QPointer<ContainerArrangeController> m_arrange;
    QVector<QPointer<QWidget>> m_grips;
    QWidget* m_indicator = nullptr;
    QPoint m_dragStart;
    QString m_pressedEntry;
    ContainerContentRegistry& m_registry;
    ContainerDocument m_document;
    QVector<EntryRow> m_rows;
    QVector<QPointer<MeterWidget>> m_meters;
    // A legacy gesture's blocks, committed together one event-loop turn after
    // the release: one settings save and one reconcile for the whole group.
    struct PendingLegacyMove { QString entryId; QRectF rect; QString record; };
    QVector<PendingLegacyMove> m_pendingLegacyMoves;
    bool m_legacyCommitScheduled = false;
    QVBoxLayout* m_layout = nullptr;
    QWidget* m_body = nullptr;
    QTabBar* m_tabs = nullptr;
    QScrollArea* m_scroll = nullptr;
    bool m_freeSizing = false;
    double m_zoom = 1.0;
    void applyContentZoom();
    void applyButtonColours();
    void applyHorizontalScrollPolicy();
    QLabel* m_overflowFlag = nullptr;
    bool m_overflowFlagEnabled = false;
    bool m_overflowFlagDismissed = false;
    FreeCanvasSurface* m_canvas = nullptr;
    quint64 m_generation = 0;
    quint64 m_projectionEpoch = 0;
    bool m_projectionPending = false;
    int m_lastPreferredHeight = -1;
    bool m_materialized = false;
    int m_surfaceMinimumWidth = 0;   // the meter surfaces' minimum and gutter
    int m_contentMinimumWidth = -1;  // last value announced; -1 before the first
    QPointer<QMenu> m_bannerMenu;
    bool m_transmitting = false;
    bool m_clearBackground = false;
    std::function<QString()> m_sessionIdSource;
};
}
