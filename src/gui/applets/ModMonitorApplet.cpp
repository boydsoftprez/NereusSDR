// =================================================================
// src/gui/applets/ModMonitorApplet.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original file.  See header.
//
// Modification history (NereusSDR):
//   2026-12-26 - The trace is drawn by the column, only when it changed, and
//                goes blank after a transmission. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-26 - The peak lamp threshold boxes hold their longest number.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-12 - Workspace font B floor for scope scale labels, J.J. Boyd
//                (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-09-27   R-IOS-13 / R-R3-49: the Core's readings in a remote
//                window (txModMonitorVersion 1). J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-25   A remote window says why it has no readings outside AM, SAM
//                and DSB. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
// =================================================================
#include "gui/applets/ModMonitorApplet.h"

#include "core/AppSettings.h"
#include "core/session/ModMonitorPublisher.h"
#include "gui/HGauge.h"
#include "gui/VintageModMeterWidget.h"
#include "gui/StyleConstants.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace NereusSDR {

namespace {
constexpr auto kKeySource   = "ModMon/Source";
constexpr auto kKeyPosFlash = "ModMon/PosFlashPct";
constexpr auto kKeyNegFlash = "ModMon/NegFlashPct";
constexpr auto kKeyFbStream = "ModMon/FbStream";
constexpr auto kKeyVintage  = "ModMon/VintageMeters";
constexpr int  kRefreshMs   = 33;

// ── The scope trace, drawn by the column ────────────────────────────────────
// The analyzer hands over half a second at 8 kHz: some 4000 points, several to
// every pixel across. Stroking all of them costs a great deal once the trace is
// noise, and shows no more than the lowest and highest point of each column.
struct TraceShape {
    QPolygonF inner;          // left to right, the side nearest the zero line
    QList<QPolygonF> lines;   // where the trace moves slowly
    QList<QRectF> bars;       // where it covers a column from low to high
};

template <typename YFor>
TraceShape shapeTrace(const std::vector<float>& trace, const QRectF& r, double dpr, double penWidth,
                      double zeroY, const YFor& yFor)
{
    TraceShape shape;
    const std::size_t count = trace.size();
    if (count < 2) {
        return shape;
    }
    const double dx = r.width() / static_cast<double>(count - 1);
    const int columns = std::max(1, static_cast<int>(std::ceil(r.width() * dpr)));
    const auto pointAt = [&](std::size_t i) {
        return QPointF(r.left() + dx * static_cast<double>(i), yFor(trace[i]));
    };
    if (count <= static_cast<std::size_t>(columns)) {
        QPolygonF line;
        line.reserve(static_cast<qsizetype>(count));
        for (std::size_t i = 0; i < count; ++i) { line.append(pointAt(i)); }
        shape.inner = line;
        shape.lines.append(line);
        return shape;
    }

    // Columns are the screen's own pixels, so a bar never falls between two.
    const auto columnOf = [&](std::size_t i) {
        return static_cast<int>(std::floor((r.left() + dx * static_cast<double>(i)) * dpr));
    };
    // A column the trace goes up and down in is one bar; elsewhere the line
    // itself is drawn.
    constexpr double kNoisyPx = 2.0;
    constexpr double kNoisyTravel = 1.5;
    QPolygonF line;
    QPointF previous = pointAt(0);
    std::size_t next = 0;
    while (next < count) {
        const int column = columnOf(next);
        // From the last point of the column before, so nothing is left open.
        QPointF low = previous;    // on the screen: the smallest y
        QPointF high = previous;
        QPointF last = previous;
        double travel = 0.0;
        while (next < count && columnOf(next) == column) {
            const QPointF point = pointAt(next++);
            travel += std::abs(point.y() - last.y());
            if (point.y() < low.y())  { low = point; }
            if (point.y() > high.y()) { high = point; }
            last = point;
        }
        const double range = high.y() - low.y();
        if (range * dpr > kNoisyPx && travel > kNoisyTravel * range) {
            if (line.size() > 1) { shape.lines.append(line); }
            line.clear();
            const double left = column / dpr;
            const double right = left + 1.0 / dpr;
            shape.bars.append(QRectF((left + right - penWidth) / 2.0, low.y() - penWidth / 2.0,
                                     penWidth, range + penWidth));
            const double nearest = std::clamp(zeroY, low.y(), high.y());
            shape.inner.append(QPointF(left, nearest));
            shape.inner.append(QPointF(right, nearest));
        } else {
            const auto add = [&](const QPointF& point) {
                if (line.isEmpty() || line.last() != point) {
                    line.append(point);
                    shape.inner.append(point);
                }
            };
            add(previous);
            add(low.x() <= high.x() ? low : high);
            add(low.x() <= high.x() ? high : low);
            add(last);
        }
        previous = last;
    }
    if (line.size() > 1) { shape.lines.append(line); }
    return shape;
}

// Draws the trace itself; returns how many points and bars that took.
int strokeTrace(QPainter& p, const TraceShape& shape, const QPen& pen)
{
    int pieces = static_cast<int>(shape.bars.size());
    p.setBrush(Qt::NoBrush);
    p.setPen(pen);
    for (const QPolygonF& line : shape.lines) {
        QPainterPath path;
        path.addPolygon(line);
        p.drawPath(path);
        pieces += static_cast<int>(line.size());
    }
    for (const QRectF& bar : shape.bars) {
        p.fillRect(bar, pen.color());
    }
    return pieces;
}
}

