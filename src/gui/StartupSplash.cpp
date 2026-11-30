// =================================================================
// src/gui/StartupSplash.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See StartupSplash.h.
//
// Modification history (NereusSDR):
//   2026-11-30: Created. A splash (the NereusSDR picture, a border, and a
//               cycling Loading line) stays up until the main window is
//               built. Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-11-30: Review fix round (PR 822). Owned by MainWindow, repainted
//               directly instead of running the event loop, a tool window
//               rather than Qt::SplashScreen (whose show() runs the loop),
//               first paint asked for directly on Windows, hidden when a
//               dialog opens, named constants, and a 640 px copy of the
//               picture. J.J. Boyd (KG4VCF), AI-assisted via Claude Code /
//               Opus 5.5.
// =================================================================

#include "gui/StartupSplash.h"

#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QLabel>
#include <QPixmap>
#include <QScreen>
#include <QVBoxLayout>

#if defined(Q_OS_WIN)
#include <windows.h>
#endif

namespace NereusSDR {
namespace {

// The picture's edge in logical pixels.
constexpr int kImageEdge = 640;
// The Loading line under the picture.
constexpr int kStatusHeight = 72;
constexpr int kStatusFontPx = 22;
// The border around the picture, and the gap inside it.
constexpr int kBorderPx = 4;
constexpr int kBorderGapPx = 4;
// How long each Loading frame stays up.
constexpr qint64 kFrameMs = 400;
constexpr int kFrameCount = 4;

} // namespace

StartupSplash::StartupSplash()
    // A tool window, not Qt::SplashScreen: QWidget::show() runs the whole
    // event loop for a Qt::SplashScreen shown before the loop starts, and
    // that would run startup work queued for later inside the main window's
    // constructor. A tool window takes no taskbar button, as a splash.
    : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
{
    // macOS hides a tool window while the application is inactive.
    setAttribute(Qt::WA_MacAlwaysShowToolWindow);
    // The window is shown before the splash goes, but a splash must never
    // be what quits the application.
    setAttribute(Qt::WA_QuitOnClose, false);
    setStyleSheet(QStringLiteral("background: #000000;"));

    // A copy of NereusSDR.png made at the picture's own size: the 1024 px
    // original decoded and smooth-scaled on every launch cost launch time.
    QPixmap photo(QStringLiteral(":/icons/NereusSDR-splash.png"));
    const qreal dpr = devicePixelRatioF();
    const int edge = qRound(kImageEdge * dpr);
    if (photo.width() != edge) {
        photo = photo.scaled(edge, edge, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    photo.setDevicePixelRatio(dpr);

    auto* frame = new QFrame(this);
    frame->setObjectName(QStringLiteral("splashFrame"));
    frame->setStyleSheet(QStringLiteral(
        "QFrame#splashFrame { border: %1px solid #7ef6ff; background: #000000; }")
                             .arg(kBorderPx));
    auto* frameLayout = new QVBoxLayout(frame);
    frameLayout->setContentsMargins(kBorderGapPx, kBorderGapPx, kBorderGapPx, kBorderGapPx);
    auto* image = new QLabel(frame);
    image->setPixmap(photo);
    image->setAlignment(Qt::AlignCenter);
    frameLayout->addWidget(image);

    m_status = new QLabel(QStringLiteral("Loading"), this);
    m_status->setAlignment(Qt::AlignCenter);
    m_status->setFixedHeight(kStatusHeight);
    m_status->setStyleSheet(QStringLiteral(
        "QLabel { color: #e7fbff; background: #000000; font-size: %1px; }")
                                .arg(kStatusFontPx));

    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(frame);
    column->addWidget(m_status);

    adjustSize();
    if (QScreen* screen = QGuiApplication::primaryScreen()) {
        const QRect avail = screen->availableGeometry();
        move(avail.center() - QPoint(width() / 2, height() / 2));
    }

    // A dialog that opens while the splash is up (a first-run prompt, a
    // warning) must not sit under an always-on-top window.
    qApp->installEventFilter(this);
    m_clock.start();
}

StartupSplash::~StartupSplash()
{
    if (qApp != nullptr) {
        qApp->removeEventFilter(this);
    }
}

void StartupSplash::start()
{
    show();
    raise();
#if defined(Q_OS_WIN)
    // Windows asks for the first paint through the message queue, which only
    // the event loop reads. UpdateWindow delivers that one paint message
    // now, straight to this window, and runs nothing else.
    UpdateWindow(reinterpret_cast<HWND>(winId()));
#endif
    repaint();
}

void StartupSplash::pulse()
{
    if (!isVisible()) {
        return;
    }
    static const QString kText[kFrameCount] = {
        QStringLiteral("Loading"),
        QStringLiteral("Loading."),
        QStringLiteral("Loading.."),
        QStringLiteral("Loading..."),
    };
    const int phase = int((m_clock.elapsed() / kFrameMs) % kFrameCount);
    if (phase == m_phase) {
        return;
    }
    m_phase = phase;
    m_status->setText(kText[phase]);
    repaint();
}

bool StartupSplash::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Show && watched != this && isVisible()) {
        auto* widget = qobject_cast<QWidget*>(watched);
        if (widget != nullptr && widget->isWindow()
            && (widget->isModal() || qobject_cast<QDialog*>(widget) != nullptr)) {
            hide();
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace NereusSDR
