// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/roundtable/RoundtableChatWindow.cpp  (NereusSDR)
// =================================================================
//
// See RoundtableChatWindow.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31 - The title says Digital voice for every digital voice mode.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-16 - Integrate Roundtable chat, zoom and unread alerts with Live Desk.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.

#include "gui/roundtable/RoundtableChatWindow.h"

#include "core/AppSettings.h"
#include "gui/StyleConstants.h"
#include "gui/roundtable/RoundtablePanel.h"
#include "gui/styles/WorkspacePreview.h"

#include <QApplication>
#include <QCloseEvent>
#include <QEvent>
#include <QGuiApplication>
#include <QKeySequence>
#include <QScreen>
#include <QShortcut>
#include <QWheelEvent>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace NereusSDR {

namespace {

// One mouse-wheel notch (QWheelEvent::angleDelta).
constexpr int kWheelNotch = 120;

QString groundColor()
{
    return WorkspacePreview::roleColourName(Style::kAppBg, "app-bg");
}

// 14188600 -> "14.188.600", the room header's frequency.
QString headerFrequency(qint64 hz)
{
    const QString digits = QString::number(hz).rightJustified(7, QLatin1Char('0'));
    return digits.left(digits.size() - 6) + QLatin1Char('.') + digits.mid(digits.size() - 6, 3)
         + QLatin1Char('.') + digits.right(3);
}

QString chatTitle(const QString& roomId)
{
    const qsizetype dash = roomId.indexOf(QLatin1Char('-'));
    if (dash <= 0) {
        return QStringLiteral("Roundtable");
    }
    const qint64 hz = roomId.mid(dash + 1).toLongLong();
    QString family = roomId.left(dash).section(QLatin1Char(':'), -1);
    if (family == QLatin1String("fdvl") || family == QLatin1String("fdvu")) {
        family = QStringLiteral("Digital voice");
    } else {
        family = family.toUpper();
    }
    return QStringLiteral("Roundtable · %1 %2").arg(headerFrequency(hz), family);
}

} // namespace

RoundtableChatWindow::RoundtableChatWindow(QWidget* parent)
    : QWidget(parent, Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint
                          | Qt::WindowMinimizeButtonHint | Qt::WindowMaximizeButtonHint
                          | Qt::WindowCloseButtonHint)
{
    setObjectName(QStringLiteral("roundtableChatWindow"));
    setWindowTitle(QStringLiteral("Roundtable"));
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet(QStringLiteral("QWidget#roundtableChatWindow { background: %1; }").arg(groundColor()));
    setMinimumSize(320, 360);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    resize(kDefaultWidth, kDefaultHeight);

    // The zoom this computer left it at.
    bool ok = false;
    const double saved = AppSettings::instance().value(QLatin1String(kTextScaleKey)).toString().toDouble(&ok);
    if (ok && std::isfinite(saved)) {
        m_textScale = std::clamp(saved, kMinTextScale, kMaxTextScale);
    }
    // As a browser's. Ctrl is Cmd on macOS. Each key once: a key two
    // shortcuts share is ambiguous and neither fires.
    const auto keysFor = [](QKeySequence::StandardKey standard, const QKeySequence& extra) {
        QList<QKeySequence> keys = QKeySequence::keyBindings(standard);
        if (!keys.contains(extra)) {
            keys.append(extra);
        }
        return keys;
    };
    auto* bigger = new QShortcut(this);
    bigger->setKeys(keysFor(QKeySequence::ZoomIn, QKeySequence(Qt::CTRL | Qt::Key_Equal)));
    connect(bigger, &QShortcut::activated, this, &RoundtableChatWindow::zoomIn);
    auto* smaller = new QShortcut(this);
    smaller->setKeys(keysFor(QKeySequence::ZoomOut, QKeySequence(Qt::CTRL | Qt::Key_Minus)));
    connect(smaller, &QShortcut::activated, this, &RoundtableChatWindow::zoomOut);
    auto* usual = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_0), this);
    connect(usual, &QShortcut::activated, this, &RoundtableChatWindow::resetZoom);
    // Ctrl with the wheel over the messages reaches their scroll area, not
    // this window: watch for it.
    qApp->installEventFilter(this);
}

RoundtableChatWindow::~RoundtableChatWindow()
{
    releasePanel();
}

