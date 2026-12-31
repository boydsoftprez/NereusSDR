#pragma once
// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/roundtable/RoundtablePanel.h  (NereusSDR)
// =================================================================
//
// One Roundtable room as the desktop shows it (design 11.1, 11.2 Panel;
// mockup docs/architecture/reporter-brainstorm/mockups/placement.html):
// the room header and its connection line, the talker, the readings
// (Station, km, Offset, Reading, Age; nearest first), the earlier turns of
// the last 30 minutes (Name on unknown turns), the messages and the box.
// One scroll with the box pinned to its foot (U11).
//
// It follows a slice (the room RoundtableModel::sliceRoomId names) unless
// it reads another room (readRoom: a bar "Reading 7.249 · Tune A here ·
// Back to my slice"). Only Tune A here tunes (U1): the panel asks with
// tuneRequested and its owner tunes the slice.
//
// While you transmit, readings of you take the room (U3): one TX line
// ("You · 9 hear you"), then every reading of you; earlier turns and
// messages wait below.
//
// The panel sits in the applet or the room window. Its one messages
// column can sit beside the room (setSplit) or in a separate chat window
// (setChatWindow). The room, subscription and draft stay with this panel.
//
// Every time it reads comes from RoundtableModel::nowMs(), so a test's
// clock drives the ages, the stale rows and the 2-second marks.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31 - m_deskVoice. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
//   2026-12-19 - Match all own slice refs and base callsigns in chat.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-19 - Scope read and Clear to the displayed room and messages.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-18: clearMessages and the saved read point: a message read on
//               this computer is not new again after a restart, and Clear
//               hides the room's messages so far on this computer only
//               (RoundtableReadMarks). Brian Sutton (W4KZO), AI-assisted via
//               Claude Code / Opus 5.5.
//   2026-12-16 - Integrate Roundtable chat, zoom and unread alerts with Live Desk.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13 - Pin the active turn above the auto-fitted dock history.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13 - Fit the Roundtable history to a dedicated dock.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-15: messageArrived: someone else's new message in the room shown.
//               Brian Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.5.
//   2026-12-16: setTextScale: the messages and the box drawn bigger or
//               smaller (the chat window's zoom). Brian Sutton (W4KZO),
//               AI-assisted via Claude Code / Opus 5.5.
//   2026-12-14: setChatOnly leaves the messages and the box.
//   2026-12-02: Earlier turns and messages keep their unchanged rows; the
//               band list's signature. J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-11-26: showEvent and hideEvent run the refresh tick only while
//               shown; the talker's keyed-time labels are kept between
//               ticks. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: setPausedForPast: a note while the slice plays the past.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-04: setHoldRead: an open inspector's read outlasts a tune (overlay design
//               D27). J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-03: setTuneAllowed: the read bar's Tune greys while keyed (overlay
//               design D22). J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-01: A signal report updates the readings in place. The header
//               is rebuilt only when who is in the room changes.
//               Brian Sutton (W4KZO).
//   2026-10-30: Approved frequency-first Roundtable desktop surfaces.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-24: original implementation for NereusSDR by J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code (Roundtable plan Task 13).
//   2026-10-24: Roundtable plan Task 15: setOwnReading(), your own
//               reading shown only to you, marked NOT SENT, while nothing
//               about the station is sent. J.J. Boyd (KG4VCF), AI-assisted
//               via Claude Code.
//   2026-10-24: Roundtable plan Task 15: the panel fits the real applet
//               column (260 px and up): roomWidth(), fitReadBar(),
//               refitToWidth(). J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
// =================================================================

#include "gui/NereusGuiExport.h"

#include <QHash>
#include <QJsonObject>
#include <QJsonArray>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QWidget>

class QFrame;
class QHBoxLayout;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QScrollArea;
class QToolButton;
class QVBoxLayout;

namespace NereusSDR {

class RoundtableModel;

class NEREUS_GUI_EXPORT RoundtablePanel : public QWidget {
    Q_OBJECT

public:
    /// Design 11.1: a reading turns grey past 20 s.
    static constexpr qint64 kStaleReadingMs = 20000;
    /// Design 11.1 (U6, U11): a mention clears, and a new message loses
    /// its mark, once on screen for 2 seconds.
    static constexpr qint64 kOnScreenMs = 2000;
    /// Design 11.1: messages of 500 code points, the counter from 400.
    static constexpr int kMessageLimit = 500;
    static constexpr int kCounterFrom = 400;
    /// Wire spec 5.3: up to 10 lines.
    static constexpr int kMessageLines = 10;
    /// Design 11.2: the messages column of the widest window.
    static constexpr int kMessagesColumnWidth = 320;

