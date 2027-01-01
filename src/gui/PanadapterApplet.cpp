// no-port-check: AetherSDR-derived NereusSDR file. Per-pan container
// (SpectrumWidget host, slice association) is adapted structurally from
// AetherSDR src/gui/PanadapterApplet.{h,cpp} [@0cd4559]. Registered in
// docs/attribution/aethersdr-reconciliation.md.

// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// src/gui/PanadapterApplet.cpp  (NereusSDR)
// =================================================================
//
// Ported (structurally) from AetherSDR src/gui/PanadapterApplet.{h,cpp}
// [@0cd4559].
//   Copyright (C) 2024-2026  Jeremy (KK7GWY) / AetherSDR contributors
//       per https://github.com/ten9876/AetherSDR (GPLv3; see LICENSE
//       and About dialog for the live contributor list)
//
// See PanadapterApplet.h for full Modification history (NereusSDR).
// =================================================================

#include "gui/PanadapterApplet.h"
#include "gui/SpectrumWidget.h"
#include "gui/ImdMeasurementPanel.h"
#include "gui/NativeOverlay.h"
#include "gui/StyleConstants.h"
#include "gui/widgets/SpectrumStatusOverlay.h"
#include "models/SliceModel.h"
#include "core/AppSettings.h"

#include <QAction>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QDebug>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QLabel>
#include <QMenu>
#include <QPointer>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QShowEvent>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>
#include <algorithm>

