// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original check of the logbook against a real Wavelog.
//
// run.sh starts this against a throwaway Wavelog. It is no ctest test.
#include "core/logbook/LogbookBackups.h"
#include "fakes/FakeHttpService.h"
#include "fakes/FakeWavelogServer.h"
#include "fakes/WavelogTestLog.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QProcess>
#include <QRegularExpression>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QUrl>
#include <QtTest>

#include <algorithm>
#include <cstdio>

using namespace NereusSDR;
using NereusSDR::Test::FakeHttpService;
using NereusSDR::Test::FakeWavelogServer;
using NereusSDR::Test::one;
using NereusSDR::Test::Run;

namespace {

constexpr int kMinute = 60;
constexpr int kPatienceMs = 120000;
const QString kApi = QStringLiteral("/index.php/api/");
const QStringList kAllScopes{"qso:read", "qso:write", "qso:delete", "station:read", "radio:write"};
const QJsonObject kCheckNow{{"do", "checkNow"}};
const QJsonObject kFirstLook{{"do", "firstLook"}};
const QJsonObject kMatch{{"do", "match"}, {"bringIn", true}, {"send", true}};

QUrl s_wavelog;
QString s_database;

struct Answer {
    int status{0};
    QJsonObject body;
    QJsonObject contact() const { return body["data"].toObject(); }
    QJsonObject details() const { return body["error"]["details"].toObject(); }
};

// The whole answer to these bytes, as it was sent. The stand-in lives in this
// thread, so waiting for that one has to let it work.
QByteArray exchange(quint16 port, const QByteArray& bytes)
{
    const bool isStandIn = port != quint16(s_wavelog.port());
    QTcpSocket socket;
    socket.connectToHost(QHostAddress::LocalHost, port);
    if (!socket.waitForConnected(5000)) { return {}; }
    socket.write(bytes);
    if (isStandIn) {
        (void)QTest::qWaitFor([&socket] { return socket.state() == QAbstractSocket::UnconnectedState; }, 10000);
        return socket.readAll();
    }
    QByteArray out;
    while (socket.waitForReadyRead(kPatienceMs)) { out += socket.readAll(); }
    return out + socket.readAll();
}

QByteArray unchunked(const QByteArray& body)
{
    QByteArray out;
    for (qsizetype at = 0;;) {
        const qsizetype end = body.indexOf("\r\n", at);
        const qsizetype size = end < 0 ? 0 : body.mid(at, end - at).toLongLong(nullptr, 16);
        if (size <= 0) { return out; }
        out += body.mid(end + 2, size);
        at = end + 2 + size + 2;
    }
}

Answer request(quint16 port, const QByteArray& verb, const QString& path, const QJsonObject& body, const QString& key)
{
    const QByteArray sent = body.isEmpty() ? QByteArray() : QJsonDocument(body).toJson(QJsonDocument::Compact);
    const QByteArray all = exchange(port, verb + ' ' + path.toUtf8() + " HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n"
        "Accept: application/json\r\nAccept-Language: en\r\nContent-Type: application/json\r\n"
        + (key.isEmpty() ? QByteArray() : "Authorization: Bearer " + key.toUtf8() + "\r\n")
        + "Content-Length: " + QByteArray::number(sent.size()) + "\r\n\r\n" + sent);
    const qsizetype split = all.indexOf("\r\n\r\n");
    const QByteArray head = all.left(split).toLower();
    const QByteArray rest = all.mid(split + 4);
    return {all.mid(9, 3).toInt(), QJsonDocument::fromJson(head.contains("transfer-encoding: chunked") ? unchunked(rest) : rest).object()};
}

// Runs in the database container, which knows its own password.
QString sql(const QString& words)
{
    QProcess docker;
    docker.start("docker", {"exec", "-i", s_database, "sh", "-c",
                            "exec mariadb -N -uwavelog -p\"$MARIADB_PASSWORD\" wavelog"});
    docker.write(words.toUtf8());
    docker.closeWriteChannel();
    if (!docker.waitForFinished(kPatienceMs) || docker.exitCode() != 0) {
        qFatal("the database refused: %s", docker.readAllStandardError().constData());
    }
    return QString::fromUtf8(docker.readAllStandardOutput()).trimmed();
}

QString someWord()
{
    return QUuid::createUuid().toString(QUuid::Id128) + QUuid::createUuid().toString(QUuid::Id128).left(8);
}

QString text(const QUuid& uid) { return uid.toString(QUuid::WithoutBraces); }
QString callOf(int i) { return QString("K%1A%2%3").arg(i / 100 % 10).arg(QChar('A' + i % 100 / 10)).arg(QChar('A' + i % 10)); }

QJsonObject answerTo(const QUuid& question, const QString& choice, const QJsonObject& fields = {})
{
    return {{"request", "answer"}, {"question", text(question)}, {"choice", choice}, {"fields", fields}};
}

// A contact as POST takes it, the same as Run::add's. Without what is null in `more`.
QJsonObject entered(const QString& call, const QJsonObject& more = {})
{
    QJsonObject out{{"station_profile_id", 3}, {"call", call}, {"band", "20m"}, {"mode", "SSB"}, {"freq", 14205500},
                    {"rst_sent", "59"}, {"rst_rcvd", "57"}, {"qso_date", "2026-01-31"}, {"time_on", "14:05:09"}};
    for (auto it = more.begin(); it != more.end(); ++it) {
        it.value().isNull() ? void(out.remove(it.key())) : void(out.insert(it.key(), it.value()));
    }
    return out;
}

QString shown(const QJsonValue& value)
{
    return value.isUndefined() ? QStringLiteral("(not there)")
        : QString::fromUtf8(QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact)).mid(1).chopped(1);
}

} // namespace

class WavelogLiveCheck : public QObject {
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_path;
    QDateTime m_now;
    std::unique_ptr<FakeHttpService> m_between; // What the log talks to: it passes everything on.
    QByteArray m_loseVerb;
    int m_lose{0};
    QString m_key;    // The log's.
    QString m_screen; // Of whoever sits at Wavelog's own screen.
    QString m_oldKey;