// ---------------------------------------------------------------------------
// ModScopeWidget
// ---------------------------------------------------------------------------
ModScopeWidget::ModScopeWidget(QWidget* parent) : QWidget(parent)
{
    setMinimumHeight(60);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void ModScopeWidget::setTrace(std::vector<float> pct)
{
    if (pct == m_trace) {
        return;   // nothing new to draw
    }
    m_trace = std::move(pct);
    update();
}

void ModScopeWidget::setFlashThresholds(double posPct, double negPct)
{
    if (posPct == m_posFlash && negPct == m_negFlash) {
        return;
    }
    m_posFlash = posPct;
    m_negFlash = negPct;
    update();
}

void ModScopeWidget::setVintage(bool on)
{
    if (m_vintage != on) {
        m_vintage = on;
        update();
    }
}

void ModScopeWidget::setMessage(const QString& message)
{
    if (m_message != message) {
        m_message = message;
        update();
    }
}

void ModScopeWidget::paintMessage(QPainter& p) const
{
    if (m_message.isEmpty()) {
        return;
    }
    QFont f = font();
    f.setPixelSize(11);
    p.setFont(WorkspacePreview::readableFont(f));
    p.setPen(QColor(Style::kTextSecondary));
    // Clear of the scale labels at the left.
    p.drawText(rect().adjusted(34, 4, -6, -4), Qt::AlignCenter | Qt::TextWordWrap, m_message);
}

void ModScopeWidget::paintEvent(QPaintEvent* /*event*/)
{
    ++m_paints;
    m_piecesDrawn = 0;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

    if (m_vintage) {
        // Broadcast-monitor look: dark green screen, orange graticule,
        // envelope drawn mirrored about the centre line and filled.
        p.fillRect(r, QColor(0x10, 0x30, 0x18));
        p.setPen(QPen(QColor(0xc0, 0x70, 0x30, 170), 1.0));
        const int cols = 10, rows = 6;
        for (int i = 1; i < cols; ++i) {
            const double x = r.left() + r.width() * i / cols;
            p.drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
        }
        for (int j = 1; j < rows; ++j) {
            const double y = r.top() + r.height() * j / rows;
            p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
        }
        p.setPen(QPen(QColor(0x90, 0x90, 0xa0), 1.0));
        p.drawRect(r);
        if (m_trace.size() >= 2) {
            // Envelope amplitude relative to carrier: (100 + pct) / 100,
            // full scale at 2.6 (= +160 %).
            const double mid = r.center().y();
            const double half = r.height() / 2.0 * 0.92;
            const auto upperY = [mid, half](float pct) {
                return mid - std::clamp((100.0 + pct) / 260.0, 0.0, 1.0) * half;
            };
            const auto mirrored = [mid](QPolygonF points) {
                for (QPointF& point : points) { point.setY(2.0 * mid - point.y()); }
                return points;
            };
            const TraceShape top = shapeTrace(m_trace, r, p.deviceTransform().m11(), 1.0, mid, upperY);
            QPolygonF fill = top.inner;
            const QPolygonF lower = mirrored(top.inner);
            for (auto it = lower.crbegin(); it != lower.crend(); ++it) { fill.append(*it); }
            QPainterPath fillPath;
            fillPath.addPolygon(fill);
            fillPath.closeSubpath();
            p.fillPath(fillPath, QColor(0x8c, 0xe0, 0x50));
            TraceShape bottom;
            for (const QPolygonF& line : top.lines) { bottom.lines.append(mirrored(line)); }
            for (const QRectF& bar : top.bars) {
                bottom.bars.append(QRectF(bar.left(), 2.0 * mid - bar.bottom(), bar.width(), bar.height()));
            }
            m_piecesDrawn = static_cast<int>(fill.size())
                + strokeTrace(p, top, QPen(QColor(0x50, 0x90, 0x30), 1.0))
                + strokeTrace(p, bottom, QPen(QColor(0x50, 0x90, 0x30), 1.0));
        }
        paintMessage(p);
        return;
    }
    p.fillRect(r, QColor(Style::kInsetBg));
    p.setPen(QColor(Style::kInsetBorder));
    p.drawRect(r);

    // Vertical scale: -100 % (bottom) .. +160 % (top).
    constexpr double kMin = -100.0, kMax = 160.0;
    auto yFor = [&](double pct) {
        const double t = (std::clamp(pct, kMin, kMax) - kMin) / (kMax - kMin);
        return r.bottom() - t * r.height();
    };

    // Grid: 0 (carrier), +100, -100 (solid dim), flashers (dashed red).
    QPen grid(QColor(Style::kBorderSubtle), 1.0);
    p.setPen(grid);
    p.drawLine(QPointF(r.left(), yFor(0.0)),    QPointF(r.right(), yFor(0.0)));
    p.drawLine(QPointF(r.left(), yFor(100.0)),  QPointF(r.right(), yFor(100.0)));
    p.drawLine(QPointF(r.left(), yFor(-100.0)), QPointF(r.right(), yFor(-100.0)));
    QPen flash(QColor(Style::kRedBorder), 1.0, Qt::DashLine);
    p.setPen(flash);
    p.drawLine(QPointF(r.left(), yFor(m_posFlash)),  QPointF(r.right(), yFor(m_posFlash)));
    p.drawLine(QPointF(r.left(), yFor(-m_negFlash)), QPointF(r.right(), yFor(-m_negFlash)));

    QFont f = font();
    f.setPointSizeF(std::max(6.0, f.pointSizeF() - 2.0));
    f = WorkspacePreview::readableFont(f);
    p.setFont(f);
    p.setPen(QColor(Style::kTextTertiary));
    p.drawText(QPointF(r.left() + 3, yFor(100.0) - 2),  QStringLiteral("+100"));
    p.drawText(QPointF(r.left() + 3, yFor(0.0) - 2),    QStringLiteral("0"));
    p.drawText(QPointF(r.left() + 3, yFor(-100.0) - 2), QStringLiteral("-100"));

    if (m_trace.size() < 2) {
        paintMessage(p);
        return;
    }
    // Trace.  Map the whole buffer across the width; positive excursions
    // in green, negative in amber, like a two-colour envelope display.
    const double zero = yFor(0.0);
    const TraceShape shape = shapeTrace(m_trace, r, p.deviceTransform().m11(), 1.2, zero, yFor);
    // Fill between trace and carrier line for readability.
    QPainterPath fill;
    fill.addPolygon(shape.inner);
    fill.lineTo(r.right(), zero);
    fill.lineTo(r.left(),  zero);
    fill.closeSubpath();
    QColor fillCol(Style::kGreenText);
    fillCol.setAlpha(40);
    p.fillPath(fill, fillCol);
    m_piecesDrawn = static_cast<int>(shape.inner.size())
        + strokeTrace(p, shape, QPen(QColor(Style::kGreenText), 1.2));
}

// ---------------------------------------------------------------------------
// ModMonitorApplet
// ---------------------------------------------------------------------------
ModMonitorApplet::ModMonitorApplet(RadioModel* model, QWidget* parent)
    : AppletWidget(model, parent)
{
    buildUI();
    loadSettings();
    m_timer.setInterval(kRefreshMs);
    connect(&m_timer, &QTimer::timeout, this, &ModMonitorApplet::tick);
    // R-IOS-13 / R-R3-49: a remote window shows the Core's readings, and
    // follows whether its Core sends them.
    if (isRemoteWindow()) {
        connect(m_model, &RadioModel::stationLinkStateChanged,
                this, &ModMonitorApplet::updateRemoteAvailability);
        updateRemoteAvailability();
    }
}

bool ModMonitorApplet::isRemoteWindow() const
{
    return m_model && m_model->role() == RadioModel::Role::Remote;
}

QString ModMonitorApplet::notConnectedReason()
{
    return QStringLiteral("Connect to the Core to see the modulation monitor.");
}

QString ModMonitorApplet::otherModeReason()
{
    return QStringLiteral("The Core sends these readings only in AM, SAM and DSB.");
}

QString ModMonitorApplet::scopeMessageForTest() const
{
    return m_scope ? m_scope->message() : QString();
}

QString ModMonitorApplet::unavailableReasonForTest() const
{
    return m_unavailableLabel && !m_available ? m_unavailableLabel->text() : QString();
}

void ModMonitorApplet::updateRemoteAvailability()
{
    if (!isRemoteWindow()) {
        return;
    }
    const IStationLink* link = m_model->stationLink();
    const bool ready = link != nullptr && link->stationLinkReady();
    const bool available = ready && link->txModMonitorAvailable();
    const QString reason = !ready ? notConnectedReason()
                                  : IStationLink::modMonitorUnavailableReason();
    const bool changed = available != m_available;
    m_available = available;
    m_body->setEnabled(available);
    m_body->setToolTip(available ? QString() : reason);
    m_unavailableLabel->setText(reason);
    m_unavailableLabel->setVisible(!available);
    if (!available) {
        m_scope->setMessage(QString());
        // No readings to show: blank, never "NO CARRIER".
        applySnapshot(AmModulationAnalyzer::Snapshot{});
        setLamp(m_carrierLamp, QStringLiteral("--"), Style::kInsetBg, Style::kTextInactive,
                Style::kInsetBorder);
    } else if (changed) {
        // The feedback receiver is the Core's (ModMon/FbStream): show its.
        const QSignalBlocker block(m_fbStreamSpin);
        m_fbStreamSpin->setValue(AppSettings::instance()
                                     .value(QString::fromLatin1(kKeyFbStream), QStringLiteral("1"))
                                     .toInt());
    }
    if (isVisible()) {
        watchOnCore(static_cast<int>(m_source));
    }
}

void ModMonitorApplet::watchOnCore(int source)
{
    if (!isRemoteWindow()) {
        return;
    }
    if (IStationLink* link = m_model->stationLink()) {
        link->setModMonitorSource(source);
    }
}

void ModMonitorApplet::buildUI()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    // Title bar is added by AppletPanelWidget::wrapWithTitleBar.

    // R-IOS-13 / R-R3-49: in a remote window whose Core does not send the
    // readings, the reason, above the disabled controls.
    m_unavailableLabel = new QLabel(this);
    m_unavailableLabel->setWordWrap(true);
    m_unavailableLabel->setStyleSheet(QString::fromLatin1(Style::kSecondaryLabelStyle));
    m_unavailableLabel->setContentsMargins(4, 2, 4, 0);
    m_unavailableLabel->setVisible(false);
    root->addWidget(m_unavailableLabel);

    auto* body = new QWidget(this);
    m_body = body;
    auto* vbox = new QVBoxLayout(body);
    vbox->setContentsMargins(4, 2, 4, 4);
    vbox->setSpacing(3);

    // ── Row 1: source + reset ─────────────────────────────────────────────
    auto* srcRow = new QHBoxLayout();
    srcRow->setSpacing(3);
    m_srcTxBtn = blueToggle(QStringLiteral("TX I/Q"), 58);
    m_srcTxBtn->setToolTip(QStringLiteral(
        "Measure the modulation NereusSDR generates (the I/Q sent to the radio)."));
    m_srcFbBtn = blueToggle(QStringLiteral("PA FB"), 52);
    m_srcFbBtn->setToolTip(QStringLiteral(
        "Measure the PA output via the PureSignal feedback receiver.  Needs "
        "PureSignal feedback running on the connected radio."));
    m_fbStreamSpin = new QSpinBox(body);
    m_fbStreamSpin->setRange(0, 4);
    m_fbStreamSpin->setPrefix(QStringLiteral("rx"));
    m_fbStreamSpin->setToolTip(QStringLiteral(
        "Receiver stream carrying the PureSignal feedback.  Hermes Lite 2: rx1."));
    m_fbStreamSpin->setStyleSheet(QString::fromLatin1(Style::kSpinBoxStyle));
    m_fbStreamSpin->setFixedWidth(46);
    m_resetBtn = styledButton(QStringLiteral("RESET"), 52);
    m_resetBtn->setToolTip(QStringLiteral("Clear peak-hold and flashers."));
    m_vuBtn = amberToggle(QStringLiteral("VU"), 34);
    m_vuBtn->setToolTip(QStringLiteral(
        "Vintage illuminated meters instead of bar graphs."));
    srcRow->addWidget(m_srcTxBtn);
    srcRow->addWidget(m_srcFbBtn);
    srcRow->addWidget(m_fbStreamSpin);
    srcRow->addStretch(1);
    srcRow->addWidget(m_vuBtn);
    srcRow->addWidget(m_resetBtn);
    connect(m_vuBtn, &QPushButton::toggled, this, &ModMonitorApplet::setVintageMeters);
    vbox->addLayout(srcRow);

    connect(m_srcTxBtn, &QPushButton::clicked, this, [this]() { setSource(Source::TxIq); });
    connect(m_srcFbBtn, &QPushButton::clicked, this, [this]() { setSource(Source::PaFeedback); });
    connect(m_resetBtn, &QPushButton::clicked, this, &ModMonitorApplet::resetPeaks);
    connect(m_fbStreamSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int v) {
        AppSettings::instance().setValue(QString::fromLatin1(kKeyFbStream), QString::number(v));
        if (m_model) {
            m_model->setAmModFeedbackStream(v);
        }
    });

    // ── Row 2/3: peak meters ───────────────────────────────────────────────
    m_posGauge = new HGauge(body);
    m_posGauge->setRange(0.0, 160.0);
    m_posGauge->setYellowStart(100.0);
    m_posGauge->setRedStart(125.0);
    m_posGauge->setTitle(QStringLiteral("+PK"));
    m_posGauge->setUnit(QStringLiteral("%"));
    m_posGauge->setTickLabels({QStringLiteral("0"), QStringLiteral("50"),
                               QStringLiteral("100"), QStringLiteral("125"),
                               QStringLiteral("160")});
    m_negGauge = new HGauge(body);
    m_negGauge->setRange(0.0, 100.0);
    m_negGauge->setYellowStart(90.0);
    m_negGauge->setRedStart(98.0);
    m_negGauge->setTitle(QStringLiteral("-PK"));
    m_negGauge->setUnit(QStringLiteral("%"));
    m_negGauge->setTickLabels({QStringLiteral("0"), QStringLiteral("25"),
                               QStringLiteral("50"), QStringLiteral("75"),
                               QStringLiteral("100")});
    // Page 0: bar graphs.  Page 1: vintage meter pair with asymmetry bar.
    m_meterStack = new QStackedWidget(body);
    auto* barsPage = new QWidget(m_meterStack);
    auto* barsLay = new QVBoxLayout(barsPage);
    barsLay->setContentsMargins(0, 0, 0, 0);
    barsLay->setSpacing(3);
    barsLay->addWidget(m_posGauge);
    barsLay->addWidget(m_negGauge);
    m_meterStack->addWidget(barsPage);

    auto* vuPage = new QWidget(m_meterStack);
    auto* vuLay = new QHBoxLayout(vuPage);
    vuLay->setContentsMargins(0, 0, 0, 0);
    vuLay->setSpacing(3);
    m_negMeter = new VintageModMeterWidget(vuPage);
    m_negMeter->setCaption(QStringLiteral("NEGATIVE PEAKS"));
    m_posMeter = new VintageModMeterWidget(vuPage);
    m_posMeter->setCaption(QStringLiteral("POSITIVE PEAKS"));
    m_asymBar = new AsymmetryBarWidget(vuPage);
    vuLay->addWidget(m_negMeter, 1);
    vuLay->addWidget(m_asymBar);
    vuLay->addWidget(m_posMeter, 1);
    vuPage->setMinimumHeight(132);
    m_meterStack->addWidget(vuPage);
    vbox->addWidget(m_meterStack);

    // ── Row 4: readouts ───────────────────────────────────────────────────
    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(4);
    grid->setVerticalSpacing(2);
    auto* lblPos  = new QLabel(QStringLiteral("+PK"), body);
    auto* lblNeg  = new QLabel(QStringLiteral("-PK"), body);
    auto* lblAsym = new QLabel(QStringLiteral("ASYM"), body);
    auto* lblCar  = new QLabel(QStringLiteral("CARR"), body);
    for (QLabel* l : {lblPos, lblNeg, lblAsym, lblCar}) {
        l->setStyleSheet(QString::fromLatin1(Style::kSecondaryLabelStyle));
    }
    m_posValue     = insetValue(QStringLiteral("--"), 46);
    m_negValue     = insetValue(QStringLiteral("--"), 46);
    m_asymValue    = insetValue(QStringLiteral("--"), 46);
    m_carrierValue = insetValue(QStringLiteral("--"), 56);
    grid->addWidget(lblPos,         0, 0); grid->addWidget(m_posValue,     0, 1);
    grid->addWidget(lblNeg,         0, 2); grid->addWidget(m_negValue,     0, 3);
    grid->addWidget(lblAsym,        1, 0); grid->addWidget(m_asymValue,    1, 1);
    grid->addWidget(lblCar,         1, 2); grid->addWidget(m_carrierValue, 1, 3);
    vbox->addLayout(grid);

    // ── Row 5: flashers + carrier lamp ────────────────────────────────────
    auto* lampRow = new QHBoxLayout();
    lampRow->setSpacing(3);
    m_posFlasher = new QLabel(QStringLiteral("+PEAK"), body);
    m_negFlasher = new QLabel(QStringLiteral("-PEAK"), body);
    m_carrierLamp = new QLabel(QStringLiteral("NO CARRIER"), body);
    for (QLabel* l : {m_posFlasher, m_negFlasher, m_carrierLamp}) {
        l->setAlignment(Qt::AlignCenter);
        l->setMinimumHeight(18);
    }
    // Room for the longest number, whatever the look's font.
    const auto keepWhole = [](QSpinBox* box) {
        box->setMinimumWidth(54);
        box->setSizePolicy(QSizePolicy::Fixed, box->sizePolicy().verticalPolicy());
    };
    m_posFlashSpin = new QSpinBox(body);
    m_posFlashSpin->setRange(50, 160);
    m_posFlashSpin->setSuffix(QStringLiteral("%"));
    m_posFlashSpin->setToolTip(QStringLiteral("Positive peak flasher threshold."));
    m_posFlashSpin->setStyleSheet(QString::fromLatin1(Style::kSpinBoxStyle));
    keepWhole(m_posFlashSpin);
    m_negFlashSpin = new QSpinBox(body);
    m_negFlashSpin->setRange(50, 100);
    m_negFlashSpin->setSuffix(QStringLiteral("%"));
    m_negFlashSpin->setToolTip(QStringLiteral("Negative peak flasher threshold."));
    m_negFlashSpin->setStyleSheet(QString::fromLatin1(Style::kSpinBoxStyle));
    keepWhole(m_negFlashSpin);
    lampRow->addWidget(m_posFlasher, 1);
    lampRow->addWidget(m_posFlashSpin);
    lampRow->addWidget(m_negFlasher, 1);
    lampRow->addWidget(m_negFlashSpin);
    vbox->addLayout(lampRow);
    vbox->addWidget(m_carrierLamp);

    auto persistFlash = [this]() {
        AppSettings::instance().setValue(QString::fromLatin1(kKeyPosFlash),
                                         QString::number(m_posFlashSpin->value()));
        AppSettings::instance().setValue(QString::fromLatin1(kKeyNegFlash),
                                         QString::number(m_negFlashSpin->value()));
        if (m_scope) {
            m_scope->setFlashThresholds(m_posFlashSpin->value(), m_negFlashSpin->value());
        }
    };
    connect(m_posFlashSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, persistFlash);
    connect(m_negFlashSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, persistFlash);

    // ── Row 6: scope ──────────────────────────────────────────────────────
    m_scope = new ModScopeWidget(body);
    vbox->addWidget(m_scope, 1);

    root->addWidget(body);

    setLamp(m_posFlasher, QStringLiteral("+PEAK"), Style::kInsetBg, Style::kTextInactive, Style::kInsetBorder);
    setLamp(m_negFlasher, QStringLiteral("-PEAK"), Style::kInsetBg, Style::kTextInactive, Style::kInsetBorder);
    setLamp(m_carrierLamp, QStringLiteral("NO CARRIER"), Style::kInsetBg, Style::kTextInactive, Style::kInsetBorder);
}

