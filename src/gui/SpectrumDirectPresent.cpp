// no-port-check: NereusSDR-original. See SpectrumDirectPresent.h.
// Modification history (NereusSDR):
//   2027-01-01 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

#include "SpectrumDirectPresent.h"

#include "core/LogCategories.h"

#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QPointer>
#include <QWidget>

#if defined(Q_OS_WIN) && defined(NEREUS_GPU_SPECTRUM) && defined(NEREUS_HAVE_WIDGETS_PRIVATE)
#define NEREUS_SPECTRUM_DIRECT_PRESENT 1
#include <QBackingStore>
#include <QRhiWidget>
#include <QWindow>
#include <QtWidgets/private/qwidget_p.h>
#include <qpa/qplatformbackingstore.h>
#include <rhi/qrhi.h>
#endif

namespace NereusSDR {

#ifdef NEREUS_SPECTRUM_DIRECT_PRESENT
namespace {

// NEREUS_TRACE_PAINT_RATES: pictures shown alone and left to the window.
void tracePicture(bool alone)
{
    static const bool on = qEnvironmentVariableIntValue("NEREUS_TRACE_PAINT_RATES") != 0;
    if (!on) {
        return;
    }
    constexpr qint64 kWindowMs = 10'000;
    static QElapsedTimer window;
    static int aloneCount = 0;
    static int withWindowCount = 0;
    if (!window.isValid()) {
        window.start();
    }
    ++(alone ? aloneCount : withWindowCount);
    if (window.elapsed() >= kWindowMs) {
        qCInfo(lcSpectrum) << "SPECTRUM_PICTURES alone" << aloneCount
                           << "with the window" << withWindowCount
                           << "in ms" << window.elapsed();
        aloneCount = 0;
        withWindowCount = 0;
        window.start();
    }
}

} // namespace
#endif

bool presentSpectrumDirectly(QRhiWidget* spectrum)
{
#ifndef NEREUS_SPECTRUM_DIRECT_PRESENT
    Q_UNUSED(spectrum);
    return false;
#else
    static const bool off = qEnvironmentVariableIntValue("NEREUS_SPECTRUM_WINDOW_REFRESH") != 0;
    static bool presenting = false;
    if (off || presenting || !spectrum || !spectrum->isVisible()
        || !spectrum->updatesEnabled() || spectrum->size().isEmpty()) {
        return false;
    }
    QWidget* const top = spectrum->window();
    QWindow* const window = spectrum->windowHandle();
    if (!top || top->isMinimized() || top->paintingActive() || spectrum->paintingActive()
        || !top->testAttribute(Qt::WA_Mapped) || !window || !window->handle()
        || !window->isExposed()) {
        return false;
    }
    QBackingStore* const store = top->backingStore();
    if (!store || !store->handle() || store->size() != top->size()) {
        return false; // Before the first refresh, or a resize is still to be painted.
    }
    QPlatformBackingStore* const platformStore = store->handle();
    QRhi* const rhi = platformStore->rhi(window);
    QWidgetPrivate* const widget = QWidgetPrivate::get(spectrum);
    if (!rhi || rhi->isDeviceLost() || rhi->isRecordingFrame() || !widget->usesRhiFlush) {
        return false;
    }
    if (widget->inDirtyList) {
        // The window has been asked to redraw the spectrum: a flag moved, say.
        // Shown alone, its S-meter bar and marker line would be at the new
        // place and the flag still at the old one.
        tracePicture(false);
        WindowRefreshGovernor::forWindow(top)->letRefreshThrough();
        return true;
    }

    const QPointer<QRhiWidget> guard(spectrum);
    presenting = true;
    widget->sendPaintEvent(spectrum->rect());
    presenting = false;
    // Painting runs the spectrum's own slots: it may have gone, moved to
    // another window or lost the device meanwhile.
    if (!guard) {
        return true;
    }
    if (spectrum->window() != top || spectrum->windowHandle() != window
        || top->backingStore() != store || store->handle() != platformStore
        || platformStore->rhi(window) != rhi || rhi->isDeviceLost()) {
        return false;
    }
    const QWidgetPrivate::TextureData texture = widget->texture();
    if (!texture.textureLeft) {
        return false;
    }

    const QPoint offset = spectrum->mapTo(top, QPoint());
    QPlatformTextureList textures;
    textures.appendTexture(spectrum, texture.textureLeft, texture.textureRight,
                           QRect(offset, spectrum->size()), widget->clipRect(),
                           widget->textureListFlags());
    presenting = true;
    QWidgetPrivate::sendComposeStatus(spectrum, false);
    const QPlatformBackingStore::FlushResult result = platformStore->rhiFlush(
        window, spectrum->devicePixelRatio(), QRegion(), offset, &textures,
        spectrum->testAttribute(Qt::WA_TranslucentBackground));
    if (guard) {
        QWidgetPrivate::sendComposeStatus(spectrum, true);
    }
    presenting = false;
    if (!guard) {
        return true;
    }
    if (result != QPlatformBackingStore::FlushSuccess) {
        return false;
    }
    tracePicture(true);
    WindowRefreshGovernor::forWindow(top)->noteSpectrumPresented();
    return true;
#endif
}

WindowRefreshGovernor* WindowRefreshGovernor::find(const QWidget* top)
{
    const QObjectList children = top->children();
    for (QObject* child : children) {
        if (auto* governor = dynamic_cast<WindowRefreshGovernor*>(child)) {
            return governor;
        }
    }
    return nullptr;
}

WindowRefreshGovernor* WindowRefreshGovernor::forWindow(QWidget* top)
{
    if (WindowRefreshGovernor* governor = find(top)) {
        return governor;
    }
    return new WindowRefreshGovernor(top); // Owned by top.
}

void WindowRefreshGovernor::refreshNow(const QWidget* widget)
{
    if (WindowRefreshGovernor* governor = find(widget->window())) {
        governor->letRefreshThrough();
    }
}

void WindowRefreshGovernor::letRefreshThrough()
{
    m_gapMs = 0;
    if (m_held.isActive()) {
        refresh();
    }
}

WindowRefreshGovernor::WindowRefreshGovernor(QWidget* top)
    : QObject(top), m_top(top)
{
    m_held.setSingleShot(true);
    m_held.setTimerType(Qt::PreciseTimer);
    connect(&m_held, &QTimer::timeout, this, &WindowRefreshGovernor::refresh);
    top->installEventFilter(this);
}

void WindowRefreshGovernor::startGapForTest(qint64 gapMs)
{
    m_gapMs = gapMs;
    m_sinceRefresh.start();
}

bool WindowRefreshGovernor::eventFilter(QObject* receiver, QEvent* event)
{
    if (receiver != m_top || event->type() != QEvent::UpdateRequest || m_refreshing) {
        return false;
    }
    const bool spectrumIsLive = m_sincePresent.isValid() && m_sincePresent.elapsed() < kIdleMs;
    if (spectrumIsLive && m_top->isVisible() && !QCoreApplication::closingDown()
        && QGuiApplication::mouseButtons() == Qt::NoButton && m_sinceRefresh.isValid()) {
        const qint64 waitMs = m_gapMs - m_sinceRefresh.elapsed();
        if (waitMs > 0) {
            if (!m_held.isActive()) {
                m_held.start(int(waitMs));
            }
            return true;
        }
    }
    refresh();
    return true;
}

void WindowRefreshGovernor::refresh()
{
    m_held.stop();
    const QPointer<WindowRefreshGovernor> guard(this);
    QElapsedTimer took;
    took.start();
    m_refreshing = true;
    QEvent update(QEvent::UpdateRequest);
    QCoreApplication::sendEvent(m_top, &update);
    if (!guard) {
        return;
    }
    m_refreshing = false;
    m_gapMs = gapAfterMs(took.elapsed());
    m_sinceRefresh.start();
}

} // namespace NereusSDR