    static QString newKey(const QStringList& scopes = kAllScopes, int user = 1)
    {
        const QString key = "wl2_" + someWord();
        sql(QString("INSERT INTO api_token(user_id,created_by,token_name,token_hash,scopes) VALUES(%1,%1,'Invented','%2','%3');")
                .arg(user).arg(QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256).toHex()), scopes.join(',')));
        return key;
    }
    void setScopes(const QStringList& scopes) const
    {
        sql(QString("UPDATE api_token SET scopes='%1' WHERE token_hash='%2';")
                .arg(scopes.join(','), QString::fromLatin1(QCryptographicHash::hash(m_key.toUtf8(), QCryptographicHash::Sha256).toHex())));
    }
    Answer screen(const QByteArray& verb, const QString& path, const QJsonObject& body = {}) const
    {
        return request(quint16(s_wavelog.port()), verb, kApi + "v2/" + path, body, m_screen);
    }
    int enter(const QString& call, const QJsonObject& more = {}) const
    {
        const Answer made = screen("POST", "qso", entered(call, more));
        if (made.status != 201) { qFatal("not entered: %s", QJsonDocument(made.body).toJson().constData()); }
        return made.contact()["id"].toInt();
    }
    void correct(int number, const QJsonObject& fields) const
    {
        const Answer done = screen("PATCH", QString("qso/%1").arg(number), fields);
        if (done.status != 200) { qFatal("not corrected: %s", QJsonDocument(done.body).toJson().constData()); }
    }
    QJsonObject at(int number) const { return screen("GET", QString("qso/%1").arg(number)).contact(); }
    // What Wavelog has, by number.
    QMap<int, QJsonObject> all() const
    {
        QMap<int, QJsonObject> out;
        const Answer said = screen("GET", "qso?per_page=5000");
        for (const QJsonValue& one : said.body["data"].toArray()) { out.insert(one["id"].toInt(), one.toObject()); }
        return out;
    }
    int only() const { return sql("SELECT max(COL_PRIMARY_KEY) FROM TABLE_HRD_CONTACTS_V01;").toInt(); }
    int size() const { return sql("SELECT count(*) FROM TABLE_HRD_CONTACTS_V01;").toInt(); }

    int count(const QString& what) const { return one(m_path, "SELECT count(*) FROM " + what).toInt(); }
    int links() const { return count("wavelog_links WHERE reported<>''"); }
    QString queued() const { return one(m_path, "SELECT group_concat(action) FROM service_queue").toString(); }
    QUuid uidOf(const QString& call) const
    {
        return QUuid(one(m_path, "SELECT uid FROM contacts WHERE callsign='" + call + "'").toString());
    }
    // Requests of the log with this verb about contacts, and all that change something.
    int asked(const QByteArray& verb) const
    {
        return int(std::count_if(m_between->requests.cbegin(), m_between->requests.cend(), [&](const FakeHttpService::Request& one) {
            return one.verb == verb && one.path.contains("/qso");
        }));
    }
    int writes() const { return asked("POST") + asked("PATCH") + asked("DELETE"); }

    static QVector<LogQuestion> questions(Run& run)
    {
        return run.inLog<QVector<LogQuestion>>([](LogbookStore& store) { return store.openQuestions(); });
    }
    static QVector<LogContact> contacts(Run& run)
    {
        return run.inLog<QVector<LogContact>>([](LogbookStore& store) { return store.page({}, {}, 0, -1).rows; });
    }
    static LogContact contact(Run& run, const QUuid& uid)
    {
        return run.inLog<std::optional<LogContact>>([uid](LogbookStore& store) { return store.contact(uid); }).value();
    }
    static qint64 head(Run& run) { return run.inLog<qint64>([](LogbookStore& store) { return store.headSeq(); }); }
    static LogGroup lastGroup(Run& run)
    {
        return run.inLog<QVector<LogGroup>>([](LogbookStore& store) { return store.groups(0, 1); }).first();
    }
    static QString lastTitle(Run& run, const QUuid& uid)
    {
        const auto every = run.inLog<QVector<LogChange>>([uid](LogbookStore& store) { return store.historyOf(uid); });
        return std::max_element(every.cbegin(), every.cend(), [](const LogChange& a, const LogChange& b) { return a.seq < b.seq; })->title;
    }
    void use(Run& run, const QString& key = {}, int station = 3) const
    {
        run.sync.configure(m_between->address(), "Desk", key.isEmpty() ? m_key : key, false);
        run.uploads->enableServiceStation(station);
    }
    // The first look and the match, as an operator does them.
    static void match(Run& run)
    {
        const QJsonObject look = run.ask(kFirstLook);
        QVERIFY2(look["ok"].toBool(), qPrintable(look["reason"].toString()));
        const QJsonObject done = run.ask(kMatch);
        QVERIFY2(done["ok"].toBool(), qPrintable(done["reason"].toString()));
        run.idle();
    }
    void start(Run& run) const
    {
        use(run);
        match(run);
    }
    // A whole reading that finds nothing to do on either side.
    void nothingIsLeft(Run& run) const
    {
        run.idle();
        const qint64 before = head(run);
        const int sent = writes();
        const QJsonObject done = run.ask(kCheckNow);
        QVERIFY2(done["ok"].toBool(), qPrintable(done["reason"].toString()));
        run.idle();
        QCOMPARE(done["corrected"].toInt(-1), 0);
        QCOMPARE(done["added"].toInt(-1), 0);
        QCOMPARE(head(run), before);
        QCOMPARE(writes(), sent);
        QCOMPARE(queued(), "");
        QVERIFY(questions(run).isEmpty());
    }
    // Many contacts that both sides have, seconds apart as in a contest.
    void fill(Run& run, int many) const
    {
        for (int i = 0; i < many; ++i) {
            enter(callOf(i), {{"time_on", QTime(14, 5).addSecs(5 * i).toString("HH:mm:ss")}, {"rst_rcvd", QString::number(570 + i)}});
        }
        start(run);
        QCOMPARE(links(), many);
    }
    void import(const QString& adif) const
    {
        const Answer done = screen("POST", "qso", {{"station_profile_id", 3}, {"import_type", "adif"}, {"adif", adif}});
        QVERIFY2(done.status == 201, QJsonDocument(done.body).toJson().constData());
    }

private slots:
    void initTestCase()
    {
        // Two locations of the user, one of somebody else, and the few callsign
        // prefixes used here: the list of countries is not downloaded.
        sql("CREATE TEMPORARY TABLE u AS SELECT * FROM users LIMIT 1;"
            "UPDATE u SET user_id=2, user_name='second', user_email='second@example.com', user_callsign='K9ZZZ', slug='second';"
            "INSERT INTO users SELECT * FROM u;"
            "CREATE TEMPORARY TABLE p AS SELECT * FROM station_profile LIMIT 1;"
            "DELETE FROM station_profile;"
            "UPDATE p SET station_id=3, station_power=100; INSERT INTO station_profile SELECT * FROM p;"
            "UPDATE p SET station_id=7, station_active=0, station_uuid=UUID(); INSERT INTO station_profile SELECT * FROM p;"
            "UPDATE p SET station_id=9, user_id=2, station_uuid=UUID(); INSERT INTO station_profile SELECT * FROM p;"
            "INSERT IGNORE INTO dxcc_entities(adif,name,prefix,cqz,ituz,cont,`long`,lat) VALUES"
            "(291,'UNITED STATES OF AMERICA','K',5,8,'NA',-91,37),(230,'FEDERAL REPUBLIC OF GERMANY','DL',14,28,'EU',10,51);"
            "INSERT INTO dxcc_prefixes(record,`call`,entity,adif,cqz,cont,`long`,lat) VALUES"
            "(900001,'K','UNITED STATES OF AMERICA',291,5,'NA',-91,37),(900002,'W','UNITED STATES OF AMERICA',291,5,'NA',-91,37),"
            "(900003,'N','UNITED STATES OF AMERICA',291,5,'NA',-91,37),(900004,'DL','FEDERAL REPUBLIC OF GERMANY',230,14,'EU',10,51);");
        m_screen = newKey();
        m_oldKey = "invented" + someWord();
        sql(QString("INSERT INTO api(user_id,created_by,`key`,rights,status) VALUES(1,1,'%1','rw','active');").arg(m_oldKey));
        const Answer token = screen("GET", "token");
        QCOMPARE(token.status, 200);
        QCOMPARE(token.contact()["owner"].toString(), "K1ABC");
    }
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_path = m_dir->filePath("station-logbook.sqlite");
        m_now = QDateTime::currentDateTimeUtc();
        m_key = newKey();
        m_lose = 0;
        m_between = std::make_unique<FakeHttpService>();
        m_between->answerer = [this](const FakeHttpService::Request& request) {
            static const QRegularExpression connection("\r\nConnection: [^\r]*", QRegularExpression::CaseInsensitiveOption);
            const QString head = QString::fromLatin1(request.head).remove(connection) + "\r\nConnection: close\r\n\r\n";
            const QByteArray out = exchange(quint16(s_wavelog.port()), head.toLatin1() + request.body);
            if (m_lose > 0 && request.verb == m_loseVerb) {
                --m_lose;
                return QByteArray();
            }
            return out;
        };
        sql("DELETE FROM TABLE_HRD_CONTACTS_V01;");
    }

    void standInAnswersAlike();
    void addCorrectDelete();
    void lookForNewAndCompare();
    void aLostReply_data();
    void aLostReply();
    void aDuplicateIsRefused();
    void theFirstLook();
    void aMissingPermission_data();
    void aMissingPermission();
    void theVersion1Key();
    void wipedAndImportedAgain();
    void oldNumbersForOtherContacts();
    void undoSendsNothing();
    void whatWavelogCuts();
    void aCardWithItsDate();
    void overMidnight_data();
    void overMidnight();
    void withoutAFrequency_data();
    void withoutAFrequency();
    void aGoneContact_data();
    void aGoneContact();
    void twelveThousandContacts();
};

