// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/applets/RoundtableApplet.h  (NereusSDR)
// =================================================================
//
// The Roundtable applet in the right column (design 11.2 Panel; mockup
// docs/architecture/reporter-brainstorm/mockups/placement.html): one
// RoundtablePanel that follows the active slice. Tune A here tunes the
// active slice to the room read; tuning the slice anywhere goes back to
// following it. Archive opens the web sign-in link; Settings asks its
// owner (MainWindow opens the Spot Hub on its Roundtable tab).
//
// Pop out moves the panel into a RoundtableWindow of the applet's own
// (createFloatingWindow, through AppletPanelWidget::floatApplet); the
// applet then says so with "Put it back here". Closing the window docks
// the panel back.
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
//   2026-11-16: the panel pauses while the slice plays the past
//               (updatePastPause). J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-11-04: setSliceSource. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-10-30: Approved frequency-first Roundtable desktop surfaces.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-24: original implementation for NereusSDR by J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code (Roundtable plan Task 13).
//   2026-10-24: Roundtable plan Task 15: m_sliceMeter. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
//   2026-10-24: tuneToRoom, for a panadapter tag (Roundtable plan Task 14).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#pragma once

#include "AppletWidget.h"
#include "core/WdspTypes.h"
#include "gui/roundtable/RoundtableWindow.h"
#include "models/RoundtableModel.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QPointer>
#include <QUrl>

#include <functional>
#include <utility>

class QLabel;
class QVBoxLayout;

namespace NereusSDR {

class AppletPanelWidget;
class RoundtableChatWindow;
class RoundtablePanel;
class SliceModel;

class RoundtableApplet : public AppletWidget {
    Q_OBJECT

public:
    /// The Roundtable of `model` (RadioModel::roundtableModel()).
    explicit RoundtableApplet(RadioModel* model, QWidget* parent = nullptr);
    /// For tests: a Roundtable of its own; `model` may be null.
    RoundtableApplet(RadioModel* model, RoundtableModel* roundtable, QWidget* parent);
    ~RoundtableApplet() override;

    QString appletId() const override { return QStringLiteral("roundtable"); }
    QString appletTitle() const override { return QStringLiteral("Roundtable"); }
    bool canFloat() const override { return true; }
    void syncFromModel() override;
    void setCompactDock(bool compact);
    QWidget* createFloatingWindow() override;
    void dockFloatingWindow() override;

    RoundtablePanel* panel() const { return m_panel; }
    /// The pop-out window once made (it lives as long as the applet).
    RoundtableWindow* floatingWindow() const { return m_window; }
    bool isPoppedOut() const;

    /// The chat window is open (minimized still counts: Messages put it there).
    bool isChatOpen() const;
    bool isChatMinimized() const;
    /// Shows the panel's messages in their own window. A minimized window is restored.
    void openChat();
    /// Returns the messages to the panel. `keepReadingInPanel` leaves a room it
    /// was reading on screen in the container; otherwise the owner may end it.
    void closeChat(bool keepReadingInPanel);
    RoundtableModel* roundtable() const { return m_roundtable; }

    /// Tunes the active slice to room `roomId` from the band list, as Tune
    /// A here does: a panadapter tag or a fold's row (design 11.2).
    void tuneToRoom(const QString& roomId);

    /// Puts the active slice in digital voice mode `mode` and, when it is
    /// elsewhere, on `hz`: the inspector's Switch button. Nothing happens while
    /// transmitting, on a locked slice, on one somebody else controls, or when
    /// the Core does not have the mode. It never keys or unkeys. Returns whether
    /// it switched.
    bool switchToVoice(DSPMode mode, qint64 hz);

    /// Which slice this applet follows, Tunes and reads for, asked again on every
    /// syncFromModel. Unset, the radio's active slice. Null means none: the panel
    /// follows nothing and Tune is greyed.
    void setSliceSource(std::function<SliceModel*()> source);

    /// The `recordings` document (RecordingsAccess::document), followed from
    /// the model's recordings: while dsr.rewound lists the followed slice it
    /// plays the past, and the panel stays where it was live and says it is
    /// paused. Public so a test can hand one in.
    void notePastDocument(const QJsonObject& document);

    /// What opens the Archive's sign-in link (a seam for tests).
    void setUrlOpener(std::function<void(const QUrl&)> opener) { m_urlOpener = std::move(opener); }

signals:
    /// The panel's Settings: open Roundtable's settings.
    void settingsRequested();
    void chatOpened();
    /// The chat window closed, or Messages turned it off. `keepReadingInPanel`
    /// is the container taking the room back.
    void chatClosed(bool keepReadingInPanel);
    /// The operator acknowledged an unread message in the dock or chat window.
    void chatSeen();

private:
    void build();
    void bindActiveSlice();
    // The followed slice plays the past when the `recordings` document lists
    // it under dsr.rewound: the panel stays on the room where it was live
    // and says it is paused.
    void updatePastPause();
    // Where the panel's room is: the frequency the slice had live while it
    // plays the past, else its own.
    qint64 contextHz() const;
    void tuneHere(qint64 hz, const QString& family);
    void openArchive();
    void popOut();
    void putBack();
    void showAwayNote(const QString& text);
    AppletPanelWidget* host() const;

    QPointer<RoundtableModel> m_roundtable;
    RoundtablePanel* m_panel = nullptr;
    QVBoxLayout* m_layout = nullptr;
    QWidget* m_poppedNote = nullptr;
    QPointer<RoundtableWindow> m_window;
    QPointer<RoundtableChatWindow> m_chat;
    QLabel* m_awayText = nullptr;
    QPointer<SliceModel> m_slice;
    std::function<SliceModel*()> m_sliceSource;
    int m_boundSliceId = -2;  // the slice last bound; -1 for none, -2 before the first bind
    QMetaObject::Connection m_sliceFrequency;
    QMetaObject::Connection m_sliceMode;
    QMetaObject::Connection m_sliceMeter;
    std::function<void(const QUrl&)> m_urlOpener;
    bool m_compactDock = false;
    bool m_webLinkPending = false;
    bool m_tuning = false;
    // The followed slice's live frequency while it plays the past; 0 when live.
    qint64 m_pastLiveHz = 0;
    // The document's dsr.rewound, as last seen.
    QJsonArray m_pastRewound;
};

} // namespace NereusSDR