    /// `model` is not owned.
    explicit RoundtablePanel(RoundtableModel* model, QWidget* parent = nullptr);
    ~RoundtablePanel() override;
    void setCompactHistory(bool compact);

    /// Shows the room this slice is in (or the empty state) and stops
    /// reading any other room.
    void followSlice(int sliceId);
    int followedSlice() const { return m_sliceId; }
    /// The followed slice's frequency in Hz, for the empty state's header
    /// and its list of rooms on the same band.
    void setSliceFrequency(qint64 hz);
    void setSliceContext(qint64 hz, const QString& family);
    /// Reads `roomId` without tuning (U1); the slice's own room is the same
    /// as backToSlice().
    void readRoom(const QString& roomId);
    /// Back to following the slice.
    void backToSlice();
    /// While on, the room being read stays read when the slice tunes or the window
    /// picks another slice, and only the slice's own stream moves: the inspector is
    /// showing it (overlay design D27). Landing on that room still ends the read.
    void setHoldRead(bool hold) { m_holdRead = hold; }
    bool holdsRead() const { return m_holdRead; }

    /// Whether the read bar's Tune may act: false while keyed (overlay design
    /// D22). The button greys; it is never hidden.
    void setTuneAllowed(bool allowed);

    /// The followed slice plays the past (rewind sound): Roundtable sends
    /// nothing new for it and keeps it where it was live, and the panel
    /// says so under the connection line. The room's table keeps showing.
    void setPausedForPast(bool paused);
    bool pausedForPast() const { return m_pausedForPast; }

    /// The room shown (the read one, else the slice's), or empty.
    QString roomId() const;
    /// Reading a room other than the slice's.
    bool isReading() const { return !m_readId.isEmpty(); }

    /// Messages and the box in a right-hand column (the window's widest
    /// shape), or under the room in the one scroll.
    void setSplit(bool split);
    bool isSplit() const { return m_split; }
    /// Lend the messages column to a window, or return it with nullptr.
    void setChatWindow(QWidget* host);
    bool isChatDetached() const { return m_chatDetached; }
    void markMessagesSeen();
    bool messagesUnread() const { return m_messagesUnread; }
    /// Hides the shown room's messages so far, on this computer only (the
    /// server and every other station keep them), and reads them.
    void clearMessages();
    /// In its own window: no pop-out arrow, and Escape asks the window to
    /// step back (stepBackRequested) instead of leaving the panel.
    void setPopped(bool popped);
    bool isPopped() const { return m_popped; }
    /// How big the messages and the box are drawn: 1 is their usual size.
    /// The chat window zooms them; the room around them stays as it is.
    void setTextScale(double scale);
    double textScale() const { return m_textScale; }

    /// Moves the keyboard to the first earlier turn or message (Enter from
    /// the window's room list).
    void focusFirstItem();
    /// Re-reads the clock: ages, stale rows, the keyed time, the connection
    /// line and the 2-second marks. Runs every second on its own while the
    /// panel is shown.
    void refreshNow();
    /// Tests only: whether the 1 s refresh tick is running.
    bool refreshTickActiveForTest() const { return m_tick.isActive(); }
    /// The followed slice's own meter reading, taken at `takenMs` (the
    /// model's clock). While nothing about the station is sent (hidden, or
    /// before the first-run answer) it is the "You" row of the readings,
    /// shown only here and marked NOT SENT (design 10.x hidden, R-RT-13).
    void setOwnReading(double dbm, qint64 takenMs);

signals:
    /// Tune A here: tune the slice to `hz` in the room's `family`.
    void tuneRequested(qint64 hz, const QString& family);
    void popOutRequested();
    void archiveRequested();
    void settingsRequested();
    /// Escape while popped out.
    void stepBackRequested();
    /// The menu's Wide window while popped out (the window's Wide preset).
    void widePresetRequested();
    /// The room shown changed (a room read, or back to the slice).
    void shownRoomChanged(const QString& roomId);
    /// Someone else wrote in the room shown, after it first showed: not your
    /// own message and not a muted station's. Shown or hidden, it is heard.
    void messageArrived(const QString& roomId);
    void messagesRequested();
    void messagesSeen();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    struct Pending {
        QString roomId;
        QString draftKey;
        QString text;
    };