namespace NereusSDR {

void orderIntelDetachedWindow(QWidget* window, QWidget* host, bool restack);
#if defined(Q_OS_MACOS) && defined(Q_PROCESSOR_X86_64)
void releaseIntelTopLevelRhiFlushIfIdle(QWidget* top);
#endif

namespace {

// Tool, not a child QWindow. Qt creates a Qt::Tool as a transient top-level
// and clears any QWindow parent. Reparenting that window afterwards rebuilds
// its platform window, which drops the Metal layer. Qt also puts a tool
// window at the floating level, above other applications. orderIntelDetachedWindow
// lowers that level and attaches the existing NSWindow to its host once.
// A later click must not reorder it: that is what flashes the placeholder.
constexpr Qt::WindowFlags kDetachedSpectrumFlags =
    Qt::Tool | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint
    | Qt::WindowDoesNotAcceptFocus;

void placeDetachedWindow(QWidget* window, const QPoint& globalTopLeft, const QSize& size)
{
    if (!window || size.isEmpty()) {
        return;
    }
    const QRect next(globalTopLeft, size);
    if (window->geometry() != next) {
        window->setGeometry(next);
    }
}

} // namespace

PanadapterApplet::PanadapterApplet(const QString& panId, QWidget* parent)
    : QWidget(parent)
    , m_panId(panId)
    , m_spectrum(new SpectrumWidget(this))
{
    // The approved narrow pan reflows ordinary measurement widgets at 320 logical px.
    m_spectrum->setMinimumWidth(320);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    buildFloatTitleBar();          // hidden until setFloatingState(true)
    layout->addWidget(m_floatTitleBar);
    m_imdRail = new ImdMeasurementPanel(this);
    m_imdInspector = new ImdMeasurementPanel(this);
    m_imdInspector->setPresentation(ImdMeasurementPanel::Presentation::Inspector);
    layout->addWidget(m_imdRail);
    m_imdBodyLayout = new QBoxLayout(QBoxLayout::LeftToRight);
    m_imdBodyLayout->setContentsMargins(0, 0, 0, 0);
    m_imdBodyLayout->setSpacing(0);
    m_imdBodyLayout->addWidget(m_spectrum, 1);
    m_imdBodyLayout->addWidget(m_imdInspector);
    layout->addLayout(m_imdBodyLayout, 1);
    connect(m_spectrum, &SpectrumWidget::imdMeasurementChanged, this, [this](const ImdMeasurementFrame& frame) {
        m_imdRail->setFrame(frame);
        m_imdInspector->setFrame(frame);
        refreshImdPresentation();
    });
    connect(m_spectrum, &SpectrumWidget::imdPresentationChanged, this, &PanadapterApplet::refreshImdPresentation);
    for (ImdMeasurementPanel* panel : {m_imdRail, m_imdInspector}) {
        connect(panel, &ImdMeasurementPanel::productSelected, m_spectrum, &SpectrumWidget::setImdSelectedProduct);
    }
    connect(m_imdRail, &ImdMeasurementPanel::guidesVisibleChanged, m_spectrum, &SpectrumWidget::setImdGuidesVisible);
    connect(m_imdRail, &ImdMeasurementPanel::inspectorVisibleChanged, m_spectrum, &SpectrumWidget::setImdInspectorVisible);
    refreshImdPresentation();

    // Phase 3F Sub-Epic E Task 2: per-pan status overlay in top-right.
    // Positioned manually in resizeEvent so the spectrum host owns the full
    // applet area underneath. Parented to `this`, not m_spectrum, so it sits
    // above the SpectrumWidget's QRhi surface without becoming a child of it.
    m_statusOverlay = new SpectrumStatusOverlay(this);
    m_statusOverlay->raise();

    // Parity Task 18 (C8): a connected pan with no slice says why it is
    // empty. Clicks pass through to the pan underneath.
    m_noSliceHint = new QLabel(noSliceHintText(), this);
    m_noSliceHint->setAlignment(Qt::AlignCenter);
    m_noSliceHint->setWordWrap(true);
    m_noSliceHint->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_noSliceHint->setStyleSheet(
        QStringLiteral("QLabel { color: %1; background: transparent; }")
            .arg(QLatin1String(Style::kTextSecondary)));
    m_noSliceHint->hide();
    // Task 78: the empty pan's offer of a take, under the hint.
    m_takeReceiverButton = new QPushButton(QStringLiteral("Take a receiver"), this);
    m_takeReceiverButton->setObjectName(QStringLiteral("PanTakeReceiverButton"));
    m_takeReceiverButton->setToolTip(
        QStringLiteral("Ask the Core for a receiver here. It shows which receivers "
                       "other devices use, and you choose one to take."));
    m_takeReceiverButton->hide();
    connect(m_takeReceiverButton, &QPushButton::clicked, this,
            [this]() { emit addSliceRequested(m_panId); });
    // macOS, native siblings off (main.cpp): these three sit over the
    // native spectrum view, so each asks for its own native window to stay
    // above it, as Qt's default gave them.
    for (QWidget* overPan : {static_cast<QWidget*>(m_statusOverlay), static_cast<QWidget*>(m_noSliceHint),
                             static_cast<QWidget*>(m_takeReceiverButton)}) {
        stackAboveNativeViews(overPan);
    }

    // Phase 3F: clicking anywhere in this pan makes it the active pan.
    //
    // `activated` was declared with the comment "emitted on any click within
    // applet" and had no emitter, so PanadapterStack::setActivePan was only
    // ever called for the first pan created. Every consumer of activePanId()
    // was therefore pinned to pan-0 for the session -- including "Add slice on
    // active pan", which is the ONLY route that puts a slice on a pan (the
    // per-pan +RX button is still disabled, NYI). A second pan could be
    // created but never given a slice, so it showed no VFO flag, no dial
    // frequency, and no FFT subscription.
    //
    // Ported from AetherSDR PanadapterApplet.cpp:629 [@6a142807]:
    //     if (ev->type() == QEvent::MouseButtonPress)
    //         emit activated(m_panId);
    // in eventFilter rather than mousePressEvent, because the spectrum host
    // and the overlay consume presses before they ever reach this widget.
    m_spectrum->installEventFilter(this);
    m_statusOverlay->installEventFilter(this);
    installEventFilter(this);
    connect(m_spectrum, &SpectrumWidget::panContextMenuRequested, this,
            [this](const QPoint& globalPos) {
                QContextMenuEvent forwarded(QContextMenuEvent::Mouse,
                                            mapFromGlobal(globalPos), globalPos);
                contextMenuEvent(&forwarded);
            });

    connect(m_statusOverlay, &SpectrumStatusOverlay::txBadgeClicked, this,
            [this]() { emit txBadgeClicked(m_panId); });
    connect(m_statusOverlay, &SpectrumStatusOverlay::takeTransmitClicked, this,
            [this]() { emit takeTransmitRequested(m_panId); });
    connect(m_statusOverlay, &SpectrumStatusOverlay::wideBadgeClicked, this,
            [this]() { emit wideBadgeClicked(m_panId); });
    connect(m_statusOverlay, &SpectrumStatusOverlay::chainTagClicked, this,
            [this](int chainIdx) { emit chainTagClicked(m_panId, chainIdx); });
    // Task 26: the receiver flags stay on top of the corner badges.
    connect(m_spectrum, &SpectrumWidget::receiverFlagRegionChanged, this,
            &PanadapterApplet::applyStatusOverlayMask);
    connect(m_spectrum, &SpectrumWidget::roundtableInspectorCoverChanged, this,
            &PanadapterApplet::applyStatusOverlayMask);

    // Phase 3F Sub-Epic F Task 13: restore persisted extended-view
    // toggle (default true) and apply it to the embedded spectrum immediately.
    auto& s = AppSettings::instance();
    const QString stored = s.value(QStringLiteral("Pan_%1_ExtendedView").arg(m_panId),
                                   QStringLiteral("True")).toString();
    setExtendedViewEnabled(stored == QStringLiteral("True"));
}

void PanadapterApplet::refreshImdPresentation()
{
    const bool enabled = m_spectrum->imdMeasurementFrame().status != ImdStatus::Disabled;
    const bool inspector = enabled && m_spectrum->imdInspectorVisible();
    const bool narrow = width() < 680;
    const QBoxLayout::Direction direction = narrow ? QBoxLayout::TopToBottom
                                                   : QBoxLayout::LeftToRight;
    const int inspectorMin = narrow ? 0 : 296;
    const int inspectorMax = narrow ? QWIDGETSIZE_MAX : 312;
    // This runs on every remote spectrum frame. Activating the layout each
    // time dirtied the main window, and its backing-store copy then landed
    // in the middle of a waterfall row.
    const bool geometryChanged = m_imdRail->isVisible() != enabled
        || m_imdInspector->isVisible() != inspector
        || m_imdBodyLayout->direction() != direction
        || m_imdInspector->minimumWidth() != inspectorMin
        || m_imdInspector->maximumWidth() != inspectorMax;
    m_imdRail->setVisible(enabled);
    m_imdInspector->setVisible(inspector);
    m_imdBodyLayout->setDirection(direction);
    m_imdInspector->setMinimumWidth(inspectorMin);
    m_imdInspector->setMaximumWidth(inspectorMax);
    m_imdRail->setGuidesVisible(m_spectrum->imdGuidesVisible());
    m_imdRail->setInspectorVisible(m_spectrum->imdInspectorVisible());
    m_imdRail->setSelectedProduct(m_spectrum->imdSelectedProduct());
    m_imdInspector->setSelectedProduct(m_spectrum->imdSelectedProduct());
    if (m_spectrumDetached && geometryChanged) {
        if (QLayout* lay = layout()) {
            lay->activate();
        }
        syncDetachedSpectrumGeometry();
    }
}

PanadapterApplet::~PanadapterApplet()
{
    const auto hideSurface = [](QWidget* widget) {
        if (widget && widget->isWindow()) {
            widget->hide();
        }
    };
    hideSurface(m_statusOverlayWindow);
    hideSurface(m_noSliceHintWindow);
    hideSurface(m_takeReceiverButtonWindow);
    hideSurface(m_spectrum);
}

QRect PanadapterApplet::spectrumRectInApplet() const
{
    const QWidget* ref = m_spectrumHole ? m_spectrumHole : static_cast<const QWidget*>(m_spectrum);
    if (!ref) {
        return {};
    }
    return QRect(ref->mapTo(this, QPoint(0, 0)), ref->size());
}

QWidget* PanadapterApplet::ensureChipWindow(QWidget* chip, QWidget*& windowSlot, bool clickThrough)
{
    if (windowSlot) {
        return windowSlot;
    }
    Qt::WindowFlags flags = kDetachedSpectrumFlags;
    if (clickThrough) {
        flags |= Qt::WindowTransparentForInput;
    }
    auto* window = new QWidget(m_spectrum, flags);
    window->setAttribute(Qt::WA_ShowWithoutActivating, true);
    window->setAttribute(Qt::WA_QuitOnClose, false);
    window->setAttribute(Qt::WA_TranslucentBackground, true);
    window->setAttribute(Qt::WA_NoSystemBackground, true);
    window->setAutoFillBackground(false);
    window->setFocusPolicy(Qt::NoFocus);
    if (chip != m_takeReceiverButton) {
        chip->setAttribute(Qt::WA_TranslucentBackground, true);
        chip->setAttribute(Qt::WA_NoSystemBackground, true);
        chip->setAutoFillBackground(false);
    }
    chip->setParent(window);
    window->installEventFilter(this);
    windowSlot = window;
    return window;
}

void PanadapterApplet::placeChip(QWidget* chip, QWidget*& windowSlot, const QRect& appletRect,
                                 bool visible, bool clickThrough)
{
    if (!chip) {
        return;
    }
    if (!m_spectrumDetached) {
        chip->setVisible(visible);
        if (visible) {
            chip->setGeometry(appletRect);
            chip->raise();
        }
        return;
    }
    if (!visible || appletRect.isEmpty() || !m_spectrum || !m_spectrum->isVisible()) {
        chip->hide();
        if (windowSlot) {
            windowSlot->hide();
        }
        return;
    }
    QWidget* window = ensureChipWindow(chip, windowSlot, clickThrough);
    chip->setGeometry(0, 0, appletRect.width(), appletRect.height());
    chip->show();
    const bool wasHidden = !window->isVisible();
    placeDetachedWindow(window, mapToGlobal(appletRect.topLeft()), appletRect.size());
    if (wasHidden) {
        window->show();
    }
    // show() orderFronts a newly visible chip above other applications.
    orderIntelDetachedWindow(window, m_spectrum, wasHidden);
    if (chip == m_statusOverlay) {
        applyStatusOverlayMask();
    }
}

void PanadapterApplet::watchDetachedHost(QWidget* host)
{
    QWidget* top = host ? host->window() : nullptr;
    if (!top) {
        return;
    }
    if (m_spectrumHost != top) {
        if (m_spectrumHost) {
            m_spectrumHost->removeEventFilter(this);
        }
        top->installEventFilter(this);
        m_spectrumHost = top;
    }
    QWindow* hostWin = top->windowHandle();
    if (!hostWin || hostWin == m_boundHostWindow) {
        return;
    }
    if (m_boundHostWindow) {
        QObject::disconnect(m_boundHostWindow, nullptr, this, nullptr);
    }
    m_boundHostWindow = hostWin;
    connect(hostWin, &QWindow::screenChanged, this, [this](QScreen*) {
        syncDetachedSpectrumGeometry();
        if (m_spectrum) {
            m_spectrum->update();
        }
    });
    connect(hostWin, &QObject::destroyed, this, [this, hostWin] {
        if (m_boundHostWindow == hostWin) {
            m_boundHostWindow = nullptr;
        }
    });
}

void PanadapterApplet::syncDetachedSpectrumGeometry()
{
    if (!m_spectrumDetached || m_inSpectrumSync || !m_spectrum || !m_spectrumHole) {
        return;
    }
    QWidget* host = window();
    if (!host) {
        return;
    }
    m_inSpectrumSync = true;
    const bool showSurface = !m_spectrumHole->size().isEmpty()
        && m_spectrumHole->isVisible()
        && isVisible()
        && host->isVisible()
        && !host->isMinimized();
    if (!showSurface) {
        if (m_spectrum->isVisible()) {
            m_spectrum->hide();
        }
        if (m_statusOverlayWindow) {
            m_statusOverlayWindow->hide();
        }
        if (m_noSliceHintWindow) {
            m_noSliceHintWindow->hide();
        }
        if (m_takeReceiverButtonWindow) {
            m_takeReceiverButtonWindow->hide();
        }
        m_inSpectrumSync = false;
        return;
    }

    watchDetachedHost(host);
    const QPoint global = m_spectrumHole->mapToGlobal(QPoint(0, 0));
    placeDetachedWindow(m_spectrum, global, m_spectrumHole->size());
    m_spectrum->applyIntelDetachedPresentFormat();
    // show() on a widget Qt already calls visible does not order the panel
    // forward. A frameless tool window that AppKit has ordered out stays
    // unmapped, and every later present is discarded.
    const bool orderedOut = m_spectrum->isVisible()
        && !m_spectrum->testAttribute(Qt::WA_Mapped);
    bool broughtForward = false;
    if (!m_spectrum->isVisible()) {
        m_spectrum->show();
        broughtForward = true;
    } else if (orderedOut) {
        const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
        if (nowMs - m_intelRemapAtMs >= 500) {
            m_intelRemapAtMs = nowMs;
            qDebug() << "SpectrumWidget: intel surface remapped";
            // show() is a no-op while Qt still marks the widget visible.
            m_spectrum->hide();
            m_spectrum->show();
            broughtForward = true;
        }
    }
    // show() calls orderFront. Attach the waterfall to the radio so a later
    // click on the frame cannot cover it. Already attached is a no-op.
    orderIntelDetachedWindow(m_spectrum, host, broughtForward);
    repositionStatusOverlay();
    refreshNoSliceHint();
    m_inSpectrumSync = false;
}

void PanadapterApplet::ensureDetachedSpectrumShown()
{
#if defined(Q_OS_MACOS) && defined(Q_PROCESSOR_X86_64)
    syncDetachedSpectrumGeometry();
#endif
}

void PanadapterApplet::retargetDetachedSpectrum(QWidget* host)
{
    // The spectrum stays in the radio window. A separate window flashed the
    // placeholder when the frame was clicked, and attaching it as a child
    // kept unhidden containers and panels from appearing.
    Q_UNUSED(host);
    return;
#if !defined(Q_OS_MACOS) || !defined(Q_PROCESSOR_X86_64)
    Q_UNUSED(host);
#else
    if (!m_spectrum || !host || m_detachInProgress) {
        return;
    }
    QWidget* top = host->window();
    if (!top || !top->windowHandle()) {
        if (!m_detachRetryQueued && isVisible()) {
            m_detachRetryQueued = true;
            QTimer::singleShot(0, this, [this] {
                m_detachRetryQueued = false;
                if (isVisible()) {
                    retargetDetachedSpectrum(window());
                }
            });
        }
        return;
    }
    if (!m_spectrumDetached) {
        m_detachInProgress = true;
        m_spectrumHole = new QWidget(this);
        m_spectrumHole->setObjectName(QStringLiteral("SpectrumHole"));
        m_spectrumHole->setMinimumSize(m_spectrum->minimumSize());
        m_spectrumHole->setSizePolicy(m_spectrum->sizePolicy());
        m_spectrumHole->setFocusPolicy(Qt::NoFocus);
        m_spectrumHole->setAutoFillBackground(true);
        QPalette holePalette = m_spectrumHole->palette();
        holePalette.setColor(QPalette::Window, QColor(0x0f, 0x0f, 0x1a));
        m_spectrumHole->setPalette(holePalette);
        m_spectrumHole->setCursor(Qt::CrossCursor);
        m_spectrumHole->installEventFilter(this);
        if (QLayoutItem* taken = m_imdBodyLayout->replaceWidget(m_spectrum, m_spectrumHole)) {
            delete taken;
        }
        if (QLayout* lay = layout()) {
            lay->activate();
        }
        // float/dock already released the GPU while hiding this widget.
        // Sending WindowAboutToChangeInternal a second time is the crash
        // that path was written to avoid.
        if (m_spectrum->isVisible()) {
            m_spectrum->hide();
            m_spectrum->prepareForTopLevelChange();
            m_spectrum->resetGpuResources();
        }
        m_spectrum->setAttribute(Qt::WA_DontCreateNativeAncestors, true);
        m_spectrum->setWindowFlags(kDetachedSpectrumFlags);
        m_spectrum->setAttribute(Qt::WA_ShowWithoutActivating, true);
        m_spectrum->setAttribute(Qt::WA_QuitOnClose, false);
        m_spectrum->setWindowTitle(QString());
        if (!m_spectrum->windowHandle()) {
            m_spectrum->winId();
        }
        if (QWindow* existing = m_spectrum->windowHandle()) {
            existing->destroy();
        }
        // The swapchain copies this format the first time the window flushes.
        // show() does that flush, so the interval has to be in place now.
        m_spectrum->applyIntelDetachedPresentFormat();
        m_spectrum->applyNativeWindowIsolationPolicy();
        m_spectrumDetached = true;
        m_spectrum->setDetachedIntoOwnWindow(true);
        m_detachInProgress = false;
        qDebug() << "SpectrumWidget: intel surface detached" << m_spectrumHole->size();
        releaseIntelTopLevelRhiFlushIfIdle(top);
        QTimer::singleShot(0, this, [this] {
            if (m_spectrumDetached) {
                syncDetachedSpectrumGeometry();
            }
        });
        QTimer::singleShot(50, this, [this] {
            if (!m_spectrumDetached || !m_spectrum) {
                return;
            }
            syncDetachedSpectrumGeometry();
            m_spectrum->update();
        });
    }
    watchDetachedHost(top);
    syncDetachedSpectrumGeometry();
#endif
}

void PanadapterApplet::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
#if defined(Q_OS_MACOS) && defined(Q_PROCESSOR_X86_64)
    QTimer::singleShot(0, this, [this] {
        if (isVisible()) {
            retargetDetachedSpectrum(window());
        }
    });
#endif
}

