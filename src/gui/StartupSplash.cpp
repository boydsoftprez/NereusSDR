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
//   2026-11-30: JJ's decisions on PR 822: launch only, sized to its
//               screen, the current startup step by name, and a progress
//               bar in place of the Loading dots. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code / Opus 5.5.
//   2026-12-01: On macOS the painted splash is ordered on screen and the
//               layer is committed (StartupSplashMac.mm). The Qt event
//               loop still does not run. Brian Sutton (W4KZO), AI-assisted
//               via xAI Grok.
//   2026-12-01: Review fix (PR 822): Q_OS_MACOS guards back to Q_OS_MAC
//               per the project rule. J.J. Boyd (KG4VCF), AI-assisted via
//               Claude Code / Opus 5.5.
//   2026-12-03: The splash pictures carry the NereusSDR name in the
//               website's wordmark (Saira, drawn into the image), and the
//               1024 px splash is its own file so the app icon stays
//               plain. J.J. Boyd (KG4VCF), AI-assisted via Claude Code /
//               Opus 5.5.
//   2026-12-11: On X11 the painted splash is put into its window with xcb
//               once the window manager maps it (StartupSplashX11.cpp), so
//               it shows on Linux too. The Qt event loop still does not
//               run. J.J. Boyd (KG4VCF), AI-assisted via Claude Code /
//               Opus 5.5.
//   2026-12-06: A round splash with a progress ring that fills one step at a
//               time as startup goes on. DH1KLM, AI-assisted via OpenAI
//               Codex.
//   2026-12-14: Corners outside the ring are cleared, and a window with no
//               alpha channel is clipped to the ring so they are not a
//               filled rectangle.
// =================================================================

#include "gui/StartupSplash.h"
#if defined(Q_OS_LINUX) && defined(NEREUS_HAVE_XCB_SPLASH)
#include "gui/StartupSplashX11.h"
#endif

#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QRegion>
#include <QScreen>

#include <algorithm>
#include <array>

#if defined(Q_OS_WIN)
#include <windows.h>
#endif

namespace NereusSDR {
namespace {

// The splash never takes more than this share of its screen's width or
// height (JJ, PR 822).
constexpr double kScreenShare = 0.6;
// The picture's largest edge in logical pixels, and its smallest.
constexpr int kImageEdgeMax = 640;
constexpr int kImageEdgeMin = 96;
// The splash-sized copy of the picture, and the full one for screens whose
// pixel ratio wants more pixels than the copy has.
constexpr int kSplashAssetEdge = 640;
constexpr int kStatusFontPx = 14;

// In StartupStep order.
constexpr std::array<const char*, 9> kSteps{{
    "Starting up",
    "Building panels",
    "Adding meters and controls",
    "Restoring your layout",
    "Setting up applets",
    "Finishing the workspace",
    "Building menus",
    "Restoring the window",
    "Connecting to the radio",
}};

QRect primaryAvailable()
{
    if (QScreen* screen = QGuiApplication::primaryScreen()) {
        return screen->availableGeometry();
    }
    return QRect(0, 0, 1280, 800);
}

QRectF ringRect(int width)
{
    const qreal inset = width * (7.0 / 600.0);
    return QRectF(0, 0, width, width).adjusted(inset, inset, -inset, -inset);
}

qreal ringWidth(int width)
{
    return std::max(2.0, width * (5.0 / 600.0));
}

int imageEdgeFor(const QRect& available)
{
    const int maxWidth = int(available.width() * kScreenShare);
    const int maxHeight = int(available.height() * kScreenShare);
    const int edge = std::min({kImageEdgeMax, maxWidth, maxHeight});
    return std::max(kImageEdgeMin, edge);
}

} // namespace

#if defined(Q_OS_MAC)
// StartupSplashMac.mm. Orders the tool window on screen and commits the
// layer paint. Does not run the Qt event loop.
void flushSplashWindow(WId wid, bool orderFront);
#endif

bool StartupSplash::claimLaunch()
{
    static bool claimed = false;
    if (claimed) {
        return false;
    }
    claimed = true;
    return true;
}

QSize StartupSplash::sizeFor(const QRect& available)
{
    const int edge = imageEdgeFor(available);
    return QSize(edge, edge);
}

QImage StartupSplash::pixelsForWindowDepth(const QImage& rendered, int depth)
{
    if (rendered.isNull()) {
        return {};
    }
    // A 32-bit window stores alpha in the high byte. Format_RGB32 forces
    // that byte to opaque, so a clear corner is drawn black.
    if (depth == 32) {
        return rendered.format() == QImage::Format_ARGB32_Premultiplied
            ? rendered
            : rendered.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }
    return rendered.convertToFormat(QImage::Format_RGB32);
}

StartupSplash::StartupSplash(QRect available, qreal dpr)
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
#if !defined(Q_OS_WIN)
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_NoSystemBackground);
    setAutoFillBackground(false);
    // Otherwise the dark application background fills the square corners.
    QPalette clear = palette();
    clear.setColor(QPalette::Window, Qt::transparent);
    setPalette(clear);
