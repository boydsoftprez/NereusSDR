// no-port-check: NereusSDR-original WaveNode / HF-Auto container panels.
#include "HelperContent.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "core/AppSettings.h"
#include "core/mmio/ExternalVariableEngine.h"
#include "core/mmio/MmioEndpoint.h"
#include "gui/HelperApps.h"
#include "gui/AmpViewWindow.h"
#include "models/RadioModel.h"
#include "core/TxSliceArbiter.h"
#include "core/WdspTypes.h"
#include "models/SliceModel.h"
#include <QApplication>
#include <QCheckBox>
#include <QDebug>
#include <QElapsedTimer>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QFont>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QHostAddress>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QPolygonF>
#include <QPushButton>
#include <QShowEvent>
#include <QHideEvent>
#include <QTimer>
#include <QtEndian>
#include <QUdpSocket>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <complex>
#include <deque>
#include <vector>

namespace NereusSDR {
namespace {

class HelperPanel : public QWidget {
    Q_OBJECT
public:
    HelperPanel(HelperApps::Helper helper, QWidget* parent, bool preview)
        : QWidget(parent), m_helper(helper), m_preview(preview)
    {
        const bool wave = helper == HelperApps::Helper::WaveNode;
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(6, 6, 6, 6);
        layout->setSpacing(4);

        auto* title = new QLabel(wave ? tr("WaveNode") : tr("HF-Auto"), this);
        QFont titleFont = title->font();
        titleFont.setBold(true);
        title->setFont(titleFont);
        layout->addWidget(title);

        m_status = new QLabel(this);
        m_status->setWordWrap(true);
        layout->addWidget(m_status);

        m_values = new QLabel(this);
        m_values->setWordWrap(true);
        layout->addWidget(m_values);

        auto* buttons = new QHBoxLayout;
        m_start = new QPushButton(tr("Start"), this);
        m_stop = new QPushButton(tr("Stop"), this);
        buttons->addWidget(m_start);
        buttons->addWidget(m_stop);
        buttons->addStretch(1);
        layout->addLayout(buttons);
        if (wave) {
            // The WaveNode USB helper is independent: there is nothing here
            // to start or stop, only its UDP feed to listen for.
            m_start->hide();
            m_stop->hide();
        }

        connect(m_start, &QPushButton::clicked, this, [this] { startHelper(); });
        connect(m_stop, &QPushButton::clicked, this,
                [this] { HelperApps::instance().stop(m_helper); refresh(); });
        connect(&HelperApps::instance(), &HelperApps::runningChanged, this,
                [this](HelperApps::Helper helper, bool) { if (helper == m_helper) { refresh(); } });
        connect(&HelperApps::instance(), &HelperApps::fault, this,
                [this](HelperApps::Helper helper, const QString& reason) {
            if (helper != m_helper) { return; }
            m_fault = reason;
            refresh();
        });

        m_timer.setInterval(1000);
        connect(&m_timer, &QTimer::timeout, this, [this] { refresh(); });

        refresh();
        if (!m_preview) {
            // The container is the selection: placing it starts the helper.
            QTimer::singleShot(0, this, [this] { startHelper(); });
            m_timer.start();
        }
    }

private:
    void startHelper()
    {
        if (m_preview) { return; }
        const HelperApps& helpers = HelperApps::instance();
        Q_UNUSED(helpers)
        QString error;
        if (!HelperApps::instance().start(m_helper, &error)) {
            m_fault = error;
        }
        refresh();
    }

    void refresh()
    {
        const HelperApps& helpers = HelperApps::instance();
        const bool wave = m_helper == HelperApps::Helper::WaveNode;
        const bool running = helpers.isRunning(m_helper);
        if (!m_preview && m_start && !wave) { m_start->setEnabled(!running); }
        if (!m_preview && m_stop && !wave) { m_stop->setEnabled(running); }
        QString status;
        if (wave) {
            status = running ? tr("Receiving data (independent helper)")
                             : tr("Waiting for WaveNodeUsb.exe");
        } else {
            status = running ? tr("Running") : tr("Stopped");
            if (!m_fault.isEmpty()) { status = tr("Fault: %1").arg(m_fault); }
        }
        if (m_status) {
            m_status->setText(status);
            m_status->setStyleSheet((!wave && !m_fault.isEmpty())
                ? QStringLiteral("color: #ff8080;")
                : QStringLiteral("color: #c8d8e8;"));
        }
        if (!m_values) { return; }
        MmioEndpoint* endpoint = ExternalVariableEngine::instance()
                                     .endpointByFourChar(wave ? QStringLiteral("Zjjg")
                                                              : QStringLiteral("QxG4"));
        if (!endpoint) {
            m_values->setText(tr("No data source."));
            return;
        }
        const auto number = [endpoint](const char* name, int decimals) {
            const QVariant value = endpoint->valueForName(QLatin1String(name));
            return value.isValid() ? QString::number(value.toDouble(), 'f', decimals)
                                   : QStringLiteral("\u2014");
        };
        const auto text = [endpoint](const char* name) {
            const QVariant value = endpoint->valueForName(QLatin1String(name));
            return value.isValid() ? value.toString() : QStringLiteral("\u2014");
        };
        if (wave) {
            m_values->setText(tr("PW %1 W   SWR %2   %3   %4")
                                  .arg(number("fwdpwr", 1), number("swr", 2),
                                       text("band"), number("tempC1", 1) + tr(" C")));
        } else {
            m_values->setText(tr("%1   %2   C=%3  L=%4  IMP=%5")
                                  .arg(text("ModeDescription"), text("DisplayedFrequency"),
                                       text("DisplayedValueC"), text("DisplayedValueL"),
                                       text("LoadImpeadance")));
        }
    }

    HelperApps::Helper m_helper;
    bool m_preview = false;
    QLabel* m_status = nullptr;
    QLabel* m_values = nullptr;
    QPushButton* m_start = nullptr;
    QPushButton* m_stop = nullptr;
    QString m_fault;
    QTimer m_timer;
};

// --- Amp-Out spectrum -------------------------------------------------------
//
// The WN-2 sends 1050-byte fast-sample frames (1045 8-bit samples) for its
// scope/analyser.  WaveNodeUsb forwards them as UDP "WNFS" packets (seq,
// count, samples) on FastSamples/Port.  This panel FFTs the selected
// amp-out channel and draws the result centred on the carrier (0 Hz), so
// the transmit signal and its IMD products are symmetric around the middle.
// NereusSDR-original; the WN-2 frame layout is the vendor's published
// "WaveNode USB Data Format Rev.3" description.

constexpr int kWnFastSamples = 1045;
constexpr int kWnFftSize = 2048;
constexpr double kWnDefaultRate = 40000.0;
constexpr double kWnMinDb = -100.0;
// The radio and the WaveNode's fast sampler settle after a key: a DC/noise
// burst that a per-bin max hold would otherwise keep for the whole PTT. The
// capture starts only after this much of the transmission has gone by.
constexpr qint64 kWnTxSettleMs = 500;

// Third-order intermodulation readout for the output spectrum.  The panel
// plots its trace folded around 0 Hz (|offset from carrier|), so the two
// tones and their products are located by absolute offset.  Levels are dBc
// relative to the stronger of the two tones.  The overlay only draws on top
// of the trace; it never changes the waveform or its data path.
struct Imd3Readout {
    bool valid = false;
    double tone1Hz = 0.0;
    double tone2Hz = 0.0;
    double lowHz = 0.0;          // |2*f1 - f2|
    double highHz = 0.0;         // |2*f2 - f1|
    double lowDb = 0.0;
    double highDb = 0.0;
    bool lowVisible = false;     // product falls inside the current view
    bool highVisible = false;
    double worstDb() const { return std::max(lowDb, highDb); }
};

// Voice/CW/AM cleanliness readout. IMD3 is only meaningful with two tones;
// for every other mode the useful number is how far the worst out-of-band
// shoulder sits below the strongest in-band component. Levels are dBc
// relative to that in-band peak.
struct OutputQuality {
    bool valid = false;
    double shoulderDb = 0.0;     // worst out-of-band product, dBc
    double worstHz = 0.0;        // where that product sits
    double inBandLowHz = 0.0;
    double inBandHighHz = 0.0;
};

void fftInPlace(std::vector<std::complex<float>>& a)
{
    const std::size_t n = a.size();
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) { j ^= bit; }
        j ^= bit;
        if (i < j) { std::swap(a[i], a[j]); }
    }
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const float angle = -2.0f * 3.14159265358979323846f / float(len);
        const std::complex<float> step(std::cos(angle), std::sin(angle));
        for (std::size_t i = 0; i < n; i += len) {
            std::complex<float> w(1.0f, 0.0f);
            for (std::size_t j = 0; j < len / 2; ++j) {
                const std::complex<float> u = a[i + j];
                const std::complex<float> v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= step;
            }
        }
    }
}

