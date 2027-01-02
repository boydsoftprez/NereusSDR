// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/roundtable/RoundtableFrequencyPeek.cpp  (NereusSDR)
// =================================================================
//
// See RoundtableFrequencyPeek.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31: The action button switches your slice to the talker's digital
//               voice mode when it would not hear them (setVoiceSwitch). J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-12-27 - dragMoved, while it is dragged.
//                 J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-22: Its bottom and top edges set its height (HeightEdge,
//               heightMoved, withChosenHeight), saved in
//               Roundtable/InspectorHeight, under the workspace's id when there
//               is one. Brian Sutton (W4KZO), AI-assisted via
//               Claude Code / Opus 5.6.
//   2026-12-16 - Integrate Roundtable chat, zoom and unread alerts with Live Desk.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13: Fit without overwriting preferred zoom, keep the resize
//               grip clear of actions and anchor drag calculations at press.
//               J.J. Boyd (KG4VCF), AI-assisted via Codex.
//   2026-12-13: The grip in the corner zooms it (setScale): it is laid out at
//               1x and drawn through the painter's scale, its buttons sized and
//               worded at the scale, and placed, hit and scrolled in 1x units.
//               Saved in Roundtable/InspectorScale, under the workspace's
//               id when there is one (setScaleWorkspace), so each workspace
//               keeps its own size. Brian Sutton (W4KZO), AI-assisted via
//               Claude Code / Opus 5.5.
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
#include <cmath>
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
constexpr double kSwitchShare = 1.7 / 2.7;  // the action's share of the row on a digital voice frequency
constexpr int kButtonFont = 11;
constexpr int kButtonPad = 8;       // .rc-insp .pk-acts button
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
constexpr int kGripSize = 14;        // the corner grip, at 1x
const QColor kGripColor(0x6c, 0x6c, 0x72);
const QColor kGripHoverColor(0xa6, 0xa6, 0xac);
constexpr int kHeightEdge = 6;       // the top and bottom edges that set the height, at 1x
constexpr int kHeightBarWidth = 26;  // the short bar that marks the edge
constexpr int kHeightBarThick = 2;
constexpr int kReadableBody = 36;    // the section label and one person above the fade

// The buttons' look at a scale: their words and padding zoom, borders stay 1 px.
QString pushStyle(double scale, int fontPx, int padPx)
{
    return QStringLiteral("QPushButton { font-size: %1px; padding: 0 %2px; border-radius: %3px; }")
        .arg(std::max(1, static_cast<int>(std::lround(fontPx * scale))))
        .arg(std::max(0, static_cast<int>(std::lround(padPx * scale))))
        .arg(std::max(1, static_cast<int>(std::lround(4 * scale))));
}

