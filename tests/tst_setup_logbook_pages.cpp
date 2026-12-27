// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of Setup's logbook pages, with stand-in services on this computer.
#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/logbook/EqslService.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/logbook/LotwService.h"
#include "core/logbook/QrzLogbook.h"
#include "core/logbook/SignInStore.h"
#include "core/logbook/WsjtxLogging.h"
#include "core/qrz/QrzLookupService.h"
#include "core/wavelog/WavelogSync.h"
#include "core/wavelog/WavelogUploads.h"
#include "fakes/FakeHttpService.h"
#include "fakes/FakeLogbookAccess.h"
#include "fakes/FakeWavelogServer.h"
#include "gui/SetupDialog.h"
#include "gui/setup/logbook/EqslPage.h"
#include "gui/setup/logbook/LogbookOverviewPage.h"
#include "gui/setup/logbook/LotwPage.h"
#include "gui/setup/logbook/QrzPage.h"
#include "gui/setup/logbook/SpotsPage.h"
#include "gui/setup/logbook/WavelogLogPage.h"
#include "gui/setup/logbook/WsjtxPage.h"
#include "models/RadioModel.h"

#include <QCheckBox>
#include <QComboBox>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QMutex>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QtTest>

using namespace NereusSDR;
using NereusSDR::Test::FakeHttpService;
using NereusSDR::Test::FakeLogbookAccess;
using NereusSDR::Test::FakeWavelogServer;

namespace {

const QString kWavelogKey = QStringLiteral("wl2_walrus-lantern");
const QString kOtherKey = QStringLiteral("wl2_pickle-orbit");
const QString kPassword = QStringLiteral("marmot-teacup");
const QString kQrzKey = QStringLiteral("ABCD-0A0B-1C1D-2E2F");
const QStringList kSecrets{kWavelogKey, kOtherKey, kPassword, kQrzKey};

const QByteArray kQrzLogin = "<?xml version=\"1.0\"?><QRZDatabase><Session><Key>invented-session</Key></Session></QRZDatabase>";
const QByteArray kQrzRefused = "<?xml version=\"1.0\"?><QRZDatabase><Session><Error>Username/password incorrect </Error></Session></QRZDatabase>";
const QByteArray kQrzStatus = "RESULT=OK&ACTION=STATUS&CALLSIGN=W1QRA&COUNT=2";
const QByteArray kEmptyInbox = "<HTML><BODY>You have no log entries</BODY></HTML>";
const QByteArray kEmptyReport = "ARRL Logbook of the World Status Report\r\n<PROGRAMID:4>LoTW\r\n"
                                "<APP_LoTW_LASTQSL:19>2026-12-22 03:04:05\r\n<eoh>\r\n<APP_LoTW_EOF>\r\n";

QMutex s_mutex;
QString s_logged;
QtMessageHandler s_before{nullptr};
void capture(QtMsgType type, const QMessageLogContext& context, const QString& text)
{
    {
        const QMutexLocker lock(&s_mutex);
        s_logged += text + '\n';
    }
    if (s_before) { s_before(type, context, text); }
}

using Kept = QMap<QString, SignIn>;
struct Shelf final : SignInStore {
    explicit Shelf(std::shared_ptr<Kept> kept) : m_kept(std::move(kept)) {}
    std::optional<SignIn> read(const QString& service) override
    {
        const QMutexLocker lock(&s_mutex);
        return m_kept->contains(service) ? std::optional(m_kept->value(service)) : std::nullopt;
    }
    bool write(const QString& service, const SignIn& signIn) override
    {
        const QMutexLocker lock(&s_mutex);
        m_kept->insert(service, signIn);
        return true;
    }
    bool forget(const QString& service) override
    {
        const QMutexLocker lock(&s_mutex);
        m_kept->remove(service);
        return true;
    }
    std::shared_ptr<Kept> m_kept;
};

template <class T> T* find(QWidget& in, const QString& name) { return in.findChild<T*>(name); }
QPushButton* button(QWidget& in, const QString& name) { return find<QPushButton>(in, name); }
QString words(QWidget& in, const QString& name)
{
    QStringList out;
    for (QLabel* const label : in.findChildren<QLabel*>(name)) { out << label->text(); }
    return out.join(' ');
}

// Everything on a page that anybody could read, shown or not.
QString readable(QWidget& in)
{
    QString out;
    const auto all = in.findChildren<QWidget*>() << &in;
    for (QWidget* const one : all) {
        out += one->toolTip() + '\n' + one->accessibleName() + '\n';
        for (const QByteArray& name : one->dynamicPropertyNames()) { out += one->property(name).toString() + '\n'; }
        if (auto* const label = qobject_cast<QLabel*>(one)) { out += label->text() + '\n'; }
        if (auto* const edit = qobject_cast<QLineEdit*>(one)) { out += edit->text() + '\n' + edit->placeholderText() + '\n'; }
        if (auto* const press = qobject_cast<QAbstractButton*>(one)) { out += press->text() + '\n'; }
        if (auto* const box = qobject_cast<QComboBox*>(one)) { out += box->currentText() + '\n'; }
    }
    return out;
}

void show(QWidget& page)
{
    page.resize(700, 800);
    page.show();
    QCoreApplication::processEvents();
}

// A desktop with its own log and every service, each with a stand-in to talk to.
struct Desk {
    QTemporaryDir dir;
    FakeWavelogServer wavelogServer;
    FakeHttpService qrzServer, qrzLogServer, eqslServer, lotwServer;
    std::shared_ptr<Kept> kept = std::make_shared<Kept>();
    std::unique_ptr<RadioModel> radio = std::make_unique<RadioModel>();
    LogbookService* logbook;
    WavelogSync* wavelog;