class SpectrumPlot : public QWidget {
public:
    explicit SpectrumPlot(QWidget* parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(170);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    void setWaitingOnTx(bool on)
    {
        if (m_waitingOnTx == on) { return; }
        m_waitingOnTx = on;
        update();
    }

    void setData(const std::vector<float>& db, const std::vector<float>& peak,
                 double spanHz, double sampleRateHz, int view, bool demo,
                 double floorDb, const QString& caption, const QString& status,
                 const Imd3Readout& imd3, const OutputQuality& quality)
    {
        m_db = db;
        m_peak = peak;
        m_spanHz = spanHz > 0.0 ? spanHz : 20000.0;
        m_rate = sampleRateHz > 0.0 ? sampleRateHz : kWnDefaultRate;
        m_view = view;
        m_floorDb = std::clamp(floorDb, -120.0, -20.0);
        m_demo = demo;
        m_caption = caption;
        m_status = status;
        m_imd3 = imd3;
        m_quality = quality;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), QColor(8, 12, 18));

        const QRectF plot = QRectF(rect()).adjusted(46.0, 22.0, -10.0, -22.0);
        if (plot.width() < 20.0 || plot.height() < 20.0) { return; }

        const QColor grid(38, 56, 74);
        const QColor axis(120, 150, 175);
        const QColor trace(64, 196, 255);
        const QColor peakColour(255, 176, 64);
        const QColor captionColour(200, 216, 232);

        p.fillRect(plot, QColor(4, 8, 13));
        p.setPen(QPen(grid, 1.0));
        p.drawRect(plot);

        // Horizontal dB grid: 0 at the top, the selected floor at the bottom.
        for (int db = 0; db >= int(m_floorDb); db -= 20) {
            const double y = plot.top() + (0.0 - db) / (0.0 - m_floorDb) * plot.height();
            p.setPen(QPen(db == 0 ? axis : grid, 1.0));
            p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
            p.setPen(QPen(axis, 1.0));
            p.drawText(QRectF(0.0, y - 8.0, plot.left() - 4.0, 16.0),
                       Qt::AlignRight | Qt::AlignVCenter, QString::number(db));
        }

        // Vertical frequency grid, labels in kHz. The view decides where the
        // carrier (0 Hz) sits: centre for AM/CW, the left edge for USB, the
        // right edge for LSB. The one-sided views show the real sideband
        // instead of mirroring it into a false second side.
        for (int i = 0; i <= 8; ++i) {
            const double x = plot.left() + plot.width() * i / 8.0;
            const bool carrierLine = (m_view == 1) ? (i == 0)
                                   : (m_view == 2) ? (i == 8)
                                                   : (i == 4);
            p.setPen(QPen(carrierLine ? axis : grid, 1.0));
            p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
            double hz = 0.0;
            if (m_view == 1) {
                hz = m_spanHz * i / 8.0;
            } else if (m_view == 2) {
                hz = -m_spanHz + m_spanHz * i / 8.0;
            } else {
                hz = -m_spanHz / 2.0 + m_spanHz * i / 8.0;
            }
            // Keep a decimal when the grid step is not a whole kHz, so a
            // 20 kHz span shows -17.5k / -12.5k / -7.5k instead of rounding
            // them to -18k / -13k / -8k.
            const bool fractional = std::abs(hz / 1000.0
                - std::round(hz / 1000.0)) > 0.001;
            const QString label = QString::number(hz / 1000.0, 'f',
                                                  fractional ? 1 : 0) + tr("k");
            p.setPen(QPen(axis, 1.0));
            p.drawText(QRectF(x - 28.0, plot.bottom() + 2.0, 56.0, 16.0),
                       Qt::AlignHCenter | Qt::AlignVCenter, label);
        }

        if (m_waitingOnTx) {
            QFont note = font();
            note.setBold(true);
            note.setPointSize(std::max(14, height() / 26));
            p.setFont(note);
            p.setPen(QPen(QColor(255, 198, 110)));
            p.drawText(plot, Qt::AlignCenter, tr("WAITING ON TX"));
        } else if (m_db.empty()) {
            p.setPen(QPen(captionColour, 1.0));
            p.drawText(plot, Qt::AlignCenter, tr("Waiting for output samples"));
        } else {
            const int bins = int(m_db.size());
            const auto pointFor = [&](int column, const std::vector<float>& values) {
                const double t = double(column) / double(std::max(1, int(plot.width()) - 1));
                double offsetHz = 0.0;
                if (m_view == 1) {
                    offsetHz = t * m_spanHz;                 // USB: 0 at left
                } else if (m_view == 2) {
                    offsetHz = (t - 1.0) * m_spanHz;         // LSB: 0 at right
                } else {
                    offsetHz = (t - 0.5) * m_spanHz;         // AM/CW: 0 at centre
                }
                const double absHz = std::abs(offsetHz);
                int bin = int(std::lround(absHz * kWnFftSize / m_rate));
                bin = std::clamp(bin, 0, bins - 1);
                const double db = std::clamp(double(values[std::size_t(bin)]), m_floorDb, 0.0);
                const double y = plot.top() + (0.0 - db) / (0.0 - m_floorDb) * plot.height();
                return QPointF(plot.left() + column, y);
            };

            const int columns = std::max(2, int(plot.width()));
            QPainterPath fill;
            fill.moveTo(plot.left(), plot.bottom());
            QPolygonF curve;
            curve.reserve(columns);
            for (int column = 0; column < columns; ++column) {
                const QPointF pt = pointFor(column, m_db);
                curve.append(pt);
                fill.lineTo(pt);
            }
            fill.lineTo(plot.right(), plot.bottom());
            fill.closeSubpath();
            QColor fillColour = trace;
            fillColour.setAlpha(45);
            p.fillPath(fill, fillColour);

            p.setPen(QPen(trace, 1.2));
            p.drawPolyline(curve);

            if (!m_peak.empty()) {
                QPolygonF peakCurve;
                peakCurve.reserve(columns);
                for (int column = 0; column < columns; ++column) {
                    peakCurve.append(pointFor(column, m_peak));
                }
                QColor peakLine = peakColour;
                peakLine.setAlpha(190);
                p.setPen(QPen(peakLine, 1.0, Qt::DashLine));
                p.drawPolyline(peakCurve);
            }

            // IMD3 overlay: markers only, drawn after (on top of) the trace.
            // The trace itself is never modified. On voice/CW/AM the corner
            // shows the out-of-band Shoulder instead.
            if (m_imd3.valid) { drawImd3(p, plot); }
            else if (m_quality.valid) { drawQuality(p, plot); }
        }

        p.setPen(QPen(captionColour, 1.0));
        QFont small = p.font();
        small.setPointSizeF(std::max(7.5, small.pointSizeF() - 1.0));
        p.setFont(small);
        p.drawText(QRectF(plot.left() + 6.0, 3.0, plot.width() - 12.0, 16.0),
                   Qt::AlignLeft | Qt::AlignVCenter, m_caption);
        if (m_demo) {
            p.setPen(QPen(QColor(255, 210, 80), 1.0));
            p.drawText(QRectF(plot.right() - 60.0, 3.0, 56.0, 16.0),
                       Qt::AlignRight | Qt::AlignVCenter, tr("DEMO"));
        }
    }