void PanadapterApplet::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    if (!m_spectrumDetached) {
        return;
    }
    if (m_spectrum && m_spectrum->isVisible()) {
        m_spectrum->hide();
    }
    if (m_statusOverlayWindow) {
        m_statusOverlayWindow->hide();
    }
    if (m_noSliceHintWindow) {
        m_noSliceHintWindow->hide();
    }
    if (m_takeReceiverButtonWindow) {
        m_takeReceiverButtonWindow->hide();
    }
}

void PanadapterApplet::addSlice(int sliceIndex)
{
    m_associatedSlices.insert(sliceIndex);
    if (m_activeSliceIndex == -1) {
        setActiveSliceIndex(sliceIndex);
    }
    refreshNoSliceHint();
}

void PanadapterApplet::removeSlice(int sliceIndex)
{
    m_associatedSlices.remove(sliceIndex);
    if (m_activeSliceIndex == sliceIndex) {
        m_activeSliceIndex = m_associatedSlices.isEmpty() ? -1 : *m_associatedSlices.begin();
        emit activeSliceChanged(m_panId, m_activeSliceIndex);
    }
    refreshNoSliceHint();
}

QString PanadapterApplet::takeReceiverHintText()
{
    return QStringLiteral("Another device took the receiver this window was using. Take a "
                          "receiver to listen here again.");
}

