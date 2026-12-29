// src/gui/widgets/BandwidthFilterPane.h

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

// =================================================================
// src/gui/widgets/BandwidthFilterPane.h  (NereusSDR)
// =================================================================
//
// Ported from Longpath source:
//   src/gui/widgets/BandwidthFilterPane.h
//   at revision 551576e30c42731c6d51ce005c5f23ec38be391c,
//   https://github.com/oe5sos/Longpath, primary author Martin Fischer
//   (OE5SOS). The upstream banners are copied above.
//
//   Upstream source has no top-of-file copyright or GPL header; the
//   project-level LICENSE (GPLv3) applies.
//
//   Namespace Longpath becomes NereusSDR.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-18 - Export the edit signal to Windows test clients.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-14 - Recover the visible part of a filter when detail stops.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13 - Pace detailed filter display updates independently of delivery.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13 - Follow the detailed TX trace once per spectrum frame.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - Slice analyzer and passband editor interfaces.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-07 - Ported in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - hoverCursor(): native cursor shapes in place of
//                 Qt::SizeAllCursor. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-10-11 - Paint cost, nothing visible changed: traceBand(), kept
//                 colors, pens, fonts and working lists, and the kept
//                 ground picture (see the .cpp). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
// =================================================================

// Modification history (NereusSDR):
//   2026-12-23 - setPassbandOffset(): the CW receive shift (R-CW-24).
//                 Simo (IU3QEZ), AI-assisted via Anthropic Claude
//                 Code.
//   2026-10-12 - Track the approved workspace text minimum in paint caches.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-11-26 - A GPU surface (a QRhiWidget child) on GPU builds: kept
//                 textures under and over the curve, the curve as
//                 triangles; paintEvent split into prepareFrame and its
//                 paint parts. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-11-26 - setCpuGlowForTest(): the cheaper halo of builds without
//                 GPU widgets, switchable for tests on every build.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-27 - The GPU surface is no longer a native window, so it needs
//                 no reparent handling. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.

#pragma once

// NereusSDR: NEREUS_METER_GPU (and <QRhiWidget>, <rhi/qrhi.h> with it).
#include "gui/meters/MeterWidget.h"
#include "gui/widgets/BandwidthTraceGeometry.h"

#include <QColor>
#include <QElapsedTimer>
#include <QTimer>
#include <QFont>
#include <QFontMetrics>
#include <QImage>
#include <QPen>
#include <QPolygonF>
#include <QString>
#include "gui/NereusGuiExport.h"
#include <QWidget>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

namespace NereusSDR {

// From Longpath src/gui/widgets/BandwidthFilterPane.h:61 [@551576e3]
class NEREUS_GUI_EXPORT BandwidthFilterPane : public QWidget
{
    Q_OBJECT

public:
    explicit BandwidthFilterPane(QWidget* parent = nullptr);


    // Beschriftung links oben, „RX1" / „RX2".
    void setLabel(const QString& text);
    QString label() const { return traceLabel(); }

    // Die Farbe dieses Empfaengers. In der Vorlage ist RX1 blau und
    // RX2 gruen — man vergleicht sie, ohne die Beschriftung zu lesen.
    void setAccent(const QColor& c);

    // Wo der Empfaenger steht. Die Achse wird darum herum gezeichnet.
    void setVfoFrequency(double hz);
    double vfoFrequency() const { return m_vfoHz; }
    // NereusSDR (R-CW-24): where filter offset 0 lies from the VFO, in Hz:
    // SliceModel::cwShiftHz(), minus the pitch in CWU, plus it in CWL, 0 in
    // every other mode. The axis and VFO line stay on the dial, and the
    // filter numbers in and out of the pane stay baseband.
    void setPassbandOffset(int hz);
    int  passbandOffset() const { return m_passbandOffsetHz; }
    int    spanHz() const { return m_spanHz; }
    /// Die geglaettete Kurve. Nur fuer Pruefungen: die Glaettung ist
    /// das, was der Bediener als "ruhig" oder "verzoegert" erlebt, und
    /// eine Behauptung darueber gehoert gemessen.
    const QVector<float>& traceForTest() const { return m_trace; }

    // Wie viel Band die Flaeche zeigt. Die Vorlage zeigt rund 10 kHz.
    void setSpan(int hz);
    void setMiniTrace(const QVector<float>& bins, double centreHz, double spanHz, bool transmit = false);
    void setResponse(const QVector<double>& db, double startHz, double stepHz);
    const QVector<float>& displayedTraceForTest() const { return m_displayTrace; }
    const QVector<float>& averageForTest() const { return m_avgLine; }
    bool movingForTest() const { return m_frameTimer.isActive(); }
    bool hasMiniTrace() const { return m_hasMiniTrace; }
    bool showResponse() const { return m_showResponse; }
    void setShowResponse(bool on) { m_showResponse = on; }
    int sourceSlice() const { return m_sourceSlice; }
    void setSourceSlice(int id);

