// no-port-check: NereusSDR-original.
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// tests/tst_roundtable_panel.cpp  (NereusSDR)
//   2026-11-16: appletPausesWhileTheSlicePlaysThePast. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
// =================================================================
//
// RoundtablePanel (Roundtable design 11.1, 11.2 Panel) over a window's
// RoundtableModel posed from the Core's `roundtable` object, on a test
// clock: the order of the sections, the readings (nearest first, AWAY,
// stale past 20 s with an amber age), earlier turns and Name, the read bar
// and Tune A here, the keyed TX line, the connection line's states, Send
// while not live, drafts, the counter, Not sent and Try again, the message
// menus, the mute fold, the new and mention pills, following at the end,
// and the keyboard. The applet: it follows the active slice, Tune A here
// tunes that slice, tuning it anywhere goes back to following it, and
// Archive opens the web sign-in link. The pop-out window: its three shapes
// by width, the Wide preset and the saved geometry, the close box docking
// the panel back (a close from code does not), Put it back here through
// the applet panel, and the room list's keyboard.
//
// =================================================================
// Modification history (NereusSDR):
//   2027-01-01 - The callsign this radio decoded on an unknown turn. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-31 - The window lists a frequency under its band. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-31 - The digital voice modes' purple is a data color. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Test scoped slice ownership and portable mentions.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-19 - Cover read gaps, retuning and arrivals during Clear.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-18: A read message stays read when the room shows again and its
//               history comes late; Clear hides the messages here only.
//               Brian Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.5.
//   2026-12-16 - Integrate Roundtable chat, zoom and unread alerts with Live Desk.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-14 - Exercise the lone listener in Roundtable Live desk.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13 - Exercise the Live desk at the bench dock size.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13 - Fit the Roundtable history to a dedicated dock.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-16: keyingLeavesTheChatWindowWhereItIs. Brian Sutton (W4KZO),
//               AI-assisted via Claude Code / Opus 5.5.
//   2026-12-16: theChatWindowZoomsItsMessages. Brian Sutton (W4KZO),
//               AI-assisted via Claude Code / Opus 5.5.
//   2026-11-26: aHiddenPanelRebuildsNothingOnTheClock. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-30: Approved frequency-first Roundtable desktop surfaces.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-24: Created (Roundtable plan Task 13). J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-24: Roundtable plan Task 15: fitsTheRealAppletColumn, every
//               scene at the applet column's 260 px minimum, a 280 px
//               viewport and the design's 340 px, nothing past the
//               viewport and long callsigns elided with a tooltip.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-25: takesTheWorkspaceLook: with the look on every color the
//               panel writes is a look role (or the slice's own color on
//               its letter badge), with it off the classic one; a slice B
//               room shows B in B's color. The stale age is the look's warn
//               status. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-10-25: aMissingOwnReadingShowsNone: hidden, your own reading of
//               -400 (a cleared slice) shows "none", not S0. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-25: sectionsInOrder takes its two-line width from the header's
//               measured parts, not 340 px; aTenCharacterFrequencyFits: a
//               14.212.000 room fits 260-298 px, the mode moving under the
//               frequency when the row does not fit. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-26: aRoomsRefreshLeavesThePickedRowAlone: a rooms refresh of
//               the same rooms tells accessibility nothing about the pop-out
//               list's rows or pick (JJ's log on PR 657).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26: managedPopOutIsThePopOutContainer replaces
//               managedPopOutOpensTheRoundtableWindow: the container's Pop
//               Out gives Roundtable a pop-out container like every applet;
//               its own window opens from its own arrow (JJ, PR 657).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26: putItBackThroughTheAppletPanel and emptySliceOffersRooms:
//               the own-window button's tooltip and accessible name are
//               "Open in its own window", and its click still opens the
//               own window. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-10-26: aRoomsRefreshLeavesThePickedRowAlone turns accessibility on
//               through the platform when QAccessible::setActive does not
//               (Qt 6.8, Linux CI) and checks it is on, so both halves run
//               there too. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-10-26: aRoomsRefreshLeavesThePickedRowAlone puts the update
//               handler, the accessibility switch and what it heard back
//               on every exit (qScopeGuard); the own-window test checks
//               the panel menu and its button say "Open in its own
//               window". J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <cmath>
#include <functional>

#include <QAccessible>
#include <QApplication>
#include <QClipboard>
#include <QJsonArray>
#include <QFrame>
#include <QMap>
#include <QJsonObject>
#include <QFontMetrics>
#include <QLabel>
#include <QLineEdit>
#include <QLoggingCategory>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
#include <QWheelEvent>
#include <QSet>
#include <QSignalSpy>
#include <QSplitter>
#include <QTemporaryDir>
#include <QToolButton>
#include <QUrl>
#include <QListWidget>
#include <QVBoxLayout>
// The private header brings in macOS's MacTypes.h and its `Style` typedef,
// so the look's Style constants below are named NereusSDR::Style.
#include <private/qguiapplication_p.h>
#include <qpa/qplatformaccessibility.h>
#include <qpa/qplatformintegration.h>
#include <qpa/qwindowsysteminterface.h>

#include "core/AppSettings.h"
#include "core/ControlRanges.h"
#include "core/roundtable/RoundtableState.h"
#include "core/session/IStationLink.h"
#include "core/WdspTypes.h"
#include "gui/applets/AppletPanelWidget.h"
#include "gui/applets/ModMonitorApplet.h"
#include "gui/applets/RoundtableApplet.h"
#include "gui/applets/RoundtableControlsApplet.h"
#include "gui/containers/ContainerContentHost.h"
#include "gui/containers/ContainerArrangeController.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ContainerManager.h"
#include "gui/containers/ContainerWorkspaceStore.h"
#include "gui/roundtable/RoundtableChatWindow.h"
#include "gui/roundtable/RoundtablePanel.h"
#include "gui/roundtable/RoundtableWindow.h"
#include "gui/StyleConstants.h"
#include "gui/styles/WorkspacePalette.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/RadioModel.h"
#include "models/RoundtableModel.h"
#include "models/RoundtableReadMarks.h"
#include "models/SliceModel.h"

using namespace NereusSDR;

namespace {

constexpr qint64 kNow = 1'800'000'000'000LL;
const QString kRoom = QStringLiteral("lsb-7185000");
const QString kOther = QStringLiteral("lsb-7249000");

qint64 g_now = kNow;

QtMessageHandler g_previousHandler = nullptr;

// The offscreen platform's notes about what it cannot do (raise, grab,
// size hints) and its font aliases are not the panel's; everything else
// goes through.
void quietPlatformNotes(QtMsgType type, const QMessageLogContext& context, const QString& text)
{
    if (text.startsWith(QLatin1String("This plugin does not support"))
        || text.startsWith(QLatin1String("Populating font family aliases"))) {
        return;
    }
    if (g_previousHandler != nullptr) {
        g_previousHandler(type, context, text);
    }
}

class RecordingLink : public IStationLink {
public:
    QStringList calls;
    bool frequency = false;
    CommandOutcome answer{true, QString()};
    QJsonArray historyIds;
    QString historyClientId;

    CommandOutcome requestAddSlice(const QString&) override { return {}; }
    CommandOutcome requestAddSliceOnPan(const QString&) override { return {}; }
    CommandOutcome requestRemoveSlice(int) override { return {}; }
    CommandOutcome requestActiveSlice(int) override { return {}; }
    CommandOutcome requestSliceSampleRate(int, int) override { return {}; }

    bool roundtableAvailable() const override { return true; }
    bool roundtableFrequencyAvailable() const override { return frequency; }
    CommandOutcome requestRoundtableReadAt(qint64 hz, const QString& family) override
    { return note(QStringLiteral("readAt %1 %2").arg(hz).arg(family)); }
    CommandOutcome requestRoundtableUnreadAt(qint64 hz, const QString& family) override
    { return note(QStringLiteral("unreadAt %1 %2").arg(hz).arg(family)); }
    CommandOutcome requestRoundtableHistory(const QJsonArray& ids, const QString& clientId) override
    {
        historyIds = ids;
        historyClientId = clientId;
        return note(QStringLiteral("history"));
    }
    CommandOutcome requestRoundtablePostAt(int slice, qint64 hz, const QString& family,
                                          const QString& text, const QString&) override
    { return note(QStringLiteral("postAt %1 %2 %3 %4").arg(slice).arg(hz).arg(family, text)); }
    CommandOutcome requestRoundtablePost(const QString& roomId, const QString& text,
                                         const QString&) override
    {
        return note(QStringLiteral("post %1 %2").arg(roomId, text));
    }
    CommandOutcome requestRoundtableDelete(const QString& id) override
    {
        return note(QStringLiteral("delete ") + id);
    }
    CommandOutcome requestRoundtableName(const QString& turnId, const QString& callsign) override
    {
        return note(QStringLiteral("name %1 %2").arg(turnId, callsign));
    }
    CommandOutcome requestRoundtableReport(const QString& kind, const QString& target,
                                           const QString& reason) override
    {
        return note(QStringLiteral("report %1 %2 %3").arg(kind, target, reason));
    }
    CommandOutcome requestRoundtableRead(const QString& roomId) override
    {
        return note(QStringLiteral("read ") + roomId);
    }
    CommandOutcome requestRoundtableUnread(const QString& roomId) override
    {
        return note(QStringLiteral("unread ") + roomId);
    }
    CommandOutcome requestRoundtableMute(const QString& callsign) override
    {
        return note(QStringLiteral("mute ") + callsign);
    }
    CommandOutcome requestRoundtableUnmute(const QString& callsign) override
    {
        return note(QStringLiteral("unmute ") + callsign);
    }
    CommandOutcome requestRoundtableMarkMentionRead(qint64 upToMs) override
    {
        return note(QStringLiteral("markMentionRead %1").arg(upToMs));
    }
    CommandOutcome requestRoundtableWebSignIn() override
    {
        return note(QStringLiteral("webSignIn"));
    }

private:
    CommandOutcome note(const QString& call)
    {
        calls.append(call);
        return answer;
    }
};

QJsonObject reading(double dbm, qint64 ageMs)
{
    return QJsonObject{{QStringLiteral("dbm"), dbm}, {QStringLiteral("t"), g_now - ageMs},
                       {QStringLiteral("present"), true}};
}

QJsonObject member(const QString& ref, const QString& callsign, double km, const QJsonValue& rd,
                   bool you = false, bool away = false)
{
    QJsonObject m{{QStringLiteral("ref"), ref},          {QStringLiteral("callsign"), callsign},
                  {QStringLiteral("nth"), 1},            {QStringLiteral("grid"), QStringLiteral("EM73")},
                  {QStringLiteral("offsetHz"), 0},       {QStringLiteral("away"), away},
                  {QStringLiteral("keyed"), false},      {QStringLiteral("you"), you},
                  {QStringLiteral("reading"), rd}};
    if (km >= 0) {
        m.insert(QStringLiteral("km"), km);
    }
    return m;
}

QJsonObject talker(const QString& ref, const QString& callsign)
{
    return QJsonObject{{QStringLiteral("ref"), ref}, {QStringLiteral("callsign"), callsign},
                       {QStringLiteral("nth"), 1}};
}

QJsonObject turn(qint64 id, const QString& kind, const QJsonArray& talkers, qint64 start,
                 const QJsonValue& end, bool mine = false)
{
    return QJsonObject{{QStringLiteral("id"), id},       {QStringLiteral("kind"), kind},
                       {QStringLiteral("talkers"), talkers}, {QStringLiteral("start"), start},
                       {QStringLiteral("end"), end},     {QStringLiteral("names"), QJsonArray{}},
                       {QStringLiteral("mine"), mine}};
}

QJsonObject message(qint64 id, const QString& ref, const QString& callsign, const QString& text,
                    const QString& state = QStringLiteral("shown"))
{
    return QJsonObject{{QStringLiteral("id"), id},     {QStringLiteral("ref"), ref},
                       {QStringLiteral("callsign"), callsign}, {QStringLiteral("nth"), 1},
                       {QStringLiteral("t"), g_now - 60000 + id}, {QStringLiteral("state"), state},
                       {QStringLiteral("text"), text}};
}

QJsonArray members()
{
    return QJsonArray{member(QStringLiteral("me"), QStringLiteral("KG4VCF"), -1, QJsonValue::Null, true),
                      member(QStringLiteral("a"), QStringLiteral("W4ABC"), 640, reading(-73, 2000)),
                      member(QStringLiteral("b"), QStringLiteral("N3XYZ"), 120, reading(-85, 1000)),
                      member(QStringLiteral("c"), QStringLiteral("K9AWY"), 900, reading(-90, 1000),
                             false, true),
                      member(QStringLiteral("t"), QStringLiteral("W1TLK"), 300, reading(-60, 500))};
}

QJsonObject roomOf(const QString& id, const QJsonArray& now, const QJsonArray& earlier,
                   const QJsonArray& messages, const QJsonArray& who = members())
{
    return QJsonObject{{QStringLiteral("type"), QStringLiteral("room")}, {QStringLiteral("id"), id},
                       {QStringLiteral("members"), who},               {QStringLiteral("now"), now},
                       {QStringLiteral("earlier"), earlier},           {QStringLiteral("messages"), messages}};
}

QJsonObject talkingRoom(const QJsonArray& messages = {})
{
    return roomOf(kRoom,
                  QJsonArray{turn(30, QStringLiteral("talking"),
                                  QJsonArray{talker(QStringLiteral("t"), QStringLiteral("W1TLK"))},
                                  g_now - 42000, QJsonValue::Null)},
                  QJsonArray{turn(20, QStringLiteral("unknown"), QJsonArray{}, g_now - 300000,
                                  g_now - 240000),
                             turn(10, QStringLiteral("talking"),
                                  QJsonArray{talker(QStringLiteral("a"), QStringLiteral("W4ABC"))},
                                  g_now - 600000, g_now - 400000)},
                  messages);
}

struct Posed {
    RecordingLink link;
    RoundtableState state;
    RoundtableModel model;

    Posed()
    {
        model.attachStation(&link, &state);
        setLink(RoundtableModel::LinkState::Live);
        state.applyStationValue("sliceRooms", QStringLiteral("{\"0\":\"%1\"}").arg(kRoom));
        QJsonArray rooms{
            QJsonObject{{QStringLiteral("id"), kRoom}, {QStringLiteral("hz"), 7185000},
                        {QStringLiteral("members"), 5}},
            QJsonObject{{QStringLiteral("id"), kOther}, {QStringLiteral("hz"), 7249000},
                        {QStringLiteral("members"), 3}}};
        model.applyRooms(QJsonObject{{QStringLiteral("rooms"), rooms}});
    }

    ~Posed() { model.detach(); }

    void setLink(RoundtableModel::LinkState s, qint64 since = 0)
    {
        state.applyStationValue("linkSince", since);
        state.applyStationValue("linkState", static_cast<int>(s));
    }
};

template <typename T>
T* child(QWidget* root, const QString& name)
{
    return root->findChild<T*>(name);
}

QStringList texts(QWidget* root, const QString& name)
{
    QStringList out;
    for (QLabel* label : root->findChildren<QLabel*>(name)) {
        if (label->isVisibleTo(root)) {
            out.append(label->text());
        }
    }
    return out;
}

int yIn(QWidget* root, QWidget* w)
{
    return w->mapTo(root, QPoint(0, 0)).y();
}

QMenu* openMenu(const QString& name)
{
    for (QWidget* w : QApplication::topLevelWidgets()) {
        if (auto* menu = qobject_cast<QMenu*>(w); menu != nullptr && menu->objectName() == name
                                                  && menu->isVisible()) {
            return menu;
        }
    }
    return nullptr;
}

QAction* actionNamed(QMenu* menu, const QString& text)
{
    for (QAction* action : menu->actions()) {
        if (action->text() == text) {
            return action;
        }
    }
    return nullptr;
}

// The header row's parts as fitCount measures them: everything in the row
// but the count (margins and spacings in), the count on one line and on two,
// and how much of the panel's width is not the room the row has.
struct HeaderFit {
    int row = 0;
    int spacing = 0;
    int oneLine = 0;
    int twoLines = 0;
    int outside = 0;
};

HeaderFit headerFit(QWidget* panel, const QString& oneLine, const QString& twoLines, bool withTag = true)
{
    HeaderFit fit;
    auto* body = panel->findChild<QWidget*>(QStringLiteral("roundtableHeaderBody"));
    auto* freq = panel->findChild<QLabel*>(QStringLiteral("roundtableFrequency"));
    QHBoxLayout* row = nullptr;
    for (int i = 0; i < body->layout()->count(); ++i) {
        auto* candidate = qobject_cast<QHBoxLayout*>(body->layout()->itemAt(i)->layout());
        if (candidate != nullptr && candidate->indexOf(freq) >= 0) {
            row = candidate;
        }
    }
    fit.spacing = row->spacing();
    const QMargins margins = body->layout()->contentsMargins();
    fit.row = margins.left() + margins.right();
    int parts = 0;
    for (const QString& name : {QStringLiteral("roundtableTag"), QStringLiteral("roundtableFrequency"),
                                QStringLiteral("roundtableMode"), QStringLiteral("roundtablePopBtn"),
                                QStringLiteral("roundtableMenuBtn")}) {
        for (QWidget* w : body->findChildren<QWidget*>(name)) {
            const bool tag = name == QLatin1String("roundtableTag");
            if (row->indexOf(w) >= 0 && (tag ? withTag && w->isVisibleTo(body) : true)) {
                fit.row += w->sizeHint().width();
                ++parts;
            }
        }
    }
    fit.row += (parts - 1) * fit.spacing;
    QLabel* count = nullptr;
    for (QLabel* label : panel->findChildren<QLabel*>(QStringLiteral("roundtableCount"))) {
        if (label->isVisibleTo(panel)) {
            count = label;
        }
    }
    count->ensurePolished();
    const QFontMetrics metrics(count->font());
    fit.oneLine = metrics.horizontalAdvance(oneLine);
    for (const QString& line : twoLines.split(QLatin1Char('\n'))) {
        fit.twoLines = std::max(fit.twoLines, metrics.horizontalAdvance(line));
    }
    auto* scroll = panel->findChild<QScrollArea*>(QStringLiteral("roundtableScroll"));
    const int viewport = scroll->viewport()->width();
    const int room = scroll->verticalScrollBar()->isVisible()
                      ? viewport
                      : viewport - panel->style()->pixelMetric(QStyle::PM_ScrollBarExtent);
    fit.outside = panel->width() - room;
    return fit;
}

// Counts the paints a widget gets. 2026-11-26 (needless redraws).
class RepaintCount : public QObject {
public:
    explicit RepaintCount(QWidget* watched) { watched->installEventFilter(this); }
    int paints = 0;
protected:
    bool eventFilter(QObject*, QEvent* event) override {
        if (event->type() == QEvent::Paint) {
            ++paints;
        }
        return false;
    }
};

// The message rows the panel shows, by message id, and whether each is new.
QMap<qint64, bool> shownRows(QWidget* panel)
{
    QMap<qint64, bool> rows;
    for (QFrame* row : panel->findChildren<QFrame*>(QStringLiteral("roundtableMessageRow"))) {
        const QString key = row->property("navKey").toString();
        if (key.startsWith(QLatin1String("m:")) && row->parentWidget() != nullptr) {
            rows.insert(key.mid(2).toLongLong(), row->property("isNew").toBool());
        }
    }
    return rows;
}

void settle()
{
    for (int i = 0; i < 4; ++i) {
        QCoreApplication::processEvents();
    }
}

// Turns the platform's accessibility on or off. Qt 6.11's
// QAccessible::setActive does that; Qt 6.8's (Linux CI) only tells the
// activation observers and leaves QAccessible::isActive() false, so no
// item view sends an event at all. There the platform's own switch is
// set, as Qt's tst_qaccessibility does (tst_cat_remote_setup likewise).
void setAccessibilityActive(bool active)
{
    QAccessible::setActive(active);
    if (QAccessible::isActive() == active) {
        return;
    }
    if (QPlatformAccessibility* platform = QGuiApplicationPrivate::platformIntegration()->accessibility()) {
        platform->setActive(active);
    }
}

// The real MainWindow runs the panel in a managed workspace: a
// container hosts the applet and every Pop Out goes through the
// arrange controller.
struct ManagedWorkspace {
    QTemporaryDir dir;
    AppSettings settings{dir.filePath(QStringLiteral("settings.xml"))};
    ContainerWorkspaceStore store{settings};
    AppletPanelWidget host;
    QWidget pane;
    QSplitter splitter;
    ContainerContentRegistry registry;
    std::unique_ptr<ContainerManager> manager;
    RoundtableApplet* roundtable = nullptr;
    ModMonitorApplet* monitor = nullptr;
    QString roundtableEntry;
    QString monitorEntry;

    explicit ManagedWorkspace(RoundtableModel* model)
    {
        host.setManagedWorkspace(true);
        roundtable = new RoundtableApplet(nullptr, model, nullptr);
        monitor = new ModMonitorApplet(nullptr);
        host.addApplet(roundtable);
        host.addApplet(monitor);
        registry.attachSingleton(QStringLiteral("applet:roundtable"), roundtable);
        registry.attachSingleton(QStringLiteral("applet:mod_monitor"), monitor);
        manager = std::make_unique<ContainerManager>(&pane, &splitter);
        manager->setWorkspaceAdapter(&store, &registry);
        host.setArrangeController(manager->arrangeController());
        WorkspaceDocument d;
        d.mainContainerId = QStringLiteral("main");
        ContainerDocument c;
        c.id = QStringLiteral("main");
        c.layout = ContentLayout::VerticalStack;
        const ContentEntry rt = registry.makeEntry(QStringLiteral("applet:roundtable"));
        const ContentEntry mm = registry.makeEntry(QStringLiteral("applet:mod_monitor"));
        roundtableEntry = rt.id;
        monitorEntry = mm.id;
        c.contents = {rt, mm};
        d.containers = {c};
        ok = manager->commitWorkspace(d, 0).status == CommitStatus::Saved;
        pane.resize(340, 900);
        pane.show();
    }

    ~ManagedWorkspace()
    {
        host.setArrangeController(nullptr);
    }

    bool ok = false;
};

} // namespace