void PanadapterApplet::setTakeReceiverOffered(bool offered)
{
    if (m_takeReceiverOffered == offered) { return; }
    m_takeReceiverOffered = offered;
    refreshNoSliceHint();
}

void PanadapterApplet::setTakeTransmitOffered(bool offered, const QString& holderName,
                                              bool holderOnAir)
{
    m_statusOverlay->setTakeTransmitOffered(offered, holderName, holderOnAir);
    // The strip is sized from its pills; place it again for the new one.
    repositionStatusOverlay();
}

QString PanadapterApplet::noSliceHintText()
{
    return QStringLiteral("No slice here. Add one with +RX.");
}

void PanadapterApplet::setNoSliceHintAllowed(bool allowed)
{
    if (m_noSliceHintAllowed == allowed) { return; }
    m_noSliceHintAllowed = allowed;
    refreshNoSliceHint();
}

QString PanadapterApplet::visibleNoSliceHint() const
{
    return m_noSliceHint && !m_noSliceHint->isHidden() ? m_noSliceHint->text() : QString();
}

void PanadapterApplet::refreshNoSliceHint()
{
    if (!m_noSliceHint) { return; }
    const bool show = m_noSliceHintAllowed && m_associatedSlices.isEmpty();
    const bool offerTake = show && m_takeReceiverOffered;
    m_noSliceHint->setText(offerTake ? takeReceiverHintText() : noSliceHintText());
    const QRect spectrumRect = spectrumRectInApplet();
    if (show) {
        // Over the whole display: the label is opaque on Windows, and what it
        // left free showed a strip of the old trace. Its words keep the margin.
        m_noSliceHint->setContentsMargins(16, 0, 16, offerTake ? 40 : 0);
        placeChip(m_noSliceHint, m_noSliceHintWindow, spectrumRect, true, true);
    } else {
        placeChip(m_noSliceHint, m_noSliceHintWindow, QRect(), false, true);
    }
    if (m_takeReceiverButton) {
        if (offerTake) {
            const QSize hint = m_takeReceiverButton->sizeHint();
            const QRect buttonRect(spectrumRect.x() + (spectrumRect.width() - hint.width()) / 2,
                                   spectrumRect.y() + spectrumRect.height() / 2 + 16,
                                   hint.width(), hint.height());
            placeChip(m_takeReceiverButton, m_takeReceiverButtonWindow, buttonRect, true, false);
        } else {
            placeChip(m_takeReceiverButton, m_takeReceiverButtonWindow, QRect(), false, false);
        }
    }
    applyStatusOverlayMask();
}

