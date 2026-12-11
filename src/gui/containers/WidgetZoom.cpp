// =================================================================
// src/gui/containers/WidgetZoom.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See WidgetZoom.h.
// =================================================================
// Modification history (NereusSDR):
//   2026-12-05 - Written for NereusSDR by J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-12-05 - Unzoomed fonts and layout spacing are recorded once and
//                 never re-read; a size an applet sets while zoomed is taken
//                 back to the unzoomed scale. Bench report: a corner drag
//                 zoomed slowly, then ran away (fonts at 900x after twenty
//                 moves). J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-10 - The watcher queues one re-check per widget at a time:
//                 every font or style change queued its own, and each
//                 re-check's changes queued more. A switch to a zoomed
//                 canvas workspace ran 7,400 re-checks and 40,000 font
//                 changes (2.5 s). Brian Sutton (W4KZO), AI-assisted via
//                 Claude Code / Opus 5.5.
// =================================================================

#include "gui/containers/WidgetZoom.h"

#include <QChildEvent>
#include <QCoreApplication>
#include <QEvent>
#include <QFont>
#include <QLayout>
#include <QPointer>
#include <QRect>
#include <QRegularExpression>
#include <QTimer>
#include <QVariant>
#include <QWidget>

#include <algorithm>
#include <cmath>

