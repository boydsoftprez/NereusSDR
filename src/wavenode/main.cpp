// WaveNode 2026.12.11 (WD5Y) - independent WaveNode WN-2 monitor.
//
// Own executable, settings and installer; no Nereus runtime, DLLs or helper
// process. Reads the WN-2 directly over FTDI D2XX (COM fallback) and shows the
// same panel layout as the Nereus WaveNode container. Items can be moved and
// resized in Edit mode; the layout is saved with the app.
#include "WaveNodeUsb.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFont>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>
#include <algorithm>

namespace {

constexpr int kPanelW = 1120;
constexpr int kPanelH = 400;
constexpr int kHeaderH = 26;

QString watts(double value)
{
    if (value >= 100.0) {
        return QString::number(value, 'f', 0);
    }
    if (value >= 10.0) {
        return QString::number(value, 'f', 1);
    }
    return QString::number(value, 'f', 2);
}

QString tempText(double c, bool fahrenheit)
{
    return fahrenheit ? QString::number(c * 9.0 / 5.0 + 32.0, 'f', 1)
                      : QString::number(c, 'f', 1);
}

void fftInPlace(QVector<double>& re, QVector<double>& im)
{
    const int n = re.size();
    for (int i = 1, j = 0; i < n; ++i) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(re[i], re[j]);
            std::swap(im[i], im[j]);
        }
    }
    for (int len = 2; len <= n; len <<= 1) {
        const double angle = -2.0 * M_PI / double(len);
        const double wlenRe = std::cos(angle);
        const double wlenIm = std::sin(angle);
        for (int i = 0; i < n; i += len) {
            double wRe = 1.0;
            double wIm = 0.0;
            for (int k = 0; k < len / 2; ++k) {
                const int u = i + k;
                const int v = i + k + len / 2;
                const double vRe = re[v] * wRe - im[v] * wIm;
                const double vIm = re[v] * wIm + im[v] * wRe;
                re[v] = re[u] - vRe;
                im[v] = im[u] - vIm;
                re[u] += vRe;
                im[u] += vIm;
                const double nextRe = wRe * wlenRe - wIm * wlenIm;
                wIm = wRe * wlenIm + wIm * wlenRe;
                wRe = nextRe;
            }
        }
    }
}

} // namespace

// Output cleanliness for voice/CW/AM: the worst component outside the
// transmit passband, relative to the strongest in-band component. Unlike
// IMD3 this needs no two-tone test, so it works on speech.
struct SpectrumQuality {
    bool valid = false;
    double shoulderDb = 0.0;
    double worstHz = 0.0;
    double inLowHz = 150.0;
    double inHighHz = 2850.0;
};

// Two-tone third-order products, dBc relative to the stronger tone.
struct SpectrumImd3 {
    bool valid = false;
    double worstDb = 0.0;
    double lowHz = 0.0;
    double highHz = 0.0;
    bool lowVisible = false;
    bool highVisible = false;
};

class WaveNodeFace : public QWidget {
    Q_OBJECT
public:
    enum Kind {
        GaugeIn, GaugeOut,
        Temp1C, Temp1F, Temp2C, Temp2F,
        TextSwr, TextPwr, TextBand, TextInfo,
        ButtonAmp, ButtonStby, ButtonLo, ButtonPwr,
        ButtonHold, ButtonPeakAvg, ButtonProtect, ButtonReset,
        SpectrumButton, SpectrumPanel
    };
    struct Item {
        QString id;
        Kind kind;
        QRectF def;
        QRectF rect;
        bool visible = true;
        int sensor = -1;          // gauges: 0..3, -1 = kind default
        bool autoScale = true;    // gauge max follows the WN-2 sensor type
        double maxWatts = 2000.0; // fixed scale when autoScale is off
        QString title;
    };

    explicit WaveNodeFace(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        setMinimumSize(700, 300);
        setAutoFillBackground(false);
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);

        m_status = new QLabel(this);
        m_status->setStyleSheet(QStringLiteral("color:#7fe07f;font:600 10px 'Segoe UI';"));
        m_status->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_status->setText(tr("WaveNode not found"));

        {
            QSettings settings(QStringLiteral("WD5Y"), QStringLiteral("WaveNode"));
            m_classic = settings.value(QStringLiteral("panel/style"),
                                       QStringLiteral("modern"))
                            .toString().compare(QLatin1String("classic"),
                                                Qt::CaseInsensitive) == 0;
            m_meterClassic = settings.value(QStringLiteral("panel/meters"),
                                            m_classic ? QStringLiteral("classic")
                                                      : QStringLiteral("modern"))
                                 .toString().compare(QLatin1String("classic"),
                                                     Qt::CaseInsensitive) == 0;
            // The balanced Classic/Modern geometry replaced the earlier
            // single-layout positions. Drop those once so every installed
            // copy opens with the current geometry.
            constexpr int kLayoutVersion = 2;
            if (settings.value(QStringLiteral("panel/layoutVersion"), 1).toInt()
                < kLayoutVersion) {
                settings.remove(QStringLiteral("layout"));
                settings.setValue(QStringLiteral("panel/layoutVersion"), kLayoutVersion);
            }
        }
        buildItems();
        loadLayout();
        if (m_classic) {
            m_status->setStyleSheet(QStringLiteral("color:#ffd24a;font:600 10px 'Segoe UI';"));
        }

        const QString toolStyle = QStringLiteral(
            "QPushButton{background:#1d2733;border:1px solid #4a5a68;color:#cfe0d6;"
            "font:600 10px 'Segoe UI';padding:2px 8px;border-radius:2px;}"
            "QPushButton:hover{background:#26343f;}"
            "QPushButton:checked{background:#1d5a2a;border-color:#3fbf5a;color:#fff;}");
        m_editButton = new QPushButton(tr("Edit"), this);
        m_editButton->setCheckable(true);
        m_editButton->setStyleSheet(toolStyle);
        m_editButton->setToolTip(tr("Move and resize the items; right-click is not needed"));
        connect(m_editButton, &QPushButton::toggled, this, [this](bool on) {
            m_edit = on;
            setCursor(on ? Qt::PointingHandCursor : Qt::ArrowCursor);
            update();
        });
        m_resetButton = new QPushButton(tr("Reset"), this);
        m_resetButton->setStyleSheet(toolStyle);
        m_resetButton->setToolTip(tr("Reset item positions and sizes"));
        connect(m_resetButton, &QPushButton::clicked, this, [this] {
            for (Item& item : m_items) {
                item.rect = item.def;
            }
            saveLayout();
            update();
        });

        m_styleBox = new QComboBox(this);
        m_styleBox->addItem(tr("Modern"), QStringLiteral("modern"));
        m_styleBox->addItem(tr("Classic"), QStringLiteral("classic"));
        m_styleBox->setCurrentIndex(m_classic ? 1 : 0);
        m_styleBox->setStyleSheet(QStringLiteral(
            "QComboBox{background:#1d2733;border:1px solid #4a5a68;color:#cfe0d6;"
            "font:600 10px 'Segoe UI';padding:1px 6px;border-radius:2px;}"
            "QComboBox QAbstractItemView{background:#1d2733;color:#cfe0d6;"
            "selection-background-color:#1d5a2a;}"));
        m_styleBox->setToolTip(tr("Modern is the WaveNode 2026.12.11 face; "
                                  "Classic is the Nereus container face. "
                                  "Each keeps its own item layout."));
        connect(m_styleBox, &QComboBox::currentIndexChanged, this, [this](int index) {
            const QString style = index == 1 ? QStringLiteral("classic")
                                             : QStringLiteral("modern");
            QSettings settings(QStringLiteral("WD5Y"), QStringLiteral("WaveNode"));
            settings.setValue(QStringLiteral("panel/style"), style);
            m_classic = index == 1;
            m_status->setStyleSheet(m_classic
                ? QStringLiteral("color:#ffd24a;font:600 10px 'Segoe UI';")
                : QStringLiteral("color:#7fe07f;font:600 10px 'Segoe UI';"));
            buildItems();
            loadLayout();
            update();
        });