void PanadapterApplet::setActiveSliceIndex(int sliceIndex)
{
    if (m_activeSliceIndex == sliceIndex) { return; }
    m_activeSliceIndex = sliceIndex;
    // Bench-reported 2026-07-28 (Sub-Epic J): the newly-active slice's flag
    // must come to the front of THIS pan's stack -- see
    // SpectrumWidget::setFrontSliceIndex for why a plain raise() would not
    // hold. This is the single writer of m_activeSliceIndex from outside
    // (the addSlice seed path below also routes through here), so hanging
    // the z-order pin off it covers every caller, including
    // PanadapterStack::setActiveSliceOnHostingPan, without each one having
    // to remember to raise the flag itself.
    if (m_spectrum) {
        m_spectrum->setFrontSliceIndex(sliceIndex);
    }
    emit activeSliceChanged(m_panId, sliceIndex);
}

void PanadapterApplet::setCenterMhz(double mhz) { m_centerMhz = mhz; }
void PanadapterApplet::setBandwidthMhz(double bw) { m_bandwidthMhz = bw; }

// Phase 3F: any press inside this pan claims active-pan status. Watches the
// spectrum host and the overlay as well as the applet itself, because both sit
// on top of it and accept the press first.
//
// Ported from AetherSDR PanadapterApplet.cpp:628-630 [@6a142807]:
//     if (ev->type() == QEvent::MouseButtonPress)
//         emit activated(m_panId);
//     return QWidget::eventFilter(obj, ev);
//
// Observing, not intercepting: always falls through to the base implementation
// so the spectrum keeps its own click handling (tune, drag, zoom).
bool PanadapterApplet::eventFilter(QObject* obj, QEvent* ev)
{
    const bool panSurface = obj == m_spectrum || obj == m_statusOverlay
        || obj == m_noSliceHint || obj == m_takeReceiverButton
        || obj == m_spectrumHole || obj == m_statusOverlayWindow
        || obj == m_noSliceHintWindow || obj == m_takeReceiverButtonWindow;
    if ((panSurface || obj == this) && ev->type() == QEvent::MouseButtonPress) {
        emit activated(m_panId);
        if (m_spectrumDetached && m_spectrum) {
            QWidget* host = window();
            if (host) {
                orderIntelDetachedWindow(m_spectrum, host, true);
            }
            if (m_statusOverlayWindow) {
                orderIntelDetachedWindow(m_statusOverlayWindow, m_spectrum, true);
            }
            if (m_noSliceHintWindow && m_noSliceHintWindow->isVisible()) {
                orderIntelDetachedWindow(m_noSliceHintWindow, m_spectrum, true);
            }
            if (m_takeReceiverButtonWindow && m_takeReceiverButtonWindow->isVisible()) {
                orderIntelDetachedWindow(m_takeReceiverButtonWindow, m_spectrum, true);
            }
        }
    }
    if (m_spectrumDetached && ev->type() == QEvent::ContextMenu
        && panSurface && obj != m_spectrum) {
        const auto* menuEvent = static_cast<const QContextMenuEvent*>(ev);
        QContextMenuEvent forwarded(menuEvent->reason(),
                                    mapFromGlobal(menuEvent->globalPos()),
                                    menuEvent->globalPos(), menuEvent->modifiers());
        contextMenuEvent(&forwarded);
        return true;
    }
    if (m_spectrumDetached && (obj == m_spectrumHost || obj == m_spectrumHole)) {
        switch (ev->type()) {
        case QEvent::Move:
        case QEvent::Resize:
        case QEvent::Show:
        case QEvent::Hide:
        case QEvent::WindowStateChange:
            syncDetachedSpectrumGeometry();
            break;
        case QEvent::WindowActivate:
            // Repair a lost attachment. An attached waterfall is left where
            // it is; ordering it here is the frame-click flash.
            if (obj == m_spectrumHost && m_spectrum) {
                orderIntelDetachedWindow(m_spectrum, m_spectrumHost, true);
                if (m_statusOverlayWindow && m_statusOverlayWindow->isVisible()) {
                    orderIntelDetachedWindow(m_statusOverlayWindow, m_spectrum, true);
                }
                if (m_noSliceHintWindow && m_noSliceHintWindow->isVisible()) {
                    orderIntelDetachedWindow(m_noSliceHintWindow, m_spectrum, true);
                }
                if (m_takeReceiverButtonWindow && m_takeReceiverButtonWindow->isVisible()) {
                    orderIntelDetachedWindow(m_takeReceiverButtonWindow, m_spectrum, true);
                }
            }
            break;
        case QEvent::Destroy:
            if (obj == m_spectrumHost) {
                m_spectrumHost = nullptr;
            }
            break;
        default:
            break;
        }
    }
    // Task 26: the badge strip or the spectrum moved or resized, so the
    // flags' area falls elsewhere on the strip. Geometry sync moves the
    // spectrum itself and then places the strip, so it must not re-enter.
    if (!m_inSpectrumSync && (obj == m_statusOverlay || obj == m_spectrum)
        && (ev->type() == QEvent::Move || ev->type() == QEvent::Resize)) {
        if (obj == m_spectrum) { repositionStatusOverlay(); refreshNoSliceHint(); }
        applyStatusOverlayMask();
    }
    return QWidget::eventFilter(obj, ev);
}

