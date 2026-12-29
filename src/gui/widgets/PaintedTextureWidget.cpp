// =================================================================
// src/gui/widgets/PaintedTextureWidget.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original.  See the header.
//
// Modification history (NereusSDR):
//   2026-12-26 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 no drawing on a lost graphics device (GraphicsDeviceLoss.h).
//   2026-11-26 - Created for the modulation meters and the SSB scope.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-02 - The kept image and renderContentForTest draw through
//                 WidgetDevicePainter, so text keeps the antialiasing the
//                 widget's own paintEvent gives it (subpixel on Linux; a
//                 painter on a QImage drew it grayscale there). The painter
//                 font carries every property of the widget's font. J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-02 - watchOutgoingRhi: a widget moved to another window clears
//                 its outgoing QRhi pointer if that QRhi is destroyed before
//                 the widget draws again; its destructor crashed on it.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-12 - Retire the old window's callback when the applet moves
//                 without a window change event. J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
// =================================================================
#include "gui/widgets/PaintedTextureWidget.h"
#include "gui/GraphicsDeviceLoss.h"
#include "gui/widgets/WidgetDevicePainter.h"

#include <QEvent>
#include <QFont>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>

#ifdef NEREUS_METER_GPU
#include "core/LogCategories.h"
#include "gui/styles/WorkspacePreview.h"

#include <QFile>
#include <QList>

#include <QtGui/private/qguiapplication_p.h>
#include <QtWidgets/private/qrhiwidget_p.h>
#include <qpa/qplatformintegration.h>
#endif