    int  span() const { return m_spanHz; }

    void setFilter(int low, int high);
    int  filterLow()  const { return m_low; }
    int  filterHigh() const { return m_high; }

    // Ohne Verbindung steht keine Frequenz auf der Achse. Eine
    // erfundene waere eine Behauptung — dieselbe Regel wie beim
    // Panadapter-Kopf und beim Rotorzeiger.
    void setHasFrequency(bool on);

    /// Der Spektrumausschnitt hinter dem Durchlass, in dBm, von der
    /// linken bis zur rechten Kante der angezeigten Spanne.
    ///
    /// Vorbild ist die Vorlage (vorgefuehrt am 2026-08-22): dort zeigt
    /// der Bandfilter das ECHTE Signal, und erst dadurch sieht man,
    /// ob die Kante an der richtigen Stelle sitzt. AetherSDR hat das
    /// nicht — sein FilterPassbandWidget ist ein reiner Kanteneditor.
    /// Nachgesehen, bevor gebaut wurde.
    // A zoomed pan may cover only a fraction of the filter's frequency axis.
    void setTrace(const QVector<float>& dbm, double left = 0.0, double right = 1.0);
    bool hasFreshMiniTrace() const;

    /// Die Wunschhoehe. Ohne sie richtete sich ein frisch abgeloestes
    /// Fenster nur nach der Mindesthoehe (84) und der 160-Punkte-
    /// Untergrenze des Fensters — davon gingen Kopfzeile und Achse ab,
    /// und fuer 40 dB Kurve blieben rund 25 Punkte: das "flach", das
    /// der Betreiber am 2026-09-17 fotografiert hat. 140 Punkte geben
    /// der Kurve etwa 80, ein Sprechsignal 20 dB ueber dem Flur steht
    /// dann 40 Punkte hoch. Kleiner ziehen darf man weiterhin.
    QSize sizeHint() const override;

    /// NereusSDR: the rows a new trace can change, which is all that
    /// setTrace() asks to have repainted (see the .cpp).
    QRect traceBand() const;

    /// NereusSDR: the pixel factor of the kept ground picture, 0 while
    /// there is none. Only for tests: a frame check proves nothing about
    /// the kept picture unless it was in use.
    int keptGroundScaleForTest() const { return m_base.isNull() ? 0 : m_baseKey.scale; }

    /// NereusSDR: true when the pane draws on the GPU (a GPU build on a
    /// platform that renders through QRhi). Only for tests.
    bool drawsOnGpuForTest() const { return m_gpu; }

    /// NereusSDR: how many times a GPU layer texture was painted and
    /// uploaded. Only for tests: a new trace must upload none.
    int textureUploadsForTest() const { return m_textureUploads; }

    /// NereusSDR: the raster drawing of the frame last prepared (the one
    /// the GPU drew last), at `dpr`. Only for tests.
    QImage cpuFrameForTest(qreal dpr);

    /// NereusSDR: the cheaper halo, the one builds without GPU widgets
    /// draw (the two widest passes without antialiasing, as a polyline).
    /// On by default only there; tests switch it on and off on every build.
    void setCpuGlowForTest(bool on);

#ifdef NEREUS_METER_GPU
    /// NereusSDR: the GPU surface that draws the pane, null where the pane
    /// paints with QPainter. Only for tests (frames, read-back).
    QRhiWidget* gpuSurfaceForTest() const;
#endif

signals:
    void sourceSliceChanged();
    void editRequested();
    // Beim Ziehen einer Kante. Die Breite darf sich aendern.
    void filterChanged(int low, int high);

    // Beim Ziehen der Mitte. Die Breite soll erhalten bleiben —
    // deshalb ein eigenes Signal: der Empfaenger ruft dann
    // SliceModel::setFilterCenter, das mit filterShift begrenzt.
    void filterCentreChanged(int centreHz);

protected:
    void paintEvent(QPaintEvent* ev) override;
#ifdef NEREUS_METER_GPU
    void resizeEvent(QResizeEvent* ev) override;
#endif
    void mouseDoubleClickEvent(QMouseEvent* ev) override;
    void mousePressEvent(QMouseEvent* ev) override;
    void mouseMoveEvent(QMouseEvent* ev) override;
    void mouseReleaseEvent(QMouseEvent* ev) override;
    void leaveEvent(QEvent*) override;
    void changeEvent(QEvent* ev) override;

private:
    enum class Zone { None, LowEdge, Body, HighEdge };

    // Welcher Bereich liegt unter x? Auch fuer den Zeigercursor: er
    // soll VORHER sagen, was ein Ziehen tun wird.
    Zone zoneAt(int x) const;

