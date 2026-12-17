// no-port-check: NereusSDR-original. Group desktop repaints at native refresh.
// Modification history (NereusSDR):
//   2026-12-14 - J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#pragma once

#include <QCoreApplication>
#include <QEvent>
#include <QPointer>
#include <QTimer>
#include <QWidget>
#include <QWindow>

namespace NereusSDR {

// Several independently animated QRhiWidgets share one backing store. A
// flush for each can leave the GUI waiting for the next Metal drawable
// instead of draining media and control events. Keep Qt's dirty regions
// intact until QWindow signals a refresh opportunity. No new frame clock
// or change to the audio timestamps, trace cadence or waterfall row queue.
class WindowUpdatePacer final : public QObject {
public:
    explicit WindowUpdatePacer(QWidget* top)
        : QObject(top), m_top(top)
    {
        // Expose changes or a replaced native window can lose a refresh.
        // Complete the pending update even if the display link goes idle.
        constexpr int kFallbackMs = 50;
        m_fallback.setSingleShot(true);
        m_fallback.setInterval(kFallbackMs);
        connect(&m_fallback, &QTimer::timeout, this, &WindowUpdatePacer::flush);
        top->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject* receiver, QEvent* event) override
    {
        if (event->type() != QEvent::UpdateRequest || event == m_delivery) {
            return false;
        }
        if (receiver != m_top) {
            if (receiver == m_window && m_fallback.isActive()) {
                // QWidgetWindow forwards this event to the widget. We
                // deliver it in flush(), so forwarding it again would
                // schedule another refresh even after painting stops.
                flush();
                return true;
            }
            return false;
        }
        QWindow* window = m_top->windowHandle();
        if (!window || !window->isExposed() || !m_top->isVisible()
            || QCoreApplication::closingDown()) {
            m_fallback.stop();
            return false;
        }
        if (window != m_window) {
            if (m_window) { m_window->removeEventFilter(this); }
            m_window = window;
            window->installEventFilter(this);
            m_fallback.stop();
        }
        if (!m_fallback.isActive()) {
            m_fallback.start();
            window->requestUpdate();
        }
        return true;
    }

private:
    void flush()
    {
        m_fallback.stop();
        QEvent update(QEvent::UpdateRequest);
        const QPointer<WindowUpdatePacer> guard(this);
        m_delivery = &update;
        QCoreApplication::sendEvent(m_top, &update);
        if (guard) { m_delivery = nullptr; }
    }

    QWidget* const m_top;
    QPointer<QWindow> m_window;
    QTimer m_fallback;
    const QEvent* m_delivery = nullptr;
};

} // namespace NereusSDR