private:
    // Draws the two IMD3 products at their display positions.  Centred view
    // mirrors the folded trace, so a product appears on both sides; USB/LSB
    // show one side only.  A ring sits on the trace point with a short stem
    // and a tag next to it; nothing is drawn across the waveform.
    void drawImd3(QPainter& p, const QRectF& plot) const
    {
        const QColor imd(255, 94, 203);
        // Corner summary: the worse of the two products, the usual single
        // IMD3 figure to quote.  Kept inside the plot so the crowded control
        // row cannot squeeze it against the Peak label.
        const QString summary = tr("IMD3 %1 dBc")
                                    .arg(m_imd3.worstDb(), 0, 'f', 1);
        {
            QFont summaryFont = font();
            summaryFont.setBold(true);
            p.setFont(summaryFont);
            QFontMetrics sfm(summaryFont);
            const double sw = double(sfm.horizontalAdvance(summary)) + 12.0;
            const double sh = double(sfm.height()) + 4.0;
            // Keep the summary on the side away from the carrier, where the
            // tones and their skirts are tallest: LSB has 0 Hz at the right,
            // USB at the left, centred is symmetric.
            const double x = (m_view == 2) ? plot.left() + 4.0
                                            : plot.right() - sw - 4.0;
            const QRectF box(x, plot.top() + 4.0, sw, sh);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(8, 12, 18, 215));
            p.drawRect(box);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(imd, 1.0));
            p.drawText(box, Qt::AlignCenter, summary);
        }
        QFont f = font();
        f.setPointSizeF(std::max(7.0, f.pointSizeF() - 1.5));
        p.setFont(f);
        const auto yFor = [&](double db) {
            const double d = std::clamp(db, m_floorDb, 0.0);
            return plot.top() + (0.0 - d) / (0.0 - m_floorDb) * plot.height();
        };
        const auto columns = [&](double hz, double xs[2], int& count) {
            count = 0;
            const double a = std::abs(hz);
            if (m_view == 1) {
                if (a > m_spanHz) { return; }
                xs[count++] = plot.left() + a / m_spanHz * plot.width();
            } else if (m_view == 2) {
                if (a > m_spanHz) { return; }
                xs[count++] = plot.right() - a / m_spanHz * plot.width();
            } else {
                if (a > m_spanHz * 0.5) { return; }
                xs[count++] = plot.left() + (0.5 + a / m_spanHz) * plot.width();
                xs[count++] = plot.left() + (0.5 - a / m_spanHz) * plot.width();
            }
        };
        const auto marker = [&](double hz, double db, const QString& tag) {
            double xs[2] = {0.0, 0.0};
            int count = 0;
            columns(hz, xs, count);
            if (count == 0) { return; }
            const double y = yFor(db);
            for (int i = 0; i < count; ++i) {
                p.setPen(QPen(imd, 1.4));
                p.setBrush(QColor(8, 12, 18));
                p.drawEllipse(QPointF(xs[i], y), 3.5, 3.5);
                p.drawLine(QPointF(xs[i], std::min(y + 5.0, plot.bottom())),
                           QPointF(xs[i], std::min(y + 11.0, plot.bottom())));
            }
            QFontMetrics fm(f);
            const double w = double(fm.horizontalAdvance(tag)) + 8.0;
            const double h = double(fm.height()) + 2.0;
            QRectF box(xs[0] + 6.0, y - h - 4.0, w, h);
            if (box.right() > plot.right()) { box.moveRight(plot.right() - 2.0); }
            if (box.left() < plot.left()) { box.moveLeft(plot.left() + 2.0); }
            if (box.top() < plot.top()) { box.moveTop(y + 6.0); }
            if (box.bottom() > plot.bottom()) { box.moveTop(y - h - 4.0); }
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(8, 12, 18, 210));
            p.drawRect(box);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(imd, 1.0));
            p.drawText(box, Qt::AlignCenter, tag);
        };
        if (m_imd3.lowVisible) {
            marker(m_imd3.lowHz, m_imd3.lowDb,
                   tr("2f1-f2 %1").arg(m_imd3.lowDb, 0, 'f', 1));
        }
        if (m_imd3.highVisible) {
            marker(m_imd3.highHz, m_imd3.highDb,
                   tr("2f2-f1 %1").arg(m_imd3.highDb, 0, 'f', 1));
        }
    }

    // Voice/CW/AM cleanliness: the worst out-of-band component relative to
    // the strongest in-band one. Read-only, in the same corner as IMD3.
    void drawQuality(QPainter& p, const QRectF& plot) const
    {
        const QColor colour(126, 231, 135);
        const QString summary = tr("Shoulder %1 dB")
                                    .arg(m_quality.shoulderDb, 0, 'f', 1);
        QFont f = font();
        f.setBold(true);
        p.setFont(f);
        QFontMetrics fm(f);
        const double sw = double(fm.horizontalAdvance(summary)) + 12.0;
        const double sh = double(fm.height()) + 4.0;
        const double x = (m_view == 2) ? plot.left() + 4.0
                                        : plot.right() - sw - 4.0;
        const QRectF box(x, plot.top() + 4.0, sw, sh);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(8, 12, 18, 215));
        p.drawRect(box);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(colour, 1.0));
        p.drawText(box, Qt::AlignCenter, summary);
    }

    std::vector<float> m_db;
    std::vector<float> m_peak;
    double m_spanHz = 20000.0;
    double m_rate = kWnDefaultRate;
    int m_view = 0;               // 0 centred, 1 USB (0 left), 2 LSB (0 right)
    double m_floorDb = -100.0;
    bool m_demo = false;
    bool m_waitingOnTx = false;
    Imd3Readout m_imd3;
    OutputQuality m_quality;
    QString m_caption;
    QString m_status;
};

