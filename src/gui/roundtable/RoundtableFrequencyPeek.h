#pragma once
// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/roundtable/RoundtableFrequencyPeek.h  (NereusSDR)
// =================================================================
//
// The one inspector on the pan (overlay design D21 to D24, D27, D34, D35, D37): who
// is on a frequency and how each listener hears them, your own or another, without
// tuning. Tune slice A here is the one thing in it that moves the radio.
//
// It hangs from the Roundtable strip over the waterfall, lined up with your line
// (strip design 5), or stands on the divider over the spectrum when the
// waterfall is too short. Short room folds everyone not keyed to "Also here", and
// what still does not fit scrolls by the wheel between the head and the buttons,
// which stay put.
//
// A child of the pan, so it follows the pan. On a Blank Canvas it is a child of
// the canvas instead, anchored to its pan: it opens under the pan's strip and
// follows the pan's container, but a drag can take it anywhere on the canvas.
// It is not a SpectrumOverlayPanel, so
// it never becomes a tag keep-out, and it never takes the keyboard: the band's
// shortcuts keep working. Values update in place (D14); it changes size only when
// what it lists changes, or when the user resizes it.
//
// The grip on its free edge resizes it as a whole: everything in it,
// words, rows, buttons and frame, zooms with the preferred width (0.75x to 2x),
// so it is the same view, bigger or smaller. The size is kept in
// Roundtable/InspectorScale, on a pan and on a canvas alike, one for each
// workspace (setScaleWorkspace); a double-click on the grip puts it back to 1x.
//
// Its bottom and top edges change only the height, so more stations show
// without scrolling. The edge that is not pulled stays put; pulling the one its
// spot holds (the top, under the strip) leaves it where it is then, as a drag by
// the head does. The height is kept at 1x in Roundtable/InspectorHeight, one for
// each workspace, and zooms with the rest. With none, or after a double-click on
// an edge, it is as tall as what it lists. A fold's list always is.
//
// It holds no model. MainWindow gives it a RoundtableCardModel on the 200 ms
// refresh while it is open. Escape and the close box close it here; Tune, a refused
// read and a change of pan close it from MainWindow. A click on the band does not
// (D27). Back and ⋯ only ask. It can also list a fold's frequencies (showFold, D37),
// and a row only asks too.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31: The action button switches your slice to the talker's digital
//               voice mode when it would not hear them (setVoiceSwitch,
//               switchRequested). J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-12-27 - dragMoved, while it is dragged.
//                 J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-22: Its bottom and top edges set its height (setChosenHeight,
//               heightPressed, Roundtable/InspectorHeight), each workspace its
//               own. The corner grip is unchanged. Brian Sutton (W4KZO),
//               AI-assisted via Claude Code / Opus 5.6.
//   2026-12-16 - Integrate Roundtable chat, zoom and unread alerts with Live Desk.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13: The grip in the corner resizes it, and everything in it zooms
//               with its width (scale, setScale, inspectorWidth, resized,
//               Roundtable/InspectorScale), each workspace its own
//               (setScaleWorkspace). Brian Sutton (W4KZO), AI-assisted via
//               Claude Code / Opus 5.5.
//   2026-12-15: Messages lights up in the operator's color while someone
//               else's message waits (setMessagesUnread,
//               Roundtable/MessagesAlertColor). Brian Sutton (W4KZO),
//               AI-assisted via Claude Code / Opus 5.5.
//   2026-12-09: A drag follows the mouse in screen coordinates (m_pressGlobal,
//               m_pressTopLeft, dragTo). On Windows, on a canvas, a picture of
//               the view in a window of its own moves while the head is
//               dragged (m_ghost). Brian Sutton (W4KZO), AI-assisted via
//               Claude Code / Opus 5.5.
//   2026-12-08: On a Blank Canvas the inspector can be dragged off its pan,
//               anywhere on the canvas: the two-argument constructor parents it
//               to the canvas and anchors it to the pan (anchor(), hostChanged,
//               Roundtable/InspectorCanvasPos). Brian Sutton (W4KZO),
//               AI-assisted via Claude Code / Opus 5.5.
//   2026-12-01: The head drags the inspector anywhere on the pan, and it opens
//               where it was left until a double-click on the head puts it back
//               under the strip (m_dragTopLeft). Brian Sutton (W4KZO),
//               AI-assisted via Anthropic Claude Code.
//   2026-11-16: Review fixes: details opened upward line up with their own left
//               edge (setInspectorSpot's upwardAnchorLeft) and paint opaque.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: The details open over the waterfall under the strip, or upward
//               over the spectrum when the waterfall is short:
//               setInspectorSpot takes the two areas and the left edge
//               (placeRoundtableDetails). J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-11-04: A fold's list (showFold, setFoldRows, foldRowClicked). J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-04: The one inspector: your own frequency, ⋯, the Viewing line with
//               Back, the foot anchor and the scrolling body. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-11-03: original implementation for NereusSDR by J.J. Boyd (KG4VCF),
//               with AI-assisted implementation via Anthropic Claude Code
//               (overlay redesign).
// =================================================================