void ModMonitorApplet::loadSettings()
{
    auto& s = AppSettings::instance();
    const int src = s.value(QString::fromLatin1(kKeySource), QStringLiteral("0")).toInt();
    const int pos = s.value(QString::fromLatin1(kKeyPosFlash), QStringLiteral("125")).toInt();
    const int neg = s.value(QString::fromLatin1(kKeyNegFlash), QStringLiteral("95")).toInt();
    const int fb  = s.value(QString::fromLatin1(kKeyFbStream), QStringLiteral("1")).toInt();
    const bool vu = s.value(QString::fromLatin1(kKeyVintage), QStringLiteral("False")).toString()
                    == QLatin1String("True");
    {
        const QSignalBlocker b1(m_posFlashSpin);
        const QSignalBlocker b2(m_negFlashSpin);
        const QSignalBlocker b3(m_fbStreamSpin);
        m_posFlashSpin->setValue(pos);
        m_negFlashSpin->setValue(neg);
        m_fbStreamSpin->setValue(fb);
    }
    m_scope->setFlashThresholds(pos, neg);
    if (m_model) {
        m_model->setAmModFeedbackStream(fb);
    }
    setSource(src == 1 ? Source::PaFeedback : Source::TxIq);
    {
        const QSignalBlocker b(m_vuBtn);
        m_vuBtn->setChecked(vu);
    }
    setVintageMeters(vu);
}

