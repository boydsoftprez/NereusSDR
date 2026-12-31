// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/applets/RoundtableApplet.cpp  (NereusSDR)
// =================================================================
//
// See RoundtableApplet.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31: switchToVoice, for the inspector's Switch button. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-16 - Integrate Roundtable chat, zoom and unread alerts with Live Desk.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13 - Fit the Roundtable history to a dedicated dock.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-15: chatSeen: the operator is reading the chat window.
//               Brian Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.5.
//   2026-11-16: While the slice plays the past the panel stays on the room
//               where it was live, says it is paused, and shows no own
//               reading. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-11-04: A tune leaves a read the open inspector holds. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-11-04: setSliceSource: a window gives the applet its own slice, so the
//               panel's label, stream and Tune agree. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-11-03: Tune is refused and its button greyed while keyed (overlay design
//               D22). J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-30: Approved frequency-first Roundtable desktop surfaces.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-24: original implementation for NereusSDR by J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code (Roundtable plan Task 13).
//   2026-10-24: Roundtable plan Task 15: the active slice's meter is the
//               panel's own reading (setOwnReading). J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
//   2026-10-24: host() falls back to the panel named on the applet, for a
//               managed workspace. J.J. Boyd (KG4VCF), AI-assisted via
//               Claude Code.
//   2026-10-24: tuneToRoom, for a panadapter tag (Roundtable plan Task 14).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-25: the popped-out note takes the workspace look's roles.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "RoundtableApplet.h"

#include "AppletPanelWidget.h"
#include "core/WdspTypes.h"
#include "gui/RadeModeHints.h"
#include "gui/StyleConstants.h"
#include "gui/roundtable/RoundtableChatWindow.h"
#include "gui/roundtable/RoundtablePanel.h"
#include "gui/roundtable/RoundtableWindow.h"
#include "models/RadioModel.h"
#include "models/RoundtableModel.h"
#include "models/SliceModel.h"
#include "models/recordings/RecordingsAccess.h"

#include <QDesktopServices>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include <cmath>
#include <utility>