#include "gui/NereusGuiExport.h"
#include "gui/roundtable/RoundtableInspectorScale.h"
#include "gui/roundtable/RoundtableTagLayout.h"
#include "models/roundtable/VoiceSwitch.h"

#include <QColor>
#include <QPoint>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QVector>
#include <QWidget>

#include <optional>

class QPushButton;
class QToolButton;

namespace NereusSDR {

class NEREUS_GUI_EXPORT RoundtableFrequencyPeek : public QWidget {
    Q_OBJECT

public:
    /// Board width (overlay.js peekEl, D24), at 1x.
    static constexpr int kWidth = kRoundtableInspectorWidth;
    /// How far the grip zooms it, down and up.
    static constexpr double kMinScale = RoundtableInspectorScale::kMinimum;
    static constexpr double kMaxScale = RoundtableInspectorScale::kMaximum;
    /// The color Messages lights up in while a message waits: a "#rrggbb"
    /// name, this computer's own (SettingsScope OperatorLocal). Set on
    /// Appearance > Colors & Theme.
    static constexpr const char* kMessagesAlertColorKey = "Roundtable/MessagesAlertColor";
    static constexpr const char* kDefaultMessagesAlertColor = "#e8a33d";
    /// The saved color, or the default while unset or unreadable.
    static QColor messagesAlertColor();
    static QString messagesAlertStyle(const QColor& color);

    explicit RoundtableFrequencyPeek(QWidget* parent = nullptr);
    /// Anchored to `anchor` (its pan) but a child of `surface`, an ancestor of
    /// the pan in the same window, so a drag can take it off the pan and anywhere
    /// on the surface (a Blank Canvas). A null `surface`, or the anchor itself, is
    /// the one-argument form.
    RoundtableFrequencyPeek(QWidget* anchor, QWidget* surface);
    ~RoundtableFrequencyPeek() override;

    /// Opens on another frequency, under the strip (strip design 5). While open it
    /// swaps in place, with no close and reopen. Until refresh(), it shows the
    /// frequency and no readings.
    void showFor(quint64 hz, const QString& family);
    /// The same on your own frequency: no Viewing line and no Your pan row, and Tune
    /// greyed with its reason (D22, D35).
    void showOwn(quint64 hz, const QString& family);
    /// Lists a fold's frequencies, under the strip, with only the close box.
    void showFold(const QVector<RoundtableFoldRow>& rows);
    /// The list's rows in place, no reopen.
    void setFoldRows(const QVector<RoundtableFoldRow>& rows);
    /// Where it may stand: see placeRoundtableDetails. `below` and `above` are in
    /// the anchor's coordinates. Moves it only when something here changed.
    /// `upwardAnchorLeft` is the left edge when they open upward; none means
    /// `anchorLeft` there too.
    void setInspectorSpot(const QRect& below, const QRect& above, int anchorLeft,
                          std::optional<int> upwardAnchorLeft = std::nullopt,
                          bool pinRight = false, bool upwardPinRight = false);
    /// The active slice, for the offset line and for "already there".
    void setSlice(quint64 hz, const QString& family, const QString& name);
    /// The offer to switch your slice to the talker's digital voice mode. While
    /// shown it takes Tune's place on the button; opening clears it.
    void setVoiceSwitch(const VoiceSwitch& offer);
    const VoiceSwitch& voiceSwitchForTest() const { return m_switch; }
    /// The station's distance and bearing preferences.
    void setPathPreferences(bool miles, bool bearing);
    /// The latest of the viewed frequency. `panDbm` is this client's own pan
    /// (D23). `keyed` disables Tune at once and leaves the view open; so does no
    /// `connected` radio, with its own reason.
    void refresh(const RoundtableCardModel& model, std::optional<double> panDbm, bool keyed, bool connected = true);
    /// Messages is showing this frequency's chat. The button stays down.
    void setMessagesOpen(bool open);
    /// Someone wrote in this frequency's chat since Messages was last pressed:
    /// the button lights up in messagesAlertColor(), chat window open or not.
    /// Another frequency, a fold's list or a close puts it out.
    void setMessagesUnread(bool unread);
    bool messagesUnread() const { return m_messagesUnread; }
    /// Closes, once: closed() follows only if it was open.
    void closePeek();
    /// How big it is drawn: 1 is the board's size. Everything zooms with it.
    double scale() const { return m_scale; }
    /// Clamped to kMinScale..kMaxScale. Saves it and emits resized() when it
    /// changed.
    void setScale(double scale);
    /// The height the user gave the station view, at 1x; none while it is as
    /// tall as what it lists.
    std::optional<int> chosenHeight() const { return m_height; }
    /// Saves it and emits resized() when it changed. None goes back to the
    /// height of what it lists.
    void setChosenHeight(std::optional<int> logicalHeight);
    /// Which workspace's size it shows and saves: the profile id, or empty
    /// with no workspaces. A change shows that workspace's own size (1x and
    /// as tall as its contents if it never had one), open or not.
    void setScaleWorkspace(const QString& workspaceId);
    QString scaleWorkspace() const { return m_scaleWorkspace; }
    /// Its full width at this scale, where the host has room: what the pan
    /// lines it up by.
    int inspectorWidth() const;
    /// The resize grip on its free edge.
    QWidget* gripForTest() const { return m_grip; }
    /// The edges that change its height.
    QWidget* bottomEdgeForTest() const { return m_bottomEdge; }
    QWidget* topEdgeForTest() const { return m_topEdge; }