// ---- The stand-in against the real one, one request at a time

void WavelogLiveCheck::standInAnswersAlike()
{
    struct Step {
        const char* what;
        QByteArray verb;
        QString path; // {n} is the contact added last.
        QJsonObject body;
    };
    const QJsonValue none;
    const auto add = [](const char* what, const QString& call, const QJsonObject& more = {}) {
        return Step{what, "POST", "qso", entered(call, more)};
    };
    const auto patch = [](const char* what, const QJsonObject& body) { return Step{what, "PATCH", "qso/{n}", body}; };
    const QString longText(300, 'x');
    const QList<Step> steps{
        {"token", "GET", "token", {}},
        {"stations", "GET", "station", {}},
        {"empty log", "GET", "qso", {}},
        add("plain add", "K1AAA"),
        {"read one", "GET", "qso/{n}", {}},
        {"read one that is not there", "GET", "qso/999999", {}},
        add("the same again", "K1AAA", {{"time_on", "14:05:50"}}),
        add("the same with a submode", "K1AAA", {{"submode", "USB"}}),
        add("the same in small letters", "k1aaa"),
        add("the same at another location", "K1AAA", {{"station_profile_id", 7}}),
        add("somebody else's location", "K1AAB", {{"station_profile_id", 9}}),
        add("a call of two", "K1"),
        add("a call that is none", "K1.ABC"),
        add("a call of 31", QString("K1") + QString(29, 'A')),
        add("no call", "", {}),
        add("no band", "K1AAC", {{"band", none}}),
        add("no mode", "K1AAC", {{"mode", none}}),
        add("no time", "K1AAC", {{"time_on", none}}),
        add("no date", "K1AAC", {{"qso_date", none}}),
        add("no frequency", "K1AAD", {{"freq", none}}),
        add("no frequency, CW", "K1AAD", {{"freq", none}, {"mode", "CW"}, {"band", "23cm"}}),
        add("no frequency, FT8", "K1AAD", {{"freq", none}, {"mode", "FT8"}, {"band", "1.25m"}}),
        add("no frequency, unknown band", "K1AAE", {{"freq", none}, {"band", "2190m"}}),
        add("unknown band", "K1AAE", {{"freq", 137000}, {"band", "2190m"}}),
        add("band in capitals", "K1AAF", {{"band", "20M"}}),
        add("receive frequency", "K1AAG", {{"freq_rx", 435000000}, {"band_rx", "70cm"}}),
        add("receive band only", "K1AAH", {{"band_rx", "70cm"}}),
        add("satellite", "K1AAI", {{"freq", none}, {"band", "2m"}, {"band_rx", "70cm"}, {"prop_mode", "SAT"}, {"sat_name", "SO-50"},
                                    {"sat_mode", "VU"}}),
        add("satellite in small letters", "K1AAJ", {{"prop_mode", "sat"}, {"sat_name", "so-50"}, {"sat_mode", "vu"}}),
        add("wrong propagation", "K1AAK", {{"prop_mode", "XYZ"}}),
        add("wrong satellite mode", "K1AAK", {{"sat_mode", "??"}}),
        add("ends later", "K1AAL", {{"time_off", "14:20:00"}}),
        add("ends after midnight", "K1AAM", {{"time_on", "23:58:00"}, {"time_off", "00:03:00"}, {"qso_date_off", "2026-02-01"}}),
        add("ends after one o'clock", "K1AAN", {{"time_on", "23:58:00"}, {"time_off", "01:03:00"}, {"qso_date_off", "2026-02-01"}}),
        add("time to the minute", "K1AAO", {{"time_on", "14:05"}, {"time_off", "14:06"}}),
        add("submode", "K1AAP", {{"mode", "MFSK"}, {"submode", "FT4"}}),
        add("submode as the mode", "K1AAQ", {{"mode", "FT4"}}),
        add("sideband as the mode", "K1AAQ", {{"mode", "USB"}}),
        add("unknown mode", "K1AAR", {{"mode", "WALRUS"}}),
        add("small letters", "K1AAS", {{"gridsquare", "fn31pr"}, {"sota_ref", "w1/hq-001"}, {"pota_ref", "us-0001"},
            {"wwff_ref", "kff-0001"}, {"iota", "na-001"}, {"sig", "walrus"}, {"sig_info", "one"}, {"darc_dok", "a01"},
            {"srx_string", "abc"}, {"stx_string", "def"}, {"state", "ct"}, {"cnty", "CT,Hartford"}}),
        add("wrong grid", "K1AAT", {{"gridsquare", "ZZ99"}}),
        add("two grids", "K1AAT", {{"vucc_grids", "FN31,FN32"}, {"time_on", "15:00:00"}}),
        add("sig_info alone", "K1AAU", {{"sig_info", "one"}}),
        add("numbers", "K1AAV", {{"cqz", "4"}, {"ituz", "7"}, {"srx", "012"}, {"stx", "7"}, {"tx_pwr", "12.34567"}}),
        add("words", "K1AAW", {{"name", "Ann"}, {"qth", "Boston"}, {"comment", "a <b> & 'c'"}, {"notes", "two\nlines"},
            {"email", "ann@example.com"}, {"contest_id", "INVENTED"}, {"operator", "K9XYZ"}}),
        add("too long", "K1AAX", {{"name", longText}, {"qth", longText}, {"state", longText}, {"cnty", longText}, {"sig", longText},
            {"sig_info", longText}, {"darc_dok", longText}, {"iota", longText}, {"rst_sent", longText}, {"srx_string", longText},
            {"qsl_via", longText}, {"sat_name", longText}, {"sota_ref", longText}, {"pota_ref", longText}, {"wwff_ref", longText},
            {"comment", longText}}),
        add("number too large", "K1AAY", {{"srx", "99999999999"}}),
        add("card with its dates", "K1AAZ", {{"qsl_sent", "Y"}, {"qslsdate", "20260203"}, {"qsl_rcvd", "Y"}, {"qslrdate", "20260304"},
            {"qsl_sent_via", "B"}, {"qsl_rcvd_via", "D"}, {"qsl_via", "K1XX"}}),
        add("card without its date", "K1ABA", {{"qsl_sent", "Y"}, {"qsl_rcvd", "Y"}}),
        add("card asked for", "K1ABB", {{"qsl_sent", "R"}, {"qsl_rcvd", "V"}}),
        add("card in small letters", "K1ABD", {{"qsl_sent", "y"}, {"qslsdate", "20260203"}, {"qsl_sent_via", "b"}}),
        add("wrong card", "K1ABE", {{"qsl_sent", "Z"}}),
        add("German", "DL1ABC"),
        add("the one that is changed", "K2AAA", {{"time_off", "14:10:00"}, {"name", "Ann"}}),
        patch("words", {{"name", "Anna"}, {"qth", "Dover"}, {"comment", " spaces "}, {"email", "ann@example.com"}}),
        patch("nothing", {}),
        patch("unknown field alone", {{"contest_id", "OTHER"}}),
        patch("take away", {{"name", ""}, {"qth", QJsonValue()}, {"cqz", ""}}),
        patch("small letters", {{"gridsquare", "fn31pr"}, {"sota_ref", "w1/hq-001"}, {"srx_string", " abc "}, {"darc_dok", "a01"}}),
        patch("frequency", {{"freq", 14206000}, {"freq_rx", 14207000}}),
        patch("no frequency", {{"freq", ""}, {"freq_rx", ""}}),
        patch("submode", {{"mode", "FT4"}}),
        patch("main mode", {{"mode", "SSB"}}),
        patch("unknown mode", {{"mode", "WALRUS"}}),
        patch("no mode", {{"mode", ""}}),
        patch("band", {{"band", "40M"}, {"band_rx", "2m"}}),
        patch("power", {{"tx_pwr", 12.34567}}),
        patch("no power", {{"tx_pwr", QJsonValue()}}),
        patch("wrong power", {{"tx_pwr", "much"}}),
        patch("time", {{"qso_date", "2026-01-31"}, {"time_on", "15:00:00"}, {"time_off", "15:10:00"}}),
        patch("time without its end", {{"qso_date", "2026-01-31"}, {"time_on", "15:01:00"}}),
        patch("time alone", {{"time_on", "15:01:00"}}),
        patch("time over midnight", {{"qso_date", "2026-01-31"}, {"time_on", "23:58:00"}, {"time_off", "00:03:00"}}),
        patch("time over one o'clock", {{"qso_date", "2026-01-31"}, {"time_on", "23:58:00"}, {"time_off", "01:03:00"}}),
        patch("time to the minute", {{"qso_date", "2026-01-31"}, {"time_on", "15:01"}, {"time_off", "15:02"}}),
        patch("wrong date", {{"qso_date", "2026-02-31"}, {"time_on", "15:01"}}),
        patch("card with its date", {{"qsl_sent", "Y"}, {"qslsdate", "2026-02-03"}}),
        patch("card in other words", {{"qsl_rcvd", "V"}, {"qslrdate", ""}, {"qsl_rcvd_via", "b"}}),
        patch("card without its date", {{"qsl_rcvd", "Y"}}),
        patch("no card", {{"qsl_sent", "N"}}),
        patch("no card at all", {{"qsl_sent", ""}, {"qslsdate", ""}}),
        patch("wrong card", {{"qsl_sent", "Z"}}),
        patch("wrong card date", {{"qslsdate", "20260203"}}),
        patch("wrong call", {{"call", "K1.ABC"}}),
        patch("no call", {{"call", ""}}),
        patch("a call of two", {{"call", "k2"}}),
        patch("wrong grid", {{"gridsquare", "ZZ99"}}),
        patch("two grids", {{"gridsquare", "FN31,FN32"}}),
        patch("wrong propagation", {{"prop_mode", "XYZ"}}),
        patch("propagation", {{"prop_mode", "es"}}),
        patch("wrong satellite mode", {{"sat_mode", "??"}}),
        patch("satellite", {{"prop_mode", "SAT"}, {"sat_name", "so-50"}, {"sat_mode", "vu"}}),
        patch("wrong mail", {{"email", "ann"}}),
        patch("too long", {{"name", longText}, {"qth", longText}, {"iota", longText}, {"sig", longText}, {"sig_info", longText},
            {"darc_dok", longText}, {"rst_rcvd", longText}, {"stx_string", longText}, {"sota_ref", longText}, {"pota_ref", longText},
            {"wwff_ref", longText}, {"state", longText}, {"band", longText}}),
        patch("number too large", {{"stx", "99999999999"}, {"srx", "abc"}}),
        patch("a list", {{"name", QJsonArray{"a"}}}),
        {"change one that is not there", "PATCH", "qso/999999", {{"name", "Ann"}}},
        {"by callsign", "GET", "qso?callsign=K1AAA&station_id=3&qso_since=2026-01-30&qso_until=2026-02-01&per_page=5000", {}},
        {"by a wrong callsign", "GET", "qso?callsign=K1.ABC", {}},
        {"by somebody else's location", "GET", "qso?station_id=9", {}},
        {"a page", "GET", "qso?since_id=0&page=2&per_page=5", {}},
        {"a page past the end", "GET", "qso?page=99&per_page=5000", {}},
        {"take away", "DELETE", "qso/{n}", {}},
        {"take away again", "DELETE", "qso/{n}", {}},
        {"an unknown page", "GET", "walrus", {}},
        {"radio", "POST", "radio", {{"radio", "Desk"}, {"frequency", 14205000}, {"mode", "USB"}}},
        {"radio without a frequency", "POST", "radio", {{"radio", "Desk"}, {"frequency", "much"}}}};

    FakeWavelogServer standIn;
    standIn.keys.insert(m_screen, {});
    standIn.today = QDate::currentDate();
    const quint16 port = quint16(QUrl(standIn.address()).port());
    int lastReal = 0, lastStandIn = 0;
    QStringList different;
    // Of Wavelog's own making, or named by us: they are never the same.
    static const QStringList own{"id", "station_id", "name", "token", "timestamp"};
    const auto compare = [&](const QString& what, const QJsonObject& real, const QJsonObject& ours, bool isContact) {
        for (auto it = ours.begin(); it != ours.end(); ++it) {
            if (it.key() == "id" || (!isContact && own.contains(it.key()))) { continue; }
            QJsonValue theirs = real.value(it.key()), mine = it.value();
            if (it.key().startsWith("qsl") && it.key().endsWith("date")) { // The second does not count.
                theirs = theirs.isString() ? QJsonValue(theirs.toString().left(10)) : theirs;
                mine = mine.isString() ? QJsonValue(mine.toString().left(10)) : mine;
            }
            if (theirs != mine) { different << QString("%1: %2 is %3, the stand-in says %4").arg(what, it.key(), shown(theirs), shown(mine)); }
        }
    };
    for (const Step& step : steps) {
        const auto pathOf = [&step](int number) { return QString(step.path).replace("{n}", QString::number(number)); };
        const QString what = QString::fromLatin1(step.verb) + ' ' + step.what;
        const auto ask = [&] {
            const Answer real = screen(step.verb, pathOf(lastReal), step.body);
            // The server the real one runs on has the date that counts, and the stand-in's is a full path.
            const Answer mine = request(port, step.verb, "/log" + kApi + "v2/" + pathOf(lastStandIn), step.body, m_screen);
            return std::pair{real, mine};
        };
        const auto [real, mine] = ask();
        if (real.status != mine.status) {
            different << QString("%1: %2, the stand-in says %3 %4").arg(what).arg(real.status).arg(mine.status)
                             .arg(QString::fromUtf8(QJsonDocument(real.body["error"].toObject()).toJson(QJsonDocument::Compact)));
        }
        if (real.body["error"]["code"] != mine.body["error"]["code"]) {
            different << QString("%1: the error is %2, the stand-in says %3").arg(what, shown(real.body["error"]["code"]), shown(mine.body["error"]["code"]));
        }
        for (const char* list : {"critical", "validation", "duplicate"}) {
            const QJsonValue a = real.details()[QLatin1StringView(list)], b = mine.details()[QLatin1StringView(list)];
            if (a.isUndefined() != b.isUndefined() || a.toArray().isEmpty() != b.toArray().isEmpty()) {
                different << QString("%1: %2 is %3, the stand-in says %4").arg(what, QLatin1StringView(list), shown(a), shown(b));
            }
        }
        compare(what, real.body["meta"].toObject(), mine.body["meta"].toObject(), false);
        if (step.path.startsWith("qso") && real.body["data"].isObject() && mine.body["data"].isObject()) {
            compare(what, real.contact(), mine.contact(), true);
        } else if (real.body["data"].isArray()) {
            QStringList a, b;
            for (const QJsonValue& row : real.body["data"].toArray()) { a << row["call"].toString() + row["callsign"].toString(); }
            for (const QJsonValue& row : mine.body["data"].toArray()) { b << row["call"].toString() + row["callsign"].toString(); }
            if (a != b) { different << QString("%1: %2, the stand-in says %3").arg(what, a.join(' '), b.join(' ')); }
        }
        if (step.verb == "POST" && step.path == "qso") {
            if (real.status == 201) { lastReal = real.contact()["id"].toInt(); }
            if (mine.status == 201) { lastStandIn = mine.contact()["id"].toInt(); }
        }
    }
    // Keys, and what each may do.
    for (const QString& missing : kAllScopes) {
        QStringList scopes = kAllScopes;
        scopes.removeAll(missing);
        const QString key = newKey(scopes);
        standIn.keys.insert(key, {1, scopes});
        const QByteArray verb = missing == "qso:read" || missing == "station:read" ? "GET" : missing == "qso:delete" ? "DELETE" : "POST";
        const QString path = missing.section(':', 0, 0) + (verb == "DELETE" ? "/999999" : "");
        const Answer real = request(quint16(s_wavelog.port()), verb, kApi + "v2/" + path, {}, key);
        const Answer mine = request(port, verb, "/log" + kApi + "v2/" + path, {}, key);
        if (real.status != mine.status || real.body["error"]["code"] != mine.body["error"]["code"]
            || real.details()["required_scope"] != mine.details()["required_scope"] || real.status != 403) {
            different << "without " + missing + ": " + QString::number(real.status) + ", the stand-in says " + QString::number(mine.status);
        }
    }
    for (const QString& key : {QString(), QString("wl2_unknown"), m_oldKey}) {
        const Answer real = request(quint16(s_wavelog.port()), "GET", kApi + "v2/token", {}, key);
        const Answer mine = request(port, "GET", "/log" + kApi + "v2/token", {}, key);
        if (real.status != mine.status || real.body["error"]["code"] != mine.body["error"]["code"]) {
            different << QString("a key that is none: %1 %2, the stand-in says %3 %4").arg(real.status).arg(shown(real.body["error"]["code"]))
                             .arg(mine.status).arg(shown(mine.body["error"]["code"]));
        }
    }
    standIn.wrongs.clear(); // Asked for on purpose here.
    for (const QString& line : std::as_const(different)) { std::printf("DIFFERENT  %s\n", qPrintable(line.left(300))); }
    std::printf("%d requests compared, %d differences\n", int(steps.size() + kAllScopes.size() + 3), int(different.size()));
    QVERIFY2(different.isEmpty(), "the stand-in does not answer like Wavelog");
}

