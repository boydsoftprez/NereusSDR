// no-port-check: NereusSDR-original.
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// tests/tst_roundtable_panel_rebuild.cpp  (NereusSDR)
// =================================================================
//
// What a live room's steady traffic costs the Roundtable panel on the
// screen thread, with the workspace look and its live theming on (as the
// app runs). A realistic room: eight stations with readings, a talker,
// twelve earlier turns and thirty messages. One second of a live room is
// a band list update (each room's summary carries its latest readings), a
// signal report from everyone, one station's report dropping out and
// another's coming back, and the 1 s tick. None of that changes an earlier
// turn or a message, so neither section may make a widget or set a style
// sheet. A new message makes its own row and nothing else. The passes are
// timed and printed (not asserted: the clock is the machine's).
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-02: Created. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-12-18: Each case starts with no saved read point. Brian Sutton
//               (W4KZO), AI-assisted via Claude Code / Opus 5.5.
// =================================================================

#include <QtTest/QtTest>

#include <QApplication>
#include <QElapsedTimer>
#include <QFrame>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLoggingCategory>
#include <QPointer>
#include <QScrollArea>
#include <QScrollBar>

#include <algorithm>

#include "core/AppSettings.h"
#include "core/roundtable/RoundtableState.h"
#include "core/session/IStationLink.h"
#include "gui/roundtable/RoundtablePanel.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/RoundtableModel.h"
#include "models/RoundtableReadMarks.h"

using namespace NereusSDR;

