// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/roundtable/RoundtableFrequencyPeek.cpp  (NereusSDR)
// =================================================================
//
// See RoundtableFrequencyPeek.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-15: Messages lights up in Roundtable/MessagesAlertColor while a
//               message waits (setMessagesUnread, restyleMessages); a change
//               of color in Setup shows on the next refresh. Brian Sutton
//               (W4KZO), AI-assisted via Claude Code / Opus 5.5.
//   2026-12-09: On a canvas it asks for a native window on macOS
//               (stackAboveNativeViews): with AA_DontCreateNativeWidgetSiblings
//               (PR 844) it was drawn under the pan's native spectrum view,
//               which took every click, so it could not be dragged at all.
//               Brian Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.5.
//   2026-12-09: A drag by the head follows the mouse in screen coordinates
//               from the press (dragTo): on Windows the view is a native
//               window, and positions relative to it made it jitter. There, on
//               a canvas, a picture of the view in a window of its own
//               (DragGhost) moves while the head is dragged, and the view
//               shows again where it was left on the release: moving the view
//               itself had the main window present itself again on every step.
//               Brian Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.5.
//   2026-12-08: On a Blank Canvas it lives on the canvas, anchored to its pan:
//               spots, drags and inspectorRect map through anchorOffset, the
//               drag is clamped to the canvas, the spot is kept relative to the
//               pan in Roundtable/InspectorCanvasPos, and it hides and follows
//               with the pan's container. Brian Sutton (W4KZO), AI-assisted via
//               Claude Code / Opus 5.5.
//   2026-12-02: Review fixes: a drag cut short by a close or another button's
//               release no longer lets the next press in the body drag it, and
//               the head's buttons show the plain arrow. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code / Opus 5.5.
//   2026-12-01: Drag by the head to move it; where it was left is kept in
//               Roundtable/InspectorPos and used on every open. A double-click on
//               the head puts it back under the strip. Brian Sutton (W4KZO),
//               AI-assisted via Anthropic Claude Code.
//   2026-11-16: Review fixes: details opened upward line up with their own left
//               edge (setInspectorSpot's upwardAnchorLeft) and paint opaque.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: The details stand by placeRoundtableDetails, over the waterfall
//               under the strip or upward over the spectrum. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-11-04: A fold's list (overlay design D37). J.J. Boyd (KG4VCF), AI-assisted
//               via Anthropic Claude Code.
//   2026-11-04: The one inspector: your own frequency, ⋯, the Viewing line with
//               Back, the foot anchor and the scrolling body. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-11-04: Tune greys when it would write nothing, and with no slice.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-03: original implementation for NereusSDR by J.J. Boyd (KG4VCF),
//               with AI-assisted implementation via Anthropic Claude Code
//               (overlay redesign).
// =================================================================

#include "RoundtableFrequencyPeek.h"

#include "core/AppSettings.h"
#include "gui/NativeOverlay.h"
#include "models/RoundtableModel.h"

#include <QApplication>
#include <QEvent>
#include <QCursor>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QShortcut>
#include <QTimer>
#include <QToolButton>
#include <QWheelEvent>

#include <QPixmap>

#include <algorithm>
#include <functional>
#include <utility>