void PanadapterApplet::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    refreshImdPresentation();
#if defined(Q_OS_MACOS) && defined(Q_PROCESSOR_X86_64)
    if (m_spectrumDetached) {
        syncDetachedSpectrumGeometry();
    } else if (isVisible()) {
        retargetDetachedSpectrum(window());
    }
#endif
    repositionStatusOverlay();
    refreshNoSliceHint();
}

QByteArrayList PanadapterApplet::statusOverlaySliceProperties()
{
    // Every SliceModel property updateStatusOverlay reads below. Keep the two
    // in step: a field painted with no entry here is a field that goes stale.
    //
    // streamIndex earns its place even though the overlay never paints it --
    // it is what the caller's chain resolution keys off, so a slice moving
    // between DDC streams changes the CH tag without touching any painted
    // property.
    //
    // sliceLetter is deliberately absent: the letter is derived from the
    // stable slice id, which cannot change for the life of the slice.
    return QByteArrayList{
        QByteArrayLiteral("frequency"),
        QByteArrayLiteral("dspMode"),
        QByteArrayLiteral("txSlice"),
        QByteArrayLiteral("diversityEnabled"),
        QByteArrayLiteral("psPaused"),
        QByteArrayLiteral("streamIndex"),
        QByteArrayLiteral("chainIndex"),
    };
}

void PanadapterApplet::updateStatusOverlay(SliceModel* slice, int chainIndex)
{
    if (!m_statusOverlay || !slice) { return; }
    // SliceModel::sliceLetter() now derives from the stable slice id, so the
    // local workaround this used to carry is gone. (It reported 'A' for every
    // slice while the letter was a stored member no one ever set.)
    m_statusOverlay->setSliceLetter(slice->sliceLetter());
    // SliceModel::frequency() returns double Hz (default 14225000.0 = 14.225 MHz).
    // Cast directly; no MHz->Hz conversion.
    m_statusOverlay->setFrequencyHz(static_cast<qint64>(slice->frequency()));
    m_statusOverlay->setMode(SliceModel::modeName(slice->dspMode()));
    // An unbound slice (chainIndex < 0) is on no chain at all. Holding the
    // last tag is honest about "unknown"; writing 0 would assert it is on
    // chain 0, which is the failure mode this parameter exists to stop.
    if (chainIndex >= 0) {
        m_statusOverlay->setChainIndex(chainIndex);
    }
    m_statusOverlay->setTxBound(slice->isTxSlice());
    m_statusOverlay->setDiversityActive(slice->diversityEnabled());
    m_statusOverlay->setPsPaused(slice->psPaused());
    // TX / DIV / PS pills all change the strip's width; re-anchor.
    repositionStatusOverlay();
}

QChar PanadapterApplet::statusSliceLetter() const
{
    return m_statusOverlay ? m_statusOverlay->sliceLetter() : QChar();
}

qint64 PanadapterApplet::statusFrequencyHz() const
{
    return m_statusOverlay ? m_statusOverlay->frequencyHz() : 0;
}

QString PanadapterApplet::statusMode() const
{
    return m_statusOverlay ? m_statusOverlay->mode() : QString();
}