// ---- The log itself

void WavelogLiveCheck::addCorrectDelete()
{
    Run run(m_path, m_now);
    start(run);
    const QUuid uid = run.add("K1ABC", {{"NAME", "Ann"}, {"SUBMODE", "USB"}, {"GRIDSQUARE", "FN31pr"}, {"CONTEST_ID", "INVENTED"},
                                        {"TIME_OFF", "141000"}, {"SOTA_REF", "W1/HQ-001"}, {"ITUZ", "8"}, {"COMMENT", "caf\u00e9 <b> & 'c'"}});
    QTRY_COMPARE(links(), 1);
    const int number = only();
    QJsonObject there = at(number);
    QCOMPARE(there["call"].toString(), "K1ABC");
    QCOMPARE(there["freq"].toVariant().toLongLong(), 14205500);
    QCOMPARE(there["submode"].toString(), "USB");
    QCOMPARE(there["qso_date"].toString(), "2026-01-31 14:05:09");
    QCOMPARE(there["qso_date_off"].toString(), "2026-01-31 14:10:00");
    QCOMPARE(there["comment"].toString(), "caf\u00e9 <b> & 'c'");
    nothingIsLeft(run);

    run.apply(LogAction::Edit, uid, {{"FREQ", "14.206"}, {"NAME", "Anna"}, {"QTH", "Boston"}, {"TIME_ON", "140600"}, {"SUBMODE", "LSB"}});
    QTRY_COMPARE(at(number)["name"].toString(), "Anna");
    there = at(number);
    QCOMPARE(there["freq"].toVariant().toLongLong(), 14206000);
    QCOMPARE(there["submode"].toString(), "LSB");
    QCOMPARE(there["qso_date"].toString(), "2026-01-31 14:06:00");
    QCOMPARE(there["qso_date_off"].toString(), "2026-01-31 14:10:00");
    QTRY_COMPARE(queued(), "");
    nothingIsLeft(run);
    run.apply(LogAction::Edit, uid, {{"NAME", ""}, {"FREQ", ""}, {"ITUZ", ""}});
    QTRY_COMPARE(at(number)["name"].toString(), "");
    QVERIFY(at(number)["ituz"].isNull());
    QTRY_COMPARE(queued(), "");
    nothingIsLeft(run);

    run.apply(LogAction::Delete, uid);
    QTRY_COMPARE(size(), 0);
    QTRY_COMPARE(queued(), "");
    QCOMPARE(links(), 0);
    run.undo();
    QTRY_COMPARE(links(), 1);
    QCOMPARE(size(), 1);
    nothingIsLeft(run);
}