class WaveNodeSpectrumPanel : public QWidget {
    Q_OBJECT
public:
    explicit WaveNodeSpectrumPanel(QWidget* parent = nullptr, bool preview = false)
        : QWidget(parent), m_preview(preview)
    {
        setObjectName(QStringLiteral("WaveNodeOutputSpectrumPanel"));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        buildUi();
        loadSettings();

        if (!m_preview) {
            m_socket = new QUdpSocket(this);
            m_socket->bind(QHostAddress::LocalHost, quint16(m_port),
                           QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
            connect(m_socket, &QUdpSocket::readyRead, this, &WaveNodeSpectrumPanel::readPending);
            m_powerTimer = new QTimer(this);
            m_powerTimer->setInterval(500);
            connect(m_powerTimer, &QTimer::timeout, this, &WaveNodeSpectrumPanel::tickPower);
            m_powerTimer->start();
            m_demoTimer = new QTimer(this);
            m_demoTimer->setInterval(100);
            connect(m_demoTimer, &QTimer::timeout, this, &WaveNodeSpectrumPanel::tickDemo);
            if (m_demo->isChecked()) { m_demoTimer->start(); }

            // Hold is a capture of the transmitted waveform, not a live max:
            // it arms and clears on the TX rising edge, accumulates while the
            // radio is keyed (or the TX audio check runs), then freezes at
            // unkey and stays on screen until the next transmission or Reset,
            // the way the WaveNode and HF-Auto value holds behave.
            if (qApp != nullptr) {
                QObject* object = qApp->property("nereus.radioModel").value<QObject*>();
                if (auto* radio = qobject_cast<RadioModel*>(object)) {
                    m_radio = radio;
                    const auto onTxState = [this](bool active) {
                        if (active) {
                            if (!m_txSeqActive) {
                                m_txSeqActive = true;
                                m_holdDb.clear();
                                m_holdCaptured = false;
                                m_peakDb.clear();
                                m_lastTxDb.clear();
                                m_imd3 = Imd3Readout{};
                                // The first frames after a key carry the radio
                                // and the fast sampler settling (a DC step the
                                // Hann window smears into a broad "mushroom"
                                // across the span). A max-hold would keep that
                                // shape for the whole capture, so nothing is
                                // captured until the burst has passed.
                                m_txClock.start();
                                m_txLogFrames = 0;
                                m_holdFrames = 0;
                                m_peakFrames = 0;
                            }
                        } else if (m_txSeqActive) {
                            m_txSeqActive = false;
                            m_txClock.invalidate();
                            if (m_hold->isChecked() && m_holdFrames > 0
                                && !m_holdDb.empty()) {
                                m_holdCaptured = true;
                            }
                        }
                        if (!m_run->isChecked()) { rebuild(); }
                        else if (m_plot) { m_plot->update(); }
                    };
                    connect(radio, &RadioModel::transmittingChanged, this,
                            [this, onTxState](bool transmitting) {
                        m_txMox = transmitting;
                        onTxState(m_txMox || m_txCheck);
                    });
                    connect(radio, &RadioModel::txAudioCheckActiveChanged, this,
                            [this, onTxState](bool active) {
                        m_txCheck = active;
                        onTxState(m_txMox || m_txCheck);
                    });
                }
            }
        }
        applyControls();
        tickPower();
    }

    QSize sizeHint() const override { return QSize(720, 420); }
    QSize minimumSizeHint() const override { return QSize(320, 120); }

protected:
    void showEvent(QShowEvent* event) override
    {
        QWidget::showEvent(event);
        if (!m_preview) {
            sendCommands();
            if (m_powerTimer) { m_powerTimer->start(); }
            if (m_demo->isChecked() && m_demoTimer) { m_demoTimer->start(); }
        }
    }

    void hideEvent(QHideEvent* event) override
    {
        QWidget::hideEvent(event);
        if (m_powerTimer) { m_powerTimer->stop(); }
        if (m_demoTimer) { m_demoTimer->stop(); }
    }

private:
    void buildUi()
    {
        auto* outer = new QVBoxLayout(this);
        outer->setContentsMargins(2, 2, 2, 2);
        outer->setSpacing(1);

        auto* titleRow = new QHBoxLayout;
        titleRow->setSpacing(2);
        titleRow->addWidget(new QLabel(tr("Span"), this));
        m_spanSpin = new QSpinBox(this);
        m_spanSpin->setRange(1000, 40000);
        m_spanSpin->setSingleStep(1000);
        m_spanSpin->setValue(20000);
        m_spanSpin->setSuffix(tr("Hz"));
        m_spanSpin->setKeyboardTracking(false);
        m_spanSpin->setMinimumWidth(88);
        m_spanSpin->setObjectName(QStringLiteral("OutputSpectrumSpan"));
        m_spanSpin->setToolTip(tr(
            "Total span, centred on the carrier (0 Hz).\n"
            "The plot edges are plus/minus half this value."));
        titleRow->addWidget(m_spanSpin);
        titleRow->addWidget(new QLabel(tr("Sens"), this));
        m_sensor = new QComboBox(this);
        m_sensor->addItem(tr("Ch. 1"), 0);
        m_sensor->addItem(tr("Ch. 2"), 1);
        m_sensor->setToolTip(tr("WN-2 high-speed channel (either input)."));
        titleRow->addWidget(m_sensor);
        titleRow->addWidget(new QLabel(tr("Rng"), this));
        m_range = new QComboBox(this);
        m_range->addItem(tr("High 0-10 W"), 0);
        m_range->addItem(tr("Med 0-150 W"), 1);
        m_range->addItem(tr("Low 0-2400 W"), 2);
        m_range->setToolTip(tr("WN-2 high-speed sampling range (vertical scale)."));
        titleRow->addWidget(m_range);
        titleRow->addStretch(1);
        outer->addLayout(titleRow);

        auto* controlRow = new QHBoxLayout;
        controlRow->setSpacing(2);
        controlRow->addWidget(new QLabel(tr("Avg"), this));
        m_avg = new QComboBox(this);
        m_avg->addItem(tr("Off"), 1);
        m_avg->addItem(tr("2"), 2);
        m_avg->addItem(tr("4"), 4);
        m_avg->addItem(tr("8"), 8);
        m_avg->addItem(tr("16"), 16);
        controlRow->addWidget(m_avg);
        m_peakHold = new QCheckBox(tr("Pk hold"), this);
        controlRow->addWidget(m_peakHold);
        controlRow->addSpacing(6);
        m_qualityMode = new QComboBox(this);
        m_qualityMode->setObjectName(QStringLiteral("OutputSpectrumQuality"));
        m_qualityMode->addItem(tr("Shdr"), QStringLiteral("shoulder"));
        m_qualityMode->addItem(tr("Off"), QStringLiteral("off"));
        m_qualityMode->setToolTip(tr(
            "Out-of-band envelope cleanliness.\n"
            "Shoulder: the worst component outside the TX filter passband, "
            "relative to the strongest in-band component (SSB/CW/AM and the "
            "two-tone envelope).\n"
            "This is not RF IMD3; use the IMD3 button by 2-Tone for the RF "
            "spectrum measurement."));
        m_qualityMode->setFixedWidth(62);
        controlRow->addWidget(m_qualityMode);
        controlRow->setAlignment(m_qualityMode, Qt::AlignVCenter);
        controlRow->addSpacing(6);
        m_hold = new QCheckBox(tr("Hold"), this);
        m_hold->setToolTip(tr(
            "Capture the transmitted waveform and hold it. The capture "
            "starts fresh at each transmission, follows the signal while "
            "keyed, and freezes at unkey until the next transmission or "
            "Reset."));
        controlRow->addWidget(m_hold);
        m_reset = new QPushButton(tr("Rst"), this);
        m_reset->setToolTip(tr("Clear the peak-hold and held traces."));
        controlRow->addWidget(m_reset);
        m_run = new QPushButton(tr("Pause"), this);
        m_run->setCheckable(true);
        m_run->setToolTip(tr("Freeze the analyser."));
        controlRow->addWidget(m_run);
        m_demo = new QCheckBox(tr("Dmo"), this);
        m_demo->setToolTip(tr("Generate a two-tone test signal for display testing."));
        controlRow->addWidget(m_demo);
        controlRow->addStretch(1);
        outer->addLayout(controlRow);

        auto* displayRow = new QHBoxLayout;
        displayRow->setSpacing(2);
        displayRow->addWidget(new QLabel(tr("View"), this));
        m_view = new QComboBox(this);
        m_view->setObjectName(QStringLiteral("OutputSpectrumView"));
        m_view->addItem(tr("Auto"), 0);
        m_view->addItem(tr("Ctr"), 1);
        m_view->addItem(tr("1-side"), 2);
        m_view->setToolTip(tr(
            "Auto follows the transmit mode: AM/CW centred, USB with 0 Hz at "
            "the left edge, LSB with 0 Hz at the right edge.\n"
            "Centered mirrors both sides; One-sided shows the real sideband."));
        displayRow->addWidget(m_view);
        displayRow->addSpacing(12);
        displayRow->addWidget(new QLabel(tr("Floor"), this));
        m_floor = new QComboBox(this);
        m_floor->setObjectName(QStringLiteral("OutputSpectrumFloor"));
        m_floor->addItem(tr("-100 dBc"), -100);
        m_floor->addItem(tr("-80 dBc"), -80);
        m_floor->addItem(tr("-60 dBc"), -60);
        m_floor->addItem(tr("-40 dBc"), -40);
        m_floor->setToolTip(tr(
            "Bottom of the dBc scale. Raise it to magnify low-level IMD products."));
        displayRow->addWidget(m_floor);
        displayRow->addSpacing(12);
        displayRow->addWidget(new QLabel(tr("Rate"), this));
        m_rate = new QDoubleSpinBox(this);
        m_rate->setRange(20.0, 100.0);
        m_rate->setDecimals(1);
        m_rate->setSingleStep(1.0);
        m_rate->setValue(kWnDefaultRate / 1000.0);
        m_rate->setSuffix(tr("k"));
        m_rate->setKeyboardTracking(false);
        m_rate->setMinimumWidth(66);
        m_rate->setObjectName(QStringLiteral("OutputSpectrumRate"));
        m_rate->setToolTip(tr(
            "Fast-sample rate used to label the frequency axis.\n"
            "40 ksps matches the vendor 20 kHz span."));
        displayRow->addWidget(m_rate);
        displayRow->addStretch(1);
        m_peakLabel = new QLabel(this);
        m_peakLabel->setObjectName(QStringLiteral("OutputSpectrumPeak"));
        m_peakLabel->setStyleSheet(QStringLiteral("color: #c8d8e8;"));
        displayRow->addWidget(m_peakLabel);
        outer->addLayout(displayRow);

        m_plot = new SpectrumPlot(this);
        outer->addWidget(m_plot, 1);

        m_statusLabel = new QLabel(this);
        m_statusLabel->setObjectName(QStringLiteral("OutputSpectrumStatus"));
        m_statusLabel->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
        m_statusLabel->setText(tr("Waiting for output samples"));
        outer->addWidget(m_statusLabel);

        m_caption = new QLabel(this);
        m_caption->setTextFormat(Qt::PlainText);
        m_caption->hide();
        outer->addWidget(m_caption);

        connect(m_spanSpin, qOverload<int>(&QSpinBox::valueChanged), this,
                [this](int) { applyControls(); saveSettings(); });
        connect(m_sensor, qOverload<int>(&QComboBox::currentIndexChanged), this,
                [this](int) { applyControls(); saveSettings(); sendCommands(); });
        connect(m_range, qOverload<int>(&QComboBox::currentIndexChanged), this,
                [this](int) { applyControls(); saveSettings(); sendCommands(); });
        connect(m_avg, qOverload<int>(&QComboBox::currentIndexChanged), this,
                [this](int) { applyControls(); saveSettings(); });
        connect(m_floor, qOverload<int>(&QComboBox::currentIndexChanged), this,
                [this](int) { applyControls(); saveSettings(); });
        connect(m_view, qOverload<int>(&QComboBox::currentIndexChanged), this,
                [this](int) { applyControls(); saveSettings(); });
        connect(m_rate, qOverload<double>(&QDoubleSpinBox::valueChanged), this,
                [this](double) { applyControls(); saveSettings(); });
        connect(m_peakHold, &QCheckBox::toggled, this,
                [this](bool) { applyControls(); saveSettings(); });
        connect(m_qualityMode, qOverload<int>(&QComboBox::currentIndexChanged),
                this, [this](int) { applyControls(); saveSettings(); });
        connect(m_hold, &QCheckBox::toggled, this,
                [this](bool) {
            m_holdDb.clear();
            m_holdCaptured = false;
            applyControls();
            saveSettings();
        });
        connect(m_reset, &QPushButton::clicked, this, [this] {
            m_peakDb.clear();
            m_holdDb.clear();
            m_holdCaptured = false;
            m_holdFrames = 0;
            m_peakFrames = 0;
            m_lastTxDb.clear();
            rebuild();
        });
        connect(m_run, &QPushButton::toggled, this, [this](bool paused) {
            m_run->setText(paused ? tr("Run") : tr("Pause"));
        });
    // The helper is often scaled small in the bottom pallet. Keep the rows
    // compact and let the plot take the rest so labels, combos and suffixes
    // do not clip at the size shown.
    QFont compactFont = font();
    compactFont.setPixelSize(11);
    for (QWidget* w : findChildren<QWidget*>()) {
        if (qobject_cast<QLabel*>(w) || qobject_cast<QCheckBox*>(w)
            || qobject_cast<QComboBox*>(w) || qobject_cast<QSpinBox*>(w)
            || qobject_cast<QDoubleSpinBox*>(w) || qobject_cast<QPushButton*>(w)) {
            w->setFont(compactFont);
        }
    }
    setStyleSheet(QStringLiteral(
        "QComboBox, QSpinBox, QDoubleSpinBox, QPushButton {"
        " font-size: 11px; min-height: 16px; padding: 0 2px; }"
        " QLabel, QCheckBox { font-size: 11px; }"));
    if (m_plot) { m_plot->setMinimumHeight(0); m_plot->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored); }
}

