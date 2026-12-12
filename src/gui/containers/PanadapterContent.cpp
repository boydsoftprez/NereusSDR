// =================================================================
// src/gui/containers/PanadapterContent.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See PanadapterContent.h.
// =================================================================
// Modification history (NereusSDR):
//   2026-12-04 - Pan container plan phase 1. Written for NereusSDR by
//                 J.J. Boyd (KG4VCF), with AI-assisted implementation via
//                 Anthropic Claude Code.
//   2026-12-04 - The pan fills the container's height in a vertical stack
//                 (containerStackFill). Bench report: it kept a fixed
//                 height. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-04 - A hidden slot sends its pan home after kReturnDelayMs and
//                 takes it back when shown. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-12-06 - The slot is zoomExempt: container zoom squeezed the overlay
//                 panel's buttons together. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
// =================================================================

#include "gui/containers/PanadapterContent.h"

#include "gui/PanadapterStack.h"
#include "gui/StyleConstants.h"
#include "gui/containers/ContainerContentRegistry.h"

#include <QEvent>
#include <QHideEvent>
#include <QLabel>
#include <QTimer>
#include <QVBoxLayout>

namespace NereusSDR {

namespace PanadapterContent {

QString displayName(const QString& panId)
{
    static const QString prefix = QStringLiteral("pan-");
    if (panId.startsWith(prefix)) {
        bool ok = false;
        const int index = panId.mid(prefix.size()).toInt(&ok);
        if (ok && index >= 0) {
            return QObject::tr("Panadapter %1").arg(index + 1);
        }
    }
    return QObject::tr("Panadapter %1").arg(panId);
}

namespace {

QString panIdOf(const ContentEntry& entry)
{
    const QString id = entry.config.value(QLatin1String(kPanIdKey)).toString();
    return id.isEmpty() ? QStringLiteral("pan-0") : id;
}

QVector<ContentProperty> properties()
{
    ContentProperty pan;
    pan.key = QLatin1String(kPanIdKey);
    pan.label = QObject::tr("Pan");
    pan.kind = ContentProperty::Kind::Choice;
    pan.defaultValue = QStringLiteral("pan-0");
    for (int i = 0; i < kMaxPans; ++i) {
        const QString id = QStringLiteral("pan-%1").arg(i);
        pan.choices.append({displayName(id), id, true, {}});
    }
    return {pan};
}

} // namespace

void registerContent(ContainerContentRegistry& registry, PanadapterStack* stack)
{
    const QPointer<PanadapterStack> guarded(stack);
    registry.registerWidgetFactory(
        QLatin1String(kTypeId),
        {QLatin1String(kTypeId), QObject::tr("Panadapter"), false, stack != nullptr,
         stack ? QString() : QObject::tr("There is no panadapter in this session"),
         ContentGroup::Panels},
        [guarded](const ContentEntry& entry, QWidget* parent, ContentRenderMode mode) -> QWidget* {
            // Previews and validation never borrow: a preview tile must not
            // take the live pan out of the console.
            PanadapterStack* live = mode == ContentRenderMode::Live ? guarded.data() : nullptr;
            return new PanadapterSlot(live, panIdOf(entry), parent);
        },
        properties());
    registry.setNewEntryCanvasSize(QLatin1String(kTypeId),
                                   [](const ContentEntry&) { return QSize(640, 360); });
}

} // namespace PanadapterContent

PanadapterSlot::PanadapterSlot(PanadapterStack* stack, const QString& panId, QWidget* parent)
    : QWidget(parent)
    , m_stack(stack)
    , m_panId(panId)
{
    setObjectName(QStringLiteral("PanadapterSlot"));
    // In a vertical stack the pan takes the height the other rows leave, so
    // it grows and shrinks with the container (ContainerContentHost
    // stackFills). Without it the row kept the applet's size hint whatever
    // the container's height.
    setProperty("containerStackFill", true);
    // Container zoom leaves the pan as built, as it leaves meter runs: the
    // spectrum paints itself, and the overlay panel places its fixed-size
    // buttons by hand at unzoomed steps, so zoomed buttons overlapped (bench
    // report 2026-12-06: +RX..ATT squeezed together at zoom 1.306).
    setProperty("zoomExempt", true);
    setMinimumSize(160, 90);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor(Style::kAppBg));
    setPalette(pal);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_placeholder = new QLabel(this);
    m_placeholder->setAlignment(Qt::AlignCenter);
    m_placeholder->setWordWrap(true);
    m_placeholder->setStyleSheet(
        QStringLiteral("QLabel { color: %1; background: transparent; }").arg(Style::kTextSecondary));
    layout->addWidget(m_placeholder);