namespace {

constexpr qint64 kNow = 1'800'000'000'000LL;
const QString kRoom = QStringLiteral("lsb-7185000");
constexpr int kMembers = 8;
constexpr int kEarlierTurns = 12;
constexpr int kMessages = 30;
constexpr int kPasses = 20;

qint64 g_now = kNow;

class QuietLink : public IStationLink {
public:
    CommandOutcome requestAddSlice(const QString&) override { return {}; }
    CommandOutcome requestAddSliceOnPan(const QString&) override { return {}; }
    CommandOutcome requestRemoveSlice(int) override { return {}; }
    CommandOutcome requestActiveSlice(int) override { return {}; }
    CommandOutcome requestSliceSampleRate(int, int) override { return {}; }
    bool roundtableAvailable() const override { return true; }
};

QString callOf(int i)
{
    static const QStringList calls{QStringLiteral("KG4VCF"), QStringLiteral("W4ABC"),
                                   QStringLiteral("N3XYZ"),  QStringLiteral("K9AWY"),
                                   QStringLiteral("W1TLK"),  QStringLiteral("VE3QRP"),
                                   QStringLiteral("G4DXX"),  QStringLiteral("AA5BB")};
    return calls.at(i % calls.size());
}

QString refOf(int i)
{
    return i == 0 ? QStringLiteral("me") : QStringLiteral("r%1").arg(i);
}

QJsonObject reading(double dbm, qint64 ageMs, qint64 turn, bool present = true)
{
    return QJsonObject{{QStringLiteral("dbm"), dbm}, {QStringLiteral("t"), g_now - ageMs},
                       {QStringLiteral("present"), present}, {QStringLiteral("turn"), turn}};
}

QJsonObject member(int i, const QJsonValue& rd)
{
    return QJsonObject{{QStringLiteral("ref"), refOf(i)},        {QStringLiteral("callsign"), callOf(i)},
                       {QStringLiteral("nth"), 1},               {QStringLiteral("grid"), QStringLiteral("EM73")},
                       {QStringLiteral("km"), 100.0 * i},        {QStringLiteral("offsetHz"), 0},
                       {QStringLiteral("joining"), false},       {QStringLiteral("away"), false},
                       {QStringLiteral("keyed"), i == 4},        {QStringLiteral("you"), i == 0},
                       {QStringLiteral("reading"), rd}};
}

// Everyone but you hears the talker, at a level that moves with `sample`.
QJsonArray members(int sample, int droppedOut = -1)
{
    QJsonArray out;
    out.append(member(0, QJsonValue::Null));
    for (int i = 1; i < kMembers; ++i) {
        out.append(member(i, i == droppedOut ? QJsonValue(QJsonValue::Null)
                                             : QJsonValue(reading(-60.0 - 3 * i - (sample % 5), 400 + 100 * i, 300))));
    }
    return out;
}

QJsonObject talker(int i)
{
    return QJsonObject{{QStringLiteral("ref"), refOf(i)}, {QStringLiteral("callsign"), callOf(i)},
                       {QStringLiteral("nth"), 1}};
}

QJsonObject turn(qint64 id, const QString& kind, const QJsonArray& talkers, qint64 start, const QJsonValue& end)
{
    return QJsonObject{{QStringLiteral("id"), id},           {QStringLiteral("kind"), kind},
                       {QStringLiteral("talkers"), talkers}, {QStringLiteral("start"), start},
                       {QStringLiteral("end"), end},         {QStringLiteral("ending"), false},
                       {QStringLiteral("names"), QJsonArray{}}, {QStringLiteral("heard"), 6},
                       {QStringLiteral("mine"), QJsonValue::Null}};
}

QJsonArray earlierTurns()
{
    QJsonArray out;
    for (int i = 0; i < kEarlierTurns; ++i) {
        const qint64 end = kNow - 60000 - 120000 * i;
        const QString kind = i % 4 == 1 ? QStringLiteral("unknown")
                           : i % 4 == 3 ? QStringLiteral("doubled") : QStringLiteral("talking");
        const QJsonArray talkers = kind == QLatin1String("unknown") ? QJsonArray{}
            : kind == QLatin1String("doubled") ? QJsonArray{talker(1 + i % 7), talker(1 + (i + 1) % 7)}
                                               : QJsonArray{talker(1 + i % 7)};
        out.append(turn(200 - i, kind, talkers, end - 90000, end));
    }
    return out;
}

QJsonObject message(qint64 id)
{
    const int who = static_cast<int>(id % kMembers);
    QString text = QStringLiteral("Message %1: good copy here, 59 into the area, thanks for the turn.").arg(id);
    if (id % 7 == 0) {
        text += QStringLiteral(" **QSL** via https://example.org/log");
    }
    if (id % 11 == 0) {
        text += QStringLiteral(" KG4VCF are you on?");
    }
    QJsonObject m{{QStringLiteral("id"), id},         {QStringLiteral("ref"), refOf(who)},
                  {QStringLiteral("callsign"), callOf(who)}, {QStringLiteral("nth"), 1},
                  {QStringLiteral("t"), kNow - 1800000 + 60000 * id}, {QStringLiteral("state"), QStringLiteral("shown")},
                  {QStringLiteral("text"), text}};
    if (id % 3 == 0) {
        m.insert(QStringLiteral("dbm"), -67.0);
    }
    return m;
}

QJsonArray messages(int count)
{
    QJsonArray out;
    for (int i = 1; i <= count; ++i) {
        out.append(message(i));
    }
    return out;
}

QJsonObject liveRoom(int sample, int droppedOut = -1, int messageCount = kMessages)
{
    return QJsonObject{{QStringLiteral("type"), QStringLiteral("room")}, {QStringLiteral("id"), kRoom},
                       {QStringLiteral("members"), members(sample, droppedOut)},
                       {QStringLiteral("now"), QJsonArray{turn(300, QStringLiteral("talking"), QJsonArray{talker(4)},
                                                               kNow - 42000, QJsonValue::Null)}},
                       {QStringLiteral("earlier"), earlierTurns()},
                       {QStringLiteral("messages"), messages(messageCount)}};
}

QJsonObject summary(int sample)
{
    QJsonArray readings;
    for (int i = 1; i < kMembers; ++i) {
        readings.append(-60.0 - 3 * i - (sample % 5));
    }
    return QJsonObject{{QStringLiteral("id"), kRoom},     {QStringLiteral("band"), QStringLiteral("40m")},
                       {QStringLiteral("family"), QStringLiteral("lsb")}, {QStringLiteral("hz"), 7185000},
                       {QStringLiteral("state"), QStringLiteral("talking")},
                       {QStringLiteral("talkers"), QJsonArray{callOf(4)}},
                       {QStringLiteral("members"), kMembers}, {QStringLiteral("messages"), kMessages},
                       {QStringLiteral("last"), g_now},    {QStringLiteral("heard"), kMembers - 1},
                       {QStringLiteral("readings"), readings}};
}

struct Posed {
    QuietLink link;
    RoundtableState state;
    RoundtableModel model;

