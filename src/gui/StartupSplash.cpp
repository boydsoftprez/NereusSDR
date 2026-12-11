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
// =================================================================

#include "gui/StartupSplash.h"
#if defined(Q_OS_LINUX) && defined(NEREUS_HAVE_XCB_SPLASH)
#include "gui/StartupSplashX11.h"
#endif

#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QLabel>
#include <QPixmap>
#include <QProgressBar>
#include <QScreen>
#include <QVBoxLayout>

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
// The border around the picture, and the gap inside it.
constexpr int kBorderPx = 4;
constexpr int kBorderGapPx = 4;
constexpr int kFrameExtra = 2 * (kBorderPx + kBorderGapPx);
// The band under the picture: the step line, then the bar.
constexpr int kBandMarginX = 12;
constexpr int kBandMarginY = 8;
constexpr int kStatusHeight = 22;
constexpr int kStatusFontPx = 14;
constexpr int kBandSpacing = 6;
constexpr int kBarHeight = 8;
constexpr int kBandHeight = 2 * kBandMarginY + kStatusHeight + kBandSpacing + kBarHeight;

struct StepInfo {
    const char* text;
    // The bar when this step starts: the share of startup the steps before
    // it took, weighted by rough cost (the saved layout and the applets are
    // most of it), in thousandths.
    int progressAtStart;
};

// In StartupStep order.
constexpr std::array<StepInfo, 9> kSteps{{
    {"Starting up", 0},
    {"Building panels", 50},
    {"Adding meters and controls", 250},
    {"Restoring your layout", 400},
    {"Setting up applets", 650},
    {"Finishing the workspace", 850},
    {"Building menus", 880},
    {"Restoring the window", 920},
    {"Connecting to the radio", 960},
}};

QRect primaryAvailable()
{
    if (QScreen* screen = QGuiApplication::primaryScreen()) {
        return screen->availableGeometry();
    }
    return QRect(0, 0, 1280, 800);
}

int imageEdgeFor(const QRect& available)
{
    const int maxWidth = int(available.width() * kScreenShare);
    const int maxHeight = int(available.height() * kScreenShare);
    const int edge = std::min({kImageEdgeMax, maxWidth - kFrameExtra,
                               maxHeight - kFrameExtra - kBandHeight});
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
    return QSize(edge + kFrameExtra, edge + kFrameExtra + kBandHeight);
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
    setStyleSheet(QStringLiteral("background: #000000;"));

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
    QPixmap photo(physicalEdge <= kSplashAssetEdge
                      ? QStringLiteral(":/icons/NereusSDR-splash.png")
                      : QStringLiteral(":/icons/NereusSDR-splash-1024.png"));
    if (photo.width() != physicalEdge) {
        photo = photo.scaled(physicalEdge, physicalEdge, Qt::KeepAspectRatio,
                             Qt::SmoothTransformation);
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
    image->setFixedSize(edge, edge);
    frameLayout->addWidget(image);

    auto* band = new QWidget(this);
    band->setFixedHeight(kBandHeight);
    auto* bandLayout = new QVBoxLayout(band);
    bandLayout->setContentsMargins(kBandMarginX, kBandMarginY, kBandMarginX, kBandMarginY);
    bandLayout->setSpacing(kBandSpacing);

    m_status = new QLabel(band);
    m_status->setAlignment(Qt::AlignCenter);
    m_status->setFixedHeight(kStatusHeight);
    m_status->setMinimumWidth(0);
    m_status->setStyleSheet(QStringLiteral(
        "QLabel { color: #e7fbff; background: #000000; font-size: %1px; }")
                                .arg(kStatusFontPx));
    bandLayout->addWidget(m_status);

    m_bar = new QProgressBar(band);
    m_bar->setRange(0, kProgressMax);
    m_bar->setValue(0);
    m_bar->setTextVisible(false);
    m_bar->setFixedHeight(kBarHeight);
    m_bar->setStyleSheet(QStringLiteral(
        "QProgressBar { border: 1px solid #1f3a40; border-radius: 3px; background: #0b1214; }"
        "QProgressBar::chunk { background: #7ef6ff; border-radius: 2px; }"));
    bandLayout->addWidget(m_bar);

    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(frame);
    column->addWidget(band);

    const QSize size = sizeFor(available);
    setFixedSize(size);
    move(available.center() - QPoint(size.width() / 2, size.height() / 2));

    showProgress(QString::fromLatin1(kSteps[0].text), 0);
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
    showProgress(QString::fromLatin1(kSteps[size_t(index)].text),
                 kSteps[size_t(index)].progressAtStart);
}

void StartupSplash::finish()
{
    m_step = int(kSteps.size());
    showProgress(QStringLiteral("Ready"), kProgressMax);
}

QString StartupSplash::stepText() const
{
    return m_status->text();
}

int StartupSplash::progress() const
{
    return m_bar->value();
}

void StartupSplash::showProgress(const QString& text, int value)
{
    m_status->setText(text);
    m_bar->setValue(std::max(m_bar->value(), value));
    if (isVisible()) {
        repaint();
#if defined(Q_OS_MAC)
        flushSplashWindow(winId(), false);
#elif defined(Q_OS_LINUX) && defined(NEREUS_HAVE_XCB_SPLASH)
        flushSplashWindowX11(this, false);
#endif
    }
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