    bool isOpen() const { return m_open; }
    /// Open on your own frequency.
    bool showsOwn() const { return m_open && !m_listing && m_view.mine; }
    /// Open on a fold's list.
    bool showsFold() const { return m_open && m_listing; }
    const QVector<RoundtableFoldRow>& foldRowsForTest() const { return m_rows; }
    /// Where it is in the anchor's coordinates; null while closed. Off its pan on
    /// a canvas, it can lie partly or wholly outside the pan's rect.
    QRect inspectorRect() const;
    /// The pan it belongs to. The parent too, unless it lives on a canvas.
    QWidget* anchor() const { return m_anchor; }
    /// Living on a canvas, free to leave its pan.
    bool isFree() const { return m_anchor != nullptr && parentWidget() != m_anchor; }
    /// Raises it if something has been raised over it since (a pan's mouse
    /// overlay, a container clicked on the canvas). Only while it is showing.
    void keepOnTop();
    quint64 hz() const { return m_view.card.hz; }
    QString family() const { return m_view.family; }
    /// What the view is drawing now.
    const RoundtableViewModel& viewForTest() const { return m_view; }
    /// How many times the view has worked out its size: a value-only refresh
    /// does not (overlay design D14).
    int fitsForTest() const { return m_fits; }
    bool foldedForTest() const { return m_fold; }
    int scrollForTest() const { return m_scroll; }
    int maxScrollForTest() const;
    int bodyHeightForTest() const { return m_bodyHeight; }
    /// Standing on the divider over the spectrum, not hanging under the strip.
    bool upwardForTest() const { return m_upward; }
    /// Where the user dragged it, in the anchor's coordinates; none while it
    /// follows the strip.
    std::optional<QPoint> dragTopLeftForTest() const { return m_dragTopLeft; }
    /// Forgets the dragged spot: it goes back under the strip.
    void resetDragPosition();

signals:
    void tuneRequested(quint64 hz);
    /// The button was pressed while it offered the talker's mode.
    void switchRequested(NereusSDR::DSPMode mode, qint64 hz);
    void messagesRequested(quint64 hz);
    void closed();
    /// Back to my slice was pressed. It tunes nothing.
    void backRequested();
    /// ⋯ was pressed. `globalPos` is under the button, where its menu goes.
    void moreRequested(QPoint globalPos);
    /// A row of a fold's list was clicked. It tunes nothing.
    void foldRowClicked(QString roomId);
    /// The user dragged it somewhere else, or put it back under the strip.
    void moved();
    /// It is being dragged and stands somewhere else now; moved() ends it.
    void dragMoved();
    /// The grip zoomed it: its width changed, so where it lines up may too.
    void resized();
    /// On a canvas only: its pan, or a widget between the pan and the canvas,
    /// was moved to another parent. Whoever placed it decides if it still lives
    /// where it does.
    void hostChanged();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void open(quint64 hz, const QString& family, bool mine);
    void updateTuneButton();
    void fitTuneWords();
    void fitToContents();
    // Messages' sheet, lit up while a message waits.
    void restyleMessages();
    void fitList();
    RoundtableDetailsPlacement placeFor(int logicalHeight, int minimumHeight);
    // The head's buttons for a view `logicalWidth` wide at 1x.
    void placeHeadButtons(int logicalWidth);
    QRect toPixels(const QRect& logical) const;
    void setHoverRow(int row);
    int headHeight() const;
    QRect dragged(const QRect& wanted) const;
    void refit();
    // A size at 1x drawn at scale(), and back.
    int scaled(int logical) const;
    QPoint toLogical(const QPointF& pos) const;
    QSize logicalSize() const;
    QSize logicalOf(const QSize& pixels) const;
    // The children's sizes and words at scale().
    void applyScaleToChildren();
    // Where this workspace's size is saved, and what is saved there (1x if none).
    QString scaleKey() const;
    double savedScale() const;
    // Draws it at `scale` (already clamped) without saving it.
    void showScale(double scale);
    void placeGrip();
    void gripPressed(const QPoint& global);
    void gripMoved(const QPoint& global);
    void gripReleased();
    // The least the station view needs at 1x: its head, a station, its buttons.
    int minimumHeight() const;
    std::optional<int> savedHeight() const;
    void saveHeight() const;
    // Draws it at m_height and says so, without saving it.
    void showHeight();
    void savePosition() const;
    // `placed` made as tall as chosen where its own spot has no such room: a
    // dragged view, or one on a canvas, is not held to the waterfall.
    QRect withChosenHeight(const RoundtableDetailsPlacement& placed) const;
    void placeHeightEdges();
    void heightPressed(const QPoint& global, bool top);
    void heightMoved(const QPoint& global);
    void heightReleased();
    // The anchor's top left in the parent's coordinates: none unless free.
    QPoint anchorOffset() const;
    // Free: every widget from the anchor up to the canvas, for its moves.
    void watchAnchorChain();
    QString positionKey() const;