    // NereusSDR: the native cursor shape for a zone (see the .cpp).
    static Qt::CursorShape hoverCursor(Zone z);

    int    hzToX(int hz) const;
    int    xToHz(int x) const;
    // NereusSDR: the x of a baseband filter frequency (setPassbandOffset).
    int    passbandToX(int hz) const { return hzToX(hz + m_passbandOffsetHz); }
    QRect  plotRect() const;

    QString m_label{QStringLiteral("RX1")};
    QColor  m_accent;
    double  m_vfoHz{0.0};
    int     m_passbandOffsetHz{0};
    bool m_hasMiniTrace{false};
    bool m_miniTransmit{false};
    QString traceLabel() const;
    bool m_showResponse{false};
    int m_sourceSlice{-1};
    QVector<double> m_response;
    double m_responseStart{0};
    double m_responseStep{0};
    double m_traceLeft{0.0};
    double m_traceRight{1.0};
    QVector<float> m_trace;
    // A presentation copy only. No interpolated bin feeds the analyzer,
    // the asymmetric attack/release filter, or the reference line.
    QVector<float> m_displayTrace;
    QTimer m_frameTimer;
    QElapsedTimer m_stepClock;
    QElapsedTimer m_lastTrace;
    void advanceDisplay();
    void requestTracePaint();
    void advanceAverage();
    /// Traeger Mittelwert — die blasse Bezugslinie, siehe paintEvent.
    QVector<float> m_avgLine;
    int     m_spanHz{10000};
    int     m_low{-2850};
    int     m_high{-150};
    bool    m_hasFrequency{false};

    Zone   m_drag{Zone::None};
    int    m_dragStartX{0};
    int    m_dragStartLow{0};
    int    m_dragStartHigh{0};
    Zone   m_hover{Zone::None};

    // NereusSDR: what paintEvent needs on every paint and what changes
    // seldom or never, kept between paints (2026-10-11, paint cost; see
    // the .cpp). None of it changes a pixel.

    // The role colors and the pens made from them (resolveColors).
    struct Colors {
        QColor insetBg;
        QColor grid;
        QColor gridLine;
        QColor accent;
        QColor passTop;
        QColor passBottom;
        QColor border;
        QColor traceLine;
        QColor fillTop;
        QColor fillBottom;
        QColor innerTop;
        QColor innerBottom;
        std::array<QPen, 3> glowPens;
        QPen   linePen;
        QPen   avgPen;
        QColor edge;
        QPen   edgePen;
        QPen   handlePen;
        QPen   handlePenActive;
        QColor tick;
        QColor handleTop;
        QColor handleBottom;
        QColor handleTopActive;
        QColor handleBottomActive;
        QColor faint;
        QColor ink;
        QColor labelText;
    };
    void resolveColors();
    Colors m_colors;
    // NereusSDR: counts resolveColors, so a GPU layer knows its colors.
    quint64 m_colorsGeneration{0};

    // The fonts made from the widget's font, and their metrics
    // (resolveFonts).
    void resolveFonts();
    bool m_readableFonts{false};
    QFont m_fontBase;
    QFont m_valueFont;
    QFont m_smallFont;
    QFont m_capsFont;
    std::optional<QFontMetrics> m_valueMetrics;
    std::optional<QFontMetrics> m_capsMetrics;

    // Working lists of paintEvent.
    QVector<int>   m_marks;
    QVector<float> m_sortScratch;
    QPolygonF      m_poly;
    QPolygonF      m_avgPoly;

    // The ground under the curve as a kept picture, and what it was
    // drawn for (stampBase).
    struct BaseKey {
        QSize size;
        int scale{0};
        QImage::Format format{QImage::Format_Invalid};
        double vfoHz{0.0};
        int passbandOffsetHz{0};
        int spanHz{0};
        int low{0};
        int high{0};
        bool operator==(const BaseKey& other) const = default;
    };
    void paintBase(QPainter& p, const QRect& r, const QVector<int>& marks, int xl, int xh) const;
    int  baseLayerScale(const QPainter& p, QImage::Format* format) const;
    void stampBase(QPainter& p, int scale, QImage::Format format,
                   const QRect& r, const QVector<int>& marks, int xl, int xh);
    QImage  m_base;
    BaseKey m_baseKey;

    // NereusSDR: what one frame is drawn from, worked out once per frame
    // (prepareFrame), and the parts of Longpath's paintEvent that draw it.
    struct Frame {
        bool prepared{false};
        bool valid{false};      // a trace to draw (two points, room for it)
        int xl{0};
        int xh{0};
        int top{0};
        int bot{0};
        float lo{0.0f};
        float hi{0.0f};
    };
    void prepareFrame();
    void paintFrame(QPainter& p);
    void paintUnder(QPainter& p);
    void paintDbLabels(QPainter& p);
    void paintTrace(QPainter& p);
    void paintOver(QPainter& p);
    void paintResponse(QPainter& p, const QRect& plot);
    bool dbLabelShown(int k, int textHeight) const;
    int  dbLabelValue(int k) const;
    Frame m_frame;