    QString draftKey() const;
    void subscribeContext();
    void onRoomChanged(const QString& roomId);
    void scheduleRebuild();
    void rebuildImmediately();
    void rebuild();
    void rebuildHead(const QJsonObject& room);
    void fitCount();
    // Roundtable plan Task 15: the room's width (the scroll's viewport), and
    // the read bar on one line or two to fit it.
    int roomWidth() const;
    void fitReadBar();
    void refitToWidth();
    void buildDesk(QWidget* main);
    void updateDesk(const QJsonObject& room, const QJsonObject& turn);
    void rebuildTalker(const QJsonObject& room);
    void rebuildReadings(const QJsonObject& room);
    void rebuildEarlier(const QJsonObject& room);
    void rebuildMessages(const QJsonObject& room);
    void refreshHistory();
    void rebuildEmpty();
    void updateConnectionLine(const QJsonObject& room);
    void updateFooter();
    void updatePills();
    void checkOnScreen();
    // Moves the room's saved read point up past every message read so far.
    void saveReadPoint();
    void captureClearRange();
    void clearCapturedMessages();
    void placeMessages();
    void updateMessagesButton();
    void updateBoxHeight();
    void scrollMessagesToEnd();
    bool messagesAtEnd() const;
    QScrollArea* messagesScroll() const;

    void send();
    void onPostResult(const QString& clientId, bool ok, const QString& idOrReason);
    void openNameEditor(QWidget* row, qint64 turnId);
    void submitName(qint64 turnId, const QString& name);
    void showMessageMenu(QWidget* anchor, const QJsonObject& message);
    void showReadingMenu(QWidget* row, const QJsonObject& member);
    void showTurnMenu(QWidget* row, const QJsonObject& turn);
    void showPanelMenu();
    void jumpToMention();
    void escapePressed();
    void moveFocus(int step);
    void leavePanel();

    QString myCallsign(const QJsonObject& room) const;
    QStringList myRefs(const QJsonObject& room) const;
    bool mineMessage(const QStringList& refs, const QJsonObject& message) const;
    bool names(const QJsonObject& message, const QString& callsign) const;
    bool tunedHere() const;
    bool live() const;
    bool awayHere(const QJsonObject& room) const;
    QJsonObject openTurn(const QJsonObject& room) const;
    QStringList nameSuggestions(const QJsonObject& room) const;
    QList<qint64> unreadMentionIds(const QJsonObject& room) const;
    QJsonObject summaryOf(const QString& roomId) const;

    QPointer<RoundtableModel> m_model;
    int m_sliceId = -1;
    qint64 m_sliceHz = 0;
    QString m_sliceFamily;
    QString m_shownDraftKey;
    QJsonArray m_retainedMessages;
    QString m_readId;
    bool m_holdRead{false};
    // setOwnReading(): 0 until the slice's meter reads.
    double m_ownDbm = 0.0;
    qint64 m_ownReadingMs = 0;
    QString m_shownId;
    bool m_split = false;
    bool m_chatDetached = false;
    bool m_messagesUnread = false;
    QHBoxLayout* m_dockActions = nullptr;
    QPushButton* m_messagesButton = nullptr;
    bool m_popped = false;
    double m_textScale = 1.0;
    // A size in px at textScale().
    int textPx(int px) const;
    // Buttons in a message row (Show, Unmute, ⋯) at textScale().
    QString textFontRule() const;

    // IDs in this room's snapshot only. History carried over while tuning
    // must never advance another frequency's read or cleared mark.
    QSet<qint64> m_known;
    QSet<qint64> m_new;
    QSet<qint64> m_everOnScreen;
    QHash<qint64, qint64> m_onScreenSince;
    QSet<qint64> m_mentionsMarked;
    QSet<qint64> m_showMuted;
    QSet<qint64> m_myMessages;
    QHash<QString, Pending> m_pending;
    QString m_notSentReason;
    QString m_earlierSignature;
    QString m_messagesSignature;
    // Header and readings skip a full widget rebuild while only a reading
    // or its age has changed. Cleared when the room itself is rebuilt.
    QString m_roomStructureSignature;
    QString m_headSignature;
    QString m_readingsSignature;
    bool m_rebuildPending = false;
    QTimer m_rebuildTimer;
    QTimer m_tuneQuietTimer;
    bool m_deferEarlier = false;
    QHash<qint64, QJsonObject> m_seenLiveMessages;
    QHash<qint64, QJsonObject> m_historyStates;
    QHash<qint64, quint64> m_messageVersions;
    QHash<qint64, quint64> m_requestedHistoryVersions;
    QString m_historyRequest;
    quint64 m_historySerial = 0;
    quint64 m_messageVersionSerial = 0;
    qint64 m_historyRequestedMs = -1;
    bool m_historyFresh = false;
    bool m_firstShow = true;
    qint64 m_nameEditorTurn = 0;