    Posed()
    {
        model.attachStation(&link, &state);
        state.applyStationValue("linkSince", 0);
        state.applyStationValue("linkState", static_cast<int>(RoundtableModel::LinkState::Live));
        state.applyStationValue("sliceRooms", QStringLiteral("{\"0\":\"%1\"}").arg(kRoom));
        model.applyRooms(QJsonObject{{QStringLiteral("rooms"), QJsonArray{summary(0)}}});
        model.applyRoom(liveRoom(0));
    }

    ~Posed() { model.detach(); }
};

void settle()
{
    for (int i = 0; i < 4; ++i) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCoreApplication::processEvents();
    }
}

// Widgets made in, and style sheets set on, the sections watched.
class SectionWatch : public QObject {
public:
    explicit SectionWatch(QList<QWidget*> sections) : m_sections(std::move(sections))
    {
        qApp->installEventFilter(this);
    }
    ~SectionWatch() override { qApp->removeEventFilter(this); }

    int made = 0;
    int restyled = 0;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        const QEvent::Type type = event->type();
        if ((type != QEvent::ChildAdded && type != QEvent::StyleChange) || !watched->isWidgetType()) {
            return false;
        }
        auto* w = static_cast<QWidget*>(watched);
        const bool inside = std::any_of(m_sections.cbegin(), m_sections.cend(), [w](QWidget* section) {
            return section == w || section->isAncestorOf(w);
        });
        if (!inside) {
            return false;
        }
        if (type == QEvent::ChildAdded) {
            if (static_cast<QChildEvent*>(event)->child()->isWidgetType()) {
                ++made;
            }
        } else {
            ++restyled;
        }
        return false;
    }

private:
    QList<QWidget*> m_sections;
};

// One second of a live room that changes no earlier turn and no message,
// each part timed (with the event loop it causes) into `ns`.
void oneLiveSecond(Posed& p, RoundtablePanel& panel, int sample, qint64 ns[4])
{
    QElapsedTimer clock;
    g_now += 1000;
    clock.start();
    p.model.applyRoomsDelta(QJsonObject{{QStringLiteral("change"), QJsonArray{summary(sample)}}});
    settle();
    ns[0] += clock.nsecsElapsed();
    // Everyone's report moves.
    clock.restart();
    p.model.applyRoom(liveRoom(sample, 1 + (sample + kMembers - 2) % (kMembers - 1)));
    settle();
    ns[1] += clock.nsecsElapsed();
    // One station's report drops out and the previous one's comes back.
    clock.restart();
    p.model.applyRoom(liveRoom(sample, 1 + sample % (kMembers - 1)));
    settle();
    ns[2] += clock.nsecsElapsed();
    clock.restart();
    panel.refreshNow();
    settle();
    ns[3] += clock.nsecsElapsed();
}

} // namespace