    bool m_gpu{false};
    int  m_textureUploads{0};
    // NereusSDR: the cheaper halo (paintTrace). Where the CPU draws the
    // trace for the operator, always; on GPU builds only for tests.
#ifdef NEREUS_METER_GPU
    bool m_cheapGlow{false};
#else
    bool m_cheapGlow{true};
#endif
    void requestGpuFrame();

#ifdef NEREUS_METER_GPU
    static bool platformRendersRhi();
    std::unique_ptr<QRhiGraphicsPipeline> makeTexturedPipeline(QRhiShaderResourceBindings* srb,
                                                               bool blend);
    void bindLayerTextures();
    // The GPU surface (see the .cpp), a Qt child of the pane.
    class GpuSurface : public QRhiWidget
    {
    public:
        explicit GpuSurface(BandwidthFilterPane* pane);
        QRhi* rhiForPane() const { return rhi(); }
        QRhiRenderTarget* targetForPane() const { return renderTarget(); }

    protected:
        void paintEvent(QPaintEvent* event) override;
        void initialize(QRhiCommandBuffer* cb) override;
        void render(QRhiCommandBuffer* cb) override;
        void releaseResources() override;

    private:
        BandwidthFilterPane* m_pane;
    };
    GpuSurface* m_surface{nullptr};
    void gpuInitialize(QRhiCommandBuffer* cb);
    void gpuRender(QRhiCommandBuffer* cb);
    void gpuRelease();

    // What each kept GPU texture was painted for.
    struct BaseLayerKey {
        QSize pixels;
        qreal dpr{0.0};
        quint64 colors{0};
        double vfoHz{0.0};
        int passbandOffsetHz{0};
        int spanHz{0};
        int low{0};
        int high{0};
        bool valid{false};
        int top{0};
        int bot{0};
        QRect plot;
        bool operator==(const BaseLayerKey& other) const = default;
    };
    struct OverlayLayerKey {
        QSize pixels;
        qreal dpr{0.0};
        quint64 colors{0};
        double vfoHz{0.0};
        int passbandOffsetHz{0};
        int spanHz{0};
        int low{0};
        int high{0};
        int hover{0};
        int drag{0};
        QString label;
        QRgb accent{0};
        bool hasFrequency{false};
        QFont font;
        bool readable{false};
        bool enabled{false};
        bool valid{false};
        int top{0};
        int bot{0};
        std::array<int, 3> db{};
        bool operator==(const OverlayLayerKey& other) const = default;
    };
    std::optional<BaseLayerKey> m_baseLayerKey;
    std::optional<OverlayLayerKey> m_overlayLayerKey;

    bool m_rhiReady{false};
    // The QRhi the resources below were made with.
    QRhi* m_rhiUsed{nullptr};
    std::unique_ptr<QRhiBuffer> m_quadVbo;
    std::unique_ptr<QRhiBuffer> m_meshVbo;
    std::unique_ptr<QRhiSampler> m_sampler;
    std::unique_ptr<QRhiTexture> m_baseTex;
    std::unique_ptr<QRhiTexture> m_overlayTex;
    std::unique_ptr<QRhiShaderResourceBindings> m_baseSrb;
    std::unique_ptr<QRhiShaderResourceBindings> m_overlaySrb;
    std::unique_ptr<QRhiShaderResourceBindings> m_meshSrb;
    std::unique_ptr<QRhiGraphicsPipeline> m_basePipeline;
    std::unique_ptr<QRhiGraphicsPipeline> m_overlayPipeline;
    std::unique_ptr<QRhiGraphicsPipeline> m_meshPipeline;
    BandwidthTraceStyle m_traceStyle;
    BandwidthTraceMesh m_mesh;
    QVector<QPointF> m_curve;
#endif

    // From Longpath src/gui/widgets/BandwidthFilterPane.h:164 [@551576e3]
    // Fangbereich an den Kanten. Groesser als die gezeichnete Pille,
    // damit man nicht zielen muss.
    static constexpr int kGrabPx = 8;

    // From Longpath src/gui/widgets/BandwidthFilterPane.h:169 [@551576e3]
    // Kleinster Schritt beim Ziehen. Hertz-genau zu ziehen ist auf
    // einer 10-kHz-Achse ohnehin Zufall, und krumme Werte lesen sich
    // schlecht.
    static constexpr int kStepHz = 10;
};

} // namespace NereusSDR