        m_meterBox = new QComboBox(this);
        m_meterBox->addItem(tr("Round meters"), QStringLiteral("modern"));
        m_meterBox->addItem(tr("Cross meters"), QStringLiteral("classic"));
        m_meterBox->setCurrentIndex(m_meterClassic ? 1 : 0);
        m_meterBox->setStyleSheet(QStringLiteral(
            "QComboBox{background:#1d2733;border:1px solid #4a5a68;color:#cfe0d6;"
            "font:600 10px 'Segoe UI';padding:1px 6px;border-radius:2px;}"
            "QComboBox QAbstractItemView{background:#1d2733;color:#cfe0d6;"
            "selection-background-color:#1d5a2a;}"));
        m_meterBox->setToolTip(tr("Change only the meter faces. The panel layout, "
                                  "temperature bars, text and buttons stay put."));
        connect(m_meterBox, &QComboBox::currentIndexChanged, this, [this](int index) {
            const QString meters = index == 1 ? QStringLiteral("classic")
                                              : QStringLiteral("modern");
            QSettings settings(QStringLiteral("WD5Y"), QStringLiteral("WaveNode"));
            settings.setValue(QStringLiteral("panel/meters"), meters);
            m_meterClassic = index == 1;
            update();
        });
    }

    void setReadings(const WaveNodeReadings& r)
    {
        m_live = r;
        if (!m_hold) { m_r = r; }
        if (!m_protectInit) {
            m_protect = r.swrProtect;
            m_protectInit = true;
        }
        update();
    }
    void setStatusText(const QString& text) { m_status->setText(text); }

    void setFastSamples(const QVector<quint8>& samples, int channel)
    {
        Q_UNUSED(channel);
        if (samples.size() < 512) {
            return;
        }
        constexpr int fftSize = 2048;
        const int count = qMin(1024, samples.size());
        double mean = 0.0;
        for (int i = 0; i < count; ++i) {
            mean += samples[i];
        }
        mean /= double(count);

        QVector<double> re(fftSize, 0.0);
        QVector<double> im(fftSize, 0.0);
        for (int i = 0; i < count; ++i) {
            const double window = 0.5 * (1.0 - std::cos(2.0 * M_PI * i / double(count - 1)));
            re[i] = (double(samples[i]) - mean) * window;
        }
        fftInPlace(re, im);

        QVector<double> mags(fftSize / 2);
        double peakMag = 0.0;
        int peakBin = 0;
        for (int i = 0; i < mags.size(); ++i) {
            mags[i] = std::hypot(re[i], im[i]);
            if (i > 0 && mags[i] > peakMag) {
                peakMag = mags[i];
                peakBin = i;
            }
        }
        if (peakMag <= 0.0) {
            m_spectrumDb.fill(m_floorDb, mags.size());
            m_accumDb = m_spectrumDb;
            m_accumCount = 1;
            m_peakHz = 0.0;
            m_quality = SpectrumQuality{};
            m_imd3 = SpectrumImd3{};
            m_haveSpectrum = true;
            update();
            return;
        }
        QVector<double> db(mags.size());
        for (int i = 0; i < mags.size(); ++i) {
            db[i] = std::max(m_floorDb, 20.0 * std::log10(std::max(1e-12, mags[i] / peakMag)));
        }
        if (m_accumDb.size() != db.size() || m_accumCount == 0) {
            m_accumDb = db;
            m_accumCount = 1;
            m_spectrumDb = db;
        } else {
            for (int i = 0; i < db.size(); ++i) {
                m_accumDb[i] += db[i];
            }
            ++m_accumCount;
            if (m_accumCount >= m_averageFrames) {
                for (int i = 0; i < db.size(); ++i) {
                    m_spectrumDb[i] = m_accumDb[i] / double(m_accumCount);
                }
                m_accumDb = m_spectrumDb;
                m_accumCount = 1;
            }
        }
        const double binHz = m_sampleRate / double(fftSize);
        m_peakHz = peakBin <= fftSize / 2 ? peakBin * binHz : (peakBin - fftSize) * binHz;
        analyzeSpectrum();
        m_haveSpectrum = true;
        update();
    }

    void resizeEvent(QResizeEvent*) override { layoutTools(); }
    void showEvent(QShowEvent*) override { layoutTools(); }

signals:
    void outputsChanged(int mask);
    void protectChanged(bool on);
    void swrResetRequested();
    void spectrumToggled(bool on);

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), m_classic ? QColor(0x11, 0x11, 0x11)
                                     : QColor(0x06, 0x0a, 0x08));

        m_scale = std::min(width() / double(kPanelW), height() / double(kPanelH));
        m_origin = QPointF((width() - kPanelW * m_scale) / 2.0,
                           (height() - kPanelH * m_scale) / 2.0);
        p.translate(m_origin);
        p.scale(m_scale, m_scale);

        p.fillRect(QRectF(0, 0, kPanelW, kPanelH),
                   m_classic ? QColor(0x1b, 0x1b, 0x1b)
                             : QColor(0x06, 0x0a, 0x08));
        p.setPen(QPen(m_classic ? QColor(0x40, 0x40, 0x40)
                                : QColor(0x2f, 0x3f, 0x35), 1));
        p.drawRect(QRectF(0, 0, kPanelW, kPanelH).adjusted(0, 0, -1, -1));

        p.fillRect(QRectF(0, 0, kPanelW, kHeaderH),
                   m_classic ? QColor(0x10, 0x10, 0x10)
                             : QColor(0x10, 0x18, 0x14));
        p.setPen(m_classic ? QColor(0xff, 0xd2, 0x4a)
                           : QColor(0x9f, 0xd0, 0xaf));
        p.setFont(QFont(QStringLiteral("Segoe UI"), 9, QFont::DemiBold));
        p.drawText(QRectF(10, 0, 400, kHeaderH), Qt::AlignLeft | Qt::AlignVCenter,
                   m_classic ? QStringLiteral("WAVENODE  CLASSIC")
                             : QStringLiteral("WAVENODE  2026.12.11"));

        const bool have = m_r.valid;
        for (const Item& item : m_items) {
            if (!item.visible) {
                continue;
            }
            if (item.kind == SpectrumPanel && !m_spectrumOn) {
                continue;
            }
            p.save();
            applyTransform(p, item);
            drawItem(p, item, have);
            p.restore();
        }

        if (m_edit) {
            p.setBrush(Qt::NoBrush);
            for (const Item& item : m_items) {
                if (!item.visible) {
                    continue;
                }
                p.setPen(QPen(item.id == m_selected
                                  ? QColor(0xff, 0xd0, 0x40) : QColor(0x50, 0x8a, 0x6a),
                              item.id == m_selected ? 1.6 : 1.0,
                              Qt::DashLine));
                p.drawRect(item.rect);
                p.fillRect(QRectF(item.rect.right() - 9, item.rect.bottom() - 9, 9, 9),
                           QColor(0xff, 0xd0, 0x40));
            }
        }
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        const QPointF pos = logicalPos(event->position());
        if (event->button() == Qt::RightButton) {
            for (int i = m_items.size() - 1; i >= 0; --i) {
                Item& item = m_items[i];
                if (!item.visible || !item.rect.contains(pos)) {
                    continue;
                }
                if (item.kind == GaugeIn || item.kind == GaugeOut) {
                    editGauge(item);
                }
                return;
            }
            return;
        }
        if (event->button() != Qt::LeftButton) {
            return;
        }
        if (m_edit) {
            for (int i = m_items.size() - 1; i >= 0; --i) {
                Item& item = m_items[i];
                if (!item.visible || !item.rect.contains(pos)) {
                    continue;
                }
                m_selected = item.id;
                m_dragIndex = i;
                m_dragStart = pos;
                m_dragRect = item.rect;
                const QPointF corner(item.rect.right(), item.rect.bottom());
                m_resizing = (pos - corner).manhattanLength() < 18.0;
                update();
                return;
            }
            m_selected.clear();
            update();
            return;
        }

        for (int i = m_items.size() - 1; i >= 0; --i) {
            const Item& item = m_items[i];
            if (!item.visible || item.kind == SpectrumPanel || !item.rect.contains(pos)) {
                continue;
            }
            switch (item.kind) {
            case ButtonAmp: case ButtonStby: case ButtonLo: case ButtonPwr: {
                const int bit = int(item.kind) - int(ButtonAmp);
                m_outputMask ^= (1 << bit);
                emit outputsChanged(m_outputMask);
                update();
                return;
            }
            case ButtonHold:
                m_hold = !m_hold;
                if (!m_hold) { m_r = m_live; }
                update();
                return;
            case ButtonPeakAvg:
                m_peakAvg = !m_peakAvg;
                update();
                return;
            case ButtonProtect:
                m_protect = !m_protect;
                emit protectChanged(m_protect);
                update();
                return;
            case ButtonReset:
                emit swrResetRequested();
                update();
                return;
            case SpectrumButton:
                m_spectrumOn = !m_spectrumOn;
                emit spectrumToggled(m_spectrumOn);
                update();
                return;
            default:
                break;
            }
        }
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (!m_edit || m_dragIndex < 0) {
            return;
        }
        const QPointF pos = logicalPos(event->position());
        const QPointF delta = pos - m_dragStart;
        Item& item = m_items[m_dragIndex];
        if (m_resizing) {
            item.rect.setWidth(std::max(40.0, m_dragRect.width() + delta.x()));
            item.rect.setHeight(std::max(20.0, m_dragRect.height() + delta.y()));
        } else {
            item.rect.moveTopLeft(m_dragRect.topLeft() + delta);
        }
        update();
    }

    void mouseReleaseEvent(QMouseEvent*) override
    {
        if (m_dragIndex >= 0) {
            saveLayout();
            m_dragIndex = -1;
            m_resizing = false;
        }
    }