void WavelogLiveCheck::lookForNewAndCompare()
{
    Run run(m_path, m_now);
    fill(run, 3);
    const int sent = writes();
    enter("N1NEW", {{"name", "Ann"}, {"time_on", "15:00:00"}});
    correct(at(all().firstKey())["id"].toInt(), {{"name", "Corrected"}});
    run.pass(5 * kMinute);
    QTRY_COMPARE(count("contacts"), 4);
    run.idle();
    QCOMPARE(contact(run, uidOf("N1NEW")).field("NAME"), "Ann");
    QCOMPARE(contact(run, uidOf(callOf(0))).field("NAME"), "");
    run.pass(55 * kMinute);
    QTRY_COMPARE(contact(run, uidOf(callOf(0))).field("NAME"), "Corrected");
    QCOMPARE(writes(), sent);
    nothingIsLeft(run);
}

void WavelogLiveCheck::aLostReply_data()
{
    QTest::addColumn<QByteArray>("verb");
    QTest::newRow("add") << QByteArray("POST");
    QTest::newRow("correction") << QByteArray("PATCH");
    QTest::newRow("deletion") << QByteArray("DELETE");
}

void WavelogLiveCheck::aLostReply()
{
    QFETCH(QByteArray, verb);
    Run run(m_path, m_now);
    start(run);
    QUuid uid;
    if (verb != "POST") {
        uid = run.add("K1ABC");
        QTRY_COMPARE(links(), 1);
        run.idle();
    }
    m_loseVerb = verb;
    m_lose = 1;
    if (verb == "POST") {
        uid = run.add("K1ABC", {{"NAME", "Ann"}});
    } else if (verb == "PATCH") {
        run.apply(LogAction::Edit, uid, {{"NAME", "Ann"}});
    } else {
        run.apply(LogAction::Delete, uid);
    }
    QTRY_VERIFY(run.uploads->problem().contains("does not answer"));
    QCOMPARE(size(), verb == "DELETE" ? 0 : 1);
    run.retry();
    QTRY_COMPARE(queued(), "");
    QCOMPARE(size(), verb == "DELETE" ? 0 : 1);
    QCOMPARE(links(), verb == "DELETE" ? 0 : 1);
    QCOMPARE(asked("POST"), 1);
    if (verb != "DELETE") { QCOMPARE(at(only())["name"].toString(), "Ann"); }
    nothingIsLeft(run);
}

void WavelogLiveCheck::aDuplicateIsRefused()
{
    Run run(m_path, m_now);
    start(run);
    const int number = enter("K1ABC", {{"name", "Somebody"}, {"time_on", "14:05:00"}});
    const QUuid uid = run.add("K1ABC", {{"NAME", "Ann"}, {"QTH", "Boston"}});
    QTRY_COMPARE(links(), 1);
    QTRY_COMPARE(queued(), "");
    run.idle();
    QCOMPARE(size(), 1);
    QCOMPARE(at(number)["name"].toString(), "Somebody");
    QCOMPARE(at(number)["qth"].toString(), "Boston");
    QCOMPARE(questions(run).size(), 1);
    QCOMPARE(questions(run).first().contacts, QVector<QUuid>{uid});
    run.add("K1ABC", {}, "140559");
    run.add("K1.ABC", {}, "160000");
    run.add("K2ABC");
    QTRY_COMPARE(links(), 2);
    QTRY_VERIFY(run.uploads->status().contains("2 rejected"));
    QCOMPARE(size(), 2);
    const QJsonArray refused = run.ask({{"do", "state"}})["refused"].toArray();
    QCOMPARE(refused.size(), 2);
    for (const QJsonValue& row : refused) {
        std::printf("refused %s: %s\n", qPrintable(row["call"].toString()), qPrintable(row["reason"].toString()));
        QVERIFY(!row["reason"].toString().isEmpty() && !row["reason"].toString().contains('<'));
    }
}