namespace NereusSDR {

// On GPU builds the parent is set in the body, not passed to the base.
// QRhiWidget turns on its RHI config only after QWidget's constructor has
// run, so a QRhiWidget constructed with a parent in a window that already
// exists slips past Qt's reparent check (QWidget::setParent, Qt 6.12
// qwidget.cpp:10880-10910) and the window keeps its raster surface. Its
// backing store then flushes with QRhi and fails ("QMetalSwapChain only
// supports MetalSurface windows"), and the failed swapchain stays in the
// QRhi's list with no semaphores (qrhimetal.mm createOrResize registers it
// before the surface check), so the next beginOffscreenFrame() crashes.
// Crash of 2026-12-07: a bar added to the Edit Container preview while the
// dialog was open, then the dialog resized. setParent() here goes through
// that check, which recreates the host window with a Metal/D3D surface.
PaintedTextureWidget::PaintedTextureWidget(QWidget* parent)
#ifdef NEREUS_METER_GPU
    : PaintedTextureBaseClass(nullptr)
#else
    : PaintedTextureBaseClass(parent)
#endif
{
#ifdef NEREUS_METER_GPU
    // The API MeterWidget and the spectrum use, so every GPU widget of a
    // window agrees on one. Not a native window (WA_NativeWindow): the
    // widget is composited by Qt, and its cursor, mouse and tooltips work
    // as on any widget.
#ifdef Q_OS_MAC
    setApi(QRhiWidget::Api::Metal);
#elif defined(Q_OS_WIN)
    setApi(QRhiWidget::Api::Direct3D11);
#endif
    if (parent != nullptr) {
        setParent(parent);
    }
#endif
}

PaintedTextureWidget::~PaintedTextureWidget()
{
#ifdef NEREUS_METER_GPU
    trackCleanupOwner(nullptr);
    unwatchOutgoingRhi();
#endif
}

void PaintedTextureWidget::paintContentInto(QImage& img)
{
    if (!m_devicePainter) {
        m_devicePainter = std::make_unique<WidgetDevicePainter>();
    }
    m_devicePainter->paint(img, size(), [this](QPainter& p) {
        preparePainter(p);
        paintContent(p);
    });
}

void PaintedTextureWidget::requestRepaint()
{
    m_stale = true;
    update();
}

void PaintedTextureWidget::preparePainter(QPainter& p) const
{
    // What QPainter::begin takes from a widget it paints on.
    p.setPen(palette().color(QPalette::WindowText));
    p.setBackground(palette().brush(QPalette::Window));
    // Every property the widget's own, none filled in from the device's
    // font (the stand-in widget of paintContentInto).
    QFont f = font();
    f.setResolveMask(QFont::AllPropertiesResolved);
    p.setFont(f);
    p.setLayoutDirection(layoutDirection());
}

QImage PaintedTextureWidget::renderContentForTest(qreal dpr) const
{
    QImage img(size() * dpr, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(Qt::transparent);
    // paintContent is the widget's paint code, which may advance its own
    // animation as paintEvent did.
    const_cast<PaintedTextureWidget*>(this)->paintContentInto(img);
    return img;
}

void PaintedTextureWidget::paintEvent(QPaintEvent* event)
{
#ifdef NEREUS_METER_GPU
    if (platformRendersRhi()) {
        if (skipPaintOnLostGraphicsDevice(this)) { return; }
        PaintedTextureBaseClass::paintEvent(event);
        return;
    }
#endif
    Q_UNUSED(event);
    QPainter p(this);
    if (!p.isActive()) {
        return;
    }
    m_stale = false;
    ++m_contentPaints;
    paintContent(p);
}

bool PaintedTextureWidget::event(QEvent* event)
{
#ifdef NEREUS_METER_GPU
    switch (event->type()) {
    case QEvent::StyleChange:
    case QEvent::PaletteChange:
    case QEvent::ParentChange:
    case QEvent::Move:
        // What lies under the widget may have changed, and the drawing
        // with it (style, palette).
        m_backdropStale = true;
        requestRepaint();
        break;
    case QEvent::FontChange:
    case QEvent::LayoutDirectionChange:
    case QEvent::EnabledChange:
        requestRepaint();
        break;
    case QEvent::WindowAboutToChangeInternal: {
        // QRhiWidget drops its cleanup callback from the outgoing window's
        // QRhi here but keeps the pointer until it next draws (ensureRhi).
        QRhi* const outgoing = rhi();
        const bool handled = PaintedTextureBaseClass::event(event);
        watchOutgoingRhi(outgoing);
        return handled;
    }
    default:
        break;
    }
#endif
    return PaintedTextureBaseClass::event(event);
}

#ifdef NEREUS_METER_GPU

namespace {

// Fullscreen quad: position (x,y) + texcoord (u,v), as MeterWidget's.
// From AetherSDR SpectrumWidget.cpp:1779 / SpectrumWidget.cpp:1266
constexpr float kQuadData[] = {
    -1, -1,  0, 1,   // bottom-left
     1, -1,  1, 1,   // bottom-right
    -1,  1,  0, 0,   // top-left
     1,  1,  1, 0,   // top-right
};

QShader loadShader(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        qCWarning(lcMeter) << "PaintedTextureWidget: failed to load shader" << path;
        return {};
    }
    QShader s = QShader::fromSerialized(f.readAll());
    if (!s.isValid()) {
        qCWarning(lcMeter) << "PaintedTextureWidget: invalid shader" << path;
    }
    return s;
}

} // namespace

// True when this platform's widgets render through QRhi: the question
// QRhiWidget's constructor asks (QPlatformIntegration::RhiBasedRendering,
// Qt 6.11), as BandwidthFilterPane::platformRendersRhi. Qt's offscreen
// platform says no, and the widget then paints with QPainter.
bool PaintedTextureWidget::platformRendersRhi()
{
    const QPlatformIntegration* integration = QGuiApplicationPrivate::platformIntegration();
    return integration != nullptr
        && integration->hasCapability(QPlatformIntegration::RhiBasedRendering);
}

void PaintedTextureWidget::bindTexture()
{
    m_srb->setBindings({
        QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage,
                                                  m_texture.get(), m_sampler.get()),
    });
    m_srb->create();
}