namespace NereusSDR {

namespace {

constexpr int kPanelHeight = 360;

// The room family a slice's mode is in (wire spec 6.3's families).
QString familyOf(DSPMode mode)
{
    switch (mode) {
    case DSPMode::LSB:
        return QStringLiteral("lsb");
    case DSPMode::USB:
        return QStringLiteral("usb");
    case DSPMode::DIGL:
        return QStringLiteral("digl");
    case DSPMode::DIGU:
        return QStringLiteral("digu");
    case DSPMode::AM:
    case DSPMode::SAM:
        return QStringLiteral("am");
    case DSPMode::FM:
        return QStringLiteral("fm");
    case DSPMode::CWL:
    case DSPMode::CWU:
        return QStringLiteral("cw");
    case DSPMode::RADE_U:
    case DSPMode::RADE2_U:
    case DSPMode::NORA2:
    case DSPMode::PACE:
    case DSPMode::MONDRIAN:
        return QStringLiteral("fdvu");
    case DSPMode::RADE_L:
    case DSPMode::RADE2_L:
        return QStringLiteral("fdvl");
    default:
        return {};
    }
}

} // namespace

RoundtableApplet::RoundtableApplet(RadioModel* model, QWidget* parent)
    : RoundtableApplet(model, model != nullptr ? model->roundtableModel() : nullptr, parent)
{
}

RoundtableApplet::RoundtableApplet(RadioModel* model, RoundtableModel* roundtable, QWidget* parent)
    : AppletWidget(model, parent)
    , m_roundtable(roundtable)
{
    build();
    if (m_model != nullptr) {
        connect(m_model, &RadioModel::activeSliceChanged, this, [this](int) { bindActiveSlice(); });
        // Keying greys Tune at once (overlay design D22).
        connect(m_model, &RadioModel::transmittingChanged, this,
                [this](bool transmitting) { m_panel->setTuneAllowed(!transmitting); });
        m_panel->setTuneAllowed(!m_model->isTransmitting());
        // A slice playing the past (rewind sound) pauses its Roundtable.
        if (RecordingsAccess* recordings = m_model->recordings()) {
            connect(recordings, &RecordingsAccess::documentChanged, this,
                    [this, recordings]() { notePastDocument(recordings->document()); });
            m_pastRewound = recordings->document()
                                .value(QStringLiteral("dsr")).toObject()
                                .value(QStringLiteral("rewound")).toArray();
        }
    }
    bindActiveSlice();
}

RoundtableApplet::~RoundtableApplet() = default;

void RoundtableApplet::build()
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);
    m_panel = new RoundtablePanel(m_roundtable, this);
    m_panel->setMinimumHeight(kPanelHeight);
    m_layout->addWidget(m_panel);

    // Where the panel was while it is in its own window (mockup
    // .poppedNote).
    m_poppedNote = new QWidget(this);
    m_poppedNote->setObjectName(QStringLiteral("roundtablePoppedNote"));
    auto* note = new QHBoxLayout(m_poppedNote);
    note->setContentsMargins(8, 8, 8, 8);
    note->setSpacing(4);
    m_awayText = new QLabel(QStringLiteral("Roundtable is in its own window."), m_poppedNote);
    m_awayText->setStyleSheet(QStringLiteral("color: %1; font-size: 11px;")
                                  .arg(WorkspacePreview::roleColourName(Style::kTextSecondary, "text-secondary")));
    note->addWidget(m_awayText);
    auto* back = new QPushButton(QStringLiteral("Put it back here"), m_poppedNote);
    back->setObjectName(QStringLiteral("roundtablePutBackBtn"));
    back->setCursor(Qt::PointingHandCursor);
    back->setStyleSheet(QStringLiteral("QPushButton { background: transparent; border: none; color: %1;"
                                       " font-size: 11px; padding: 0; }"
                                       "QPushButton:hover { color: %2; }")
                            .arg(WorkspacePreview::roleColourName(Style::kAccent, "accent"),
                                 WorkspacePreview::roleColourName(Style::kBlueText, "sel-text")));
    connect(back, &QPushButton::clicked, this, &RoundtableApplet::putBack);
    note->addWidget(back);
    note->addStretch(1);
    m_poppedNote->hide();
    m_layout->addWidget(m_poppedNote);

    connect(m_panel, &RoundtablePanel::tuneRequested, this, &RoundtableApplet::tuneHere);
    connect(m_panel, &RoundtablePanel::archiveRequested, this, &RoundtableApplet::openArchive);
    connect(m_panel, &RoundtablePanel::settingsRequested, this, &RoundtableApplet::settingsRequested);
    connect(m_panel, &RoundtablePanel::popOutRequested, this, &RoundtableApplet::popOut);
    connect(m_panel, &RoundtablePanel::messagesRequested, this, [this]() {
        if (isChatOpen() && !isChatMinimized()) {
            closeChat(true);
        } else {
            openChat();
        }
    });
    connect(m_panel, &RoundtablePanel::messagesSeen, this, &RoundtableApplet::chatSeen);
    if (m_roundtable) {
        connect(m_roundtable, &RoundtableModel::webLinkReady, this, [this](const QUrl& url) {
            if (!m_webLinkPending) {
                return;
            }
            m_webLinkPending = false;
            if (m_urlOpener) {
                m_urlOpener(url);
            } else {
                QDesktopServices::openUrl(url);
            }
        });
        connect(m_roundtable, &RoundtableModel::actionRefused, this, [this](const QString& verb) {
            if (verb == QLatin1String("webSignIn")) {
                m_webLinkPending = false;
            }
        });
    }
}

void RoundtableApplet::syncFromModel()
{
    bindActiveSlice();
}

void RoundtableApplet::setSliceSource(std::function<SliceModel*()> source)
{
    m_sliceSource = std::move(source);
    bindActiveSlice();
}

void RoundtableApplet::bindActiveSlice()
{
    // The window's own slice when it says which (a window hosting the Core has
    // one of its own, whichever slice its other devices have active).
    SliceModel* slice = m_sliceSource ? m_sliceSource() : (m_model != nullptr ? m_model->activeSlice() : nullptr);
    // Already bound, a slice or none: following again would end an open view.
    const int sliceId = slice != nullptr ? slice->sliceIndex() : -1;
    if (slice == m_slice && sliceId == m_boundSliceId) {
        return;
    }
    disconnect(m_sliceFrequency);
    disconnect(m_sliceMode);
    disconnect(m_sliceMeter);
    m_slice = slice;
    m_boundSliceId = sliceId;
    if (slice == nullptr) {
        m_pastLiveHz = 0;
        m_panel->setPausedForPast(false);
        m_panel->followSlice(-1);
        m_panel->setSliceFrequency(0);
        return;
    }
    // Its meter is your own reading, which the panel shows only to you
    // while nothing about the station is sent. Not while it plays the past:
    // that meter reads the past.
    m_sliceMeter = connect(slice, &SliceModel::meterReadingNsChanged, this, [this]() {
        if (m_slice && m_pastLiveHz <= 0) {
            m_panel->setOwnReading(m_slice->signalStrengthDbm(), RoundtableModel::nowMs());
        }
    });
    // Tuning the slice anywhere goes back to following it (design 11.1), unless an
    // open inspector is showing that read: a band click leaves it (overlay design D27).
    // A tune in the past leaves the panel where the slice was live.
    m_sliceFrequency = connect(slice, &SliceModel::frequencyChanged, this, [this](double hz) {
        if (m_pastLiveHz > 0) {
            return;
        }
        m_panel->setSliceContext(std::llround(hz), m_slice ? familyOf(m_slice->dspMode()) : QString());
        if (!m_panel->holdsRead()) {
            m_panel->backToSlice();
        }
    });
    m_sliceMode = connect(slice, &SliceModel::dspModeChanged, this, [this](DSPMode mode) {
        if (m_slice) {
            m_panel->setSliceContext(contextHz(), familyOf(mode));
        }
    });
    m_panel->followSlice(slice->sliceIndex());
    m_pastLiveHz = 0;
    m_panel->setPausedForPast(false);
    updatePastPause();
    m_panel->setSliceContext(contextHz(), familyOf(slice->dspMode()));
}