    RoundtableViewModel m_view;
    VoiceSwitch m_switch;
    RoundtablePeakTracker m_panPeak;
    int m_fits = 0;
    QPushButton* m_tune{nullptr};
    QPushButton* m_messages{nullptr};
    bool m_messagesOpen{false};
    bool m_messagesUnread{false};
    // The color Messages is lit in now, to follow a change made in Setup.
    QColor m_alertColor;
    QToolButton* m_close{nullptr};
    QToolButton* m_more{nullptr};
    QPushButton* m_back{nullptr};
    QRect m_spotBelow;
    QRect m_spotAbove;
    int m_spotAnchorLeft{0};
    std::optional<int> m_spotUpwardAnchorLeft;
    bool m_upward{false};
    bool m_pinRight{false};
    bool m_upwardPinRight{false};
    RoundtableViewLayout m_layout;
    bool m_fold{false};
    int m_scroll{0};
    int m_bodyHeight{0};
    bool m_keyed{false};
    bool m_connected{true};
    bool m_open{false};
    bool m_listing{false};
    QVector<RoundtableFoldRow> m_rows;
    int m_hoverRow{-1};
    // Dragging by the head: where the user left it outlives a close and reopen.
    std::optional<QPoint> m_dragTopLeft;
    QPointer<QWidget> m_anchor;
    QVector<QPointer<QWidget>> m_watched;
    std::optional<QPoint> m_pressOffset;
    // The press in screen coordinates and where the view stood then: a drag
    // follows the mouse from these, not from positions relative to a view
    // that moves under it.
    QPoint m_pressGlobal;
    QPoint m_pressTopLeft;
    bool m_dragging{false};
    // Windows, on a canvas: while the head is dragged, a picture of the view
    // in a window of its own moves instead of the view (startDragGhost).
    QPointer<QWidget> m_ghost;
    // Refitting changes only m_scale. The user's choice returns as room permits.
    double m_preferredScale{1.0};
    double m_scale{1.0};
    QString m_tuneStyle;  // what fitTuneWords() added last
    QString m_scaleWorkspace;
    QWidget* m_grip{nullptr};
    // A resize by the grip: where it was pressed, and the size then.
    std::optional<QPoint> m_gripPressGlobal;
    double m_gripPressScale{1.0};
    int m_gripPressWidth{0};
    int m_gripPressHeight{0};
    bool m_gripPressLeft{false};
    double m_gripOriginalScale{1.0};
    std::optional<int> m_height;
    QWidget* m_bottomEdge{nullptr};
    QWidget* m_topEdge{nullptr};
    // A pull on the top or bottom edge: where it was pressed, and how the view
    // stood then.
    struct HeightPull {
        QPoint global;
        bool top{false};
        QRect rect;
        std::optional<int> height;
        std::optional<QPoint> dragTopLeft;
    };
    std::optional<HeightPull> m_heightPull;

    // The drag's step to the mouse at `global`, from the view or its picture.
    void dragTo(const QPoint& global);
    // The release, from the view or its picture.
    void endDrag();
    void startDragGhost();
    // The picture goes; the view shows where it was left, if it is still open.
    void endDragGhost();
};

} // namespace NereusSDR
