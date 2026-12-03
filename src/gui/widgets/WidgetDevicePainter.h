// =================================================================
// src/gui/widgets/WidgetDevicePainter.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original.
//
// WidgetDevicePainter: draws into a QImage with a QPainter that Qt treats
// as painting a widget, so text comes out as it does on the window.
//
// Qt's raster engine picks the text antialiasing from the device a painter
// was begun on. With FreeType (Linux), a painter on a widget draws glyphs
// in the font engine's own format, subpixel (LCD) where fontconfig asks
// for it, and a painter begun on a QImage always draws grayscale glyphs
// (QRasterPaintEngine::drawCachedGlyphs, Qt 6.8: "painter()->device()->
// devType() == QInternal::Widget ? Format_None : Format_A8"). A widget's
// drawing moved from paintEvent into an image (a GPU texture, the spectrum
// pass's level bar) therefore lost its subpixel text on Linux: the CI
// pixel tests saw it as text pixels off by up to 28 per channel. DirectWrite
// (Windows) and CoreText (macOS) pick the format from the image instead, so
// there both ways already drew the same glyphs.
//
// paint() renders a hidden, parentless stand-in widget of the image's
// logical size into the image (QWidget::render, which paints a widget into
// any device), and the stand-in's paintEvent runs the caller's drawing on
// its own QPainter. The image is not cleared: the drawing lands over what
// it holds, as QPainter on the image would. The stand-in has no parent so
// that rendering it lays out no window and no event filter on the
// caller's window sees its paint event.
//
// Modification history (NereusSDR):
//   2026-12-02 - Written for PaintedTextureWidget and the VFO flag's level
//                 bar picture (Linux CI pixel failures on PR 823). J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================
#pragma once

#include <QImage>
#include <QPaintEvent>
#include <QPainter>
#include <QPoint>
#include <QRegion>
#include <QSize>
#include <QWidget>

#include <functional>

namespace NereusSDR {

class WidgetDevicePainter : public QWidget {
public:
    using Drawing = std::function<void(QPainter&)>;

    WidgetDevicePainter()
    {
        // No background of its own (a style sheet that styles every QWidget
        // would otherwise fill it over the image).
        setAttribute(Qt::WA_NoSystemBackground);
        setAttribute(Qt::WA_DontShowOnScreen);
    }

    /// Runs `drawing` on a painter over `img`, in logical coordinates of
    /// size `logical` at the image's device pixel ratio. The painter starts
    /// as QPainter on a fresh widget; `drawing` sets the pen, font and the
    /// rest it needs.
    void paint(QImage& img, const QSize& logical, const Drawing& drawing)
    {
        if (size() != logical) {
            resize(logical);
        }
        m_drawing = &drawing;
        render(&img, QPoint(), QRegion(), QWidget::RenderFlags());
        m_drawing = nullptr;
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        if (m_drawing == nullptr) {
            return;
        }
        QPainter p(this);
        (*m_drawing)(p);
    }

private:
    const Drawing* m_drawing{nullptr};
};

} // namespace NereusSDR