void WavelogLiveCheck::theFirstLook()
{
    Run run(m_path, m_now);
    run.add("K1SAME");
    const QUuid differs = run.add("K1DIFF", {{"NAME", "Ann"}});
    run.add("K1HERE");
    enter("K1SAME");
    enter("K1DIFF", {{"name", "Bob"}});
    enter("K1THERE", {{"station_profile_id", 7}, {"time_off", "14:30:00"}});
    use(run);
    const QJsonObject look = run.ask(kFirstLook);
    QVERIFY2(look["ok"].toBool(), qPrintable(look["reason"].toString()));
    QCOMPARE(look["same"].toInt(), 1);
    QCOMPARE(look["different"].toInt(), 1);
    QCOMPARE(look["onlyHere"].toInt(), 1);
    QCOMPARE(look["onlyWavelog"].toInt(), 1);
    QCOMPARE(writes(), 0);
    QCOMPARE(count("contacts"), 3);
    const QJsonObject done = run.ask(kMatch);
    QVERIFY2(done["ok"].toBool(), qPrintable(done["reason"].toString()));
    QTRY_COMPARE(size(), 4);
    QTRY_COMPARE(queued(), "");
    run.idle();
    QCOMPARE(count("contacts"), 4);
    QCOMPARE(asked("POST"), 1);
    QCOMPARE(asked("PATCH"), 0);
    QCOMPARE(contact(run, uidOf("K1THERE")).field("TIME_OFF"), "143000");
    // The answer to what is different.
    QCOMPARE(questions(run).size(), 1);
    QVERIFY(run.ask(answerTo(questions(run).first().id, "merge", {{"NAME", "ours"}}))["ok"].toBool());
    QTRY_COMPARE(at(all().firstKey() + 1)["name"].toString(), "Ann");
    QCOMPARE(contact(run, differs).field("NAME"), "Ann");
    nothingIsLeft(run);
}

void WavelogLiveCheck::aMissingPermission_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<QString>("waits");
    QTest::newRow("qso:read") << "Read QSOs" << "change,remove";
    QTest::newRow("qso:write") << "Create and update QSOs" << "change,add";
    QTest::newRow("qso:delete") << "Delete QSOs" << "remove";
    QTest::newRow("station:read") << "Read your station locations" << "";
    QTest::newRow("radio:write") << "Create and update radios" << "";
}

void WavelogLiveCheck::aMissingPermission()
{
    QFETCH(QString, name);
    QFETCH(QString, waits);
    QUuid changed, removed;
    {
        Run run(m_path, m_now);
        start(run);
        changed = run.add("K1ABC");
        removed = run.add("K2ABC");
        QTRY_COMPARE(links(), 2);
        run.idle();
    }
    QStringList scopes = kAllScopes;
    scopes.removeAll(QString::fromLatin1(QTest::currentDataTag()));
    setScopes(scopes);
    Run run(m_path, m_now);
    use(run);
    run.apply(LogAction::Edit, changed, {{"NAME", "Ann"}});
    run.apply(LogAction::Delete, removed);
    run.add("K3ABC");
    QTRY_VERIFY(!run.uploads->busy() && run.uploads->problem().contains("lacks a permission: " + name + ". ") && queued() == waits);
    setScopes(kAllScopes);
    run.retry();
    QTRY_COMPARE(queued(), "");
    QTRY_VERIFY(run.uploads->status().contains("Up to date"));
    QCOMPARE(size(), 2);
    QCOMPARE(all().first()["name"].toString(), "Ann");
}

void WavelogLiveCheck::theVersion1Key()
{
    Run run(m_path, m_now);
    use(run, m_oldKey);
    const QUuid uid = run.add("K1ABC", {{"NAME", "Ann"}, {"MY_RIG", QString(300, 'r')}});
    QTRY_COMPARE(size(), 1);
    QTRY_VERIFY(run.uploads->status().contains("Up to date"));
    QCOMPARE(at(only())["name"].toString(), "Ann");
    QCOMPARE(run.ask({{"do", "state"}})["note"].toString(), "This key can only add contacts");
    run.apply(LogAction::Edit, uid, {{"QTH", "Boston"}});
    run.idle();
    QCOMPARE(writes(), 1);
    // With the new kind of key the first look finds it again.
    run.uploads->enableServiceStation(3, false);
    use(run);
    match(run);
    QTRY_COMPARE(queued(), "");
    QCOMPARE(size(), 1);
    QCOMPARE(links(), 1);
}

void WavelogLiveCheck::wipedAndImportedAgain()
{
    Run run(m_path, m_now);
    fill(run, 25);
    enter("K1LONG", {{"time_on", "23:58:00"}, {"time_off", "00:03:00"}, {"name", "Ann"}, {"gridsquare", "FN31PR"}, {"qsl_sent", "Y"}, {"qslsdate", "20260203"}});
    enter("K1BAND", {{"freq", QJsonValue()}, {"time_on", "16:00:00"}});
    QVERIFY(run.ask(kCheckNow)["ok"].toBool());
    run.idle();
    QCOMPARE(count("contacts"), 27);
    const int sent = writes();
    const qint64 before = head(run);
    const int last = only();
    const QString copy = screen("GET", "qso?format=adif&per_page=5000").contact()["adif"].toString();
    QCOMPARE(copy.count("<eor>", Qt::CaseInsensitive), 27);
    sql("DELETE FROM TABLE_HRD_CONTACTS_V01;");
    import(copy);
    QCOMPARE(size(), 27);
    QVERIFY(all().firstKey() > last);
    run.pass(5 * kMinute); // What only looks for new ones cannot know.
    run.idle();
    QCOMPARE(count("contacts"), 27);
    const QJsonObject done = run.ask(kCheckNow);
    QVERIFY2(done["ok"].toBool(), qPrintable(done["reason"].toString()));
    run.idle();
    QCOMPARE(count("contacts"), 27);
    QCOMPARE(contacts(run).size(), 27);
    QCOMPARE(links(), 27);
    QCOMPARE(size(), 27);
    QCOMPARE(writes(), sent);
    QVERIFY(questions(run).isEmpty());
    QCOMPARE(head(run), before);
    // A correction goes to the new number.
    run.apply(LogAction::Edit, uidOf("K1LONG"), {{"NAME", "Anna"}});
    QTRY_COMPARE(queued(), "");
    QCOMPARE(sql("SELECT COL_NAME FROM TABLE_HRD_CONTACTS_V01 WHERE COL_CALL='K1LONG';"), "Anna");
    nothingIsLeft(run);
}

