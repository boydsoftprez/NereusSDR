// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR GUI scheduling for Joe Torrey's (WD5Y) PA filter.
// Modification history (NereusSDR):
//   2026-12-21 - J.J. Boyd (KG4VCF), assisted by OpenAI Codex. Adapted the
//                status tile pacing from WD5Y's dc94e4a3a (#915).

#pragma once

#include "PaReadingSmoother.h"

#include <QElapsedTimer>
#include <QTimer>

#include <chrono>
#include <functional>
#include <optional>
#include <utility>

namespace NereusSDR {

// One per window. Only the PA tile consumes these values. The Core, log,
// setup pages and other instruments continue to use the model directly.
class PaRowDisplay final : public QObject {
public:
    struct Sample {
        std::optional<double> volts;
        std::optional<double> amps;
        std::optional<double> celsius;
        bool supply = false;
    };

    explicit PaRowDisplay(QObject* parent, std::function<void(const Sample&)> paint)
        : QObject(parent), m_paint(std::move(paint))
    {
        m_clock.start();
        m_timer.setSingleShot(true);
        m_timer.setTimerType(Qt::PreciseTimer);
        connect(&m_timer, &QTimer::timeout, this, &PaRowDisplay::publish);
    }

    void reset()
    {
        m_timer.stop();
        m_lastPaintNs.reset();
        m_voltage.reset();
        m_current.reset();
    }

    void submit(const Sample& raw)
    {
        // Never mix PA drain and PSU readings. A missing sensor or stale
        // remote sample must clear immediately, even during a pending paint.
        if (raw.supply != m_raw.supply
            || raw.volts.has_value() != m_raw.volts.has_value()
            || raw.amps.has_value() != m_raw.amps.has_value()
            || raw.celsius.has_value() != m_raw.celsius.has_value()) {
            reset();
        }
        m_lastSampleNs = m_clock.nsecsElapsed();
        m_raw = raw;
        m_filtered = raw;
        if (raw.volts && !raw.supply) {
            m_filtered.volts = m_voltage.smooth(*raw.volts, m_lastSampleNs);
        }
        if (raw.amps) {
            m_filtered.amps = m_current.smooth(*raw.amps, m_lastSampleNs);
        }
        if (!m_timer.isActive()) {
            publish();
        }
    }

private:
    // WD5Y dc94e4a3a: pace dense telemetry at 10 Hz. Count from the
    // actual paint, including the trailing one after a burst.
    static constexpr std::chrono::milliseconds kPaintInterval{100};

    void publish()
    {
        const qint64 now = m_clock.nsecsElapsed();
        if (m_lastPaintNs) {
            const auto elapsed = std::chrono::nanoseconds(now - *m_lastPaintNs);
            if (elapsed < kPaintInterval) {
                m_timer.start(std::chrono::ceil<std::chrono::milliseconds>(kPaintInterval - elapsed));
                return;
            }
        }

        // Model notifications can stop when the input becomes steady.
        // Finish on the actual last reading, even without another signal.
        if (now - m_lastSampleNs > PaReadingSmoother::kDefaultMaxGapNs) {
            m_filtered = m_raw;
        } else if (m_filtered.volts != m_raw.volts || m_filtered.amps != m_raw.amps) {
            m_timer.start(kPaintInterval);
        }
        m_lastPaintNs = now;
        m_paint(m_filtered);
    }

    QElapsedTimer m_clock;
    QTimer m_timer;
    std::function<void(const Sample&)> m_paint;
    PaReadingSmoother m_voltage;
    PaReadingSmoother m_current;
    Sample m_raw;
    Sample m_filtered;
    qint64 m_lastSampleNs = 0;
    std::optional<qint64> m_lastPaintNs;
};

} // namespace NereusSDR
