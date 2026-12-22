// =================================================================
// src/gui/widgets/PaintedTextureWidget.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original.
//
// PaintedTextureWidget: a widget drawn with QPainter whose redraws do not
// touch the window's raster backing store.
//
// A subclass draws in paintContent() (logical coordinates, rect()) exactly
// as it drew in paintEvent(), and asks for a redraw with requestRepaint()
// where its content changes. On GPU builds (NEREUS_METER_GPU) the widget
// is itself a QRhiWidget, not a native window: the drawing lands in a kept
// QImage (device pixels), painted again only when the widget asked for it
// or its size, pixel ratio, font, style or palette changed, and is shown
// as one textured quad with the meter_textured pipeline. Qt then redraws
// it as a texture-only pass, which shares no repaint pass with spectrum
// frames (D6 of docs/architecture/2026-11-26-screen-thread-performance-plan.md).
//
// QRhiWidget composites its texture without blending (Qt 6.11, Windows:
// a transparent pixel shows black, not what is under it). So the kept
// image starts from what lies under the widget: each ancestor's own
// background and drawing, from the window down to the parent, without
// children. Corners the subclass leaves transparent look as before.
//
// Without NEREUS_METER_GPU (NEREUS_GPU_SPECTRUM=OFF builds and Intel
// macOS, D3) and where Qt's platform cannot render QRhi (the offscreen
// platform), paintEvent runs paintContent on the widget directly.
//
// Modification history (NereusSDR):
//   2026-11-26 - Created for the modulation meters and the SSB scope.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-02 - paintContentInto: drawing into an image keeps the text of
//                 a widget's paintEvent (WidgetDevicePainter). J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-02 - Moved to another window, the widget forgets that window's
//                 QRhi when the QRhi goes before the widget draws again
//                 (watchOutgoingRhi). J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-08 - Constructed with a parent in a window that already exists,
//                 the widget joins it through setParent() so Qt gives the
//                 window a GPU surface (crash resizing Edit Container).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-12 - Detach a moved applet's bars from earlier backing stores.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// =================================================================
#pragma once

// NereusSDR: NEREUS_METER_GPU (and <QRhiWidget>, <rhi/qrhi.h> with it).
#include "gui/meters/MeterWidget.h"

#include <QImage>
#include <QPoint>
#include <QSize>
#include <QWidget>

#include <memory>

class QPainter;

namespace NereusSDR {

class WidgetDevicePainter;

#ifdef NEREUS_METER_GPU
using PaintedTextureBaseClass = QRhiWidget;
#else
using PaintedTextureBaseClass = QWidget;
#endif

class PaintedTextureWidget : public PaintedTextureBaseClass {
    Q_OBJECT
public:
    explicit PaintedTextureWidget(QWidget* parent = nullptr);
    ~PaintedTextureWidget() override;

    /// Marks the kept image stale and asks for a frame (update()).
    void requestRepaint();

    /// Runs paintContent into a transparent image of size() * dpr, without
    /// a GPU and without what lies under the widget.
    QImage renderContentForTest(qreal dpr) const;

    /// How many times paintContent has drawn the widget for the screen
    /// (renderContentForTest not counted).
    quint64 contentPaintCount() const noexcept { return m_contentPaints; }

protected:
    /// The widget's drawing, in logical coordinates (rect()).
    virtual void paintContent(QPainter& p) = 0;

    void paintEvent(QPaintEvent* event) override;
    bool event(QEvent* event) override;

#ifdef NEREUS_METER_GPU
    void initialize(QRhiCommandBuffer* cb) override;
    void render(QRhiCommandBuffer* cb) override;
    void releaseResources() override;
#endif

private:
    // A painter on `img` set up as QPainter(this) would be on the widget.
    void preparePainter(QPainter& p) const;
    // paintContent over what `img` holds (logical size(), the image's
    // pixel ratio), with text drawn as on the widget (WidgetDevicePainter).
    void paintContentInto(QImage& img);

    std::unique_ptr<WidgetDevicePainter> m_devicePainter;

    bool   m_stale{true};
    quint64 m_contentPaints{0};

#ifdef NEREUS_METER_GPU
    static bool platformRendersRhi();
    void paintBackdrop(QImage& img) const;
    void rebuildImage(const QSize& px, qreal dpr);
    void bindTexture();
    void dropGpuResources();
    void trackCleanupOwner(QRhi* current);
    // QRhiWidget keeps the outgoing window's QRhi after a window change
    // until it next draws; this clears it if that QRhi is destroyed first.
    void watchOutgoingRhi(QRhi* outgoing);
    void unwatchOutgoingRhi();

    // What the kept backdrop was painted for.
    struct BackdropKey {
        QSize pixels;
        qreal dpr{0.0};
        QPoint atInWindow;
        const QWidget* window{nullptr};
        bool operator==(const BackdropKey& other) const = default;
    };

    std::unique_ptr<QRhiBuffer> m_quadVbo;
    std::unique_ptr<QRhiTexture> m_texture;
    std::unique_ptr<QRhiSampler> m_sampler;
    std::unique_ptr<QRhiShaderResourceBindings> m_srb;
    std::unique_ptr<QRhiGraphicsPipeline> m_pipeline;
    QRhi* m_rhiUsed{nullptr};
    QRhi* m_cleanupOwner{nullptr};
    // The outgoing window's QRhi this widget watches (watchOutgoingRhi).
    QRhi* m_outgoingRhi{nullptr};
    QImage m_image;
    QImage m_backdrop;
    BackdropKey m_backdropKey;
    bool m_backdropStale{true};
    bool m_readableText{false};
#endif
};

} // namespace NereusSDR