void WavelogLiveCheck::oldNumbersForOtherContacts()
{
    Run run(m_path, m_now);
    fill(run, 25);
    const int first = all().firstKey();
    static const QRegularExpression header("^.*<eoh>", QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression end("<eor>\\s*", QRegularExpression::CaseInsensitiveOption);
    QStringList copy = screen("GET", "qso?format=adif&per_page=5000").contact()["adif"].toString().remove(header)
                           .split(end, Qt::SkipEmptyParts);
    QCOMPARE(copy.size(), 25);
    // In the other order, so that nearly every number is somebody else now.
    std::reverse(copy.begin(), copy.end());
    sql(QString("DELETE FROM TABLE_HRD_CONTACTS_V01; ALTER TABLE TABLE_HRD_CONTACTS_V01 AUTO_INCREMENT=%1;").arg(first));
    import("<eoh>" + copy.join("<eor>\n") + "<eor>");
    QCOMPARE(size(), 25);
    const QMap<int, QJsonObject> there = all();
    if (there.firstKey() != first) {
        sql(QString("SET @n=%1; UPDATE TABLE_HRD_CONTACTS_V01 SET COL_PRIMARY_KEY=(@n:=@n+1)-1 ORDER BY COL_PRIMARY_KEY;").arg(first));
    }
    const QMap<int, QJsonObject> now = all();
    QCOMPARE(now.firstKey(), first);
    QVERIFY(now.first()["call"].toString() != callOf(0));

    const qint64 before = head(run);
    const int sent = writes();
    QVERIFY(run.ask(kCheckNow)["ok"].toBool());
    QVERIFY(run.ask(kCheckNow)["ok"].toBool());
    QCOMPARE(questions(run).size(), 1);
    QCOMPARE(head(run), before);
    run.add("K9NEW");
    run.apply(LogAction::Edit, uidOf(callOf(3)), {{"NAME", "Ann"}});
    run.idle();
    run.pass(6 * kMinute);
    run.idle();
    QCOMPARE(writes(), sent);
    QCOMPARE(all(), now);
    QVERIFY(run.uploads->problem().contains("Answer the question"));
    QCOMPARE(contacts(run).size(), 26);
    // Answered, and matched again: everybody finds its own.
    QVERIFY(run.ask(answerTo(questions(run).first().id, "firstLook"))["ok"].toBool());
    const QJsonObject look = run.ask(kFirstLook);
    QCOMPARE(look["same"].toInt(), 25);
    QCOMPARE(look["onlyHere"].toInt(), 1);
    QVERIFY(run.ask(kMatch)["ok"].toBool());
    QTRY_COMPARE(size(), 26);
    QTRY_COMPARE(queued(), "");
    QCOMPARE(sql("SELECT COL_NAME FROM TABLE_HRD_CONTACTS_V01 WHERE COL_CALL='" + callOf(3) + "';"), "Ann");
    QCOMPARE(asked("DELETE"), 0);
    nothingIsLeft(run);
}

void WavelogLiveCheck::undoSendsNothing()
{
    Run run(m_path, m_now);
    const QUuid both = run.add("K1BOTH");
    enter("K1BOTH", {{"name", "Ann"}});
    enter("K1THERE", {{"name", "Bob"}});
    start(run);
    QCOMPARE(contact(run, both).field("NAME"), "Ann");
    const QMap<int, QJsonObject> before = all();
    const int sent = writes();
    run.undo(lastGroup(run).groupId);
    run.idle();
    QVERIFY(run.ask(kCheckNow)["ok"].toBool());
    run.idle();
    QCOMPARE(contacts(run).size(), 1);
    QCOMPARE(contact(run, both).field("NAME"), "");
    QCOMPARE(writes(), sent);
    QCOMPARE(all(), before);

    enter("N1NEW", {{"time_on", "15:00:00"}});
    run.pass(5 * kMinute);
    QTRY_COMPARE(contacts(run).size(), 2);
    run.idle();
    run.undo(lastGroup(run).groupId);
    run.idle();
    QVERIFY(run.ask(kCheckNow)["ok"].toBool());
    run.idle();
    QCOMPARE(contacts(run).size(), 1);
    QCOMPARE(writes(), sent);
    QCOMPARE(size(), 3);
    QCOMPARE(queued(), "");
}

void WavelogLiveCheck::whatWavelogCuts()
{
    Run run(m_path, m_now);
    start(run);
    const QUuid added = run.add("K1ABC", {{"STATE", QString(80, 'x')}});
    QTRY_COMPARE(links(), 1);
    QTRY_COMPARE(queued(), "");
    QCOMPARE(at(only())["state"].toString().size(), 64);
    QCOMPARE(contact(run, added).field("STATE").size(), 80);
    nothingIsLeft(run);
    const QUuid changed = run.add("K2ABC");
    QTRY_COMPARE(links(), 2);
    run.apply(LogAction::Edit, changed, {{"STATE", QString(80, 'y')}});
    QTRY_COMPARE(at(only())["state"].toString().size(), 64);
    QTRY_COMPARE(queued(), "");
    QCOMPARE(contact(run, changed).field("STATE").size(), 80);
    QCOMPARE(lastTitle(run, changed), "Wavelog did not keep this as it was sent: STATE");
    nothingIsLeft(run);
    // The rest of the contact still goes, and the long value stays here.
    run.apply(LogAction::Edit, changed, {{"NAME", "Ann"}});
    QTRY_COMPARE(at(only())["name"].toString(), "Ann");
    QTRY_COMPARE(queued(), "");
    QCOMPARE(contact(run, changed).field("STATE").size(), 80);
    QCOMPARE(contact(run, added).field("STATE").size(), 80);
    QCOMPARE(lastTitle(run, added), "Wavelog did not keep this as it was sent: STATE");
}

void WavelogLiveCheck::aCardWithItsDate()
{
    Run run(m_path, m_now);
    start(run);
    const QUuid uid = run.add("K1ABC", {{"QSL_SENT", "Y"}, {"QSLSDATE", "20260203"}, {"QSL_SENT_VIA", "B"}});
    QTRY_COMPARE(links(), 1);
    const int number = only();
    QCOMPARE(at(number)["qsl_sent"].toString(), "Y");
    QCOMPARE(at(number)["qslsdate"].toString().left(10), "2026-02-03");
    nothingIsLeft(run);
    run.apply(LogAction::Edit, uid, {{"QSL_RCVD", "Y"}, {"QSLRDATE", "20260304"}});
    QTRY_COMPARE(at(number)["qsl_rcvd"].toString(), "Y");
    QTRY_COMPARE(queued(), "");
    QCOMPARE(at(number)["qslrdate"].toString().left(10), "2026-03-04");
    QCOMPARE(at(number)["qslsdate"].toString().left(10), "2026-02-03");
    nothingIsLeft(run);
    // Taken away there, it goes here with its date.
    correct(number, {{"qsl_rcvd", "N"}});
    QCOMPARE(run.ask(kCheckNow)["corrected"].toInt(), 1);
    run.idle();
    QCOMPARE(contact(run, uid).field("QSL_RCVD"), "N");
    QCOMPARE(contact(run, uid).field("QSLRDATE"), "");
    QCOMPARE(contact(run, uid).field("QSLSDATE"), "20260203");
    nothingIsLeft(run);
    // Verified: Wavelog keeps that as received when it is added.
    run.add("K2ABC", {{"QSL_RCVD", "V"}, {"QSLRDATE", "20260304"}});
    QTRY_COMPARE(links(), 2);
    nothingIsLeft(run);
}

void WavelogLiveCheck::overMidnight_data()
{
    QTest::addColumn<QString>("off");
    QTest::newRow("in the first hour") << "000300";
    QTest::newRow("after one o'clock") << "010300";
}

void WavelogLiveCheck::overMidnight()
{
    QFETCH(QString, off);
    Run run(m_path, m_now);
    start(run);
    const QUuid uid = run.add("K1ABC", {{"TIME_OFF", off}, {"QSO_DATE_OFF", "20260201"}}, "235800");
    QTRY_COMPARE(links(), 1);
    const int number = only();
    const QString end = "2026-02-01 " + off.left(2) + ":03:00";
    QCOMPARE(at(number)["qso_date_off"].toString(), end);
    nothingIsLeft(run);
    // A correction of something else leaves the end alone, and so does one of the start.
    run.apply(LogAction::Edit, uid, {{"NAME", "Ann"}});
    QTRY_COMPARE(at(number)["name"].toString(), "Ann");
    QCOMPARE(at(number)["qso_date_off"].toString(), end);
    run.idle();
    run.apply(LogAction::Edit, uid, {{"TIME_ON", "235700"}});
    QTRY_VERIFY(queued().isEmpty() || run.uploads->status().contains("1 rejected"));
    run.idle();
    std::printf("over midnight, start corrected: %s to %s\n", qPrintable(at(number)["qso_date"].toString()),
                qPrintable(at(number)["qso_date_off"].toString()));
    QVERIFY(run.ask(kCheckNow)["ok"].toBool());
    run.idle();
    QCOMPARE(contact(run, uid).field("TIME_ON"), "235700");
    QCOMPARE(contact(run, uid).field("TIME_OFF"), off);
    QCOMPARE(contact(run, uid).field("QSO_DATE_OFF"), "20260201");
    QCOMPARE(at(number)["qso_date_off"].toString(), end);
    // A correction that Wavelog cannot take without moving the end is not sent, and that is said.
    const bool isTaken = off == "000300";
    QCOMPARE(at(number)["qso_date"].toString(), isTaken ? "2026-01-31 23:57:00" : "2026-01-31 23:58:00");
    const QJsonArray refused = run.ask({{"do", "state"}})["refused"].toArray();
    QCOMPARE(refused.size(), isTaken ? 0 : 1);
    QVERIFY(isTaken || refused[0]["reason"].toString().contains("Correct the times in Wavelog"));
}

void WavelogLiveCheck::withoutAFrequency_data()
{
    QTest::addColumn<QMap<QString, QString>>("fields");
    using Fields = QMap<QString, QString>;
    QTest::newRow("a band only") << Fields{{"FREQ", ""}};
    QTest::newRow("a satellite") << Fields{{"FREQ", ""}, {"BAND", "2m"}, {"BAND_RX", "70cm"}, {"PROP_MODE", "SAT"}, {"SAT_NAME", "SO-50"}, {"SAT_MODE", "VU"}};
    QTest::newRow("CW on 23 cm") << Fields{{"FREQ", ""}, {"BAND", "23cm"}, {"MODE", "CW"}};
}

void WavelogLiveCheck::withoutAFrequency()
{
    using Fields = QMap<QString, QString>;
    QFETCH(Fields, fields);
    Run run(m_path, m_now);
    start(run);
    const QUuid uid = run.add("K1ABC", fields);
    QTRY_COMPARE(links(), 1);
    nothingIsLeft(run);
    QCOMPARE(contact(run, uid).field("FREQ"), "");
    run.apply(LogAction::Edit, uid, {{"NAME", "Ann"}});
    QTRY_COMPARE(at(only())["name"].toString(), "Ann");
    QTRY_COMPARE(queued(), "");
    QCOMPARE(contact(run, uid).field("FREQ"), "");
    QCOMPARE(contact(run, uid).field("BAND"), fields.value("BAND", "20m"));
    nothingIsLeft(run);
}

void WavelogLiveCheck::aGoneContact_data()
{
    QTest::addColumn<QString>("choice");
    QTest::newRow("put back") << "putBack";
    QTest::newRow("delete here") << "deleteHere";
}

void WavelogLiveCheck::aGoneContact()
{
    QFETCH(QString, choice);
    Run run(m_path, m_now);
    fill(run, 3);
    QCOMPARE(screen("DELETE", QString("qso/%1").arg(all().firstKey())).status, 204);
    QVERIFY(run.ask(kCheckNow)["ok"].toBool());
    run.idle();
    QCOMPARE(contacts(run).size(), 3);
    QCOMPARE(questions(run).size(), 1);
    const QJsonObject answer = run.ask(answerTo(questions(run).first().id, choice));
    QVERIFY2(answer["ok"].toBool(), qPrintable(answer["reason"].toString()));
    const int left = choice == "putBack" ? 3 : 2;
    QTRY_COMPARE(size(), left);
    QTRY_COMPARE(queued(), "");
    QCOMPARE(contacts(run).size(), left);
    nothingIsLeft(run);
}

void WavelogLiveCheck::twelveThousandContacts()
{
    constexpr int kMany = 12000;
    // Four in each second, so that pages end between contacts of the same time.
    sql(QString("INSERT INTO TABLE_HRD_CONTACTS_V01(COL_CALL,COL_BAND,COL_MODE,COL_FREQ,COL_TIME_ON,COL_TIME_OFF,COL_RST_SENT,COL_RST_RCVD,"
                "COL_NAME,COL_STATION_CALLSIGN,station_id) SELECT CONCAT('K',seq MOD 10,CHAR(65+seq DIV 17576 MOD 26),"
                "CHAR(65+seq DIV 676 MOD 26),CHAR(65+seq DIV 26 MOD 26),CHAR(65+seq MOD 26)),'20m','CW',14020000+seq,"
                "'2026-01-01 00:00:00'+INTERVAL seq DIV 4 SECOND,'2026-01-01 00:00:00'+INTERVAL seq DIV 4 SECOND,'599','599',"
                "CONCAT('Op ',seq),'K1ABC',3 FROM seq_1_to_%1;").arg(kMany));
    Run run(m_path, m_now);
    use(run);
    std::optional<QJsonObject> said;
    const auto ask = [&](QJsonObject what) {
        said.reset();
        what.insert("request", "service");
        what.insert("service", "wavelog");
        QElapsedTimer clock;
        clock.start();
        run.logbook.request(what, {}, &run.logbook, [&](const QJsonObject& answer) { said = answer; });
        const bool done = QTest::qWaitFor([&] { return said.has_value() && !run.uploads->busy(); }, 5 * kPatienceMs);
        std::printf("%s of %d contacts: %.1f s\n", qPrintable(what["do"].toString()), kMany, double(clock.elapsed()) / 1000.0);
        return done && (*said)["ok"].toBool();
    };
    QVERIFY(ask(kFirstLook));
    QCOMPARE((*said)["onlyWavelog"].toInt(), kMany);
    const auto pages = [this] {
        return std::count_if(m_between->requests.cbegin(), m_between->requests.cend(),
                             [](const FakeHttpService::Request& one) { return one.path.contains("page="); });
    };
    std::printf("read in %d pages\n", int(pages()));
    QVERIFY(pages() >= 12);
    QVERIFY(ask(kMatch));
    QCOMPARE(count("contacts"), kMany);
    QCOMPARE(one(m_path, "SELECT count(DISTINCT contact_number) FROM wavelog_links WHERE reported<>''").toInt(), kMany);
    const qint64 before = head(run);
    QVERIFY(ask(kCheckNow));
    QCOMPARE(head(run), before);
    QCOMPARE(count("contacts"), kMany);
    QVERIFY(questions(run).isEmpty());
    QCOMPARE(writes(), 0);
}

int main(int argc, char** argv)
{
    s_wavelog = QUrl(qEnvironmentVariable("WLTEST_URL"));
    s_database = qEnvironmentVariable("WLTEST_DATABASE");
    if (s_wavelog.scheme() != "http" || s_wavelog.host() != "127.0.0.1" || s_wavelog.port() < 1024 || !s_wavelog.userInfo().isEmpty()) {
        std::fprintf(stderr, "only a Wavelog that run.sh started on 127.0.0.1 is asked\n");
        return 2;
    }
    static const QRegularExpression mine("^nereus-wltest-[0-9a-f-]+-db$");
    if (!mine.match(s_database).hasMatch()) {
        std::fprintf(stderr, "only the database that run.sh started is used\n");
        return 2;
    }
    qputenv("QTEST_FUNCTION_TIMEOUT", "1800000"); // The long log.
    QCoreApplication app(argc, argv);
    WavelogLiveCheck check;
    return QTest::qExec(&check, argc, argv);
}
#include "wavelog_live_check.moc"