class TstRoundtablePanel : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        g_previousHandler = qInstallMessageHandler(quietPlatformNotes);
        // A radio with no connection says so as its slices tune; not the
        // applet's.
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false\n"
                                                        "nereus.freedv.*.debug=false\n"
                                                        "nereus.container.debug=false"));
        RoundtableModel::setClockForTest([] { return g_now; });
        AppSettings::instance().setValue(QStringLiteral("User/Callsign"), QStringLiteral("KG4VCF"));

    }

    void cleanupTestCase()
    {
        RoundtableModel::setClockForTest({});
        qInstallMessageHandler(g_previousHandler);
    }

    void init()
    {
        g_now = kNow;
        AppSettings::instance().remove(QStringLiteral("Roundtable/SignalFormat"));
        AppSettings::instance().remove(QStringLiteral("Roundtable/MuteList"));
        AppSettings::instance().remove(QStringLiteral("Roundtable/PanelOpensOn"));
        AppSettings::instance().remove(QStringLiteral("Roundtable/EarlierTurnsShown"));
        AppSettings::instance().remove(QLatin1String(RoundtableWindow::kGeometryKey));
        AppSettings::instance().remove(QStringLiteral("AppletroundtableFloating"));
        // Each case starts with no saved read point (RoundtableReadMarks).
        AppSettings::instance().remove(QLatin1String(RoundtableReadMarks::kSettingsKey));
    }

    void exactContextFollowsTuningAndModeWithoutRoomDwell()
    {
        Posed p;
        p.link.frequency = true;
        p.model.applyRooms({{QStringLiteral("frequencyVersion"), 1}, {QStringLiteral("rooms"), p.model.rooms()}});
        RoundtablePanel panel(&p.model);
        panel.followSlice(2);
        panel.setSliceContext(7185123, QStringLiteral("lsb"));
        QCOMPARE(panel.roomId(), QStringLiteral("frequency:lsb-7185123"));
        QVERIFY(p.link.calls.contains(QStringLiteral("readAt 7185123 lsb")));
        auto* box = child<QPlainTextEdit>(&panel, QStringLiteral("roundtableBox"));
        QVERIFY(box);
        box->setPlainText(QStringLiteral("original context draft"));
        const QStringList beforeChat = p.link.calls;
        RoundtableChatWindow chat;
        chat.takePanel(&panel);
        chat.releasePanel();
        QCOMPARE(p.link.calls, beforeChat);
        QCOMPARE(box->toPlainText(), QStringLiteral("original context draft"));
        panel.setSliceContext(7185124, QStringLiteral("lsb"));
        QCOMPARE(box->toPlainText(), QString());
        panel.setSliceContext(7185123, QStringLiteral("lsb"));
        QCOMPARE(box->toPlainText(), QStringLiteral("original context draft"));
        panel.setSliceContext(7185123, QStringLiteral("usb"));
        QCOMPARE(panel.roomId(), QStringLiteral("frequency:usb-7185123"));
        QCOMPARE(box->toPlainText(), QString());
        panel.setSliceContext(7185123, QStringLiteral("lsb"));
        panel.followSlice(1);
        QCOMPARE(box->toPlainText(), QString());
        panel.followSlice(2);
        QCOMPARE(box->toPlainText(), QStringLiteral("original context draft"));
    }

    void rapidTuningDefersOnlyEarlierTurns()
    {
        Posed p;
        p.link.frequency = true;
        p.model.applyRooms({{QStringLiteral("frequencyVersion"), 1}, {QStringLiteral("rooms"), p.model.rooms()}});
        RoundtablePanel panel(&p.model);
        panel.followSlice(2);
        panel.setSliceContext(14230000, QStringLiteral("usb"));
        auto* earlier = child<QWidget>(&panel, QStringLiteral("roundtableEarlier"));
        QVERIFY(earlier);
        panel.setSliceContext(14230100, QStringLiteral("usb"));
        QVERIFY(!earlier->isHidden());
        for (int hz = 14230200; hz <= 14232000; hz += 100) {
            panel.setSliceContext(hz, QStringLiteral("usb"));
            QCOMPARE(panel.roomId(), QStringLiteral("frequency:usb-%1").arg(hz));
            QVERIFY(earlier->isHidden());
        }
        QTRY_VERIFY(!earlier->isHidden());
        QCOMPARE(panel.roomId(), QStringLiteral("frequency:usb-14232000"));
    }

    void refusedAutomaticFrequencyReadWaitsForExplicitRetry()
    {
        Posed p;
        p.link.frequency = true;
        const QJsonObject directory{{QStringLiteral("frequencyVersion"), 1},
                                    {QStringLiteral("rooms"), p.model.rooms()}};
        p.model.applyRooms(directory);
        RoundtablePanel panel(&p.model);
        panel.followSlice(2);
        panel.setSliceContext(7185123, QStringLiteral("lsb"));
        const QString call = QStringLiteral("readAt 7185123 lsb");
        QCOMPARE(p.link.calls.count(call), 1);
        p.model.applyRefusal(QStringLiteral("readAt"), QStringLiteral("Close another frequency view."),
                             RoundtableModel::frequencyContextId(7185123, QStringLiteral("lsb")));
        QVERIFY(p.model.readingRoomId().isEmpty());
        p.model.applyRooms(directory);
        QCOMPARE(p.link.calls.count(call), 1);
        panel.backToSlice();
        QCOMPARE(p.link.calls.count(call), 2);
    }

    void identicalMessageSurvivesNearbyFrequencySteps()
    {
        Posed p;
        p.link.frequency = true;
        p.model.applyRooms({{"frequencyVersion", 1}, {"rooms", p.model.rooms()}});
        QJsonObject msg = message(92, "a", "W4ABC", "held while tuning");
        msg.insert("hz", 7185100);
        msg.insert("family", "lsb");
        for (const int hz : {7185100, 7185200, 7185300}) {
            QJsonObject room = roomOf(QStringLiteral("lsb-%1").arg(hz), {}, {}, {msg});
            room.insert("view", "frequency");
            room.insert("hz", hz);
            room.insert("family", "lsb");
            p.model.applyRoom(room);
        }
        RoundtablePanel panel(&p.model);
        panel.followSlice(0);
        panel.setSliceContext(7185100, QStringLiteral("lsb"));
        panel.show();
        settle();
        const QPointer<QFrame> row = child<QFrame>(&panel, "roundtableMessageRow");
        QVERIFY(row);
        for (const int hz : {7185200, 7185300}) {
            panel.setSliceContext(hz, QStringLiteral("lsb"));
            settle();
            QVERIFY(row);
            QCOMPARE(child<QFrame>(&panel, "roundtableMessageRow"), row.data());
            QVERIFY(!row->property("retained").toBool());
        }
    }

    void retainedHistoryUpdatesAfterTuningAndRejectsLateRestoration()
    {
        Posed p;
        p.link.frequency = true;
        p.model.applyRooms({{QStringLiteral("frequencyVersion"), 1},
                            {QStringLiteral("rooms"), p.model.rooms()}});
        QJsonObject first = roomOf(QStringLiteral("lsb-7185123"), {}, {},
            {message(91, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("retained secret"))});
        first.insert(QStringLiteral("view"), QStringLiteral("frequency"));
        first.insert(QStringLiteral("hz"), 7185123);
        first.insert(QStringLiteral("family"), QStringLiteral("lsb"));
        p.model.applyRoom(first);
        RoundtablePanel panel(&p.model);
        panel.resize(340, 900);
        panel.followSlice(0);
        panel.setSliceContext(7185123, QStringLiteral("lsb"));
        panel.show();
        settle();
        QVERIFY(texts(&panel, QStringLiteral("roundtableMessageText")).join(' ').contains(QStringLiteral("retained secret")));
        // The old frequency is no longer subscribed, but its received text stays.
        panel.setSliceContext(7200000, QStringLiteral("lsb"));
        panel.refreshNow();
        QCOMPARE(p.link.historyIds, QJsonArray{91});
        const QString request = p.link.historyClientId;
        QVERIFY(!request.isEmpty());
        p.model.applyHistoryResult(request, true,
            {QJsonObject{{QStringLiteral("id"), 91}, {QStringLiteral("state"), QStringLiteral("removed")},
                         {QStringLiteral("text"), QJsonValue::Null}}}, {});
        settle();
        const QString removed = texts(&panel, QStringLiteral("roundtableMessageText")).join(' ');
        QVERIFY(!removed.contains(QStringLiteral("retained secret")));
        QVERIFY(removed.contains(QStringLiteral("Removed"), Qt::CaseInsensitive));
        // A new authoritative tombstone wins over an older in-flight query.
        g_now += 10001;
        panel.refreshNow();
        const QString late = p.link.historyClientId;
        QJsonObject current = first;
        current.insert(QStringLiteral("messages"),
            QJsonArray{message(91, QStringLiteral("a"), QStringLiteral("W4ABC"), {}, QStringLiteral("deleted"))});
        p.model.applyRoom(current);
        p.model.applyHistoryResult(late, true,
            {QJsonObject{{QStringLiteral("id"), 91}, {QStringLiteral("state"), QStringLiteral("shown")},
                         {QStringLiteral("text"), QStringLiteral("retained secret")}}}, {});
        settle();
        QVERIFY(!texts(&panel, QStringLiteral("roundtableMessageText")).join(' ').contains(QStringLiteral("retained secret")));
        // Hidden anonymous browsing is connected read-only, not offline.
        p.setLink(RoundtableModel::LinkState::Hidden);
        const QString previous = p.link.historyClientId;
        panel.refreshNow();
        QVERIFY(p.link.historyClientId != previous);
        p.model.applyHistoryResult(p.link.historyClientId, true,
            {QJsonObject{{QStringLiteral("id"), 91}, {QStringLiteral("state"), QStringLiteral("deleted")},
                         {QStringLiteral("text"), QJsonValue::Null}}}, {});
        settle();
        QVERIFY(texts(&panel, QStringLiteral("roundtableHistoryStatus")).isEmpty());
        // Losing capabilities and record snapshots must not hide received text.
        current.insert(QStringLiteral("messages"),
            QJsonArray{message(93, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("offline retained message"))});
        panel.setSliceContext(7185123, QStringLiteral("lsb"));
        p.model.applyRoom(current);
        p.setLink(RoundtableModel::LinkState::Offline);
        p.link.frequency = false;
        p.model.clearStationRooms();
        settle();
        QVERIFY(texts(&panel, QStringLiteral("roundtableMessageText")).join(' ').contains(QStringLiteral("offline retained message")));
        QVERIFY(texts(&panel, QStringLiteral("roundtableHistoryStatus")).join(' ').contains(QStringLiteral("offline")));
    }

    void refusedFrequencySendRestoresOnlyItsOriginalDraft()
    {
        Posed p;
        p.link.frequency = true;
        p.model.applyRooms({{QStringLiteral("frequencyVersion"), 1}, {QStringLiteral("rooms"), p.model.rooms()}});
        RoundtablePanel panel(&p.model);
        panel.followSlice(2);
        panel.setSliceContext(7185123, QStringLiteral("lsb"));
        panel.show();
        settle();
        auto* box = child<QPlainTextEdit>(&panel, QStringLiteral("roundtableBox"));
        auto* send = child<QPushButton>(&panel, QStringLiteral("roundtableSendBtn"));
        QVERIFY(box && send);
        box->setPlainText(QStringLiteral("context frozen text"));
        p.link.answer = {false, QStringLiteral("stale context")};
        QTest::mouseClick(send, Qt::LeftButton);
        QVERIFY(p.link.calls.contains(QStringLiteral("postAt 2 7185123 lsb context frozen text")));
        QCOMPARE(box->toPlainText(), QStringLiteral("context frozen text"));
        p.link.answer = {true, QString()};
        panel.setSliceContext(7185124, QStringLiteral("lsb"));
        QCOMPARE(box->toPlainText(), QString());
        panel.setSliceContext(7185123, QStringLiteral("lsb"));
        QCOMPARE(box->toPlainText(), QStringLiteral("context frozen text"));
    }

    void frequencyReportsJoinLastTurnAndKeepSenderHistory()
    {
        Posed p;
        p.link.frequency = true;
        p.model.applyRooms({{QStringLiteral("frequencyVersion"), 1}, {QStringLiteral("rooms"), p.model.rooms()}});
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1400);
        panel.followSlice(0);
        panel.setSliceContext(7185123, QStringLiteral("lsb"));
        QJsonObject heard = member(QStringLiteral("a"), QStringLiteral("W4ABC"), 128,
                                   QJsonObject{{QStringLiteral("turn"), 30}, {QStringLiteral("dbm"), -73},
                                               {QStringLiteral("t"), g_now - 2000}, {QStringLiteral("present"), true}});
        heard.insert(QStringLiteral("sourceRoom"), kOther);
        heard.insert(QStringLiteral("bearingDeg"), 82);
        QJsonObject wrong = member(QStringLiteral("a"), QStringLiteral("N3XYZ"), 42,
                                   QJsonObject{{QStringLiteral("turn"), 29}, {QStringLiteral("dbm"), -85},
                                               {QStringLiteral("t"), g_now - 1000}});
        wrong.insert(QStringLiteral("sourceRoom"), kRoom);
        QJsonObject msg = message(77, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("retained text"));
        msg.insert(QStringLiteral("hz"), 7185123);
        msg.insert(QStringLiteral("family"), QStringLiteral("lsb"));
        QJsonObject view = roomOf(QStringLiteral("lsb-7185123"), {},
            QJsonArray{turn(30, QStringLiteral("talking"),
                QJsonArray{talker(QStringLiteral("t"), QStringLiteral("W1TLK"))},
                g_now - 30000, g_now - 1000)}, QJsonArray{msg}, QJsonArray{heard, wrong});
        view.insert(QStringLiteral("view"), QStringLiteral("frequency"));
        p.model.applyRoom(view);
        panel.show();
        settle();
        QCOMPARE(panel.findChildren<QFrame*>(QStringLiteral("roundtableReadingRow")).size(), 1);
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")), QStringList{QStringLiteral("-73")});
        auto* signalButton = child<QPushButton>(&panel, QStringLiteral("roundtableSignalValue"));
        QVERIFY(signalButton);
        QVERIFY(signalButton->accessibleName().contains(QStringLiteral("W4ABC")));
        QVERIFY(signalButton->accessibleName().contains(QStringLiteral("-73")));
        signalButton->setFocus();
        panel.refreshNow();
        settle();
        signalButton = child<QPushButton>(&panel, QStringLiteral("roundtableSignalValue"));
        QCOMPARE(QApplication::focusWidget(), static_cast<QWidget*>(signalButton));
        QTest::keyClick(signalButton, Qt::Key_Space);
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")), QStringList{QStringLiteral("S9")});
        auto* valueLabel = child<QLabel>(&panel, QStringLiteral("roundtableReadingValue"));
        QVERIFY(valueLabel->testAttribute(Qt::WA_TransparentForMouseEvents));
        signalButton = child<QPushButton>(&panel, QStringLiteral("roundtableSignalValue"));
        QTest::mouseClick(signalButton, Qt::LeftButton, Qt::NoModifier, valueLabel->geometry().center());
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")), QStringList{QStringLiteral("S9\n-73")});
        const QString bothCapture = qEnvironmentVariable("NEREUS_ROUNDTABLE_CAPTURE_DIR");
        if (!bothCapture.isEmpty()) {
            QVERIFY(panel.grab().save(bothCapture + QStringLiteral("/desktop-frequency-both.png")));
        }
        RoundtablePanel recreated(&p.model);
        recreated.resize(340, 1400);
        recreated.followSlice(0);
        recreated.setSliceContext(7185123, QStringLiteral("lsb"));
        recreated.show();
        settle();
        QCOMPARE(texts(&recreated, QStringLiteral("roundtableReadingValue")), QStringList{QStringLiteral("S9\n-73")});
        auto* reset = child<QPushButton>(&panel, QStringLiteral("roundtableSignalHeading"));
        QTest::mouseClick(reset, Qt::LeftButton);
        auto* format = child<QPushButton>(&panel, QStringLiteral("roundtableSignalHeading"));
        QVERIFY(format);
        QTest::mouseClick(format, Qt::LeftButton);
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")), QStringList{QStringLiteral("S9")});
        format = child<QPushButton>(&panel, QStringLiteral("roundtableSignalHeading"));
        QTest::mouseClick(format, Qt::LeftButton);
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")), QStringList{QStringLiteral("S9\n-73")});
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Roundtable/SignalFormat")).toString(), QStringLiteral("Both"));
        QCOMPARE(heard.value(QStringLiteral("reading")).toObject().value(QStringLiteral("dbm")).toDouble(), -73.0);
        format = child<QPushButton>(&panel, QStringLiteral("roundtableSignalHeading"));
        QTest::mouseClick(format, Qt::LeftButton);
        QVERIFY(texts(&panel, QStringLiteral("roundtableReadingsTitle")).contains(QStringLiteral("HEARD BY")));
        QVERIFY(!texts(&panel, QStringLiteral("roundtableMessageFrequency")).isEmpty());
        const QString capture = qEnvironmentVariable("NEREUS_ROUNDTABLE_CAPTURE_DIR");
        if (!capture.isEmpty()) {
            QVERIFY(panel.grab().save(capture + QStringLiteral("/desktop-frequency-reports.png")));
        }
        for (const QJsonValue& invalid : {QJsonValue(-400.0), QJsonValue(1e100), QJsonValue(QJsonValue::Null)}) {
            QJsonObject invalidReading = heard.value(QStringLiteral("reading")).toObject();
            invalidReading.insert(QStringLiteral("dbm"), invalid);
            heard.insert(QStringLiteral("reading"), invalidReading);
            view.insert(QStringLiteral("members"), QJsonArray{heard, wrong});
            p.model.applyRoom(view);
            settle();
            QTRY_COMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")), QStringList{QStringLiteral("none")});
            QVERIFY(child<QPushButton>(&panel, QStringLiteral("roundtableSignalValue"))->accessibleName().contains(QStringLiteral("none")));
        }
        panel.setSliceContext(7249000, QStringLiteral("lsb"));
        settle();
        auto rows = panel.findChildren<QFrame*>(QStringLiteral("roundtableMessageRow"));
        QVERIFY(!rows.isEmpty());
        QVERIFY(rows.last()->property("retained").toBool());
        if (!capture.isEmpty()) {
            QVERIFY(panel.grab().save(capture + QStringLiteral("/desktop-frequency-panel.png")));
        }
    }

    void browsingDetailsKeepsTheActiveFrequencySubscribed()
    {
        Posed p;
        p.link.frequency = true;
        p.model.applyRooms({{QStringLiteral("frequencyVersion"), 1}, {QStringLiteral("rooms"), p.model.rooms()}});
        RoundtablePanel panel(&p.model);
        panel.followSlice(0);
        panel.setSliceContext(7185123, QStringLiteral("lsb"));
        panel.hide();
        QCOMPARE(p.link.calls.count(QStringLiteral("readAt 7185123 lsb")), 1);
        panel.readRoom(RoundtableModel::frequencyContextId(7249000, QStringLiteral("lsb")));
        QCOMPARE(p.model.readingRoomId(), RoundtableModel::frequencyContextId(7249000, QStringLiteral("lsb")));
        QCOMPARE(p.model.activeFrequencyContext(), RoundtableModel::frequencyContextId(7185123, QStringLiteral("lsb")));
        QCOMPARE(p.link.calls.count(QStringLiteral("unreadAt 7185123 lsb")), 0);
        QCOMPARE(p.link.calls.count(QStringLiteral("readAt 7249000 lsb")), 1);
        panel.backToSlice();
        QCOMPARE(p.link.calls.count(QStringLiteral("unreadAt 7249000 lsb")), 1);
        QCOMPARE(p.link.calls.count(QStringLiteral("readAt 7185123 lsb")), 1);
    }

    // An open inspector holds its read: a tune moves only the slice's own stream, and
    // landing on the read room ends it (overlay design D27).
    void aHeldReadOutlastsATuneAndEndsOnLanding()
    {
        Posed p;
        p.link.frequency = true;
        p.model.applyRooms({{QStringLiteral("frequencyVersion"), 1}, {QStringLiteral("rooms"), p.model.rooms()}});
        RoundtablePanel panel(&p.model);
        panel.followSlice(0);
        panel.setSliceContext(7185123, QStringLiteral("lsb"));
        panel.hide();
        const QString other = RoundtableModel::frequencyContextId(7249000, QStringLiteral("lsb"));
        panel.setHoldRead(true);
        panel.readRoom(other);
        QVERIFY(panel.isReading());

        panel.setSliceContext(7190000, QStringLiteral("lsb"));
        QVERIFY(panel.isReading());
        QCOMPARE(panel.roomId(), other);
        QCOMPARE(p.model.readingRoomId(), other);
        QCOMPARE(p.model.activeFrequencyContext(), RoundtableModel::frequencyContextId(7190000, QStringLiteral("lsb")));
        QCOMPARE(p.link.calls.count(QStringLiteral("unreadAt 7249000 lsb")), 0);
        panel.followSlice(0);
        QVERIFY(panel.isReading());

        panel.setSliceContext(7249000, QStringLiteral("lsb"));
        QVERIFY(!panel.isReading());
        panel.setHoldRead(false);

        // Not held, a tune goes back to the slice as it always has.
        panel.readRoom(RoundtableModel::frequencyContextId(7185123, QStringLiteral("lsb")));
        QVERIFY(panel.isReading());
        panel.setSliceContext(7200000, QStringLiteral("lsb"));
        QVERIFY(!panel.isReading());
    }

    void liveDoubleShowsCurrentParticipantsAndCombinedReceiverRows()
    {
        Posed p;
        p.link.frequency = true;
        p.model.applyRooms({{"frequencyVersion", 1}, {"rooms", p.model.rooms()}});
        QJsonObject a = member(QStringLiteral("a"), QStringLiteral("W1AW"), 10, QJsonValue::Null);
        QJsonObject b = member(QStringLiteral("b"), QStringLiteral("K4ABC"), 20, QJsonValue::Null);
        QJsonObject c = member(QStringLiteral("c"), QStringLiteral("N3XYZ"), 30, QJsonValue::Null);
        for (QJsonObject* person : {&a, &b, &c}) {
            person->insert("sourceRoom", kRoom); person->insert("keyed", true);
            person->insert("hz", 7185123);
        }
        QJsonObject receiver = member(QStringLiteral("rx"), QStringLiteral("VK3ABC/P"), 100,
            QJsonObject{{"present", true}, {"turn", 30}, {"dbm", -61}, {"t", g_now - 1000}});
        receiver.insert("sourceRoom", kRoom);
        QJsonObject overlap = turn(30, QStringLiteral("doubled"), {a, b, c}, g_now - 30000, QJsonValue::Null);
        overlap.insert("sourceRoom", kRoom); overlap.insert("hz", 7185000);
        QJsonObject view = roomOf(QStringLiteral("lsb-7185123"), {overlap}, {}, {}, {a, b, c, receiver});
        view.insert("view", "frequency");
        p.model.applyRoom(view);
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1400); panel.followSlice(0); panel.setSliceContext(7185123, QStringLiteral("lsb"));
        panel.show(); settle();
        QCOMPARE(texts(&panel, QStringLiteral("roundtableTalkerName")).size(), 3);
        QVERIFY(texts(&panel, QStringLiteral("roundtableReadingsTitle")).join(' ').contains(QStringLiteral("COMBINED RF")));
        c.insert("keyed", false);
        c.insert("reading", QJsonObject{{"present", true}, {"turn", 30}, {"dbm", -73}, {"t", g_now - 1000}});
        view.insert("members", QJsonArray{a, b, c, receiver});
        p.model.applyRoom(view); settle();
        QVERIFY(!texts(&panel, QStringLiteral("roundtableTalkerName")).contains(QStringLiteral("N3XYZ")));
        QVERIFY(texts(&panel, QStringLiteral("roundtableReadingCall")).contains(QStringLiteral("N3XYZ")));
        QCOMPARE(panel.findChildren<QFrame*>(QStringLiteral("roundtableReadingRow")).size(), 2);
        view.insert("members", QJsonArray{a, receiver});
        p.model.applyRoom(view); settle();
        QVERIFY(!texts(&panel, QStringLiteral("roundtableTalkerName")).contains(QStringLiteral("K4ABC")));
        QVERIFY(!texts(&panel, QStringLiteral("roundtableTalkerName")).contains(QStringLiteral("N3XYZ")));
        QVERIFY(texts(&panel, QStringLiteral("roundtableDoubleIdentityStatus")).join(' ').contains(QStringLiteral("UPDATING")));
        overlap.insert("end", g_now);
        QJsonObject single = turn(31, QStringLiteral("talking"), {a}, g_now, QJsonValue::Null);
        single.insert("sourceRoom", kRoom); single.insert("hz", 7185123);
        b.insert("keyed", false);
        view.insert("now", QJsonArray{single}); view.insert("earlier", QJsonArray{overlap});
        view.insert("members", QJsonArray{a, b, c, receiver});
        p.model.applyRoom(view); settle();
        QCOMPARE(panel.findChildren<QFrame*>(QStringLiteral("roundtableReadingRow")).size(), 0);
        QVERIFY(!texts(&panel, QStringLiteral("roundtableReadingsTitle")).join(' ').contains(QStringLiteral("COMBINED RF")));
    }

    void reportBurstsPresentTheLeadingAndTrailingSamples()
    {
        Posed p; p.link.frequency = true;
        p.model.applyRooms({{"frequencyVersion", 1}, {"rooms", p.model.rooms()}});
        QJsonObject heard = member(QStringLiteral("a"), QStringLiteral("W4ABC"), 128,
            QJsonObject{{"turn", 30}, {"dbm", -73}, {"t", g_now}, {"present", true}});
        QJsonObject view = roomOf(kRoom, {turn(30, QStringLiteral("talking"),
            {talker(QStringLiteral("t"), QStringLiteral("W1TLK"))}, g_now - 1000, QJsonValue::Null)}, {}, {}, {heard});
        view.insert("view", "frequency");
        p.model.applyRoom(view);
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1400); panel.followSlice(0); panel.setSliceContext(7185000, QStringLiteral("lsb"));
        panel.show(); settle();
        const auto report = [&](int dbm) {
            QJsonObject reading = heard.value("reading").toObject(); reading.insert("dbm", dbm);
            heard.insert("reading", reading); view.insert("members", QJsonArray{heard}); p.model.applyRoom(view);
        };
        report(-74);
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")), QStringList{QStringLiteral("-74")});
        report(-75); report(-76);
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")), QStringList{QStringLiteral("-74")});
        QTRY_COMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")), QStringList{QStringLiteral("-76")});
        heard.insert("callsign", "K4NEW"); view.insert("members", QJsonArray{heard}); p.model.applyRoom(view);
        QVERIFY(texts(&panel, QStringLiteral("roundtableReadingCall")).contains(QStringLiteral("K4NEW")));
    }

    void busyFrequencyReportsKeepReadingControlsAndFocus()
    {
        Posed p;
        p.link.frequency = true;
        p.model.applyRooms({{QStringLiteral("frequencyVersion"), 1},
                            {QStringLiteral("rooms"), p.model.rooms()}});
        QJsonObject heard = member(QStringLiteral("a"), QStringLiteral("W4ABC"), 128,
            QJsonObject{{QStringLiteral("turn"), 30}, {QStringLiteral("dbm"), -73},
                        {QStringLiteral("t"), g_now - 2000}, {QStringLiteral("present"), true}});
        QJsonObject view = roomOf(kRoom,
            {turn(30, QStringLiteral("talking"),
                  {talker(QStringLiteral("t"), QStringLiteral("W1TLK"))},
                  g_now - 30000, QJsonValue::Null)}, {}, {}, {heard});
        view.insert(QStringLiteral("view"), QStringLiteral("frequency"));
        p.model.applyRoom(view);
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1400);
        panel.followSlice(0);
        panel.setSliceContext(7185000, QStringLiteral("lsb"));
        panel.show();
        settle();
        auto* header = child<QWidget>(&panel, QStringLiteral("roundtableHeaderBody"));
        auto* button = child<QPushButton>(&panel, QStringLiteral("roundtableSignalValue"));
        QVERIFY(header && button);
        button->setFocus();
        settle();
        class ChildCounter : public QObject {
        public:
            int additions = 0;
            bool eventFilter(QObject*, QEvent* event) override {
                if (event->type() == QEvent::ChildAdded) { ++additions; }
                return false;
            }
        } headerChanges, readingChanges;
        child<QWidget>(&panel, QStringLiteral("roundtableHeader"))->installEventFilter(&headerChanges);
        child<QWidget>(&panel, QStringLiteral("roundtableReadings"))->installEventFilter(&readingChanges);
        // Ten presentation passes, each following a burst of 100 reports.
        // Explicit presentation boundaries avoid wall-clock FPS assumptions.
        for (int pass = 0; pass < 10; ++pass) {
            for (int report = 0; report < 100; ++report) {
                QJsonObject sample = heard.value(QStringLiteral("reading")).toObject();
                sample.insert(QStringLiteral("dbm"), -73 - (report % 10));
                heard.insert(QStringLiteral("reading"), sample);
                view.insert(QStringLiteral("members"), QJsonArray{heard});
                p.model.applyRoom(view);
            }
            panel.refreshNow();
            settle();
        }
        qInfo("1000 frequency reports / 10 presentation passes: header body additions=%d, reading body additions=%d",
              headerChanges.additions, readingChanges.additions);
        QCOMPARE(headerChanges.additions, 0);
        QCOMPARE(readingChanges.additions, 0);
        QCOMPARE(child<QPushButton>(&panel, QStringLiteral("roundtableSignalValue")), button);
        QCOMPARE(QApplication::focusWidget(), static_cast<QWidget*>(button));
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")), QStringList{QStringLiteral("-82")});
        QVERIFY(button->accessibleName().contains(QStringLiteral("-82")));

        // A later report is presented by the real coalescer without a
        // refreshNow call, a click, a new FFT, or reopening the panel.
        QJsonObject sample = heard.value(QStringLiteral("reading")).toObject();
        sample.insert(QStringLiteral("dbm"), -91);
        heard.insert(QStringLiteral("reading"), sample);
        view.insert(QStringLiteral("members"), QJsonArray{heard});
        p.model.applyRoom(view);
        QTRY_COMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")), QStringList{QStringLiteral("-91")});
        QCOMPARE(headerChanges.additions, 0);
        QCOMPARE(readingChanges.additions, 0);
        QCOMPARE(QApplication::focusWidget(), static_cast<QWidget*>(button));
    }

    void deskIdentifiesLoneListenerReport()
    {
        Posed p;
        p.link.frequency = true;
        p.model.applyRooms({{"frequencyVersion", 1}, {"rooms", p.model.rooms()}});
        QJsonObject reading{{"turn", 30}, {"dbm", -73}, {"t", g_now}, {"present", true}};
        QJsonObject own = member("me", "KG4VCF", -1, reading, true);
        QJsonObject view = roomOf(kRoom, {turn(30, "unknown", {}, g_now - 1000, QJsonValue::Null)},
                                  {}, {}, {own});
        view.insert("view", "frequency");
        p.model.applyRoom(view);
        RoundtablePanel panel(&p.model);
        panel.followSlice(0);
        panel.setSliceContext(7185000, QStringLiteral("lsb"));
        panel.setCompactHistory(true);
        panel.resize(416, 290);
        panel.show();
        settle();
        const auto heading = [&panel] { return texts(&panel, QStringLiteral("roundtableReadingsTitle")); };
        QCOMPARE(heading(), QStringList{QStringLiteral("HEARD BY YOU")});
        QVERIFY(texts(&panel, QStringLiteral("roundtableNobodyElse")).isEmpty());
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingCall")), QStringList{QStringLiteral("KG4VCF")});
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")), QStringList{QStringLiteral("-73")});
        const auto update = [&](const QJsonObject& report) {
            own["reading"] = report;
            view["members"] = QJsonArray{own};
            p.model.applyRoom(view);
        };
        reading["present"] = false;
        update(reading);
        QTRY_COMPARE(heading(), QStringList{QStringLiteral("RECEPTION")});
        reading["present"] = true;
        reading["turn"] = 29;
        update(reading);
        QTRY_VERIFY(texts(&panel, QStringLiteral("roundtableReadingCall")).isEmpty());
        QCOMPARE(heading(), QStringList{QStringLiteral("RECEPTION")});
        reading["turn"] = 30;
        update(reading);
        QTRY_COMPARE(heading(), QStringList{QStringLiteral("HEARD BY YOU")});
        view["members"] = QJsonArray{own, member("other", "W4ABC", 128, reading)};
        p.model.applyRoom(view);
        QTRY_COMPARE(heading(), QStringList{QStringLiteral("HEARD BY · 2")});
    }

    void deskShowsOnlyTheCurrentReceiverAndTurn()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        QJsonObject other = talkingRoom();
        other["id"] = kOther;
        p.model.applyRoom(other);
        RoundtablePanel panel(&p.model);
        panel.followSlice(0);
        panel.setCompactHistory(true);
        panel.resize(400, 270);
        panel.show();
        settle();
        auto* desk = child<QWidget>(&panel, "roundtableDesk");
        auto* signal = child<QLabel>(&panel, "roundtableDeskSignal");
        QVERIFY(desk && signal && desk->isVisible());
        QCOMPARE(signal->text(), QStringLiteral("--"));
        panel.setOwnReading(-85, g_now);
        panel.refreshNow();
        QCOMPARE(signal->text(), QStringLiteral("S7"));
        panel.readRoom(kOther);
        QCOMPARE(signal->text(), QStringLiteral("--"));
        panel.backToSlice();
        QCOMPARE(signal->text(), QStringLiteral("S7"));
        g_now += RoundtablePanel::kStaleReadingMs + 1;
        panel.refreshNow();
        QCOMPARE(signal->text(), QStringLiteral("--"));
        panel.setOwnReading(-73, g_now);
        panel.refreshNow();
        QCOMPARE(signal->text(), QStringLiteral("S9"));
        panel.setPausedForPast(true);
        panel.refreshNow();
        QCOMPARE(signal->text(), QStringLiteral("--"));
        panel.setPausedForPast(false);
        p.model.applyRoom(roomOf(kRoom, {turn(41, "unknown", {}, g_now, QJsonValue::Null)}, {}, {}));
        settle();
        auto* name = child<QLineEdit>(&panel, "roundtableTalkerNameInput");
        QVERIFY(name && name->isVisible());
        name->setText("W1NEW");
        panel.refreshNow();
        QCOMPARE(name->text(), QStringLiteral("W1NEW"));
        p.model.applyRoom(roomOf(kRoom, {turn(42, "talking", {talker("me", "KG4VCF")},
                                             g_now, QJsonValue::Null, true)}, {}, {}));
        settle();
        QVERIFY(!desk->isVisible());
        auto* tx = child<QWidget>(&panel, "roundtableTxLine");
        QVERIFY(tx && tx->isVisible());
        QVERIFY(!child<QScrollArea>(&panel, "roundtableScroll")->isAncestorOf(tx));
    }

    void dockedRoomScrollsOnlyItsHistory()
    {
        const bool before = WorkspacePreview::enabled();
        WorkspacePreview::setEnabledForTest(true);
        const auto restore = qScopeGuard([before] { WorkspacePreview::setEnabledForTest(before); });
        Posed p;
        QJsonArray messages;
        for (int i = 1; i <= 24; ++i) {
            messages.append(message(i, "a", "W4ABC", QStringLiteral("Report %1").arg(i)));
        }
        p.model.applyRoom(talkingRoom(messages));
        QWidget parent;
        RoundtableApplet room(nullptr, &p.model, &parent);
        RoundtableControlsApplet controls(nullptr, &p.model, &parent);
        QWidget tx(&parent);
        ContainerContentRegistry registry;
        registry.attachSingleton("applet:TX", &tx);
        registry.attachSingleton("applet:roundtable", &room);
        registry.attachSingleton("applet:roundtable_controls", &controls);
        ContainerDocument d;
        d.id = "panels";
        d.dockMode = DockMode::PanelDocked;
        d.layout = ContentLayout::VerticalStack;
        d.extensions["tabbedApplets"] = true;
        d.contents = {registry.makeEntry("applet:TX"), registry.makeEntry("applet:roundtable"),
                      registry.makeEntry("applet:roundtable_controls")};
        QMenu menu;
        ContainerContentHost host(registry);
        host.setBannerMenu(&menu);
        host.setContainerHeaderMode(HeaderMode::Hidden);
        host.resize(416, 371);
        host.reconcile(d);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));
        host.revealApplet("applet:roundtable");
        room.panel()->followSlice(0);
        settle();
        auto* outer = host.findChild<QScrollArea*>(QString(), Qt::FindDirectChildrenOnly);
        auto* history = child<QScrollArea>(&room, "roundtableScroll");
        auto* box = child<QPlainTextEdit>(&room, "roundtableBox");
        QVERIFY(outer && history && box);
        auto* desk = child<QWidget>(&room, "roundtableDesk");
        auto* speaker = child<QLabel>(&room, "roundtableDeskSpeaker");
        auto* signal = child<QLabel>(&room, "roundtableDeskSignal");
        auto* toggle = child<QToolButton>(&room, "roundtableEarlierToggle");
        auto* earlier = child<QWidget>(&room, "roundtableEarlier");
        QVERIFY(desk && speaker && signal && toggle && earlier);
        QVERIFY(desk->isVisible() && toggle->isVisible());
        QCOMPARE(speaker->text(), QStringLiteral("W1TLK"));
        QVERIFY(!history->isAncestorOf(desk));
        QVERIFY(!earlier->isVisible());
        room.panel()->setOwnReading(-73, g_now);
        room.panel()->refreshNow();
        settle();
        QCOMPARE(signal->text(), QStringLiteral("S9"));
        toggle->click();
        settle();
        QVERIFY(earlier->isVisible());
        toggle->click();
        settle();
        QVERIFY(!earlier->isVisible());
        box->setPlainText("draft");
        // Allow for platforms with larger native scrollbars and controls.
        const int shortHeight = qMax(246, host.height() - outer->viewport()->height()
                                          + outer->widget()->minimumSizeHint().height());
        for (const QSize size : {QSize(416, 371), QSize(368, shortHeight), QSize(288, 246), QSize(420, 590)}) {
            host.resize(size);
            settle();
            QCOMPARE(outer->verticalScrollBar()->maximum(), 0);
            QVERIFY(history->verticalScrollBar()->maximum() > 0);
            QVERIFY(history->viewport()->height() > 0);
            QVERIFY(box->isVisible() && controls.isVisible());
            QCOMPARE(outer->horizontalScrollBar()->maximum(), 0);
            const QPoint pinned = desk->mapTo(&host, QPoint());
            QVERIFY(host.rect().contains(QRect(pinned, desk->size())));
            const QPoint pos = box->mapTo(&host, QPoint());
            auto* bar = history->verticalScrollBar();
            bar->setValue(bar->value() == 0 ? bar->maximum() : 0);
            settle();
            QCOMPARE(box->mapTo(&host, QPoint()), pos);
            QCOMPARE(desk->mapTo(&host, QPoint()), pinned);
            QVERIFY(desk->isVisible());
            QVERIFY(host.rect().contains(QRect(pos, box->size())));
            QVERIFY(host.rect().contains(QRect(controls.mapTo(&host, QPoint()), controls.size())));
        }
        host.resize(416, 371);
        settle();
        room.createFloatingWindow();
        settle();
        QVERIFY(room.isPoppedOut());
        QVERIFY(!desk->isVisible());
        QVERIFY(!toggle->isVisible());
        QVERIFY(earlier->isVisible());
        QCOMPARE(room.panel()->minimumHeight(), 360);
        room.dockFloatingWindow();
        settle();
        QVERIFY(!room.isPoppedOut());
        QCOMPARE(outer->verticalScrollBar()->maximum(), 0);
        host.revealApplet("applet:TX");
        settle();
        QVERIFY(room.isHidden());
        host.revealApplet("applet:roundtable");
        settle();
        QCOMPARE(box->toPlainText(), "draft");
        QVERIFY(desk->isVisible() && !earlier->isVisible());
        QJsonObject quiet = talkingRoom(messages);
        QJsonObject previous = quiet["now"].toArray().first().toObject();
        previous["end"] = g_now;
        quiet["earlier"] = QJsonArray{previous};
        quiet["now"] = QJsonArray{};
        p.model.applyRoom(quiet);
        settle();
        QCOMPARE(signal->text(), QStringLiteral("--"));
        QVERIFY(!speaker->text().contains("W1TLK"));
        QCOMPARE(texts(&room, QStringLiteral("roundtableReadingsTitle")),
                 QStringList{QStringLiteral("LAST TURN · W1TLK")});
        QCOMPARE(outer->verticalScrollBar()->maximum(), 0);
        d.extensions["autoFit"] = false;
        host.reconcile(d);
        settle();
        QCOMPARE(room.panel()->minimumHeight(), 360);
        QVERIFY(outer->verticalScrollBar()->maximum() > 0);
        d.extensions.remove("autoFit");
        d.extensions.remove("tabbedApplets");
        host.reconcile(d);
        settle();
        QCOMPARE(room.panel()->minimumHeight(), 360);
    }

    void sectionsInOrder()
    {
        Posed p;
        p.model.applyRoom(talkingRoom(QJsonArray{
            message(1, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("good copy"))}));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1400);
        panel.followSlice(0);
        panel.show();
        settle();
        QCOMPARE(panel.roomId(), kRoom);
        QWidget* content = child<QWidget>(&panel, QStringLiteral("roundtableContent"));
        QStringList order{QStringLiteral("roundtableHeader"), QStringLiteral("roundtableConnectionLine"),
                          QStringLiteral("roundtableTalker"), QStringLiteral("roundtableReadings"),
                          QStringLiteral("roundtableEarlier"), QStringLiteral("roundtableMessages")};
        int last = -1;
        for (const QString& name : order) {
            QWidget* w = child<QWidget>(content, name);
            QVERIFY2(w != nullptr && w->isVisible(), qPrintable(name));
            const int y = yIn(content, w);
            QVERIFY2(y > last, qPrintable(name));
            last = y;
        }
        // One scroll, the box pinned below it.
        auto* scroll = child<QScrollArea>(&panel, QStringLiteral("roundtableScroll"));
        auto* footer = child<QWidget>(&panel, QStringLiteral("roundtableFooter"));
        QVERIFY(yIn(&panel, footer) >= yIn(&panel, scroll) + scroll->height() - 1);
        QVERIFY(footer->isAncestorOf(child<QPlainTextEdit>(&panel, QStringLiteral("roundtableBox"))));
        QCOMPARE(texts(&panel, QStringLiteral("roundtableTalkerName")), QStringList{QStringLiteral("W1TLK")});
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingsTitle")),
                 QStringList{QStringLiteral("READINGS OF W1TLK")});
        // Where the row fits the count on two lines but not on one, it takes
        // two; wider, one. The width comes from the header's measured parts,
        // which differ by platform font.
        const HeaderFit fit = headerFit(&panel, QStringLiteral("5 in the room · 1 away"),
                                        QStringLiteral("5 in the room\n1 away"));
        QVERIFY2(fit.twoLines < fit.oneLine, qPrintable(QStringLiteral("%1 %2").arg(fit.twoLines).arg(fit.oneLine)));
        panel.resize(fit.outside + fit.row + fit.spacing + (fit.twoLines + fit.oneLine) / 2, 1400);
        settle();
        settle();
        QCOMPARE(texts(&panel, QStringLiteral("roundtableCount")),
                 QStringList{QStringLiteral("5 in the room\n1 away")});
        panel.resize(600, 1400);
        settle();
        QCOMPARE(texts(&panel, QStringLiteral("roundtableCount")),
                 QStringList{QStringLiteral("5 in the room · 1 away")});
    }

    void readingsNearestFirstAwayAndStale()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1400);
        panel.followSlice(0);
        panel.show();
        settle();
        // The talker and you have no row; nearest first.
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingCall")),
                 (QStringList{QStringLiteral("N3XYZ"), QStringLiteral("W4ABC"), QStringLiteral("K9AWY")}));
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")),
                 (QStringList{QStringLiteral("S7"), QStringLiteral("S9"), QStringLiteral("S6")}));
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingAge")),
                 (QStringList{QStringLiteral("1 s"), QStringLiteral("2 s"), QStringLiteral("1 s")}));
        QCOMPARE(texts(&panel, QStringLiteral("roundtableAwayTag")), QStringList{QStringLiteral("AWAY")});
        QVERIFY(child<QLabel>(&panel, QStringLiteral("roundtableAwayNote")) != nullptr);

        // Past 20 s a row is stale: grey, its age amber.
        g_now += 18500;
        panel.refreshNow();
        int stale = 0;
        for (QWidget* row : panel.findChildren<QWidget*>(QStringLiteral("roundtableReadingRow"))) {
            stale += row->property("stale").toBool() ? 1 : 0;
        }
        QCOMPARE(stale, 1); // W4ABC, 20.5 s old
        for (QWidget* row : panel.findChildren<QWidget*>(QStringLiteral("roundtableReadingRow"))) {
            if (row->property("stale").toBool()) {
                QCOMPARE(row->property("callsign").toString(), QStringLiteral("W4ABC"));
                auto* age = row->findChild<QLabel*>(QStringLiteral("roundtableReadingAge"));
                QVERIFY(age->styleSheet().contains(
                    WorkspacePreview::statusColourName(NereusSDR::Style::kAmberText, "warn")));
                QCOMPARE(age->text(), QStringLiteral("20 s"));
            }
        }
    }

    void aMissingOwnReadingShowsNone()
    {
        // Hidden, your own reading is the NOT SENT row. A cleared slice
        // reads -400: no reading, "none" like every other row, not S0.
        Posed p;
        p.model.applyRoom(talkingRoom());
        p.setLink(RoundtableModel::LinkState::Hidden);
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1400);
        panel.followSlice(0);
        panel.show();
        settle();
        panel.setOwnReading(-400.0, g_now);
        settle();
        QCOMPARE(texts(&panel, QStringLiteral("roundtableNotSentTag")), QStringList{QStringLiteral("NOT SENT")});
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")),
                 (QStringList{QStringLiteral("S7"), QStringLiteral("S9"), QStringLiteral("S6"),
                              QStringLiteral("none")}));
        // A real reading of yours reads as one.
        panel.setOwnReading(-73.0, g_now);
        settle();
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingValue")),
                 (QStringList{QStringLiteral("S7"), QStringLiteral("S9"), QStringLiteral("S6"),
                              QStringLiteral("S9")}));
    }

    void takesTheWorkspaceLook()
    {
        struct LookOff {
            ~LookOff() { WorkspacePreview::setEnabledForTest(false); }
        } restore;
        const QString sliceB = QColor(static_cast<QRgb>(ControlRanges::sliceColour(1))).name();
        QSet<QString> palette;
        for (const auto& e : Workspace::WorkspacePalette::glassAndDepth().entries()) {
            palette.insert(QString::fromLatin1(e.hex));
        }
        // A slice letter badge is in its slice's color, a data color.
        for (const std::uint32_t rgb : ControlRanges::kSliceColours) {
            palette.insert(QColor(static_cast<QRgb>(rgb)).name());
        }
        // So is a digital voice mode's name, as on the flag and the Digital Voice panel.
        palette.insert(QStringLiteral("#a78bfa"));
        static const QRegularExpression hex(QStringLiteral("#[0-9a-fA-F]{6}\\b"));
        for (const bool look : {true, false}) {
            WorkspacePreview::setEnabledForTest(look);
            Posed p;
            // Slice B in the room: B in B's color.
            p.state.applyStationValue("sliceRooms", QStringLiteral("{\"1\":\"%1\"}").arg(kRoom));
            p.model.applyRoom(talkingRoom(QJsonArray{
                message(1, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("good copy"))}));
            RoundtablePanel panel(&p.model);
            panel.resize(340, 1400);
            panel.followSlice(1);
            panel.show();
            settle();
            QCOMPARE(panel.roomId(), kRoom);
            auto* tag = child<QLabel>(&panel, QStringLiteral("roundtableTag"));
            QVERIFY(tag != nullptr);
            QCOMPARE(tag->text(), QStringLiteral("B"));
            QVERIFY2(tag->styleSheet().contains(QStringLiteral("background: %1").arg(sliceB)),
                     qPrintable(tag->styleSheet()));
            QList<QWidget*> widgets{&panel};
            widgets.append(panel.findChildren<QWidget*>());
            QStringList sheets;
            for (QWidget* w : std::as_const(widgets)) {
                sheets.append(w->styleSheet());
            }
            const QString all = sheets.join(QLatin1Char('\n'));
            if (look) {
                // No color of the panel's own outside the look's palette
                // and the slice colors.
                QStringList strays;
                for (QWidget* w : std::as_const(widgets)) {
                    for (auto it = hex.globalMatch(w->styleSheet()); it.hasNext();) {
                        const QString v = it.next().captured(0).toLower();
                        if (!palette.contains(v)) {
                            strays.append(QStringLiteral("%1 in %2").arg(v, w->styleSheet()));
                        }
                    }
                }
                strays.removeDuplicates();
                QVERIFY2(strays.isEmpty(), qPrintable(strays.join(QLatin1Char(' '))));
                // The look's accent, not the classic one.
                QVERIFY(all.contains(QStringLiteral("#4a7ba8")));
                QVERIFY(!all.contains(QLatin1String(NereusSDR::Style::kAccent)));
            } else {
                // The classic look: the classic accent, no workspace one.
                QVERIFY(all.contains(QLatin1String(NereusSDR::Style::kAccent)));
                QVERIFY(!all.contains(QStringLiteral("#4a7ba8")));
            }
        }
    }

    void connectionLineAndSendWhileNotLive()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        RoundtablePanel panel(&p.model);
        panel.resize(340, 900);
        panel.followSlice(0);
        panel.show();
        settle();
        auto* line = child<QLabel>(&panel, QStringLiteral("roundtableConnectionLine"));
        QCOMPARE(line->text(), QStringLiteral("Live · last reading 0 s ago · Legacy room server"));
        auto* box = child<QPlainTextEdit>(&panel, QStringLiteral("roundtableBox"));
        auto* send = child<QPushButton>(&panel, QStringLiteral("roundtableSendBtn"));
        box->setPlainText(QStringLiteral("hello"));
        QVERIFY(send->isEnabled());

        p.setLink(RoundtableModel::LinkState::Reconnecting, g_now - 75000);
        QCOMPARE(line->text(), QStringLiteral("Reconnecting · nothing new for 1 min · Legacy room server"));
        QVERIFY(!send->isEnabled());
        QCOMPARE(box->toPlainText(), QStringLiteral("hello"));
        QVERIFY(box->isEnabled());

        p.setLink(RoundtableModel::LinkState::Offline, 1'800'000'000'000LL - 3600000);
        QVERIFY(line->text().startsWith(QStringLiteral("Offline since ")));
        QVERIFY(line->text().endsWith(QStringLiteral(" UTC · Legacy room server")));
        p.setLink(RoundtableModel::LinkState::Connecting);
        QCOMPARE(line->text(), QStringLiteral("Connecting · Legacy room server"));
        p.setLink(RoundtableModel::LinkState::Hidden);
        QCOMPARE(line->text(), QStringLiteral("You are hidden · Legacy room server"));
        QVERIFY(!send->isEnabled());
        QCOMPARE(box->toPlainText(), QStringLiteral("hello"));
        p.setLink(RoundtableModel::LinkState::Live);
        QVERIFY(send->isEnabled());
    }

    void draftSurvivesArrivalsAndRoomChanges()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        p.model.applyRoom(roomOf(kOther, {}, {}, {}));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 900);
        panel.followSlice(0);
        panel.show();
        settle();
        auto* box = child<QPlainTextEdit>(&panel, QStringLiteral("roundtableBox"));
        box->setPlainText(QStringLiteral("half a thought"));
        p.model.applyRoomDelta(QJsonObject{
            {QStringLiteral("room"), kRoom},
            {QStringLiteral("messages"),
             QJsonArray{message(7, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("hi"))}}});
        settle();
        QCOMPARE(box->toPlainText(), QStringLiteral("half a thought"));
        panel.readRoom(kOther);
        QCOMPARE(panel.roomId(), kOther);
        QCOMPARE(box->toPlainText(), QString());
        box->setPlainText(QStringLiteral("other room"));
        panel.backToSlice();
        QCOMPARE(box->toPlainText(), QStringLiteral("half a thought"));
        panel.readRoom(kOther);
        QCOMPARE(box->toPlainText(), QStringLiteral("other room"));
    }

    void readBarTuneAndBack()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        p.model.applyRoom(roomOf(kOther, {}, {}, {}));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 900);
        panel.followSlice(0);
        panel.show();
        settle();
        auto* bar = child<QWidget>(&panel, QStringLiteral("roundtableReadBar"));
        QVERIFY(!bar->isVisible());
        panel.readRoom(kOther);
        settle();
        QVERIFY(p.link.calls.contains(QStringLiteral("read ") + kOther));
        QVERIFY(bar->isVisible());
        QCOMPARE(child<QLabel>(&panel, QStringLiteral("roundtableReadLabel"))->text(),
                 QStringLiteral("Reading 7.249"));
        QCOMPARE(texts(&panel, QStringLiteral("roundtableTag")), QStringList{QStringLiteral("NOT TUNED HERE")});
        // Reading only: no box to post from.
        QVERIFY(!child<QPlainTextEdit>(&panel, QStringLiteral("roundtableBox"))->isEnabled());
        QCOMPARE(child<QLabel>(&panel, QStringLiteral("roundtableHint"))->text(),
                 QStringLiteral("Tune a slice here to post. You can read everything."));

        QSignalSpy tune(&panel, &RoundtablePanel::tuneRequested);
        child<QPushButton>(&panel, QStringLiteral("roundtableTuneHereBtn"))->click();
        QCOMPARE(tune.size(), 1);
        QCOMPARE(tune.at(0).at(0).toLongLong(), 7249000LL);
        QCOMPARE(tune.at(0).at(1).toString(), QStringLiteral("lsb"));

        child<QPushButton>(&panel, QStringLiteral("roundtableBackBtn"))->click();
        QVERIFY(!panel.isReading());
        QCOMPARE(panel.roomId(), kRoom);
        QVERIFY(p.link.calls.contains(QStringLiteral("unread ") + kOther));
        QVERIFY(!bar->isVisible());
    }

    // The 1 s tick runs only while the panel is shown: hidden, nothing is
    // rebuilt on the clock; shown again, it catches up at once. Shown, the
    // talker and readings keep their widgets while their data stands.
    void aHiddenPanelRebuildsNothingOnTheClock()
    {
        Posed p;
        p.model.applyRoom(roomOf(kRoom,
                                 QJsonArray{turn(40, QStringLiteral("talking"),
                                                 QJsonArray{talker(QStringLiteral("me"), QStringLiteral("KG4VCF"))},
                                                 g_now - 65000, QJsonValue::Null, true)},
                                 {}, {}, members()));
        RoundtablePanel panel(&p.model);
        QVERIFY(!panel.refreshTickActiveForTest());
        panel.resize(340, 900);
        panel.followSlice(0);
        panel.show();
        settle();
        QVERIFY(panel.refreshTickActiveForTest());
        QCOMPARE(texts(&panel, QStringLiteral("roundtableKeyedTime")).value(0), QStringLiteral("1:05"));
        QWidget* txBody = child<QWidget>(&panel, QStringLiteral("roundtableTxLineBody"));
        QLabel* keyedTime = child<QLabel>(&panel, QStringLiteral("roundtableKeyedTime"));
        const QList<QFrame*> readingRows = panel.findChildren<QFrame*>(QStringLiteral("roundtableReadingRow"));
        QVERIFY(!readingRows.isEmpty());

        // Shown, the clock moves only the keyed time; nothing is rebuilt.
        for (int tick = 0; tick < 10; ++tick) {
            g_now += 1000;
            panel.refreshNow();
        }
        QCOMPARE(child<QWidget>(&panel, QStringLiteral("roundtableTxLineBody")), txBody);
        QCOMPARE(child<QLabel>(&panel, QStringLiteral("roundtableKeyedTime")), keyedTime);
        QCOMPARE(panel.findChildren<QFrame*>(QStringLiteral("roundtableReadingRow")), readingRows);
        QCOMPARE(keyedTime->text(), QStringLiteral("1:15"));

        // Hidden, the tick stops: ten seconds pass and nothing changes.
        panel.hide();
        QVERIFY(!panel.refreshTickActiveForTest());
        g_now += 10000;
        settle();
        QCOMPARE(keyedTime->text(), QStringLiteral("1:15"));
        QCOMPARE(child<QWidget>(&panel, QStringLiteral("roundtableTxLineBody")), txBody);

        // Shown again, it catches up without waiting for a tick.
        panel.show();
        settle();
        QVERIFY(panel.refreshTickActiveForTest());
        QCOMPARE(keyedTime->text(), QStringLiteral("1:25"));
        QCOMPARE(child<QWidget>(&panel, QStringLiteral("roundtableTxLineBody")), txBody);
    }

    void keyedShowsReadingsOfYou()
    {
        Posed p;
        QJsonArray who = members();
        // Their readings of you while you transmit.
        p.model.applyRoom(roomOf(kRoom,
                                 QJsonArray{turn(40, QStringLiteral("talking"),
                                                 QJsonArray{talker(QStringLiteral("me"), QStringLiteral("KG4VCF"))},
                                                 g_now - 65000, QJsonValue::Null, true)},
                                 {}, {}, who));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 900);
        panel.followSlice(0);
        panel.show();
        settle();
        QVERIFY(child<QWidget>(&panel, QStringLiteral("roundtableTxLine"))->isVisible());
        QVERIFY(!child<QWidget>(&panel, QStringLiteral("roundtableHeader"))->isVisible());
        QVERIFY(!child<QWidget>(&panel, QStringLiteral("roundtableTalker"))->isVisible());
        QVERIFY(!child<QLabel>(&panel, QStringLiteral("roundtableConnectionLine"))->isVisible());
        QCOMPARE(texts(&panel, QStringLiteral("roundtableTxText")),
                 QStringList{QStringLiteral("You · 4 hear you")});
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingsTitle")),
                 QStringList{QStringLiteral("READINGS OF YOU")});
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingCall")).size(), 4);
        QCOMPARE(texts(&panel, QStringLiteral("roundtableKeyedTime")).value(0), QStringLiteral("1:05"));
        g_now += 2000;
        panel.refreshNow();
        QCOMPARE(texts(&panel, QStringLiteral("roundtableKeyedTime")).value(0), QStringLiteral("1:07"));
        // Not live while keyed: the connection line comes back.
        p.setLink(RoundtableModel::LinkState::Reconnecting, g_now);
        QVERIFY(child<QLabel>(&panel, QStringLiteral("roundtableConnectionLine"))->isVisible());
    }

    void dockMessagesKeepTheLiveDeskAndComposer()
    {
        AppSettings::instance().setValue(QStringLiteral("Roundtable/MuteList"), QStringLiteral("N3XYZ"));
        AppSettings::instance().remove(QStringLiteral("Roundtable/MessagesAlertColor"));
        Posed p;
        p.model.applyRoom(talkingRoom());
        RoundtableApplet applet(nullptr, &p.model, nullptr);
        applet.setCompactDock(true);
        RoundtablePanel* panel = applet.panel();
        panel->followSlice(0);
        applet.resize(416, 371);
        applet.show();
        settle();
        auto* desk = child<QWidget>(panel, "roundtableDesk");
        auto* button = child<QPushButton>(panel, "roundtableDockMessages");
        auto* box = child<QPlainTextEdit>(panel, "roundtableBox");
        auto* signal = child<QLabel>(panel, "roundtableDeskSignal");
        QVERIFY(desk && button && box && signal && button->isVisible());
        const int compactHeight = box->height();
        QSignalSpy arrived(panel, &RoundtablePanel::messageArrived);
        QJsonArray messages{message(1, "me", "KG4VCF", "own"), message(2, "b", "N3XYZ", "muted")};
        p.model.applyRoom(talkingRoom(messages));
        settle();
        QCOMPARE(arrived.size(), 0);
        QVERIFY(!panel->messagesUnread());
        messages.append(message(3, "a", "W4ABC", "hello"));
        p.model.applyRoom(talkingRoom(messages));
        QTRY_COMPARE(arrived.size(), 1);
        QVERIFY(button->styleSheet().contains(QStringLiteral("#e8a33d")));

        box->setPlainText(QStringLiteral("my draft"));
        p.link.calls.clear();
        button->click();
        settle();
        auto* chat = applet.findChild<RoundtableChatWindow*>();
        QVERIFY(chat && chat->isVisible());
        QVERIFY(!panel->messagesUnread());
        QVERIFY(panel->isVisible() && desk->isVisible());
        QVERIFY(!child<QWidget>(&applet, "roundtablePoppedNote")->isVisible());
        QVERIFY(!child<QWidget>(chat, "roundtableDesk"));
        QCOMPARE(child<QPlainTextEdit>(chat, "roundtableBox"), box);
        QCOMPARE(box->toPlainText(), QStringLiteral("my draft"));
        panel->setOwnReading(-73, g_now);
        panel->refreshNow();
        QCOMPARE(signal->text(), QStringLiteral("S9"));
        messages.append(message(4, "a", "W4ABC", "again"));
        p.model.applyRoom(talkingRoom(messages));
        QTRY_VERIFY(panel->messagesUnread());
        QTest::mouseClick(box->viewport(), Qt::LeftButton);
        QVERIFY(!panel->messagesUnread());
        button->click();
        settle();
        QCOMPARE(child<QPlainTextEdit>(panel, "roundtableBox"), box);
        QCOMPARE(box->height(), compactHeight);
        button->click();
        settle();
        QVERIFY(p.link.calls.isEmpty());
        QTest::keyClick(box, Qt::Key_Return);
        QCOMPARE(p.link.calls, QStringList{QStringLiteral("post %1 my draft").arg(kRoom)});
        QVERIFY(box->toPlainText().isEmpty());
        applet.closeChat(true);
        QVERIFY(!applet.isChatOpen());
    }

    // In the chat window (chat only) the top of the scroll is the oldest
    // message: keying leaves the messages where they were.
    void keyingLeavesTheChatWindowWhereItIs()
    {
        Posed p;
        QJsonArray many;
        for (int i = 1; i <= 40; ++i) {
            many.append(message(i, QStringLiteral("a"), QStringLiteral("W4ABC"),
                                QStringLiteral("message number %1").arg(i)));
        }
        p.model.applyRoom(talkingRoom(many));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 300);
        panel.followSlice(0);
        panel.show();
        settle();
        RoundtableChatWindow chat;
        chat.takePanel(&panel);
        chat.show();
        settle();
        QScrollBar* bar = child<QScrollArea>(&chat, QStringLiteral("roundtableMessagesScroll"))->verticalScrollBar();
        QVERIFY(bar->maximum() > 0);
        QTRY_COMPARE(bar->value(), bar->maximum());

        // Keying scrolls the room to its live readings, leaving chat alone.
        p.model.applyRoom(roomOf(kRoom,
                                 QJsonArray{turn(40, QStringLiteral("talking"),
                                                 QJsonArray{talker(QStringLiteral("me"), QStringLiteral("KG4VCF"))},
                                                 g_now - 5000, QJsonValue::Null, true)},
                                 {}, many));
        settle();
        QVERIFY(panel.property("roundtableKeyed").toBool());
        QVERIFY(bar->value() > 0);
        QCOMPARE(bar->value(), bar->maximum());
    }

    // The chat window's zoom, as a browser's: the messages and the box grow
    // and shrink in 10% steps between 70% and 200%, by its methods and by
    // Ctrl with the wheel, the zoom is kept for the next window, and the
    // panel goes back to its usual size in the container.
    void theChatWindowZoomsItsMessages()
    {
        AppSettings::instance().remove(QLatin1String(RoundtableChatWindow::kTextScaleKey));
        Posed p;
        p.model.applyRoom(talkingRoom(QJsonArray{
            message(1, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("one"))}));
        RoundtablePanel panel(&p.model);
        panel.followSlice(0);
        RoundtableChatWindow chat;
        chat.takePanel(&panel);
        chat.show();
        settle();
        const auto textSize = [&chat]() {
            return child<QLabel>(&chat, QStringLiteral("roundtableMessageText"))->styleSheet();
        };
        QVERIFY(textSize().contains(QStringLiteral("font-size: 12px")));
        const int boxHeight = child<QPlainTextEdit>(&chat, QStringLiteral("roundtableBox"))->height();

        chat.zoomIn();
        chat.zoomIn();
        settle();
        QVERIFY(std::abs(chat.textScale() - 1.2) < 1e-6);
        QVERIFY(std::abs(panel.textScale() - 1.2) < 1e-6);
        QVERIFY(textSize().contains(QStringLiteral("font-size: 14px")));
        QVERIFY(child<QPlainTextEdit>(&chat, QStringLiteral("roundtableBox"))->height() > boxHeight);
        QCOMPARE(AppSettings::instance().value(QLatin1String(RoundtableChatWindow::kTextScaleKey)).toString(),
                 QStringLiteral("1.2"));

        // Ctrl with the wheel over the messages: a step for each notch, and
        // half a notch twice is one.
        QWidget* viewport = child<QScrollArea>(&chat, QStringLiteral("roundtableMessagesScroll"))->viewport();
        const auto wheel = [viewport](int delta) {
            QWheelEvent event(QPointF(10, 10), viewport->mapToGlobal(QPointF(10, 10)), QPoint(), QPoint(0, delta),
                              Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(viewport, &event);
        };
        QSignalSpy seen(&chat, &RoundtableChatWindow::seen);
        wheel(-120);
        QCOMPARE(seen.size(), 1);
        QVERIFY(std::abs(chat.textScale() - 1.1) < 1e-6);
        wheel(60);
        QVERIFY(std::abs(chat.textScale() - 1.1) < 1e-6);
        wheel(60);
        QVERIFY(std::abs(chat.textScale() - 1.2) < 1e-6);

        // The ends hold.
        for (int i = 0; i < 20; ++i) { chat.zoomIn(); }
        QVERIFY(std::abs(chat.textScale() - RoundtableChatWindow::kMaxTextScale) < 1e-6);
        for (int i = 0; i < 30; ++i) { chat.zoomOut(); }
        QVERIFY(std::abs(chat.textScale() - RoundtableChatWindow::kMinTextScale) < 1e-6);
        chat.resetZoom();
        QVERIFY(std::abs(chat.textScale() - 1.0) < 1e-6);
        settle();
        QVERIFY(textSize().contains(QStringLiteral("font-size: 12px")));

        // The next window opens at the zoom this one left.
        chat.zoomIn();
        RoundtableChatWindow next;
        QVERIFY(std::abs(next.textScale() - 1.1) < 1e-6);

        // Back in the container, the usual size.
        QCOMPARE(chat.releasePanel(), &panel);
        QVERIFY(std::abs(panel.textScale() - 1.0) < 1e-6);
        AppSettings::instance().remove(QLatin1String(RoundtableChatWindow::kTextScaleKey));
    }

    void earlierTurnsAndName()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1400);
        panel.followSlice(0);
        panel.show();
        settle();
        QCOMPARE(texts(&panel, QStringLiteral("roundtableTurnWho")),
                 (QStringList{QStringLiteral("Unknown"), QStringLiteral("W4ABC")}));
        auto names = panel.findChildren<QPushButton*>(QStringLiteral("roundtableTurnNameBtn"));
        QCOMPARE(names.size(), 1);
        QVERIFY(names.first()->isEnabled());
        names.first()->click();
        settle();
        auto* input = child<QLineEdit>(&panel, QStringLiteral("roundtableNameInput"));
        QVERIFY(input != nullptr);
        QVERIFY(input->hasFocus());
        QTest::keyClicks(input, QStringLiteral("k1abc"));
        QTest::keyClick(input, Qt::Key_Return);
        QVERIFY(p.link.calls.contains(QStringLiteral("name 20 K1ABC")));
        settle();
        QVERIFY(child<QLineEdit>(&panel, QStringLiteral("roundtableNameInput")) == nullptr);

        // Not tuned here, Name is off.
        p.model.applyRoom(roomOf(kOther, {},
                                 QJsonArray{turn(50, QStringLiteral("unknown"), {}, g_now - 9000,
                                                 g_now - 5000)},
                                 {}));
        panel.readRoom(kOther);
        settle();
        names = panel.findChildren<QPushButton*>(QStringLiteral("roundtableTurnNameBtn"));
        QCOMPARE(names.size(), 1);
        QVERIFY(!names.first()->isEnabled());
        QCOMPARE(names.first()->toolTip(), QStringLiteral("Tune a slice here to name a turn"));
    }

    // The callsign, the mode and where the name is from, live and ended, and
    // Name as it was. A known talker takes its place with no such line.
    void aNameThisRadioDecodedStandsForUnknown()
    {
        const QString note = QStringLiteral("Decoded by your radio · not on Roundtable");
        const QString spoken = QStringLiteral("VA3WTB, PACE V1, decoded by your radio");
        const QJsonObject name{{"callsign", "VA3WTB"}, {"mode", "PACE V1"}};
        const QString dir = qEnvironmentVariable("NEREUS_ROUNDTABLE_CAPTURE_DIR");
        const auto capture = [&dir](RoundtablePanel& panel, const char* stem) {
            if (!dir.isEmpty()) { QVERIFY(panel.grab().save(dir + QLatin1Char('/') + QLatin1String(stem) + ".png")); }
        };
        QJsonObject live = turn(31, QStringLiteral("unknown"), {}, g_now - 9000, QJsonValue::Null);
        live.insert("decoded", name);
        QJsonObject ended = turn(20, QStringLiteral("unknown"), {}, g_now - 300000, g_now - 240000);
        for (const bool compact : {false, true}) {
            Posed p;
            RoundtablePanel panel(&p.model);
            panel.setCompactHistory(compact);
            panel.resize(340, 700);
            panel.followSlice(0);
            panel.show();
            QJsonObject plain = live;
            plain.remove("decoded");
            p.model.applyRoom(roomOf(kRoom, {plain}, {ended}, {}));
            settle();
            const QString big = compact ? QStringLiteral("roundtableDeskSpeaker") : QStringLiteral("roundtableTalkerName");
            QTRY_COMPARE(texts(&panel, big), QStringList{compact ? QStringLiteral("Unknown") : QStringLiteral("? Unknown")});
            QVERIFY(texts(&panel, QStringLiteral("roundtableDecodedNote")).isEmpty());

            p.model.applyRoom(roomOf(kRoom, {live}, {ended}, {}));
            settle();
            QTRY_COMPARE(texts(&panel, big), QStringList{QStringLiteral("VA3WTB")});
            QCOMPARE(child<QLabel>(&panel, big)->accessibleName(), spoken);
            QCOMPARE(texts(&panel, compact ? QStringLiteral("roundtableDeskVoice") : QStringLiteral("roundtableTalkerVoice")),
                     QStringList{QStringLiteral("PACE V1")});
            QCOMPARE(texts(&panel, QStringLiteral("roundtableDecodedNote")), QStringList{note});
            auto* input = child<QLineEdit>(&panel, QStringLiteral("roundtableTalkerNameInput"));
            QVERIFY(input != nullptr && input->isEnabled());
            capture(panel, compact ? "panel-compact-decoded" : "panel-decoded");

            QJsonObject known = live;
            known.remove("decoded");
            known.insert("kind", "talking");
            known.insert("talkers", QJsonArray{talker(QStringLiteral("t"), QStringLiteral("W1TLK"))});
            p.model.applyRoom(roomOf(kRoom, {known}, {ended}, {}));
            settle();
            QTRY_COMPARE(texts(&panel, big), QStringList{QStringLiteral("W1TLK")});
            QVERIFY(texts(&panel, QStringLiteral("roundtableDecodedNote")).isEmpty());
        }

        ended.insert("decoded", name);
        Posed p;
        p.model.applyRoom(roomOf(kRoom, {}, {ended}, {}));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 700);
        panel.followSlice(0);
        panel.show();
        settle();
        QStringList said;
        for (QLabel* label : panel.findChildren<QLabel*>()) { said.append(label->text()); }
        QVERIFY2(said.contains(QStringLiteral("Last turn by VA3WTB · PACE V1, 4 m ago"))
                     || said.contains(QStringLiteral("Last turn by VA3WTB · PACE V1, 4 min ago")),
                 qPrintable(said.join(QLatin1Char('|'))));
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingsTitle")),
                 QStringList{QStringLiteral("READINGS OF VA3WTB")});
        QCOMPARE(texts(&panel, QStringLiteral("roundtableTurnWho")), QStringList{QStringLiteral("VA3WTB")});
        QCOMPARE(texts(&panel, QStringLiteral("roundtableTurnVoice")), QStringList{QStringLiteral("PACE V1")});
        auto* who = child<QLabel>(&panel, QStringLiteral("roundtableTurnWho"));
        QCOMPARE(who->accessibleName(), spoken);
        QCOMPARE(who->toolTip(), spoken);
        QCOMPARE(panel.findChildren<QPushButton*>(QStringLiteral("roundtableTurnNameBtn")).size(), 1);
        capture(panel, "panel-ended-decoded");
    }

    void earlierTurnsShownSetting()
    {
        AppSettings::instance().setValue(QStringLiteral("Roundtable/EarlierTurnsShown"), QStringLiteral("5"));
        Posed p;
        QJsonArray earlier;
        for (int i = 0; i < 8; ++i) {
            earlier.append(turn(100 + i, QStringLiteral("talking"),
                                QJsonArray{talker(QStringLiteral("a"), QStringLiteral("W4ABC"))},
                                g_now - 100000 - i * 10000, g_now - 95000 - i * 10000));
        }
        p.model.applyRoom(roomOf(kRoom, {}, earlier, {}));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1400);
        panel.followSlice(0);
        panel.show();
        settle();
        QCOMPARE(texts(&panel, QStringLiteral("roundtableTurnWho")).size(), 5);
        QCOMPARE(texts(&panel, QStringLiteral("roundtableTalkerName")),
                 QStringList{QStringLiteral("Nobody is talking")});
        QCOMPARE(texts(&panel, QStringLiteral("roundtableReadingsTitle")),
                 QStringList{QStringLiteral("READINGS OF W4ABC")});
    }

    void counterAndLimit()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        RoundtablePanel panel(&p.model);
        panel.resize(340, 900);
        panel.followSlice(0);
        panel.show();
        settle();
        auto* box = child<QPlainTextEdit>(&panel, QStringLiteral("roundtableBox"));
        auto* counter = child<QLabel>(&panel, QStringLiteral("roundtableCounter"));
        auto* send = child<QPushButton>(&panel, QStringLiteral("roundtableSendBtn"));
        box->setPlainText(QString(399, QLatin1Char('x')));
        QVERIFY(!counter->isVisible());
        box->setPlainText(QString(400, QLatin1Char('x')));
        QVERIFY(counter->isVisible());
        QCOMPARE(counter->text(), QStringLiteral("400 / 500"));
        QVERIFY(send->isEnabled());
        box->setPlainText(QString(501, QLatin1Char('x')));
        QCOMPARE(counter->text(), QStringLiteral("501 / 500"));
        QVERIFY(!send->isEnabled());
        box->setPlainText(QStringLiteral("a\nb\nc\nd\ne\nf\ng\nh\ni\nj\nk"));
        QCOMPARE(counter->text(), QStringLiteral("11 lines, up to 10"));
        QVERIFY(!send->isEnabled());
    }

    void sendAndNotSent()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        RoundtablePanel panel(&p.model);
        panel.resize(340, 900);
        panel.followSlice(0);
        panel.show();
        settle();
        auto* box = child<QPlainTextEdit>(&panel, QStringLiteral("roundtableBox"));
        // The mockup's hint: who you hear, then your reading as an S unit
        // once you have one.
        QCOMPARE(child<QLabel>(&panel, QStringLiteral("roundtableHint"))->text(),
                 QStringLiteral("Sent with your reading: hearing W1TLK"));
        QJsonObject withMine = talkingRoom();
        QJsonArray who = members();
        who[0] = member(QStringLiteral("me"), QStringLiteral("KG4VCF"), -1, reading(-73, 500), true);
        withMine.insert(QStringLiteral("members"), who);
        p.model.applyRoom(withMine);
        settle();
        QCOMPARE(child<QLabel>(&panel, QStringLiteral("roundtableHint"))->text(),
                 QStringLiteral("Sent with your reading: hearing W1TLK · S9"));
        box->setPlainText(QStringLiteral("first"));
        box->setFocus();
        QTest::keyClick(box, Qt::Key_Return);
        QVERIFY(p.link.calls.contains(QStringLiteral("post %1 first").arg(kRoom)));
        QCOMPARE(box->toPlainText(), QString());

        // Refused: Not sent, the text back, Try again sends it.
        p.link.answer = {false, QStringLiteral("Roundtable is not connected")};
        box->setPlainText(QStringLiteral("second"));
        child<QPushButton>(&panel, QStringLiteral("roundtableSendBtn"))->click();
        settle();
        QVERIFY(child<QWidget>(&panel, QStringLiteral("roundtableNotSent"))->isVisible());
        QCOMPARE(box->toPlainText(), QStringLiteral("second"));
        p.link.answer = {true, QString()};
        p.link.calls.clear();
        child<QPushButton>(&panel, QStringLiteral("roundtableTryAgainBtn"))->click();
        QCOMPARE(p.link.calls, QStringList{QStringLiteral("post %1 second").arg(kRoom)});
        QVERIFY(!child<QWidget>(&panel, QStringLiteral("roundtableNotSent"))->isVisible());
    }

    void messageMenusAndStates()
    {
        Posed p;
        p.model.applyRoom(talkingRoom(QJsonArray{
            message(1, QStringLiteral("me"), QStringLiteral("KG4VCF"), QStringLiteral("mine")),
            message(2, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("theirs")),
            message(3, QStringLiteral("b"), QStringLiteral("N3XYZ"), QString(), QStringLiteral("deleted"))}));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1600);
        panel.followSlice(0);
        panel.show();
        settle();
        QVERIFY(texts(&panel, QStringLiteral("roundtableMessageText")).contains(QStringLiteral("Deleted by sender")));
        auto buttons = panel.findChildren<QToolButton*>(QStringLiteral("roundtableMessageMenuBtn"));
        QCOMPARE(buttons.size(), 2); // a deleted message has no menu

        buttons.at(0)->click();
        QMenu* menu = openMenu(QStringLiteral("roundtableMessageMenu"));
        QVERIFY(menu != nullptr);
        QStringList labels;
        for (QAction* a : menu->actions()) {
            labels.append(a->text());
        }
        QCOMPARE(labels, QStringList{QStringLiteral("Delete")});
        actionNamed(menu, QStringLiteral("Delete"))->trigger();
        QVERIFY(p.link.calls.contains(QStringLiteral("delete 1")));
        menu->close();
        settle();

        buttons = panel.findChildren<QToolButton*>(QStringLiteral("roundtableMessageMenuBtn"));
        buttons.at(1)->click();
        menu = openMenu(QStringLiteral("roundtableMessageMenu"));
        QVERIFY(menu != nullptr);
        labels.clear();
        for (QAction* a : menu->actions()) {
            labels.append(a->text());
        }
        QCOMPARE(labels, (QStringList{QStringLiteral("Mute W4ABC"), QStringLiteral("Report"),
                                      QStringLiteral("Copy")}));
        QMenu* report = actionNamed(menu, QStringLiteral("Report"))->menu();
        actionNamed(report, QStringLiteral("Spam"))->trigger();
        QVERIFY(p.link.calls.contains(QStringLiteral("report message 2 spam")));
        actionNamed(menu, QStringLiteral("Copy"))->trigger();
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("theirs"));
        actionNamed(menu, QStringLiteral("Mute W4ABC"))->trigger();
        QVERIFY(p.link.calls.contains(QStringLiteral("mute W4ABC")));
        menu->close();
        settle();

        // A reading's menu reports false readings about that station.
        QWidget* row = nullptr;
        for (QWidget* r : panel.findChildren<QWidget*>(QStringLiteral("roundtableReadingRow"))) {
            if (r->property("callsign").toString() == QLatin1String("N3XYZ")) {
                row = r;
            }
        }
        QVERIFY(row != nullptr);
        emit row->customContextMenuRequested(QPoint(2, 2));
        menu = openMenu(QStringLiteral("roundtableReadingMenu"));
        QVERIFY(menu != nullptr);
        actionNamed(menu, QStringLiteral("Report false readings"))->trigger();
        QVERIFY(p.link.calls.contains(QStringLiteral("report station %1/b falseReadings").arg(kRoom)));
        menu->close();
        settle();
    }

    // A message read here stays read: the room showing again (a new launch,
    // a return to the frequency) with its history arriving after the room
    // marks only what came since as new.
    void readMessagesStayReadWhenTheRoomShowsAgain()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        QJsonArray messages{message(1, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("one")),
                            message(2, QStringLiteral("b"), QStringLiteral("N3XYZ"), QStringLiteral("two"))};
        {
            RoundtablePanel panel(&p.model);
            panel.resize(340, 1600);
            panel.followSlice(0);
            panel.show();
            settle();
            p.model.applyRoom(talkingRoom(messages));
            settle();
            QCOMPARE(shownRows(&panel), (QMap<qint64, bool>{{1, true}, {2, true}}));
            panel.refreshNow();
            g_now += RoundtablePanel::kOnScreenMs + 1;
            panel.refreshNow();
            QCOMPARE(shownRows(&panel), (QMap<qint64, bool>{{1, false}, {2, false}}));
            QCOMPARE(RoundtableReadMarks::readThrough(kRoom), qint64(2));
        }

        // Shown again, its messages not there yet, then the history and one
        // that came while it was away.
        p.model.applyRoom(talkingRoom());
        RoundtablePanel again(&p.model);
        again.resize(340, 1600);
        QSignalSpy arrived(&again, &RoundtablePanel::messageArrived);
        again.followSlice(0);
        again.show();
        settle();
        messages.append(message(3, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("three")));
        p.model.applyRoom(talkingRoom(messages));
        settle();
        QCOMPARE(shownRows(&again), (QMap<qint64, bool>{{1, false}, {2, false}, {3, true}}));
        QCOMPARE(arrived.size(), 1);
        QVERIFY(again.messagesUnread());
    }

    // With a saved read point, others' messages past it that are already
    // there when the room shows came while you were away: new. Yours are not.
    void messagesWhileAwayAreNewOnShow()
    {
        RoundtableReadMarks::markRead(kRoom, 1);
        Posed p;
        p.model.applyRoom(talkingRoom(QJsonArray{
            message(1, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("read")),
            message(2, QStringLiteral("me"), QStringLiteral("KG4VCF"), QStringLiteral("mine")),
            message(3, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("unread"))}));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1600);
        panel.followSlice(0);
        panel.show();
        settle();
        QCOMPARE(shownRows(&panel), (QMap<qint64, bool>{{1, false}, {2, false}, {3, true}}));
        QVERIFY(panel.messagesUnread());
    }

    // Clear hides the room's messages on this computer only: nothing goes
    // to the server, a later message shows, and the clear outlasts the panel.
    void clearHidesTheMessagesHereOnly()
    {
        Posed p;
        QJsonArray messages{message(1, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("one")),
                            message(2, QStringLiteral("me"), QStringLiteral("KG4VCF"), QStringLiteral("two"))};
        p.model.applyRoom(talkingRoom(messages));
        {
            RoundtablePanel panel(&p.model);
            panel.resize(340, 1600);
            panel.followSlice(0);
            panel.show();
            settle();
            auto* clear = child<QPushButton>(&panel, QStringLiteral("roundtableMessagesClear"));
            QVERIFY(clear != nullptr && clear->isVisible());
            // In the pinned footer, not the messages' head that scrolls away.
            auto* footer = child<QWidget>(&panel, QStringLiteral("roundtableFooter"));
            QVERIFY(footer != nullptr && footer->isAncestorOf(clear));
            QCOMPARE(shownRows(&panel).size(), 2);
            QVERIFY(footer->rect().contains(clear->geometry()));
            auto* box = child<QPlainTextEdit>(&panel, QStringLiteral("roundtableBox"));
            QVERIFY(box);
            QVERIFY(clear->geometry().top() > box->geometry().bottom());
            panel.setCompactHistory(true);
            settle();
            QVERIFY(clear->isVisible());
            QVERIFY(footer->rect().contains(clear->geometry()));
            QVERIFY(clear->geometry().left() > box->geometry().right());
            QVERIFY(clear->geometry().center().y() <= box->geometry().bottom());
            panel.setCompactHistory(false);
            settle();
            QVERIFY(clear->geometry().top() > box->geometry().bottom());
            const QString capture = qEnvironmentVariable("NEREUS_ROUNDTABLE_CAPTURE_DIR");
            if (!capture.isEmpty()) {
                QVERIFY(panel.grab().save(capture + QStringLiteral("/desktop-before-clear.png")));
            }
            p.link.calls.clear();
            clear->click();
            settle();
            QVERIFY(shownRows(&panel).isEmpty());
            QVERIFY(!clear->isVisible());
            QVERIFY(p.link.calls.isEmpty());
            auto* none = child<QLabel>(&panel, QStringLiteral("roundtableNoMessages"));
            QVERIFY(none != nullptr && none->isVisible());
            QVERIFY(none->text().contains(QStringLiteral("since you cleared them")));
            if (!capture.isEmpty()) {
                QVERIFY(panel.grab().save(capture + QStringLiteral("/desktop-after-clear.png")));
            }
            QCOMPARE(RoundtableReadMarks::clearedThrough(kRoom), qint64(2));
            QCOMPARE(RoundtableReadMarks::readThrough(kRoom), qint64(2));

            messages.append(message(3, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("three")));
            p.model.applyRoom(talkingRoom(messages));
            settle();
            QCOMPARE(shownRows(&panel), (QMap<qint64, bool>{{3, true}}));
            QVERIFY(clear->isVisible());
        }
        RoundtablePanel again(&p.model);
        again.resize(340, 1600);
        again.followSlice(0);
        again.show();
        settle();
        QCOMPARE(shownRows(&again), (QMap<qint64, bool>{{3, true}}));
    }

    void retainedRowsCannotReadOrClearAnotherFrequency()
    {
        Posed p;
        p.link.frequency = true;
        p.model.applyRooms({{"frequencyVersion", 1}, {"rooms", p.model.rooms()}});
        QJsonObject a = roomOf(kRoom, {}, {}, {message(300, "a", "W4ABC", "on A")});
        a.insert("view", "frequency");
        p.model.applyRoom(a);
        RoundtablePanel panel(&p.model);
        panel.followSlice(0);
        panel.setSliceContext(7185000, QStringLiteral("lsb"));
        const QString first = panel.roomId();
        QCOMPARE(RoundtableReadMarks::readThrough(first), qint64(300));

        panel.setSliceContext(7249000, QStringLiteral("lsb"));
        const QString second = panel.roomId();
        QVERIFY(first != second);
        QCOMPARE(shownRows(&panel), (QMap<qint64, bool>{{300, false}}));
        QVERIFY(!RoundtableReadMarks::hasReadMark(second));
        QJsonObject b = roomOf(kOther, {}, {}, {message(20, "b", "N3XYZ", "on B")});
        b.insert("view", "frequency");
        p.model.applyRoom(b);
        settle();
        QCOMPARE(shownRows(&panel), (QMap<qint64, bool>{{20, true}, {300, false}}));
        panel.clearMessages();
        settle();
        QVERIFY(shownRows(&panel).isEmpty());
        QCOMPARE(RoundtableReadMarks::clearedThrough(first), qint64(0));
        QCOMPARE(RoundtableReadMarks::clearedThrough(second), qint64(20));
        b.insert("messages", QJsonArray{message(21, "b", "N3XYZ", "later on B")});
        p.model.applyRoom(b);
        settle();
        QCOMPARE(shownRows(&panel), (QMap<qint64, bool>{{21, true}}));
    }

    void lateFirstArrivalSurvivesClosingBeforeDwell()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        {
            RoundtablePanel panel(&p.model);
            panel.followSlice(0);
            p.model.applyRoom(talkingRoom({message(1, "a", "W4ABC", "unseen"),
                                           message(2, "me", "KG4VCF", "mine")}));
            settle();
            QCOMPARE(shownRows(&panel), (QMap<qint64, bool>{{1, true}, {2, false}}));
        }
        RoundtablePanel again(&p.model);
        again.followSlice(0);
        QCOMPARE(shownRows(&again), (QMap<qint64, bool>{{1, true}, {2, false}}));
    }

    void hiddenTimeDoesNotAdvanceTheReadPoint()
    {
        Posed p;
        RoundtableReadMarks::markRead(kRoom, 1);
        p.model.applyRoom(talkingRoom({message(2, "a", "W4ABC", "still reading")}));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1600);
        panel.followSlice(0);
        panel.show();
        settle();
        panel.refreshNow();
        panel.hide();
        g_now += RoundtablePanel::kOnScreenMs + 1;
        panel.show();
        settle();
        panel.refreshNow();
        QCOMPARE(RoundtableReadMarks::readThrough(kRoom), qint64(1));
        g_now += RoundtablePanel::kOnScreenMs + 1;
        panel.refreshNow();
        QCOMPARE(RoundtableReadMarks::readThrough(kRoom), qint64(2));
    }

    void readingTheNewestKeepsOlderOffscreenRowsUnread()
    {
        Posed p;
        RoundtableReadMarks::markRead(kRoom, 1);
        QJsonArray messages;
        for (int id = 2; id <= 30; ++id) {
            messages.append(message(id, "a", "W4ABC", "chat"));
        }
        p.model.applyRoom(talkingRoom(messages));
        {
            RoundtablePanel panel(&p.model);
            panel.resize(900, 500);
            panel.setSplit(true);
            panel.followSlice(0);
            panel.show();
            settle();
            panel.refreshNow();
            g_now += RoundtablePanel::kOnScreenMs + 1;
            panel.refreshNow();
            const auto rows = shownRows(&panel);
            QVERIFY(rows.value(2));
            QVERIFY(!rows.value(30, true));
            QCOMPARE(RoundtableReadMarks::readThrough(kRoom), qint64(1));
        }
        RoundtablePanel again(&p.model);
        again.followSlice(0);
        const auto restored = shownRows(&again);
        QVERIFY(restored.value(2));
        QVERIFY(!restored.value(30, true));

        // The old gap dropped out of the server's history window.
        p.model.applyRoom(talkingRoom({message(31, "b", "N3XYZ", "now")}));
        again.resize(340, 1600);
        again.show();
        settle();
        again.refreshNow();
        g_now += RoundtablePanel::kOnScreenMs + 1;
        again.refreshNow();
        QCOMPARE(RoundtableReadMarks::readThrough(kRoom), qint64(31));
        QVERIFY(RoundtableReadMarks::readPoint(kRoom).ahead.isEmpty());
    }

    void frequencyViewRecognizesOurSecondSliceAndItsSourceRoom()
    {
        Posed p;
        p.link.frequency = true;
        p.model.applyRooms({{"frequencyVersion", 1}, {"rooms", p.model.rooms()}});
        // At 3 kHz separation the two LSB slices are in separate RF rooms
        // but both appear in our frequency view. Refs can repeat across rooms.
        const QString secondRoom = QStringLiteral("lsb-7188000");
        QJsonObject first = member("same", "KG4VCF", -1, QJsonValue::Null, true);
        first["sourceRoom"] = kRoom;
        QJsonObject second = member("ours", "KG4VCF", -1, QJsonValue::Null, true);
        second["sourceRoom"] = secondRoom;
        QJsonObject other = member("same", "W4ABC", 10, QJsonValue::Null);
        other["sourceRoom"] = secondRoom;
        QJsonObject mention = message(1, "same", "W4ABC", "KG4VCF calling");
        mention["sourceRoom"] = secondRoom;
        QJsonObject view = roomOf(kRoom, {}, {}, {mention}, {first, second, other});
        view["view"] = "frequency";
        p.model.applyRoom(view);
        p.state.applyStationValue("mentionCounts", QStringLiteral("{\"%1\":1}").arg(secondRoom));
        RoundtablePanel panel(&p.model);
        panel.followSlice(0);
        panel.setSliceContext(7185000, QStringLiteral("lsb"));
        QSignalSpy arrived(&panel, &RoundtablePanel::messageArrived);

        // Our reply came from another window, with no local post result.
        QJsonObject reply = message(2, "ours", "KG4VCF", "KG4VCF here");
        reply["sourceRoom"] = secondRoom;
        view["messages"] = QJsonArray{mention, reply};
        p.model.applyRoom(view);
        settle();
        QCOMPARE(shownRows(&panel), (QMap<qint64, bool>{{1, false}, {2, false}}));
        QVERIFY(arrived.isEmpty());
        QVERIFY(!panel.messagesUnread());

        // A membership-only update must invalidate the cached ownership.
        const auto unreadRow = [&panel]() {
            for (QFrame* row : panel.findChildren<QFrame*>(QStringLiteral("roundtableMessageRow"))) {
                if (row->property("unreadMention").toBool()) {
                    return row->property("messageId").toLongLong();
                }
            }
            return qint64(0);
        };
        QCOMPARE(unreadRow(), qint64(1));
        second["you"] = false;
        view["members"] = QJsonArray{first, second, other};
        p.model.applyRoom(view);
        settle();
        QCOMPARE(unreadRow(), qint64(2));
        second["you"] = true;
        view["members"] = QJsonArray{first, second, other};
        p.model.applyRoom(view);
        settle();
        QCOMPARE(unreadRow(), qint64(1));
        p.link.calls.clear();
        panel.clearMessages();
        QCOMPARE(p.link.calls, QStringList{QStringLiteral("markMentionRead %1").arg(mention.value("t").toInteger())});
    }

    void clearAcknowledgesPortableCallsignByItsBase()
    {
        Posed p;
        const QJsonObject own = member("me", "VE3/W4XYZ/P", -1, QJsonValue::Null, true);
        const QJsonObject mention = message(1, "a", "W4ABC", "hi @w4xyz");
        const QJsonObject unrelated = message(2, "a", "W4ABC", "W4XYZ/VE3ABC");
        p.model.applyRoom(roomOf(kRoom, {}, {}, {mention, unrelated}, {own}));
        p.state.applyStationValue("mentionCounts", QStringLiteral("{\"%1\":1}").arg(kRoom));
        RoundtablePanel panel(&p.model);
        panel.followSlice(0);
        auto* pill = child<QPushButton>(&panel, QStringLiteral("roundtableMentionPill"));
        QVERIFY(pill && !pill->isHidden());
        p.link.calls.clear();
        panel.clearMessages();
        QCOMPARE(p.link.calls, QStringList{QStringLiteral("markMentionRead %1").arg(mention.value("t").toInteger())});
        QVERIFY(pill->isHidden());
    }

    void clearAcknowledgesOnlyCountedMentionsFromTheSourceRoom()
    {
        AppSettings::instance().setValue(QStringLiteral("Roundtable/MuteList"), QStringLiteral("N3XYZ"));
        Posed p;
        p.link.frequency = true;
        p.model.applyRooms({{"frequencyVersion", 1}, {"rooms", p.model.rooms()}});
        QJsonObject first = message(1, "a", "W4ABC", "KG4VCF first");
        QJsonObject muted = message(2, "b", "N3XYZ", "KG4VCF muted");
        first.insert("sourceRoom", kRoom);
        muted.insert("sourceRoom", kRoom);
        QJsonObject view = roomOf(QStringLiteral("lsb-7185123"), {}, {}, {first, muted});
        view.insert("view", "frequency");
        p.model.applyRoom(view);
        p.state.applyStationValue("mentionCounts", QStringLiteral("{\"%1\":1}").arg(kRoom));
        RoundtablePanel panel(&p.model);
        panel.followSlice(0);
        panel.setSliceContext(7185123, QStringLiteral("lsb"));
        auto* pill = child<QPushButton>(&panel, QStringLiteral("roundtableMentionPill"));
        QVERIFY(pill && !pill->isHidden());
        p.link.calls.clear();
        panel.clearMessages();
        QCOMPARE(p.link.calls, QStringList{QStringLiteral("markMentionRead %1").arg(first.value("t").toInteger())});
        QVERIFY(pill->isHidden());
    }

    void clearLeavesAnArrivalDuringTheClickUnread()
    {
        Posed p;
        const QJsonObject first = message(1, "a", "W4ABC", "KG4VCF first");
        const QJsonObject later = message(2, "b", "N3XYZ", "KG4VCF later");
        p.model.applyRoom(talkingRoom({first}));
        p.state.applyStationValue("mentionCounts", QStringLiteral("{\"%1\":1}").arg(kRoom));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 600);
        panel.followSlice(0);
        panel.show();
        settle();
        auto* clear = child<QPushButton>(&panel, QStringLiteral("roundtableMessagesClear"));
        QVERIFY(clear && clear->isVisible());
        connect(clear, &QPushButton::pressed, &panel, [&]() {
            p.model.applyRoom(talkingRoom({first, later}));
            p.state.applyStationValue("mentionCounts", QStringLiteral("{\"%1\":2}").arg(kRoom));
        });
        p.link.calls.clear();
        clear->click();
        settle();
        QCOMPARE(shownRows(&panel), (QMap<qint64, bool>{{2, true}}));
        QVERIFY(panel.messagesUnread());
        QCOMPARE(RoundtableReadMarks::clearedThrough(kRoom), qint64(1));
        QCOMPARE(p.link.calls, QStringList{QStringLiteral("markMentionRead %1").arg(first.value("t").toInteger())});
        auto* mention = child<QPushButton>(&panel, QStringLiteral("roundtableMentionPill"));
        QVERIFY(mention && mention->isVisible());
        QCOMPARE(mention->text(), QStringLiteral("@1 A message names you ↓"));
    }

    void clearCancelledOnRoomChangeDuringClick()
    {
        Posed p;
        p.model.applyRoom(talkingRoom({message(10, "a", "W4ABC", "first")}));
        p.model.applyRoom(roomOf(kOther, {}, {}, {message(5, "b", "N3XYZ", "other")}));
        RoundtablePanel panel(&p.model);
        panel.followSlice(0);
        auto* clear = child<QPushButton>(&panel, QStringLiteral("roundtableMessagesClear"));
        QVERIFY(clear);
        connect(clear, &QPushButton::pressed, &panel, [&]() { panel.readRoom(kOther); });
        clear->click();
        settle();
        QCOMPARE(panel.roomId(), kOther);
        QCOMPARE(shownRows(&panel), (QMap<qint64, bool>{{5, false}}));
        QCOMPARE(RoundtableReadMarks::clearedThrough(kRoom), qint64(0));
        QCOMPARE(RoundtableReadMarks::clearedThrough(kOther), qint64(0));
    }

    void fitsTheRightColumnAndTheMessagesColumn()
    {
        // A muted fold, an AWAY tag and long text never widen the panel
        // past the 340 px right column or the 320 px messages column.
        AppSettings::instance().setValue(QStringLiteral("Roundtable/MuteList"), QStringLiteral("N3XYZ"));
        Posed p;
        p.model.applyRoom(talkingRoom(QJsonArray{
            message(1, QStringLiteral("b"), QStringLiteral("N3XYZ"), QStringLiteral("muted")),
            message(2, QStringLiteral("a"), QStringLiteral("W4ABC"),
                    QStringLiteral("Who was that on at the top of the hour? Strong but no ID."))}));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1400);
        panel.followSlice(0);
        panel.show();
        settle();
        auto* content = child<QWidget>(&panel, QStringLiteral("roundtableContent"));
        QVERIFY(content->width() <= 340);
        // Room for a vertical scroll bar too: a content minimum between the
        // two widths makes the scroll area flip between them.
        const int withBar = 340 - panel.style()->pixelMetric(QStyle::PM_ScrollBarExtent);
        QVERIFY2(content->minimumSizeHint().width() <= withBar,
                 qPrintable(QString::number(content->minimumSizeHint().width())));

        panel.resize(900, 700);
        panel.setSplit(true);
        settle();
        auto* scroll = child<QScrollArea>(&panel, QStringLiteral("roundtableMessagesScroll"));
        auto* messages = child<QWidget>(&panel, QStringLiteral("roundtableMessages"));
        QVERIFY(messages->width() <= scroll->viewport()->width());
        // The rows sit at the top of the column.
        QWidget* last = nullptr;
        for (QWidget* w : messages->findChildren<QWidget*>()) {
            if (w->property("navKey").toString() == QLatin1String("m:2")) {
                last = w;
            }
        }
        QVERIFY(last != nullptr);
        QVERIFY(last->mapTo(messages, QPoint(0, last->height())).y() < 300);
    }

    void readingAnotherRoomFitsTheViewport()
    {
        // Reading another room at the docked width: the read bar (spec
        // 11.1, "Reading 7.249 · Tune A here · Back to my slice"), the
        // two-line count, every readings column and the AWAY note all sit
        // inside the viewport.
        Posed p;
        p.model.applyRoom(talkingRoom());
        QJsonObject other = talkingRoom(QJsonArray{
            message(9, QStringLiteral("b"), QStringLiteral("N3XYZ"), QStringLiteral("Anyone up for a contact on 40?"))});
        other.insert(QStringLiteral("id"), kOther);
        p.model.applyRoom(other);
        RoundtablePanel panel(&p.model);
        panel.resize(340, 900);
        panel.followSlice(0);
        panel.show();
        settle();
        panel.readRoom(kOther);
        settle();
        QVERIFY(panel.isReading());
        auto* scroll = child<QScrollArea>(&panel, QStringLiteral("roundtableScroll"));
        auto* content = child<QWidget>(&panel, QStringLiteral("roundtableContent"));
        const int viewport = scroll->viewport()->width();
        // What asks for more than the viewport, for the failure message.
        QStringList asking;
        for (QWidget* w : content->findChildren<QWidget*>()) {
            const int hint = w->layout() != nullptr ? w->layout()->minimumSize().width()
                                                    : w->minimumSizeHint().width();
            if (w->isVisibleTo(content) && std::max(hint, w->minimumWidth()) > viewport) {
                asking.append(QStringLiteral("%1 %2 %3").arg(QString::fromLatin1(w->metaObject()->className()),
                                                              w->objectName()).arg(std::max(hint, w->minimumWidth())));
            }
        }
        QVERIFY2(content->width() <= viewport,
                 qPrintable(QStringLiteral("content %1 in %2: %3").arg(content->width()).arg(viewport)
                                .arg(asking.join(QStringLiteral("; ")))));
        QStringList wide;
        for (QWidget* w : content->findChildren<QWidget*>()) {
            if (!w->isVisibleTo(content)) {
                continue;
            }
            const int right = w->mapTo(content, QPoint(w->width(), 0)).x();
            if (right > viewport) {
                wide.append(QStringLiteral("%1 %2 ends at %3").arg(QString::fromLatin1(w->metaObject()->className()),
                                                                    w->objectName()).arg(right));
            }
        }
        QVERIFY2(wide.isEmpty(), qPrintable(wide.join(QStringLiteral("; "))));
        // Room for a scroll bar too, so the scroll area cannot flip.
        const int withBar = 340 - panel.style()->pixelMetric(QStyle::PM_ScrollBarExtent);
        QVERIFY2(content->minimumSizeHint().width() <= withBar,
                 qPrintable(QString::number(content->minimumSizeHint().width())));
        // Where the row fits the count on two lines and no more, NOT TUNED
        // HERE moves to its own line and the count takes two. The width
        // comes from the header's measured parts, which differ by font.
        const HeaderFit fit = headerFit(&panel, QStringLiteral("5 in the room · 1 away"),
                                        QStringLiteral("5 in the room\n1 away"), false);
        panel.resize(fit.outside + fit.row + fit.spacing + fit.twoLines + 2, 900);
        settle();
        settle();
        QCOMPARE(texts(&panel, QStringLiteral("roundtableTag")), QStringList{QStringLiteral("NOT TUNED HERE")});
        for (QLabel* tag : panel.findChildren<QLabel*>(QStringLiteral("roundtableTag"))) {
            if (tag->isVisibleTo(&panel)) {
                QVERIFY(yIn(&panel, tag) + tag->height()
                        <= yIn(&panel, child<QLabel>(&panel, QStringLiteral("roundtableFrequency"))));
            }
        }
        QCOMPARE(texts(&panel, QStringLiteral("roundtableCount")),
                 QStringList{QStringLiteral("5 in the room\n1 away")});
        // Wide, the tag is back in the row and the count on one line.
        panel.resize(700, 900);
        settle();
        QCOMPARE(texts(&panel, QStringLiteral("roundtableCount")),
                 QStringList{QStringLiteral("5 in the room · 1 away")});
        QCOMPARE(texts(&panel, QStringLiteral("roundtableTag")), QStringList{QStringLiteral("NOT TUNED HERE")});
        QLabel* inRow = nullptr;
        for (QLabel* tag : panel.findChildren<QLabel*>(QStringLiteral("roundtableTag"))) {
            if (tag->isVisibleTo(&panel)) {
                inRow = tag;
            }
        }
        QVERIFY(inRow != nullptr);
        QCOMPARE(inRow->mapTo(&panel, QPoint(0, 0)).y(),
                 child<QLabel>(&panel, QStringLiteral("roundtableFrequency"))->mapTo(&panel, QPoint(0, 0)).y()
                     + (child<QLabel>(&panel, QStringLiteral("roundtableFrequency"))->height() - inRow->height()) / 2);
        panel.resize(340, 900);
        settle();
        // The bar's three parts in the spec's order, with its separators.
        auto* bar = child<QWidget>(&panel, QStringLiteral("roundtableReadBar"));
        QVERIFY(bar->isVisible());
        // In layout order: the bar may wrap onto two lines.
        QStringList parts;
        std::function<void(QLayout*)> walk = [&parts, &walk, bar](QLayout* layout) {
            for (int i = 0; i < layout->count(); ++i) {
                QLayoutItem* item = layout->itemAt(i);
                if (item->layout() != nullptr) {
                    walk(item->layout());
                } else if (QWidget* w = item->widget(); w != nullptr && w->isVisibleTo(bar)) {
                    if (auto* label = qobject_cast<QLabel*>(w)) {
                        parts.append(label->text());
                    } else if (auto* button = qobject_cast<QPushButton*>(w)) {
                        parts.append(button->text());
                    } else if (w->layout() != nullptr) {
                        walk(w->layout());
                    }
                }
            }
        };
        walk(bar->layout());
        QCOMPARE(parts.join(QLatin1Char(' ')), QStringLiteral("Reading 7.249 · Tune A here · Back to my slice"));
    }

    void quietDoubledTurnNeverNamesAnIndividualLastTalker()
    {
        for (bool mine : {false, true}) {
            Posed p;
            QJsonObject room = talkingRoom();
            room.insert(QStringLiteral("now"), QJsonArray{});
            const QJsonArray pair{talker(QStringLiteral("t"), QStringLiteral("W1TLK")),
                                  talker(QStringLiteral("me"), QStringLiteral("KG4VCF"))};
            room.insert(QStringLiteral("earlier"),
                        QJsonArray{turn(31, QStringLiteral("doubled"), pair, g_now - 9000, g_now - 3000, mine)});
            p.model.applyRoom(room);
            RoundtablePanel panel(&p.model);
            panel.followSlice(0);
            panel.resize(340, 900);
            panel.show();
            settle();
            auto* body = child<QWidget>(&panel, QStringLiteral("roundtableTalkerBody"));
            QStringList labels;
            for (QLabel* label : body->findChildren<QLabel*>()) { labels.append(label->text()); }
            const QString text = labels.join(QLatin1Char(' '));
            QVERIFY(text.contains(QStringLiteral("Last double · combined RF")));
            QVERIFY(!text.contains(QStringLiteral("Doubled")));
            QVERIFY(!text.contains(QStringLiteral("Last turn was yours")));
            QVERIFY(!text.contains(QStringLiteral("Last turn by W1TLK")));
        }
    }

    void fitsTheRealAppletColumn_data()
    {
        QTest::addColumn<int>("scene");
        QTest::addColumn<int>("width");
        const QStringList scenes{QStringLiteral("talking"),  QStringLiteral("unknown"),
                                 QStringLiteral("doubled"),  QStringLiteral("keyed"),
                                 QStringLiteral("quiet"),    QStringLiteral("reading"),
                                 QStringLiteral("hidden"),   QStringLiteral("naming"),
                                 QStringLiteral("muted"),    QStringLiteral("mention")};
        // 260: the applet column's minimum (Style::kAppletPanelW). 298: the
        // column at 1512x869 (a 280 px viewport inside the applet frame),
        // 280 that viewport itself. 340: the design's width.
        for (int width : {260, 280, 298, 340}) {
            for (int i = 0; i < scenes.size(); ++i) {
                QTest::newRow(qPrintable(QStringLiteral("%1 %2").arg(scenes.at(i)).arg(width))) << i << width;
            }
        }
    }

    void fitsTheRealAppletColumn()
    {
        // Every scene in the real applet column: no widget runs past the
        // viewport, no label is clipped, and a long callsign elides with the
        // whole one in a tooltip rather than widening the panel.
        QFETCH(int, scene);
        QFETCH(int, width);
        Posed p;
        QJsonArray who = members();
        who.append(member(QStringLiteral("l"), QStringLiteral("KH6/W1LONGCALL"), 4800, reading(-79, 1500)));
        const QJsonArray chat{
            message(1, QStringLiteral("b"), QStringLiteral("N3XYZ"), QStringLiteral("muted")),
            message(2, QStringLiteral("a"), QStringLiteral("W4ABC"),
                    QStringLiteral("Who was that on at the top of the hour? Strong but no ID.")),
            message(3, QStringLiteral("l"), QStringLiteral("KH6/W1LONGCALL"),
                    QStringLiteral("KG4VCF are you there? Good signal into Hawaii tonight."))};
        QJsonObject room = talkingRoom(chat);
        room.insert(QStringLiteral("members"), who);
        const QJsonArray pair{talker(QStringLiteral("t"), QStringLiteral("W1TLK")),
                              talker(QStringLiteral("l"), QStringLiteral("KH6/W1LONGCALL"))};
        switch (scene) {
        case 1:
            room.insert(QStringLiteral("now"),
                        QJsonArray{turn(31, QStringLiteral("unknown"), {}, g_now - 9000, QJsonValue::Null)});
            break;
        case 2:
            room.insert(QStringLiteral("now"),
                        QJsonArray{turn(31, QStringLiteral("doubled"), pair, g_now - 9000, QJsonValue::Null)});
            break;
        case 3:
            room.insert(QStringLiteral("now"),
                        QJsonArray{turn(40, QStringLiteral("talking"),
                                        QJsonArray{talker(QStringLiteral("me"), QStringLiteral("KG4VCF"))},
                                        g_now - 65000, QJsonValue::Null, true)});
            break;
        case 4:
            room.insert(QStringLiteral("now"), QJsonArray{});
            break;
        case 8:
            AppSettings::instance().setValue(QStringLiteral("Roundtable/MuteList"), QStringLiteral("N3XYZ"));
            break;
        case 9:
            p.state.applyStationValue("mentionCounts", QStringLiteral("{\"%1\":1}").arg(kRoom));
            break;
        default:
            break;
        }
        p.model.applyRoom(room);
        if (scene == 5) {
            QJsonObject other = talkingRoom(chat);
            other.insert(QStringLiteral("members"), who);
            other.insert(QStringLiteral("id"), kOther);
            p.model.applyRoom(other);
        }
        if (scene == 6) {
            p.setLink(RoundtableModel::LinkState::Hidden);
        }
        RoundtablePanel panel(&p.model);
        panel.resize(width, 900);
        panel.followSlice(0);
        panel.show();
        settle();
        if (scene == 5) {
            panel.readRoom(kOther);
            settle();
            QVERIFY(panel.isReading());
        }
        if (scene == 6) {
            panel.setOwnReading(-73.0, g_now);
            settle();
            QCOMPARE(texts(&panel, QStringLiteral("roundtableConnectionLine")),
                     QStringList{QStringLiteral("You are hidden · Legacy room server")});
        }
        if (scene == 7) {
            auto names = panel.findChildren<QPushButton*>(QStringLiteral("roundtableTurnNameBtn"));
            QVERIFY(!names.isEmpty());
            names.first()->click();
            settle();
            QVERIFY(child<QLineEdit>(&panel, QStringLiteral("roundtableNameInput")) != nullptr);
        }
        // The resize-driven rebuild runs on the next turn of the loop.
        settle();

        auto* scroll = child<QScrollArea>(&panel, QStringLiteral("roundtableScroll"));
        auto* content = child<QWidget>(&panel, QStringLiteral("roundtableContent"));
        const int viewport = scroll->viewport()->width();
        QVERIFY(viewport > 0);
        // What the content may ask for: the viewport, less a scroll bar
        // when none shows (so one appearing cannot clip the content).
        const int allowed = scroll->verticalScrollBar()->isVisible()
                             ? viewport
                             : viewport - panel.style()->pixelMetric(QStyle::PM_ScrollBarExtent);
        QStringList wide;
        if (content->width() > viewport) {
            wide.append(QStringLiteral("content %1").arg(content->width()));
        }
        for (QWidget* w : content->findChildren<QWidget*>()) {
            if (!w->isVisibleTo(content)) {
                continue;
            }
            const int right = w->mapTo(content, QPoint(w->width(), 0)).x();
            const int hint = w->layout() != nullptr ? w->layout()->minimumSize().width()
                                                    : w->minimumSizeHint().width();
            // Elided or wrapped, never clipped: a label narrower than its
            // minimum (an eliding label's is its kept characters) is cut.
            if (auto* label = qobject_cast<QLabel*>(w); label != nullptr && !label->wordWrap()
                                                         && !label->text().isEmpty() && label->pixmap().isNull()
                                                         && label->width() < label->minimumSizeHint().width()) {
                wide.append(QStringLiteral("QLabel %1 \"%2\" clipped to %3 of %4")
                                .arg(label->objectName(), label->text())
                                .arg(label->width())
                                .arg(label->minimumSizeHint().width()));
            }
            if (right > viewport || std::max(hint, w->minimumWidth()) > allowed) {
                wide.append(QStringLiteral("%1 %2 ends at %3, asks %4")
                                .arg(QString::fromLatin1(w->metaObject()->className()), w->objectName())
                                .arg(right)
                                .arg(std::max(hint, w->minimumWidth())));
            }
        }
        QVERIFY2(wide.isEmpty(), qPrintable(QStringLiteral("viewport %1: %2").arg(viewport).arg(
                                                wide.join(QStringLiteral("; ")))));
        // Room for a scroll bar too, so the scroll area cannot flip.
        const int withBar = width - panel.style()->pixelMetric(QStyle::PM_ScrollBarExtent);
        QVERIFY2(content->minimumSizeHint().width() <= withBar,
                 qPrintable(QString::number(content->minimumSizeHint().width())));

        // The long callsign's reading row elides it, with the whole
        // callsign in a tooltip once it is painted short. (Doubled, it is
        // talking; keyed, the rows are of you; quiet, a list of names.)
        if (scene != 2 && scene != 3 && scene != 4) {
            QLabel* longCall = nullptr;
            for (QLabel* label : panel.findChildren<QLabel*>(QStringLiteral("roundtableReadingCall"))) {
                if (label->text() == QLatin1String("KH6/W1LONGCALL") && label->isVisibleTo(&panel)) {
                    longCall = label;
                }
            }
            QVERIFY(longCall != nullptr);
            longCall->repaint();
            const int whole = longCall->fontMetrics().horizontalAdvance(longCall->text());
            if (longCall->width() < whole) {
                QCOMPARE(longCall->toolTip(), QStringLiteral("KH6/W1LONGCALL"));
            }
            // Six characters always show whole.
            QVERIFY2(longCall->width() >= longCall->fontMetrics().horizontalAdvance(QStringLiteral("KH6/W1")),
                     qPrintable(QString::number(longCall->width())));
        }
    }

    void aTenCharacterFrequencyFits_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<bool>("reading");
        for (int width : {260, 280, 298}) {
            QTest::newRow(qPrintable(QStringLiteral("tuned %1").arg(width))) << width << false;
            QTest::newRow(qPrintable(QStringLiteral("reading %1").arg(width))) << width << true;
        }
    }

    void aTenCharacterFrequencyFits()
    {
        // A 20 m room ("14.212.000", ten characters) in the docked column:
        // the header fits, and when the row would not fit even with the
        // count below it, the mode moves down beside the count.
        QFETCH(int, width);
        QFETCH(bool, reading);
        const QString twenty = QStringLiteral("usb-14212000");
        Posed p;
        if (!reading) {
            p.state.applyStationValue("sliceRooms", QStringLiteral("{\"0\":\"%1\"}").arg(twenty));
        }
        QJsonArray rooms{
            QJsonObject{{QStringLiteral("id"), kRoom}, {QStringLiteral("hz"), 7185000},
                        {QStringLiteral("members"), 5}},
            QJsonObject{{QStringLiteral("id"), twenty}, {QStringLiteral("hz"), 14212000},
                        {QStringLiteral("members"), 5}}};
        p.model.applyRooms(QJsonObject{{QStringLiteral("rooms"), rooms}});
        p.model.applyRoom(talkingRoom());
        QJsonObject room = talkingRoom();
        room.insert(QStringLiteral("id"), twenty);
        p.model.applyRoom(room);
        RoundtablePanel panel(&p.model);
        panel.resize(width, 900);
        panel.followSlice(0);
        panel.show();
        settle();
        if (reading) {
            panel.readRoom(twenty);
            settle();
            QVERIFY(panel.isReading());
        }
        settle();
        QCOMPARE(panel.roomId(), twenty);
        QCOMPARE(texts(&panel, QStringLiteral("roundtableFrequency")), QStringList{QStringLiteral("14.212.000")});
        QCOMPARE(texts(&panel, QStringLiteral("roundtableMode")), QStringList{QStringLiteral("USB")});
        QCOMPARE(texts(&panel, QStringLiteral("roundtableTag")).size(), 1);

        auto* scroll = child<QScrollArea>(&panel, QStringLiteral("roundtableScroll"));
        auto* content = child<QWidget>(&panel, QStringLiteral("roundtableContent"));
        auto* header = child<QWidget>(&panel, QStringLiteral("roundtableHeader"));
        const int viewport = scroll->viewport()->width();
        const int allowed = scroll->verticalScrollBar()->isVisible()
                             ? viewport
                             : viewport - panel.style()->pixelMetric(QStyle::PM_ScrollBarExtent);
        QStringList wide;
        QList<QWidget*> parts = header->findChildren<QWidget*>();
        parts.prepend(header);
        for (QWidget* w : parts) {
            if (!w->isVisibleTo(content)) {
                continue;
            }
            const int right = w->mapTo(content, QPoint(w->width(), 0)).x();
            const int hint = w->layout() != nullptr ? w->layout()->minimumSize().width()
                                                    : w->minimumSizeHint().width();
            if (auto* label = qobject_cast<QLabel*>(w); label != nullptr && !label->text().isEmpty()
                                                         && label->width() < label->minimumSizeHint().width()) {
                wide.append(QStringLiteral("QLabel %1 \"%2\" clipped to %3 of %4")
                                .arg(label->objectName(), label->text())
                                .arg(label->width())
                                .arg(label->minimumSizeHint().width()));
            }
            if (right > viewport || std::max(hint, w->minimumWidth()) > allowed) {
                wide.append(QStringLiteral("%1 %2 ends at %3, asks %4")
                                .arg(QString::fromLatin1(w->metaObject()->className()), w->objectName())
                                .arg(right)
                                .arg(std::max(hint, w->minimumWidth())));
            }
        }
        QVERIFY2(wide.isEmpty(), qPrintable(QStringLiteral("viewport %1: %2").arg(viewport).arg(
                                                wide.join(QStringLiteral("; ")))));

        // The mode is in the row exactly when the row (count aside) fits.
        const HeaderFit fit = headerFit(&panel, QStringLiteral("5 in the room · 1 away"),
                                        QStringLiteral("5 in the room\n1 away"));
        QLabel* freq = child<QLabel>(&panel, QStringLiteral("roundtableFrequency"));
        QLabel* mode = nullptr;
        for (QLabel* label : panel.findChildren<QLabel*>(QStringLiteral("roundtableMode"))) {
            if (label->isVisibleTo(&panel)) {
                mode = label;
            }
        }
        QVERIFY(mode != nullptr);
        const bool rowFits = fit.row <= width - fit.outside;
        const int freqBottom = yIn(&panel, freq) + freq->height();
        QVERIFY2(rowFits ? yIn(&panel, mode) < freqBottom : yIn(&panel, mode) >= freqBottom,
                 qPrintable(QStringLiteral("row %1 in %2, mode at %3, frequency ends %4")
                                .arg(fit.row)
                                .arg(width - fit.outside)
                                .arg(yIn(&panel, mode))
                                .arg(freqBottom)));
    }

    void mutedMessagesFold()
    {
        AppSettings::instance().setValue(QStringLiteral("Roundtable/MuteList"), QStringLiteral("W4ABC"));
        Posed p;
        p.model.applyRoom(talkingRoom(QJsonArray{
            message(2, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("loud"))}));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1400);
        panel.followSlice(0);
        panel.show();
        settle();
        QCOMPARE(texts(&panel, QStringLiteral("roundtableMutedFold")),
                 QStringList{QStringLiteral("Message from W4ABC hidden, you muted them.")});
        QVERIFY(!texts(&panel, QStringLiteral("roundtableMessageText")).contains(QStringLiteral("loud")));
        child<QPushButton>(&panel, QStringLiteral("roundtableShowMutedBtn"))->click();
        settle();
        QVERIFY(texts(&panel, QStringLiteral("roundtableMessageText")).contains(QStringLiteral("loud")));
    }

    void newPillAndFollowAtTheEnd()
    {
        AppSettings::instance().setValue(QStringLiteral("Roundtable/PanelOpensOn"), QStringLiteral("Messages"));
        Posed p;
        QJsonArray many;
        for (int i = 1; i <= 30; ++i) {
            many.append(message(i, QStringLiteral("a"), QStringLiteral("W4ABC"),
                                QStringLiteral("line %1").arg(i)));
        }
        p.model.applyRoom(talkingRoom(many));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 600);
        panel.followSlice(0);
        panel.show();
        settle();
        QScrollBar* bar = child<QScrollArea>(&panel, QStringLiteral("roundtableScroll"))->verticalScrollBar();
        // Opens on the messages: at the newest.
        QVERIFY(bar->maximum() > 0);
        QCOMPARE(bar->value(), bar->maximum());
        auto* pill = child<QPushButton>(&panel, QStringLiteral("roundtableNewPill"));

        // At the end a new message is followed; no pill.
        p.model.applyRoomDelta(QJsonObject{
            {QStringLiteral("room"), kRoom},
            {QStringLiteral("messages"),
             QJsonArray{message(31, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("next"))}}});
        settle();
        QCOMPARE(bar->value(), bar->maximum());
        QVERIFY(!pill->isVisible());

        // Scrolled up, arrivals wait under an "N new" pill.
        bar->triggerAction(QAbstractSlider::SliderToMinimum);
        settle();
        for (int i = 32; i <= 33; ++i) {
            p.model.applyRoomDelta(QJsonObject{
                {QStringLiteral("room"), kRoom},
                {QStringLiteral("messages"),
                 QJsonArray{message(i, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("more"))}}});
        }
        settle();
        QCOMPARE(bar->value(), 0);
        QVERIFY(pill->isVisible());
        QCOMPARE(pill->text(), QStringLiteral("2 new ↓"));
        pill->click();
        settle();
        QCOMPARE(bar->value(), bar->maximum());
        QVERIFY(!pill->isVisible());
    }

    // The readings are rebuilt every second (refreshNow). A layout pass that
    // runs before the new readings show must not lay that section out empty:
    // the scroll range shrank by its height, a view near the end but not at
    // it was pulled up that far, and it stayed there when the readings came
    // back (the window-of-Core flow's "mention read" screen on Windows).
    void aRefreshKeepsAViewNearTheEnd()
    {
        AppSettings::instance().setValue(QStringLiteral("Roundtable/PanelOpensOn"), QStringLiteral("Messages"));
        Posed p;
        QJsonArray many;
        for (int i = 1; i <= 30; ++i) {
            many.append(message(i, QStringLiteral("a"), QStringLiteral("W4ABC"),
                                QStringLiteral("line %1").arg(i)));
        }
        p.model.applyRoom(talkingRoom(many));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 600);
        panel.followSlice(0);
        panel.show();
        settle();
        auto* readings = child<QWidget>(&panel, QStringLiteral("roundtableReadings"));
        QScrollBar* bar = child<QScrollArea>(&panel, QStringLiteral("roundtableScroll"))->verticalScrollBar();
        QCOMPARE(bar->value(), bar->maximum());
        constexpr int kAboveTheEnd = 20;
        QVERIFY2(readings->height() > kAboveTheEnd, qPrintable(QString::number(readings->height())));
        bar->setValue(bar->maximum() - kAboveTheEnd);
        settle();
        const int max = bar->maximum();
        const int value = bar->value();
        QCOMPARE(value, max - kAboveTheEnd);

        panel.refreshNow();
        // The layout passes alone, before any other posted event (the order
        // a slower machine met).
        for (int i = 0; i < 6; ++i) {
            QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        }
        QCOMPARE(bar->maximum(), max);
        QCOMPARE(bar->value(), value);
        settle();
        QCOMPARE(bar->maximum(), max);
        QCOMPARE(bar->value(), value);
    }

    void mentionPillFirstAndReadAfterTwoSeconds()
    {
        AppSettings::instance().setValue(QStringLiteral("Roundtable/PanelOpensOn"), QStringLiteral("Readings"));
        Posed p;
        QJsonArray many;
        for (int i = 1; i <= 30; ++i) {
            many.append(message(i, QStringLiteral("a"), QStringLiteral("W4ABC"),
                                i == 25 ? QStringLiteral("KG4VCF are you there?") : QStringLiteral("chat %1").arg(i)));
        }
        p.model.applyRoom(talkingRoom(many));
        p.state.applyStationValue("mentionCounts", QStringLiteral("{\"%1\":1}").arg(kRoom));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 500);
        panel.followSlice(0);
        panel.show();
        settle();
        auto* mention = child<QPushButton>(&panel, QStringLiteral("roundtableMentionPill"));
        QVERIFY(mention->isVisible());
        QCOMPARE(mention->text(), QStringLiteral("@1 A message names you ↓"));
        mention->click();
        settle();
        panel.refreshNow();
        QVERIFY(!p.link.calls.join(QLatin1Char(',')).contains(QStringLiteral("markMentionRead")));
        g_now += 2100;
        panel.refreshNow();
        QVERIFY(p.link.calls.contains(QStringLiteral("markMentionRead %1").arg(g_now - 2100 - 60000 + 25)));
    }

    void emptySliceOffersRooms()
    {
        Posed p;
        p.state.applyStationValue("sliceRooms", QStringLiteral("{}"));
        RoundtablePanel panel(&p.model);
        panel.resize(340, 700);
        panel.followSlice(0);
        panel.setSliceFrequency(7200000);
        panel.show();
        settle();
        QVERIFY(panel.roomId().isEmpty());
        // The empty view's own-window button is the same button.
        int shown = 0;
        for (QToolButton* own : panel.findChildren<QToolButton*>(QStringLiteral("roundtablePopBtn"))) {
            QCOMPARE(own->toolTip(), QStringLiteral("Open in its own window"));
            QCOMPARE(own->accessibleName(), QStringLiteral("Open in its own window"));
            shown += own->isVisible() ? 1 : 0;
        }
        QCOMPARE(shown, 1);
        QCOMPARE(texts(&panel, QStringLiteral("roundtableEmptyTitle")),
                 QStringList{QStringLiteral("Nobody on Roundtable is tuned here.")});
        auto rooms = panel.findChildren<QPushButton*>(QStringLiteral("roundtableEmptyRoom"));
        QCOMPARE(rooms.size(), 2);
        QVERIFY(!child<QWidget>(&panel, QStringLiteral("roundtableFooter"))->isVisible());
        rooms.at(1)->click();
        QCOMPARE(panel.roomId(), kOther);
        QVERIFY(panel.isReading());
    }

    void keyboardDocked()
    {
        Posed p;
        p.model.applyRoom(talkingRoom(QJsonArray{
            message(1, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("one")),
            message(2, QStringLiteral("b"), QStringLiteral("N3XYZ"), QStringLiteral("two"))}));
        p.model.applyRoom(roomOf(kOther, {}, {},
                                 QJsonArray{message(5, QStringLiteral("x"), QStringLiteral("AB1CD"),
                                                    QStringLiteral("elsewhere"))}));
        QWidget window;
        auto* before = new QPushButton(QStringLiteral("before"), &window);
        auto* panel = new RoundtablePanel(&p.model, &window);
        auto* after = new QPushButton(QStringLiteral("after"), &window);
        auto* layout = new QVBoxLayout(&window);
        layout->addWidget(before);
        layout->addWidget(panel);
        layout->addWidget(after);
        window.resize(340, 1500);
        panel->followSlice(0);
        window.show();
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        before->setFocus(Qt::OtherFocusReason);
        settle();

        // Tab moves in: onto the first earlier turn.
        QTest::keyClick(before, Qt::Key_Tab);
        settle();
        QWidget* focused = QApplication::focusWidget();
        QVERIFY(focused != nullptr);
        QCOMPARE(focused->property("navKey").toString(), QStringLiteral("t:20"));
        // Up and down move.
        QTest::keyClick(focused, Qt::Key_Down);
        QCOMPARE(QApplication::focusWidget()->property("navKey").toString(), QStringLiteral("t:10"));
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Down);
        QCOMPARE(QApplication::focusWidget()->property("navKey").toString(), QStringLiteral("m:1"));
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Up);
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Up);
        // Enter on an unknown turn opens Name.
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return);
        settle();
        auto* input = panel->findChild<QLineEdit*>(QStringLiteral("roundtableNameInput"));
        QVERIFY(input != nullptr && input->hasFocus());
        QTest::keyClick(input, Qt::Key_Escape);
        settle();
        QVERIFY(panel->findChild<QLineEdit*>(QStringLiteral("roundtableNameInput")) == nullptr);
        QCOMPARE(QApplication::focusWidget()->property("navKey").toString(), QStringLiteral("t:20"));

        // Escape while reading goes back to the slice; else it leaves.
        panel->readRoom(kOther);
        settle();
        panel->focusFirstItem();
        QWidget* inside = QApplication::focusWidget();
        QVERIFY(inside != nullptr && panel->isAncestorOf(inside));
        QTest::keyClick(inside, Qt::Key_Escape);
        settle();
        QVERIFY(!panel->isReading());
        QVERIFY(panel->isAncestorOf(QApplication::focusWidget()));
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
        settle();
        QCOMPARE(QApplication::focusWidget(), after);
    }

    void escapeWhilePoppedStepsBack()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        RoundtablePanel panel(&p.model);
        panel.resize(340, 1200);
        panel.followSlice(0);
        panel.setPopped(true);
        panel.show();
        settle();
        QVERIFY(!child<QToolButton>(&panel, QStringLiteral("roundtablePopBtn"))->isVisible());
        QSignalSpy back(&panel, &RoundtablePanel::stepBackRequested);
        auto* box = child<QPlainTextEdit>(&panel, QStringLiteral("roundtableBox"));
        QTest::keyClick(box, Qt::Key_Escape);
        QCOMPARE(back.size(), 1);
    }

    void splitMovesMessagesAndBox()
    {
        Posed p;
        p.model.applyRoom(talkingRoom(QJsonArray{
            message(1, QStringLiteral("a"), QStringLiteral("W4ABC"), QStringLiteral("one"))}));
        RoundtablePanel panel(&p.model);
        panel.resize(900, 600);
        panel.followSlice(0);
        panel.show();
        settle();
        panel.setSplit(true);
        settle();
        auto* column = child<QWidget>(&panel, QStringLiteral("roundtableMessagesColumn"));
        QVERIFY(column->isVisible());
        QCOMPARE(column->width(), RoundtablePanel::kMessagesColumnWidth);
        QVERIFY(column->isAncestorOf(child<QWidget>(&panel, QStringLiteral("roundtableMessages"))));
        QVERIFY(column->isAncestorOf(child<QWidget>(&panel, QStringLiteral("roundtableFooter"))));
        panel.setSplit(false);
        settle();
        QVERIFY(!column->isVisible());
        QVERIFY(child<QWidget>(&panel, QStringLiteral("roundtableContent"))
                    ->isAncestorOf(child<QWidget>(&panel, QStringLiteral("roundtableMessages"))));
    }

    void appletFollowsTheActiveSliceAndTunes()
    {
        Posed p;
        p.state.applyStationValue("sliceRooms",
                                  QStringLiteral("{\"0\":\"%1\",\"1\":\"%2\"}").arg(kRoom, kOther));
        p.model.applyRoom(talkingRoom());
        p.model.applyRoom(roomOf(kOther, {}, {}, {}));
        RadioModel radio;
        radio.addSlice();
        radio.addSlice();
        radio.setActiveSlice(0);
        SliceModel* first = radio.activeSlice();
        QVERIFY(first != nullptr);
        first->setDspMode(DSPMode::USB);
        first->setFrequency(7185000.0);
        RoundtableApplet applet(&radio, &p.model, nullptr);
        applet.resize(340, 900);
        applet.show();
        settle();
        RoundtablePanel* panel = applet.panel();
        QCOMPARE(panel->followedSlice(), first->sliceIndex());
        QCOMPARE(panel->roomId(), kRoom);
        radio.setActiveSlice(1);
        QCOMPARE(panel->roomId(), kOther);
        radio.setActiveSlice(0);
        QCOMPARE(panel->roomId(), kRoom);

        // Tune A here: the active slice to the room, in its family's mode.
        panel->readRoom(kOther);
        settle();
        child<QPushButton>(panel, QStringLiteral("roundtableTuneHereBtn"))->click();
        QCOMPARE(std::llround(first->frequency()), 7249000LL);
        QCOMPARE(first->dspMode(), DSPMode::LSB);
        QVERIFY(!panel->isReading());

        // Tuning anywhere goes back to following the slice.
        panel->readRoom(kOther);
        QVERIFY(panel->isReading());
        first->setFrequency(14200000.0);
        QVERIFY(!panel->isReading());

        // Tune greys while keyed, and is never hidden (overlay design D22).
        panel->readRoom(kOther);
        settle();
        auto* tuneHere = child<QPushButton>(panel, QStringLiteral("roundtableTuneHereBtn"));
        QVERIFY(tuneHere->isEnabled());
        panel->setTuneAllowed(false);
        QVERIFY(!tuneHere->isEnabled());
        QVERIFY(tuneHere->isVisible());
        panel->setTuneAllowed(true);
        QVERIFY(tuneHere->isEnabled());
        panel->backToSlice();
    }

    // A slice playing the past (the recordings document lists it under
    // dsr.rewound): the panel says Roundtable is paused, keeps the room's
    // table, and the note goes once the slice is live. Another slice
    // playing the past does not pause this one.
    void appletPausesWhileTheSlicePlaysThePast()
    {
        Posed p;
        p.state.applyStationValue("sliceRooms", QStringLiteral("{\"0\":\"%1\"}").arg(kRoom));
        p.model.applyRoom(talkingRoom());
        RadioModel radio;
        radio.addSlice();
        radio.setActiveSlice(0);
        SliceModel* slice = radio.activeSlice();
        QVERIFY(slice != nullptr);
        slice->setDspMode(DSPMode::USB);
        slice->setFrequency(7185000.0);
        RoundtableApplet applet(&radio, &p.model, nullptr);
        applet.resize(340, 900);
        applet.show();
        settle();
        RoundtablePanel* panel = applet.panel();
        auto* note = child<QLabel>(panel, QStringLiteral("roundtablePausedNote"));
        QVERIFY(!note->isVisible());
        QVERIFY(!panel->pausedForPast());

        const auto rewound = [](int sliceId) {
            return QJsonObject{{QStringLiteral("dsr"),
                                QJsonObject{{QStringLiteral("rewound"),
                                             QJsonArray{QJsonObject{{QStringLiteral("slice"), sliceId},
                                                                    {QStringLiteral("frequencyHz"), 7190000},
                                                                    {QStringLiteral("liveFrequencyHz"), 7185000}}}}}}};
        };
        applet.notePastDocument(rewound(slice->sliceIndex()));
        settle();
        QVERIFY(panel->pausedForPast());
        QVERIFY(note->isVisible());
        QCOMPARE(note->text(), QStringLiteral("Paused while you listen to the past."));
        // The room's table keeps showing.
        QCOMPARE(panel->roomId(), kRoom);
        QVERIFY(child<QWidget>(panel, QStringLiteral("roundtableReadings"))->isVisible());

        applet.notePastDocument(rewound(slice->sliceIndex() + 1));
        settle();
        QVERIFY(!panel->pausedForPast());
        QVERIFY(!note->isVisible());

        applet.notePastDocument(rewound(slice->sliceIndex()));
        QVERIFY(panel->pausedForPast());
        applet.notePastDocument(QJsonObject{});
        settle();
        QVERIFY(!panel->pausedForPast());
        QVERIFY(!note->isVisible());
    }

    void appletArchiveOpensTheSignInLink()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        RoundtableApplet applet(nullptr, &p.model, nullptr);
        QList<QUrl> opened;
        applet.setUrlOpener([&opened](const QUrl& url) { opened.append(url); });
        applet.resize(340, 900);
        applet.show();
        settle();
        const QUrl link(QStringLiteral("https://roundtable.example/signin?t=1"));
        // A link nobody asked for opens nothing.
        p.model.applyWebLink(link);
        QVERIFY(opened.isEmpty());
        applet.panel()->findChild<QToolButton*>(QStringLiteral("roundtableMenuBtn"))->click();
        QMenu* menu = openMenu(QStringLiteral("roundtablePanelMenu"));
        QVERIFY(menu != nullptr);
        actionNamed(menu, QStringLiteral("Archive"))->trigger();
        menu->close();
        QVERIFY(p.link.calls.contains(QStringLiteral("webSignIn")));
        p.model.applyWebLink(link);
        QCOMPARE(opened, QList<QUrl>{link});
        p.model.applyWebLink(link);
        QCOMPARE(opened.size(), 1);
        settle();
    }

    void windowShapesByWidth()
    {
        QCOMPARE(RoundtableWindow::shapeFor(599), RoundtableWindow::Shape::OneColumn);
        QCOMPARE(RoundtableWindow::shapeFor(600), RoundtableWindow::Shape::TwoColumns);
        QCOMPARE(RoundtableWindow::shapeFor(980), RoundtableWindow::Shape::TwoColumns);
        QCOMPARE(RoundtableWindow::shapeFor(981), RoundtableWindow::Shape::ThreeColumns);

        Posed p;
        p.model.applyRoom(talkingRoom());
        RoundtableWindow window(&p.model);
        auto* panel = new RoundtablePanel(&p.model);
        panel->followSlice(0);
        window.takePanel(panel);
        QVERIFY(panel->isPopped());
        window.show();
        auto* list = child<QWidget>(&window, QStringLiteral("roundtableRoomListColumn"));
        auto* rooms = child<QListWidget>(&window, QStringLiteral("roundtableRoomList"));

        window.resize(560, 600);
        settle();
        QCOMPARE(window.shape(), RoundtableWindow::Shape::OneColumn);
        QVERIFY(!window.isListShown());
        QVERIFY(panel->isVisible());
        QVERIFY(!panel->isSplit());

        window.resize(800, 600);
        settle();
        QCOMPARE(window.shape(), RoundtableWindow::Shape::TwoColumns);
        QVERIFY(window.isListShown());
        QCOMPARE(list->width(), RoundtableWindow::kRoomListWidth);
        QVERIFY(panel->isVisible());
        QVERIFY(!panel->isSplit());

        window.resize(1200, 600);
        settle();
        QCOMPARE(window.shape(), RoundtableWindow::Shape::ThreeColumns);
        QVERIFY(window.isListShown());
        QCOMPARE(list->width(), RoundtableWindow::kRoomListWidth);
        QVERIFY(panel->isSplit());
        // The room column has the width for the count on one line.
        QCOMPARE(texts(panel, QStringLiteral("roundtableCount")),
                 QStringList{QStringLiteral("5 in the room · 1 away")});

        // The list: the "N on air" count, a band heading that is not a
        // room, and the room the slice is in marked.
        QCOMPARE(child<QLabel>(&window, QStringLiteral("roundtableOnAir"))->text(),
                 QStringLiteral("8 on air"));
        QCOMPARE(rooms->count(), 3);
        QVERIFY(!(rooms->item(0)->flags() & Qt::ItemIsSelectable));
        QVERIFY(rooms->item(1)->text().startsWith(QStringLiteral("7.185.000  LSB  ·  YOU · A")));
        QVERIFY(rooms->item(2)->text().startsWith(QStringLiteral("7.249.000  LSB")));
    }

    // A frequency from the directory names no band: it is listed under the band
    // it lies in, and under Other only outside every band.
    void windowListsAFrequencyUnderItsBand()
    {
        Posed p;
        p.link.frequency = true;
        QJsonArray rooms;
        for (const qint64 hz : {7185000LL, 14225000LL, 14236000LL, 15000000LL}) {
            const QString id = QStringLiteral("fdvu-%1").arg(hz);
            const QJsonObject station{{"sourceRoom", id}, {"ref", "s"}, {"callsign", "W1TLK"}, {"hz", hz},
                                      {"family", "fdvu"}, {"keyed", false}, {"voice", "NORAV2"}};
            rooms.append(QJsonObject{{"id", id}, {"family", "fdvu"}, {"state", "quiet"},
                                     {"stations", QJsonArray{station}}});
        }
        p.model.applyRooms(QJsonObject{{"frequencyVersion", 1}, {"rooms", rooms}});
        RoundtableWindow window(&p.model);
        window.resize(800, 600);
        window.show();
        settle();
        const auto* list = child<QListWidget>(&window, QStringLiteral("roundtableRoomList"));
        QStringList headings;
        for (int i = 0; i < list->count(); ++i) {
            if (list->item(i)->flags() == Qt::NoItemFlags) { headings.append(list->item(i)->text()); }
        }
        QCOMPARE(headings, QStringList({"40M", "20M", "Other"}));
        QCOMPARE(list->count(), 7);
    }

    void windowWidePresetAndSavedGeometry()
    {
        Posed p;
        QWidget owner;
        owner.resize(400, 300);
        {
            RoundtableWindow window(&p.model, &owner);
            QVERIFY(window.isWindow());
            // The first time: the Wide preset.
            window.showAtSavedGeometry();
            settle();
            QCOMPARE(window.size(), QSize(RoundtableWindow::kWideWidth, RoundtableWindow::kWideHeight));
            window.resize(700, 480);
            window.move(40, 60);
            settle();
            QVERIFY(!AppSettings::instance().value(QLatin1String(RoundtableWindow::kGeometryKey)).toString().isEmpty());
            window.close();
        }
        RoundtableWindow again(&p.model, &owner);
        again.showAtSavedGeometry();
        settle();
        QCOMPARE(again.size(), QSize(700, 480));
        QCOMPARE(again.pos(), QPoint(40, 60));
        again.applyWidePreset();
        settle();
        QCOMPARE(again.size(), QSize(RoundtableWindow::kWideWidth, RoundtableWindow::kWideHeight));
    }

    void windowCloseBoxDocksAndCloseFromCodeDoesNot()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        QWidget top;
        auto* layout = new QVBoxLayout(&top);
        auto* applet = new RoundtableApplet(nullptr, &p.model, &top);
        layout->addWidget(applet);
        top.resize(340, 900);
        top.show();
        settle();
        RoundtablePanel* panel = applet->panel();
        QSignalSpy docked(applet, &AppletWidget::floatingWindowDocked);
        // Not valid on Windows while AppletWidget was not exported from the
        // GUI DLL: the signal's address here was MinGW's import thunk.
        QVERIFY(docked.isValid());

        // No applet panel above it: Pop out opens the window directly.
        emit panel->popOutRequested();
        settle();
        RoundtableWindow* window = applet->floatingWindow();
        QVERIFY(window != nullptr);
        QVERIFY(window->isVisible());
        QVERIFY(applet->isPoppedOut());
        QVERIFY(window->isAncestorOf(panel));
        QVERIFY(panel->isPopped());
        QVERIFY(child<QWidget>(applet, QStringLiteral("roundtablePoppedNote"))->isVisible());

        // A close from code (the quit sweep) only hides it.
        window->close();
        settle();
        QVERIFY(!window->isVisible());
        QVERIFY(applet->isPoppedOut());
        QCOMPARE(docked.size(), 0);

        // The close box docks it back.
        emit panel->popOutRequested();
        settle();
        QVERIFY(window->isVisible());
        QVERIFY(window->windowHandle() != nullptr);
        QWindowSystemInterface::handleCloseEvent<QWindowSystemInterface::SynchronousDelivery>(
            window->windowHandle());
        settle();
        QVERIFY(!window->isVisible());
        QVERIFY(!applet->isPoppedOut());
        QCOMPARE(docked.size(), 1);
        QCOMPARE(panel->parentWidget(), applet);
        QVERIFY(panel->isVisible());
        QVERIFY(!panel->isPopped());
        QVERIFY(!panel->isSplit());
        QVERIFY(!child<QWidget>(applet, QStringLiteral("roundtablePoppedNote"))->isVisible());
    }

    void putItBackThroughTheAppletPanel()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        AppletPanelWidget host;
        auto* applet = new RoundtableApplet(nullptr, &p.model, nullptr);
        host.addApplet(applet);
        host.resize(340, 900);
        host.show();
        settle();
        RoundtablePanel* panel = applet->panel();

        // The own-window button says what it does, to the eye and to
        // accessibility, so it is not taken for the container's Pop Out.
        auto* own = child<QToolButton>(panel, QStringLiteral("roundtablePopBtn"));
        QCOMPARE(own->toolTip(), QStringLiteral("Open in its own window"));
        QCOMPARE(own->accessibleName(), QStringLiteral("Open in its own window"));
        QAccessibleInterface* face = QAccessible::queryAccessibleInterface(own);
        QVERIFY(face != nullptr);
        QCOMPARE(face->text(QAccessible::Name), QStringLiteral("Open in its own window"));
        // The panel's menu and its button say the same; "Pop out" is the
        // container's word.
        auto* more = child<QToolButton>(panel, QStringLiteral("roundtableMenuBtn"));
        QCOMPARE(more->toolTip(), QStringLiteral("Archive, settings and open in its own window"));
        more->click();
        QMenu* menu = openMenu(QStringLiteral("roundtablePanelMenu"));
        QVERIFY(menu != nullptr);
        QVERIFY(actionNamed(menu, QStringLiteral("Pop out")) == nullptr);
        QVERIFY(actionNamed(menu, QStringLiteral("Open in its own window")) != nullptr);
        menu->close();
        settle();

        own->click();
        settle();
        QVERIFY(host.isAppletFloating(applet));
        QVERIFY(applet->isPoppedOut());
        QVERIFY(applet->floatingWindow()->isVisible());
        QCOMPARE(AppSettings::instance().value(QStringLiteral("AppletroundtableFloating")).toString(),
                 QStringLiteral("True"));

        child<QPushButton>(applet, QStringLiteral("roundtablePutBackBtn"))->click();
        settle();
        QVERIFY(!host.isAppletFloating(applet));
        QVERIFY(!applet->isPoppedOut());
        QVERIFY(!applet->floatingWindow()->isVisible());
        QCOMPARE(panel->parentWidget(), applet);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("AppletroundtableFloating")).toString(),
                 QStringLiteral("False"));

        // Again, and the close box: the panel knows it is docked.
        host.floatApplet(applet);
        settle();
        QVERIFY(host.isAppletFloating(applet));
        QWindowSystemInterface::handleCloseEvent<QWindowSystemInterface::SynchronousDelivery>(
            applet->floatingWindow()->windowHandle());
        settle();
        QVERIFY(!host.isAppletFloating(applet));
        QVERIFY(!applet->isPoppedOut());
    }

    void managedPopOutIsThePopOutContainer()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        ManagedWorkspace w(&p.model);
        QVERIFY(w.ok);
        settle();
        // A container hosts the applet, not the panel.
        QVERIFY(w.roundtable->parentWidget() != &w.host);
        QVERIFY(!w.roundtable->isPoppedOut());

        // The panel's own arrow finds the panel through the container and
        // opens Roundtable's own window; the entry stays where it was.
        ContainerArrangeController* arrange = w.manager->arrangeController();
        const quint64 revision = w.store.snapshot().revision;
        emit w.roundtable->panel()->popOutRequested();
        settle();
        QVERIFY(w.roundtable->isPoppedOut());
        QVERIFY(w.roundtable->floatingWindow()->isVisible());
        QVERIFY(w.host.isAppletFloating(w.roundtable));
        QCOMPARE(w.store.snapshot().containers.size(), 1);
        QCOMPARE(w.store.snapshot().revision, revision);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("AppletroundtableFloating")).toString(),
                 QStringLiteral("True"));

        // Its close box docks it, and the panel knows.
        QWindowSystemInterface::handleCloseEvent<QWindowSystemInterface::SynchronousDelivery>(
            w.roundtable->floatingWindow()->windowHandle());
        settle();
        QVERIFY(!w.roundtable->isPoppedOut());
        QVERIFY(!w.host.isAppletFloating(w.roundtable));
        QCOMPARE(AppSettings::instance().value(QStringLiteral("AppletroundtableFloating")).toString(),
                 QStringLiteral("False"));

        // Put it back here docks it too.
        emit w.roundtable->panel()->popOutRequested();
        settle();
        QVERIFY(w.roundtable->isPoppedOut());
        child<QPushButton>(w.roundtable, QStringLiteral("roundtablePutBackBtn"))->click();
        settle();
        QVERIFY(!w.roundtable->isPoppedOut());
        QVERIFY(!w.host.isAppletFloating(w.roundtable));
        QCOMPARE(w.store.snapshot().containers.size(), 1);

        // The container menu's Pop Out: a pop-out container, as for every
        // other applet (JJ, PR 657), not Roundtable's own window.
        QVERIFY(arrange->popOut(w.roundtableEntry).ok);
        settle();
        QCOMPARE(w.store.snapshot().containers.size(), 2);
        QVERIFY(w.store.snapshot().containers.last().popOutShell);
        QCOMPARE(w.store.snapshot().containers.last().contents.first().id, w.roundtableEntry);
        QVERIFY(!w.roundtable->isPoppedOut());
        QVERIFY(w.host.isAppletFloating(w.roundtable));
        QCOMPARE(AppSettings::instance().value(QStringLiteral("AppletroundtableFloating")).toString(),
                 QStringLiteral("False"));
        QVERIFY(arrange->returnEntry(w.roundtableEntry).ok);
        settle();
        QCOMPARE(w.store.snapshot().containers.size(), 1);
        QVERIFY(!w.host.isAppletFloating(w.roundtable));

        // So does every other applet.
        QVERIFY(arrange->popOut(w.monitorEntry).ok);
        settle();
        QCOMPARE(w.store.snapshot().containers.size(), 2);
        QVERIFY(w.store.snapshot().containers.last().popOutShell);
        QCOMPARE(w.store.snapshot().containers.last().contents.first().id, w.monitorEntry);
        QVERIFY(w.host.isAppletFloating(w.monitor));
        QVERIFY(!w.roundtable->isPoppedOut());
    }

    void managedWindowReopensAtLaunch()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        // Last session: the window at 700 x 480 at (40, 60), open at quit.
        {
            QWidget owner;
            RoundtableWindow window(&p.model, &owner);
            window.showAtSavedGeometry();
            settle();
            window.resize(700, 480);
            window.move(40, 60);
            settle();
            window.close();
        }
        QVERIFY(!AppSettings::instance().value(QLatin1String(RoundtableWindow::kGeometryKey)).toString().isEmpty());
        AppSettings::instance().setValue(QStringLiteral("AppletroundtableFloating"), QStringLiteral("True"));

        {
            ManagedWorkspace w(&p.model);
            QVERIFY(w.ok);
            settle();
            QVERIFY(w.roundtable->isPoppedOut());
            RoundtableWindow* window = w.roundtable->floatingWindow();
            QVERIFY(window->isVisible());
            QCOMPARE(window->size(), QSize(700, 480));
            QCOMPARE(window->pos(), QPoint(40, 60));
            QCOMPARE(window->screen(), QGuiApplication::screenAt(QPoint(40 + 350, 60 + 240)));
            QVERIFY(w.host.isAppletFloating(w.roundtable));
            // No shell for it, and the monitor's own key did not move it.
            QCOMPARE(w.store.snapshot().containers.size(), 1);
            QVERIFY(!w.host.isAppletFloating(w.monitor));

            // Quit closes the window without docking it: it stays open for
            // the next launch.
            QApplication::closeAllWindows();
            settle();
            QVERIFY(!window->isVisible());
            QCOMPARE(AppSettings::instance().value(QStringLiteral("AppletroundtableFloating")).toString(),
                     QStringLiteral("True"));
        }

        // The next launch: open again; its close box docks it, and the
        // launch after that leaves it docked.
        {
            ManagedWorkspace w(&p.model);
            QVERIFY(w.ok);
            settle();
            QVERIFY(w.roundtable->isPoppedOut());
            QWindowSystemInterface::handleCloseEvent<QWindowSystemInterface::SynchronousDelivery>(
                w.roundtable->floatingWindow()->windowHandle());
            settle();
            QVERIFY(!w.roundtable->isPoppedOut());
            QCOMPARE(AppSettings::instance().value(QStringLiteral("AppletroundtableFloating")).toString(),
                     QStringLiteral("False"));
        }
        {
            ManagedWorkspace w(&p.model);
            QVERIFY(w.ok);
            settle();
            QVERIFY(!w.roundtable->isPoppedOut());
        }
    }

    void windowKeyboard()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        p.model.applyRoom(roomOf(kOther, {}, {},
                                 QJsonArray{message(5, QStringLiteral("x"), QStringLiteral("AB1CD"),
                                                    QStringLiteral("elsewhere"))}));
        RoundtableWindow window(&p.model);
        auto* panel = new RoundtablePanel(&p.model);
        panel->followSlice(0);
        window.takePanel(panel);
        window.resize(1200, 600);
        window.show();
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        settle();
        auto* search = child<QLineEdit>(&window, QStringLiteral("roundtableRoomSearch"));
        auto* rooms = child<QListWidget>(&window, QStringLiteral("roundtableRoomList"));

        // / searches.
        QTest::keyClick(&window, Qt::Key_Slash);
        QVERIFY(search->hasFocus());
        QTest::keyClicks(search, QStringLiteral("7.249"));
        settle();
        QCOMPARE(rooms->count(), 2);
        // Down moves into the list, Enter goes into the room.
        QTest::keyClick(search, Qt::Key_Down);
        QVERIFY(rooms->hasFocus());
        QCOMPARE(rooms->currentItem()->text().left(9), QStringLiteral("7.249.000"));
        QTest::keyClick(rooms, Qt::Key_Return);
        settle();
        QCOMPARE(panel->roomId(), kOther);
        QVERIFY(panel->isReading());
        // Escape in the list clears the search.
        rooms->setFocus(Qt::OtherFocusReason);
        QTest::keyClick(rooms, Qt::Key_Escape);
        settle();
        QVERIFY(search->text().isEmpty());
        QCOMPARE(rooms->count(), 3);

        // One column: Enter shows the room in place of the list, Escape in
        // the room goes back to the list.
        panel->backToSlice();
        window.resize(560, 600);
        settle();
        QVERIFY(!window.isListShown());
        QTest::keyClick(&window, Qt::Key_Slash);
        settle();
        QVERIFY(window.isListShown());
        QVERIFY(search->hasFocus());
        QTest::keyClick(search, Qt::Key_Return);
        settle();
        // The list kept its place: Enter opens the room picked before.
        QVERIFY(!window.isListShown());
        QCOMPARE(panel->roomId(), kOther);
        auto* box = child<QPlainTextEdit>(panel, QStringLiteral("roundtableBox"));
        box->setFocus(Qt::OtherFocusReason);
        QTest::keyClick(box, Qt::Key_Escape);
        settle();
        QVERIFY(window.isListShown());
        QVERIFY(rooms->hasFocus());
    }

    void aRoomsRefreshLeavesThePickedRowAlone()
    {
        // JJ's log (2026-10-26): about every 2 s, with a room picked in the
        // pop-out's list, "Cannot create accessible child interface for
        // object: QListWidget(name = "roundtableRoomList") index: 1 type:
        // QAccessible::SelectionRemove" and "Invalid child in
        // QAccessibleEvent". Each rooms refresh cleared and refilled the
        // list, so accessibility heard the pick removed and added again.
        // A refresh of the same rooms now tells accessibility only of the
        // rows' new text, nothing about the rows or the pick; one that
        // brings a room in refills it with no event for a row that is gone.
        Posed p;
        p.model.applyRoom(talkingRoom());
        RoundtableWindow window(&p.model);
        auto* panel = new RoundtablePanel(&p.model);
        panel->followSlice(0);
        window.takePanel(panel);
        window.resize(1200, 600);
        window.show();
        settle();
        auto* rooms = child<QListWidget>(&window, QStringLiteral("roundtableRoomList"));
        QCOMPARE(rooms->count(), 3);
        // 7.249 picked: the heading, 7.185, 7.249.
        rooms->setCurrentRow(2);
        QVERIFY(rooms->currentItem()->isSelected());
        settle();

        // Accessibility active offscreen; as the macOS platform does, every
        // event's interface is asked for.
        struct Heard {
            int listRowEvents = 0;
            int stale = 0;
        };
        static Heard s_heard;
        s_heard = Heard{};
        const QAccessible::UpdateHandler previous = QAccessible::installUpdateHandler(
            [](QAccessibleEvent* event) {
                // The rows or the pick changing; a row's new text (a model
                // DataChanged) is news accessibility should have.
                const bool rowsOrPick = event->type() == QAccessible::SelectionRemove
                    || event->type() == QAccessible::SelectionAdd || event->type() == QAccessible::Selection
                    || (event->type() == QAccessible::TableModelChanged
                        && static_cast<QAccessibleTableModelChangeEvent*>(event)->modelChangeType()
                               != QAccessibleTableModelChangeEvent::DataChanged);
                if (rowsOrPick && event->object() != nullptr
                    && event->object()->objectName() == QLatin1String("roundtableRoomList")) {
                    ++s_heard.listRowEvents;
                }
                if (event->child() >= 0 && event->accessibleInterface() == nullptr) {
                    ++s_heard.stale;
                }
            });
        // Every exit, a failed check too, takes the handler, the switch and
        // what was heard back, so no later test runs with them.
        const bool wasActive = QAccessible::isActive();
        bool undone = false;
        const auto undo = [&undone, previous, wasActive]() {
            if (undone) {
                return;
            }
            undone = true;
            setAccessibilityActive(wasActive);
            QAccessible::installUpdateHandler(previous);
        };
        const auto restore = qScopeGuard([&undo]() {
            undo();
            s_heard = Heard{};
        });
        setAccessibilityActive(true);
        // Off, no item view sends an event and both halves below would
        // pass or fail on nothing.
        QVERIFY(QAccessible::isActive());
        QTest::failOnWarning(QRegularExpression(QStringLiteral("Cannot create accessible child interface")));
        QTest::failOnWarning(QRegularExpression(QStringLiteral("Invalid child in QAccessibleEvent")));
        const auto refresh = [&p](int members) {
            const QJsonArray fresh{
                QJsonObject{{QStringLiteral("id"), kRoom}, {QStringLiteral("hz"), 7185000},
                            {QStringLiteral("members"), members}},
                QJsonObject{{QStringLiteral("id"), kOther}, {QStringLiteral("hz"), 7249000},
                            {QStringLiteral("members"), 3}}};
            p.model.applyRooms(QJsonObject{{QStringLiteral("rooms"), fresh}});
            settle();
        };

        // The refresh every couple of seconds: the same rooms, new counts,
        // with the window shown and put away (docked: hidden, not closed).
        QListWidgetItem* picked = rooms->currentItem();
        for (int members = 6; members < 9; ++members) {
            refresh(members);
        }
        window.hide();
        settle();
        refresh(9);
        refresh(10);
        window.show();
        settle();
        QCOMPARE(s_heard.listRowEvents, 0);
        QCOMPARE(rooms->currentItem(), picked);
        QVERIFY(rooms->item(1)->text().contains(QStringLiteral("    10")));

        // A refresh that brings a room in below the heading and above the
        // pick: refilled, the pick kept, nothing about a row that is gone.
        const QJsonArray grown{
            QJsonObject{{QStringLiteral("id"), kRoom}, {QStringLiteral("hz"), 7185000},
                        {QStringLiteral("members"), 4}},
            QJsonObject{{QStringLiteral("id"), QStringLiteral("lsb-7200000")}, {QStringLiteral("hz"), 7200000},
                        {QStringLiteral("members"), 2}},
            QJsonObject{{QStringLiteral("id"), kOther}, {QStringLiteral("hz"), 7249000},
                        {QStringLiteral("members"), 3}}};
        p.model.applyRooms(QJsonObject{{QStringLiteral("rooms"), grown}});
        settle();
        undo();
        const Heard heard = s_heard;

        QCOMPARE(rooms->count(), 4);
        QVERIFY(heard.listRowEvents > 0);
        QCOMPARE(heard.stale, 0);
        QVERIFY(rooms->currentItem() != nullptr);
        QCOMPARE(rooms->currentItem()->text().left(9), QStringLiteral("7.249.000"));
        QVERIFY(rooms->currentItem()->isSelected());
    }

    // The refresh tick rewrote the connection line's style sheet each time,
    // redrawing it with nothing changed; a change of state still redraws it.
    void theConnectionLineRedrawsOnlyWhenItChanges()
    {
        Posed p;
        p.model.applyRoom(talkingRoom());
        RoundtablePanel panel(&p.model);
        panel.resize(340, 900);
        panel.followSlice(0);
        panel.show();
        QVERIFY(QTest::qWaitForWindowExposed(&panel));
        settle();
        auto* line = child<QLabel>(&panel, QStringLiteral("roundtableConnectionLine"));
        panel.refreshNow();
        QTest::qWait(50);
        RepaintCount count(line);
        for (int i = 0; i < 20; ++i) {
            panel.refreshNow();
            QCoreApplication::processEvents();
        }
        QTest::qWait(50);
        QCOMPARE(count.paints, 0);
        p.setLink(RoundtableModel::LinkState::Reconnecting, g_now - 75000);
        QTRY_VERIFY(count.paints > 0);
        QVERIFY(line->text().startsWith(QStringLiteral("Reconnecting")));
    }
};

QTEST_MAIN(TstRoundtablePanel)
#include "tst_roundtable_panel.moc"