    void loadSettings()
    {
        auto& s = AppSettings::instance();
        const int span = s.value(QStringLiteral("wavenode/spectrum/spanHz"), 20000).toInt();
        const int sensor = s.value(QStringLiteral("wavenode/spectrum/sensor"), 1).toInt();
        const int range = s.value(QStringLiteral("wavenode/spectrum/range"), 0).toInt();
        const int avg = s.value(QStringLiteral("wavenode/spectrum/averaging"), 1).toInt();
        const bool peak = s.value(QStringLiteral("wavenode/spectrum/peakHold"), false).toBool();
        const bool hold = s.value(QStringLiteral("wavenode/spectrum/hold"), false).toBool();
        const bool demo = s.value(QStringLiteral("wavenode/spectrum/demo"), false).toBool();
        const bool legacyImd = s.value(QStringLiteral("wavenode/spectrum/imd3"), true).toBool();
        const QString quality = s.value(QStringLiteral("wavenode/spectrum/quality"),
                                        QString()).toString();
        const int floorDb = s.value(QStringLiteral("wavenode/spectrum/floorDb"), -100).toInt();
        const double rateKsps = s.value(QStringLiteral("wavenode/spectrum/sampleRateKsps"), 40.0).toDouble();
        const int port = s.value(QStringLiteral("wavenode/spectrum/port"), 9390).toInt();
        m_port = (port > 0 && port < 65536) ? port : 9390;

        const auto select = [](QComboBox* box, int value) {
            const int index = box->findData(value);
            if (index >= 0) { box->setCurrentIndex(index); }
        };
        m_spanSpin->setValue(std::clamp(span, 1000, 40000));
        select(m_sensor, sensor == 0 ? 0 : 1);
        select(m_range, std::clamp(range, 0, 2));
        select(m_avg, std::clamp(avg, 1, 16));
        const int floorSel = (floorDb == -80 || floorDb == -60 || floorDb == -40)
            ? floorDb : -100;
        select(m_floor, floorSel);
        const int viewSel = s.value(QStringLiteral("wavenode/spectrum/view"), 0).toInt();
        select(m_view, std::clamp(viewSel, 0, 2));
        m_rate->setValue(std::clamp(rateKsps, 20.0, 100.0));
        m_floorDb = double(floorSel);
        m_sampleRate = std::clamp(rateKsps, 20.0, 100.0) * 1000.0;
        m_peakHold->setChecked(peak);
        m_hold->setChecked(hold);
        m_demo->setChecked(demo);
        const QString mode = quality.isEmpty()
            ? (legacyImd ? QStringLiteral("shoulder") : QStringLiteral("off"))
            : (quality == QStringLiteral("off") ? QStringLiteral("off")
                                                : QStringLiteral("shoulder"));
        const int qualityIndex = m_qualityMode->findData(mode);
        m_qualityMode->setCurrentIndex(qualityIndex >= 0 ? qualityIndex : 0);
    }

    void saveSettings()
    {
        auto& s = AppSettings::instance();
        s.setValue(QStringLiteral("wavenode/spectrum/spanHz"), m_spanSpin->value());
        s.setValue(QStringLiteral("wavenode/spectrum/sensor"), m_sensor->currentData().toInt());
        s.setValue(QStringLiteral("wavenode/spectrum/range"), m_range->currentData().toInt());
        s.setValue(QStringLiteral("wavenode/spectrum/averaging"), m_avg->currentData().toInt());
        s.setValue(QStringLiteral("wavenode/spectrum/peakHold"), m_peakHold->isChecked());
        s.setValue(QStringLiteral("wavenode/spectrum/hold"), m_hold->isChecked());
        s.setValue(QStringLiteral("wavenode/spectrum/demo"), m_demo->isChecked());
        s.setValue(QStringLiteral("wavenode/spectrum/quality"),
                   m_qualityMode->currentData().toString());
        s.setValue(QStringLiteral("wavenode/spectrum/imd3"),
                   m_qualityMode->currentData().toString() != QStringLiteral("off"));
        s.setValue(QStringLiteral("wavenode/spectrum/floorDb"), m_floor->currentData().toInt());
        s.setValue(QStringLiteral("wavenode/spectrum/view"), m_view->currentData().toInt());
        s.setValue(QStringLiteral("wavenode/spectrum/sampleRateKsps"), m_rate->value());
    }

    void applyControls()
    {
        m_spanHz = double(m_spanSpin->value());
        m_average = std::max(1, m_avg->currentData().toInt());
        m_floorDb = double(m_floor->currentData().toInt());
        m_sampleRate = m_rate->value() * 1000.0;
        while (int(m_averageHistory.size()) > m_average) { m_averageHistory.pop_front(); }
        if (!m_peakHold->isChecked()) { m_peakDb.clear(); }
        if (!m_hold->isChecked()) { m_holdDb.clear(); }
        if (m_qualityMode->currentData().toString() == QStringLiteral("off")) {
            m_imd3 = Imd3Readout{};
            m_quality = OutputQuality{};
        }
        rebuild();
    }

    void sendCommands()
    {
        if (m_preview) { return; }
        QUdpSocket socket;
        const QString command = QStringLiteral("SCOPE=1; FAST=1; CHANNEL=%1; RANGE=%2")
                                    .arg(m_sensor->currentData().toInt())
                                    .arg(m_range->currentData().toInt());
        socket.writeDatagram(command.toLatin1(), QHostAddress::LocalHost, 9389);
    }

    // A panel opened before the helper (or after a helper restart) can hold a
    // socket the operating system no longer delivers to. Drop and bind it
    // again while no frame arrives; the command resend follows.
    void rebindSocket()
    {
        if (!m_socket) { return; }
        m_socket->close();
        const bool bound = m_socket->bind(QHostAddress::LocalHost, quint16(m_port),
                                          QUdpSocket::ShareAddress
                                              | QUdpSocket::ReuseAddressHint);
        qInfo() << "Output spectrum: UDP" << m_port
                << (bound ? "re-armed" : "rebind failed");
    }

    void readPending()
    {
        if (!m_socket) { return; }
        // Demo is a test signal; it must not be overwritten by live frames.
        if (m_demo->isChecked()) { return; }
        while (m_socket->hasPendingDatagrams()) {
            QByteArray datagram;
            datagram.resize(int(m_socket->pendingDatagramSize()));
            m_socket->readDatagram(datagram.data(), datagram.size());
            if (datagram.size() < 10 || datagram.left(4) != QByteArrayLiteral("WNFS")) {
                continue;
            }
            const quint32 seq = qFromLittleEndian<quint32>(
                reinterpret_cast<const uchar*>(datagram.constData() + 4));
            const quint16 count = qFromLittleEndian<quint16>(
                reinterpret_cast<const uchar*>(datagram.constData() + 8));
            const int available = datagram.size() - 10;
            const int samples = std::min<int>({ int(count), available, kWnFastSamples });
            if (samples <= 1) { continue; }
            m_samples.assign(reinterpret_cast<const quint8*>(datagram.constData() + 10),
                             reinterpret_cast<const quint8*>(datagram.constData() + 10 + samples));
            m_seq = seq;
            m_gotData = true;
            m_lastFrame.restart();
            if (!m_run->isChecked()) { rebuild(); }
        }
    }

    void tickDemo()
    {
        if (!m_demo->isChecked() || m_run->isChecked()) { return; }
        const double rate = m_sampleRate > 0.0 ? m_sampleRate : kWnDefaultRate;
        m_samples.resize(kWnFastSamples);
        for (int i = 0; i < kWnFastSamples; ++i) {
            const double t = double(i) / rate;
            const double v = 0.42 * std::sin(2.0 * 3.141592653589793 * 1000.0 * t)
                           + 0.42 * std::sin(2.0 * 3.141592653589793 * 1300.0 * t)
                           + 0.0149 * std::sin(2.0 * 3.141592653589793 * 700.0 * t)
                           + 0.0066 * std::sin(2.0 * 3.141592653589793 * 1600.0 * t)
                           + 0.003 * std::sin(2.0 * 3.141592653589793 * (100.0 + 37.0 * i) * t);
            m_samples[std::size_t(i)] = quint8(std::clamp(127.5 + v * 100.0, 0.0, 255.0));
        }
        rebuild();
    }

