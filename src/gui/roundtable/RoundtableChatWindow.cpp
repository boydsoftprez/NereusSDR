// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/roundtable/RoundtableChatWindow.cpp  (NereusSDR)
// =================================================================
//
// See RoundtableChatWindow.h.
//
// =================================================================

#include "gui/roundtable/RoundtableChatWindow.h"

#include "core/AppSettings.h"
#include "gui/StyleConstants.h"
#include "gui/roundtable/RoundtablePanel.h"
#include "gui/styles/WorkspacePreview.h"

#include <QApplication>
#include <QCloseEvent>
#include <QEvent>
#include <QGuiApplication>
#include <QScreen>
#include <QVBoxLayout>

namespace NereusSDR {

namespace {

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
        family = QStringLiteral("FreeDV");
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
    // Input to the panel's widgets does not reach this window: watch for it.
    qApp->installEventFilter(this);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    resize(kDefaultWidth, kDefaultHeight);
}

RoundtableChatWindow::~RoundtableChatWindow() = default;

void RoundtableChatWindow::takePanel(RoundtablePanel* panel)
{
    if (panel == nullptr) {
        return;
    }
    if (panel == m_panel) {
        panel->setChatOnly(true);
        retitle();
        return;
    }
    m_panel = panel;
    panel->setParent(this);
    layout()->addWidget(panel);
    panel->setChatOnly(true);
    panel->show();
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
    layout()->removeWidget(panel);
    panel->setChatOnly(false);
    panel->setParent(nullptr);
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

bool RoundtableChatWindow::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::Wheel:
    case QEvent::KeyPress:
        if (watched->isWidgetType() && static_cast<QWidget*>(watched)->window() == this) {
            emit seen();
        }
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

void RoundtableChatWindow::closeEvent(QCloseEvent* event)
{
    saveGeometryNow();
    event->accept();
    // The application's quit sweep and close() from code are not
    // spontaneous: the window only hides and keeps the panel. The close
    // box puts it back.
    if (event->spontaneous()) {
        emit dockRequested();
    }
}

} // namespace NereusSDR