int PanadapterApplet::statusChainIndex() const
{
    return m_statusOverlay ? m_statusOverlay->chainIndex() : 0;
}

void PanadapterApplet::setRemoteDisplayStatus(const PanStatusText& status)
{
    if (!m_statusOverlay) { return; }
    const QStringList before = m_statusOverlay->remoteDisplayForms();
    m_statusOverlay->setRemoteDisplayStatus(status);
    // Only the painted line moves the strip; a new explanation does not.
    if (m_statusOverlay->remoteDisplayForms() != before) {
        repositionStatusOverlay();
    }
}

QString PanadapterApplet::remoteDisplayStatus() const
{
    return m_statusOverlay ? m_statusOverlay->remoteDisplayStatus() : QString();
}

QString PanadapterApplet::remoteDisplayExplanation() const
{
    return m_statusOverlay ? m_statusOverlay->remoteDisplayExplanation() : QString();
}

QString PanadapterApplet::visibleRemoteDisplayStatus() const
{
    return m_statusOverlay ? m_statusOverlay->visibleRemoteDisplayStatus() : QString();
}

// Phase 3F: WIDE pill forwarder. Kept separate from updateStatusOverlay
// because the two have different triggers and different sources: the slice
// fields refresh when the active slice changes, whereas the bypass state is
// a property of the chain feeding this pan and changes on band crossings,
// slice add/remove, wideband toggles and Filter Policy edits -- none of
// which need be the active slice, or any slice on this pan at all.
// Right-align the status strip, clear of the dBm scale strip.
//
// Must re-run whenever a pill lights or goes dark, not only on resize.
// SpectrumStatusOverlay::paintEvent grows minimumWidth() to fit the pills it
// just drew, and setGeometry clamps a narrower request up to that minimum --
// expanding the widget RIGHTWARD from its fixed x. So a strip positioned while
// only "CH 0" was showing crept back under the dBm range arrows the moment the
// TX or WIDE pill appeared. Re-anchoring from the current hint puts the right
// edge back where it belongs.
void PanadapterApplet::repositionStatusOverlay()
{
    if (!m_statusOverlay) { return; }
    const QSize hint = m_statusOverlay->sizeHint();
    // Clear of the dBm scale strip: its range up/down arrows sit at the top of
    // that column, and the status strip accepts mouse events for its own
    // badges, so any overlap makes the arrows both hard to read and hard to
    // hit.
    const int reserved = m_spectrum ? m_spectrum->reservedRightEdgeWidth() : 0;
    const QRect spectrumRect = spectrumRectInApplet();
    const int overlayWidth = m_statusOverlay->remoteDisplayStatus().isEmpty()
        ? hint.width() : std::min(hint.width(), std::max(44, spectrumRect.width() - reserved - 16));
    const int floatingTitleBottom = m_isFloating && m_floatTitleBar ? m_floatTitleBar->height() : 0;
    const int overlayTop = std::max(spectrumRect.top(), floatingTitleBottom) + 8;
    placeChip(m_statusOverlay, m_statusOverlayWindow,
              QRect(spectrumRect.right() - overlayWidth - 7 - reserved,
                    overlayTop, overlayWidth, hint.height()),
              true, false);
}

void PanadapterApplet::applyStatusOverlayMask()
{
    if (!m_spectrum || !m_spectrum->isVisible()) { return; }
    const auto keepOff = [this](QWidget* chip, const QRegion& covered) {
        if (!chip || !chip->isVisible()) { return; }
        const QRegion over = covered.translated(-m_spectrum->mapFromGlobal(chip->mapToGlobal(QPoint(0, 0))));
        const QRegion all(chip->rect());
        if (!over.intersects(all)) {
            if (!chip->mask().isEmpty()) {
                chip->clearMask();
            }
            return;
        }
        QRegion shown = all.subtracted(over);
        if (shown.isEmpty()) {
            // An empty mask means no mask at all, so a strip wholly under the
            // flags keeps one corner pixel.
            shown = QRegion(0, 0, 1, 1);
        }
        chip->setMask(shown);
    };
    const QRegion details(m_spectrum->roundtableInspectorCover());
    keepOff(m_statusOverlay, m_spectrum->receiverFlagRegion().united(details));
    keepOff(m_noSliceHint, details);
    keepOff(m_takeReceiverButton, details);
}

void PanadapterApplet::setWideBpf(bool wide, const QString& reason)
{
    if (!m_statusOverlay) { return; }
    m_statusOverlay->setWideBpf(wide, reason);
    // The WIDE pill changes the strip's width; re-anchor its right edge.
    repositionStatusOverlay();
}

bool PanadapterApplet::wideBpf() const
{
    return m_statusOverlay && m_statusOverlay->wideBpf();
}

QString PanadapterApplet::wideReason() const
{
    return m_statusOverlay ? m_statusOverlay->wideReason() : QString();
}