    Desk()
    {
        wavelogServer.keys.insert(kWavelogKey, {});
        qrzServer.answerAlways(200, kQrzLogin);
        qrzLogServer.answerAlways(200, kQrzStatus);
        eqslServer.answerAlways(200, kEmptyInbox);
        lotwServer.answerAlways(200, kEmptyReport);
        logbook = new LogbookService({dir.filePath("station-logbook.sqlite"), dir.filePath("backups"), dir.path()},
                                     [] { return QDateTime::currentDateTime(); }, radio.get());
        radio->setLogbookService(logbook);
        const auto shelf = [this] { return std::make_unique<Shelf>(kept); };
        (new QrzLookupService(logbook, shelf(), radio.get()))->setEndpointForTest(QUrl(qrzServer.address("/xml/current/")));
        (new QrzLogbook(logbook, shelf(), radio.get()))->setEndpointForTest(QUrl(qrzLogServer.address("/api")), 0);
        (new EqslService(logbook, shelf(), radio.get()))->setEndpointForTest(QUrl(eqslServer.address("/qslcard/")));
        (new LotwService(logbook, shelf(), radio.get()))->setEndpointForTest(QUrl(lotwServer.address("/lotwuser/lotwreport.adi")));
        wavelog = new WavelogSync([] { return std::optional<WavelogRadio>(); }, radio.get());
        wavelog->uploads()->setLogbook(logbook);
        wavelog->uploads()->setSignIns(shelf(), false);
    }
    QJsonObject does(const QString& service, const QString& what, QJsonObject more = {})
    {
        more.insert("type", "service");
        more.insert("service", service);
        more.insert("do", what);
        std::optional<QJsonObject> out;
        radio->logbook()->ask(more, [&out](const QJsonObject& answer) { out = answer; });
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, 30000)) { qFatal("no answer"); }
        said += QString::fromUtf8(QJsonDocument(*out).toJson());
        return *out;
    }
    bool signInEverywhere()
    {
        const auto works = [this](const char* service, const QJsonObject& with) {
            const QJsonObject answer = does(service, "signIn", with);
            if (!answer.value("ok").toBool()) { qWarning("%s: %s", service, qPrintable(answer.value("reason").toString())); }
            return answer.value("ok").toBool();
        };
        return works("wavelog", {{"server", wavelogServer.address()}, {"key", kWavelogKey}, {"station", 3}, {"enabled", true}})
            && works("qrz", {{"user", "W1QRA"}, {"password", kPassword}}) && works("qrzLogbook", {{"key", kQrzKey}})
            && works("eqsl", {{"user", "W1QRA"}, {"password", kPassword}}) && works("lotw", {{"user", "w1qra"}, {"password", kPassword}});
    }
    void add(const QString& call)
    {
        ChangeSet set;
        set.opId = QUuid::createUuid();
        set.source = LogSource::Operator;
        set.changes = {{QUuid::createUuid(), LogAction::Add, 0,
                        {{"CALL", call}, {"QSO_DATE", "20260131"}, {"TIME_ON", "140509"}, {"BAND", "20m"}, {"MODE", "SSB"}}}};
        std::optional<ApplyResult> out;
        logbook->apply(set, wavelog->uploads()->destination(), logbook, [&out](const ApplyResult& result) { out = result; });
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, 30000)) { qFatal("not saved"); }
    }
    QString said;
};

// Requests that change something at a service. Read from what it was sent.
QStringList changesIn(const Desk& desk)
{
    QStringList out;
    for (const auto& one : desk.wavelogServer.requests()) {
        if (one.verb != "GET") { out << QString::fromUtf8(one.verb + ' ' + one.path); }
    }
    for (const auto& one : desk.qrzLogServer.requests) {
        if (one.body.contains("ACTION=INSERT") || one.body.contains("ACTION=DELETE")) { out << QString::fromUtf8(one.body.left(40)); }
    }
    for (const auto& one : desk.eqslServer.requests) {
        if (one.path.toLower().contains("import")) { out << QString::fromUtf8(one.path); }
    }
    return out;
}

} // namespace

