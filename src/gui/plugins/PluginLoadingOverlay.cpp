// =================================================================
// src/gui/plugins/PluginLoadingOverlay.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See PluginLoadingOverlay.h.
//
// Modification history (NereusSDR):
//   2026-12-21 - Created. Brian Sutton (W4KZO), AI-assisted via
//                 Anthropic Claude Code.
// =================================================================

#include "gui/plugins/PluginLoadingOverlay.h"

#include "gui/SpectrumDirectPresent.h"
#include "gui/StyleConstants.h"

#include <QEvent>
#include <QPainter>

namespace NereusSDR {

namespace {

// The cover: the window's dark background, see-through enough to show
// what lies under it.
constexpr int kCoverAlpha = 170;
constexpr int kTitlePointSize = 22;
constexpr int kNotePointSize = 12;

} // namespace

PluginLoadingOverlay::PluginLoadingOverlay(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("pluginLoadingOverlay"));
    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    hide();
    if (parent != nullptr) {
        parent->installEventFilter(this);
    }
}

QString PluginLoadingOverlay::message() const
{
    return tr("Loading FX plugin\u2026");
}

void PluginLoadingOverlay::showLoading()
{
    if (QWidget* p = parentWidget()) {
        setGeometry(p->rect());
    }
    raise();
    show();
    // Drawn now: the load that follows holds this thread, so a paint
    // left for the event loop would come only after it.
    repaint();
    WindowRefreshGovernor::refreshNow(this);
}

void PluginLoadingOverlay::hideLoading()
{
    hide();
}

bool PluginLoadingOverlay::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize && isVisible()) {
        setGeometry(parentWidget()->rect());
    }
    return QWidget::eventFilter(watched, event);
}

void PluginLoadingOverlay::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    QColor cover(Style::kAppBg);
    cover.setAlpha(kCoverAlpha);
    p.fillRect(rect(), cover);

    QFont title = font();
    title.setPointSize(kTitlePointSize);
    title.setBold(true);
    QFont note = font();
    note.setPointSize(kNotePointSize);

    const int titleH = QFontMetrics(title).height();
    const int noteH = QFontMetrics(note).height();
    const int top = (height() - titleH - noteH) / 2;

    p.setPen(QColor(Style::kTextPrimary));
    p.setFont(title);
    p.drawText(QRect(0, top, width(), titleH), Qt::AlignCenter, message());
    p.setPen(QColor(Style::kTextSecondary));
    p.setFont(note);
    p.drawText(QRect(0, top + titleH, width(), noteH), Qt::AlignCenter,
               tr("NereusSDR will respond again when the plugin has started."));
}

} // namespace NereusSDR