void ModMonitorApplet::setVintageMeters(bool on)
{
    m_vintage = on;
    if (m_meterStack) {
        m_meterStack->setCurrentIndex(on ? 1 : 0);
    }
    if (m_scope) {
        m_scope->setVintage(on);
    }
    AppSettings::instance().setValue(QString::fromLatin1(kKeyVintage),
                                     on ? QStringLiteral("True") : QStringLiteral("False"));
}

double ModMonitorApplet::posFlashPct() const { return m_posFlashSpin ? m_posFlashSpin->value() : 125.0; }
double ModMonitorApplet::negFlashPct() const { return m_negFlashSpin ? m_negFlashSpin->value() : 95.0; }

void ModMonitorApplet::setSource(Source src)
{
    m_source = src;
    m_srcTxBtn->setChecked(src == Source::TxIq);
    m_srcFbBtn->setChecked(src == Source::PaFeedback);
    AppSettings::instance().setValue(QString::fromLatin1(kKeySource),
                                     QString::number(static_cast<int>(src)));
    if (isRemoteWindow()) {
        // The Core's analyzer for this source; a remote model has none.
        if (isVisible()) {
            watchOnCore(static_cast<int>(src));
        }
    } else if (m_model) {
        m_model->setAmModFeedbackWanted(src == Source::PaFeedback);
    }
    resetPeaks();
}