void RoundtableApplet::notePastDocument(const QJsonObject& document)
{
    m_pastRewound = document.value(QStringLiteral("dsr")).toObject().value(QStringLiteral("rewound")).toArray();
    updatePastPause();
}

void RoundtableApplet::updatePastPause()
{
    qint64 liveHz = 0;
    if (m_slice != nullptr) {
        for (const QJsonValue& v : std::as_const(m_pastRewound)) {
            const QJsonObject o = v.toObject();
            if (o.value(QStringLiteral("slice")).toInt(-1) == m_slice->sliceIndex()) {
                liveHz = o.value(QStringLiteral("liveFrequencyHz")).toInteger(0);
            }
        }
    }
    if (liveHz == m_pastLiveHz) {
        return;
    }
    m_pastLiveHz = liveHz;
    m_panel->setPausedForPast(liveHz > 0);
    if (m_slice != nullptr) {
        // Back where it was live while paused; on to the slice's own
        // frequency once it is live (LIVE, or a key on the past frequency).
        m_panel->setSliceContext(contextHz(), familyOf(m_slice->dspMode()));
    }
}

qint64 RoundtableApplet::contextHz() const
{
    if (m_pastLiveHz > 0) {
        return m_pastLiveHz;
    }
    return m_slice != nullptr ? std::llround(m_slice->frequency()) : 0;
}

void RoundtableApplet::tuneHere(qint64 hz, const QString& family)
{
    SliceModel* slice = m_slice;
    if (slice == nullptr || hz <= 0) {
        return;
    }
    if (m_model != nullptr && m_model->isTransmitting()) {
        return;
    }
    // A slice already in the room's family keeps its mode (CWL stays CWL,
    // SAM stays SAM); otherwise the family's mode. FreeDV rooms move the
    // frequency only: which FreeDV mode is the operator's.
    if (familyOf(slice->dspMode()) != family) {
        const QList<std::pair<QString, DSPMode>> modes{
            {QStringLiteral("lsb"), DSPMode::LSB},   {QStringLiteral("usb"), DSPMode::USB},
            {QStringLiteral("digl"), DSPMode::DIGL}, {QStringLiteral("digu"), DSPMode::DIGU},
            {QStringLiteral("am"), DSPMode::AM},     {QStringLiteral("fm"), DSPMode::FM},
            {QStringLiteral("cw"), DSPMode::CWU}};
        for (const auto& [name, mode] : modes) {
            if (name == family) {
                slice->setDspMode(mode);
            }
        }
    }
    slice->setFrequency(static_cast<double>(hz));
    m_panel->backToSlice();
}

bool RoundtableApplet::switchToVoice(DSPMode mode, qint64 hz)
{
    const QPointer<SliceModel> slice = m_slice;
    // Asked again here: the button may have been drawn before a key or a lock.
    if (slice == nullptr || hz <= 0 || !isDigitalVoiceDspMode(mode) || slice->locked() || slice->isReadOnlyListener()
        || (m_model != nullptr && (m_model->isTransmitting() || !m_model->coreOffersMode(mode)))) {
        return false;
    }
    // Also ends a RADE Auto choice, which would keep listening for something else.
    selectManualMode(slice, mode);
    if (slice && slice->dspMode() == mode && std::llround(slice->frequency()) != hz) {
        slice->setFrequency(static_cast<double>(hz));
    }
    m_panel->backToSlice();
    return true;
}

void RoundtableApplet::tuneToRoom(const QString& roomId)
{
    if (m_roundtable == nullptr || roomId.isEmpty()) {
        return;
    }
    if (RoundtableModel::isFrequencyContext(roomId)) {
        const QString context = roomId.mid(QStringLiteral("frequency:").size());
        const qsizetype dash = context.indexOf(QLatin1Char('-'));
        if (dash > 0) {
            tuneHere(context.mid(dash + 1).toLongLong(), context.left(dash));
        }
        return;
    }
    for (const QJsonValue& value : m_roundtable->rooms()) {
        const QJsonObject summary = value.toObject();
        if (summary.value(QStringLiteral("id")).toString() != roomId) {
            continue;
        }
        // The family is the id's head (lsb-7185000), as the panel reads it.
        const qsizetype dash = roomId.indexOf(QLatin1Char('-'));
        const QString family = summary.contains(QStringLiteral("family"))
            ? summary.value(QStringLiteral("family")).toString()
            : (dash > 0 ? roomId.left(dash) : QString());
        tuneHere(summary.value(QStringLiteral("hz")).toInteger(), family);
        return;
    }
}