#endif

    if (available.isEmpty()) {
        available = primaryAvailable();
    }
    if (dpr <= 0.0) {
        QScreen* screen = QGuiApplication::screenAt(available.center());
        if (screen == nullptr) {
            screen = QGuiApplication::primaryScreen();
        }
        dpr = screen ? screen->devicePixelRatio() : 1.0;
    }

    // The 640 px splash picture when it has the pixels this screen needs;
    // the 1024 px one only for a sharper (Retina) screen. Both carry the
    // NereusSDR name; the app icon (NereusSDR.png) stays plain.
    const int edge = imageEdgeFor(available);
    const int physicalEdge = qRound(edge * dpr);
    m_photo = QPixmap(physicalEdge <= kSplashAssetEdge
                      ? QStringLiteral(":/icons/NereusSDR-splash.png")
                      : QStringLiteral(":/icons/NereusSDR-splash-1024.png"));
    if (m_photo.width() != physicalEdge) {
        m_photo = m_photo.scaled(physicalEdge, physicalEdge, Qt::KeepAspectRatio,
                             Qt::SmoothTransformation);
    }
    m_photo.setDevicePixelRatio(dpr);

    const QSize size = sizeFor(available);
    setFixedSize(size);
    QFont statusFont = font();
    statusFont.setPixelSize(std::clamp(qRound(size.width() * (14.0 / 600.0)), 8, kStatusFontPx));
    setFont(statusFont);
#if defined(Q_OS_WIN)
    // The shaped window can repaint synchronously before the Qt event loop.
    // Windows has no per-pixel alpha here, so the square corners are clipped.
    clipToRing();
#endif
    move(available.center() - QPoint(size.width() / 2, size.height() / 2));

    showProgress(QString::fromLatin1(kSteps[0]), 0);
    m_step = 0;

    // A dialog that opens while the splash is up (a first-run prompt, a
    // warning) must not sit under an always-on-top window.
    qApp->installEventFilter(this);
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
#if defined(Q_OS_MAC)
    flushSplashWindow(winId(), true);
#elif defined(Q_OS_LINUX) && defined(NEREUS_HAVE_XCB_SPLASH)
    // X11 shows a window's pixels after its Expose event, which only the
    // event loop reads. Wait for the map and put the paint in directly.
    flushSplashWindowX11(this, true);
#endif
}

void StartupSplash::setStep(StartupStep step)
{
    const int index = int(step);
    if (index <= m_step || index >= int(kSteps.size())) {
        return;
    }
    m_step = index;
    showProgress(QString::fromLatin1(kSteps[size_t(index)]),
                 index * kProgressMax / int(kSteps.size()));
}

void StartupSplash::finish()
{
    m_step = int(kSteps.size());
    showProgress(QStringLiteral("Ready"), kProgressMax);
}

QString StartupSplash::stepText() const
{
    return m_status;
}

int StartupSplash::progress() const
{
    return m_progress;
}

void StartupSplash::clipToRing()
{
    const qreal radius = ringWidth(width()) / 2.0;
    QPainterPath outline;
    outline.addEllipse(ringRect(width()).adjusted(-radius, -radius, radius, radius));
    setMask(QRegion(outline.toFillPolygon().toPolygon()));
}

void StartupSplash::showProgress(const QString& text, int value)
{
    m_status = text;
    m_progress = std::max(m_progress, value);
    if (isVisible()) {
        repaint();
#if defined(Q_OS_MAC)
        flushSplashWindow(winId(), false);
#elif defined(Q_OS_LINUX) && defined(NEREUS_HAVE_XCB_SPLASH)
        flushSplashWindowX11(this, false);
#endif
    }
}

void StartupSplash::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    // Replace whatever was in the buffer. Corners this does not draw over
    // stay clear instead of the dark window color.
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(rect(), Qt::transparent);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);

    const qreal scale = width() / 600.0;
    const QRectF ring = ringRect(width());
#if defined(Q_OS_WIN)
    // Cover the narrow gap between the picture and ring inside the window mask.
    const qreal edge = ringWidth(width()) / 2.0;
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#040e13"));
    painter.drawEllipse(ring.adjusted(-edge, -edge, edge, edge));
#endif
    const QRectF artwork = ring.adjusted(6 * scale, 6 * scale, -6 * scale, -6 * scale);
    QPainterPath aperture;
    aperture.addEllipse(artwork);
    painter.save();
    painter.setClipPath(aperture);
    painter.fillRect(artwork, QColor("#040e13"));
    painter.drawPixmap(artwork.translated(0, -30 * scale), m_photo, QRectF(m_photo.rect()));
    painter.restore();

    const qreal lineWidth = ringWidth(width());
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor("#26464e"), lineWidth));
    painter.drawEllipse(ring);
    if (m_progress > 0) {
        painter.setPen(QPen(QColor("#7ef6ff"), lineWidth, Qt::SolidLine, Qt::RoundCap));
        painter.drawArc(ring, 90 * 16, -360 * 16 * m_progress / kProgressMax);
    }

    const auto metrics = painter.fontMetrics();
    const int padding = std::max(8, qRound(32 * scale));
    const QString text = metrics.elidedText(m_status, Qt::ElideRight, width() / 3 - padding);
    const int captionWidth = metrics.horizontalAdvance(text) + padding;
    const qreal captionHeight = metrics.height() + 6 * scale;
    const QRectF caption((width() - captionWidth) / 2.0, width() * 0.89,
                         captionWidth, captionHeight);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#101b20"));
    painter.drawRoundedRect(caption, captionHeight / 2, captionHeight / 2);
    painter.setPen(QColor("#e7fbff"));
    painter.drawText(caption, Qt::AlignCenter, text);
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