private:
    static void applyTransform(QPainter& p, const Item& item)
    {
        if (item.def.width() <= 0.0 || item.def.height() <= 0.0) {
            return;
        }
        p.translate(item.rect.x(), item.rect.y());
        p.scale(item.rect.width() / item.def.width(),
                item.rect.height() / item.def.height());
        p.translate(-item.def.x(), -item.def.y());
    }

    QPointF logicalPos(const QPointF& widgetPos) const
    {
        if (m_scale <= 0.0) {
            return widgetPos;
        }
        return (widgetPos - m_origin) / m_scale;
    }

    void layoutTools()
    {
        const double scale = std::min(width() / double(kPanelW), height() / double(kPanelH));
        const double ox = (width() - kPanelW * scale) / 2.0;
        const double oy = (height() - kPanelH * scale) / 2.0;
        const auto place = [&](QWidget* w, const QRectF& logical) {
            w->setGeometry(int(ox + logical.x() * scale), int(oy + logical.y() * scale),
                           int(logical.width() * scale), int(logical.height() * scale));
        };
        place(m_editButton, QRectF(kPanelW - 132, 2, 60, 20));
        place(m_resetButton, QRectF(kPanelW - 68, 2, 60, 20));
        place(m_styleBox, QRectF(kPanelW - 300, 2, 150, 20));
        place(m_meterBox, QRectF(kPanelW - 440, 2, 132, 20));
        m_status->setGeometry(int(ox + 430 * scale), int(oy + 6 * scale),
                              int((kPanelW - 880) * scale), int(16 * scale));
    }

    void buildItems()
    {
        const QRectF gaugeIn = m_classic ? QRectF(40, 30, 270, 270)
                                         : QRectF(107, 107, 196, 196);
        const QRectF gaugeOut = m_classic ? QRectF(810, 30, 270, 270)
                                          : QRectF(817, 107, 196, 196);
        // The housekeeping buttons are the same set on both faces; only the
        // row moves (top centre in Classic, under the amp row in Modern).
        const QRectF hold = m_classic ? QRectF(365, 36, 90, 24)
                                      : QRectF(364, 40, 92, 24);
        const QRectF peakAvg = m_classic ? QRectF(463, 36, 90, 24)
                                         : QRectF(464, 40, 92, 24);
        const QRectF protect = m_classic ? QRectF(561, 36, 100, 24)
                                         : QRectF(564, 40, 92, 24);
        const QRectF reset = m_classic ? QRectF(669, 36, 86, 24)
                                       : QRectF(664, 40, 92, 24);
        m_items = {
            {QStringLiteral("gaugeIn"),  GaugeIn,  gaugeIn, QRectF(), true},
            {QStringLiteral("gaugeOut"), GaugeOut, gaugeOut, QRectF(), true},
            {QStringLiteral("temp1c"),   Temp1C,   QRectF(60, 316, 112, 58),   QRectF(), true},
            {QStringLiteral("temp1f"),   Temp1F,   QRectF(180, 316, 112, 58),  QRectF(), true},
            {QStringLiteral("temp2c"),   Temp2C,   QRectF(828, 316, 112, 58),  QRectF(), true},
            {QStringLiteral("temp2f"),   Temp2F,   QRectF(948, 316, 112, 58),  QRectF(), true},
            {QStringLiteral("textSwr"),  TextSwr,  QRectF(310, 120, 500, 26),  QRectF(), true},
            {QStringLiteral("textPwr"),  TextPwr,  QRectF(310, 148, 500, 20),  QRectF(), true},
            {QStringLiteral("textBand"), TextBand, QRectF(310, 174, 500, 20),  QRectF(), true},
            {QStringLiteral("textInfo"), TextInfo, QRectF(310, 212, 500, 16),  QRectF(), true},
            {QStringLiteral("amp"),      ButtonAmp,  QRectF(364, 300, 92, 24), QRectF(), true},
            {QStringLiteral("stby"),     ButtonStby, QRectF(464, 300, 92, 24), QRectF(), true},
            {QStringLiteral("lo"),       ButtonLo,   QRectF(564, 300, 92, 24), QRectF(), true},
            {QStringLiteral("pwr"),      ButtonPwr,  QRectF(664, 300, 92, 24), QRectF(), true},
            {QStringLiteral("hold"),     ButtonHold, hold, QRectF(), true},
            {QStringLiteral("peakAvg"),  ButtonPeakAvg, peakAvg, QRectF(), true},
            {QStringLiteral("protect"),  ButtonProtect, protect, QRectF(), true},
            {QStringLiteral("swrReset"), ButtonReset, reset, QRectF(), true},
            {QStringLiteral("spectrumButton"), SpectrumButton, QRectF(310, 88, 500, 24), QRectF(), true},
            {QStringLiteral("spectrumPanel"),  SpectrumPanel,  QRectF(310, 118, 500, 150), QRectF(), true},
        };
        for (Item& item : m_items) {
            item.rect = item.def;
            if (item.kind == GaugeIn) {
                item.sensor = 0;
                item.title = QStringLiteral("Amp-In");
                item.autoScale = !m_classic;
                item.maxWatts = 50.0;
            } else if (item.kind == GaugeOut) {
                item.sensor = 1;
                item.title = QStringLiteral("Amp-Out");
                item.autoScale = !m_classic;
                item.maxWatts = 1500.0;
            }
        }
    }

    QString styleKey() const { return m_classic ? QStringLiteral("classic")
                                               : QStringLiteral("modern"); }

    double autoMaxWatts(int sensor) const
    {
        // POWER_CAL_3: P = coef * V^2 at the 3.68 V detector reference.
        const int type = (m_r.sensorTypes >> (sensor * 2)) & 0x03;
        const double coef = type == 1 ? 800.0 : (type == 2 ? 5.0 : 200.0);
        const double max = coef * 3.68 * 3.68;
        return max < 100.0 ? std::round(max) : std::round(max / 100.0) * 100.0;
    }

    void editGauge(Item& item)
    {
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Meter scale"));
        auto* form = new QFormLayout(&dialog);
        auto* sensor = new QComboBox(&dialog);
        for (int i = 0; i < 4; ++i) {
            sensor->addItem(tr("Sensor %1").arg(i + 1), i);
        }
        sensor->setCurrentIndex(std::clamp(item.sensor < 0 ? 0 : item.sensor, 0, 3));
        auto* title = new QLineEdit(item.title, &dialog);
        auto* autoScale = new QCheckBox(tr("Follow the sensor type (auto full scale)"), &dialog);
        autoScale->setChecked(item.autoScale);
        auto* maxWatts = new QDoubleSpinBox(&dialog);
        maxWatts->setRange(1.0, 20000.0);
        maxWatts->setDecimals(0);
        maxWatts->setValue(item.maxWatts);
        maxWatts->setSuffix(tr(" W"));
        maxWatts->setEnabled(!item.autoScale);
        connect(autoScale, &QCheckBox::toggled, maxWatts, [maxWatts](bool on) {
            maxWatts->setEnabled(!on);
        });
        form->addRow(tr("Input"), sensor);
        form->addRow(tr("Title"), title);
        form->addRow(QString(), autoScale);
        form->addRow(tr("Full scale"), maxWatts);
        auto* hint = new QLabel(tr("Auto: HF-1/UHF-1 ~2700 W, 8 KW ~10800 W, LP-1 ~68 W "
                                   "from the WN-2 sensor type."), &dialog);
        hint->setWordWrap(true);
        form->addRow(hint);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        form->addRow(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) {
            return;
        }
        item.sensor = sensor->currentData().toInt();
        item.title = title->text();
        item.autoScale = autoScale->isChecked();
        item.maxWatts = maxWatts->value();
        saveLayout();
        update();
    }

    void loadLayout()
    {
        QSettings settings(QStringLiteral("WD5Y"), QStringLiteral("WaveNode"));
        for (Item& item : m_items) {
            QString value = settings.value(QStringLiteral("layout/") + styleKey()
                                           + QLatin1Char('/') + item.id).toString();
            if (value.isEmpty() && !m_classic) {
                // Layouts saved before the style switch keep working in Modern.
                value = settings.value(QStringLiteral("layout/") + item.id).toString();
            }
            const QStringList parts = value.split(QLatin1Char(','));
            if (parts.size() >= 4) {
                item.rect = QRectF(parts.at(0).toDouble(), parts.at(1).toDouble(),
                                   std::max(40.0, parts.at(2).toDouble()),
                                   std::max(20.0, parts.at(3).toDouble()));
            }
            if (parts.size() >= 7) {
                item.sensor = parts.at(4).toInt();
                item.autoScale = parts.at(5).toInt() != 0;
                item.maxWatts = std::max(1.0, parts.at(6).toDouble());
            }
            const QString title = settings.value(QStringLiteral("title/") + item.id).toString();
            if (!title.isEmpty()) {
                item.title = title;
            }
        }
    }

    void saveLayout()
    {
        QSettings settings(QStringLiteral("WD5Y"), QStringLiteral("WaveNode"));
        for (const Item& item : m_items) {
            settings.setValue(QStringLiteral("layout/") + styleKey() + QLatin1Char('/') + item.id,
                              QStringLiteral("%1,%2,%3,%4,%5,%6,%7")
                                  .arg(item.rect.x()).arg(item.rect.y())
                                  .arg(item.rect.width()).arg(item.rect.height())
                                  .arg(item.sensor)
                                  .arg(item.autoScale ? 1 : 0)
                                  .arg(item.maxWatts));
            if (!item.title.isEmpty()) {
                settings.setValue(QStringLiteral("title/") + item.id, item.title);
            }
        }
    }

    void drawItem(QPainter& p, const Item& item, bool have)
    {
        int sensor = item.sensor;
        if (item.kind == GaugeIn || item.kind == GaugeOut) {
            if (sensor < 0) {
                sensor = item.kind == GaugeOut ? 1 : 0;
            }
            sensor = std::clamp(sensor, 0, 3);
        } else {
            sensor = 0;
        }
        const double fwd = have ? (m_peakAvg ? m_r.fwdAvgW[sensor]
                                             : m_r.fwdPeakW[sensor]) : 0.0;
        const double ref = have ? (m_peakAvg ? m_r.refAvgW[sensor]
                                             : m_r.refPeakW[sensor]) : 0.0;
        double swr = have ? m_r.swr[sensor] : 0.0;
        if (have && m_peakAvg && fwd > 1.0 && ref > 0.0) {
            const double rho = std::min(1.0, std::sqrt(ref / fwd));
            swr = (1.0 + rho) / std::max(1e-6, 1.0 - rho);
        }

        switch (item.kind) {
        case GaugeIn:
        case GaugeOut: {
            const double maxWatts = item.autoScale ? autoMaxWatts(sensor) : item.maxWatts;
            const QString title = item.title.isEmpty()
                ? (item.kind == GaugeOut ? QStringLiteral("Amp-Out") : QStringLiteral("Amp-In"))
                : item.title;
            if (m_meterClassic) {
                drawCrossGauge(p, item.def, fwd, swr, ref, have, maxWatts, title);
            } else {
                drawGauge(p, item.def.center(), item.def.width() / 2, fwd, swr, ref, have,
                          maxWatts, title);
            }
            break;
        }
        case Temp1C: drawTemp(p, item, 0, false, 100, QStringLiteral("Temp 1 C")); break;
        case Temp1F: drawTemp(p, item, 0, true, 200, QStringLiteral("Temp 1 F")); break;
        case Temp2C: drawTemp(p, item, 1, false, 100, QStringLiteral("Temp 2 C")); break;
        case Temp2F: drawTemp(p, item, 1, true, 200, QStringLiteral("Temp 2 F")); break;
        case TextSwr:
            p.setFont(QFont(QStringLiteral("Segoe UI"), 15, QFont::Bold));
            p.setPen(have && m_protect ? QColor(0xff, 0x8a, 0x20) : QColor(0xff, 0xa0, 0x30));
            p.drawText(item.def, Qt::AlignCenter,
                       have ? QStringLiteral("SWR OK %1").arg(QString::number(std::max(1.0, swr), 'f', 2))
                            : QStringLiteral("SWR --"));
            break;
        case TextPwr:
            p.setFont(QFont(QStringLiteral("Segoe UI"), 11, QFont::Bold));
            p.setPen(QColor(0xff, 0xd0, 0x40));
            p.drawText(item.def, Qt::AlignCenter,
                       QStringLiteral("WN2 %1: %2")
                           .arg(m_peakAvg ? QStringLiteral("Avg Pwr") : QStringLiteral("Pk Pwr"),
                                watts(fwd)));
            break;
        case TextBand:
            p.setFont(QFont(QStringLiteral("Segoe UI"), 11, QFont::Bold));
            p.setPen(QColor(0xc8, 0xd8, 0x44));
            p.drawText(item.def, Qt::AlignCenter,
                       QStringLiteral("Amp Band  %1")
                           .arg(have && !m_r.bandName.isEmpty() ? m_r.bandName
                                                                : QStringLiteral("OFF")));
            break;
        case TextInfo: {
            p.setFont(QFont(QStringLiteral("Segoe UI"), 8));
            p.setPen(QColor(0x8a, 0x9a, 0x8e));
            const QString text = have
                ? QStringLiteral("DC %1 V   %2 A     Temp 1 %3 C / %4 F     Temp 2 %5 C / %6 F")
                      .arg(m_r.dcVolts, 0, 'f', 1)
                      .arg(m_r.dcAmps, 0, 'f', 1)
                      .arg(tempText(m_r.tempC[0], false), tempText(m_r.tempC[0], true),
                           tempText(m_r.tempC[1], false), tempText(m_r.tempC[1], true))
                : QStringLiteral("Waiting for WaveNode USB data");
            p.drawText(item.def, Qt::AlignCenter, text);
            break;
        }
        case ButtonAmp: case ButtonStby: case ButtonLo: case ButtonPwr: {
            const int bit = int(item.kind) - int(ButtonAmp);
            const bool on = (m_outputMask & (1 << bit)) != 0;
            const char* off[] = {"Amp-Off", "Stby", "Lo-Pwr", "Pwr-Off"};
            const char* onText[] = {"Amp-On", "Rdy", "Hi-Pwr", "Pwr-On"};
            drawButton(p, item.def, QString::fromLatin1(on ? onText[bit] : off[bit]), on);
            break;
        }
        case ButtonHold:
            drawButton(p, item.def, m_hold ? QStringLiteral("Hold On")
                                           : QStringLiteral("Hold Off"), m_hold);
            break;
        case ButtonPeakAvg:
            drawButton(p, item.def, m_peakAvg ? QStringLiteral("AVG")
                                              : QStringLiteral("PK"), m_peakAvg);
            break;
        case ButtonProtect:
            drawButton(p, item.def, m_protect ? QStringLiteral("Protect On")
                                              : QStringLiteral("Protect Off"), m_protect);
            break;
        case ButtonReset:
            drawButton(p, item.def, QStringLiteral("SWR Reset"), false);
            break;
        case SpectrumButton:
            drawButton(p, item.def, QStringLiteral("Output Spectrum"), m_spectrumOn);
            break;
        case SpectrumPanel:
            drawSpectrum(p, item.def);
            break;
        }
    }

    void drawCrossGauge(QPainter& p, const QRectF& face, double fwd, double swr,
                        double ref, bool have, double maxWatts, const QString& title)
    {
        // Nereus cross-needle geometry: one pivot at the bottom centre, the
        // forward-power arc sweeping up from the lower left and the SWR arc
        // from the lower right; both meet at 12 o'clock.
        p.fillRect(face, m_classic ? QColor(0x1e, 0x1e, 0x1e)
                                   : QColor(0x0b, 0x14, 0x10));
        const QPointF pivot(face.center().x(), face.top() + face.height() * 0.62);
        const double radius = std::min(face.width() * 0.40, face.height() * 0.36);
        const double powerStart = 200.0;
        const double powerEnd = 90.0;
        const double swrStart = -20.0;
        const double swrEnd = 90.0;
        const auto at = [&](double angle, double r) {
            const double a = qDegreesToRadians(angle);
            return QPointF(pivot.x() + std::cos(a) * r,
                           pivot.y() - std::sin(a) * r);
        };
        const auto arc = [&](QPainter& painter, double from, double to, double r,
                             const QColor& colour, double width) {
            QPainterPath path;
            constexpr int steps = 48;
            for (int i = 0; i <= steps; ++i) {
                const double angle = from + (to - from) * double(i) / steps;
                const QPointF point = at(angle, r);
                if (i == 0) { path.moveTo(point); } else { path.lineTo(point); }
            }
            painter.setPen(QPen(colour, width));
            painter.drawPath(path);
        };

        const double swrRadius = radius - 12.0;
        arc(p, powerStart, powerEnd, radius, QColor(0xd0, 0x40, 0x40), 2.6);
        arc(p, swrStart, swrEnd, swrRadius, QColor(0x28, 0xa0, 0x3a), 2.6);

        p.setFont(QFont(QStringLiteral("Segoe UI"), 7, QFont::DemiBold));
        const auto powerT = [&](double t) { return powerStart + (powerEnd - powerStart) * t; };
        const auto swrT = [&](double t) { return swrStart + (swrEnd - swrStart) * t; };
        // Nereus inks a tick at every calibration point and labels only the
        // sparse set (0/quarter/full, 1.0/1.5/2.0/2.5). Do the same.
        for (int i = 0; i <= 40; ++i) {
            const double t = double(i) / 40.0;
            const double angle = powerT(t);
            const bool major = (i % 10) == 0;
            const QPointF outer = at(angle, radius + 2);
            const QPointF inner = at(angle, radius - (major ? 7.0 : 3.0));
            p.setPen(QPen(QColor(0xe0, 0x50, 0x40), major ? 1.6 : 1.0));
            p.drawLine(inner, outer);
            if (major) {
                const QPointF label = at(angle, radius + 14);
                p.setPen(QColor(0xf0, 0x90, 0x80));
                p.drawText(QRectF(label.x() - 18, label.y() - 6, 36, 12),
                           Qt::AlignCenter,
                           QString::number(t * maxWatts, 'f', maxWatts < 100.0 ? 1 : 0));
            }
        }
        for (int i = 0; i <= 30; ++i) {
            const double value = 1.0 + i * 0.05;
            const double t = double(i) / 30.0;
            const double angle = swrT(t);
            const bool major = (i % 10) == 0;
            const QPointF outer = at(angle, swrRadius + 2);
            const QPointF inner = at(angle, swrRadius - (major ? 7.0 : 3.0));
            p.setPen(QPen(QColor(0x3a, 0xd0, 0x5a), major ? 1.6 : 1.0));
            p.drawLine(inner, outer);
            if (major) {
                // Offset the label off the needle line so the SWR 1.0 reading
                // does not sit under the needle at rest, and clear the face
                // behind it so the value stays readable.
                const QPointF label = at(angle + 7.0, swrRadius - 16);
                const QRectF box(label.x() - 16, label.y() - 6, 32, 12);
                p.fillRect(box, QColor(0x1e, 0x1e, 0x1e));
                p.setPen(QColor(0x7f, 0xe0, 0x7f));
                p.drawText(box, Qt::AlignCenter, QString::number(value, 'f', 1));
            }
        }

        const double powerTValue = have && maxWatts > 0.0
            ? std::clamp(fwd / maxWatts, 0.0, 1.0) : 0.0;
        const double swrValue = have ? std::clamp((std::max(1.0, swr) - 1.0) / 1.5, 0.0, 1.0)
                                     : 0.0;
        p.setPen(QPen(QColor(0xe0, 0x50, 0x40), 2.4));
        p.drawLine(pivot, at(powerT(powerTValue), radius - 4));
        p.setPen(QPen(QColor(0x3a, 0xd0, 0x5a), 2.4));
        p.drawLine(pivot, at(swrT(swrValue), swrRadius - 4));

        p.setBrush(QColor(0x20, 0x24, 0x22));
        p.setPen(QPen(QColor(0x6a, 0x7a, 0x6e), 1));
        p.drawEllipse(pivot, 6, 6);

        p.setFont(QFont(QStringLiteral("Segoe UI"), 7));
        p.setPen(QColor(0xc8, 0xc8, 0xc8));
        p.drawText(QRectF(face.left() + 6, face.bottom() - 58, face.width() - 12, 12),
                   Qt::AlignCenter,
                   QStringLiteral("RF %1W    REF %2W").arg(watts(fwd), watts(ref)));
        p.setPen(QColor(0x9f, 0xe0, 0x9f));
        p.drawText(QRectF(face.left() + 6, face.bottom() - 45, face.width() - 12, 12),
                   Qt::AlignCenter,
                   QStringLiteral("SWR %1")
                       .arg(have && swr > 0.0 ? QString::number(swr, 'f', 2)
                                              : QStringLiteral("--")));
        p.setPen(QColor(0xf0, 0xf0, 0xf0));
        p.setFont(QFont(QStringLiteral("Segoe UI"), 15, QFont::DemiBold));
        p.drawText(QRectF(face.left() + 6, face.bottom() - 28, face.width() - 12, 22),
                   Qt::AlignCenter, title);
    }

    void drawGauge(QPainter& p, const QPointF& c, double radius, double fwd,
                   double swr, double ref, bool have, double maxWatts,
                   const QString& title)
    {
        p.setPen(QPen(m_classic ? QColor(0x40, 0x40, 0x40) : QColor(0x3a, 0x4a, 0x40), 2));
        p.setBrush(m_classic ? QColor(0x12, 0x12, 0x12) : QColor(0x0b, 0x14, 0x10));
        p.drawEllipse(c, radius, radius);

        const QRectF arcRect(c.x() - radius + 12, c.y() - radius + 12,
                             (radius - 12) * 2, (radius - 12) * 2);
        const auto angleFor = [](double value) {
            const double t = std::clamp((value - 1.0) / 1.5, 0.0, 1.0);
            return 225.0 - 270.0 * t;
        };
        p.setPen(QPen(QColor(0x28, 0x8a, 0x3a), 3));
        p.drawArc(arcRect, int(angleFor(1.0) * 16), int(-(angleFor(1.0) - angleFor(1.5)) * 16));
        p.setPen(QPen(QColor(0xd0, 0x40, 0x40), 3));
        p.drawArc(arcRect, int(angleFor(1.5) * 16), int(-(angleFor(1.5) - angleFor(2.5)) * 16));

        p.setFont(QFont(QStringLiteral("Segoe UI"), 8));
        for (double t = 1.0; t <= 2.5001; t += 0.1) {
            const double a = qDegreesToRadians(angleFor(t));
            const QPointF outer(c.x() + std::cos(a) * (radius - 14),
                                c.y() - std::sin(a) * (radius - 14));
            const QPointF inner(c.x() + std::cos(a) * (radius - 22),
                                c.y() - std::sin(a) * (radius - 22));
            p.setPen(QColor(0x8a, 0x9a, 0x8e));
            p.drawLine(inner, outer);
            if (std::abs(t - std::round(t * 2) / 2.0) < 0.001) {
                const QPointF label(c.x() + std::cos(a) * (radius - 38),
                                    c.y() - std::sin(a) * (radius - 38));
                p.setPen(QColor(0x9a, 0xaa, 0x9e));
                p.drawText(QRectF(label.x() - 14, label.y() - 7, 28, 14),
                           Qt::AlignCenter, QString::number(t, 'f', 1));
            }
        }

        const double swrAngle = have ? angleFor(std::max(1.0, swr)) : angleFor(1.0);
        const auto needle = [&](double angle, const QColor& color, double length) {
            const double a = qDegreesToRadians(angle);
            p.setPen(QPen(color, 2.4));
            p.drawLine(c, QPointF(c.x() + std::cos(a) * length,
                                  c.y() - std::sin(a) * length));
        };
        needle(swrAngle, QColor(0x3a, 0xd0, 0x5a), radius - 26);
        const double powerT = have && maxWatts > 0.0
            ? std::clamp(fwd / maxWatts, 0.0, 1.0) : 0.0;
        needle(225.0 - 270.0 * (0.25 + 0.5 * powerT), QColor(0xe0, 0x50, 0x40), radius - 32);

        p.setFont(QFont(QStringLiteral("Segoe UI"), 7, QFont::DemiBold));
        for (int step = 0; step <= 4; ++step) {
            const double t = step / 4.0;
            const double a = qDegreesToRadians(157.5 - 135.0 * t);
            const QPointF outer(c.x() + std::cos(a) * (radius + 5),
                                c.y() - std::sin(a) * (radius + 5));
            const QPointF inner(c.x() + std::cos(a) * (radius - 4),
                                c.y() - std::sin(a) * (radius - 4));
            p.setPen(QPen(QColor(0xe0, 0x50, 0x40), 2));
            p.drawLine(inner, outer);
            const QPointF label(c.x() + std::cos(a) * (radius + 20),
                                c.y() - std::sin(a) * (radius + 20));
            p.setPen(QColor(0xf0, 0x90, 0x80));
            p.drawText(QRectF(label.x() - 20, label.y() - 6, 40, 12),
                       Qt::AlignCenter,
                       QString::number(step * maxWatts / 4.0, 'f', maxWatts < 100.0 ? 1 : 0));
        }
        p.setPen(QColor(0x3a, 0xd0, 0x5a));
        p.drawText(QRectF(c.x() - 74, c.y() + 34, 40, 12), Qt::AlignLeft,
                   QStringLiteral("SWR"));

        p.setBrush(QColor(0x20, 0x24, 0x22));
        p.setPen(QPen(QColor(0x6a, 0x7a, 0x6e), 1));
        p.drawEllipse(c, 7, 7);

        p.setPen(QColor(m_classic ? 0xff : 0xd6, m_classic ? 0xd2 : 0xf0,
                        m_classic ? 0x4a : 0xd8));
        p.setFont(QFont(QStringLiteral("Segoe UI"), 11, QFont::DemiBold));
        p.drawText(QRectF(c.x() - 90, c.y() + 58, 180, 18), Qt::AlignCenter, title);
        p.setFont(QFont(QStringLiteral("Segoe UI"), 8));
        p.setPen(QColor(m_classic ? 0xe0 : 0xc0, m_classic ? 0xe0 : 0xd8,
                        m_classic ? 0xe0 : 0xc4));
        p.drawText(QRectF(c.x() - 92, c.y() + 76, 184, 14), Qt::AlignCenter,
                   QStringLiteral("RF %1W   SWR %2   REF %3W")
                       .arg(watts(fwd))
                       .arg(have && swr > 0.0 ? QString::number(swr, 'f', 2) : QStringLiteral("--"))
                       .arg(watts(ref)));
    }

    void drawTemp(QPainter& p, const Item& item, int aux, bool fahrenheit,
                  double rangeMax, const QString& label)
    {
        const QRectF box = item.def;
        p.setPen(m_classic ? QColor(0xff, 0xd2, 0x4a) : QColor(0x4f, 0xbf, 0x5a));
        p.setFont(QFont(QStringLiteral("Segoe UI"), 7));
        p.drawText(QRectF(box.left(), box.top() - 2, box.width(), 12),
                   Qt::AlignLeft | Qt::AlignVCenter, label);
        const double value = m_r.valid
            ? (fahrenheit ? m_r.tempF[aux] : m_r.tempC[aux]) : 0.0;
        p.setPen(m_classic ? QColor(0xff, 0x90, 0x90) : QColor(0xf0, 0x80, 0xb0));
        p.setFont(QFont(QStringLiteral("Segoe UI"), 8, QFont::DemiBold));
        p.drawText(QRectF(box.left(), box.top() + 12, box.width(), 14),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   m_r.valid ? QStringLiteral("%1 %2").arg(value, 0, 'f', 1)
                                   .arg(fahrenheit ? QStringLiteral("F") : QStringLiteral("C"))
                             : QStringLiteral("--"));
        const QRectF bar(box.left(), box.top() + 34, box.width() - 4, 6);
        p.fillRect(bar, m_classic ? QColor(0x20, 0x20, 0x20) : QColor(0x18, 0x20, 0x1c));
        const double frac = rangeMax > 0 ? std::clamp(value / rangeMax, 0.0, 1.0) : 0.0;
        p.fillRect(QRectF(bar.left(), bar.top(), bar.width() * frac, bar.height()),
                   m_classic ? (aux == 0 ? QColor(0xff, 0x40, 0x40)
                                         : QColor(0xff, 0x99, 0xcc))
                             : QColor(0x40, 0xbf, 0x5a));
        p.setFont(QFont(QStringLiteral("Segoe UI"), 7));
        p.setPen(QColor(0xb0, 0xb0, 0xb0));
        p.drawText(QRectF(bar.left() - 2, bar.bottom() + 2, 20, 12), Qt::AlignLeft,
                   QStringLiteral("0"));
        p.drawText(QRectF(bar.center().x() - 14, bar.bottom() + 2, 28, 12),
                   Qt::AlignCenter, QString::number(rangeMax / 2));
        p.drawText(QRectF(bar.right() - 26, bar.bottom() + 2, 28, 12),
                   Qt::AlignRight, QString::number(rangeMax));
    }

    void drawButton(QPainter& p, const QRectF& box, const QString& text, bool checked)
    {
        p.setPen(QPen(checked ? (m_classic ? QColor(0xff, 0xd2, 0x4a)
                                          : QColor(0x3f, 0xbf, 0x5a))
                               : QColor(0x55, 0x55, 0x55), 1));
        p.setBrush(checked ? (m_classic ? QColor(0x5a, 0x4a, 0x1d)
                                        : QColor(0x1d, 0x5a, 0x2a))
                           : QColor(0x2a, 0x2a, 0x2a));
        p.drawRoundedRect(box, 2, 2);
        p.setPen(checked ? QColor(0xff, 0xff, 0xff) : QColor(0xdd, 0xdd, 0xdd));
        p.setFont(QFont(QStringLiteral("Segoe UI"), 9, QFont::DemiBold));
        p.drawText(box, Qt::AlignCenter, text);
    }

    double levelNear(const QVector<double>& db, double hz, double binHz) const
    {
        const int bins = db.size();
        int bin = int(std::lround(std::abs(hz) / binHz));
        bin = std::clamp(bin, 1, bins - 1);
        double best = db[bin];
        for (int k = -2; k <= 2; ++k) {
            const int j = bin + k;
            if (j >= 1 && j < bins) {
                best = std::max(best, db[j]);
            }
        }
        return best;
    }

    void analyzeSpectrum()
    {
        m_quality = SpectrumQuality{};
        m_imd3 = SpectrumImd3{};
        if (m_spectrumDb.size() < 16) {
            return;
        }
        constexpr int fftSize = 2048;
        const double binHz = m_sampleRate / double(fftSize);
        if (!(binHz > 0.0)) {
            return;
        }
        const QVector<double>& db = m_spectrumDb;
        const int bins = db.size();
        const double edge = std::max(1000.0, m_spanHz * 0.5);

        // Voice/CW/AM shoulder: strongest in-band component, then the worst
        // component outside the passband (with a guard either side).
        double low = 150.0;
        double high = 2850.0;
        if (edge > high + 400.0) {
            const int first = std::clamp(int(std::ceil(low / binHz)), 1, bins - 1);
            const int last = std::clamp(int(std::floor(high / binHz)), first, bins - 1);
            double reference = db[first];
            for (int i = first + 1; i <= last; ++i) {
                reference = std::max(reference, db[i]);
            }
            if (reference > m_floorDb + 3.0) {
                const double guard = 200.0;
                double worst = m_floorDb;
                int worstBin = -1;
                const auto scan = [&](double from, double to) {
                    const int a = std::clamp(int(std::ceil(from / binHz)), 1, bins - 1);
                    const int b = std::clamp(int(std::floor(to / binHz)), 1, bins - 1);
                    for (int i = a; i <= b; ++i) {
                        if (db[i] > worst) {
                            worst = db[i];
                            worstBin = i;
                        }
                    }
                };
                if (low - guard > 60.0) {
                    scan(60.0, low - guard);
                }
                if (high + guard < edge) {
                    scan(high + guard, edge);
                }
                if (worstBin >= 0) {
                    m_quality.valid = true;
                    m_quality.shoulderDb = worst - reference;
                    m_quality.worstHz = worstBin * binHz;
                    m_quality.inLowHz = low;
                    m_quality.inHighHz = high;
                }
            }
        }

        // Two-tone IMD3: only when the frame contains a comparable pair well
        // above the floor. Voice normally fails this and falls back to the
        // shoulder reading above.
        struct Peak { int bin; double db; };
        QVector<Peak> peaks;
        const int firstBin = std::clamp(int(std::lround(150.0 / binHz)), 3, bins - 1);
        const int lastBin = std::clamp(int(std::floor(edge / binHz)), firstBin, bins - 1);
        for (int i = firstBin; i < lastBin; ++i) {
            if (db[i] >= db[i - 1] && db[i] > db[i + 1]
                && db[i] > m_floorDb + 6.0) {
                peaks.append({i, db[i]});
            }
        }
        if (peaks.size() < 2) {
            return;
        }
        std::sort(peaks.begin(), peaks.end(),
                  [](const Peak& a, const Peak& b) { return a.db > b.db; });
        const Peak& strongest = peaks.front();
        const int minSep = std::max(3, int(std::lround(200.0 / binHz)));
        const Peak* second = nullptr;
        for (const Peak& candidate : peaks) {
            if (std::abs(candidate.bin - strongest.bin) >= minSep) {
                second = &candidate;
                break;
            }
        }
        if (!second || second->db < strongest.db - 6.0) {
            return;
        }
        const int loud = int(std::count_if(peaks.begin(), peaks.end(), [&](const Peak& p) {
            return p.db >= strongest.db - 10.0;
        }));
        if (loud > 4) {
            return;
        }
        double a = strongest.bin * binHz;
        double b = second->bin * binHz;
        if (a > b) {
            std::swap(a, b);
        }
        if (b - a < 80.0 || std::abs(b - 2.0 * a) < 2.0 * binHz) {
            return;
        }
        const double reference = std::max(strongest.db, second->db);
        const auto product = [&](double hz, bool& visible) {
            visible = std::abs(hz) <= edge + binHz;
            return levelNear(db, hz, binHz) - reference;
        };
        SpectrumImd3 out;
        out.lowHz = std::abs(2.0 * a - b);
        out.highHz = std::abs(2.0 * b - a);
        out.lowVisible = out.lowHz <= edge + binHz;
        out.highVisible = out.highHz <= edge + binHz;
        const double guard = binHz;
        out.worstDb = std::max(product(out.lowHz, out.lowVisible),
                               product(out.highHz, out.highVisible));
        out.valid = out.lowHz > 60.0 && out.highHz > 60.0
            && std::abs(out.lowHz - a) > guard && std::abs(out.lowHz - b) > guard
            && std::abs(out.highHz - a) > guard && std::abs(out.highHz - b) > guard
            && out.worstDb < -6.0;
        if (out.valid) {
            m_imd3 = out;
        }
    }

    void drawSpectrum(QPainter& p, const QRectF& r)
    {        p.fillRect(r, m_classic ? QColor(0x10, 0x10, 0x10)
                                : QColor(0x08, 0x12, 0x0d));
        p.setPen(QPen(m_classic ? QColor(0x40, 0x40, 0x40)
                                : QColor(0x2a, 0x4a, 0x38), 1));
        p.drawRect(r);

        const QRectF plot = r.adjusted(28, 18, -8, -16);
        p.setFont(QFont(QStringLiteral("Segoe UI"), 7));
        p.setPen(QColor(0x8a, 0xc0, 0x9a));
        p.drawText(QRectF(r.left() + 6, r.top() + 2, r.width() - 12, 14),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   m_haveSpectrum
                       ? QStringLiteral("Output Spectrum  Peak %1 kHz  Span %2 kHz")
                             .arg(m_peakHz / 1000.0, 0, 'f', 1)
                             .arg(m_spanHz / 1000.0, 0, 'f', 0)
                       : QStringLiteral("Output Spectrum  waiting for fast samples"));

        // Voice/CW/AM cleanliness (shoulder) works on speech; IMD3 appears
        // only when a comparable two-tone pair is present.
        QString measure;
        if (m_imd3.valid) {
            measure += QStringLiteral("IMD3 %1 dBc").arg(m_imd3.worstDb, 0, 'f', 1);
        }
        if (m_quality.valid) {
            if (!measure.isEmpty()) { measure += QStringLiteral("   "); }
            measure += QStringLiteral("Shdr %1 dBc").arg(m_quality.shoulderDb, 0, 'f', 1);
        }
        if (!measure.isEmpty()) {
            p.setPen(QColor(0xff, 0xd2, 0x4a));
            p.drawText(QRectF(r.left() + 6, r.top() + 2, r.width() - 12, 14),
                       Qt::AlignRight | Qt::AlignVCenter, measure);
        }

        p.setPen(QColor(0x1f, 0x33, 0x28));
        for (int i = 0; i <= 4; ++i) {
            const double y = plot.top() + plot.height() * i / 4.0;
            p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
            p.setPen(QColor(0x6a, 0x8a, 0x76));
            p.drawText(QRectF(r.left() + 1, y - 6, 26, 12), Qt::AlignRight | Qt::AlignVCenter,
                       QString::number(int(m_floorDb * (1.0 - i / 4.0))));
            p.setPen(QColor(0x1f, 0x33, 0x28));
        }
        for (int i = 0; i <= 4; ++i) {
            const double x = plot.left() + plot.width() * i / 4.0;
            p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
            const double hz = -m_spanHz / 2.0 + m_spanHz * i / 4.0;
            p.setPen(QColor(0x6a, 0x8a, 0x76));
            p.drawText(QRectF(x - 30, plot.bottom() + 1, 60, 12), Qt::AlignCenter,
                       QString::number(hz / 1000.0, 'f', 1) + QStringLiteral("k"));
            p.setPen(QColor(0x1f, 0x33, 0x28));
        }
        if (!m_haveSpectrum || m_spectrumDb.isEmpty()) {
            return;
        }
        QPainterPath trace;
        const int bins = m_spectrumDb.size();
        for (int x = 0; x <= int(plot.width()); ++x) {
            const double hz = -m_spanHz / 2.0 + m_spanHz * x / std::max(1.0, plot.width());
            const int bin = int(std::abs(hz) / (m_sampleRate / 2.0) * (bins - 1));
            const double db = m_spectrumDb[std::clamp(bin, 0, bins - 1)];
            const double t = std::clamp((db - m_floorDb) / -m_floorDb, 0.0, 1.0);
            const double y = plot.bottom() - t * plot.height();
            if (x == 0) {
                trace.moveTo(plot.left(), y);
            } else {
                trace.lineTo(plot.left() + x, y);
            }
        }
        p.setPen(QPen(QColor(0x40, 0xe0, 0x80), 1.2));
        p.drawPath(trace);
    }

    WaveNodeReadings m_r;
    WaveNodeReadings m_live;
    bool m_hold = false;
    bool m_peakAvg = false;
    bool m_protect = true;
    bool m_protectInit = false;
    QVector<double> m_spectrumDb;
    QVector<double> m_accumDb;
    SpectrumQuality m_quality;
    SpectrumImd3 m_imd3;
    int m_accumCount = 0;
    int m_averageFrames = 4;
    double m_floorDb = -100.0;
    double m_sampleRate = 40000.0;
    double m_spanHz = 40000.0;
    double m_peakHz = 0.0;
    bool m_haveSpectrum = false;
    bool m_spectrumOn = false;

    QLabel* m_status = nullptr;
    QPushButton* m_editButton = nullptr;
    QPushButton* m_resetButton = nullptr;
    QComboBox* m_styleBox = nullptr;
    QComboBox* m_meterBox = nullptr;
    QVector<Item> m_items;
    QString m_selected;
    bool m_classic = false;
    bool m_meterClassic = false;
    int m_dragIndex = -1;
    bool m_resizing = false;
    bool m_edit = false;
    QPointF m_dragStart;
    QRectF m_dragRect;
    int m_outputMask = 0;
    double m_scale = 1.0;
    QPointF m_origin;
};

class WaveNodeWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit WaveNodeWindow(QWidget* parent = nullptr)
        : QMainWindow(parent)
    {
        setWindowTitle(QStringLiteral("WaveNode 2026.12.11"));
        m_face = new WaveNodeFace(this);
        setCentralWidget(m_face);
        resize(kPanelW, kPanelH);

        connect(&m_usb, &WaveNodeUsb::readingsChanged,
                m_face, &WaveNodeFace::setReadings);
        connect(&m_usb, &WaveNodeUsb::statusChanged, this,
                [this](const QString& s) { m_face->setStatusText(s); });
        connect(m_face, &WaveNodeFace::outputsChanged,
                &m_usb, &WaveNodeUsb::setOutputs);
        connect(m_face, &WaveNodeFace::protectChanged,
                &m_usb, &WaveNodeUsb::setSwrProtect);
        connect(m_face, &WaveNodeFace::swrResetRequested,
                &m_usb, &WaveNodeUsb::resetSwr);
        connect(m_face, &WaveNodeFace::spectrumToggled,
                &m_usb, &WaveNodeUsb::setScopeEnabled);
        connect(&m_usb, &WaveNodeUsb::fastSamples,
                m_face, &WaveNodeFace::setFastSamples);
        m_usb.setScopeChannel(1);
        m_usb.setScopeRange(0);

        QSettings settings(QStringLiteral("WD5Y"), QStringLiteral("WaveNode"));
        restoreGeometry(settings.value(QStringLiteral("geometry")).toByteArray());
        const QString port = settings.value(QStringLiteral("port")).toString();
        m_usb.start(port);
    }

    ~WaveNodeWindow() override
    {
        QSettings settings(QStringLiteral("WD5Y"), QStringLiteral("WaveNode"));
        settings.setValue(QStringLiteral("geometry"), saveGeometry());
        settings.setValue(QStringLiteral("port"), m_usb.portName());
        m_usb.stop();
    }

private:
    WaveNodeUsb m_usb;
    WaveNodeFace* m_face = nullptr;
};

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("WD5Y"));
    QCoreApplication::setApplicationName(QStringLiteral("WaveNode"));
    QCoreApplication::setApplicationVersion(QStringLiteral("2026.12.11"));

    app.setStyle(QStringLiteral("Fusion"));
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(0x06, 0x0a, 0x08));
    pal.setColor(QPalette::WindowText, QColor(0xd0, 0xe8, 0xd4));
    pal.setColor(QPalette::Base, QColor(0x0b, 0x12, 0x0e));
    pal.setColor(QPalette::Text, QColor(0xd0, 0xe8, 0xd4));
    pal.setColor(QPalette::Button, QColor(0x2a, 0x2a, 0x2a));
    pal.setColor(QPalette::ButtonText, QColor(0xdd, 0xdd, 0xdd));
    app.setPalette(pal);

    WaveNodeWindow window;
    window.show();
    return app.exec();
}

#include "main.moc"