    void rebuild()
    {
        if (m_samples.size() < 8) { return; }

        m_viewMode = resolveView();

        double mean = 0.0;
        for (quint8 sample : m_samples) { mean += sample; }
        mean /= double(m_samples.size());

        // The WN-2 occasionally emits a frame that is not RF at all: almost
        // every sample zero with a short run of 0x01 (a marker/status burst).
        // Its FFT is a comb, and a max hold would keep that comb for the whole
        // PTT. The spread rule is the same one the caption calls NO SIGNAL.
        const auto spreadPair = std::minmax_element(m_samples.begin(), m_samples.end());
        const int sampleSpread = int(*spreadPair.second) - int(*spreadPair.first);
        int longestRun = 1;
        int run = 1;
        for (std::size_t i = 1; i < m_samples.size(); ++i) {
            run = (m_samples[i] == m_samples[i - 1]) ? run + 1 : 1;
            longestRun = std::max(longestRun, run);
        }
        const bool noSignal = sampleSpread <= 1;
        const bool markerBurst = longestRun > 64;

        std::vector<std::complex<float>> buffer(kWnFftSize, std::complex<float>(0.0f, 0.0f));
        const int count = std::min<int>(int(m_samples.size()), kWnFftSize);
        for (int i = 0; i < count; ++i) {
            const double window = 0.5 - 0.5 * std::cos(
                2.0 * 3.141592653589793 * double(i) / double(std::max(1, count - 1)));
            buffer[std::size_t(i)] = std::complex<float>(
                float((double(m_samples[std::size_t(i)]) - mean) * window), 0.0f);
        }
        fftInPlace(buffer);

        std::vector<float> power(kWnFftSize / 2 + 1, 0.0f);
        for (int k = 0; k <= kWnFftSize / 2; ++k) {
            power[std::size_t(k)] = std::norm(buffer[std::size_t(k)]);
        }

        m_averageHistory.push_back(power);
        while (int(m_averageHistory.size()) > m_average) { m_averageHistory.pop_front(); }

        std::vector<float> averaged(power.size(), 0.0f);
        for (const auto& frame : m_averageHistory) {
            for (std::size_t i = 0; i < averaged.size(); ++i) { averaged[i] += frame[i]; }
        }
        const float frames = float(std::max<size_t>(1, m_averageHistory.size()));
        for (float& value : averaged) { value /= frames; }

        float peak = 0.0f;
        for (std::size_t i = 0; i < averaged.size(); ++i) {
            if (averaged[i] > peak) { peak = averaged[i]; }
        }
        if (!(peak > 0.0f)) { peak = 1.0f; }

        std::vector<float> db(averaged.size(), float(m_floorDb));
        for (std::size_t i = 0; i < averaged.size(); ++i) {
            db[i] = std::max(float(m_floorDb),
                             10.0f * std::log10(std::max(1e-12f, averaged[i] / peak)));
        }

        // First-TX safety. The first frames after a key carry the radio and
        // the fast sampler settling (a DC/noise burst the Hann window smears
        // into a broad "mushroom" across the span). A max-hold would keep that
        // shape for the whole capture, so nothing is captured until the burst
        // has passed, and any later frame whose energy is still dominated by
        // the DC bin is rejected the same way.
        const bool settling = m_txSeqActive && m_txClock.isValid()
            && m_txClock.elapsed() < kWnTxSettleMs;

        // The meaningful peak is never the DC bin: the sampler's baseline step
        // at key-up puts the whole frame's energy there.
        int nonDcPeakBin = 2;
        for (int i = 2; i < int(db.size()); ++i) {
            if (db[std::size_t(i)] > db[std::size_t(nonDcPeakBin)]) {
                nonDcPeakBin = i;
            }
        }
        const float nonDcPeak = db[std::size_t(nonDcPeakBin)];
        const float dcOverPeak = db[0] - nonDcPeak;
        int nearPeak = 0;
        for (int i = 2; i < int(db.size()); ++i) {
            if (db[std::size_t(i)] > nonDcPeak - 20.0f) { ++nearPeak; }
        }
        // DC-dominant frames are the key-up burst; a real two-tone or voice
        // frame keeps its peak away from bin 0. The broad-lobe test catches a
        // settling frame whose DC has already fallen back.
        const bool dcDominant = dcOverPeak > 8.0f;
        const bool broadLobe = nearPeak > int(db.size()) / 2;
        const bool txArtifact = m_txSeqActive
            && (dcDominant || broadLobe || noSignal || markerBurst);
        const bool captureFrame = !settling && !txArtifact;

        if (m_txSeqActive && (m_txLogFrames < 12 || m_txLogFrames % 40 == 0)) {
            qInfo().nospace()
                << "Output spectrum frame seq=" << m_seq
                << " peakBin=" << nonDcPeakBin
                << " dcOverNonDc=" << QString::number(dcOverPeak, 'f', 1)
                << "dB near20=" << nearPeak << "/" << int(db.size())
                << " spread=" << sampleSpread
                << " run=" << longestRun
                << " settle=" << (settling ? 1 : 0)
                << " artifact=" << (txArtifact ? 1 : 0)
                << " captured=" << (captureFrame ? 1 : 0);
        }
        if (m_txSeqActive) { ++m_txLogFrames; }

        if (m_peakHold->isChecked() && m_txSeqActive && captureFrame) {
            if (m_peakDb.size() != db.size()) { m_peakDb.assign(db.size(), float(m_floorDb)); }
            // Bin 0 is the sampler's DC offset, not an RF product: let it
            // follow the live frame instead of max-holding a start-up needle.
            for (std::size_t i = 1; i < db.size(); ++i) {
                m_peakDb[i] = std::max(m_peakDb[i], db[i]);
            }
            m_peakDb[0] = db[0];
            ++m_peakFrames;
        }

        // Hold: the strongest reading per bin, captured while the radio is
        // keyed. At unkey the capture freezes and stays on screen until the
        // next transmission or Reset. Before the first key (and on startup)
        // the panel shows the live receive view, not an accumulating RX max.
        if (m_hold->isChecked() && m_txSeqActive && captureFrame) {
            if (m_holdDb.size() != db.size()) { m_holdDb.assign(db.size(), float(m_floorDb)); }
            for (std::size_t i = 1; i < db.size(); ++i) {
                m_holdDb[i] = std::max(m_holdDb[i], db[i]);
            }
            m_holdDb[0] = db[0];
            ++m_holdFrames;
        }
        if (m_txSeqActive && captureFrame) { m_lastTxDb = db; }
        const bool holdShown = m_hold->isChecked() && !m_holdDb.empty()
            && (m_txSeqActive || m_holdCaptured);
        const std::vector<float>* baseTrace = &db;
        if (holdShown) {
            baseTrace = &m_holdDb;
        } else if (!m_txSeqActive && m_peakHold->isChecked()
                   && m_peakFrames > 0 && !m_lastTxDb.empty()) {
            // Peak hold alone: after unkey, keep the last transmit trace under
            // the peak curve instead of swapping to live receive noise.
            baseTrace = &m_lastTxDb;
        }
        const std::vector<float>& trace = *baseTrace;
        const bool peakShown = m_peakHold->isChecked() && m_peakFrames > 0;

        // Receive with nothing to show: a clear plot and a bold note. The
        // panel is an output (TX) spectrum, so the live receive noise is not
        // drawn unless a transmission is running or a hold has captured one.
        const bool waitingOnTx = !m_demo->isChecked() && !m_txSeqActive
            && !(m_hold->isChecked() && m_holdCaptured)
            && !(m_peakHold->isChecked() && m_peakFrames > 0);
        m_plot->setWaitingOnTx(waitingOnTx);
        const std::vector<float> blank;

        m_lastDb = trace;
        if (m_peakLabel) {
            double peakHz = double(nonDcPeakBin) * m_sampleRate / double(kWnFftSize);
            if (m_viewMode == 2) { peakHz = -peakHz; }
            m_peakLabel->setText(tr("Peak %1 kHz").arg(peakHz / 1000.0, 0, 'f', 2));
        }
        // Measure the IMD3 of the trace that is actually drawn, so the readout
        // and its markers follow Live / Hold / Peak hold / Demo and cannot
        // disagree with the waveform on screen. During the key-up settling
        // there are no valid tones yet, so show nothing rather than a stale or
        // mushroom-derived value; the first post-settle frame fills it in.
        const QString qualityMode = m_qualityMode->currentData().toString();
        const bool settlingQuality = m_txSeqActive && settling;
        // The WaveNode fast feed is the transmitter envelope. RF IMD3 lives on
        // the spectrum display; this panel reports out-of-band envelope
        // quality only.
        m_imd3 = Imd3Readout{};
        m_quality = (qualityMode != QStringLiteral("off") && !waitingOnTx
                     && !settlingQuality)
            ? analyzeQuality(trace)
            : OutputQuality{};
        m_plot->setData(waitingOnTx ? blank : trace,
                        (waitingOnTx || !peakShown) ? blank : m_peakDb,
                        m_spanHz, m_sampleRate, m_viewMode, m_demo->isChecked(), m_floorDb,
                        m_caption->text(), statusText(), m_imd3, m_quality);
        if (m_statusLabel) { m_statusLabel->setText(statusText()); }
    }

    SliceModel* currentTxSlice() const
    {
        if (!m_radio) { return nullptr; }
        SliceModel* slice = nullptr;
        if (TxSliceArbiter* arbiter = m_radio->txSliceArbiter()) {
            slice = arbiter->txBoundSlice();
        }
        if (!slice) {
            for (SliceModel* candidate : m_radio->slices()) {
                if (candidate && candidate->isTxSlice()) { slice = candidate; break; }
            }
        }
        if (!slice) { slice = m_radio->activeSlice(); }
        return slice;
    }

    DSPMode currentTxMode() const
    {
        SliceModel* slice = currentTxSlice();
        return slice ? slice->dspMode() : DSPMode::USB;
    }

    // 0 centred (AM/CW), 1 USB (0 Hz at the left edge), 2 LSB (0 Hz at the
    // right edge). Auto follows the transmit mode; the manual choices keep
    // either the centred or the real-sideband view.
    int resolveView() const    {
        const int selection = m_view ? m_view->currentData().toInt() : 0;
        if (selection == 1) { return 0; }
        const DSPMode mode = currentTxMode();
        const bool lsb = mode == DSPMode::LSB || mode == DSPMode::DIGL
            || mode == DSPMode::RADE_L || mode == DSPMode::RADE2_L;
        const bool usb = mode == DSPMode::USB || mode == DSPMode::DIGU
            || mode == DSPMode::RADE_U || mode == DSPMode::RADE2_U;
        if (selection == 2) { return lsb ? 2 : 1; }
        if (lsb) { return 2; }
        if (usb) { return 1; }
        return 0;
    }

