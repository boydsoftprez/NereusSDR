// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-12-26 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 a window whose graphics device is lost makes a new one.

#include "GraphicsDeviceLoss.h"

#include <QtGlobal>

#if defined(Q_OS_WIN) && defined(NEREUS_GPU_SPECTRUM)

#include "core/LogCategories.h"

#include <QBackingStore>
#include <QEvent>
#include <QRhiWidget>
#include <QTimer>
#include <QWindow>
#include <qpa/qplatformbackingstore.h>
#include <rhi/qrhi.h>

namespace NereusSDR {

namespace {

// While the graphics card is still away no new device can be made; asked
// again this often.
constexpr int kRetryMs = 500;

void scheduleNewDevice(QWidget* window, int delayMs);

void makeNewDevice(QWidget* window)
{
    QBackingStore* store = window->backingStore();
    QWindow* handle = window->windowHandle();
    if (store == nullptr || store->handle() == nullptr || handle == nullptr) {
        return;
    }
    QPlatformBackingStore* platformStore = store->handle();
    const QRhi* current = platformStore->rhi(handle);
    if (current != nullptr && !current->isDeviceLost()) {
        return; // Several widgets saw the same loss; the first one's call did it.
    }
    if (current != nullptr && platformStore->rhi(handle)->isRecordingFrame()) {
        scheduleNewDevice(window, 0); // The frame in progress still uses it.
        return;
    }
    qCWarning(lcApp) << "The graphics device was lost; making a new one for"
                     << window->metaObject()->className();
    // Deletes the old QRhi, whose cleanup callbacks have each QRhiWidget
    // release what it made with it (Qt 6.11.0 QRhiWidgetPrivate::ensureRhi),
    // then makes another. No WindowAboutToChangeInternal first: that removes
    // those callbacks and leaves the widgets holding the old pointer.
    if (current != nullptr) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
        platformStore->graphicsDeviceReportedLost(handle);
#else
        platformStore->graphicsDeviceReportedLost();
#endif
    } else {
        // An earlier try left none, and Qt remakes only a device it had.
        QPlatformBackingStoreRhiConfig config(QPlatformBackingStoreRhiConfig::D3D11);
        platformStore->createRhi(handle, config);
    }
    const QRhi* fresh = platformStore->rhi(handle);
    if (fresh == nullptr || fresh->isDeviceLost()) {
        scheduleNewDevice(window, kRetryMs);
        return;
    }
    qCInfo(lcApp) << "The window has a new graphics device.";
    window->update();
    const auto gpuWidgets = window->findChildren<QRhiWidget*>();
    for (QRhiWidget* gpuWidget : gpuWidgets) {
        gpuWidget->update();
    }
}

void scheduleNewDevice(QWidget* window, int delayMs)
{
    QTimer::singleShot(delayMs, window, [window]() { makeNewDevice(window); });
}

bool deviceIsLost(const QWidget* window)
{
    const QBackingStore* store = window->backingStore();
    QWindow* handle = window->windowHandle();
    if (store == nullptr || store->handle() == nullptr || handle == nullptr) {
        return false;
    }
    const QRhi* current = store->handle()->rhi(handle);
    return current != nullptr && current->isDeviceLost();
}

} // namespace

void renewLostGraphicsDevice(QObject* receiver, const QEvent* event)
{
    const QEvent::Type type = event->type();
    if (type != QEvent::UpdateRequest && type != QEvent::Resize && type != QEvent::Expose) {
        return;
    }
    QWidget* widget = nullptr;
    if (receiver->isWidgetType()) {
        widget = static_cast<QWidget*>(receiver);
    } else if (receiver->isWindowType()) {
        const auto* window = static_cast<QWindow*>(receiver);
        if (window->handle() != nullptr) {
            widget = QWidget::find(window->winId());
        }
    }
    if (widget != nullptr && deviceIsLost(widget->window())) {
        makeNewDevice(widget->window());
    }
}

bool skipPaintOnLostGraphicsDevice(QRhiWidget* widget)
{
    QWidget* window = widget->window();
    if (!deviceIsLost(window)) {
        return false;
    }
    scheduleNewDevice(window, 0);
    return true;
}

} // namespace NereusSDR

#else

namespace NereusSDR {

void renewLostGraphicsDevice(QObject* receiver, const QEvent* event)
{
    Q_UNUSED(receiver);
    Q_UNUSED(event);
}

bool skipPaintOnLostGraphicsDevice(QRhiWidget* widget)
{
    Q_UNUSED(widget);
    return false;
}

} // namespace NereusSDR

#endif