    // Layout.
    QScrollArea* m_scroll = nullptr;
    QWidget* m_content = nullptr;
    QVBoxLayout* m_contentLayout = nullptr;
    QWidget* m_readBar = nullptr;
    QLabel* m_readLabel = nullptr;
    QPointer<QLabel> m_countLabel;
    QString m_countOneLine;
    QString m_countTwoLines;
    // NOT TUNED HERE sits in the header row, or on its own line above it
    // when the row would not fit (fitCount).
    QPointer<QLabel> m_tagInline;
    QPointer<QLabel> m_tagAbove;
    QWidget* m_head = nullptr;
    QLabel* m_connection = nullptr;
    QLabel* m_pausedNote = nullptr;
    bool m_pausedForPast = false;
    QWidget* m_txLine = nullptr;
    QWidget* m_talker = nullptr;
    bool m_compactHistory = false;
    QWidget* m_desk = nullptr;
    QLabel* m_deskStatus = nullptr;
    QLabel* m_deskSpeaker = nullptr;
    QLabel* m_deskGrid = nullptr;
    QLabel* m_deskVoice = nullptr;  // the talker's digital voice mode
    QLabel* m_deskSignal = nullptr;
    QLabel* m_deskTime = nullptr;
    QToolButton* m_earlierToggle = nullptr;
    QWidget* m_readings = nullptr;
    QWidget* m_earlier = nullptr;
    QWidget* m_messages = nullptr;
    QWidget* m_empty = nullptr;
    QWidget* m_msgColumn = nullptr;
    QScrollArea* m_msgScroll = nullptr;
    QWidget* m_footer = nullptr;
    QHBoxLayout* m_boxRow = nullptr;
    QHBoxLayout* m_hintRow = nullptr;
    QPushButton* m_mentionPill = nullptr;
    QPushButton* m_newPill = nullptr;
    QWidget* m_notSent = nullptr;
    QPlainTextEdit* m_box = nullptr;
    QPushButton* m_send = nullptr;
    QLabel* m_counter = nullptr;
    QLabel* m_hint = nullptr;
    QToolButton* m_popButton = nullptr;
    QList<QPointer<QWidget>> m_navItems;
    QHash<qint64, QPointer<QWidget>> m_messageRows;
    // The earlier turns' and the messages' bodies stay; a rebuild keeps
    // each row whose turn or message (and how it is shown) has not changed,
    // so only a new or changed row is made and themed. A row's key is what
    // it was built from.
    struct KeptRow {
        QPointer<QFrame> row;
        QString key;
    };
    QPointer<QWidget> m_earlierBody;
    QPointer<QLabel> m_earlierCap;
    QPointer<QLabel> m_earlierRange;
    QPointer<QWidget> m_nameEditor;
    QHash<qint64, KeptRow> m_turnRows;
    QPointer<QWidget> m_messagesBody;
    QPointer<QLabel> m_historyStatus;
    QPointer<QLabel> m_messagesCap;
    QPointer<QLabel> m_messagesTally;
    QPointer<QPushButton> m_messagesClear;
    QString m_clearRoom;
    qint64 m_clearThrough = 0;
    QSet<qint64> m_clearDisplayed;
    // The shown room's cleared mark (RoundtableReadMarks), as the last
    // rebuild read it: messages through it are hidden.
    qint64 m_clearedThrough = 0;
    QPointer<QLabel> m_noMessages;
    QHash<qint64, KeptRow> m_keptMessageRows;
    // The band list as the panel shows it: which rooms, and how many are in
    // each. A summary's readings and last-heard time change on every report.
    QString m_roomsSignature;
    QString roomsSignature() const;
    QFrame* makeTurnRow(QWidget* body, const QJsonObject& room, const QJsonObject& turn, bool canName);
    QFrame* makeMessageRow(QWidget* body, const QJsonObject& room, const QJsonObject& message,
                           bool isMine, bool mention, bool folded, bool retained);

    QTimer m_tick;
    // The talker's keyed-time labels, found once after each talker rebuild
    // (rebuildTalker) instead of with findChildren on every tick.
    QList<QPointer<QLabel>> m_keyedTimeLabels;
    bool m_keyedTimeLabelsStale = true;
    bool m_settingBox = false;
    bool m_subscribing = false;
    QString m_failedContext;
    // The room width the sections were last built for, and a rebuild for a
    // new one waiting for the event loop.
    int m_fittedWidth = 0;
    bool m_refitQueued = false;
    // The read bar's second line, for Back to my slice when one line does
    // not fit.
    QWidget* m_readBack = nullptr;
    QPushButton* m_readTune = nullptr;
    void updateReadTune();
    bool m_tuneAllowed = true;
    QWidget* m_readBackSeparator = nullptr;
    QHBoxLayout* m_readFirstLine = nullptr;
    QHBoxLayout* m_readSecondLine = nullptr;
    // The count on a line of its own under the header row, when even two
    // lines beside the frequency would not fit (fitCount).
    QPointer<QLabel> m_countBelow;
    // The mode tag sits in the header row, or beside the count below it
    // when the row would not fit even without the count (fitCount).
    QPointer<QLabel> m_modeInline;
    QPointer<QLabel> m_modeBelow;
};

} // namespace NereusSDR