void ModMonitorApplet::resetPeaks()
{
    if (isRemoteWindow()) {
        // RESET clears the Core's analyzer, as a local window's does its own.
        if (IStationLink* link = m_model->stationLink(); link && link->txModMonitorAvailable()) {
            link->requestModMonitorReset(static_cast<int>(m_source));
        }
    } else if (m_model) {
        if (auto* a = m_model->amModulationAnalyzer(static_cast<int>(m_source))) {
            a->reset();
        }
    }
    m_posGauge->setPeakValue(-999.0);
    m_negGauge->setPeakValue(-999.0);
    if (m_posMeter) { m_posMeter->setPeakValue(-1.0); }
    if (m_negMeter) { m_negMeter->setPeakValue(-1.0); }
    darkenFlashers();
}

void ModMonitorApplet::darkenFlashers()
{
    m_posLit = m_negLit = false;
    setLamp(m_posFlasher, QStringLiteral("+PEAK"), Style::kInsetBg, Style::kTextInactive, Style::kInsetBorder);
    setLamp(m_negFlasher, QStringLiteral("-PEAK"), Style::kInsetBg, Style::kTextInactive, Style::kInsetBorder);
}

void ModMonitorApplet::syncFromModel()
{
    // Nothing model-driven to mirror beyond the live tick.
}