    // Locate the two strongest tones in the displayed (folded) trace and
    // measure the third-order products at |2f1 - f2| and |2f2 - f1|.  The
    // trace is dBc-normalised to its own peak, so the result is already a
    // ratio to the stronger tone.  Working from the same vector the plot
    // draws makes the readout follow Live, Hold, Peak hold, Average and the
    // current view without a second measurement path.
    Imd3Readout analyzeImd3(const std::vector<float>& db) const
    {
        Imd3Readout out;
        if (db.size() < 16) { return out; }
        const double rate = m_sampleRate > 0.0 ? m_sampleRate : kWnDefaultRate;
        const double binHz = rate / double(kWnFftSize);
        if (!(binHz > 0.0)) { return out; }
        const int bins = int(db.size());

        const auto levelAt = [&](double hz) {
            int bin = int(std::lround(std::abs(hz) / binHz));
            bin = std::clamp(bin, 1, bins - 1);
            float best = db[std::size_t(bin)];
            // The window spreads each tone/product over a few bins; take the
            // local peak so the reading is not scalloped.
            for (int k = -2; k <= 2; ++k) {
                const int j = bin + k;
                if (j >= 1 && j < bins) {
                    best = std::max(best, db[std::size_t(j)]);
                }
            }
            return double(best);
        };

        double f1 = 0.0;
        double f2 = 0.0;
        double reference = 0.0;
        bool haveTones = false;

        // Prefer the two-tone test's configured pair when it is actually
        // present and near the frame peak. This works even if the controller's
        // active flag has not reached this panel. Otherwise fall back to the
        // strict signal detector below.
        const bool demo = m_demo->isChecked();
        if (!demo && m_radio) {
            const TransmitModel& tm = m_radio->transmitModel();
            double a = std::abs(double(tm.twoToneFreq1()));
            double b = std::abs(double(tm.twoToneFreq2()));
            if (a > b) { std::swap(a, b); }
            if (a >= 50.0 && b - a >= 80.0 && b < rate * 0.5) {
                const double levelA = levelAt(a);
                const double levelB = levelAt(b);
                const double peak = double(*std::max_element(db.begin(), db.end()));
                if (levelA > double(m_floorDb) + 10.0
                    && levelB > double(m_floorDb) + 10.0
                    && std::abs(levelA - levelB) <= 8.0
                    && std::max(levelA, levelB) >= peak - 6.0) {
                    f1 = a;
                    f2 = b;
                    reference = std::max(levelA, levelB);
                    haveTones = true;
                }
            }
        }

        if (!haveTones) {
            struct Peak { int bin; float db; };
            std::vector<Peak> peaks;
            // Skip DC and its skirt: the two-tone pair sits above 150 Hz.
            const int firstBin = std::clamp(int(std::lround(150.0 / binHz)), 3, bins - 1);
            for (int i = firstBin; i < bins - 1; ++i) {
                const float value = db[std::size_t(i)];
                if (value >= db[std::size_t(i - 1)] && value > db[std::size_t(i + 1)]
                    && value > float(m_floorDb) + 3.0f) {
                    peaks.push_back({i, value});
                }
            }
            if (peaks.size() < 2) { return out; }
            std::sort(peaks.begin(), peaks.end(),
                      [](const Peak& a, const Peak& b) { return a.db > b.db; });

            const Peak& strongest = peaks.front();
            const int minSepBins = std::max(
                3, int(std::lround((demo ? 120.0 : 200.0) / binHz)));
            const Peak* second = nullptr;
            for (const Peak& candidate : peaks) {
                if (std::abs(candidate.bin - strongest.bin) >= minSepBins) {
                    second = &candidate;
                    break;
                }
            }
            if (!second) { return out; }
            if (!demo) {
                // A real two-tone pair is two comparable peaks and nothing
                // else within 10 dB. Voice has several comparable formants.
                const int loud = int(std::count_if(
                    peaks.begin(), peaks.end(),
                    [&](const Peak& p) { return p.db >= strongest.db - 10.0f; }));
                if (loud > 4) { return out; }
                if (second->db < strongest.db - 6.0f) { return out; }
                if (second->db < float(m_floorDb) + 10.0f) { return out; }
            } else if (second->db < strongest.db - 25.0f) {
                return out;
            }

            double a = double(strongest.bin) * binHz;
            double b = double(second->bin) * binHz;
            double levelA = double(strongest.db);
            double levelB = double(second->db);
            if (a > b) { std::swap(a, b); std::swap(levelA, levelB); }
            if (b - a < 80.0) { return out; }
            // A single tone and its own harmonic are not an IMD test.
            if (std::abs(b - 2.0 * a) < 2.0 * binHz) { return out; }
            f1 = a;
            f2 = b;
            reference = std::max(levelA, levelB);
        }

        const auto product = [&](double hz, bool& visible) {
            const double a = std::abs(hz);
            visible = m_viewMode == 0 ? (a <= m_spanHz * 0.5 + binHz)
                                      : (a <= m_spanHz + binHz);
            return levelAt(a) - reference;
        };

        out.tone1Hz = f1;
        out.tone2Hz = f2;
        out.lowHz = std::abs(2.0 * f1 - f2);
        out.highHz = std::abs(2.0 * f2 - f1);
        out.lowDb = product(out.lowHz, out.lowVisible);
        out.highDb = product(out.highHz, out.highVisible);
        // The product bins must not coincide with either tone (that would
        // happen with a degenerate spacing and produce a false 0 dBc), and a
        // product at DC is not a usable reading on this display.
        const double guard = binHz;
        out.valid = out.lowHz > 60.0
                 && out.highHz > 60.0
                 && std::abs(out.lowHz - f1) > guard
                 && std::abs(out.lowHz - f2) > guard
                 && std::abs(out.highHz - f1) > guard
                 && std::abs(out.highHz - f2) > guard
                 && out.worstDb() < -6.0;
        return out;
    }

    // Voice/CW/AM cleanliness. IMD3 needs two tones; for every other mode the
    // useful number is how far the worst component outside the transmit
    // passband sits below the strongest in-band component.
    OutputQuality analyzeQuality(const std::vector<float>& db) const
    {
        OutputQuality out;
        if (db.size() < 16) { return out; }
        const double rate = m_sampleRate > 0.0 ? m_sampleRate : kWnDefaultRate;
        const double binHz = rate / double(kWnFftSize);
        if (!(binHz > 0.0)) { return out; }
        const int bins = int(db.size());

        double low = 150.0;
        double high = 2850.0;
        if (SliceModel* slice = currentTxSlice()) {
            double a = std::abs(double(slice->filterLow()));
            double b = std::abs(double(slice->filterHigh()));
            if (a > b) { std::swap(a, b); }
            if (b - a >= 50.0 && a >= 40.0) { low = a; high = b; }
        }
        const double edge = m_viewMode == 0 ? m_spanHz * 0.5 : m_spanHz;
        if (!(edge > 200.0)) { return out; }
        low = std::max(60.0, std::min(low, edge));
        high = std::min(std::max(high, low + 50.0), edge);
        if (high >= edge - 150.0) { return out; }

        const int first = std::clamp(int(std::ceil(low / binHz)), 1, bins - 1);
        const int last = std::clamp(int(std::floor(high / binHz)), first, bins - 1);
        float reference = db[std::size_t(first)];
        for (int i = first + 1; i <= last; ++i) {
            reference = std::max(reference, db[std::size_t(i)]);
        }
        if (reference <= float(m_floorDb) + 3.0f) { return out; }

        const double guard = 200.0;
        float worst = float(m_floorDb);
        int worstBin = -1;
        const auto scan = [&](int a, int b) {
            a = std::clamp(a, 1, bins - 1);
            b = std::clamp(b, 1, bins - 1);
            for (int i = a; i <= b; ++i) {
                if (db[std::size_t(i)] > worst) {
                    worst = db[std::size_t(i)];
                    worstBin = i;
                }
            }
        };
        if (low - guard > 60.0) {
            const int start = std::max(1, int(std::ceil(60.0 / binHz)));
            scan(start, int(std::floor((low - guard) / binHz)));
        }
        const int edgeBin = std::clamp(int(std::floor(edge / binHz)), 1, bins - 1);
        const int highGuard = int(std::ceil((high + guard) / binHz));
        if (highGuard <= edgeBin) { scan(highGuard, edgeBin); }
        if (worstBin < 0) { return out; }

        out.valid = true;
        out.shoulderDb = double(worst) - double(reference);
        out.worstHz = double(worstBin) * binHz;
        out.inBandLowHz = low;
        out.inBandHighHz = high;
        return out;
    }

    QString statusText() const
    {
        if (m_demo->isChecked()) {
            return tr("Demo two-tone: 1.0 / 1.3 kHz (envelope test signal, %1 bins)")
                .arg(m_lastDb.size());
        }
        if (!m_gotData) {
            return tr("Waiting for UDP %1 - enable FastSamples/Forward in WaveNodeUsb.ini")
                .arg(m_port);
        }
        QString text = tr("WNFS %1 - %2 samples - %3 ksps%4")
            .arg(m_seq).arg(m_samples.size())
            .arg(m_sampleRate / 1000.0, 0, 'f', 1)
            .arg(m_hold->isChecked()
                     ? (m_holdCaptured ? tr(" - HOLD (TX captured)")
                                       : tr(" - HOLD (armed for TX)"))
                     : QString());
        if (m_viewMode == 1) {
            text += tr(" - USB");
        } else if (m_viewMode == 2) {
            text += tr(" - LSB");
        } else {
            text += tr(" - centred");
        }
        const QString qualityMode = m_qualityMode->currentData().toString();
        if (qualityMode != QStringLiteral("off") && m_txSeqActive
            && !m_demo->isChecked() && !m_quality.valid) {
            text += tr(" - Quality: waiting for a valid reading");
        }
        return text;
    }