namespace NereusSDR {

namespace {

constexpr int kActionsAbove = 6;    // .rc-insp .rc__body's gap and .pk-acts margin-top
constexpr int kActionsRule = 1;
constexpr int kActionsBelow = 4;    // .pk-acts padding-top
constexpr int kActionsBottom = 8;   // .rc-insp .rc__body padding and the border
constexpr int kButtonHeight = 26;   // .rc-insp .pk-acts button
constexpr int kButtonGap = 6;       // .pk-acts
constexpr int kBodySide = 9;        // the card's border and side pad
constexpr int kHeadButton = 24;     // .ins-b
constexpr int kHeadButtonGap = 5;   // .ins-head
constexpr int kHeadButtonTop = 9;   // the border, rail and pad, centered on the 26 px head
constexpr int kBackHeight = 22;     // .ins-view button
constexpr int kWheelNotch = 120;
constexpr int kWheelPixelsPerNotch = 40;
const QColor kRuleColor(0x2a, 0x2a, 0x2e);
const QString kPositionKey = QStringLiteral("Roundtable/InspectorPos");
// On a canvas, relative to the pan's top left: it may be left of or above it.
const QString kCanvasPositionKey = QStringLiteral("Roundtable/InspectorCanvasPos");

// A picture of the view, in a window of its own over the main window, that
// moves while the head is dragged. Moving a window like this is the
// compositor's work alone. Moving the view itself, a child window there, had
// the main window draw and present itself again on each step: 15 to 45 ms in
// the bench log of 2026-12-09, against 0.6 ms to paint the view, so the drag
// stepped every few frames of a 120 Hz display.
class DragGhost final : public QWidget {
public:
    DragGhost(QWidget* owner, const QPixmap& picture, std::function<void(QPoint)> moved,
              std::function<void()> released)
        : QWidget(owner, Qt::Tool | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint
                             | Qt::WindowDoesNotAcceptFocus)
        , m_picture(picture)
        , m_moved(std::move(moved))
        , m_released(std::move(released))
    {
        setObjectName(QStringLiteral("roundtablePeekDragGhost"));
        setAttribute(Qt::WA_TranslucentBackground, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setAttribute(Qt::WA_ShowWithoutActivating, true);
        setAttribute(Qt::WA_QuitOnClose, false);
        setFixedSize(picture.deviceIndependentSize().toSize());
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.drawPixmap(0, 0, m_picture);
    }
    void mouseMoveEvent(QMouseEvent* event) override
    {
        event->accept();
        if (event->buttons() & Qt::LeftButton) {
            m_moved(event->globalPosition().toPoint());
        }
    }
    void mouseReleaseEvent(QMouseEvent* event) override
    {
        event->accept();
        if (event->button() == Qt::LeftButton) {
            m_released();
        }
    }

private:
    QPixmap m_picture;
    std::function<void(QPoint)> m_moved;
    std::function<void()> m_released;
};

int actionsHeight()
{
    return kActionsAbove + kActionsRule + kActionsBelow + kButtonHeight + kActionsBottom;
}

// The canvas only if it holds the pan in the same window; the pan otherwise.
QWidget* hostFor(QWidget* anchor, QWidget* surface)
{
    if (surface != nullptr && anchor != nullptr && surface != anchor && surface->isAncestorOf(anchor)) {
        return surface;
    }
    return anchor;
}

} // namespace

RoundtableFrequencyPeek::RoundtableFrequencyPeek(QWidget* parent)
    : RoundtableFrequencyPeek(parent, nullptr)
{
}

RoundtableFrequencyPeek::RoundtableFrequencyPeek(QWidget* anchor, QWidget* surface)
    : QWidget(hostFor(anchor, surface))
    , m_anchor(anchor)
{
    QWidget* parent = parentWidget();
    setObjectName(QStringLiteral("roundtableFrequencyPeek"));
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAutoFillBackground(false);
    // Clicking it, or its buttons, leaves the keyboard with the band.
    setFocusPolicy(Qt::NoFocus);
    setCursor(Qt::ArrowCursor);
    setMouseTracking(true);
    // On a canvas it is a sibling of the pans, not a child: on macOS only a
    // widget that asks is native, and anything else is drawn under the
    // spectrum's native view, which takes its clicks. On a pan it is already
    // inside that view.
    if (isFree()) {
        stackAboveNativeViews(this);
    }
    hide();

    const QString buttons = QStringLiteral(
        "QPushButton { background: #1b1b1f; border: 1px solid #3d3d41; border-radius: 4px; color: #dcdce1;"
        " font-size: 11px; font-weight: 600; padding: 0 8px; }"
        "QPushButton:hover:enabled { background: #26262b; }"
        "QPushButton:disabled { color: #6c6c72; border-color: #2c2c31; }");
    m_tune = new QPushButton(this);
    m_tune->setObjectName(QStringLiteral("roundtablePeekTune"));
    m_tune->setFocusPolicy(Qt::NoFocus);
    m_tune->setStyleSheet(buttons + QStringLiteral(
        "QPushButton:enabled { background: #2f5f92; border-color: #5e8db8; color: #ffffff; }"
        "QPushButton:hover:enabled { background: #3a6ea6; }"
        "QPushButton:disabled { background: #1f3247; border-color: #34506b; color: #7f8d9b; }"));
    connect(m_tune, &QPushButton::clicked, this, [this]() {
        if (m_tune->isEnabled()) {
            emit tuneRequested(m_view.card.hz);
        }
    });
    m_messages = new QPushButton(QStringLiteral("Messages"), this);
    m_messages->setObjectName(QStringLiteral("roundtablePeekMessages"));
    m_messages->setFocusPolicy(Qt::NoFocus);
    m_messages->setCheckable(true);
    m_messages->setToolTip(QStringLiteral("Messages"));
    m_messages->setStyleSheet(buttons + QStringLiteral(
        "QPushButton:checked { background: #2f5f92; border-color: #5e8db8; color: #ffffff; }"));
    connect(m_messages, &QPushButton::clicked, this, [this]() {
        // The click flips the check on its own. The window decides whether it is open.
        m_messages->setChecked(m_messagesOpen);
        // Pressed: what waited has been seen.
        setMessagesUnread(false);
        emit messagesRequested(m_view.card.hz);
    });
    m_close = new QToolButton(this);
    m_close->setObjectName(QStringLiteral("roundtablePeekClose"));
    m_close->setFocusPolicy(Qt::NoFocus);
    m_close->setText(QString(QChar(0x00d7)));
    m_close->setAccessibleName(QStringLiteral("Close"));
    m_close->setToolTip(QStringLiteral("Close"));
    const QString headButton = QStringLiteral(
        "QToolButton { background: transparent; border: none; border-radius: 4px; color: #a6a6ac; font-size: 15px; padding: 0; }"
        "QToolButton:hover { background: #26262b; color: #ffffff; }");
    m_close->setStyleSheet(headButton);
    connect(m_close, &QToolButton::clicked, this, &RoundtableFrequencyPeek::closePeek);
    // The head drags; its buttons are for clicking.
    m_close->setCursor(Qt::ArrowCursor);
    m_more = new QToolButton(this);
    m_more->setObjectName(QStringLiteral("roundtablePeekMore"));
    m_more->setFocusPolicy(Qt::NoFocus);
    m_more->setText(QString(QChar(0x22ef)));
    m_more->setAccessibleName(QStringLiteral("More"));
    m_more->setToolTip(QStringLiteral("More"));
    m_more->setStyleSheet(headButton);
    m_more->setCursor(Qt::ArrowCursor);
    connect(m_more, &QToolButton::clicked, this, [this]() {
        emit moreRequested(m_more->mapToGlobal(QPoint(0, m_more->height())));
    });
    m_back = new QPushButton(roundtableViewBackText(), this);
    m_back->setObjectName(QStringLiteral("roundtablePeekBack"));
    m_back->setFocusPolicy(Qt::NoFocus);
    m_back->setStyleSheet(QStringLiteral(
        "QPushButton { background: #1e3d5f; border: 1px solid #5e8db8; border-radius: 4px; color: #eef3f8;"
        " font-size: 11px; font-weight: 600; padding: 0 7px; }"
        "QPushButton:hover:enabled { background: #28517b; }"
        "QPushButton:disabled { background: #1b2733; border-color: #34506b; color: #7f8d9b; }"));
    connect(m_back, &QPushButton::clicked, this, &RoundtableFrequencyPeek::backRequested);

    // Escape needs no focus: only while this is visible, in its own window. A
    // shortcut's context checks the widget's visibility, so it costs nothing
    // while closed.
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    escape->setContext(Qt::WindowShortcut);
    connect(escape, &QShortcut::activated, this, &RoundtableFrequencyPeek::closePeek);

    if (parent != nullptr) {
        parent->installEventFilter(this);
    }
    if (isFree()) {
        watchAnchorChain();
        // Its pan gone, so is the view: it does not stay on the canvas alone.
        connect(m_anchor, &QObject::destroyed, this, [this]() {
            closePeek();
            deleteLater();
        });
    }

    // Where the user last left it, on any pan and across restarts.
    // Saved as "x,y": AppSettings keeps strings. On a pan the spot is never left
    // of or above it; on a canvas it may be.
    const QStringList saved = AppSettings::instance().value(positionKey()).toString().split(QLatin1Char(','));
    if (saved.size() == 2) {
        bool xOk = false;
        bool yOk = false;
        const int x = saved.at(0).trimmed().toInt(&xOk);
        const int y = saved.at(1).trimmed().toInt(&yOk);
        if (xOk && yOk && (isFree() || (x >= 0 && y >= 0))) {
            m_dragTopLeft = QPoint(x, y);
        }
    }
}

void RoundtableFrequencyPeek::setMessagesOpen(bool open)
{
    m_messagesOpen = open;
    m_messages->setChecked(open);
    if (!m_messagesUnread) {
        m_messages->setToolTip(open ? QStringLiteral("Close messages") : QStringLiteral("Messages"));
    }
}

QColor RoundtableFrequencyPeek::messagesAlertColor()
{
    const QColor saved = QColor::fromString(
        AppSettings::instance().value(QLatin1String(kMessagesAlertColorKey)).toString());
    return saved.isValid() ? saved : QColor::fromString(QLatin1String(kDefaultMessagesAlertColor));
}

void RoundtableFrequencyPeek::restyleMessages()
{
    QString base = m_messages->property("roundtableBaseStyle").toString();
    if (base.isEmpty()) {
        base = m_messages->styleSheet();
        m_messages->setProperty("roundtableBaseStyle", base);
    }
    QString lit;
    if (m_messagesUnread) {
        m_alertColor = messagesAlertColor();
        // Dark words on a light color, white on a dark one.
        const QString words = m_alertColor.lightnessF() > 0.55 ? QStringLiteral("#111114") : QStringLiteral("#ffffff");
        lit = QStringLiteral("QPushButton, QPushButton:checked { background: %1; border-color: %2; color: %3; }"
                             "QPushButton:hover:enabled { background: %4; }")
                  .arg(m_alertColor.name(), m_alertColor.lighter(130).name(), words,
                       m_alertColor.lighter(115).name());
    }
    m_messages->setStyleSheet(base + lit);
}

void RoundtableFrequencyPeek::setMessagesUnread(bool unread)
{
    if (unread == m_messagesUnread) {
        return;
    }
    m_messagesUnread = unread;
    m_messages->setProperty("roundtableUnread", unread);
    m_messages->setToolTip(unread ? QStringLiteral("New messages")
                                  : (m_messagesOpen ? QStringLiteral("Close messages") : QStringLiteral("Messages")));
    restyleMessages();
}

QString RoundtableFrequencyPeek::positionKey() const
{
    return isFree() ? kCanvasPositionKey : kPositionKey;
}

QPoint RoundtableFrequencyPeek::anchorOffset() const
{
    const QWidget* host = parentWidget();
    if (!isFree() || host == nullptr || !host->isAncestorOf(m_anchor)) {
        return {};
    }
    return m_anchor->mapTo(host, QPoint(0, 0));
}

QRect RoundtableFrequencyPeek::inspectorRect() const
{
    return m_open ? geometry().translated(-anchorOffset()) : QRect();
}

void RoundtableFrequencyPeek::watchAnchorChain()
{
    for (const QPointer<QWidget>& w : std::as_const(m_watched)) {
        if (w) {
            w->removeEventFilter(this);
        }
    }
    m_watched.clear();
    if (!isFree()) {
        return;
    }
    // The pan moves on the canvas when its container does: every widget between.
    for (QWidget* w = m_anchor; w != nullptr && w != parentWidget(); w = w->parentWidget()) {
        w->installEventFilter(this);
        m_watched.append(w);
        if (w->isWindow()) {
            break;
        }
    }
}

void RoundtableFrequencyPeek::refit()
{
    if (m_listing) {
        fitList();
    } else {
        fitToContents();
    }
}

void RoundtableFrequencyPeek::keepOnTop()
{
    const QWidget* host = parentWidget();
    if (m_open && isVisible() && host != nullptr && !host->children().isEmpty()
        && host->children().constLast() != this) {
        raise();
    }
}

RoundtableFrequencyPeek::~RoundtableFrequencyPeek()
{
    // The picture belongs to the main window, not to this view.
    delete m_ghost.data();
}

void RoundtableFrequencyPeek::showFor(quint64 hz, const QString& family)
{
    open(hz, family, false);
}

void RoundtableFrequencyPeek::showOwn(quint64 hz, const QString& family)
{
    open(hz, family, true);
}

void RoundtableFrequencyPeek::setInspectorSpot(const QRect& below, const QRect& above, int anchorLeft,
                                               std::optional<int> upwardAnchorLeft)
{
    if (below == m_spotBelow && above == m_spotAbove && anchorLeft == m_spotAnchorLeft
        && upwardAnchorLeft == m_spotUpwardAnchorLeft) {
        return;
    }
    m_spotBelow = below;
    m_spotAbove = above;
    m_spotAnchorLeft = anchorLeft;
    m_spotUpwardAnchorLeft = upwardAnchorLeft;
    if (m_open) {
        refit();
    }
}

void RoundtableFrequencyPeek::showFold(const QVector<RoundtableFoldRow>& rows)
{
    if (!m_listing) {
        m_scroll = 0;
    }
    m_listing = true;
    m_rows = rows;
    m_hoverRow = -1;
    m_view.card = RoundtableCardModel{};
    m_open = true;
    setMessagesUnread(false);
    m_tune->hide();
    m_messages->hide();
    m_more->hide();
    m_back->hide();
    fitList();
    // On a canvas it shows only while its pan does (a closed container hides both).
    // Mid-drag its picture stands in for it until the release.
    setVisible(!m_ghost && (!isFree() || m_anchor->isVisible()));
    raise();
    update();
}

void RoundtableFrequencyPeek::setFoldRows(const QVector<RoundtableFoldRow>& rows)
{
    if (!showsFold() || rows == m_rows) {
        return;
    }
    const bool sameSize = rows.size() == m_rows.size();
    m_rows = rows;
    if (!sameSize) {
        fitList();
    }
    update();
}

void RoundtableFrequencyPeek::open(quint64 hz, const QString& family, bool mine)
{
    if (!m_open || m_listing || m_view.card.hz != hz || m_view.family != family || m_view.mine != mine) {
        m_panPeak = RoundtablePeakTracker();
        m_scroll = 0;
        // Another frequency's chat: what waited in the last one is not here.
        setMessagesUnread(false);
    }
    m_listing = false;
    m_rows.clear();
    m_hoverRow = -1;
    m_tune->show();
    m_messages->show();
    m_more->show();
    m_view.mine = mine;
    m_view.card = RoundtableCardModel{};
    m_view.card.hz = hz;
    m_view.family = family;
    m_view.panDbm.reset();
    m_view.format = AppSettings::instance()
                        .value(QStringLiteral("Roundtable/SignalFormat"), QStringLiteral("dBm"))
                        .toString();
    m_open = true;
    updateTuneButton();
    fitToContents();
    // Mid-drag its picture stands in for it until the release.
    setVisible(!m_ghost && (!isFree() || m_anchor->isVisible()));
    raise();
    update();
}

void RoundtableFrequencyPeek::setSlice(quint64 hz, const QString& family, const QString& name)
{
    m_view.sliceHz = hz;
    m_view.sliceFamily = family;
    m_view.sliceName = name;
    updateTuneButton();
}

void RoundtableFrequencyPeek::setPathPreferences(bool miles, bool bearing)
{
    m_view.miles = miles;
    m_view.bearing = bearing;
}

void RoundtableFrequencyPeek::refresh(const RoundtableCardModel& model, std::optional<double> panDbm, bool keyed, bool connected)
{
    if (!m_open || m_listing) {
        return;
    }
    // A color chosen in Setup while it is lit shows now.
    if (m_messagesUnread && messagesAlertColor() != m_alertColor) {
        restyleMessages();
    }
    // Values redraw in place; only structure takes the walk that sizes the view.
    const bool sameShape = roundtableCardSameStructure(model, m_view.card)
        && (m_view.mine || panDbm.has_value() == m_view.panDbm.has_value());
    const QString previousFormat = m_view.format;
    m_view.card = model;
    m_view.panDbm = panDbm;
    if (panDbm) {
        m_view.panPeakDbm = m_panPeak.update(QStringLiteral("pan"), QStringLiteral("pan"), 1, *panDbm,
                                             RoundtableModel::nowMs());
    }
    m_view.format = AppSettings::instance()
                        .value(QStringLiteral("Roundtable/SignalFormat"), QStringLiteral("dBm"))
                        .toString();
    m_keyed = keyed;
    m_connected = connected;
    updateTuneButton();
    if (!sameShape || previousFormat != m_view.format) {
        fitToContents();
    }
    // The pan raises its mouse overlay on a resize; on a canvas, a container
    // clicked is raised over it.
    keepOnTop();
    update();
}

void RoundtableFrequencyPeek::closePeek()
{
    if (!m_open) {
        return;
    }
    m_open = false;
    m_listing = false;
    m_rows.clear();
    setMessagesUnread(false);
    // A drag cut short here is over; the release never comes to this widget.
    m_pressOffset.reset();
    m_dragging = false;
    endDragGhost();
    hide();
    emit closed();
}

void RoundtableFrequencyPeek::updateTuneButton()
{
    // With no slice this window controls, Tune stays in view and greyed.
    const bool noSlice = m_view.sliceName.isEmpty();
    m_tune->setText(noSlice ? QStringLiteral("Tune slice here") : QStringLiteral("Tune slice %1 here").arg(m_view.sliceName));
    const bool alreadyThere = m_view.mine
        || roundtableTuneWritesNothing(static_cast<qint64>(m_view.card.hz), m_view.family,
                                       static_cast<qint64>(m_view.sliceHz), m_view.sliceFamily);
    m_tune->setEnabled(!m_keyed && m_connected && !noSlice && !alreadyThere);
    QString reason;
    if (!noSlice && alreadyThere) {
        reason = QStringLiteral("Slice %1 is already here").arg(m_view.sliceName);
    } else if (!noSlice && !m_connected) {
        reason = QStringLiteral("No radio connected");
    } else if (!noSlice && m_keyed) {
        reason = QStringLiteral("Not while you transmit");
    }
    m_tune->setToolTip(reason);
    // Back has nowhere to go without a slice.
    m_back->setEnabled(!noSlice);
}

int RoundtableFrequencyPeek::headHeight() const
{
    return m_listing ? roundtableFoldListBodyTop() : m_layout.head;
}

QRect RoundtableFrequencyPeek::dragged(const QRect& wanted) const
{
    if (!m_dragTopLeft) {
        return wanted;
    }
    QRect rect(anchorOffset() + *m_dragTopLeft, wanted.size());
    // Kept wholly on the pan, or on a canvas wholly on the canvas, whatever its size now.
    if (const QWidget* host = parentWidget()) {
        const QRect area = host->rect();
        rect.moveLeft(std::clamp(rect.left(), 0, std::max(0, area.width() - rect.width())));
        rect.moveTop(std::clamp(rect.top(), 0, std::max(0, area.height() - rect.height())));
    }
    return rect;
}

void RoundtableFrequencyPeek::resetDragPosition()
{
    if (!m_dragTopLeft) {
        return;
    }
    m_dragTopLeft.reset();
    AppSettings::instance().remove(positionKey());
    if (m_open) {
        refit();
        update();
    }
    emit moved();
}

int RoundtableFrequencyPeek::maxScrollForTest() const
{
    if (m_listing) {
        return std::max(0, roundtableFoldListHeight(static_cast<int>(m_rows.size())) - roundtableFoldListBodyTop()
                               - m_bodyHeight);
    }
    return std::max(0, m_layout.body() - m_bodyHeight);
}

RoundtableDetailsPlacement RoundtableFrequencyPeek::placeFor(int height) const
{
    // Until told the spot, the whole pan is the room below, centered. The spot is
    // the pan's; on a canvas it moves with where the pan stands there.
    const QPoint offset = anchorOffset();
    const QWidget* pan = m_anchor != nullptr ? m_anchor.data() : parentWidget();
    if (m_spotBelow.isEmpty() && m_spotAbove.isEmpty() && pan != nullptr) {
        const QRect room = pan->rect().translated(offset);
        return placeRoundtableDetails(room, QRect(), room.center().x() - kWidth / 2, height);
    }
    const auto moved = [&offset](const QRect& area) { return area.isEmpty() ? area : area.translated(offset); };
    std::optional<int> upwardLeft = m_spotUpwardAnchorLeft;
    if (upwardLeft) {
        *upwardLeft += offset.x();
    }
    return placeRoundtableDetails(moved(m_spotBelow), moved(m_spotAbove), m_spotAnchorLeft + offset.x(), height,
                                  upwardLeft);
}

void RoundtableFrequencyPeek::fitList()
{
    ++m_fits;
    const RoundtableDetailsPlacement placed = placeFor(roundtableFoldListHeight(static_cast<int>(m_rows.size())));
    const QRect wanted = dragged(placed.rect);
    m_upward = placed.upward;
    m_bodyHeight = std::max(0, wanted.height() - roundtableFoldListBodyTop());
    m_scroll = std::clamp(m_scroll, 0, maxScrollForTest());
    if (geometry() != wanted) {
        setGeometry(wanted);
    }
    placeHeadButtons(wanted);
}

void RoundtableFrequencyPeek::placeHeadButtons(const QRect& wanted)
{
    const int closeLeft = wanted.width() - kBodySide - kHeadButton;
    m_close->setGeometry(closeLeft, kHeadButtonTop, kHeadButton, kHeadButton);
    m_more->setGeometry(closeLeft - kHeadButtonGap - kHeadButton, kHeadButtonTop, kHeadButton, kHeadButton);
}

void RoundtableFrequencyPeek::setHoverRow(int row)
{
    if (row != m_hoverRow) {
        m_hoverRow = row;
        update();
    }
}

void RoundtableFrequencyPeek::fitToContents()
{
    ++m_fits;
    const int measureWidth = kWidth;

    // Everyone not keyed folds first; what still does not fit scrolls (D19). The
    // room is what the details' spot leaves, under the strip or over the spectrum.
    m_fold = false;
    m_layout = roundtableViewLayout(m_view, measureWidth, false, this);
    RoundtableDetailsPlacement placed = placeFor(m_layout.total + actionsHeight());
    if (placed.rect.height() < m_layout.total + actionsHeight()) {
        m_fold = true;
        m_layout = roundtableViewLayout(m_view, measureWidth, true, this);
        placed = placeFor(m_layout.total + actionsHeight());
    }
    const QRect wanted = dragged(placed.rect);
    m_upward = placed.upward;
    m_bodyHeight = std::max(0, wanted.height() - m_layout.head - actionsHeight());
    m_scroll = std::clamp(m_scroll, 0, maxScrollForTest());

    if (geometry() != wanted) {
        setGeometry(wanted);
    }

    // Tune and Messages stand at the bottom whatever the body does, side by side.
    const int inner = wanted.width() - 2 * kBodySide;
    const int buttonTop = wanted.height() - kActionsBottom - kButtonHeight;
    const int tuneWidth = std::max(0, inner - kButtonGap) / 2;
    m_tune->setGeometry(kBodySide, buttonTop, tuneWidth, kButtonHeight);
    m_messages->setGeometry(kBodySide + tuneWidth + kButtonGap, buttonTop, inner - tuneWidth - kButtonGap, kButtonHeight);
    placeHeadButtons(wanted);
    m_back->setVisible(!m_view.mine);
    if (m_layout.viewingTop >= 0) {
        m_back->setGeometry(wanted.width() - kBodySide - m_layout.backWidth, m_layout.viewingTop, m_layout.backWidth, kBackHeight);
    }
}

void RoundtableFrequencyPeek::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    // Over the spectrum a flag may stand under them: nothing shows through.
    if (m_upward || m_dragTopLeft) {
        paintRoundtableDetailsBacking(painter, rect());
    }
    if (m_listing) {
        paintRoundtableFoldList(painter, m_rows, rect(), m_hoverRow, m_scroll);
        return;
    }
    paintRoundtableView(painter, m_view, rect(), m_fold, m_scroll, m_bodyHeight);
    const int ruleY = height() - actionsHeight() + kActionsAbove;
    painter.fillRect(QRect(kBodySide, ruleY, width() - 2 * kBodySide, kActionsRule), kRuleColor);
}

// Nothing inside the view reaches the band underneath: a click here never tunes.
void RoundtableFrequencyPeek::mousePressEvent(QMouseEvent* event)
{
    event->accept();
    // Whatever a press began before is over, even if its release never came.
    m_pressOffset.reset();
    m_dragging = false;
    endDragGhost();
    // The head is the handle; its buttons take their own clicks first.
    if (event->button() == Qt::LeftButton && event->position().toPoint().y() < headHeight()) {
        m_pressOffset = event->position().toPoint();
        m_pressGlobal = event->globalPosition().toPoint();
        m_pressTopLeft = geometry().topLeft();
        m_dragging = false;
        setCursor(Qt::ClosedHandCursor);
    }
}

void RoundtableFrequencyPeek::mouseReleaseEvent(QMouseEvent* event)
{
    event->accept();
    if (m_pressOffset && event->button() == Qt::LeftButton) {
        endDrag();
        return;
    }
    if (m_listing && event->button() == Qt::LeftButton) {
        const int row = roundtableFoldListRowAt(event->position().toPoint(), rect(), static_cast<int>(m_rows.size()), m_scroll);
        if (row >= 0) {
            emit foldRowClicked(m_rows.at(row).roomId);
        }
    }
}

// In screen coordinates from the press: on Windows the view is a native
// window, and a move still queued when it moved is relative to where it was,
// so following positions relative to the view made it jump back and forth.
void RoundtableFrequencyPeek::dragTo(const QPoint& global)
{
    if (!m_pressOffset) {
        return;
    }
    const QPoint offset = anchorOffset();
    m_dragTopLeft = m_pressTopLeft + (global - m_pressGlobal) - offset;
    const QRect rect = dragged(geometry());
    m_dragTopLeft = rect.topLeft() - offset;
    if (rect.topLeft() != geometry().topLeft()) {
        // Hidden behind its picture, the view moves with nothing drawn.
        move(rect.topLeft());
    }
    if (m_ghost) {
        if (const QWidget* host = parentWidget()) {
            m_ghost->move(host->mapToGlobal(rect.topLeft()));
        }
        return;
    }
    update();
}

void RoundtableFrequencyPeek::endDrag()
{
    if (!m_pressOffset) {
        return;
    }
    const bool wasDragging = m_dragging;
    m_pressOffset.reset();
    m_dragging = false;
    endDragGhost();
    setCursor(mapFromGlobal(QCursor::pos()).y() < headHeight() ? Qt::OpenHandCursor : Qt::ArrowCursor);
    if (wasDragging && m_dragTopLeft) {
        AppSettings::instance().setValue(
            positionKey(), QStringLiteral("%1,%2").arg(m_dragTopLeft->x()).arg(m_dragTopLeft->y()));
        emit moved();
    }
}

void RoundtableFrequencyPeek::startDragGhost()
{
#if defined(Q_OS_WIN)
    // Only a view on a canvas is a window of its own over the pans there.
    if (m_ghost || !isFree() || !isVisible() || internalWinId() == 0) {
        return;
    }
    auto* ghost = new DragGhost(window(), grab(), [this](QPoint global) { dragTo(global); }, [this]() { endDrag(); });
    ghost->move(mapToGlobal(QPoint(0, 0)));
    ghost->show();
    ghost->raise();
    // The mouse goes with the picture before the view hides under it.
    ghost->grabMouse(Qt::ClosedHandCursor);
    m_ghost = ghost;
    hide();
#endif
}

void RoundtableFrequencyPeek::endDragGhost()
{
    if (!m_ghost) {
        return;
    }
    QWidget* ghost = m_ghost;
    m_ghost = nullptr;
    ghost->releaseMouse();
    if (m_open && (!isFree() || (m_anchor && m_anchor->isVisible()))) {
        show();
        raise();
    }
    // After the view is back: no frame with neither.
    ghost->hide();
    ghost->deleteLater();
}

void RoundtableFrequencyPeek::mouseDoubleClickEvent(QMouseEvent* event)
{
    event->accept();
    // A double-click on the head sends it back under the strip.
    if (event->button() == Qt::LeftButton && event->position().toPoint().y() < headHeight()) {
        resetDragPosition();
    }
}

void RoundtableFrequencyPeek::mouseMoveEvent(QMouseEvent* event)
{
    event->accept();
    const QPoint pos = event->position().toPoint();
    if (m_pressOffset && (event->buttons() & Qt::LeftButton)) {
        const QPoint global = event->globalPosition().toPoint();
        if (!m_dragging && (global - m_pressGlobal).manhattanLength() < QApplication::startDragDistance()) {
            return;
        }
        if (!m_dragging) {
            m_dragging = true;
            startDragGhost();
        }
        dragTo(global);
        return;
    }
    setCursor(pos.y() < headHeight() ? Qt::OpenHandCursor : Qt::ArrowCursor);
    if (m_listing) {
        setHoverRow(roundtableFoldListRowAt(event->position().toPoint(), rect(), static_cast<int>(m_rows.size()), m_scroll));
    }
}

void RoundtableFrequencyPeek::leaveEvent(QEvent* event)
{
    setHoverRow(-1);
    QWidget::leaveEvent(event);
}

// The wheel moves the body and stops here, at either end and over the buttons too.
void RoundtableFrequencyPeek::wheelEvent(QWheelEvent* event)
{
    const int pixels = event->pixelDelta().y();
    const int delta = pixels != 0 ? pixels : event->angleDelta().y() * kWheelPixelsPerNotch / kWheelNotch;
    const int scrolled = std::clamp(m_scroll - delta, 0, maxScrollForTest());
    if (scrolled != m_scroll) {
        m_scroll = scrolled;
        update();
    }
    event->accept();
}

bool RoundtableFrequencyPeek::eventFilter(QObject* watched, QEvent* event)
{
    if (isFree() && watched != parentWidget()) {
        switch (event->type()) {
        case QEvent::Move:
        case QEvent::Resize:
            // The pan's container moved or was resized on the canvas: an
            // undragged view stays under its strip, a dragged one at its spot.
            if (m_open) {
                refit();
            }
            break;
        case QEvent::Hide:
            if (watched == m_anchor && m_open) {
                // A drag under way ends here; its picture goes with the view.
                if (m_ghost) {
                    m_pressOffset.reset();
                    m_dragging = false;
                    endDragGhost();
                }
                hide();
            }
            break;
        case QEvent::Show:
            if (watched == m_anchor && m_open && !m_ghost) {
                refit();
                show();
                raise();
            }
            break;
        case QEvent::ParentChange:
            // Another chain to the canvas, or none: watch the new one and ask.
            watchAnchorChain();
            if (m_open) {
                refit();
            }
            emit hostChanged();
            break;
        default:
            break;
        }
        return QWidget::eventFilter(watched, event);
    }
    if (isFree() && watched == parentWidget() && event->type() == QEvent::ChildAdded && m_open) {
        // Something new on the canvas stands over it until it is raised again.
        QTimer::singleShot(0, this, &RoundtableFrequencyPeek::keepOnTop);
    }
    if (watched == parentWidget() && event->type() == QEvent::Resize && m_open) {
        refit();
        // After the pan's own resize, which raises its mouse overlay.
        QTimer::singleShot(0, this, [this]() {
            if (m_open) {
                raise();
            }
        });
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace NereusSDR
