// src/gui/widgets/BandwidthFilterPane.cpp

// --- From src/gui/widgets/BandwidthFilterPane.h ---
// =================================================================
// src/gui/widgets/BandwidthFilterPane.h  (Longpath)
// =================================================================
//
// Longpath-original, nach der Vorlage des Betreibers („BANDWIDTH
// FILTER" der Vorlage, Bildschirmfoto vom 2026-08-20). Die Regeln
// hinter den Zahlen kommen aus Thetis, siehe SliceModel::widthToEdges
// und ::constrainFilter.
//
// Der Durchlass EINES Empfaengers auf einer echten Frequenzachse.
//
// ── Warum nicht das vorhandene Widget ───────────────────────────────
//
// FilterPassbandWidget (RxApplet) zeichnet ein FESTES Trapez: die Form
// aendert sich nicht mit der Breite, die Kanten sitzen immer an
// derselben Stelle. Das ist ein Schema — es sagt „hier ist ein
// Filter", nicht „hier liegt er".
//
// Die Vorlage macht es anders und das ist der ganze Gewinn: die Skala
// liest 13.137 MHz, nicht „−300 Hz". Die Frage, die man wirklich hat,
// ist „liegt meine Flanke auf 13.139?" — und die beantwortet nur eine
// Achse, auf der die Frequenz steht.
//
// Beide bleiben vorerst nebeneinander stehen. Das vorhandene ist eine
// kleine Anzeige im RxApplet, dies hier eine Arbeitsflaeche. Sobald
// klar ist, dass die neue traegt, gehoert die alte zurueckgebaut —
// zwei Stellen, an denen man dasselbe zieht, sind eine zu viel.
//
// ── Drei Ziehbereiche ───────────────────────────────────────────────
//
//   Kante links / rechts   nur diese Kante, die Breite aendert sich
//   Mitte                  der ganze Durchlass, die Breite BLEIBT
//
// Der mittlere ist der Grund fuer die Flaeche: bei CW schiebt man den
// Durchlass ueber eine Stoerung, ohne die Frequenz zu verlieren.
//
// ── Was hier NICHT passiert ─────────────────────────────────────────
//
// Begrenzt wird nicht hier. Die Flaeche meldet Wunschwerte; die Regeln
// (Seitenband, Deckel, Breite-beim-Verschieben) sitzen in
// SliceModel::constrainFilter, damit sie auch fuer CAT und Tastatur
// gelten. Eine Flaeche, die selbst begrenzt, ist die zweite Rechnung,
// die beim naechsten Umbau auseinanderlaeuft.
//
// =================================================================
// Modification history (Longpath):
//   2026-08-20 — Original fuer NereusSDR von Martin Fischer,
//                 KI-gestuetzt ueber Anthropic Claude (Cowork).
//   2026-09-17 — Neu gezeichnet in der Richtung "Glas & Tiefe"
//                 (Stilblatt 3), Achse auf runden Frequenzen.
// =================================================================

// --- From src/gui/widgets/BandwidthFilterPane.cpp ---
// =================================================================
// src/gui/widgets/BandwidthFilterPane.cpp  (Longpath)
// =================================================================
//
// Longpath-original. Begruendung steht im Header.
//
// =================================================================
// Modification history (Longpath):
//   2026-08-20 — Original fuer NereusSDR von Martin Fischer,
//                 KI-gestuetzt ueber Anthropic Claude (Cowork).
// =================================================================

// =================================================================
// src/gui/widgets/BandwidthFilterPane.cpp  (NereusSDR)
// =================================================================
//
// Ported from Longpath source:
//   src/gui/widgets/BandwidthFilterPane.h
//   src/gui/widgets/BandwidthFilterPane.cpp
//   at revision 551576e30c42731c6d51ce005c5f23ec38be391c,
//   https://github.com/oe5sos/Longpath, primary author Martin Fischer
//   (OE5SOS). The upstream banners are copied above.
//
//   Upstream source has no top-of-file copyright or GPL header; the
//   project-level LICENSE (GPLv3) applies.
//
//   Namespace Longpath becomes NereusSDR.
//   Style:: resolves to the Longpath values in WorkspacePalette and
//   WorkspaceStyle through gui/instruments/InstrumentStyle.h, never to
//   NereusSDR::Style in gui/StyleConstants.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-14 - Resume the settled display on its first new input.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-14 - Optional RX pane input recording for offline replay.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-14 - Retain detail and smooth pan fallback frames in the dock.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-14 - Recover the visible part of a filter when detail stops.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13 - Pace detailed filter display updates independently of delivery.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13 - Follow the detailed TX trace once per spectrum frame.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - Slice trace, optional computed response and precise width.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-07 - Ported in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Native cursors: open hand over the body and closed
//                 hand while dragging it, in place of Longpath's
//                 Qt::SizeAllCursor, which crashes Qt 6.11.0 on macOS.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code.
//   2026-10-11 - Paint cost, nothing visible changed: the pane is marked
//                 opaque, a new trace repaints only the plot band, the
//                 role colors, pens, fonts and working lists are kept
//                 between paints, and the ground under the curve is
//                 stamped from a kept picture where that is exact.
//                 tst_bandwidth_filter_pane_paint holds every frame
//                 against a copy of the drawing as it was. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

// Modification history (NereusSDR):
//   2026-12-26 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 no drawing on a lost graphics device (GraphicsDeviceLoss.h).
//   2026-12-23 - The passband, its handles and its WDSP response are
//                 drawn from the CW receive shift (R-CW-24).
//                 Simo (IU3QEZ), AI-assisted via Anthropic Claude
//                 Code.
//   2026-10-12 - Floor cached painter fonts only in the workspace look.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-11-26 - GPU builds draw the pane on a QRhiWidget surface: the parts under
//                 and over the curve as kept textures, the curve, its fills,
//                 halo and average line as triangles (BandwidthTraceGeometry),
//                 so a new trace is a vertex upload, not a raster repaint of
//                 the window. paintEvent is split into prepareFrame and four
//                 paint parts called in Longpath's order; the raster frames
//                 are unchanged. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-11-26 - Builds without GPU widgets draw the two widest halo passes
//                 without antialiasing, as a polyline; the inner pass and the
//                 line keep it. Widths, alphas and colors unchanged; a test
//                 switch (setCpuGlowForTest) draws it on every build.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-27 - The GPU surface is composited by Qt, not a native window:
//                 the pane's cursors show over it, overlays above it stay
//                 visible, and the reparent workaround is gone. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.

#include "gui/GraphicsDeviceLoss.h"
#include "gui/styles/WorkspacePreview.h"
#include "core/RxChannel.h"
#include "gui/widgets/BandwidthFilterPane.h"
#include "gui/widgets/LongPathTrace.h"

#include "gui/instruments/InstrumentStyle.h"
#include "core/LogCategories.h"

#include <QEvent>
#include <QFile>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QPaintEngine>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#ifdef NEREUS_METER_GPU
#include <QtGui/private/qguiapplication_p.h>
#include <qpa/qplatformintegration.h>
#endif