    if (m_stack) {
        m_returnTimer = new QTimer(this);
        m_returnTimer->setSingleShot(true);
        m_returnTimer->setInterval(kReturnDelayMs);
        connect(m_returnTimer, &QTimer::timeout, this, [this] {
            // Still hidden: the container was closed, not moved.
            if (!isVisible()) { giveBack(); }
        });
        // Queued: the stack emits from inside its own layout rebuilds, and a
        // borrow from there would re-enter rebuildSplitters.
        connect(m_stack, &PanadapterStack::lendingChanged, this, [this] {
            refreshPlaceholder();
            if (!holdsPan()) { tryBorrow(); }
        }, Qt::QueuedConnection);
        watchAncestors();
    }
    refreshPlaceholder();
}

PanadapterSlot::~PanadapterSlot()
{
    // Still a whole QWidget here, layout included: the applet leaves before
    // ~QWidget would delete it as a child.
    giveBack();
}

bool PanadapterSlot::holdsPan() const
{
    return m_stack && m_stack->borrowerOf(m_panId) == this;
}

QString PanadapterSlot::placeholderText() const
{
    return holdsPan() ? QString() : m_placeholder->text();
}

void PanadapterSlot::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (m_returnTimer) { m_returnTimer->stop(); }
    tryBorrow();
}

void PanadapterSlot::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    // A spontaneous hide is the window system's (a minimize); the pan stays.
    if (!event->spontaneous() && m_returnTimer && holdsPan()) {
        m_returnTimer->start();
    }
}

bool PanadapterSlot::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
    case QEvent::ParentAboutToChange:
        // Before the move, while the spectrum still has the window that owns
        // its GPU surface: the stack releases it there.
        giveBack();
        break;
    case QEvent::ParentChange: {
        watchAncestors();
        const QPointer<PanadapterSlot> self(this);
        QTimer::singleShot(0, this, [self] {
            if (self) { self->tryBorrow(); }
        });
        break;
    }
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

void PanadapterSlot::tryBorrow()
{
    if (!m_stack || holdsPan() || !isVisible()) { return; }
    m_stack->lendPanadapter(m_panId, this);
    refreshPlaceholder();
}

void PanadapterSlot::giveBack()
{
    if (holdsPan()) {
        m_stack->reclaimPanadapter(m_panId, this);
    }
    if (m_placeholder) { refreshPlaceholder(); }
}

// Every widget from this one up to its window: a reparent of any of them can
// change the window the pan lives in.
void PanadapterSlot::watchAncestors()
{
    for (const QPointer<QWidget>& w : std::as_const(m_watched)) {
        if (w) { w->removeEventFilter(this); }
    }
    m_watched.clear();
    if (!m_stack) { return; }
    for (QWidget* w = this; w; w = w->parentWidget()) {
        w->installEventFilter(this);
        m_watched.append(w);
        if (w->isWindow()) { break; }
    }
}

void PanadapterSlot::refreshPlaceholder()
{
    const bool holding = holdsPan();
    QString text;
    if (!holding) {
        const QString name = PanadapterContent::displayName(m_panId);
        if (!m_stack) {
            text = name;
        } else if (!m_stack->panadapter(m_panId)) {
            text = tr("%1 is not open").arg(name);
        } else if (m_stack->isLent(m_panId)) {
            text = tr("%1 is shown in another container").arg(name);
        } else {
            text = name;
        }
    }
    m_placeholder->setText(text);
    m_placeholder->setVisible(!holding);
}

} // namespace NereusSDR