AppletPanelWidget* RoundtableApplet::host() const
{
    for (QWidget* up = parentWidget(); up != nullptr; up = up->parentWidget()) {
        if (auto* panelHost = qobject_cast<AppletPanelWidget*>(up)) {
            return panelHost;
        }
    }
    // In a managed workspace a container hosts the applet, so the panel
    // that holds it is named on the applet instead.
    return qobject_cast<AppletPanelWidget*>(
        property(AppletPanelWidget::kPanelProperty).value<QPointer<QObject>>().data());
}

void RoundtableApplet::setCompactDock(bool compact)
{
    m_compactDock = compact;
    if (!isPoppedOut()) {
        // The history can shrink to its own minimum. The composer and
        // station controls stay outside the scrolling conversation.
        m_panel->setCompactHistory(compact);
        m_panel->setMinimumHeight(compact ? 0 : kPanelHeight);
    }
}

bool RoundtableApplet::isPoppedOut() const
{
    return m_window != nullptr && m_window->panel() == m_panel;
}

void RoundtableApplet::popOut()
{
    // Through the panel that holds it, so it knows; on its own, directly.
    if (AppletPanelWidget* panelHost = host()) {
        panelHost->floatApplet(this);
        return;
    }
    if (QWidget* own = createFloatingWindow()) {
        own->show();
    }
}

bool RoundtableApplet::isChatOpen() const
{
    return m_chat != nullptr && m_chat->isVisible() && m_chat->panel() == m_panel;
}

bool RoundtableApplet::isChatMinimized() const
{
    return isChatOpen() && m_chat->isMinimized();
}

void RoundtableApplet::showAwayNote(const QString& text)
{
    if (text.isEmpty()) {
        m_poppedNote->hide();
        return;
    }
    m_awayText->setText(text);
    m_poppedNote->show();
}

void RoundtableApplet::openChat()
{
    m_panel->markMessagesSeen();
    if (!m_chat) {
        m_chat = new RoundtableChatWindow(window());
        connect(m_chat, &RoundtableChatWindow::dockRequested, this, [this]() { closeChat(false); });
        connect(m_chat, &RoundtableChatWindow::seen, m_panel, &RoundtablePanel::markMessagesSeen);
    }
    if (!isChatOpen()) {
        m_chat->takePanel(m_panel);
        m_chat->showAtSavedGeometry();
        emit chatOpened();
    }
    if (m_chat->isMinimized()) {
        m_chat->showNormal();
    }
    m_chat->raise();
    m_chat->activateWindow();
}

void RoundtableApplet::closeChat(bool keepReadingInPanel)
{
    if (!m_chat || m_chat->panel() != m_panel) {
        return;
    }
    m_chat->hide();
    m_chat->releasePanel();
    emit chatClosed(keepReadingInPanel);
}

void RoundtableApplet::putBack()
{
    if (AppletPanelWidget* panelHost = host(); panelHost != nullptr && panelHost->isAppletFloating(this)) {
        panelHost->dockApplet(this);
        return;
    }
    dockFloatingWindow();
}

QWidget* RoundtableApplet::createFloatingWindow()
{
    if (!m_window) {
        m_window = new RoundtableWindow(m_roundtable, window());
        // A close box docks the panel back.
        connect(m_window, &RoundtableWindow::dockRequested, this, &RoundtableApplet::putBack);
    }
    if (!isPoppedOut()) {
        m_layout->removeWidget(m_panel);
        m_panel->setCompactHistory(false);
        m_panel->setMinimumHeight(kPanelHeight);
        m_window->takePanel(m_panel);
        showAwayNote(QStringLiteral("Roundtable is in its own window."));
        m_window->showAtSavedGeometry();
    }
    return m_window;
}

void RoundtableApplet::dockFloatingWindow()
{
    if (!isPoppedOut()) {
        return;
    }
    RoundtablePanel* panel = m_window->releasePanel();
    m_window->hide();
    panel->setParent(this);
    m_layout->insertWidget(0, panel);
    setCompactDock(m_compactDock);
    panel->show();
    showAwayNote(QString());
    emit floatingWindowDocked();
}

void RoundtableApplet::openArchive()
{
    if (!m_roundtable) {
        return;
    }
    m_webLinkPending = true;
    m_roundtable->requestWebLink();
}

} // namespace NereusSDR