namespace NereusSDR {

// NereusSDR: the Longpath values, see gui/instruments/InstrumentStyle.h.
namespace Style = ::NereusSDR::InstrumentStyle;

namespace {

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:32 [@551576e3]
// Rand um die Zeichenflaeche. Oben mehr, weil dort die Beschriftungen
// der Kanten und die Breitenpille sitzen; unten fuer die Skala.
constexpr int kPadX      = 6;
constexpr int kPadTop    = 30;
constexpr int kPadBottom = 20;

// NereusSDR: how far under the plot a new trace can change a pixel. The
// curve is held between six rows under the plot's top and two over its
// last row (top and bot in paintEvent), and the widest halo stroke (8.0)
// reaches four rows beyond the curve, so two under the plot's last row.
// Six leaves room to spare. tst_bandwidth_filter_pane_paint measures the
// reach and fails if a trace ever changes a row outside the band.
constexpr int kTraceBandBelow = 6;
constexpr int kSettleMs = 100;

// NereusSDR: the largest whole pixel ratio the kept ground picture is
// made for, and the most device pixels it may hold (6 MB at four bytes
// each; a 620x105 pane on a Retina screen is a sixth of that). Beyond
// either the ground is drawn directly, as it always was.
constexpr int kBaseLayerMaxScale = 4;
constexpr qint64 kBaseLayerMaxPixels = 1500000;

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:462 [@551576e3]
// NereusSDR: the halo passes of paintEvent ("Hof, dann Linie"), widest
// and palest first. At file scope so the pens are made once
// (resolveColors) and not on every paint.
struct GlowPass { double width; int alpha; };
constexpr std::array<GlowPass, 3> kGlow = {{ {8.0, 14}, {4.0, 30}, {2.5, 60} }};

// NereusSDR: how many of the widest halo passes the cheaper halo draws
// without antialiasing (paintTrace): kGlow[0] and kGlow[1].
constexpr size_t kCheapGlowPasses = 2;

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:39 [@551576e3]
// Eine Zahl auf der Achse: Megahertz mit drei Nachkommastellen, wie in
// der Vorlage („13.137"). Kilohertz waeren eine Ziffer mehr und sagen
// dasselbe.
QString axisLabel(double hz)
{
    return QString::number(hz / 1.0e6, 'f', 3);
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:55 [@551576e3]
// Eine Kantenangabe. Unter 1 kHz in Hertz, darueber in Kilohertz mit
// zwei Stellen — so macht es die Vorlage, und so bleibt die Zahl kurz
// genug, um ueber der Kante zu stehen.
//
// Betreiber 2026-09-03, mit Nachdruck: "minus darf nie!!!!!" — LSB legt
// beide Kanten unterhalb des Traegers, technisch also negativ, aber das
// gehoert nicht in die Anzeige. std::abs() schuetzte bisher nur die
// KILOHERTZ-JA-ODER-NEIN-Schwelle oben, nicht die ausgegebene Zahl
// selbst — "%1" mit dem rohen (moeglicherweise negativen) hz ergab
// "-150 Hz". Jetzt wird ueberall dieselbe Betragszahl verwendet wie die
// LOW/WIDTH/HIGH-Felder daneben (BandwidthFilterApplet::refreshNumbers).
QString cutLabel(int hz)
{
    const int mag = std::abs(hz);
    if (mag < 1000) {
        return QStringLiteral("%1 Hz").arg(mag);
    }
    return QStringLiteral("%1 kHz").arg(mag / 1000.0, 0, 'f', 2);
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:64 [@551576e3]
QString widthLabel(int hz)
{
    // Same "minus darf nie" guard as cutLabel() above -- m_high - m_low
    // can go negative if the edges are inverted (a distinct, separately
    // fixed bug), and this label must never expose that as a literal
    // minus sign either.
    const int mag = std::abs(hz);
    if (mag < 1000) { return QStringLiteral("%1 Hz").arg(mag); }
    const int decimals = mag % 100 == 0 ? 1 : mag % 10 == 0 ? 2 : 3;
    return QStringLiteral("%1 kHz").arg(mag / 1000.0, 0, 'f', decimals);
}

} // namespace

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:77 [@551576e3]
BandwidthFilterPane::BandwidthFilterPane(QWidget* parent)
    : QWidget(parent)
    , m_accent(QColor(Style::role("accent", Style::kAccent)))
{
#ifdef NEREUS_METER_GPU
    // NereusSDR: on a platform that renders through QRhi the pane is drawn
    // by a GPU surface over its whole area (GpuSurface below); elsewhere
    // (Qt's offscreen platform) it paints with QPainter as it always did.
    m_gpu = platformRendersRhi();
    if (m_gpu) {
        m_surface = new GpuSurface(this);
        m_surface->setGeometry(rect());
        if (qEnvironmentVariableIntValue("NEREUS_TRACE_MINI") == 1) {
            connect(m_surface, &QRhiWidget::frameSubmitted, this,
                    [this, clock = QElapsedTimer{}, last = qint64{0}, worst = qint64{0}, count = 0]() mutable {
                constexpr int kWindowMs = 5000;
                if (!clock.isValid()) {
                    clock.start();
                    return;
                }
                const qint64 now = clock.elapsed();
                worst = qMax(worst, now - last);
                last = now;
                ++count;
                if (now >= kWindowMs) {
                    qCInfo(lcMeter) << "Filter pane slice" << m_sourceSlice << "submitted" << count
                                    << "in ms" << now << "max gap ms" << worst << "detail" << m_hasMiniTrace
                                    << "points" << m_trace.size();
                    clock.restart();
                    last = 0;
                    worst = 0;
                    count = 0;
                }
            });
        }
    }
#endif
    // Klein genug fuer den Platz im RxApplet (dort rund 92 px), gross
    // genug, dass Beschriftungen und Achse hineinpassen.
    setMinimumHeight(84);
    setMinimumWidth(180);
    setMouseTracking(true);
    constexpr int kPaintIntervalMs = 16;
    m_frameTimer.setTimerType(Qt::PreciseTimer);
    m_frameTimer.setInterval(kPaintIntervalMs);
    connect(&m_frameTimer, &QTimer::timeout, this, &BandwidthFilterPane::advanceDisplay);
    // NereusSDR: paintEvent fills the whole rect with the opaque inset
    // ground before anything else, in every state, so nothing behind the
    // pane needs repainting first. Set where the color is resolved.
    resolveColors();
}

// NereusSDR-original. The role colors, and everything made from them
// alone, looked up once and again when the widget's palette or style
// changes. The values and the arithmetic are those paintEvent used on
// every paint; the cites are on the drawing that uses them.
void BandwidthFilterPane::resolveColors()
{
    Colors& c = m_colors;
    c.insetBg = QColor(Style::role("inset-bg", Style::kInsetBg));
    c.grid = QColor(Style::role("spectrum-grid", Style::kSpectrumGrid));
    c.grid.setAlpha(28);
    c.gridLine = c.grid;
    c.gridLine.setAlpha(44);
    c.accent = QColor(Style::role("accent", Style::kAccent));
    c.passTop = c.accent;
    c.passTop.setAlpha(54);
    c.passBottom = c.accent;
    c.passBottom.setAlpha(24);
    c.border = QColor(Style::role("border", Style::kBorder));
    c.traceLine = QColor(Style::role("measured", Style::kAmberText));
    c.fillTop = c.traceLine;
    c.fillTop.setAlpha(96);
    c.fillBottom = c.traceLine;
    c.fillBottom.setAlpha(0);
    c.innerTop = c.traceLine;
    c.innerTop.setAlpha(150);
    c.innerBottom = c.traceLine;
    c.innerBottom.setAlpha(64);
    for (size_t i = 0; i < kGlow.size(); ++i) {
        QColor glow(c.traceLine);
        glow.setAlpha(kGlow[i].alpha);
        QPen glowPen(glow, kGlow[i].width);
        glowPen.setJoinStyle(Qt::RoundJoin);
        glowPen.setCapStyle(Qt::RoundCap);
        c.glowPens[i] = glowPen;
    }
    c.linePen = QPen(c.traceLine, 0.75);
    c.faint = QColor(Style::role("text-scale", Style::kTextScale));
    QColor avg(c.faint);
    avg.setAlpha(60);
    c.avgPen = QPen(avg, 1.0);
    c.edge = c.accent.lighter(140);
    c.edgePen = QPen(c.edge, 1);
    c.handlePen = QPen(c.edge, 1.0);
    c.handlePenActive = QPen(c.edge, 1.5);
    c.tick = c.edge;
    c.tick.setAlphaF(0.85f);
    c.handleTop = QColor(Style::kGlassBtnTop);
    c.handleBottom = QColor(Style::kGlassBtnBot);
    c.handleTopActive = QColor(Style::kGlassSelTop);
    c.handleBottomActive = QColor(Style::kGlassSelBot);
    c.ink = QColor(Style::role("text", Style::kTextPrimary));
    c.labelText = QColor(Style::role("text-secondary", Style::kTextSecondary));

    // The kept ground picture was drawn with the old colors.
    m_base = QImage();
    // NereusSDR: and the GPU layers too.
    ++m_colorsGeneration;
    // Opaque only while the ground color has no transparency: otherwise
    // what is behind the pane would show and must be painted first.
    setAttribute(Qt::WA_OpaquePaintEvent, c.insetBg.isValid() && c.insetBg.alpha() == 255);
}

// NereusSDR-original. The three fonts and their metrics, made again only
// when the widget's font is another one.
void BandwidthFilterPane::resolveFonts()
{
    if (m_valueMetrics.has_value() && m_fontBase == font()
        && m_readableFonts == WorkspacePreview::enabled()) {
        return;
    }
    m_fontBase = font();
    m_readableFonts = WorkspacePreview::enabled();
    m_valueFont = WorkspacePreview::readableFont(Style::monoFont(m_fontBase, Style::kFontSmall));
    m_smallFont = WorkspacePreview::readableFont(Style::monoFont(m_fontBase, Style::kFontCaption));
    m_capsFont = WorkspacePreview::readableFont(Style::capsFont(m_fontBase, 8));
    m_valueMetrics.emplace(m_valueFont);
    m_capsMetrics.emplace(m_capsFont);
}

// NereusSDR-original.
void BandwidthFilterPane::changeEvent(QEvent* ev)
{
    if (ev->type() == QEvent::PaletteChange || ev->type() == QEvent::StyleChange) {
        resolveColors();
    }
    // A GPU frame is drawn only when asked for; the font and the enabled
    // state are in the overlay's key, so ask.
    if (m_gpu && (ev->type() == QEvent::FontChange || ev->type() == QEvent::EnabledChange)) {
        requestGpuFrame();
    }
    QWidget::changeEvent(ev);
}

// NereusSDR-original. The rows a new trace can change: the plot and a
// few rows under it (kTraceBandBelow). Nothing above the plot's first row
// and nothing lower than that depends on the trace or on the average
// line: the label strip, the chips and the axis numbers are drawn from
// the filter, the label, the VFO and the span alone.
QRect BandwidthFilterPane::traceBand() const
{
    const QRect r = plotRect();
    return QRect(0, r.top(), width(), r.height() + kTraceBandBelow).intersected(rect());
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:88 [@551576e3]
void BandwidthFilterPane::setLabel(const QString& text)
{
    if (m_label == text) { return; }
    m_label = text;
    update();
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:95 [@551576e3]
void BandwidthFilterPane::setAccent(const QColor& c)
{
    if (m_accent == c) { return; }
    m_accent = c;
    update();
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:102 [@551576e3]
void BandwidthFilterPane::setVfoFrequency(double hz)
{
    if (qFuzzyCompare(m_vfoHz, hz)) { return; }
    m_vfoHz = hz;
    if (m_hasMiniTrace) { setMiniTrace({}, 0, 0); }
    update();
}

// NereusSDR-original (R-CW-24).
void BandwidthFilterPane::setPassbandOffset(int hz)
{
    if (m_passbandOffsetHz == hz) { return; }
    m_passbandOffsetHz = hz;
    update();
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:109 [@551576e3]
void BandwidthFilterPane::setTrace(const QVector<float>& dbm, double left, double right)
{
    if (!dbm.isEmpty() && (left != m_traceLeft || right != m_traceRight)) {
        // Equal-length arrays can describe different frequency windows.
        m_traceLeft = left;
        m_traceRight = right;
        m_frameTimer.stop();
        m_displayTrace.clear();
        m_trace.clear();
        m_avgLine.clear();
    }
    // ── Beruhigen, wie es OpenHPSDR zeigt ───────────────────────────
    //
    // Der Betreiber am 2026-08-23: "extrem unruhig, linie zu dick!
    // baue es genau wie bei openhpsdr."
    //
    // Die Rohwerte kommen mit 20 Bildern je Sekunde und sind
    // Spitzenwerte — jede Stuetzstelle springt bei jedem Bild. Bei
    // OpenHPSDR steht dort eine ruhige, duenne Kurve.
    //
    // Zwei Mittel, in dieser Reihenfolge:
    //
    //   1. ZEITLICH: exponentiell gleiten mit alpha = 0,22. Das ist
    //      dieselbe Familie wie die Glaettung im Panadapter
    //      (LogRecursive), nur ohne dessen Parameterwerk — hier geht
    //      es ums Augenmass beim Kantenziehen, nicht um Messtechnik.
    //      Ein Traeger steigt damit in rund einer Zehntelsekunde auf,
    //      das Zappeln verschwindet.
    //
    // ÖRTLICH wird NICHT geglaettet, und das ist eine Korrektur:
    //
    // Die erste Fassung mittelte ueber drei Stuetzstellen, mit dem
    // Kommentar, das verschlucke keinen echten Traeger — "der ist
    // breiter als drei Punkte". GEMESSEN war das falsch: ein Traeger
    // auf EINER Stuetzstelle, -60 dBm im -120er Rauschen, kam nach dem
    // Fenster bei -100 an. VIERZIG Dezibel weg, durch eine Zeile, die
    // ich fuer harmlos erklaert hatte.
    //
    // Zeitliches Gleiten allein genuegt: Rauschen ist von Bild zu Bild
    // zufaellig und mittelt sich damit ohnehin weg, ein Traeger steht
    // still und bleibt stehen.
    // A bound pane uses the same presentation clock for the pan fallback
    // as for analyzer frames. Standalone traces retain direct painting.
    const bool paced = m_sourceSlice >= 0 || m_hasMiniTrace;
    if (dbm.isEmpty() || !paced) {
        m_frameTimer.stop();
        m_displayTrace.clear();
    }
    if (dbm.isEmpty()) {
        if (m_hasMiniTrace || m_miniTransmit) {
            m_hasMiniTrace = false;
            m_miniTransmit = false;
            m_avgLine.clear();
            setResponse({}, 0, 0);
            update();
        }
        if (!m_trace.isEmpty()) {
            m_trace.clear();
            update();
        }
        return;
    }

    const QVector<float>& in = dbm;

    if (m_trace.size() != in.size()) {
        m_trace = in;                      // Groesse gewechselt: neu setzen
    } else {
        // From Longpath src/gui/widgets/BandwidthFilterPane.cpp:165 [@551576e3]
        // ── Schnell hoch, gemaechlich runter ────────────────────────
        //
        // Die erste Fassung glich in BEIDE Richtungen gleich schnell
        // (alpha 0,22). Der Betreiber sah daraufhin: "die form bleibt
        // auch immer leicht zu sehen, zeitversetzt" — ein blasses
        // Nachbild, das der Kurve hinterherlaeuft. Genau das macht
        // eine symmetrische Glaettung: sie verzoegert das Steigen
        // ebenso wie das Fallen.
        //
        // Richtig ist ungleich: STEIGEN sofort (ein Traeger, der
        // aufgeht, soll da sein, wenn er da ist), FALLEN gemaechlich
        // (dann beruhigt sich das Rauschen). Dieselbe Bauart wie ein
        // Spitzenwertzeiger mit Ruecklauf — und das ist auch, was
        // OpenHPSDR und Thetis an dieser Stelle zeigen.
        constexpr float aUp   = 0.75f;   // fast sofort
        constexpr float aDown = 0.16f;   // ruhiger Ruecklauf
        for (int i = 0; i < in.size(); ++i) {
            const float a = (in[i] > m_trace[i]) ? aUp : aDown;
            m_trace[i] = m_trace[i] * (1.0f - a) + in[i] * a;
        }
    }
    if (paced) {
        const bool settled = !m_frameTimer.isActive() && m_stepClock.isValid()
            && m_lastTrace.isValid() && m_lastTrace.elapsed() >= kSettleMs;
        m_lastTrace.start();
        advanceAverage();
        if (m_displayTrace.size() == m_trace.size() && isVisible()) {
            // Never restart a running timer on input. A batch of new frames
            // replaces the target without postponing the next screen update.
            if (!m_frameTimer.isActive()) {
                // A settled trace has already waited for a tick. Take the
                // elapsed step now instead of adding another timer interval
                // to the input gap. Subsequent frames stay on the same clock.
                if (settled && m_stepClock.elapsed() >= m_frameTimer.interval()) {
                    advanceDisplay();
                } else {
                    m_stepClock.start();
                }
                m_frameTimer.start();
            }
            return;
        }
        m_displayTrace = m_trace;
    }
    requestTracePaint();
}

void BandwidthFilterPane::advanceAverage()
{
    // NereusSDR: the average line's step, which Longpath takes where it
    // draws the line (paintTrace); nothing drawn before it reads it.
    if (m_avgLine.size() != m_trace.size()) {
        m_avgLine = m_trace;
    } else {
        // From Longpath src/gui/widgets/BandwidthFilterPane.cpp:488 [@551576e3]
        constexpr float aa = 0.02f;
        for (int i = 0; i < m_trace.size(); ++i) {
            m_avgLine[i] = m_avgLine[i] * (1.0f - aa) + m_trace[i] * aa;
        }
    }
}

void BandwidthFilterPane::advanceDisplay()
{
    // Time-based motion toward the latest real bins, with a hard stop.
    // A paused feed cannot keep animating or replay an old queue.
    constexpr double kResponseMs = 26.0;
    const qint64 elapsed = m_stepClock.restart();
    if (!isVisible() || m_lastTrace.elapsed() >= kSettleMs
        || elapsed >= kSettleMs || m_displayTrace.size() != m_trace.size()) {
        m_frameTimer.stop();
        m_displayTrace = m_trace;
    } else {
        const float fraction = static_cast<float>(-std::expm1(-double(elapsed) / kResponseMs));
        for (qsizetype i = 0; i < m_trace.size(); ++i) {
            m_displayTrace[i] += (m_trace.at(i) - m_displayTrace.at(i)) * fraction;
        }
    }
    if (isVisible()) {
        requestTracePaint();
    }
}

void BandwidthFilterPane::requestTracePaint()
{
    // NereusSDR: only the rows the curve can reach, where Longpath repaints
    // the whole pane (update()).
    // NereusSDR: on the GPU, a frame of the surface alone; nothing of the
    // window is painted with QPainter for a new trace.
    if (m_gpu) {
        requestGpuFrame();
        return;
    }
    update(traceBand());
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:175 [@551576e3]
void BandwidthFilterPane::setSpan(int hz)
{
    // Unter 2 kHz wird die Achse unlesbar, ueber 40 kHz verschwindet
    // der Durchlass zu einem Strich.
    const int clamped = std::clamp(hz, 2000, 40000);
    if (m_spanHz == clamped) { return; }
    m_spanHz = clamped;
    if (m_hasMiniTrace) { setMiniTrace({}, 0, 0); }
    update();
}

bool BandwidthFilterPane::hasFreshMiniTrace() const
{
    // The presentation timer stops once the curve settles. Only an incoming
    // trace can refresh this deadline, even if the first frame was the last.
    // Allow jitter even at the allocator's minimum of one frame per second.
    constexpr int kDetailTimeoutMs = 1250;
    return m_hasMiniTrace && m_lastTrace.isValid() && m_lastTrace.elapsed() < kDetailTimeoutMs;
}

// Keep the slice analyzer's native resolution independent of the main pan's
// zoom. Each input bin covers spanHz / count Hz. Use the bins whose centres
// lie in the pane and let the existing trace renderer join their peaks.
void BandwidthFilterPane::setMiniTrace(const QVector<float>& bins, double centreHz, double spanHz, bool transmit)
{
    const double offset = m_vfoHz - centreHz;
    if (bins.size() < 2 || !std::isfinite(offset) || !std::isfinite(spanHz)
        || spanHz < m_spanHz + 2 * std::abs(offset)) {
        // The Core can repeat suspension notices while the pan keeps
        // updating. Clearing a second time would erase that live fallback.
        if (!m_hasMiniTrace && !m_miniTransmit) { return; }
        setTrace({});
        return;
    }
    const double binsPerHz = bins.size() / spanHz;
    const int count = qRound(m_spanHz * binsPerHz);
    if (count < 2) {
        if (m_hasMiniTrace) { setTrace({}); }
        return;
    }
    const int first = qBound(0, qRound((bins.size() - count) * .5 + offset * binsPerHz),
                             int(bins.size()) - count);
    if (!m_hasMiniTrace || m_miniTransmit != transmit) {
        // Never average the previous receiver into the new transmitter or vice versa.
        m_miniTransmit = transmit;
        m_frameTimer.stop();
        m_displayTrace.clear();
        m_trace.clear();
        m_avgLine.clear();
        if (transmit) { setResponse({}, 0, 0); }
        update();
    }
    m_hasMiniTrace = true;
    const QVector<float> cropped = bins.mid(first, count);
    static LongPathTrace::Recorder capture(qEnvironmentVariable("NEREUS_CAPTURE_LONGPATH"));
    if (capture.active() && !transmit && m_sourceSlice == 0 && isVisible()
        && !capture.append(m_spanHz, m_low, m_high, cropped)) {
        qCWarning(lcMeter) << "Could not save LongPath replay capture";
    }
    setTrace(cropped);
}

QString BandwidthFilterPane::traceLabel() const
{
    if (!m_miniTransmit) { return m_label; }
    const QString letter(QChar(QLatin1Char('A').unicode() + m_sourceSlice));
    return QStringLiteral("TX ") + (m_label == QStringLiteral("RX ") + letter ? letter : m_label);
}

void BandwidthFilterPane::setSourceSlice(int id)
{
    if (m_sourceSlice == id) { return; }
    m_sourceSlice = id;
    setTrace({});
    emit sourceSliceChanged();
}

void BandwidthFilterPane::setResponse(const QVector<double>& db, double startHz, double stepHz)
{
    if (m_responseStep == stepHz && m_responseStart == startHz && m_response == db) { return; }
    m_response = db;
    m_responseStart = startHz;
    m_responseStep = stepHz;
#ifdef NEREUS_METER_GPU
    m_overlayLayerKey.reset();
#endif
    update();
}

void BandwidthFilterPane::mouseDoubleClickEvent(QMouseEvent* ev)
{
    if (ev->button() == Qt::LeftButton && m_hasFrequency) {
        m_drag = Zone::None;
        emit editRequested();
        ev->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(ev);
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:185 [@551576e3]
void BandwidthFilterPane::setFilter(int low, int high)
{
    if (m_low == low && m_high == high) { return; }
    setResponse({}, 0, 0);
    m_low  = low;
    m_high = high;
    update();
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:193 [@551576e3]
void BandwidthFilterPane::setHasFrequency(bool on)
{
    if (m_hasFrequency == on) { return; }
    m_hasFrequency = on;
    update();
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:200 [@551576e3]
QSize BandwidthFilterPane::sizeHint() const
{
    return QSize(360, 140);
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:205 [@551576e3]
QRect BandwidthFilterPane::plotRect() const
{
    return QRect(kPadX, kPadTop,
                 std::max(1, width() - 2 * kPadX),
                 std::max(1, height() - kPadTop - kPadBottom));
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:212 [@551576e3]
int BandwidthFilterPane::hzToX(int hz) const
{
    const QRect r = plotRect();
    const double frac = (static_cast<double>(hz) + m_spanHz / 2.0) / m_spanHz;
    return r.left() + static_cast<int>(std::lround(frac * r.width()));
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:219 [@551576e3]
int BandwidthFilterPane::xToHz(int x) const
{
    const QRect r = plotRect();
    const double frac = static_cast<double>(x - r.left())
                      / std::max(1, r.width());
    return static_cast<int>(std::lround(frac * m_spanHz - m_spanHz / 2.0));
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:227 [@551576e3]
BandwidthFilterPane::Zone BandwidthFilterPane::zoneAt(int x) const
{
    const int xl = passbandToX(m_low);
    const int xh = passbandToX(m_high);

    // Bei beiden in Reichweite gewinnt die naehere — sonst laesst sich
    // ein sehr schmaler Durchlass nur an einer Seite anfassen.
    const bool nearLow  = std::abs(x - xl) <= kGrabPx;
    const bool nearHigh = std::abs(x - xh) <= kGrabPx;
    if (nearLow && nearHigh) {
        return (std::abs(x - xl) <= std::abs(x - xh)) ? Zone::LowEdge
                                                      : Zone::HighEdge;
    }
    if (nearLow)  { return Zone::LowEdge; }
    if (nearHigh) { return Zone::HighEdge; }
    if (x > xl && x < xh) { return Zone::Body; }
    return Zone::None;
}

// NereusSDR-original: native cursor shapes only. Open hand over the body,
// horizontal resize at the edges, arrow elsewhere. Qt::SizeAllCursor is
// image-drawn on macOS and crashes Qt 6.11.0 (comment at the title bar
// cursor in gui/containers/ContainerWidget.cpp; guarded by
// scripts/verify-no-image-cursors.py and tst_native_cursors).
Qt::CursorShape BandwidthFilterPane::hoverCursor(Zone z)
{
    if (z == Zone::LowEdge || z == Zone::HighEdge) { return Qt::SizeHorCursor; }
    if (z == Zone::Body) { return Qt::OpenHandCursor; }
    return Qt::ArrowCursor;
}

// ── Zeichnen ─────────────────────────────────────────────────────────
//
// Richtung „Glas & Tiefe", vom Betreiber am 2026-09-17 aus vier
// Stilblaettern gewaehlt (docs/design/2026-09-17-design-durchsicht.md).
// Die Flaeche ist VERSENKT — Schwarz, Innenschatten oben, Lichtkante —
// wie ein Instrument hinter Glas. Die Kurve traegt einen Hof, der
// Durchlass ist ein Glasstreifen, die Zahlen sitzen in Chips.
//
// Was aus den Tagen davor bleibt, weil es nichts mit dem Look zu tun
// hat, sondern mit dem Lesen:
//   * fester Pegelbereich, 40 dB ueber dem 10. Perzentil (2026-08-23,
//     "wo kein signal ist, ist die linie am boden");
//   * gerade Striche, keine Rundung (2026-08-23, die Vorlage hat
//     scharfe Ecken);
//   * schnell hoch, gemaechlich runter (setTrace);
//   * Kantenwerte ohne Vorzeichen (2026-09-03, "minus darf nie");
//   * Wortmarken tauschen bei LSB die Seite (2026-09-17);
//   * die Kurve bekommt das ganze Feld (2026-09-17, "schaut eher flach").
//
// Was weg ist: die Anteilszellen und die Feinskala im Durchlass. Das
// gewaehlte Blatt hatte beides nicht; die Zellen lagen als Kaesten
// ueber der gefuellten Flaeche, die Feinskala war ein zweiter Rahmen.

namespace {

// Die Mal-Helfer (paintInsetTop, paintGlassChip) liegen seit dem
// 2026-09-18 in StyleConstants.h — der Panadapter-Chrom braucht sie
// auch.
using Style::paintInsetTop;
using Style::paintGlassChip;

} // namespace

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:286 [@551576e3]
// NereusSDR: the first part of Longpath's paintEvent, everything under
// the curve: ground, grid, passband strip and VFO line. Its own function
// so that it can be drawn either straight onto the pane or once into the
// kept picture (stampBase). The drawing is Longpath's, line for line.
// [original inline comments from BandwidthFilterPane.cpp:286, :320-323
// and :340]
void BandwidthFilterPane::paintBase(QPainter& p, const QRect& r,
                                    const QVector<int>& marks, int xl, int xh) const
{
    const Colors& c = m_colors;

    // ── Grund: versenkt ─────────────────────────────────────────────
    p.fillRect(rect(), c.insetBg);
    paintInsetTop(p, rect());
    p.setPen(QColor(255, 255, 255, 6));
    p.drawLine(0, height() - 1, width() - 1, height() - 1);

    p.setPen(c.grid);
    for (int hz : marks) {
        const int x = hzToX(hz);
        p.drawLine(x, r.top() - 6, x, r.bottom());
    }

    // ── Der Durchlass als Glasstreifen ──────────────────────────────
    //
    // Von oben bis unten (Betreiber 2026-09-17), als Verlauf: oben
    // etwas dichter, unten leiser, mit einer Lichtkante am oberen
    // Rand. Er liegt UNTER der Kurve — die Kurve ist die Messung, der
    // Streifen nur das Fenster, durch das man sie hoert.
    {
        QLinearGradient pass(0, 0, 0, height());
        pass.setColorAt(0.0, c.passTop);
        pass.setColorAt(1.0, c.passBottom);
        p.fillRect(QRect(xl, 0, std::max(1, xh - xl), height()), pass);
        p.setPen(QColor(255, 255, 255, 26));
        p.drawLine(xl + 1, 0, xh - 1, 0);
    }

    // Die Nulllinie ist die VFO-Frequenz.
    {
        const int x0 = hzToX(0);
        p.setPen(c.border);
        p.drawLine(x0, r.top() - 6, x0, r.bottom());
    }
}

// NereusSDR-original. Whether the ground may be stamped from a kept
// picture on this painter, and at how many device pixels per Qt pixel;
// 0 means draw it directly.
//
// The stamp is used only where it is exact, not merely close: the painter
// maps Qt pixels to device pixels by a whole factor and a whole-pixel
// shift, nothing else (no fractional pixel ratio, no scaled or rotated
// preview), and it draws into an 8-bit image of the two formats Qt's
// window pictures use. The kept picture then has the same format and the
// same factor, so every pixel in it is computed exactly as it would be on
// the pane, and it is copied, not blended.
int BandwidthFilterPane::baseLayerScale(const QPainter& p, QImage::Format* format) const
{
    const QTransform t = p.deviceTransform();
    if (t.type() > QTransform::TxScale) {
        return 0;
    }
    const qreal s = t.m11();
    const int k = static_cast<int>(s);
    if (k < 1 || k > kBaseLayerMaxScale || static_cast<qreal>(k) != s || t.m22() != s) {
        return 0;
    }
    if (static_cast<qint64>(width()) * height() * k * k > kBaseLayerMaxPixels) {
        return 0;
    }
    if (t.dx() != std::floor(t.dx()) || t.dy() != std::floor(t.dy())) {
        return 0;
    }
    const QPaintEngine* engine = p.paintEngine();
    const QPaintDevice* device = (engine != nullptr) ? engine->paintDevice() : nullptr;
    if (device == nullptr || device->devType() != QInternal::Image) {
        return 0;
    }
    const QImage::Format f = static_cast<const QImage*>(device)->format();
    if (f != QImage::Format_RGB32 && f != QImage::Format_ARGB32_Premultiplied) {
        return 0;
    }
    *format = f;
    return k;
}

// NereusSDR-original. The ground from the kept picture, which is drawn
// again (by paintBase, the same code that draws it directly) whenever the
// size, the pixel factor, the format, the VFO, the span or a filter edge
// is another one; resolveColors drops it when the colors change.
void BandwidthFilterPane::stampBase(QPainter& p, int scale, QImage::Format format,
                                    const QRect& r, const QVector<int>& marks, int xl, int xh)
{
    const BaseKey key{size(), scale, format, m_vfoHz, m_passbandOffsetHz, m_spanHz, m_low, m_high};
    if (m_base.isNull() || !(key == m_baseKey)) {
        m_base = QImage(size() * scale, format);
        m_base.setDevicePixelRatio(scale);
        QPainter layer(&m_base);
        layer.setRenderHint(QPainter::Antialiasing, false);
        paintBase(layer, r, marks, xl, xh);
        layer.end();
        // Stamped one device pixel for one image pixel, below.
        m_base.setDevicePixelRatio(1.0);
        m_baseKey = key;
    }
    p.save();
    p.scale(1.0 / scale, 1.0 / scale);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.drawImage(QPoint(0, 0), m_base);
    p.restore();
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:279 [@551576e3]
// NereusSDR: Longpath's paintEvent in parts, so that a GPU build can draw
// the parts under the curve and over it into kept pictures and the curve
// itself as triangles (see the header). The raster paint calls the parts
// in Longpath's order; the drawing is Longpath's, line for line.
void BandwidthFilterPane::paintEvent(QPaintEvent* ev)
{
    Q_UNUSED(ev);
    if (m_gpu) {
        // NereusSDR: the GPU surface covers the pane and draws it; this
        // paint comes from a change other than a new trace (a setter's
        // update()), so the surface draws a frame for it.
        requestGpuFrame();
        return;
    }
    QPainter p(this);
    prepareFrame();
    paintFrame(p);
}

// NereusSDR: one frame on a painter, from what prepareFrame worked out.
void BandwidthFilterPane::paintFrame(QPainter& p)
{
    p.setRenderHint(QPainter::Antialiasing, false);
    paintUnder(p);
    paintDbLabels(p);
    paintTrace(p);
    paintOver(p);
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:279 [@551576e3]
// NereusSDR: the arithmetic of Longpath's paintEvent, once per frame: the
// axis marks, the level range of the trace, the curve and the average
// line, which moves a step on every frame. [original inline comments from
// BandwidthFilterPane.cpp:286-368]
void BandwidthFilterPane::prepareFrame()
{
    const QRect r = plotRect();
    resolveFonts();
    Frame& frame = m_frame;
    frame.prepared = true;

    // ── Die Marken der Achse: auf RUNDEN Frequenzen ─────────────────
    //
    // Bisher standen sie bei VFO ± k·Schritt. Steht der VFO auf
    // 7.192.500, liegen sie alle auf halben Kilohertz, und die
    // dreistellige Anzeige rundet mal auf, mal ab: 7.189 · 7.191 ·
    // 7.192 · 7.194 · 7.197 — gleiche Abstaende, ungleiche Zahlen, so
    // auf dem Foto vom 2026-09-17. Die Achse gehoert dem Band, nicht
    // dem VFO: Marken auf 7.188 · 7.190 · 7.192 …, die VFO-Linie steht
    // dazwischen, wo sie hingehoert. Gitter und Beschriftung nehmen
    // dieselbe Liste, damit die Zahlen etwas zum Festhalten haben.
    const int stepHz = (m_spanHz <= 6000) ? 1000
                     : (m_spanHz <= 24000) ? 2000 : 5000;
    // NereusSDR: the list is a member, emptied and filled again, so no
    // paint allocates one.
    QVector<int>& marks = m_marks;
    marks.resize(0);
    {
        const double first = std::ceil((m_vfoHz - m_spanHz / 2.0) / stepHz) * stepHz;
        for (double f = first; f <= m_vfoHz + m_spanHz / 2.0; f += stepHz) {
            marks << static_cast<int>(std::lround(f - m_vfoHz));
        }
    }

    frame.xl = passbandToX(m_low);
    frame.xh = passbandToX(m_high);

    // ── Das Signal ──────────────────────────────────────────────────
    //
    // Der Ausschnitt kommt vom Panadapter (SpectrumWidget::dbmOverRange)
    // — dieselbe Abbildung, dieselbe Kalibrierung. Boden ist das 10.
    // Perzentil (ein Ausreisser verschiebt sonst die Skala).
    //
    // Die Decke lag bis 2026-09-30 fest 40 dB darueber, und ein starkes
    // Signal stiess oben an — der Gipfel lief flach am Rand entlang, was
    // aussieht, als schluge die Kurve aus dem Rahmen. Betreiber am
    // 2026-09-30 an einem S9+12-Signal auf 40 m: "bandwith schlaegt ueber
    // den rahmen".
    //
    // Jetzt geht die Decke mit, sobald die Spitze sie erreicht: 40 dB
    // bleiben das MINDESTmass, damit ein ruhiges Band nicht zur flachen
    // Linie zusammenfaellt und die Skala zwischen zwei Baendern
    // vergleichbar bleibt — aber ein lautes Signal bekommt den Platz, den
    // es braucht, plus 3 dB Luft, damit der Gipfel nicht am Rahmen klebt.
    const int top = r.top() + 6;
    const int bot = r.bottom() - 2;
    frame.top = top;
    frame.bot = bot;
    frame.valid = m_trace.size() >= 2 && bot > top;
    if (!frame.valid) {
        return;
    }
    // From Longpath src/gui/widgets/BandwidthFilterPane.cpp:368 [@551576e3]
    // NereusSDR: Longpath sorts a copy of the whole trace to read two
    // values from it, the one a tenth of the way up and the largest.
    // Those two are found here without ordering the rest, in a list
    // kept between paints; they are the same two values.
    QVector<float>& sorted = m_sortScratch;
    const QVector<float>& shown = m_displayTrace.isEmpty() ? m_trace : m_displayTrace;
    sorted = shown;
    const auto tenth = sorted.begin() + sorted.size() / 10;
    std::nth_element(sorted.begin(), tenth, sorted.end());
    const float lo = *tenth;
    const float spitze = *std::max_element(tenth, sorted.end());
    const float hi = std::max(lo + 40.0f, spitze + 3.0f);
    const double yScale = (bot - top) / static_cast<double>(hi - lo);
    frame.lo = lo;
    frame.hi = hi;

    // NereusSDR: the point list is a member, emptied and filled again.
    QPolygonF& poly = m_poly;
    poly.resize(0);
    poly.reserve(m_trace.size() + 2);
    const double startX = r.left() + (r.width() - 1.0) * m_traceLeft;
    const double endX = r.left() + (r.width() - 1.0) * m_traceRight;
    poly << QPointF(startX, bot);
    for (int i = 0; i < m_trace.size(); ++i) {
        const double x = startX + (endX - startX) * i / (m_trace.size() - 1.0);
        const double y = bot - (shown.at(i) - lo) * yScale;
        poly << QPointF(x, qBound<double>(top, y, bot));
    }
    poly << QPointF(endX, bot);

    if (m_displayTrace.isEmpty()) {
        advanceAverage();
    }
    // NereusSDR: the point list is a member, emptied and filled again.
    QPolygonF& ap = m_avgPoly;
    ap.resize(0);
    ap.reserve(m_avgLine.size());
    for (int i = 0; i < m_avgLine.size(); ++i) {
        const double x = startX + (endX - startX) * i / (m_avgLine.size() - 1.0);
        const double y = bot - (m_avgLine[i] - lo) * yScale;
        ap << QPointF(x, qBound<double>(top, y, bot));
    }
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:286 [@551576e3]
// NereusSDR: everything under the curve: the ground (paintBase, stamped
// where that is exact) and the lines of the level grid.
void BandwidthFilterPane::paintUnder(QPainter& p)
{
    const QRect r = plotRect();
    const Frame& f = m_frame;

    // NereusSDR: ground, grid, strip and VFO line (paintBase). They change
    // only with the size, the VFO, the span and the filter, so where a
    // stamp is exact they come from a kept picture.
    QImage::Format baseFormat = QImage::Format_Invalid;
    const int baseScale = baseLayerScale(p, &baseFormat);
    if (baseScale > 0) {
        stampBase(p, baseScale, baseFormat, r, m_marks, f.xl, f.xh);
    } else {
        paintBase(p, r, m_marks, f.xl, f.xh);
    }
    if (!f.valid) {
        return;
    }

    // ── Pegelraster mit dBm-Marke ───────────────────────────────
    //
    // Drei waagrechte Linien. Die Zahlen nur, wenn sie Platz
    // haben (2026-09-17: bei elf Punkten Abstand beruehrten sich
    // alle drei) — eine Linie ohne Zahl ist immer noch ein Raster.
    // NereusSDR: the lines here, under the curve; their numbers in
    // paintDbLabels. No number touches another line (see there).
    const int top = f.top;
    const int bot = f.bot;
    const QColor& gridLine = m_colors.gridLine;
    for (int k = 1; k <= 3; ++k) {
        const double frac = k / 4.0;
        const int y = static_cast<int>(bot - (bot - top) * frac);
        p.setPen(gridLine);
        p.drawLine(r.left() + 1, y, r.right() - 1, y);
    }
}

// NereusSDR: whether the level grid's number k (1 to 3) is drawn, and the
// number. Longpath's conditions and arithmetic, from paintDbLabels.
bool BandwidthFilterPane::dbLabelShown(int k, int textHeight) const
{
    const int spacing = (m_frame.bot - m_frame.top) / 4;
    const bool roomForAll = spacing >= qMax(14, textHeight);
    const bool roomForOne = spacing >= (WorkspacePreview::enabled() ? textHeight : 10);
    return roomForAll || (roomForOne && k == 2);
}

int BandwidthFilterPane::dbLabelValue(int k) const
{
    const double frac = k / 4.0;
    return static_cast<int>(std::lround(m_frame.lo + (m_frame.hi - m_frame.lo) * frac));
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:368 [@551576e3]
// NereusSDR: the numbers of the level grid. Longpath draws each right
// after its line; drawn after all three lines they give the same pixels,
// since a number's box is never taller than the room to the next line
// (roomForAll needs that room, roomForOne draws only the middle number).
void BandwidthFilterPane::paintDbLabels(QPainter& p)
{
    const Frame& f = m_frame;
    if (!f.valid) {
        return;
    }
    const QRect r = plotRect();
    const int top = f.top;
    const int bot = f.bot;
    {
        p.setFont(m_smallFont);
        const QColor& gridText = m_colors.faint;
        const int textHeight = WorkspacePreview::enabled() ? qMax(12, p.fontMetrics().height()) : 12;
        for (int k = 1; k <= 3; ++k) {
            const double frac = k / 4.0;
            const int y = static_cast<int>(bot - (bot - top) * frac);
            if (!dbLabelShown(k, textHeight)) { continue; }
            const int dbm = dbLabelValue(k);
            p.setPen(gridText);
            p.drawText(QRect(r.right() - 46, y - (WorkspacePreview::enabled() ? textHeight / 2 : 7), 42, textHeight),
                       Qt::AlignRight | Qt::AlignVCenter,
                       QStringLiteral("%1").arg(dbm));
        }
    }
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:368 [@551576e3]
// NereusSDR: the curve, its fills and halo and the average line. On a GPU
// build these are BandwidthTraceGeometry's triangles instead.
void BandwidthFilterPane::paintTrace(QPainter& p)
{
    const Frame& f = m_frame;
    if (!f.valid) {
        return;
    }
    const QRect r = plotRect();
    const Colors& c = m_colors;
    const int top = f.top;
    const int bot = f.bot;
    QPainterPath tracePath;
    tracePath.addPolygon(m_poly);

    const int xlF = qBound(r.left(), f.xl, r.right());
    const int xhF = qBound(r.left(), f.xh, r.right());

    // Kantenglaettung NUR fuer den Kurvenzug: Raster, Streifen und
    // Griffe sind waagrecht und senkrecht, Glaettung machte sie
    // nur unscharf.
    p.setRenderHint(QPainter::Antialiasing, true);

    // ── Verlauf unter der ganzen Kurve ──────────────────────────
    {
        QLinearGradient grad(0, top, 0, bot);
        grad.setColorAt(0.0, c.fillTop);
        grad.setColorAt(1.0, c.fillBottom);
        p.setPen(Qt::NoPen);
        p.setBrush(grad);
        p.drawPath(tracePath);
    }

    // ── Im Durchlass gefuellt ───────────────────────────────────
    //
    // Was HOERBAR ist, steht als Flaeche da (2026-09-17: "leider
    // ist da nur ein kleiner strich"); ausserhalb bleibt der zarte
    // Verlauf — man sieht auf einen Blick, was die Kante
    // abschneidet.
    {
        p.save();
        p.setClipRect(QRect(xlF, top, std::max(1, xhF - xlF), bot - top + 1));
        QLinearGradient inner(0, top, 0, bot);
        inner.setColorAt(0.0, c.innerTop);
        inner.setColorAt(1.0, c.innerBottom);
        p.setPen(Qt::NoPen);
        p.setBrush(inner);
        p.drawPath(tracePath);
        p.restore();
    }

    // ── Hof, dann Linie ─────────────────────────────────────────
    //
    // Der Hof ist es, was der Betreiber am OpenHPSDR-Bild als
    // "wirkt eher 3D" beschrieben hat (2026-08-23): kein breiter
    // Strich, sondern Durchgaenge von breit und blass nach schmal
    // und kraeftig. Drei, seit die Stuetzstellen dicht genug
    // liegen, dass keine Zacke zum Klumpen wird.
    {
        // NereusSDR: the widths and alphas are kGlow at the top of the
        // file; the three pens are made from them in resolveColors.
        p.setBrush(Qt::NoBrush);
        for (size_t i = 0; i < c.glowPens.size(); ++i) {
            p.setPen(c.glowPens[i]);
            // NereusSDR: the cheaper halo (m_cheapGlow, builds without GPU
            // widgets): the two widest, palest passes (kGlow[0], kGlow[1])
            // without antialiasing and as a polyline of the same points,
            // for the cost of a CPU paint (plan D3; the paint test measures
            // it). kGlow[2] and the line keep antialiasing.
            if (m_cheapGlow && i < kCheapGlowPasses) {
                p.setRenderHint(QPainter::Antialiasing, false);
                p.drawPolyline(m_poly);
                p.setRenderHint(QPainter::Antialiasing, true);
            } else {
                p.drawPath(tracePath);
            }
        }
    }
    p.setPen(c.linePen);
    p.setBrush(Qt::NoBrush);
    p.drawPath(tracePath);

    // ── Die blasse Bezugslinie ──────────────────────────────────
    //
    // Der GEGLAETTETE Mittelwert, traege (alpha 0,02): sagt, wo
    // der Empfaenger im Mittel steht, und macht sichtbar, ob eine
    // Spitze wirklich heraussticht oder nur der Flur atmet.
    // NereusSDR: the step and the points are taken in prepareFrame.
    {
        p.setPen(c.avgPen);
        p.drawPolyline(m_avgPoly);
    }
    p.setRenderHint(QPainter::Antialiasing, false);
}

// The signal trace is in dBm. This curve uses a separate, relative dB
// scale. Keep it on the same frequency coordinates as the drag handles.
void BandwidthFilterPane::paintResponse(QPainter& p, const QRect& r)
{
    if (m_response.size()<2 || m_responseStep<=0 || r.width()<2 || m_frame.bot<=m_frame.top) { return; }
    const QColor mint("#51ffba");
    const QColor shadow(2,16,20,215);
    const auto drawResponse = [&](const QRectF& box, double center, double span) {
        constexpr double kFloorDb = -120.;
        const int steps=qMax(1,qCeil(box.width()*p.device()->devicePixelRatioF()*2));
        QPolygonF curve;
        curve.reserve(steps+1);
        for (int i=0; i<=steps; ++i) {
            const double u=double(i)/steps;
            const double offset=center+(u-.5)*span;
            const double hz=RxChannel::filterResponseOffset(offset,m_low,m_high);
            const double index=(hz-m_responseStart)/m_responseStep;
            if (!(index>=0 && index<=m_response.size()-1)) { continue; }
            const int left=qMin(int(index),int(m_response.size())-2);
            const double db=std::lerp(m_response[left],m_response[left+1],index-left);
            curve.append({box.left()+u*box.width(),box.top()+std::clamp(db/kFloorDb,0.,1.)*box.height()});
        }
        if (curve.size()<2) { return; }
        p.setPen(QPen(shadow,4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawPolyline(curve);
        p.setPen(QPen(mint,2,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawPolyline(curve);
    };
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    // The response is baseband; the pane's middle is the VFO.
    drawResponse(QRectF(r.left(),m_frame.top,r.width(),m_frame.bot-m_frame.top),-m_passbandOffsetHz,m_spanHz);
    const Zone edge=m_drag==Zone::None ? m_hover : m_drag;
    const bool atEdge=edge==Zone::LowEdge || edge==Zone::HighEdge;
    const int roomLeft=m_frame.xl-r.left(), roomRight=r.right()-m_frame.xh;
    const bool right=roomRight>=roomLeft;
    const int room=qMax(roomLeft,roomRight);
    p.setFont(m_valueFont);
    const QFontMetrics fm(m_valueFont);
    const QString legend=QStringLiteral("WDSP");
    const int badge=fm.horizontalAdvance(legend)+38;
    if (room>=badge+6 && (right || room>=badge+80)) {
        const int x=right ? r.right()-badge : r.left()+74;
        p.setPen(QPen(mint,2));
        p.drawLine(x+6,14,x+23,14);
        p.setPen(mint);
        p.drawText(QRect(x+29,2,badge-29,24),Qt::AlignVCenter|Qt::AlignLeft,legend);
    }
    // A steep transition may be only two pixels at the full RF span.
    // On hover, show the same samples at a finer scale clear of the handle.
    if (atEdge && r.width()>=330 && m_frame.bot-m_frame.top>=76) {
        const int cutoff=edge==Zone::LowEdge ? m_low : m_high;
        const bool placeRight=passbandToX(cutoff)<r.center().x();
        const int width=qMin(212,r.width()/2-15);
        const QRectF panel(placeRight ? r.right()-width-3 : r.left()+3,m_frame.top-3,
                           width,m_frame.bot-m_frame.top+2);
        p.setBrush(QColor(7,19,26,246));
        p.setPen(QColor("#39525c"));
        p.drawRoundedRect(panel,6,6);
        const QRectF graph=panel.adjusted(38,24,-11,-20);
        p.setFont(m_smallFont);
        p.setPen(mint);
        p.drawText(panel.adjusted(9,3,-6,0),Qt::AlignTop|Qt::AlignLeft,
                   tr("WDSP   %1 Hz").arg(cutoff));
        for (int i=0; i<=2; ++i) {
            const double y=graph.top()+graph.height()*i/2;
            p.setPen(QColor("#33424a"));
            p.drawLine(QPointF(graph.left(),y),QPointF(graph.right(),y));
            p.setPen(QColor("#c6d7dc"));
            p.drawText(QRectF(panel.left(),y-8,32,16),Qt::AlignRight|Qt::AlignVCenter,
                       i==0 ? QStringLiteral("0 dB") : QString::number(-60*i));
        }
        p.setPen(QPen(QColor("#819fae"),1,Qt::DashLine));
        p.drawLine(QPointF(graph.center().x(),graph.top()),QPointF(graph.center().x(),graph.bottom()));
        constexpr int kHalfSpanHz=100;
        p.setPen(QColor("#c6d7dc"));
        p.drawText(graph.adjusted(0,graph.height()+2,0,17),Qt::AlignLeft|Qt::AlignVCenter,tr("−100 Hz"));
        p.drawText(graph.adjusted(0,graph.height()+2,0,17),Qt::AlignRight|Qt::AlignVCenter,tr("+100 Hz"));
        drawResponse(graph,cutoff,2*kHalfSpanHz);
    }
    p.restore();
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:510 [@551576e3]
// NereusSDR: everything over the curve: edges, handles, the numbers and
// words at the top, the receiver's label and the axis.
void BandwidthFilterPane::paintOver(QPainter& p)
{
    const QRect r = plotRect();
    const Colors& c = m_colors;
    const QVector<int>& marks = m_marks;
    const int xl = m_frame.xl;
    const int xh = m_frame.xh;

    // ── Die Kanten ──────────────────────────────────────────────────
    //
    // Etwas heller als das Auswahlblau, damit sie auf dem Streifen
    // stehen; ueber die ganze Hoehe, weil die Zahlen oben und die
    // Achse unten zu dieser Saeule gehoeren.
    // NereusSDR: the edge color (accent.lighter(140), Longpath :514) and
    // its pens are made in resolveColors.
    p.setPen(c.edgePen);
    p.drawLine(xl, 0, xl, height());
    p.drawLine(xh, 0, xh, height());
    paintResponse(p,r);

    // ── Griffe: erhabene Pillen in halber Hoehe ─────────────────────
    //
    // Die ganze Kante als Griff waere groesser, sagt aber nicht, WO
    // man fassen soll. Erhaben: Verlauf, Lichtkante oben, dunkle
    // Unterkante — das Gegenstueck zur versenkten Flaeche.
    auto drawHandle = [&](int x, bool active) {
        const QRect h(x - 4, r.center().y() - 11, 9, 22);
        QLinearGradient g(0, h.top(), 0, h.bottom());
        g.setColorAt(0.0, active ? c.handleTopActive : c.handleTop);
        g.setColorAt(1.0, active ? c.handleBottomActive : c.handleBottom);
        p.save();
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QColor(0, 0, 0, 140));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(h.translated(0, 1), 4, 4);        // Schatten
        p.setPen(active ? c.handlePenActive : c.handlePen);
        p.setBrush(g);
        p.drawRoundedRect(h, 4, 4);
        p.setPen(QColor(255, 255, 255, Style::kGlassLightAlpha + 8));
        p.drawLine(h.left() + 3, h.top() + 1, h.right() - 3, h.top() + 1);   // Lichtkante
        p.setPen(c.tick);
        p.drawLine(x, h.top() + 6, x, h.bottom() - 6);
        p.restore();
    };
    drawHandle(xl, m_hover == Zone::LowEdge || m_drag == Zone::LowEdge);
    drawHandle(xh, m_hover == Zone::HighEdge || m_drag == Zone::HighEdge);

    // ── Beschriftungen oben ─────────────────────────────────────────
    //
    // Zahlen Monospace (Hausstil Regel 4), auf der Schriftleiter: 11
    // fuer Werte, 9 fuer Achse und Marken. Wortmarken als Versalzeile.
    // NereusSDR: fonts from resolveFonts, colors from resolveColors.
    const QFont& value = m_valueFont;
    const QFont& small = m_smallFont;
    const QColor& faint = c.faint;
    const QColor& ink = c.ink;

    // Eng: zuerst faellt das WORT, dann die Zahl (2026-08-22). Gemessen
    // am Platz zwischen den Griffen, nicht an der Fensterbreite — und
    // fuer die Zahlen am tatsaechlichen Platz NEBEN dem Breitenchip:
    // Monospace ist breiter als die Textschrift von frueher, und auf
    // dem 620×105-Blatt schob sich "3.00 kHz" in den Chip. Wo die Zahl
    // nicht neben den Chip passt, faellt sie; LOW/HIGH stehen ohnehin
    // in der Bedienzeile darunter.
    const int labelRoom = xh - xl;
    const bool wordMarks = labelRoom >= 190;
    const QString widthText = widthLabel(m_high - m_low);
    const QFontMetrics& valueMetrics = *m_valueMetrics;
    const int chipW  = valueMetrics.horizontalAdvance(widthText) + 18;
    const int captionHeight = WorkspacePreview::enabled() ? qMax(10, m_capsMetrics->height()) : 10;
    const int valueHeight = WorkspacePreview::enabled() ? qMax(13, valueMetrics.height()) : 13;
    const int valueW = std::max(valueMetrics.horizontalAdvance(cutLabel(m_low)),
                                valueMetrics.horizontalAdvance(cutLabel(m_high)));
    const bool numbers = labelRoom >= chipW + 2 * (valueW + 14);

    if (wordMarks) {
        // Die Wortmarken folgen dem Seitenband: ohne Vorzeichen muss
        // das Wort sagen, was die Zahl ist. Bei LSB liegt die nahe
        // Kante rechts — links steht also der Audio-HOCHschnitt.
        p.setFont(m_capsFont);
        p.setPen(faint);
        const bool lowerSideband = (m_low < 0 && m_high <= 0);
        p.drawText(QRect(xl + 5, 1, 90, captionHeight),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   lowerSideband ? QStringLiteral("HIGH CUT")
                                 : QStringLiteral("LOW CUT"));
        p.drawText(QRect(xh - 95, 1, 90, captionHeight),
                   Qt::AlignRight | Qt::AlignVCenter,
                   lowerSideband ? QStringLiteral("LOW CUT")
                                 : QStringLiteral("HIGH CUT"));
    }

    if (numbers) {
        p.setFont(value);
        p.setPen(ink);
        const int yVal = wordMarks ? captionHeight + 2 : 4;
        p.drawText(QRect(xl + 5, yVal, 90, valueHeight),
                   Qt::AlignLeft | Qt::AlignVCenter, cutLabel(m_low));
        p.drawText(QRect(xh - 95, yVal, 90, valueHeight),
                   Qt::AlignRight | Qt::AlignVCenter, cutLabel(m_high));
    }

    // Die Breite in der Mitte, in einem Glaschip: sie ist die Zahl,
    // nach der man den Filter benennt.
    {
        const int cx = (xl + xh) / 2;
        const QRect box(cx - chipW / 2, 7, chipW, 19);
        paintGlassChip(p, box, Style::kGlassChipRadius);
        p.setFont(value);
        p.setPen(ink);
        p.drawText(box, Qt::AlignCenter, widthText);
    }

    // ── Die Beschriftung des Empfaengers ────────────────────────────
    //
    // Eine Kapsel, kein Knopf: grau, nicht blau — sie ist keine
    // Bedienung, und "Blau ist anfassbar".
    {
        const QFont& cap = m_capsFont;
        const QFontMetrics& fm = *m_capsMetrics;
        const QString caption = traceLabel();
        const int tw = fm.horizontalAdvance(caption) + 14;
        const int labelHeight = WorkspacePreview::enabled() ? qMax(14, fm.height() + 2) : 14;
        const QRect box(4, 4, tw, labelHeight);
        paintGlassChip(p, box, 7);
        p.setFont(cap);
        p.setPen(c.labelText);
        p.drawText(box, Qt::AlignCenter, caption);
    }

    // ── Die Achse ───────────────────────────────────────────────────
    //
    // Ohne Verbindung steht hier NICHTS. Eine erfundene Frequenz waere
    // eine Behauptung — dieselbe Regel wie beim Panadapter-Kopf.
    p.setFont(small);
    if (!m_hasFrequency) {
        p.setPen(faint);
        p.drawText(QRect(0, height() - kPadBottom, width(), kPadBottom),
                   Qt::AlignCenter, QStringLiteral("no radio"));
        return;
    }

    // Zahlen mittig unter ihrer Marke, am Rand hineingeschoben statt
    // angeschnitten (".111" statt "7.111" ist schlimmer als keine).
    //
    // Eng — die Flaeche im RxApplet ist 180 Punkte breit — stuenden
    // fuenf Zahlen ineinander ("14.22014.222…" auf dem Blatt vom
    // 2026-09-17). Dann bekommt nur jede zweite (dritte, …) Marke eine
    // Zahl; die Gitterlinien bleiben alle. Gemessen an der breitesten
    // Zahl gegen den Markenabstand, nicht geraten.
    int every = 1;
    if (marks.size() >= 2) {
        int widest = 0;
        for (int hz : marks) {
            widest = qMax(widest, p.fontMetrics().horizontalAdvance(axisLabel(m_vfoHz + hz)));
        }
        const int gap = qAbs(hzToX(marks[1]) - hzToX(marks[0]));
        if (gap > 0) {
            while (every * gap < widest + 10) { ++every; }
        }
    }
    // Das Hineinschieben am Rand kann eine Zahl auf ihre Nachbarin
    // schieben (268 px breit: "14.22014.222", Blatt vom 2026-09-18).
    // Darum merkt sich die Schleife den rechten Rand der zuletzt
    // gezeichneten Zahl; was darueber laege, entfaellt — eine Zahl
    // weniger ist besser als zwei ineinander.
    int lastRight = -1000;
    for (int i = 0; i < marks.size(); ++i) {
        if (i % every != 0) { continue; }
        const int hz = marks[i];
        const int x = hzToX(hz);
        const QString t = axisLabel(m_vfoHz + hz);
        const int tw = p.fontMetrics().horizontalAdvance(t) + 8;
        int left = x - tw / 2;
        if (left < 1) { left = 1; }
        if (left + tw > width() - 1) { left = width() - 1 - tw; }
        if (left < lastRight + 4) { continue; }
        lastRight = left + tw;
        p.setPen(faint);
        p.drawText(QRect(left, height() - kPadBottom + 2, tw,
                         WorkspacePreview::enabled() ? qMax(13, p.fontMetrics().height()) : 13),
                   Qt::AlignCenter, t);
    }
}

// NereusSDR-original. Asks the GPU surface for a frame (GPU builds).
void BandwidthFilterPane::requestGpuFrame()
{
#ifdef NEREUS_METER_GPU
    if (m_surface != nullptr) {
        m_surface->update();
    }
#endif
}

// NereusSDR-original. See the header; a new paint picks it up.
void BandwidthFilterPane::setCpuGlowForTest(bool on)
{
    if (m_cheapGlow == on) {
        return;
    }
    m_cheapGlow = on;
    update();
}

// NereusSDR-original. The CPU drawing of the frame last prepared, into a
// picture, for tests that hold the GPU frame against it.
QImage BandwidthFilterPane::cpuFrameForTest(qreal dpr)
{
    if (!m_frame.prepared) {
        prepareFrame();
    }
    QImage img(size() * dpr, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(Qt::transparent);
    QPainter p(&img);
    paintFrame(p);
    return img;
}

#ifdef NEREUS_METER_GPU

// ── GPU frame (NereusSDR-original) ───────────────────────────────────
//
// Three layers, as MeterWidget draws: the ground under the curve as a
// kept texture (paintUnder), the curve as triangles (BandwidthTraceGeometry,
// the meter_geometry pipeline with the meter blend), and everything over
// the curve as a second kept texture (paintDbLabels and paintOver, the
// meter_textured pipeline with the meter overlay blend). A new trace builds
// and uploads the triangles only; a texture is painted and uploaded again
// only when what it shows changes (BaseLayerKey, OverlayLayerKey).

namespace {

// Fullscreen quad: position (x,y) + texcoord (u,v), as MeterWidget's.
// From AetherSDR SpectrumWidget.cpp:1779 / SpectrumWidget.cpp:1266
constexpr float kQuadData[] = {
    -1, -1,  0, 1,   // bottom-left
     1, -1,  1, 1,   // bottom-right
    -1,  1,  0, 0,   // top-left
     1,  1,  1, 0,   // top-right
};

// The trace vertex buffer starts at this many vertices and grows by half
// again whenever a mesh needs more.
constexpr int kInitialMeshVertices = 16384;

QShader loadShader(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        qCWarning(lcMeter) << "BandwidthFilterPane: failed to load shader" << path;
        return {};
    }
    QShader s = QShader::fromSerialized(f.readAll());
    if (!s.isValid()) {
        qCWarning(lcMeter) << "BandwidthFilterPane: invalid shader" << path;
    }
    return s;
}

} // namespace

// True when this platform's widgets render through QRhi: the question
// QRhiWidget's constructor asks (QPlatformIntegration::RhiBasedRendering,
// Qt 6.11). Qt's offscreen platform says no, and the pane then paints
// with QPainter as a plain widget.
bool BandwidthFilterPane::platformRendersRhi()
{
    const QPlatformIntegration* integration = QGuiApplicationPrivate::platformIntegration();
    return integration != nullptr
        && integration->hasCapability(QPlatformIntegration::RhiBasedRendering);
}

std::unique_ptr<QRhiGraphicsPipeline> BandwidthFilterPane::makeTexturedPipeline(
    QRhiShaderResourceBindings* srb, bool blend)
{
    const QShader vs = loadShader(QStringLiteral(":/shaders/resources/shaders/meter_textured.vert.qsb"));
    const QShader fs = loadShader(QStringLiteral(":/shaders/resources/shaders/meter_textured.frag.qsb"));
    if (!vs.isValid() || !fs.isValid()) {
        return {};
    }
    std::unique_ptr<QRhiGraphicsPipeline> pipeline(m_surface->rhiForPane()->newGraphicsPipeline());
    pipeline->setShaderStages({
        {QRhiShaderStage::Vertex, vs},
        {QRhiShaderStage::Fragment, fs},
    });
    QRhiVertexInputLayout layout;
    layout.setBindings({{4 * sizeof(float)}});
    layout.setAttributes({
        {0, 0, QRhiVertexInputAttribute::Float2, 0},
        {0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float)},
    });
    pipeline->setVertexInputLayout(layout);
    pipeline->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    pipeline->setShaderResourceBindings(srb);
    pipeline->setRenderPassDescriptor(m_surface->targetForPane()->renderPassDescriptor());
    if (blend) {
        // As MeterWidget's overlay: the QPainter picture is premultiplied,
        // so only the destination is multiplied by what remains.
        QRhiGraphicsPipeline::TargetBlend b;
        b.enable = true;
        b.srcColor = QRhiGraphicsPipeline::One;
        b.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
        b.srcAlpha = QRhiGraphicsPipeline::One;
        b.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
        pipeline->setTargetBlends({b});
    }
    if (!pipeline->create()) {
        qCWarning(lcMeter) << "BandwidthFilterPane: textured pipeline failed";
        return {};
    }
    return pipeline;
}

void BandwidthFilterPane::bindLayerTextures()
{
    m_baseSrb->setBindings({
        QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage,
                                                  m_baseTex.get(), m_sampler.get()),
    });
    m_baseSrb->create();
    m_overlaySrb->setBindings({
        QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage,
                                                  m_overlayTex.get(), m_sampler.get()),
    });
    m_overlaySrb->create();
}

void BandwidthFilterPane::gpuInitialize(QRhiCommandBuffer* cb)
{
    QRhi* r = m_surface->rhiForPane();
    // QRhiWidget calls this on a resize and when the pane has moved into
    // another window, which on Direct3D 11 is another QRhi and another
    // device. The resources made for the old one must not be drawn with
    // the new one: that removed the D3D11 device in
    // tst_bandwidth_filter_pane_gpu (survivesMovingToAnotherWindow).
    if (m_rhiReady && r == m_rhiUsed) {
        return;
    }
    if (m_rhiReady) {
        gpuRelease();
    }
    if (r == nullptr) {
        qCWarning(lcMeter) << "BandwidthFilterPane: QRhi init failed, no GPU backend";
        return;
    }
    m_rhiUsed = r;

    m_quadVbo.reset(r->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, sizeof(kQuadData)));
    m_quadVbo->create();
    m_meshVbo.reset(r->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::VertexBuffer,
                                 kInitialMeshVertices * sizeof(BandwidthTraceVertex)));
    m_meshVbo->create();
    m_sampler.reset(r->newSampler(QRhiSampler::Nearest, QRhiSampler::Nearest, QRhiSampler::None,
                                  QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
    m_sampler->create();

    const QSize px = m_surface->targetForPane()->pixelSize().expandedTo(QSize(1, 1));
    m_baseTex.reset(r->newTexture(QRhiTexture::RGBA8, px));
    m_baseTex->create();
    m_overlayTex.reset(r->newTexture(QRhiTexture::RGBA8, px));
    m_overlayTex->create();
    m_baseSrb.reset(r->newShaderResourceBindings());
    m_overlaySrb.reset(r->newShaderResourceBindings());
    bindLayerTextures();
    m_meshSrb.reset(r->newShaderResourceBindings());
    m_meshSrb->setBindings({});
    m_meshSrb->create();

    m_basePipeline = makeTexturedPipeline(m_baseSrb.get(), false);
    m_overlayPipeline = makeTexturedPipeline(m_overlaySrb.get(), true);

    const QShader vs = loadShader(QStringLiteral(":/shaders/resources/shaders/meter_geometry.vert.qsb"));
    const QShader fs = loadShader(QStringLiteral(":/shaders/resources/shaders/meter_geometry.frag.qsb"));
    if (vs.isValid() && fs.isValid()) {
        m_meshPipeline.reset(r->newGraphicsPipeline());
        m_meshPipeline->setShaderStages({
            {QRhiShaderStage::Vertex, vs},
            {QRhiShaderStage::Fragment, fs},
        });
        QRhiVertexInputLayout layout;
        layout.setBindings({{sizeof(BandwidthTraceVertex)}});
        layout.setAttributes({
            {0, 0, QRhiVertexInputAttribute::Float2, 0},
            {0, 1, QRhiVertexInputAttribute::Float4, 2 * sizeof(float)},
        });
        m_meshPipeline->setVertexInputLayout(layout);
        m_meshPipeline->setTopology(QRhiGraphicsPipeline::Triangles);
        m_meshPipeline->setShaderResourceBindings(m_meshSrb.get());
        m_meshPipeline->setRenderPassDescriptor(m_surface->targetForPane()->renderPassDescriptor());
        // The meter geometry blend (MeterWidget::initGeometryPipeline):
        // straight color, source over.
        QRhiGraphicsPipeline::TargetBlend blend;
        blend.enable = true;
        blend.srcColor = QRhiGraphicsPipeline::SrcAlpha;
        blend.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
        blend.srcAlpha = QRhiGraphicsPipeline::One;
        blend.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
        m_meshPipeline->setTargetBlends({blend});
        // Each mesh layer takes a pixel once (BandwidthTraceGeometry.h):
        // drawn where its layer number is greater than the stored one,
        // which it then replaces.
        QRhiGraphicsPipeline::StencilOpState once;
        once.failOp = QRhiGraphicsPipeline::Keep;
        once.depthFailOp = QRhiGraphicsPipeline::Keep;
        once.passOp = QRhiGraphicsPipeline::Replace;
        once.compareOp = QRhiGraphicsPipeline::Greater;
        m_meshPipeline->setStencilTest(true);
        m_meshPipeline->setStencilFront(once);
        m_meshPipeline->setStencilBack(once);
        m_meshPipeline->setStencilReadMask(0xFF);
        m_meshPipeline->setStencilWriteMask(0xFF);
        m_meshPipeline->setFlags(QRhiGraphicsPipeline::UsesStencilRef);
        if (!m_meshPipeline->create()) {
            qCWarning(lcMeter) << "BandwidthFilterPane: trace pipeline failed";
            m_meshPipeline.reset();
        }
    }

    auto* batch = r->nextResourceUpdateBatch();
    batch->uploadStaticBuffer(m_quadVbo.get(), kQuadData);
    cb->resourceUpdate(batch);
    m_baseLayerKey.reset();
    m_overlayLayerKey.reset();
    m_rhiReady = true;
}

void BandwidthFilterPane::gpuRender(QRhiCommandBuffer* cb)
{
    QRhi* r = m_surface->rhiForPane();
    if (!m_rhiReady || r != m_rhiUsed) {
        return;
    }
    const QSize px = m_surface->targetForPane()->pixelSize();
    if (px.isEmpty() || width() <= 0 || height() <= 0) {
        return;
    }
    const qreal dpr = devicePixelRatioF();
    prepareFrame();

    auto* batch = r->nextResourceUpdateBatch();
    if (m_baseTex->pixelSize() != px) {
        m_baseTex->setPixelSize(px);
        m_baseTex->create();
        m_overlayTex->setPixelSize(px);
        m_overlayTex->create();
        bindLayerTextures();
        m_baseLayerKey.reset();
        m_overlayLayerKey.reset();
    }

    const QRect plot = plotRect();
    const BaseLayerKey baseKey{px, dpr, m_colorsGeneration, m_vfoHz, m_passbandOffsetHz, m_spanHz, m_low, m_high,
                               m_frame.valid, m_frame.top, m_frame.bot, plot};
    if (!m_baseLayerKey.has_value() || !(*m_baseLayerKey == baseKey)) {
        QImage img(px, QImage::Format_RGBA8888_Premultiplied);
        img.setDevicePixelRatio(dpr);
        img.fill(m_colors.insetBg);
        {
            QPainter p(&img);
            p.setRenderHint(QPainter::Antialiasing, false);
            paintUnder(p);
        }
        batch->uploadTexture(m_baseTex.get(), QRhiTextureUploadEntry(0, 0,
            QRhiTextureSubresourceUploadDescription(img)));
        ++m_textureUploads;
        m_baseLayerKey = baseKey;
    }

    OverlayLayerKey overlayKey{px, dpr, m_colorsGeneration, m_vfoHz, m_passbandOffsetHz, m_spanHz, m_low, m_high,
                               int(m_hover), int(m_drag), traceLabel(), m_accent.rgba(), m_hasFrequency,
                               m_fontBase, m_readableFonts, isEnabled(), m_frame.valid,
                               m_frame.top, m_frame.bot, {0, 0, 0}};
    if (m_frame.valid) {
        for (int k = 1; k <= 3; ++k) {
            overlayKey.db[static_cast<size_t>(k - 1)] = dbLabelValue(k);
        }
    }
    if (!m_overlayLayerKey.has_value() || !(*m_overlayLayerKey == overlayKey)) {
        QImage img(px, QImage::Format_RGBA8888_Premultiplied);
        img.setDevicePixelRatio(dpr);
        img.fill(Qt::transparent);
        {
            QPainter p(&img);
            p.setRenderHint(QPainter::Antialiasing, false);
            paintDbLabels(p);
            paintOver(p);
        }
        batch->uploadTexture(m_overlayTex.get(), QRhiTextureUploadEntry(0, 0,
            QRhiTextureSubresourceUploadDescription(img)));
        ++m_textureUploads;
        m_overlayLayerKey = overlayKey;
    }

    m_mesh.triangles.resize(0);
    m_mesh.draws.resize(0);
    if (m_frame.valid && m_meshPipeline) {
        const int xlF = qBound(plot.left(), m_frame.xl, plot.right());
        const int xhF = qBound(plot.left(), m_frame.xh, plot.right());
        BandwidthTraceStyle& style = m_traceStyle;
        style.fillTop = m_colors.fillTop;
        style.fillBottom = m_colors.fillBottom;
        style.innerTop = m_colors.innerTop;
        style.innerBottom = m_colors.innerBottom;
        // The clip of the passband fill in paintTrace.
        style.passXl = xlF;
        style.passXh = xlF + std::max(1, xhF - xlF);
        style.glowPens = m_colors.glowPens;
        style.linePen = m_colors.linePen;
        style.averagePen = m_colors.avgPen;
        style.average = m_avgPoly;
        style.devicePixelRatio = dpr;
        // The curve without the two foot points paintTrace's path closes on.
        m_curve.resize(m_poly.size() - 2);
        std::copy(m_poly.cbegin() + 1, m_poly.cend() - 1, m_curve.begin());
        const QRectF curveBox(plot.left(), m_frame.top, plot.width() - 1.0, m_frame.bot - m_frame.top);
        buildBandwidthTraceMesh(m_curve, style, curveBox, QSizeF(size()), m_mesh);
    }
    const auto bytes = static_cast<quint32>(m_mesh.triangles.size() * sizeof(BandwidthTraceVertex));
    if (bytes > 0) {
        if (bytes > m_meshVbo->size()) {
            m_meshVbo->setSize(bytes + bytes / 2);
            m_meshVbo->create();
        }
        batch->updateDynamicBuffer(m_meshVbo.get(), 0, bytes, m_mesh.triangles.constData());
    }
    cb->resourceUpdate(batch);

    cb->beginPass(m_surface->targetForPane(), m_colors.insetBg, {1.0f, 0});
    const QRhiViewport viewport(0, 0, static_cast<float>(px.width()), static_cast<float>(px.height()));
    if (m_basePipeline) {
        cb->setGraphicsPipeline(m_basePipeline.get());
        cb->setShaderResources(m_baseSrb.get());
        cb->setViewport(viewport);
        const QRhiCommandBuffer::VertexInput vbuf(m_quadVbo.get(), 0);
        cb->setVertexInput(0, 1, &vbuf);
        cb->draw(4);
    }
    if (bytes > 0) {
        cb->setGraphicsPipeline(m_meshPipeline.get());
        cb->setShaderResources(m_meshSrb.get());
        cb->setViewport(viewport);
        const QRhiCommandBuffer::VertexInput vbuf(m_meshVbo.get(), 0);
        cb->setVertexInput(0, 1, &vbuf);
        for (const BandwidthTraceDraw& d : std::as_const(m_mesh.draws)) {
            cb->setStencilRef(static_cast<quint32>(d.layer));
            cb->draw(static_cast<quint32>(d.count), 1, static_cast<quint32>(d.first), 0);
        }
    }
    if (m_overlayPipeline) {
        cb->setGraphicsPipeline(m_overlayPipeline.get());
        cb->setShaderResources(m_overlaySrb.get());
        cb->setViewport(viewport);
        const QRhiCommandBuffer::VertexInput vbuf(m_quadVbo.get(), 0);
        cb->setVertexInput(0, 1, &vbuf);
        cb->draw(4);
    }
    cb->endPass();
}

// The GPU surface: a QRhiWidget child covering the pane, with the API
// MeterWidget and the spectrum use. Not a native window (WA_NativeWindow):
// Qt composites it into the window like PaintedTextureWidget, so the
// pane's cursors reach the pointer, widgets drawn above it (a faded
// container's ContentFadeOverlay) stay on top, and a move into another
// window needs nothing of its own. It draws through the pane
// (gpuInitialize, gpuRender, gpuRelease) and lets the mouse through to the
// pane, which keeps its events and cursors. A QRhiWidget cannot be painted
// with QPainter where QRhi is missing (Qt's offscreen platform: "Paint
// device returned engine == 0"), which is why the pane is not a QRhiWidget
// itself: there it stays a plain widget and paints as before.
BandwidthFilterPane::GpuSurface::GpuSurface(BandwidthFilterPane* pane)
    : QRhiWidget(pane)
    , m_pane(pane)
{
#ifdef Q_OS_MAC
    setApi(QRhiWidget::Api::Metal);
#elif defined(Q_OS_WIN)
    setApi(QRhiWidget::Api::Direct3D11);
#endif
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
}

void BandwidthFilterPane::GpuSurface::paintEvent(QPaintEvent* event)
{
    if (skipPaintOnLostGraphicsDevice(this)) { return; }
    QRhiWidget::paintEvent(event);
}

void BandwidthFilterPane::GpuSurface::initialize(QRhiCommandBuffer* cb)
{
    m_pane->gpuInitialize(cb);
}

void BandwidthFilterPane::GpuSurface::render(QRhiCommandBuffer* cb)
{
    m_pane->gpuRender(cb);
}

void BandwidthFilterPane::GpuSurface::releaseResources()
{
    m_pane->gpuRelease();
}

void BandwidthFilterPane::resizeEvent(QResizeEvent* ev)
{
    QWidget::resizeEvent(ev);
    if (m_surface != nullptr) {
        m_surface->setGeometry(rect());
    }
}

QRhiWidget* BandwidthFilterPane::gpuSurfaceForTest() const
{
    return m_surface;
}

void BandwidthFilterPane::gpuRelease()
{
    m_basePipeline.reset();
    m_overlayPipeline.reset();
    m_meshPipeline.reset();
    m_baseSrb.reset();
    m_overlaySrb.reset();
    m_meshSrb.reset();
    m_baseTex.reset();
    m_overlayTex.reset();
    m_sampler.reset();
    m_quadVbo.reset();
    m_meshVbo.reset();
    m_baseLayerKey.reset();
    m_overlayLayerKey.reset();
    m_rhiReady = false;
    m_rhiUsed = nullptr;
}

#endif // NEREUS_METER_GPU

// ── Ziehen ───────────────────────────────────────────────────────────

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:680 [@551576e3]
void BandwidthFilterPane::mousePressEvent(QMouseEvent* ev)
{
    if (ev->button() != Qt::LeftButton) { QWidget::mousePressEvent(ev); return; }

    m_drag = zoneAt(ev->pos().x());
    if (m_drag == Zone::None) { return; }

    m_dragStartX    = ev->pos().x();
    m_dragStartLow  = m_low;
    m_dragStartHigh = m_high;
    // NereusSDR: closed hand while the body is dragged (native shape, see
    // hoverCursor). The edges keep the horizontal resize arrow.
    setCursor(m_drag == Zone::Body ? Qt::ClosedHandCursor : hoverCursor(m_drag));
    update();
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:693 [@551576e3]
void BandwidthFilterPane::mouseMoveEvent(QMouseEvent* ev)
{
    const int x = ev->pos().x();

    if (m_drag == Zone::None) {
        // Der Zeiger sagt VORHER, was ein Ziehen tun wird. Nur setzen,
        // wenn er sich aendert — jedes setCursor kostet auf macOS ein
        // CGImageCreate, und bei jeder Mausbewegung ist das zu viel.
        const Zone z = zoneAt(x);
        if (z != m_hover) {
            m_hover = z;
            // NereusSDR: the body shows the native open hand where Longpath
            // shows Qt::SizeAllCursor, which crashes Qt 6.11.0 on macOS
            // (2026-10-08, hover here). Root cause at the title bar cursor in
            // gui/containers/ContainerWidget.cpp; shapes from hoverCursor().
            const Qt::CursorShape want = hoverCursor(z);
            if (cursor().shape() != want) { setCursor(want); }
            update();
        }
        return;
    }

    const int deltaHz = ((xToHz(x) - xToHz(m_dragStartX)) / kStepHz) * kStepHz;

    if (m_drag == Zone::Body) {
        // Die Breite bleibt. Deshalb die MITTE melden und nicht zwei
        // Kanten: nur so kann das Modell mit filterShift begrenzen und
        // die Breite am Rand erhalten.
        const int centre = m_dragStartLow + (m_dragStartHigh - m_dragStartLow) / 2 + deltaHz;
        emit filterCentreChanged(centre);
        return;
    }

    int low  = m_dragStartLow;
    int high = m_dragStartHigh;
    if (m_drag == Zone::LowEdge)  { low  = m_dragStartLow  + deltaHz; }
    if (m_drag == Zone::HighEdge) { high = m_dragStartHigh + deltaHz; }

    // Die Kanten duerfen einander nicht ueberholen. Alles Weitere —
    // Seitenband, Deckel — entscheidet das Modell.
    if (high - low < kStepHz) {
        if (m_drag == Zone::LowEdge) { low  = high - kStepHz; }
        else                          { high = low  + kStepHz; }
    }
    emit filterChanged(low, high);
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:739 [@551576e3]
void BandwidthFilterPane::mouseReleaseEvent(QMouseEvent* ev)
{
    if (m_drag == Zone::None) { return; }
    m_drag = Zone::None;
    // NereusSDR: leave the closed hand for the shape of whatever is now
    // under the pointer.
    m_hover = zoneAt(ev->pos().x());
    const Qt::CursorShape want = hoverCursor(m_hover);
    if (cursor().shape() != want) { setCursor(want); }
    update();
}

// From Longpath src/gui/widgets/BandwidthFilterPane.cpp:747 [@551576e3]
void BandwidthFilterPane::leaveEvent(QEvent*)
{
    if (m_hover == Zone::None) { return; }
    m_hover = Zone::None;
    unsetCursor();
    update();
}

} // namespace NereusSDR