namespace NereusSDR::WidgetZoom {

namespace {

// Dynamic properties, on the widget (or its layout) itself, so the record
// travels with it: a borrowed applet carries its unzoomed values back.
constexpr const char* kZoom = "_wzZoom";
constexpr const char* kBusy = "_wzBusy";
constexpr const char* kBaseSheet = "_wzBaseSheet";
constexpr const char* kAppliedSheet = "_wzAppliedSheet";
constexpr const char* kBaseFont = "_wzBaseFont";
constexpr const char* kBaseFontExplicit = "_wzBaseFontExplicit";
constexpr const char* kAppliedFont = "_wzAppliedFont";
constexpr const char* kBaseMin = "_wzBaseMin";
constexpr const char* kBaseMax = "_wzBaseMax";
constexpr const char* kAppliedMin = "_wzAppliedMin";
constexpr const char* kAppliedMax = "_wzAppliedMax";
constexpr const char* kBaseMargins = "_wzBaseMargins";
constexpr const char* kBaseSpacing = "_wzBaseSpacing";
constexpr const char* kAppliedMargins = "_wzAppliedMargins";
constexpr const char* kAppliedSpacing = "_wzAppliedSpacing";
constexpr const char* kExempt = "zoomExempt";
constexpr const char* kWatched = "_wzWatched";
// A re-check is queued for the widget and has not run yet.
constexpr const char* kRecheckQueued = "_wzRecheckQueued";

bool isOne(double zoom) { return std::abs(zoom - 1.0) < 1e-6; }

int scaled(int value, double zoom)
{
    if (value <= 0) { return value; }
    return std::max(1, int(std::lround(value * zoom)));
}

int scaledLimit(int value, double zoom)
{
    // QWIDGETSIZE_MAX means "no limit": it stays that.
    return value >= QWIDGETSIZE_MAX ? value : std::min(QWIDGETSIZE_MAX, scaled(value, zoom));
}

QFont scaledFont(QFont font, double zoom)
{
    if (font.pixelSize() > 0) {
        font.setPixelSize(scaled(font.pixelSize(), zoom));
    } else if (font.pointSizeF() > 0) {
        font.setPointSizeF(font.pointSizeF() * zoom);
    }
    return font;
}

bool exempt(const QWidget* widget, const QWidget* root)
{
    for (const QWidget* w = widget; w; w = w->parentWidget()) {
        if (w->property(kExempt).toBool()) { return true; }
        if (w == root) { break; }
    }
    return false;
}

void zoomOne(QWidget* w, double zoom, bool isRoot);

// Keeps a zoomed widget zoomed: a style sheet or font its own code sets
// later is taken as its new unzoomed value, and a child added later is
// zoomed as it arrives. Queued, never inside the event: setting a style
// sheet from StyleChange would recurse.
class Watcher : public QObject {
public:
    static Watcher& instance()
    {
        static Watcher* watcher = [] {
            auto* w = new Watcher;
            w->moveToThread(QCoreApplication::instance()->thread());
            return w;
        }();
        return *watcher;
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        auto* widget = qobject_cast<QWidget*>(watched);
        if (!widget || widget->property(kBusy).toBool()) {
            return QObject::eventFilter(watched, event);
        }
        const double zoom = zoomOf(widget);
        switch (event->type()) {
        // A style sheet the widget's own code sets reaches us as a font or
        // style change. Either only triggers a re-check: fonts themselves
        // are never re-read (zoomFont), so an inherited font change cannot
        // compound the zoom (bench report 2026-12-05: fonts at 900x after
        // twenty mouse moves).
        case QEvent::StyleChange:
        case QEvent::FontChange:
            // One queued re-check covers every change before it runs: it
            // reads the widget as it is then.
            if (!isOne(zoom) && !widget->property(kRecheckQueued).toBool()) {
                widget->setProperty(kRecheckQueued, true);
                const QPointer<QWidget> guarded(widget);
                QTimer::singleShot(0, widget, [guarded] {
                    if (!guarded) { return; }
                    guarded->setProperty(kRecheckQueued, false);
                    zoomOne(guarded, zoomOf(guarded), false);
                });
            }
            break;
        case QEvent::ChildAdded:
            if (auto* child = qobject_cast<QWidget*>(static_cast<QChildEvent*>(event)->child());
                child && !isOne(zoom)) {
                const QPointer<QWidget> guarded(child);
                const QPointer<QWidget> parent(widget);
                QTimer::singleShot(0, widget, [guarded, parent] {
                    if (!guarded || !parent || guarded->parentWidget() != parent
                        || exempt(guarded, nullptr)) { return; }
                    const double z = zoomOf(parent);
                    zoomOne(guarded, z, false);
                    for (QWidget* w : guarded->findChildren<QWidget*>()) {
                        if (!exempt(w, guarded)) { zoomOne(w, z, false); }
                    }
                });
            }
            break;
        default:
            break;
        }
        return QObject::eventFilter(watched, event);
    }
};

QList<QRegularExpressionMatch> pxMatches(const QString& sheet)
{
    static const QRegularExpression px(QStringLiteral("(\\d+(?:\\.\\d+)?)px"));
    QList<QRegularExpressionMatch> out;
    for (auto it = px.globalMatch(sheet); it.hasNext();) { out.append(it.next()); }
    return out;
}

// The unzoomed form of a sheet the widget's own code set while zoomed. Code
// that edits the sheet it finds (a colour swapped into the current text)
// carries our zoomed px values over: each px value equal to the one at the
// same place in the sheet we applied is taken back to the unzoomed value
// there. A value that differs is the code's own, written unzoomed, and is
// kept. Without this, every such edit zoomed the zoomed values again
// (bench report 2026-12-05: a TX label at font-size 130px from 11px).
QString unzoomedSheet(const QString& set, const QString& applied, const QString& base)
{
    const auto setPx = pxMatches(set);
    const auto appliedPx = pxMatches(applied);
    const auto basePx = pxMatches(base);
    if (appliedPx.size() != basePx.size()) { return set; }
    QString out;
    qsizetype last = 0;
    for (int i = 0; i < setPx.size(); ++i) {
        const auto& m = setPx.at(i);
        out += set.mid(last, m.capturedStart() - last);
        if (i < appliedPx.size() && m.captured(1) == appliedPx.at(i).captured(1)) {
            out += basePx.at(i).captured(0);
        } else {
            out += m.captured(0);
        }
        last = m.capturedEnd();
    }
    out += set.mid(last);
    return out;
}

void zoomSheet(QWidget* w, double zoom)
{
    const QString current = w->styleSheet();
    const QVariant applied = w->property(kAppliedSheet);
    if (!applied.isValid()) {
        w->setProperty(kBaseSheet, current);
    } else if (current != applied.toString()) {
        // The widget's own code set a new sheet since.
        w->setProperty(kBaseSheet, unzoomedSheet(current, applied.toString(),
                                                 w->property(kBaseSheet).toString()));
    }
    const QString base = w->property(kBaseSheet).toString();
    const QString want = isOne(zoom) ? base : scaledStyleSheet(base, zoom);
    if (want != current) {
        w->setStyleSheet(want);
    }
    w->setProperty(kAppliedSheet, want);
}

void zoomFont(QWidget* w, double zoom, bool isRoot)
{
    // The unzoomed font is recorded once, the first time the widget is
    // zoomed, and never read back from the widget: what it shows later is
    // a zoomed or inherited font, and re-basing on it compounds the zoom.
    if (!w->property(kAppliedFont).isValid()) {
        // Only a font set on the widget is ours to scale -- except the root,
        // whose font every child without one of its own inherits.
        const bool explicitFont = w->testAttribute(Qt::WA_SetFont);
        w->setProperty(kAppliedFont, true);
        if (!explicitFont && !isRoot) {
            return;
        }
        w->setProperty(kBaseFont, w->font());
        w->setProperty(kBaseFontExplicit, explicitFont);
    }
    if (!w->property(kBaseFont).isValid()) {
        return;
    }
    const QFont base = w->property(kBaseFont).value<QFont>();
    if (isOne(zoom)) {
        // Back to what it was: a root that inherited its font inherits again.
        w->setFont(w->property(kBaseFontExplicit).toBool() ? base : QFont());
    } else {
        w->setFont(scaledFont(base, zoom));
    }
}

void zoomSizes(QWidget* w, double zoom)
{
    const QSize min = w->minimumSize();
    const QSize max = w->maximumSize();
    const QVariant appliedMin = w->property(kAppliedMin);
    if (!appliedMin.isValid()) {
        w->setProperty(kBaseMin, min);
        w->setProperty(kBaseMax, max);
    } else if (min != appliedMin.toSize() || max != w->property(kAppliedMax).toSize()) {
        // The widget's own code set a size while zoomed -- most often from
        // its (zoomed) font. Taken back to the unzoomed scale, so the next
        // zoom cannot multiply it again; a size it set from a fixed number
        // then shows at that number, never larger.
        const double was = zoomOf(w);
        const auto unzoom = [was](int v) {
            return v <= 0 || v >= QWIDGETSIZE_MAX ? v : std::max(1, int(std::lround(v / was)));
        };
        w->setProperty(kBaseMin, QSize(unzoom(min.width()), unzoom(min.height())));
        w->setProperty(kBaseMax, QSize(unzoom(max.width()), unzoom(max.height())));
    }
    const QSize baseMin = w->property(kBaseMin).toSize();
    const QSize baseMax = w->property(kBaseMax).toSize();
    const QSize wantMin(scaled(baseMin.width(), zoom), scaled(baseMin.height(), zoom));
    QSize wantMax(scaledLimit(baseMax.width(), zoom), scaledLimit(baseMax.height(), zoom));
    wantMax = wantMax.expandedTo(wantMin);
    if (wantMin != min) { w->setMinimumSize(wantMin); }
    if (wantMax != max) { w->setMaximumSize(wantMax); }
    w->setProperty(kAppliedMin, w->minimumSize());
    w->setProperty(kAppliedMax, w->maximumSize());
}

void zoomLayout(QWidget* w, double zoom)
{
    QLayout* layout = w->layout();
    if (!layout) { return; }
    const QMargins margins = layout->contentsMargins();
    const int spacing = layout->spacing();
    // Margins kept as a QRect (left, top, right, bottom).
    const auto pack = [](const QMargins& m) { return QRect(m.left(), m.top(), m.right(), m.bottom()); };
    const QVariant appliedMargins = layout->property(kAppliedMargins);
    if (!appliedMargins.isValid()) {
        layout->setProperty(kBaseMargins, pack(margins));
        layout->setProperty(kBaseSpacing, spacing);
    }
    const QRect packed = layout->property(kBaseMargins).toRect();
    const QMargins base(packed.x(), packed.y(), packed.width(), packed.height());
    const int baseSpacing = layout->property(kBaseSpacing).toInt();
    const QMargins want(scaled(base.left(), zoom), scaled(base.top(), zoom),
                        scaled(base.right(), zoom), scaled(base.bottom(), zoom));
    if (want != margins) { layout->setContentsMargins(want); }
    // -1 is the style's default spacing: left to the style.
    if (baseSpacing >= 0 && scaled(baseSpacing, zoom) != spacing) {
        layout->setSpacing(scaled(baseSpacing, zoom));
    }
    layout->setProperty(kAppliedMargins, pack(layout->contentsMargins()));
    layout->setProperty(kAppliedSpacing, layout->spacing());
}

void zoomOne(QWidget* w, double zoom, bool isRoot)
{
    if (!w || w->property(kBusy).toBool()) { return; }
    w->setProperty(kBusy, true);
    zoomSheet(w, zoom);
    zoomFont(w, zoom, isRoot);
    if (!isRoot) {
        zoomSizes(w, zoom);   // reads the zoom it had (zoomOf) before this one
    }
    zoomLayout(w, zoom);
    w->setProperty(kZoom, zoom);
    if (!w->property(kWatched).toBool()) {
        w->installEventFilter(&Watcher::instance());
        w->setProperty(kWatched, true);
    }
    w->setProperty(kBusy, false);
}

} // namespace

QString scaledStyleSheet(const QString& sheet, double zoom)
{
    static const QRegularExpression px(QStringLiteral("(\\d+(?:\\.\\d+)?)px"));
    QString out;
    out.reserve(sheet.size());
    qsizetype last = 0;
    for (auto it = px.globalMatch(sheet); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        out += sheet.mid(last, m.capturedStart() - last);
        const double value = m.captured(1).toDouble();
        const long rounded = value <= 0.0 ? 0 : std::max(1L, std::lround(value * zoom));
        out += QString::number(rounded) + QStringLiteral("px");
        last = m.capturedEnd();
    }
    out += sheet.mid(last);
    return out;
}

double zoomOf(const QWidget* widget)
{
    const QVariant zoom = widget ? widget->property(kZoom) : QVariant();
    return zoom.isValid() ? zoom.toDouble() : 1.0;
}

void apply(QWidget* root, double zoom)
{
    if (!root) { return; }
    zoom = std::clamp(zoom, kMinimum, kMaximum);
    // Nothing to put back on a tree that was never zoomed.
    if (isOne(zoom) && !root->property(kZoom).isValid()) { return; }
    zoomOne(root, zoom, true);
    for (QWidget* w : root->findChildren<QWidget*>()) {
        if (!exempt(w, root)) {
            zoomOne(w, zoom, false);
        }
    }
}

} // namespace NereusSDR::WidgetZoom