class TstRoundtablePanelRebuild : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.connection.warning=false\n"
                                                        "nereus.container.debug=false"));
        RoundtableModel::setClockForTest([] { return g_now; });
        AppSettings::instance().setValue(QStringLiteral("User/Callsign"), QStringLiteral("KG4VCF"));
        // The app's look and its live theming, as the panel runs in the app.
        WorkspacePreview::setEnabledForTest(true);
        WorkspacePreview::installLiveTheming(*qApp);
    }

    void cleanupTestCase()
    {
        WorkspacePreview::setEnabledForTest(false);
        RoundtableModel::setClockForTest({});
    }

    void init()
    {
        g_now = kNow;
        // Each case starts with no saved read point (RoundtableReadMarks).
        AppSettings::instance().remove(QLatin1String(RoundtableReadMarks::kSettingsKey));
    }

    void aLiveSecondRemakesNoTurnOrMessage()
    {
        Posed p;
        RoundtablePanel panel(&p.model);
        panel.resize(340, 900);
        panel.followSlice(0);
        panel.show();
        settle();
        QCOMPARE(panel.roomId(), kRoom);
        QCOMPARE(panel.findChildren<QFrame*>(QStringLiteral("roundtableMessageRow")).size(), kMessages);
        QCOMPARE(panel.findChildren<QFrame*>(QStringLiteral("roundtableTurnRow")).size(), kEarlierTurns);
        const QList<QFrame*> rows = panel.findChildren<QFrame*>(QStringLiteral("roundtableMessageRow"));
        const QList<QFrame*> turns = panel.findChildren<QFrame*>(QStringLiteral("roundtableTurnRow"));
        auto* earlier = panel.findChild<QWidget*>(QStringLiteral("roundtableEarlier"));
        auto* messagesSection = panel.findChild<QWidget*>(QStringLiteral("roundtableMessages"));
        auto* head = panel.findChild<QWidget*>(QStringLiteral("roundtableHeader"));
        QVERIFY(earlier && messagesSection && head);

        SectionWatch watch({earlier, messagesSection, head});
        qint64 ns[4] = {0, 0, 0, 0};
        for (int pass = 1; pass <= kPasses; ++pass) {
            oneLiveSecond(p, panel, pass, ns);
        }
        const auto ms = [](qint64 total) { return static_cast<double>(total) / 1.0e6 / kPasses; };
        qInfo("one live second: %.2f ms (band list %.2f, %d reports %.2f, a report out and back %.2f, "
              "the tick %.2f); widgets made %d, style sheets set %d in the header, earlier turns and messages",
              ms(ns[0] + ns[1] + ns[2] + ns[3]), ms(ns[0]), kMembers - 1, ms(ns[1]), ms(ns[2]), ms(ns[3]),
              watch.made, watch.restyled);
        QCOMPARE(watch.made, 0);
        QCOMPARE(watch.restyled, 0);
        QVERIFY(panel.findChildren<QFrame*>(QStringLiteral("roundtableMessageRow")) == rows);
        QVERIFY(panel.findChildren<QFrame*>(QStringLiteral("roundtableTurnRow")) == turns);
    }

    void aNewMessageMakesOnlyItsRow()
    {
        Posed p;
        RoundtablePanel panel(&p.model);
        panel.resize(340, 900);
        panel.followSlice(0);
        panel.show();
        settle();
        const QList<QFrame*> before = panel.findChildren<QFrame*>(QStringLiteral("roundtableMessageRow"));
        QCOMPARE(before.size(), kMessages);
        QList<QPointer<QFrame>> kept;
        for (QFrame* row : before) {
            kept.append(row);
        }
        QList<QLabel*> oldLabels;
        for (QFrame* row : before) {
            oldLabels.append(row->findChildren<QLabel*>());
        }

        // Restyles of the rows and labels that were already there.
        class OldRestyles : public QObject {
        public:
            QSet<QObject*> watched;
            int restyled = 0;
            bool eventFilter(QObject* o, QEvent* e) override
            {
                if (e->type() == QEvent::StyleChange && watched.contains(o)) {
                    ++restyled;
                }
                return false;
            }
        } restyles;
        for (QFrame* row : before) {
            restyles.watched.insert(row);
        }
        for (QLabel* label : std::as_const(oldLabels)) {
            restyles.watched.insert(label);
        }
        qApp->installEventFilter(&restyles);

        QElapsedTimer clock;
        qint64 totalNs = 0;
        for (int pass = 1; pass <= kPasses; ++pass) {
            g_now += 1000;
            clock.start();
            p.model.applyRoom(liveRoom(0, -1, kMessages + pass));
            settle();
            totalNs += clock.nsecsElapsed();
        }
        qApp->removeEventFilter(&restyles);
        qInfo("a new message in a room of %d: %.2f ms; restyles of rows already shown %d",
              kMessages, static_cast<double>(totalNs) / 1.0e6 / kPasses, restyles.restyled);

        const QList<QFrame*> after = panel.findChildren<QFrame*>(QStringLiteral("roundtableMessageRow"));
        QCOMPARE(after.size(), kMessages + kPasses);
        // The rows already shown are the same widgets, in the same order.
        for (int i = 0; i < kMessages; ++i) {
            QVERIFY2(!kept.at(i).isNull(), qPrintable(QStringLiteral("row %1 was remade").arg(i)));
            QVERIFY(after.at(i) == kept.at(i).data());
            QVERIFY(kept.at(i)->isVisible());
        }
        QCOMPARE(restyles.restyled, 0);
        // The newest shows at once and is marked new.
        QFrame* newest = after.last();
        QVERIFY(newest->isVisible());
        QCOMPARE(newest->property("messageId").toLongLong(), static_cast<qint64>(kMessages + kPasses));
        QCOMPARE(newest->property("isNew").toBool(), true);
    }
};

QTEST_MAIN(TstRoundtablePanelRebuild)
#include "tst_roundtable_panel_rebuild.moc"