void PaintedTextureWidget::initialize(QRhiCommandBuffer* cb)
{
    QRhi* r = rhi();
    trackCleanupOwner(r);
    // QRhiWidget calls this on a resize too, and with another QRhi when the
    // widget has moved into another window (or the device was lost and
    // made again). Resources made for an old QRhi are never drawn with a
    // new one.
    if (m_pipeline && r == m_rhiUsed) {
        return;
    }
    dropGpuResources();
    if (r == nullptr) {
        qCWarning(lcMeter) << "PaintedTextureWidget: QRhi init failed, no GPU backend";
        return;
    }

    const QShader vs = loadShader(QStringLiteral(":/shaders/resources/shaders/meter_textured.vert.qsb"));
    const QShader fs = loadShader(QStringLiteral(":/shaders/resources/shaders/meter_textured.frag.qsb"));
    if (!vs.isValid() || !fs.isValid()) {
        return;
    }

    m_quadVbo.reset(r->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, sizeof(kQuadData)));
    m_quadVbo->create();
    // The texture is the render target's size, so each texel is one pixel.
    m_sampler.reset(r->newSampler(QRhiSampler::Nearest, QRhiSampler::Nearest, QRhiSampler::None,
                                  QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
    m_sampler->create();
    const QSize px = renderTarget()->pixelSize().expandedTo(QSize(1, 1));
    m_texture.reset(r->newTexture(QRhiTexture::RGBA8, px));
    m_texture->create();
    m_srb.reset(r->newShaderResourceBindings());
    bindTexture();

    // The image is opaque (it starts from what lies under the widget), so
    // the quad replaces the target; no blend.
    std::unique_ptr<QRhiGraphicsPipeline> pipeline(r->newGraphicsPipeline());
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
    pipeline->setShaderResourceBindings(m_srb.get());
    pipeline->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
    if (!pipeline->create()) {
        qCWarning(lcMeter) << "PaintedTextureWidget: textured pipeline failed";
        dropGpuResources();
        return;
    }
    m_pipeline = std::move(pipeline);

    auto* batch = r->nextResourceUpdateBatch();
    batch->uploadStaticBuffer(m_quadVbo.get(), kQuadData);
    cb->resourceUpdate(batch);
    m_rhiUsed = r;
    m_stale = true;
}

void PaintedTextureWidget::render(QRhiCommandBuffer* cb)
{
    QRhi* r = rhi();
    if (!m_pipeline || r == nullptr || r != m_rhiUsed) {
        return;
    }
    const QSize px = renderTarget()->pixelSize();
    if (px.isEmpty() || width() <= 0 || height() <= 0) {
        return;
    }

    auto* batch = r->nextResourceUpdateBatch();
    if (m_texture->pixelSize() != px) {
        m_texture->setPixelSize(px);
        m_texture->create();
        bindTexture();
        m_stale = true;
    }
    const bool readableText = WorkspacePreview::enabled();
    if (m_readableText != readableText) {
        m_readableText = readableText;
        m_stale = true;
    }
    if (m_stale) {
        // Cleared first: a paintContent that animates asks again.
        m_stale = false;
        rebuildImage(px, devicePixelRatioF());
        batch->uploadTexture(m_texture.get(),
                             m_image.convertToFormat(QImage::Format_RGBA8888_Premultiplied));
    }

    cb->beginPass(renderTarget(), palette().color(QPalette::Window), {1.0f, 0}, batch);
    cb->setGraphicsPipeline(m_pipeline.get());
    cb->setShaderResources(m_srb.get());
    cb->setViewport(QRhiViewport(0, 0, static_cast<float>(px.width()), static_cast<float>(px.height())));
    const QRhiCommandBuffer::VertexInput vbuf(m_quadVbo.get(), 0);
    cb->setVertexInput(0, 1, &vbuf);
    cb->draw(4);
    cb->endPass();
}

void PaintedTextureWidget::trackCleanupOwner(QRhi* current)
{
    // Qt 6.11.0 qwidget.cpp:10834-10838 can omit WindowAboutToChangeInternal
    // when an ancestor moves. QRhiWidgetPrivate::ensureRhi registers the
    // widget on the new backing store without removing it from the old one
    // (qrhiwidget.cpp:501-534, also Qt 6.8.3:487-520). If the applet dies
    // first, a deferred floating window close then calls a destroyed bar.
    // Track the owner independently of pipeline creation and device loss.
    if (m_cleanupOwner == current) {
        return;
    }
    if (m_cleanupOwner) {
        m_cleanupOwner->removeCleanupCallback(static_cast<QRhiWidget*>(this));
        m_cleanupOwner->removeCleanupCallback(&m_cleanupOwner);
    }
    m_cleanupOwner = current;
    if (current) {
        current->addCleanupCallback(&m_cleanupOwner, [this](QRhi*) {
            m_cleanupOwner = nullptr;
        });
    }
}

void PaintedTextureWidget::watchOutgoingRhi(QRhi* outgoing)
{
    // Qt 6.8.3 and 6.11 qrhiwidget.cpp, QRhiWidget::event
    // (WindowAboutToChangeInternal): the cleanup callback goes, d->rhi stays
    // ("must _not_ null out d->rhi here"), and ~QRhiWidget calls
    // d->rhi->removeCleanupCallback(this). A widget moved to another window
    // that is destroyed before it draws there (an applet docked back from a
    // floating container that then closes) keeps a pointer to a destroyed
    // QRhi, and its destructor crashes in removeCleanupCallback (Linux CI,
    // tst_container_meter_native). Our own callback on the outgoing QRhi
    // clears the pointer when that QRhi goes first, as Qt's own callback
    // does before the window change; a widget that drew in its new window
    // already holds the new QRhi and is left alone. NereusSDR-original.
    unwatchOutgoingRhi();
    if (outgoing == nullptr || outgoing != rhi()) {
        return;
    }
    m_outgoingRhi = outgoing;
    outgoing->addCleanupCallback(&m_outgoingRhi, [this](QRhi* dying) {
        auto* d = static_cast<QRhiWidgetPrivate*>(QWidgetPrivate::get(this));
        if (d->rhi == dying) {
            d->rhi = nullptr;
        }
        m_outgoingRhi = nullptr;
    });
}

void PaintedTextureWidget::unwatchOutgoingRhi()
{
    if (m_outgoingRhi != nullptr) {
        m_outgoingRhi->removeCleanupCallback(&m_outgoingRhi);
        m_outgoingRhi = nullptr;
    }
}

void PaintedTextureWidget::releaseResources()
{
    dropGpuResources();
}

void PaintedTextureWidget::dropGpuResources()
{
    m_pipeline.reset();
    m_srb.reset();
    m_texture.reset();
    m_sampler.reset();
    m_quadVbo.reset();
    m_rhiUsed = nullptr;
    // A new texture starts empty.
    m_stale = true;
}

void PaintedTextureWidget::rebuildImage(const QSize& px, qreal dpr)
{
    const QWidget* top = window();
    const BackdropKey key{px, dpr, top != this ? mapTo(top, QPoint(0, 0)) : QPoint(), top};
    if (m_backdropStale || !(key == m_backdropKey) || m_backdrop.isNull()) {
        // The backing store's format, so text is drawn as it was there (an
        // RGBA8888 image loses the subpixel text a raster window draws).
        m_backdrop = QImage(px, QImage::Format_ARGB32_Premultiplied);
        m_backdrop.setDevicePixelRatio(dpr);
        paintBackdrop(m_backdrop);
        m_backdropKey = key;
        m_backdropStale = false;
    }
    m_image = m_backdrop.copy();
    m_image.setDevicePixelRatio(dpr);
    ++m_contentPaints;
    paintContentInto(m_image);
}

// What the window shows under the widget: each ancestor's own background
// and drawing over the widget's rectangle, from the window down to the
// parent, without their children (siblings sit beside the widget in a
// layout, not under it).
void PaintedTextureWidget::paintBackdrop(QImage& img) const
{
    img.fill(palette().color(QPalette::Window));
    QList<QWidget*> chain;
    for (QWidget* a = parentWidget(); a != nullptr; a = a->parentWidget()) {
        chain.prepend(a);
        if (a->isWindow()) {
            break;
        }
    }
    for (int i = 0; i < chain.size(); ++i) {
        QWidget* a = chain.at(i);
        const QRect under(mapTo(a, QPoint(0, 0)), size());
        // The window fills its background however it is set up, as it
        // does on the screen; a widget inside it only where it fills its
        // own (autoFillBackground, a style sheet).
        const QWidget::RenderFlags flags = (i == 0) ? QWidget::DrawWindowBackground
                                                    : QWidget::RenderFlags();
        a->render(&img, QPoint(0, 0), QRegion(under), flags);
    }
}

#endif // NEREUS_METER_GPU

} // namespace NereusSDR