    void tickPower()
    {
        if (!m_caption) { return; }
        // Follow the transmit mode even when no frame is arriving, so an
        // LSB/USB change repaints the axis at once instead of waiting for RF.
        m_viewMode = resolveView();
        // Safety net (same idea as the helper meter-binding fix): a WaveNodeUsb
        // restart or a stalled USB stream must not leave the panel stuck on an
        // old trace or a stale "WNFS" status. After 3 s with no frame, drop to
        // waiting and re-arm the helper; commands go out again below.
        if (!m_preview && !m_demo->isChecked() && m_gotData
            && m_lastFrame.isValid() && m_lastFrame.elapsed() > 3000) {
            m_gotData = false;
            m_seq = 0;
            m_averageHistory.clear();
        }
        if (!m_preview && !m_gotData && (m_txSeqActive || m_seq == 0)
            && (!m_rearmClock.isValid() || m_rearmClock.elapsed() > 5000)) {
            rebindSocket();
            m_rearmClock.restart();
        }
        if (!m_preview && !m_gotData) { sendCommands(); }
        if (m_demo->isChecked() && m_demoTimer && !m_demoTimer->isActive()) {
            m_demoTimer->start();
        }
        if (m_demo->isChecked() && m_samples.empty()) { tickDemo(); }
        MmioEndpoint* endpoint = ExternalVariableEngine::instance()
                                     .endpointByFourChar(QStringLiteral("Zjjg"));
        const int channel = m_sensor->currentData().toInt() + 1;
        const int rangeMaxW = m_range->currentData().toInt() == 0 ? 10
                            : (m_range->currentData().toInt() == 1 ? 150 : 2400);
        QString caption = tr("Output - Ch. %1").arg(channel);
        bool rangeWarning = false;
        if (endpoint) {
            const QVariant power = endpoint->valueForName(
                QStringLiteral("fwdpwr%1").arg(channel));
            const QVariant swr = endpoint->valueForName(
                QStringLiteral("swr%1").arg(channel));
            if (power.isValid()) {
                const double watts = power.toDouble();
                caption += tr(" - %1 W").arg(watts, 0, 'f', 1);
                if (m_txSeqActive && watts > double(rangeMaxW) * 1.05) {
                    caption += tr(" - OVER RANGE (select Med/Low)");
                    rangeWarning = true;
                }
            }
            if (swr.isValid() && swr.toDouble() >= 1.0) {
                caption += tr(" - SWR %1").arg(swr.toDouble(), 0, 'f', 2);
            }
        }
        // A constant frame means the input is below this range's resolution:
        // the FFT is empty and the trace looks stopped. Only meaningful while
        // transmitting; in receive the panel already says "WAITING ON TX".
        if (m_txSeqActive && !m_demo->isChecked() && m_samples.size() > 1) {
            const auto spreadPair = std::minmax_element(m_samples.begin(), m_samples.end());
            if (int(*spreadPair.second) - int(*spreadPair.first) <= 1) {
                caption += tr(" - NO SIGNAL for this range (select Med/Low)");
                rangeWarning = true;
            }
        }
        if (m_viewMode == 1) {
            caption += tr(" - USB 0..+%1 kHz - dBc").arg(m_spanHz / 1000.0, 0, 'f', 0);
        } else if (m_viewMode == 2) {
            caption += tr(" - LSB -%1..0 kHz - dBc").arg(m_spanHz / 1000.0, 0, 'f', 0);
        } else {
            caption += tr(" - %1 kHz span (centred) - dBc").arg(m_spanHz / 1000.0, 0, 'f', 0);
        }
        m_caption->setStyleSheet(rangeWarning
                                     ? QStringLiteral("color: #ffb020;")
                                     : QString());
        m_caption->setText(caption);
        if (m_statusLabel) { m_statusLabel->setText(statusText()); }
        if (m_plot) {
            m_plot->setData(m_lastDb,
                            (m_peakHold->isChecked() && m_peakFrames > 0)
                                ? m_peakDb : std::vector<float>(),
                            m_spanHz, m_sampleRate, m_viewMode, m_demo->isChecked(), m_floorDb,
                            caption, statusText(), m_imd3, m_quality);
        }
    }

    bool m_preview = false;
    int m_port = 9390;
    QUdpSocket* m_socket = nullptr;
    SpectrumPlot* m_plot = nullptr;
    QSpinBox* m_spanSpin = nullptr;
    QComboBox* m_sensor = nullptr;
    QComboBox* m_range = nullptr;
    QComboBox* m_avg = nullptr;
    QComboBox* m_floor = nullptr;
    QComboBox* m_view = nullptr;
    QDoubleSpinBox* m_rate = nullptr;
    QCheckBox* m_peakHold = nullptr;
    QComboBox* m_qualityMode = nullptr;
    QCheckBox* m_hold = nullptr;
    QCheckBox* m_demo = nullptr;
    QPushButton* m_reset = nullptr;
    QPushButton* m_run = nullptr;
    QLabel* m_caption = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_peakLabel = nullptr;
    QTimer* m_powerTimer = nullptr;
    QTimer* m_demoTimer = nullptr;

    std::vector<quint8> m_samples;
    std::deque<std::vector<float>> m_averageHistory;
    std::vector<float> m_peakDb;
    std::vector<float> m_holdDb;
    bool m_txMox{false};
    bool m_txCheck{false};
    bool m_txSeqActive{false};
    bool m_holdCaptured{false};
    QElapsedTimer m_txClock;
    QElapsedTimer m_rearmClock;
    int m_txLogFrames{0};
    RadioModel* m_radio{nullptr};
    int m_viewMode{0};
    int m_holdFrames{0};
    int m_peakFrames{0};
    std::vector<float> m_lastTxDb;
    QElapsedTimer m_lastFrame;
    std::vector<float> m_lastDb;
    quint32 m_seq = 0;
    bool m_gotData = false;
    double m_spanHz = 20000.0;
    double m_sampleRate = kWnDefaultRate;
    double m_floorDb = -100.0;
    int m_average = 1;
    Imd3Readout m_imd3;
    OutputQuality m_quality;
};

// One WaveNode modern round-dial meter. Used in place of a cross-needle item
// when the Modern view is selected; the container, text, temperatures and
// buttons stay exactly where they are.
} // namespace

void registerHelperContent(ContainerContentRegistry& registry)
{
    const auto add = [&registry](const QString& typeId, const QString& title,
                                 HelperApps::Helper helper) {
        ContentDescriptor descriptor;
        descriptor.typeId = typeId;
        descriptor.title = title;
        descriptor.singleton = false;
        descriptor.available = true;
        descriptor.group = ContentGroup::Panels;
        registry.registerWidgetFactory(typeId, descriptor,
            [helper](const ContentEntry&, QWidget* parent, ContentRenderMode mode) -> QWidget* {
                return new HelperPanel(helper, parent, mode == ContentRenderMode::Preview);
            });
    };
    add(QStringLiteral("helper.wavenode"), QStringLiteral("WaveNode"),
        HelperApps::Helper::WaveNode);
    add(QStringLiteral("helper.hfauto"), QStringLiteral("HF-Auto"),
        HelperApps::Helper::HfAuto);

    ContentDescriptor spectrum;
    spectrum.typeId = QStringLiteral("helper.wavenode_spectrum");
    spectrum.title = QStringLiteral("Output Spectrum");
    spectrum.singleton = false;
    spectrum.available = true;
    spectrum.group = ContentGroup::Panels;
    registry.registerWidgetFactory(spectrum.typeId, spectrum,
        [](const ContentEntry&, QWidget* parent, ContentRenderMode mode) -> QWidget* {
            return new WaveNodeSpectrumPanel(parent, mode == ContentRenderMode::Preview);
        });

}

void registerAmpViewContent(ContainerContentRegistry& registry, RadioModel* radio)
{
    ContentDescriptor descriptor;
    descriptor.typeId = QStringLiteral("helper.ampview");
    descriptor.title = QStringLiteral("AmpView");
    descriptor.singleton = false;
    descriptor.available = radio != nullptr;
    if (radio == nullptr) {
        descriptor.unavailableReason = QStringLiteral("AmpView needs a radio session");
    }
    descriptor.group = ContentGroup::Panels;
    registry.registerWidgetFactory(descriptor.typeId, descriptor,
        [radio](const ContentEntry&, QWidget* parent, ContentRenderMode mode) -> QWidget* {
            return new AmpViewWindow(radio, nullptr, parent, /*embedded=*/true,
                                     /*preview=*/mode == ContentRenderMode::Preview);
        });
}

} // namespace NereusSDR

#include "HelperContent.moc"