void RoundtableChatWindow::takePanel(RoundtablePanel* panel)
{
    if (!panel || panel == m_panel) {
        return;
    }
    releasePanel();
    m_panel = panel;
    panel->setChatWindow(this);
    panel->setTextScale(m_textScale);
    connect(panel, &QObject::destroyed, this, &QWidget::hide);
    connect(panel, &RoundtablePanel::shownRoomChanged, this, &RoundtableChatWindow::retitle);
    retitle();
}

RoundtablePanel* RoundtableChatWindow::releasePanel()
{
    RoundtablePanel* panel = m_panel;
    if (panel == nullptr) {
        return nullptr;
    }
    disconnect(panel, nullptr, this, nullptr);
    panel->setTextScale(1.0);
    panel->setChatWindow(nullptr);
    m_wheelZoom = 0;
    m_panel = nullptr;
    setWindowTitle(QStringLiteral("Roundtable"));
    return panel;
}

void RoundtableChatWindow::retitle()
{
    setWindowTitle(m_panel != nullptr ? chatTitle(m_panel->roomId()) : QStringLiteral("Roundtable"));
}

void RoundtableChatWindow::showAtSavedGeometry()
{
    const QString saved = AppSettings::instance().value(QLatin1String(kGeometryKey)).toString();
    m_restoring = true;
    if (saved.isEmpty() || !restoreGeometry(QByteArray::fromHex(saved.toLatin1()))) {
        resize(kDefaultWidth, kDefaultHeight);
        if (QWidget* owner = parentWidget()) {
            QScreen* screen = owner->screen();
            const QRect area = screen != nullptr ? screen->availableGeometry() : QRect();
            if (area.isValid()) {
                move(area.center() - rect().center());
            }
        }
    }
    m_restoring = false;
    show();
    raise();
    activateWindow();
}

void RoundtableChatWindow::setTextScale(double scale)
{
    // On the 10% steps, so repeated steps land on 1.0 again.
    const double stepped = std::round(std::clamp(scale, kMinTextScale, kMaxTextScale) / kTextScaleStep)
                         * kTextScaleStep;
    if (std::abs(stepped - m_textScale) < 1e-6) {
        return;
    }
    m_textScale = stepped;
    AppSettings::instance().setValue(QLatin1String(kTextScaleKey), QString::number(m_textScale, 'f', 1));
    if (m_panel != nullptr) {
        m_panel->setTextScale(m_textScale);
    }
}

bool RoundtableChatWindow::eventFilter(QObject* watched, QEvent* event)
{
    const QEvent::Type type = event->type();
    if ((type != QEvent::MouseButtonPress && type != QEvent::KeyPress && type != QEvent::Wheel)
        || !watched->isWidgetType() || static_cast<QWidget*>(watched)->window() != this) {
        return QWidget::eventFilter(watched, event);
    }
    emit seen();
    if (type == QEvent::Wheel) {
        auto* wheel = static_cast<QWheelEvent*>(event);
        if (wheel->modifiers().testFlag(Qt::ControlModifier)) {
            // A step for each notch: a trackpad sends many small deltas.
            m_wheelZoom += wheel->angleDelta().y();
            while (m_wheelZoom >= kWheelNotch) {
                m_wheelZoom -= kWheelNotch;
                zoomIn();
            }
            while (m_wheelZoom <= -kWheelNotch) {
                m_wheelZoom += kWheelNotch;
                zoomOut();
            }
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void RoundtableChatWindow::saveGeometryNow()
{
    if (m_restoring || !isVisible()) {
        return;
    }
    AppSettings::instance().setValue(QLatin1String(kGeometryKey),
                                     QString::fromLatin1(saveGeometry().toHex()));
}

void RoundtableChatWindow::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    saveGeometryNow();
}

void RoundtableChatWindow::moveEvent(QMoveEvent* event)
{
    QWidget::moveEvent(event);
    saveGeometryNow();
}

void RoundtableChatWindow::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::ActivationChange && isActiveWindow()) {
        emit seen();
    }
}

void RoundtableChatWindow::closeEvent(QCloseEvent* event)
{
    saveGeometryNow();
    event->accept();
    // A programmatic close during the quit sweep only hides this window.
    // The operator's close box returns the messages to the room.
    if (event->spontaneous()) {
        emit dockRequested();
    }
}

} // namespace NereusSDR