// Floating-only title strip. See the header for why it is not shown docked.
//
// Shape follows AetherSDR's pan title bar (PanadapterApplet.cpp:46-83
// [@1e0718ad]): grip glyph, name on the left, control button on the right.
// Colours are NereusSDR's existing container-title tokens rather than
// upstream's theme placeholders, so a popped-out pan reads as the same kind
// of surface as a floating meter container (ContainerWidget.cpp:117-167).
void PanadapterApplet::buildFloatTitleBar()
{
    m_floatTitleBar = new QWidget(this);
    m_floatTitleBar->setFixedHeight(18);
    m_floatTitleBar->setVisible(false);
    // Named so the bottom line stays on the bar: an unnamed QWidget rule
    // reached the grip and title labels and drew the line under each.
    m_floatTitleBar->setObjectName(QStringLiteral("panFloatTitleBar"));
    m_floatTitleBar->setStyleSheet(QStringLiteral(
        "QWidget#panFloatTitleBar { background: #16202c; border-bottom: 1px solid #203040; }"));

    auto* bar = new QHBoxLayout(m_floatTitleBar);
    bar->setContentsMargins(6, 0, 4, 0);
    bar->setSpacing(4);

    auto* grip = new QLabel(QString::fromUtf8("\xe2\x8b\xae\xe2\x8b\xae"),
                            m_floatTitleBar);
    grip->setStyleSheet(QStringLiteral(
        "QLabel { background: transparent; color: #5a7085; font-size: 10px; }"));
    bar->addWidget(grip);

    auto* title = new QLabel(QStringLiteral("Pan %1").arg(m_panId),
                             m_floatTitleBar);
    title->setStyleSheet(QStringLiteral(
        "QLabel { background: transparent; color: #9fb4c8; "
        "font-size: 10px; font-weight: bold; }"));
    bar->addWidget(title);
    bar->addStretch();

    auto* dockBtn = new QPushButton(QString::fromUtf8("\xe2\x86\xa9"),
                                    m_floatTitleBar);  // U+21A9 leftwards hook
    dockBtn->setFixedSize(18, 14);
    dockBtn->setToolTip(tr("Dock this pan back into the console"));
    dockBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background: transparent; color: #6a8090; border: none; "
        "font-size: 11px; padding: 0; }"
        "QPushButton:hover { color: #c8d8e8; }"));
    connect(dockBtn, &QPushButton::clicked, this,
            [this]() { emit dockRequested(m_panId); });
    bar->addWidget(dockBtn);
}

// From AetherSDR src/gui/PanadapterApplet.cpp:552-565 [@1e0718ad]
//   adapter: upstream flips one always-present button between pop-out and
//   dock glyphs; NereusSDR shows or hides the whole strip, since the docked
//   pan has no title bar to carry a pop-out button on.
void PanadapterApplet::setFloatingState(bool floating)
{
    m_isFloating = floating;
    if (m_floatTitleBar) {
        m_floatTitleBar->setVisible(floating);
    }
    if (m_spectrumDetached) {
        if (QLayout* lay = layout()) {
            lay->activate();
        }
    }
    // The status overlay is positioned against the applet rect, and the strip
    // just changed how much of that rect the spectrum owns.
    repositionStatusOverlay();
    if (m_spectrumDetached) {
        syncDetachedSpectrumGeometry();
    }
}

// Phase 3F Sub-Epic F Task 13: operator-toggleable Extended view.
// Default is true so the SpectrumWidget zoom auto-derive (Task 7-10)
// gets to decide extendedMode based on bandwidth vs DDC sample rate.
// This toggle is permission, not the actual state: at normal zoom the
// wideband stream stays off even when permission is enabled.
void PanadapterApplet::setExtendedViewEnabled(bool on)
{
    const bool changed = (m_extendedViewEnabled != on);
    m_extendedViewEnabled = on;
    if (changed) {
        auto& s = AppSettings::instance();
        s.setValue(QStringLiteral("Pan_%1_ExtendedView").arg(m_panId),
                   on ? QStringLiteral("True") : QStringLiteral("False"));
    }
    if (m_spectrum) {
        m_spectrum->setExtendedViewAllowed(on);
    }
}

// Phase 3F Sub-Epic F Task 13: right-click context menu, originally a single
// checkable Extended view entry. Pops at the global cursor position.
void PanadapterApplet::contextMenuEvent(QContextMenuEvent* event)
{
    QMenu* menu = buildContextMenu(this);
    // The menu's parent can die in exec() and take the menu with it; free it
    // only if it is still there (see ScopedChildWidget.h).
    const QPointer<QMenu> guard(menu);
    menu->exec(event->globalPos());
    if (guard) {
        guard->deleteLater();
    }
}

// Task B5 (bottom-banner + pan-menu epic, design doc s8.5): "Add slice on
// this pan" / "Float this pan" used to live on the +PAN button's dropdown
// (Phase 3F Sub-Epic D Task 10, retired in Task B4) and resolved through
// m_panStack->activePanId() -- "active pan" meaning whichever pan happened
// to be active when the operator reached a button sitting nowhere near any
// pan. A control drawn ON a pan targets THAT pan, so both move here and
// carry this applet's own panId(). Neither action exists on AetherSDR's pan
// menu (design doc s8.5), so this is NereusSDR-original, not a further port.
//
// Split out of contextMenuEvent so a test can build the menu, find +
// trigger() these two actions by their operator-facing text, and assert the
// resulting signal without exec()-ing a real nested event loop -- mirrors
// SMeterWidget::buildContextMenu() / buildContextMenuForTesting()
// (tst_smeter_widget_context_menu.cpp).
QMenu* PanadapterApplet::buildContextMenu(QObject* parent)
{
    auto* menu = new QMenu(qobject_cast<QWidget*>(parent));

    menu->addAction(tr("Add slice on this pan"), this, [this]() {
        emit addSliceRequested(panId());
    });
    menu->addAction(tr("Float this pan"), this, [this]() {
        emit floatRequested(panId());
    });
    menu->addSeparator();

    QAction* extAct = menu->addAction(tr("Extended view (wideband wings)"));
    extAct->setCheckable(true);
    extAct->setChecked(m_extendedViewEnabled);
    if (const QString held = m_spectrum ? m_spectrum->extendedViewHeldReason() : QString();
        !held.isEmpty()) {
        menu->setToolTipsVisible(true);
        extAct->setEnabled(false);
        extAct->setToolTip(held);
    }
    connect(extAct, &QAction::toggled, this, &PanadapterApplet::setExtendedViewEnabled);

    return menu;
}

} // namespace NereusSDR