void ModMonitorApplet::showEvent(QShowEvent* e)
{
    AppletWidget::showEvent(e);
    m_timer.start();
    watchOnCore(static_cast<int>(m_source));
}

void ModMonitorApplet::hideEvent(QHideEvent* e)
{
    m_timer.stop();
    watchOnCore(-1);
    AppletWidget::hideEvent(e);
}

void ModMonitorApplet::tick()
{
    if (!m_model) {
        return;
    }
    if (isRemoteWindow() && !m_available) {
        return;
    }
    if (m_model->amModulationEnded()) {
        // Back in receive: as before the first transmission. The peak lamps
        // stay lit to the end of a transmission and no longer.
        darkenFlashers();
        m_scope->setMessage(QString());
        applySnapshot(AmModulationAnalyzer::Snapshot{});
        return;
    }
    if (isRemoteWindow()) {
        // The Core's snapshot through the local display path; none while the
        // Core sends none (nobody keyed in AM, SAM or DSB).
        if (m_available) {
            const auto reading = m_model->stationModMonitorSnapshot(static_cast<int>(m_source));
            // Transmitting in another mode: no reading is not "no carrier".
            const SliceModel* tx = m_model->txBoundSlice();
            const bool otherMode = !reading && m_model->isTransmitting()
                && !(tx != nullptr && ModMonitorPublisher::isAmFamily(tx->dspMode()));
            m_scope->setMessage(otherMode ? otherModeReason() : QString());
            applySnapshot(reading.value_or(AmModulationAnalyzer::Snapshot{}),
                          otherMode ? QStringLiteral("--") : QStringLiteral("NO CARRIER"));
        }
        return;
    }
    auto* a = m_model->amModulationAnalyzer(static_cast<int>(m_source));
    if (!a) {
        return;
    }
    applySnapshot(a->snapshot());
}