class TestSetupLogbookPages : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { s_before = qInstallMessageHandler(capture); }
    void cleanupTestCase() { qInstallMessageHandler(s_before); }
    void init() { AppSettings::instance().clear(); }

    void everyPageIsThere()
    {
        RadioModel radio;
        SetupDialog dialog(&radio);
        for (const char* page : {"Overview", "Wavelog", "QRZ", "LoTW", "eQSL", "WSJT-X", "Spots"}) {
            QWidget* const made = dialog.realizePageForTest(page);
            QVERIFY2(made, page);
            QVERIFY2(qobject_cast<ServicePage*>(made), page);
        }
        dialog.selectPage("Overview");
        button(*dialog.findChild<LogbookOverviewPage*>(), "overviewOpenSpots")->click();
        QCOMPARE(dialog.findChild<QTreeWidget*>()->currentItem()->text(0), "Spots");
    }

    void saysWhereItRuns()
    {
        QCOMPARE(ServicePage::runsOnCore(true), "Runs on the Core");
        QCOMPARE(ServicePage::runsOnCore(false), "Runs on this computer");
        QCOMPARE(ServicePage::runsHere(false), "Runs on this computer");
        QCOMPARE(ServicePage::runsHere(true), "Runs on this computer");
    }

    // Everywhere a saved key or password could come out again.
    void aSavedSecretStaysWhereItIs()
    {
        s_logged.clear();
        Desk desk;
        QVERIFY(desk.signInEverywhere());
        for (const char* service : {"wavelog", "qrz", "qrzLogbook", "eqsl", "lotw"}) { QVERIFY(desk.does(service, "test").value("ok").toBool()); }
        WavelogLogPage wavelog(desk.radio.get(), desk.wavelog);
        QrzPage qrz(desk.radio.get());
        EqslPage eqsl(desk.radio.get());
        LotwPage lotw(desk.radio.get());
        LogbookOverviewPage overview(desk.radio.get());
        const std::pair<QWidget*, QString> forms[]{{&wavelog, "wavelogKey"}, {&qrz, "qrzPassword"}, {&qrz, "qrzLogbookKey"},
                                                   {&eqsl, "eqslPassword"}, {&lotw, "lotwPassword"}};
        for (QWidget* const page : {static_cast<QWidget*>(&wavelog), static_cast<QWidget*>(&qrz), static_cast<QWidget*>(&eqsl),
                                    static_cast<QWidget*>(&lotw), static_cast<QWidget*>(&overview)}) { show(*page); }
        for (const auto& [page, field] : forms) {
            QTRY_VERIFY2_WITH_TIMEOUT(!find<QLineEdit>(*page, field)->isVisible(), qPrintable(field), 30000);
            QCOMPARE(find<QLabel>(*page, field + "Saved")->text(), "Saved");
            QVERIFY(find<QLineEdit>(*page, field)->text().isEmpty());
        }
        QTRY_VERIFY(words(wavelog, "wavelogPermission").contains("✓"));
        // Replace… starts with an empty field that hides what is typed.
        for (const auto& [page, name] : {std::pair<QWidget*, QString>{&wavelog, "wavelog"}, {&qrz, "qrz"}, {&eqsl, "eqsl"}}) {
            button(*page, name + "Replace")->click();
        }
        for (const auto& [page, field] : forms) {
            QVERIFY(find<QLineEdit>(*page, field)->text().isEmpty());
            QCOMPARE(find<QLineEdit>(*page, field)->echoMode(), QLineEdit::Password);
        }
        QString everything = desk.said + s_logged + QString::fromUtf8(QJsonDocument(desk.radio->logbook()->document()).toJson());
        for (QWidget* const page : {static_cast<QWidget*>(&wavelog), static_cast<QWidget*>(&qrz), static_cast<QWidget*>(&eqsl),
                                    static_cast<QWidget*>(&lotw), static_cast<QWidget*>(&overview)}) { everything += readable(*page); }
        for (const QString& name : AppSettings::instance().allKeys()) { everything += AppSettings::instance().value(name).toString() + '\n'; }
        for (const QString& secret : kSecrets) { QVERIFY(!everything.contains(secret, Qt::CaseInsensitive)); }
    }

    void aFailedTestKeepsTheSignInBefore()
    {
        Desk desk;
        QVERIFY(desk.signInEverywhere());
        WavelogLogPage page(desk.radio.get(), desk.wavelog);
        show(page);
        QTRY_VERIFY_WITH_TIMEOUT(button(page, "wavelogReplace")->isVisible(), 30000);
        const auto enter = [&page, &desk](const QString& key) {
            button(page, "wavelogReplace")->click();
            find<QLineEdit>(page, "wavelogServer")->setText(desk.wavelogServer.address());
            find<QLineEdit>(page, "wavelogKey")->setText(key);
            button(page, "wavelogTest")->click();
        };
        enter(kOtherKey);
        QTRY_VERIFY_WITH_TIMEOUT(words(page, "wavelogSaid").contains("Wavelog refused the key"), 30000);
        QVERIFY(words(page, "wavelogSaid").contains("The one from before is still in use."));
        QVERIFY(find<QLineEdit>(page, "wavelogKey")->text().isEmpty()); // The refused one does not stay in sight.
        QCOMPARE(desk.kept->value("wavelog").secret, kWavelogKey);
        QVERIFY(desk.does("wavelog", "test").value("ok").toBool());
        // A key without one of the five can still send new contacts (spec 11),
        // so it is kept when the operator says so, and the page says what it lacks.
        button(page, "wavelogCancel")->click();
        desk.wavelogServer.keys.insert(kOtherKey, {1, {"qso:read", "qso:write", "station:read"}});
        enter(kOtherKey);
        QTRY_VERIFY_WITH_TIMEOUT(button(page, "wavelogUseWeaker")->isVisible(), 30000);
        QVERIFY2(words(page, "wavelogSaid").contains("Delete QSOs"), qPrintable(words(page, "wavelogSaid")));
        QCOMPARE(words(page, "wavelogSaid").count("still in use"), 1);
        QCOMPARE(desk.kept->value("wavelog").secret, kWavelogKey);
        button(page, "wavelogUseWeaker")->click();
        QTRY_VERIFY_WITH_TIMEOUT(words(page, "wavelogSaid").contains("the key lacks: Delete QSOs"), 30000);
        QVERIFY(!button(page, "wavelogUseWeaker")->isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(words(page, "wavelogPermission").contains("Delete QSOs (missing)"), 30000);
        QVERIFY(words(page, "wavelogPermission").contains("✓  Read QSOs"));
        // Each name as Wavelog's own tick box has it.
        QVERIFY(words(page, "wavelogPermission").contains("✓  Read station locations"));
        QCOMPARE(desk.kept->value("wavelog").secret, kOtherKey);
        // And one that is good takes its place, at the same location.
        enter(kWavelogKey);
        QTRY_VERIFY_WITH_TIMEOUT(words(page, "wavelogSaid").contains("It works, and is saved."), 30000);
        QCOMPARE(desk.kept->value("wavelog").secret, kWavelogKey);
        QCOMPARE(desk.does("wavelog", "state").value("station").toInt(), 3);

        QrzPage qrz(desk.radio.get());
        show(qrz);
        QTRY_VERIFY_WITH_TIMEOUT(button(qrz, "qrzReplace")->isVisible(), 30000);
        desk.qrzServer.answer(200, kQrzRefused);
        button(qrz, "qrzReplace")->click();
        find<QLineEdit>(qrz, "qrzUser")->setText("W1QRA");
        find<QLineEdit>(qrz, "qrzPassword")->setText("not-this-one");
        button(qrz, "qrzTest")->click();
        QTRY_VERIFY_WITH_TIMEOUT(words(qrz, "qrzSaid").contains("The one from before is still in use."), 30000);
        QCOMPARE(desk.kept->value("qrz").secret, kPassword);
        QVERIFY(desk.does("qrz", "test").value("ok").toBool());
        QCOMPARE(desk.does("qrz", "state").value("state").toString(), "ok");
    }

    void testEverythingOnlyReads()
    {
        Desk desk;
        QVERIFY(desk.signInEverywhere());
        LogbookOverviewPage page(desk.radio.get());
        show(page);
        QTRY_VERIFY_WITH_TIMEOUT(button(page, "overviewTestAll")->isEnabled(), 30000);
        // Contacts wait, so that there would be something to send.
        desk.add("JA9QXD");
        QTRY_VERIFY_WITH_TIMEOUT(!desk.wavelog->uploads()->busy(), 30000);
        const QStringList before = changesIn(desk);
        const QByteArrayList tried{"qrz", "qrzLogbook", "eqsl", "lotw"};
        const auto asked = [&desk] {
            return QList<qsizetype>{desk.wavelogServer.requests().size(), desk.qrzServer.requests.size(), desk.qrzLogServer.requests.size(),
                                    desk.eqslServer.requests.size(), desk.lotwServer.requests.size()};
        };
        const QList<qsizetype> counts = asked();
        const auto contacts = [&desk] { return desk.radio->logbook()->document().value("contacts").toInt(); };
        QTRY_COMPARE_WITH_TIMEOUT(contacts(), 1, 30000); // The one just added.
        button(page, "overviewTestAll")->click();
        QVERIFY(!button(page, "overviewTestAll")->isEnabled());
        QTRY_VERIFY2_WITH_TIMEOUT(words(page, "serviceState").count("the sign-in works.") == 5,
                                  qPrintable(words(page, "serviceState")), 30000);
        for (qsizetype i = 0; i < counts.size(); ++i) { QVERIFY2(asked().at(i) > counts.at(i), qPrintable(QString::number(i))); }
        QCOMPARE(changesIn(desk), before);
        QVERIFY(desk.wavelogServer.wrongs.isEmpty());
        QCOMPARE(contacts(), 1);
    }

    void matchesOnlyWhenPressedAfterTheCounts()
    {
        Desk desk;
        desk.wavelogServer.put({{"call", "DL9QXA"}, {"band", "40m"}, {"mode", "CW"}, {"qso_date", "2026-02-01 10:00:00"},
                                {"qso_date_off", "2026-02-01 10:00:00"}});
        desk.add("JA9QXD");
        QVERIFY(desk.signInEverywhere());
        QVERIFY(desk.does("wavelog", "mapLocations", {{"map", QJsonObject{{"", 3}}}}).contains("ok"));
        WavelogLogPage page(desk.radio.get(), desk.wavelog);
        show(page);
        QTRY_VERIFY_WITH_TIMEOUT(button(page, "wavelogLook")->isEnabled(), 30000);
        QVERIFY(!button(page, "wavelogMatch")->isEnabled());
        QVERIFY(!find<QLabel>(page, "wavelogCounts")->isVisible());
        const auto writes = [&desk] { return changesIn(desk); };
        button(page, "wavelogMatch")->click(); // Greyed out: nothing.
        page.startFirstLook();                 // As "Compare both logs again" does.
        QTRY_VERIFY_WITH_TIMEOUT(find<QLabel>(page, "wavelogCounts")->isVisible(), 30000);
        QVERIFY(words(page, "wavelogCounts").contains("Only in Wavelog: 1 contact (DL9QXA)"));
        QVERIFY(words(page, "wavelogCounts").contains("Only here: 1 contact (JA9QXD)"));
        QVERIFY(button(page, "wavelogMatch")->isEnabled());
        QVERIFY(writes().isEmpty());
        QCOMPARE(desk.does("wavelog", "state").value("check").toObject().value("compared").toBool(), false);
        // Only what is ticked is done.
        find<QCheckBox>(page, "wavelogSendThere")->setChecked(false);
        button(page, "wavelogMatch")->click();
        QTRY_VERIFY_WITH_TIMEOUT(words(page, "wavelogLookSaid").contains("1 contact brought in."), 30000);
        QVERIFY(!button(page, "wavelogMatch")->isEnabled());
        QVERIFY(desk.does("wavelog", "state").value("check").toObject().value("compared").toBool());
        QVERIFY(writes().isEmpty());
    }

    // Matching two large logs takes the Core longer than this waits.
    void aMatchThatIsStillGoingOnIsNotCalledFailed()
    {
        const QString late = "The Core has not answered so far. It may still be working on it.";
        FakeLogbookAccess log;
        QJsonObject state{{"ok", true}, {"state", "ok"}, {"problem", ""}, {"waiting", 0}, {"enabled", true}, {"signedIn", true}, {"canSignIn", true},
                          {"address", "log.example"}, {"station", 3}, {"check", QJsonObject{{"compared", false}}}};
        log.answers = [&](const QJsonObject& asked) {
            const QString what = asked.value("do").toString();
            if (what == "state") { return state; }
            if (what == "firstLook") { return QJsonObject{{"ok", true}, {"here", 2}, {"wavelog", 2}, {"same", 1}, {"onlyHere", 1}, {"onlyWavelog", 1}}; }
            if (what == "match") { return QJsonObject{{"ok", false}, {"unanswered", true}, {"reason", late}}; }
            return QJsonObject{{"ok", true}};
        };
        RadioModel radio(RadioModel::Role::Remote);
        radio.setLogbook(&log);
        WavelogLogPage page(&radio, nullptr);
        show(page);
        QTRY_VERIFY(button(page, "wavelogLook")->isEnabled());
        button(page, "wavelogLook")->click();
        QTRY_VERIFY(button(page, "wavelogMatch")->isEnabled());
        log.asked.clear();
        button(page, "wavelogMatch")->click();
        QTRY_COMPARE(words(page, "wavelogLookSaid"), late);
        // It asks how things are, and the counts from before are not to be matched again.
        QVERIFY(std::any_of(log.asked.cbegin(), log.asked.cend(), [](const QJsonObject& one) { return one.value("do") == "state"; }));
        QVERIFY(!button(page, "wavelogMatch")->isEnabled());
    }

    // The older kind of key keeps to the table, so the table is there with it.
    void theOlderKindOfKeyHasTheTableOfLocations()
    {
        const QString older = QStringLiteral("0123marmot");
        Desk desk;
        desk.wavelogServer.oldKeys << older;
        std::optional<bool> saved;
        desk.logbook->worker()->ask<bool>(desk.logbook, [](LogbookStore& store) {
            return store.saveLocation({{"id", "home"}, {"name", "Home"}, {"callsign", "W1QRA"}});
        }, [&saved](bool ok) { saved = ok; });
        QTRY_VERIFY_WITH_TIMEOUT(saved.value_or(false), 30000);
        QVERIFY(desk.does("wavelog", "signIn", {{"server", desk.wavelogServer.address()}, {"key", older}, {"station", 3}, {"enabled", true}})
                    .value("ok").toBool());
        WavelogLogPage page(desk.radio.get(), desk.wavelog);
        show(page);
        const auto row = [&page] { return find<QComboBox>(page, "wavelogPlacesRow1"); };
        QTRY_VERIFY_WITH_TIMEOUT(row() && row()->isVisible() && row()->isEnabled(), 30000);
        QCOMPARE(row()->currentData().toString(), "3");
        QVERIFY(row()->findText("Do not send") >= 0);
        QVERIFY(row()->findData("7") >= 0);
        QVERIFY(!words(page, "wavelogPlacesHelp").contains("A newer key lists them all."));
        QVERIFY(!button(page, "wavelogLook")->isEnabled()); // That still takes a newer one.

        desk.wavelogServer.listsForOldKeys = false;
        row()->setCurrentIndex(row()->findText("Do not send"));
        emit row()->activated(row()->currentIndex());
        QTRY_VERIFY_WITH_TIMEOUT(words(page, "wavelogPlacesHelp").contains("A newer key lists them all."), 30000);
        QCOMPARE(row()->currentText(), "Do not send");
        QVERIFY(row()->findData("3") >= 0);
        QVERIFY(row()->findData("7") >= 0); // Its name is known from the sign-in.
        const QJsonObject known = desk.does("wavelog", "locations");
        QCOMPARE(known.value("locations").toArray().first().toObject().value("wavelog").toString(), "doNotSend");
    }

    // What is saved is the key in the field, not one that was tested before it.
    void anotherKeyIsTestedBeforeItIsSaved()
    {
        Desk desk;
        desk.wavelogServer.keys.insert(kOtherKey, {});
        WavelogLogPage page(desk.radio.get(), desk.wavelog);
        show(page);
        QTRY_VERIFY_WITH_TIMEOUT(button(page, "wavelogTest")->isEnabled(), 30000);
        find<QLineEdit>(page, "wavelogServer")->setText(desk.wavelogServer.address());
        find<QLineEdit>(page, "wavelogKey")->setText(kOtherKey);
        button(page, "wavelogTest")->click();
        auto* const stations = find<QComboBox>(page, "wavelogStation");
        QTRY_VERIFY_WITH_TIMEOUT(words(page, "wavelogSaid").contains("Choose the Wavelog location"), 30000);
        find<QLineEdit>(page, "wavelogKey")->setText(kWavelogKey);
        for (int i = 0; i < 2 && desk.kept->isEmpty(); ++i) {
            QTRY_VERIFY_WITH_TIMEOUT(button(page, "wavelogTest")->isEnabled(), 30000);
            stations->setCurrentIndex(1);
            emit stations->activated(1);
            QTRY_VERIFY_WITH_TIMEOUT(!desk.kept->isEmpty() || (i == 0 && button(page, "wavelogTest")->isEnabled()), 30000);
        }
        QCOMPARE(desk.kept->value("wavelog").secret, kWavelogKey);
    }

    // The waiting count beside a name changes with each contact that is logged.
    void aNicknameThatIsBeingTypedStays()
    {
        LocationTable table("places", "Nickname", nullptr);
        QSignalSpy chosen(&table, &LocationTable::chosen);
        table.fill({{"Home", "Home", {}, "Home", {}}, {"Cabin", "Cabin", {}, "", {}}}, {});
        table.show();
        table.activateWindow();
        auto* const field = table.findChild<QLineEdit*>("placesRow2");
        field->setFocus();
        QTest::keyClicks(field, "Lak");
        table.fill({{"Home", "Home", {}, "Home", {}}, {"Cabin", "Cabin", "3 contacts waiting", "", {}}}, {});
        QCOMPARE(table.findChild<QLineEdit*>("placesRow2"), field);
        QVERIFY(field->isVisible());
        QCOMPARE(field->text(), "Lak");
        QVERIFY(chosen.isEmpty());
        QCOMPARE(table.findChildren<QLabel*>("rowName").last()->text(), QStringLiteral("Cabin  ·  3 contacts waiting"));
        // Not even when something else is new, until it is typed.
        table.fill({{"Home", "Home", {}, "Den", {}}, {"Cabin", "Cabin", {}, "", {}}}, {});
        QCOMPARE(field->text(), "Lak");
        QVERIFY(chosen.isEmpty());
        QTest::keyClick(field, Qt::Key_E);
        QTest::keyClick(field, Qt::Key_Return);
        QCOMPARE(chosen.size(), 1);
        QCOMPARE(chosen.first().at(1).toString(), "Lake");
    }

    // What did not go is said, and can be sent.
    void whatDidNotGoIsSaid()
    {
        Test::FakeLogbookAccess log;
        QJsonObject state{{"ok", true}, {"state", "ok"}, {"problem", ""}, {"waiting", 0}, {"enabled", true}, {"signedIn", true},
                          {"canSignIn", true}, {"before", 3}, {"beforeDay", "2026-12-22"}, {"leftOut", 2}, {"leftOutWords", "TQSL left out 2 contacts."},
                          {"leftOutContacts", QJsonArray{QJsonObject{{"call", "K9QXA"}}, QJsonObject{{"call", "K9QXB"}}}}};
        log.answers = [&state](const QJsonObject& asked) { return asked.value("do") == "state" ? state : QJsonObject{{"ok", true}}; };
        RadioModel radio(RadioModel::Role::Remote);
        radio.setLogbook(&log);
        LotwPage page(&radio);
        show(page);
        QTRY_VERIFY(button(page, "lotwSendBefore")->isVisible());
        QCOMPARE(words(page, "lotwBeforeWords"), "3 contacts from before 2026-12-22 were not sent.");
        QCOMPARE(words(page, "lotwLeftOut"), "TQSL left out 2 contacts. The latest: K9QXA, K9QXB.");
        log.asked.clear();
        button(page, "lotwSendBefore")->click();
        QCOMPARE(log.asked.first().value("do").toString(), "set");
        QVERIFY(log.asked.first().value("older").toBool() && log.asked.first().value("enabled").toBool());
        log.asked.clear();
        button(page, "lotwLeftOutAgain")->click();
        QCOMPARE(log.asked.first().value("do").toString(), "retry");
        QVERIFY(log.asked.first().value("leftOut").toBool());
        state.insert("before", 0);
        state.insert("leftOut", 0);
        page.hide();
        show(page);
        QTRY_VERIFY(!button(page, "lotwSendBefore")->isVisible() && !button(page, "lotwLeftOutAgain")->isVisible());
    }

    // The offered station locations wait for a choice before a key is saved.
    void asksWhichStation()
    {
        Desk desk;
        WavelogLogPage page(desk.radio.get(), desk.wavelog);
        show(page);
        QTRY_VERIFY_WITH_TIMEOUT(button(page, "wavelogTest")->isEnabled(), 30000);
        find<QLineEdit>(page, "wavelogServer")->setText(desk.wavelogServer.address());
        find<QLineEdit>(page, "wavelogKey")->setText(kWavelogKey);
        button(page, "wavelogTest")->click();
        auto* const stations = find<QComboBox>(page, "wavelogStation");
        QTRY_COMPARE_WITH_TIMEOUT(stations->count(), 2, 30000);
        QVERIFY(words(page, "wavelogSaid").contains("Choose the Wavelog location"));
        QVERIFY(desk.kept->isEmpty());
        stations->setCurrentIndex(1);
        emit stations->activated(1);
        QTRY_COMPARE_WITH_TIMEOUT(desk.kept->value("wavelog").secret, kWavelogKey, 30000);
        QTRY_VERIFY_WITH_TIMEOUT(!find<QLineEdit>(page, "wavelogKey")->isVisible(), 30000);
        QCOMPARE(desk.does("wavelog", "state").value("station").toInt(), stations->currentData().toInt());
        button(page, "wavelogDisconnect")->click();
        QTRY_VERIFY_WITH_TIMEOUT(!desk.kept->contains("wavelog"), 30000);
        QTRY_VERIFY_WITH_TIMEOUT(find<QLineEdit>(page, "wavelogKey")->isVisible(), 30000);
    }

    // An older Core, one that keeps no sign-in, and one without a service.
    void saysWhyItCannotBeUsed()
    {
        RadioModel radio;
        FakeLogbookAccess log;
        radio.setLogbook(&log);
        log.setState(LogbookAccess::State::NeedsNewerCore, "This Core needs an update for the logbook.");
        const auto pages = [&radio] {
            std::vector<std::unique_ptr<QWidget>> out;
            out.push_back(std::make_unique<WavelogLogPage>(&radio, nullptr));
            out.push_back(std::make_unique<QrzPage>(&radio));
            out.push_back(std::make_unique<EqslPage>(&radio));
            out.push_back(std::make_unique<LotwPage>(&radio));
            return out;
        };
        const QStringList tests{"wavelogTest", "qrzTest", "eqslTest", "lotwTest"};
        const auto all = pages();
        for (qsizetype i = 0; i < tests.size(); ++i) {
            show(*all.at(i));
            QVERIFY2(!button(*all.at(i), tests.at(i))->isEnabled(), qPrintable(tests.at(i)));
            QVERIFY2(readable(*all.at(i)).contains("This Core needs an update for the logbook."), qPrintable(tests.at(i)));
        }
        SpotsPage spots(&radio);
        QVERIFY(!button(spots, "sotaChoose")->isEnabled());
        QVERIFY(words(spots, "sotaList").contains("This Core needs an update"));

        log.answer = {{"ok", true}, {"state", "off"}, {"problem", ""}, {"waiting", 0}};
        log.setState(LogbookAccess::State::Ready, {});
        EqslPage eqsl(&radio);
        show(eqsl);
        QTRY_VERIFY(readable(eqsl).contains("This service is not ready in this version."));
        QVERIFY(!button(eqsl, "eqslTest")->isEnabled());
        log.answer = {{"ok", true}, {"state", "off"}, {"problem", ""}, {"waiting", 0}, {"signedIn", false}, {"canSignIn", false}};
        const auto noStore = pages();
        for (qsizetype i = 0; i < tests.size(); ++i) {
            QWidget& page = *noStore.at(i);
            show(page);
            QTRY_VERIFY2(readable(page).contains("no safe place to keep a sign-in"), qPrintable(tests.at(i)));
            QVERIFY2(!readable(page).contains("This service is not ready"), qPrintable(tests.at(i)));
            QVERIFY2(!button(page, tests.at(i))->isEnabled(), qPrintable(tests.at(i)));
        }
        QVERIFY(!button(*noStore.at(1), "qrzLogbookTest")->isEnabled());
        // Wavelog can be the one that does not run: there may be a safe place.
        const QString notRunning = "Wavelog is not running on this Core.";
        const QJsonObject before = log.answer;
        for (const bool safe : {true, false}) {
            log.answers = [safe](const QJsonObject& asked) {
                QJsonObject out{{"ok", true}, {"state", "off"}, {"problem", ""}, {"waiting", 0}};
                if (asked.value("service") != "wavelog") { out.insert("canSignIn", safe); }
                return out;
            };
            WavelogLogPage page(&radio, nullptr);
            show(page);
            QTRY_VERIFY2(readable(page).contains(safe ? notRunning : "no safe place to keep a sign-in"), qPrintable(readable(page)));
            QVERIFY(!readable(page).contains(safe ? "no safe place" : notRunning));
            QVERIFY(!button(page, "wavelogTest")->isEnabled());
        }
        log.answers = {};
        log.answer = before;
        // Nothing to compare before there is a key.
        QPushButton* const compare = button(*noStore.at(1), "qrzPanel");
        QVERIFY(!compare->isEnabled());
        QCOMPARE(compare->toolTip(), "Enter the logbook key first.");
        log.answer.insert("signedIn", true);
        QrzPage withKey(&radio);
        show(withKey);
        QTRY_VERIFY(button(withKey, "qrzPanel")->isEnabled());
    }

    void setsUpWsjtx()
    {
        RadioModel radio;
        new WsjtxLogging(radio.wsjtx(), [&radio] { return radio.logbook(); }, {}, &radio);
        WsjtxPage page(&radio);
        show(page);
        QCOMPARE(words(page, "wsjtxServer"), "224.0.0.1");
        QCOMPARE(words(page, "wsjtxServerPort"), "2237");
        find<QLineEdit>(page, "wsjtxAddress")->setText("over there");
        button(page, "wsjtxUse")->click();
        QVERIFY(words(page, "wsjtxSaid").contains("four numbers"));
        find<QLineEdit>(page, "wsjtxAddress")->setText("224.0.0.1");
        find<QLineEdit>(page, "wsjtxPort")->clear();
        button(page, "wsjtxUse")->click();
        QVERIFY(words(page, "wsjtxSaid").contains("a port"));
        QVERIFY(!AppSettings::instance().contains("WsjtxAddress"));
    }

    void spotsWaitForTheSotaAnswer()
    {
        RadioModel radio;
        SpotsPage page(&radio);
        show(page);
        QCOMPARE(find<QLineEdit>(page, "clusterHost")->text(), "dxc.nc7j.com");
        QCOMPARE(words(page, "potaHelp"), "Uses your callsign. Nothing to set up.");
        QCheckBox* sota = nullptr;
        for (QCheckBox* const box : page.findChildren<QCheckBox*>()) {
            if (box->accessibleName().contains("SOTAwatch") || box->text().contains("SOTAwatch")) { sota = box; }
        }
        QVERIFY(sota && !sota->isEnabled() && !sota->isChecked());
        // Nothing connects without a callsign.
        find<QLineEdit>(page, "clusterCall")->clear();
        button(page, "clusterConnect")->click();
        QVERIFY(words(page, "clusterSaid").contains("your callsign"));
    }
};

QTEST_MAIN(TestSetupLogbookPages)
#include "tst_setup_logbook_pages.moc"