// The corner grip: three short diagonals. A press here resizes the view, the
// mouse followed in screen coordinates as the drag by the head is.
class ResizeGrip final : public QWidget {
public:
    ResizeGrip(QWidget* parent, std::function<void(QPoint)> pressed, std::function<void(QPoint)> moved,
               std::function<void()> released, std::function<void()> reset)
        : QWidget(parent)
        , m_pressed(std::move(pressed))
        , m_moved(std::move(moved))
        , m_released(std::move(released))
        , m_reset(std::move(reset))
    {
        setObjectName(QStringLiteral("roundtablePeekGrip"));
        setFocusPolicy(Qt::NoFocus);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setCursor(Qt::SizeFDiagCursor);
        setToolTip(QStringLiteral("Drag to resize, double-click for the usual size"));
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        if (cursor().shape() == Qt::SizeBDiagCursor) {
            painter.translate(width(), 0);
            painter.scale(-1, 1);
        }
        QPen pen(kGripColor);
        pen.setWidthF(std::max(1.0, width() / static_cast<double>(kGripSize)));
        pen.setCapStyle(Qt::RoundCap);
        painter.setPen(pen);
        const double w = width();
        const double h = height();
        const double inset = w * 0.22;
        for (const double f : {0.25, 0.5, 0.75}) {
            painter.drawLine(QPointF(w - inset, h - inset - (w - 2 * inset) * f),
                             QPointF(w - inset - (w - 2 * inset) * f, h - inset));
        }
    }
    void mousePressEvent(QMouseEvent* event) override
    {
        event->accept();
        if (event->button() == Qt::LeftButton) {
            m_pressed(event->globalPosition().toPoint());
        }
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
    void mouseDoubleClickEvent(QMouseEvent* event) override
    {
        event->accept();
        if (event->button() == Qt::LeftButton) {
            m_reset();
        }
    }

private:
    std::function<void(QPoint)> m_pressed;
    std::function<void(QPoint)> m_moved;
    std::function<void()> m_released;
    std::function<void()> m_reset;
};

// The top or bottom edge: a pull here changes only the view's height. The
// bottom one always shows its bar, the top one while the mouse is on it.
class HeightEdge final : public QWidget {
public:
    HeightEdge(QWidget* parent, bool top, std::function<void(QPoint)> pressed, std::function<void(QPoint)> moved,
               std::function<void()> released, std::function<void()> reset)
        : QWidget(parent)
        , m_top(top)
        , m_pressed(std::move(pressed))
        , m_moved(std::move(moved))
        , m_released(std::move(released))
        , m_reset(std::move(reset))
    {
        setObjectName(top ? QStringLiteral("roundtablePeekTopEdge") : QStringLiteral("roundtablePeekBottomEdge"));
        setFocusPolicy(Qt::NoFocus);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setCursor(Qt::SizeVerCursor);
        setToolTip(QStringLiteral("Drag to change the height, double-click to fit the list"));
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        if (m_top && !m_hover) {
            return;
        }
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_hover ? kGripHoverColor : kGripColor);
        const double zoom = height() / static_cast<double>(kHeightEdge);
        const double w = std::min<double>(width(), kHeightBarWidth * zoom);
        const double h = kHeightBarThick * zoom;
        painter.drawRoundedRect(QRectF((width() - w) / 2.0, (height() - h) / 2.0, w, h), h / 2.0, h / 2.0);
    }
    void enterEvent(QEnterEvent*) override
    {
        m_hover = true;
        update();
    }
    void leaveEvent(QEvent*) override
    {
        m_hover = false;
        update();
    }
    void mousePressEvent(QMouseEvent* event) override
    {
        event->accept();
        if (event->button() == Qt::LeftButton) {
            m_pressed(event->globalPosition().toPoint());
        }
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
    void mouseDoubleClickEvent(QMouseEvent* event) override
    {
        event->accept();
        if (event->button() == Qt::LeftButton) {
            m_reset();
        }
    }

private:
    bool m_top;
    bool m_hover{false};
    std::function<void(QPoint)> m_pressed;
    std::function<void(QPoint)> m_moved;
    std::function<void()> m_released;
    std::function<void()> m_reset;
};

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
        if (m_tune->isEnabled() && m_switch.shown) {
            emit switchRequested(m_switch.target, m_switch.hz);
        } else if (m_tune->isEnabled()) {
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
    m_grip = new ResizeGrip(
        this, [this](QPoint global) { gripPressed(global); }, [this](QPoint global) { gripMoved(global); },
        [this]() { gripReleased(); }, [this]() { setScale(1.0); });
    const auto heightEdge = [this](bool top) {
        return new HeightEdge(
            this, top, [this, top](QPoint global) { heightPressed(global, top); },
            [this](QPoint global) { heightMoved(global); }, [this]() { heightReleased(); },
            [this]() { setChosenHeight(std::nullopt); });
    };
    m_bottomEdge = heightEdge(false);
    m_topEdge = heightEdge(true);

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
    m_scale = savedScale();
    m_preferredScale = m_scale;
    m_height = savedHeight();
    applyScaleToChildren();
}

// How big it is drawn, pan and canvas alike: "1.25". With workspaces, one
// for each: Roundtable/InspectorScale/<workspace id>.
QString RoundtableFrequencyPeek::scaleKey() const
{
    return RoundtableInspectorScale::key(m_scaleWorkspace);
}

double RoundtableFrequencyPeek::savedScale() const
{
    bool ok = false;
    const double saved = AppSettings::instance().value(scaleKey()).toString().toDouble(&ok);
    return ok && std::isfinite(saved) ? std::clamp(saved, kMinScale, kMaxScale) : 1.0;
}

void RoundtableFrequencyPeek::setScaleWorkspace(const QString& workspaceId)
{
    if (workspaceId == m_scaleWorkspace) {
        return;
    }
    // A resize under way belongs to the workspace it began in.
    m_gripPressGlobal.reset();
    m_heightPull.reset();
    m_scaleWorkspace = workspaceId;
    const std::optional<int> height = savedHeight();
    const bool heightChanged = height != m_height;
    m_height = height;
    const double scale = savedScale();
    if (std::abs(scale - m_preferredScale) > 1e-6) {
        showScale(scale);
    } else if (heightChanged) {
        showHeight();
    }
}

std::optional<int> RoundtableFrequencyPeek::savedHeight() const
{
    bool ok = false;
    const int saved = AppSettings::instance()
                          .value(RoundtableInspectorScale::heightKey(m_scaleWorkspace)).toString().toInt(&ok);
    if (!ok || saved < RoundtableInspectorScale::kMinimumHeight || saved > RoundtableInspectorScale::kMaximumHeight) {
        return std::nullopt;
    }
    return saved;
}

void RoundtableFrequencyPeek::saveHeight() const
{
    const QString key = RoundtableInspectorScale::heightKey(m_scaleWorkspace);
    if (m_height) {
        AppSettings::instance().setValue(key, QString::number(*m_height));
    } else {
        AppSettings::instance().remove(key);
    }
}

void RoundtableFrequencyPeek::showHeight()
{
    if (m_open) {
        refit();
        update();
    }
    emit resized();
    emit moved();
}

void RoundtableFrequencyPeek::setChosenHeight(std::optional<int> logicalHeight)
{
    if (logicalHeight) {
        logicalHeight = std::clamp(*logicalHeight, RoundtableInspectorScale::kMinimumHeight,
                                   RoundtableInspectorScale::kMaximumHeight);
    }
    m_heightPull.reset();
    if (logicalHeight == m_height) {
        return;
    }
    m_height = logicalHeight;
    saveHeight();
    showHeight();
}

int RoundtableFrequencyPeek::minimumHeight() const
{
    return m_layout.head + actionsHeight() + kReadableBody;
}

QRect RoundtableFrequencyPeek::withChosenHeight(const RoundtableDetailsPlacement& placed) const
{
    const QWidget* host = parentWidget();
    // Under its own strip on a pan, or standing on the divider, its spot is all
    // the room there is.
    if (!m_height || host == nullptr || (!m_dragTopLeft && (!isFree() || placed.upward))) {
        return placed.rect;
    }
    QRect rect = placed.rect;
    // dragged() moves a view that is too low up the host, so all of it is room.
    const int room = m_dragTopLeft ? host->height() : host->height() - rect.top();
    rect.setHeight(std::max(rect.height(), std::min(scaled(std::max(*m_height, minimumHeight())), room)));
    return rect;
}

void RoundtableFrequencyPeek::placeHeightEdges()
{
    m_bottomEdge->setVisible(!m_listing);
    m_topEdge->setVisible(!m_listing);
    if (m_listing) {
        return;
    }
    const int tall = std::max(1, scaled(kHeightEdge));
    // Clear of the grip, and as far from the other side, so the bar is centered.
    const int side = m_grip->width();
    const int wide = std::max(0, width() - 2 * side);
    m_bottomEdge->setGeometry(side, height() - tall, wide, tall);
    m_topEdge->setGeometry(side, 0, wide, tall);
    m_bottomEdge->raise();
    m_topEdge->raise();
}

void RoundtableFrequencyPeek::heightPressed(const QPoint& global, bool top)
{
    m_heightPull = HeightPull{global, top, geometry(), m_height, m_dragTopLeft};
}

void RoundtableFrequencyPeek::heightMoved(const QPoint& global)
{
    const QWidget* host = parentWidget();
    if (!m_heightPull || !m_open || m_listing || host == nullptr) {
        return;
    }
    // From the view as it was pressed, as the grip does: a view that changes
    // under a still pointer never changes the next step.
    const HeightPull& from = *m_heightPull;
    const int by = global.y() - from.global.y();
    const std::optional<int> oldHeight = m_height;
    const std::optional<QPoint> oldTopLeft = m_dragTopLeft;
    if (by == 0) {
        m_height = from.height;
        m_dragTopLeft = from.dragTopLeft;
    } else {
        // Standing on the divider it is held by its bottom, anywhere else by its
        // top. A pull on the held edge leaves it where the pull puts it.
        const bool heldByBottom = m_upward && !from.dragTopLeft;
        const QPoint offset = anchorOffset();
        int room = 0;
        if (from.top) {
            const int highest = heldByBottom && !m_spotAbove.isEmpty() ? m_spotAbove.top() + offset.y() : 0;
            room = from.rect.bottom() + 1 - highest;
        } else {
            const bool ownSpot = !from.dragTopLeft && !isFree() && !heldByBottom && !m_spotBelow.isEmpty();
            const int lowest = ownSpot ? m_spotBelow.bottom() + 1 - kRoundtableDetailsGap : host->height();
            room = lowest - from.rect.top();
        }
        const int least = scaled(minimumHeight());
        const int wanted = std::clamp(from.rect.height() + (from.top ? -by : by), least, std::max(least, room));
        m_height = std::clamp(static_cast<int>(std::lround(wanted / m_scale)),
                              RoundtableInspectorScale::kMinimumHeight, RoundtableInspectorScale::kMaximumHeight);
        m_dragTopLeft = from.dragTopLeft;
        if (from.top != heldByBottom) {
            const int top = from.top ? from.rect.bottom() + 1 - scaled(*m_height) : from.rect.top();
            m_dragTopLeft = QPoint(from.rect.left(), std::max(0, top)) - offset;
        }
    }
    if (m_height == oldHeight && m_dragTopLeft == oldTopLeft) {
        return;
    }
    refit();
    update();
    emit resized();
}

void RoundtableFrequencyPeek::heightReleased()
{
    if (!m_heightPull) {
        return;
    }
    const HeightPull from = *m_heightPull;
    m_heightPull.reset();
    const bool heightChanged = m_height != from.height;
    const bool positionChanged = m_dragTopLeft != from.dragTopLeft;
    if (heightChanged) {
        saveHeight();
    }
    if (positionChanged) {
        savePosition();
    }
    if (heightChanged || positionChanged) {
        emit moved();
    }
}

void RoundtableFrequencyPeek::savePosition() const
{
    if (m_dragTopLeft) {
        AppSettings::instance().setValue(
            positionKey(), QStringLiteral("%1,%2").arg(m_dragTopLeft->x()).arg(m_dragTopLeft->y()));
    }
}

void RoundtableFrequencyPeek::showScale(double scale)
{
    if (std::abs(scale - m_preferredScale) <= 1e-6) {
        return;
    }
    m_preferredScale = scale;
    if (m_open) {
        refit();
        update();
    } else {
        m_scale = scale;
        applyScaleToChildren();
    }
    emit resized();
    emit moved();
}

int RoundtableFrequencyPeek::scaled(int logical) const
{
    return static_cast<int>(std::lround(logical * m_scale));
}

QPoint RoundtableFrequencyPeek::toLogical(const QPointF& pos) const
{
    return QPoint(static_cast<int>(std::floor(pos.x() / m_scale)), static_cast<int>(std::floor(pos.y() / m_scale)));
}

QSize RoundtableFrequencyPeek::logicalOf(const QSize& pixels) const
{
    return QSize(static_cast<int>(std::lround(pixels.width() / m_scale)),
                 static_cast<int>(std::lround(pixels.height() / m_scale)));
}

QSize RoundtableFrequencyPeek::logicalSize() const
{
    return logicalOf(size());
}

int RoundtableFrequencyPeek::inspectorWidth() const
{
    return scaled(kWidth);
}

void RoundtableFrequencyPeek::applyScaleToChildren()
{
    // Their colors stay in the sheets set above; these add the zoomed sizes.
    const auto restyle = [this](QWidget* w, const QString& extra) {
        QString base = w->property("roundtableBaseStyle").toString();
        if (base.isEmpty()) {
            base = w->styleSheet();
            w->setProperty("roundtableBaseStyle", base);
        }
        w->setStyleSheet(base + extra);
    };
    fitTuneWords();
    restyleMessages();
    restyle(m_back, pushStyle(m_scale, 11, 7));
    const QString head = QStringLiteral("QToolButton { font-size: %1px; border-radius: %2px; }")
                             .arg(std::max(1, scaled(15)))
                             .arg(std::max(1, scaled(4)));
    restyle(m_close, head);
    restyle(m_more, head);
}

void RoundtableFrequencyPeek::placeGrip()
{
    const int size = std::max(1, scaled(kGripSize));
    const bool left = m_gripPressGlobal ? m_gripPressLeft
                                       : !m_dragTopLeft && (m_upward ? m_upwardPinRight : m_pinRight);
    m_grip->setCursor(left ? Qt::SizeBDiagCursor : Qt::SizeFDiagCursor);
    m_grip->setGeometry(left ? 0 : width() - size, height() - size, size, size);
    m_grip->raise();
}

void RoundtableFrequencyPeek::setScale(double scale)
{
    const double clamped = std::clamp(std::isfinite(scale) ? scale : 1.0, kMinScale, kMaxScale);
    AppSettings::instance().setValue(scaleKey(), QString::number(clamped, 'f', 3));
    showScale(clamped);
}

void RoundtableFrequencyPeek::gripPressed(const QPoint& global)
{
    m_gripPressGlobal = global;
    m_gripPressScale = m_scale;
    m_gripPressWidth = std::max(1, width());
    m_gripPressHeight = std::max(1, height());
    m_gripPressLeft = m_grip->x() == 0;
    m_gripOriginalScale = m_preferredScale;
}

void RoundtableFrequencyPeek::gripMoved(const QPoint& global)
{
    if (!m_gripPressGlobal) {
        return;
    }
    // Both axes use the geometry at press time. Folding or growing the view
    // under a stationary pointer must never change the next sample.
    const QPoint by = global - *m_gripPressGlobal;
    const double dx = (m_gripPressLeft ? -by.x() : by.x()) / static_cast<double>(m_gripPressWidth);
    const double dy = by.y() / static_cast<double>(m_gripPressHeight);
    const double grow = std::abs(dx) >= std::abs(dy) ? dx : dy;
    const double next = by.isNull() ? m_gripOriginalScale
                                    : std::clamp(m_gripPressScale * (1.0 + grow), kMinScale, kMaxScale);
    if (std::abs(next - m_preferredScale) <= 1e-6) {
        return;
    }
    m_preferredScale = next;
    if (m_open) {
        refit();
        update();
    }
    emit resized();
}

void RoundtableFrequencyPeek::gripReleased()
{
    if (!m_gripPressGlobal) {
        return;
    }
    m_gripPressGlobal.reset();
    // Crossing to the other side of the strip can also change which
    // corner is free. Move the action buttons with the grip.
    if (m_open) {
        refit();
    }
    if (std::abs(m_preferredScale - m_gripOriginalScale) > 1e-6) {
        AppSettings::instance().setValue(scaleKey(), QString::number(m_preferredScale, 'f', 3));
        emit moved();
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

QString RoundtableFrequencyPeek::messagesAlertStyle(const QColor& color)
{
    // Dark words on a light color, white on a dark one.
    const QString words = color.lightnessF() > 0.55 ? QStringLiteral("#111114") : QStringLiteral("#ffffff");
    return QStringLiteral("QPushButton, QPushButton:checked { background: %1; border-color: %2; color: %3; }"
                          "QPushButton:hover:enabled { background: %4; color: %3; }")
        .arg(color.name(), color.lighter(130).name(), words, color.lighter(115).name());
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
        lit = messagesAlertStyle(m_alertColor);
    }
    m_messages->setStyleSheet(base + pushStyle(m_scale, 11, 8) + lit);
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
                                               std::optional<int> upwardAnchorLeft, bool pinRight,
                                               bool upwardPinRight)
{
    // Convert a left edge computed for the current width into a stable right
    // edge. Fitting to a new pan may change the width before the next paint.
    if (pinRight) { anchorLeft += std::min(inspectorWidth(), std::max(0, below.width())); }
    if (upwardPinRight && upwardAnchorLeft) {
        *upwardAnchorLeft += std::min(inspectorWidth(), std::max(0, above.width()));
    }
    if (below == m_spotBelow && above == m_spotAbove && anchorLeft == m_spotAnchorLeft
        && upwardAnchorLeft == m_spotUpwardAnchorLeft && pinRight == m_pinRight
        && upwardPinRight == m_upwardPinRight) {
        return;
    }
    m_spotBelow = below;
    m_spotAbove = above;
    m_spotAnchorLeft = anchorLeft;
    m_spotUpwardAnchorLeft = upwardAnchorLeft;
    m_pinRight = pinRight;
    m_upwardPinRight = upwardPinRight;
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
    m_switch = VoiceSwitch{};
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

void RoundtableFrequencyPeek::setVoiceSwitch(const VoiceSwitch& offer)
{
    m_switch = offer;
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
    // So is a pull on an edge: what it reached is kept.
    heightReleased();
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
    if (m_switch.shown) {
        m_tune->setText(m_switch.text);
        m_tune->setEnabled(m_switch.enabled);
        m_tune->setToolTip(m_switch.tip);
    }
    // Back has nowhere to go without a slice.
    m_back->setEnabled(!noSlice);
    fitTuneWords();
}

// The whole words show in the room the button has. Where the system font is
// wide (DejaVu Sans on Linux) "Switch slice A to MONDRIAN" takes the normal
// weight, and then less padding.
void RoundtableFrequencyPeek::fitTuneWords()
{
    const int pad = std::max(0, scaled(kButtonPad));
    const int room = m_tune->width() - 2;  // inside the border
    QFont font = m_tune->font();
    font.setPixelSize(std::max(1, static_cast<int>(std::lround(kButtonFont * m_scale))));
    font.setWeight(QFont::DemiBold);
    const auto wordsWidth = [this, &font]() { return QFontMetrics(font).horizontalAdvance(m_tune->text()); };
    int side = pad;
    if (wordsWidth() + 2 * pad > room) {
        font.setWeight(QFont::Normal);
        side = std::clamp((room - wordsWidth()) / 2, 0, pad);
    }
    const QString extra = QStringLiteral("QPushButton { font-size: %1px; font-weight: %2; padding: 0 %3px; border-radius: %4px; }")
                              .arg(font.pixelSize())
                              .arg(font.weight() == QFont::Normal ? 400 : 600)
                              .arg(side)
                              .arg(std::max(1, static_cast<int>(std::lround(4 * m_scale))));
    if (extra == m_tuneStyle) {
        return;
    }
    m_tuneStyle = extra;
    QString base = m_tune->property("roundtableBaseStyle").toString();
    if (base.isEmpty()) {
        base = m_tune->styleSheet();
        m_tune->setProperty("roundtableBaseStyle", base);
    }
    m_tune->setStyleSheet(base + extra);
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

// Keep a usable header, body and footer. Prefer the waterfall while the
// requested zoom fits there. A short or narrow pan can temporarily reduce
// the drawn scale, including when the canvas itself is much larger.
RoundtableDetailsPlacement RoundtableFrequencyPeek::placeFor(int logicalHeight, int minimumHeight)
{
    const QWidget* pan = m_anchor ? m_anchor.data() : parentWidget();
    const bool centered = m_spotBelow.isEmpty() && m_spotAbove.isEmpty() && pan;
    const QRect below = centered ? pan->rect() : m_spotBelow;
    const QRect above = m_spotAbove;
    const auto capacity = [pan, minimumHeight](const QRect& room, int gap) {
        if (room.isEmpty()) { return 0.0; }
        const int w = pan ? std::min(room.width(), pan->width()) : room.width();
        const int h = pan ? std::min(room.height(), pan->height()) : room.height();
        return std::min(w / static_cast<double>(kWidth),
                        std::max(0, h - gap) / static_cast<double>(minimumHeight));
    };
    const double down = capacity(below, 2 * kRoundtableDetailsGap);
    const double up = capacity(above, 0);
    const bool upward = down < m_preferredScale && up > down;
    const double fit = std::min(m_preferredScale, upward ? up : down);
    // Zero area is possible during a layout transition. Keep inverse mouse
    // mapping defined even while the inspector has no drawable pixels.
    const double effective = fit > 0.0 ? fit : m_preferredScale;
    if (std::abs(m_scale - effective) > 1e-6) {
        m_scale = effective;
        applyScaleToChildren();
    }
    const int width = inspectorWidth();
    const int height = scaled(logicalHeight);
    const QPoint offset = anchorOffset();
    const int left = centered ? below.center().x() - width / 2
                              : m_spotAnchorLeft - (m_pinRight ? width : 0);
    const int upLeft = m_spotUpwardAnchorLeft.value_or(left) - (m_upwardPinRight ? width : 0);
    // Pass only the chosen side so the legacy 1x placement threshold cannot
    // reverse the fit decision.
    if (upward) {
        return placeRoundtableDetails({}, above.translated(offset), upLeft + offset.x(), height, {}, width);
    }
    return placeRoundtableDetails(below.translated(offset), {}, left + offset.x(), height, {}, width);
}

void RoundtableFrequencyPeek::fitList()
{
    ++m_fits;
    const RoundtableDetailsPlacement placed
        = placeFor(roundtableFoldListHeight(static_cast<int>(m_rows.size())), roundtableFoldListHeight(1));
    const QRect wanted = dragged(placed.rect);
    m_upward = placed.upward;
    const QSize logical = logicalOf(wanted.size());
    m_bodyHeight = std::max(0, logical.height() - roundtableFoldListBodyTop());
    m_scroll = std::clamp(m_scroll, 0, maxScrollForTest());
    if (geometry() != wanted) {
        setGeometry(wanted);
    }
    placeHeadButtons(logical.width());
    placeGrip();
    placeHeightEdges();
}

QRect RoundtableFrequencyPeek::toPixels(const QRect& logical) const
{
    return QRect(scaled(logical.x()), scaled(logical.y()), scaled(logical.width()), scaled(logical.height()));
}

void RoundtableFrequencyPeek::placeHeadButtons(int logicalWidth)
{
    const int closeLeft = logicalWidth - kBodySide - kHeadButton;
    m_close->setGeometry(toPixels(QRect(closeLeft, kHeadButtonTop, kHeadButton, kHeadButton)));
    m_more->setGeometry(toPixels(QRect(closeLeft - kHeadButtonGap - kHeadButton, kHeadButtonTop, kHeadButton, kHeadButton)));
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
    // At 1x reserve the section label and one person above the fade.
    const int minimum = minimumHeight();
    // As tall as what it lists, or as the user made it.
    const auto place = [this, minimum]() {
        RoundtableDetailsPlacement placed
            = placeFor(m_height ? std::max(*m_height, minimum) : m_layout.total + actionsHeight(), minimum);
        placed.rect = withChosenHeight(placed);
        return placed;
    };
    RoundtableDetailsPlacement placed = place();
    if (placed.rect.height() < scaled(m_layout.total + actionsHeight())) {
        m_fold = true;
        m_layout = roundtableViewLayout(m_view, measureWidth, true, this);
        placed = place();
    }
    const QRect wanted = dragged(placed.rect);
    m_upward = placed.upward;
    // Inside, everything is in 1x units: the painter and the children zoom it.
    const QSize logical = logicalOf(wanted.size());
    m_bodyHeight = std::max(0, logical.height() - m_layout.head - actionsHeight());
    m_scroll = std::clamp(m_scroll, 0, maxScrollForTest());

    if (geometry() != wanted) {
        setGeometry(wanted);
    }

    // Tune and Messages stand at the bottom whatever the body does, side by side.
    placeGrip();
    placeHeightEdges();
    const int inset = scaled(kBodySide);
    const int first = m_grip->x() == 0 ? m_grip->width() + 1 : inset;
    const int end = m_grip->x() == 0 ? width() - inset : m_grip->x() - 1;
    const int gap = scaled(kButtonGap);
    const int buttonTop = height() - scaled(kActionsBottom + kButtonHeight);
    const int inner = std::max(0, end - first - gap);
    // "Switch slice A to MONDRIAN" needs more than half. The share follows the
    // frequency, not the talker, so the buttons hold still.
    const int tuneWidth = isDigitalVoiceFamily(m_view.family) ? static_cast<int>(std::lround(inner * kSwitchShare))
                                                              : inner / 2;
    m_tune->setGeometry(first, buttonTop, tuneWidth, scaled(kButtonHeight));
    fitTuneWords();
    m_messages->setGeometry(first + tuneWidth + gap, buttonTop, inner - tuneWidth, scaled(kButtonHeight));
    placeHeadButtons(logical.width());
    m_back->setVisible(!m_view.mine);
    if (m_layout.viewingTop >= 0) {
        m_back->setGeometry(toPixels(QRect(logical.width() - kBodySide - m_layout.backWidth, m_layout.viewingTop,
                                           m_layout.backWidth, kBackHeight)));
    }
}

void RoundtableFrequencyPeek::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    // Laid out at 1x and drawn zoomed: words, rows and frame grow together.
    painter.scale(m_scale, m_scale);
    const QRect area(QPoint(0, 0), logicalSize());
    // Over the spectrum a flag may stand under them: nothing shows through.
    if (m_upward || m_dragTopLeft) {
        paintRoundtableDetailsBacking(painter, area);
    }
    if (m_listing) {
        paintRoundtableFoldList(painter, m_rows, area, m_hoverRow, m_scroll);
        return;
    }
    paintRoundtableView(painter, m_view, area, m_fold, m_scroll, m_bodyHeight);
    const int ruleY = area.height() - actionsHeight() + kActionsAbove;
    painter.fillRect(QRect(kBodySide, ruleY, area.width() - 2 * kBodySide, kActionsRule), kRuleColor);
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
    if (event->button() == Qt::LeftButton && toLogical(event->position()).y() < headHeight()) {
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
        const int row = roundtableFoldListRowAt(toLogical(event->position()), QRect(QPoint(0, 0), logicalSize()),
                                                static_cast<int>(m_rows.size()), m_scroll);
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
    emit dragMoved();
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
    setCursor(toLogical(QPointF(mapFromGlobal(QCursor::pos()))).y() < headHeight() ? Qt::OpenHandCursor
                                                                                    : Qt::ArrowCursor);
    if (wasDragging && m_dragTopLeft) {
        // A moved inspector now grows from its own top left.
        if (m_open && m_grip->x() == 0) {
            refit();
        }
        savePosition();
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
    if (event->button() == Qt::LeftButton && toLogical(event->position()).y() < headHeight()) {
        resetDragPosition();
    }
}

void RoundtableFrequencyPeek::mouseMoveEvent(QMouseEvent* event)
{
    event->accept();
    const QPoint pos = toLogical(event->position());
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
        setHoverRow(roundtableFoldListRowAt(pos, QRect(QPoint(0, 0), logicalSize()), static_cast<int>(m_rows.size()),
                                            m_scroll));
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
    // A notch moves the words as far at any size; a trackpad follows the finger.
    const int pixels = static_cast<int>(std::lround(event->pixelDelta().y() / m_scale));
    const int delta = event->pixelDelta().y() != 0 ? pixels
                                                   : event->angleDelta().y() * kWheelPixelsPerNotch / kWheelNotch;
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