void ModMonitorApplet::setLamp(QLabel* lamp, const QString& text,
                               const char* bg, const char* fg, const char* border)
{
    lamp->setText(text);
    const QString style = QStringLiteral(
        "QLabel { background:%1; color:%2; border:1px solid %3; border-radius:2px; "
        "font-weight:bold; font-size:10px; padding:1px 3px; }")
        .arg(QLatin1String(bg), QLatin1String(fg), QLatin1String(border));
    // Setting a style sheet redraws the lamp even when nothing changed.
    if (lamp->styleSheet() != style) {
        lamp->setStyleSheet(style);
    }
}

QString ModMonitorApplet::carrierLampTextForTest() const
{
    return m_carrierLamp ? m_carrierLamp->text() : QString();
}

ModMonitorApplet::DisplayForTest ModMonitorApplet::displayForTest() const
{
    DisplayForTest d;
    d.posBar = m_posGauge->value();
    d.negBar = m_negGauge->value();
    d.posText = m_posValue->text();
    d.negText = m_negValue->text();
    d.asymText = m_asymValue->text();
    d.carrierText = m_carrierValue->text();
    d.lampText = m_carrierLamp->text();
    d.posLit = m_posLit;
    d.negLit = m_negLit;
    return d;
}

void ModMonitorApplet::applySnapshot(const AmModulationAnalyzer::Snapshot& s,
                                    const QString& idleLamp)
{
    const bool live = s.carrierPresent;
    const double pos = live ? s.posPeakPct : 0.0;
    const double neg = live ? s.negPeakPct : 0.0;

    m_posGauge->setValue(pos);
    m_negGauge->setValue(neg);
    m_posGauge->setPeakValue(live && s.posHoldPct > 0.0 ? s.posHoldPct : -999.0);
    m_negGauge->setPeakValue(live && s.negHoldPct > 0.0 ? s.negHoldPct : -999.0);
    if (m_posMeter && m_negMeter && m_asymBar) {
        m_posMeter->setLit(live);
        m_negMeter->setLit(live);
        m_posMeter->setValue(pos);
        m_negMeter->setValue(neg);
        m_posMeter->setPeakValue(live && s.posHoldPct > 0.0 ? s.posHoldPct : -1.0);
        m_negMeter->setPeakValue(live && s.negHoldPct > 0.0 ? s.negHoldPct : -1.0);
        m_asymBar->setValue(live ? (s.posHoldPct - s.negHoldPct) : 0.0);
    }

    if (live) {
        m_posValue->setText(QStringLiteral("%1").arg(s.posHoldPct, 0, 'f', 0));
        m_negValue->setText(QStringLiteral("%1").arg(s.negHoldPct, 0, 'f', 0));
        // Asymmetry: positive-over-negative ratio in dB-free percent
        // points, the way the AMM-SD1 bar graph presents it.
        m_asymValue->setText(QStringLiteral("%1%2")
                                 .arg(s.posHoldPct - s.negHoldPct >= 0 ? QStringLiteral("+") : QString())
                                 .arg(s.posHoldPct - s.negHoldPct, 0, 'f', 0));
        m_carrierValue->setText(QStringLiteral("%1 dB").arg(s.carrierDbfs, 0, 'f', 1));
    } else {
        m_posValue->setText(QStringLiteral("--"));
        m_negValue->setText(QStringLiteral("--"));
        m_asymValue->setText(QStringLiteral("--"));
        m_carrierValue->setText(QStringLiteral("--"));
    }

    // Flashers latch until RESET or the end of the transmission.
    if (live && s.posPeakPct >= posFlashPct() && !m_posLit) {
        m_posLit = true;
        setLamp(m_posFlasher, QStringLiteral("+PEAK"), Style::kRedBg, Style::kRedText, Style::kRedBorder);
    }
    if (live && s.negPeakPct >= negFlashPct() && !m_negLit) {
        m_negLit = true;
        setLamp(m_negFlasher, QStringLiteral("-PEAK"), Style::kRedBg, Style::kRedText, Style::kRedBorder);
    }

    if (!live) {
        setLamp(m_carrierLamp, idleLamp, Style::kInsetBg, Style::kTextInactive, Style::kInsetBorder);
    } else if (s.carrierHigh) {
        setLamp(m_carrierLamp, QStringLiteral("CARRIER HIGH"), Style::kRedBg, Style::kRedText, Style::kRedBorder);
    } else if (s.carrierLow) {
        setLamp(m_carrierLamp, QStringLiteral("CARRIER LOW"), Style::kAmberBg, Style::kAmberText, Style::kAmberBorder);
    } else {
        setLamp(m_carrierLamp, QStringLiteral("CARRIER OK"), Style::kGreenBg, Style::kGreenText, Style::kGreenBorder);
    }

    m_scopePoints = s.scope.size();
    m_scope->setTrace(s.scope);
}

} // namespace NereusSDR
