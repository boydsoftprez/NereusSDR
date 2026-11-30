// no-port-check: NereusSDR-original.
// QRZ XML lookup: session, encoded password, and the applet card.
// Modification history (NereusSDR):
//   2026-11-30 - New. Brian Sutton (W4KZO), AI-assisted via xAI Grok.
#include <QtTest>

#include <QBuffer>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QUrlQuery>

#include "gui/applets/QrzApplet.h"
#include "gui/qrz/QrzClient.h"

using namespace NereusSDR;

namespace {

const QByteArray kLogin = R"(<?xml version="1.0" ?>
<QRZDatabase version="1.34">
  <Session>
    <Key>abc123session</Key>
    <Count>2</Count>
    <SubExp>Wed Jan 1 12:34:03 2030</SubExp>
  </Session>
</QRZDatabase>)";

const QByteArray kCall = R"(<?xml version="1.0" ?>
<QRZDatabase version="1.34">
  <Callsign>
    <call>AA7BQ</call>
    <fname>FRED L</fname>
    <name>LLOYD</name>
    <addr2>SCOTTSDALE</addr2>
    <state>AZ</state>
    <country>United States</country>
    <addr1>8711 E PINNACLE PEAK RD</addr1>
    <zip>85255</zip>
    <grid>DM32af</grid>
    <lat>33.7</lat>
    <lon>-111.8</lon>
    <county>Maricopa</county>
    <land>United States</land>
    <class>E</class>
    <efdate>2001-01-02</efdate>
    <eqsl>1</eqsl>
    <lotw>0</lotw>
    <email>aa7bq@example.com</email>
    <url>https://www.qrz.com/db/aa7bq</url>
    <image>https://files.qrz.com/q/aa7bq/aa7bq.jpg</image>
    <cqzone>3</cqzone>
    <ituzone>2</ituzone>
    <future>ignored</future>
    <name_fmt>FRED "The Boss" LLOYD</name_fmt>
  </Callsign>
  <Session>
    <Key>abc123session</Key>
    <SubExp>Wed Jan 1 12:34:03 2030</SubExp>
  </Session>
</QRZDatabase>)";

const QByteArray kTimeout = R"(<?xml version="1.0" ?>
<QRZDatabase version="1.34">
  <Session>
    <Error>Session Timeout</Error>
  </Session>
</QRZDatabase>)";

const QByteArray kMissing = R"(<?xml version="1.0" ?>
<QRZDatabase version="1.34">
  <Session>
    <Error>Not found: g1srdd</Error>
    <Key>abc123session</Key>
  </Session>
</QRZDatabase>)";

const QByteArray kRefused = R"(<?xml version="1.0" ?>
<QRZDatabase version="1.34">
  <Session>
    <Error>Connection refused</Error>
  </Session>
</QRZDatabase>)";

const QByteArray kPartial = R"(<?xml version="1.0" ?>
<QRZDatabase version="1.34">
  <Callsign>
    <call>W1AW</call>
    <fname>ARRL</fname>
  </Callsign>
  <Session>
    <Key>abc123session</Key>
    <SubExp>non-subscriber</SubExp>
    <Message>A subscription is required to obtain the complete data</Message>
  </Session>
</QRZDatabase>)";

struct Script {
    int logins = 0;
    int lookups = 0;
    QUrl loginUrl;
    QByteArray lookupBody = kCall;
    QByteArray loginBody = kLogin;
    bool refuseLogin = false;
};

QrzClient::Transport scripted(Script* script)
{
    return [script](const QUrl& url, const QrzClient::ReplyHandler& deliver) {
        const QUrlQuery query(url);
        if (query.hasQueryItem(QStringLiteral("username"))) {
            ++script->logins;
            script->loginUrl = url;
            deliver(script->refuseLogin ? kRefused : script->loginBody, QString{});
            return;
        }
        ++script->lookups;
        deliver(script->lookupBody, QString{});
    };
}

} // namespace

class TstQrzLookup : public QObject {
    Q_OBJECT
private slots:
    void parse_reads_the_callsign_and_ignores_an_unknown_field();
    void login_then_lookup_fills_the_record();
    void password_is_encoded_in_the_login_url();
    void session_timeout_logs_in_again_once();
    void not_found_does_not_log_in_again();
    void connection_refused_does_not_retry();
    void missing_credentials_does_not_call_qrz();
    void unreadable_reply_fails();
    void subscription_message_is_the_notice();
    void sign_in_does_not_look_up();
    void primary_image_url_is_the_callsign_picture();
    void applet_shows_the_record();
};

void TstQrzLookup::parse_reads_the_callsign_and_ignores_an_unknown_field()
{
    const QrzReply reply = parseQrzXml(kCall);
    QVERIFY(reply.parseError.isEmpty());
    QVERIFY(reply.hasCallsign);
    QCOMPARE(reply.sessionKey, QStringLiteral("abc123session"));
    QCOMPARE(reply.callsign.call, QStringLiteral("AA7BQ"));
    QCOMPARE(reply.callsign.nameFmt, QStringLiteral("FRED \"The Boss\" LLOYD"));
    QCOMPARE(reply.callsign.city, QStringLiteral("SCOTTSDALE"));
    QCOMPARE(reply.callsign.grid, QStringLiteral("DM32af"));
    QCOMPARE(reply.callsign.street, QStringLiteral("8711 E PINNACLE PEAK RD"));
    QCOMPARE(reply.callsign.zip, QStringLiteral("85255"));
    QCOMPARE(reply.callsign.lat, QStringLiteral("33.7"));
    QCOMPARE(reply.callsign.county, QStringLiteral("Maricopa"));
    QCOMPARE(reply.callsign.eqsl, QStringLiteral("1"));
    QCOMPARE(reply.callsign.lotw, QStringLiteral("0"));
    QCOMPARE(reply.callsign.licenseClass, QStringLiteral("E"));
    QCOMPARE(reply.callsign.imageUrl, QStringLiteral("https://files.qrz.com/q/aa7bq/aa7bq.jpg"));

    const QrzReply missing = parseQrzXml(kMissing);
    QVERIFY(!missing.hasCallsign);
    QCOMPARE(missing.error, QStringLiteral("Not found: g1srdd"));
    QCOMPARE(missing.sessionKey, QStringLiteral("abc123session"));

    const QrzReply timeout = parseQrzXml(kTimeout);
    QVERIFY(timeout.sessionKey.isEmpty());
    QCOMPARE(timeout.error, QStringLiteral("Session Timeout"));
}

void TstQrzLookup::login_then_lookup_fills_the_record()
{
    Script script;
    QrzClient client;
    client.setTransportForTest(scripted(&script));
    client.setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    QSignalSpy ready(&client, &QrzClient::lookupReady);
    QSignalSpy failed(&client, &QrzClient::lookupFailed);
    client.lookup(QStringLiteral("aa7bq"));
    QCOMPARE(ready.count(), 1);
    QCOMPARE(failed.count(), 0);
    QCOMPARE(script.logins, 1);
    QCOMPARE(script.lookups, 1);
    const auto record = ready.first().at(0).value<QrzRecord>();
    QCOMPARE(record.call, QStringLiteral("AA7BQ"));
    QCOMPARE(record.cqZone, QStringLiteral("3"));
    QCOMPARE(record.ituZone, QStringLiteral("2"));
    QVERIFY(ready.first().at(1).toString().isEmpty());
}

void TstQrzLookup::password_is_encoded_in_the_login_url()
{
    Script script;
    QrzClient client;
    client.setTransportForTest(scripted(&script));
    const QString password = QStringLiteral("a&b=c?d #%");
    client.setCredentials(QStringLiteral("W4KZO"), password);
    client.lookup(QStringLiteral("W1AW"));
    const QUrlQuery query(script.loginUrl);
    QCOMPARE(query.queryItemValue(QStringLiteral("username"), QUrl::FullyDecoded), QStringLiteral("W4KZO"));
    QCOMPARE(query.queryItemValue(QStringLiteral("password"), QUrl::FullyDecoded), password);
    QCOMPARE(query.queryItemValue(QStringLiteral("agent"), QUrl::FullyDecoded), QStringLiteral("NereusSDR"));
    QCOMPARE(script.loginUrl.scheme(), QStringLiteral("https"));
    QCOMPARE(script.loginUrl.host(), QStringLiteral("xmldata.qrz.com"));
    QCOMPARE(script.loginUrl.path(), QStringLiteral("/xml/current/"));
    const QString encoded = script.loginUrl.query(QUrl::FullyEncoded);
    QVERIFY(!encoded.contains(QStringLiteral("a&b")));
    QVERIFY(encoded.contains(QStringLiteral("a%26b")));
}

void TstQrzLookup::session_timeout_logs_in_again_once()
{
    Script script;
    QrzClient client;
    int lookups = 0;
    client.setTransportForTest([&](const QUrl& url, const QrzClient::ReplyHandler& deliver) {
        const QUrlQuery query(url);
        if (query.hasQueryItem(QStringLiteral("username"))) {
            ++script.logins;
            deliver(kLogin, QString{});
            return;
        }
        ++lookups;
        deliver(lookups == 1 ? kTimeout : kCall, QString{});
    });
    client.setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    QSignalSpy ready(&client, &QrzClient::lookupReady);
    QSignalSpy failed(&client, &QrzClient::lookupFailed);
    client.lookup(QStringLiteral("AA7BQ"));
    QCOMPARE(failed.count(), 0);
    QCOMPARE(ready.count(), 1);
    QCOMPARE(script.logins, 2);
    QCOMPARE(lookups, 2);
    QCOMPARE(ready.first().at(0).value<QrzRecord>().nameFmt, QStringLiteral("FRED \"The Boss\" LLOYD"));
}

void TstQrzLookup::not_found_does_not_log_in_again()
{
    Script script;
    script.lookupBody = kMissing;
    QrzClient client;
    client.setTransportForTest(scripted(&script));
    client.setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    QSignalSpy failed(&client, &QrzClient::lookupFailed);
    client.lookup(QStringLiteral("G1SRDD"));
    QCOMPARE(script.logins, 1);
    QCOMPARE(script.lookups, 1);
    QCOMPARE(failed.count(), 1);
    QCOMPARE(failed.first().at(0).toString(), QStringLiteral("Not found: g1srdd"));
}

void TstQrzLookup::connection_refused_does_not_retry()
{
    Script script;
    script.refuseLogin = true;
    QrzClient client;
    client.setTransportForTest(scripted(&script));
    client.setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    QSignalSpy failed(&client, &QrzClient::lookupFailed);
    client.lookup(QStringLiteral("W1AW"));
    QCOMPARE(script.logins, 1);
    QCOMPARE(script.lookups, 0);
    QCOMPARE(failed.count(), 1);
    QCOMPARE(failed.first().at(0).toString(), QStringLiteral("Connection refused"));
}

void TstQrzLookup::missing_credentials_does_not_call_qrz()
{
    int calls = 0;
    QrzClient client;
    client.setTransportForTest([&](const QUrl&, const QrzClient::ReplyHandler&) { ++calls; });
    QSignalSpy failed(&client, &QrzClient::lookupFailed);
    client.lookup(QStringLiteral("W1AW"));
    QCOMPARE(calls, 0);
    QCOMPARE(failed.count(), 1);
    QCOMPARE(failed.first().at(0).toString(), QStringLiteral("Enter your QRZ username and password."));
    client.setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    client.lookup(QString{});
    QCOMPARE(calls, 0);
    QCOMPARE(failed.count(), 2);
    QCOMPARE(failed.at(1).at(0).toString(), QStringLiteral("Enter a callsign."));
}

void TstQrzLookup::unreadable_reply_fails()
{
    QrzClient client;
    client.setTransportForTest([](const QUrl&, const QrzClient::ReplyHandler& deliver) {
        deliver(QByteArray("not xml"), QString{});
    });
    client.setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    QSignalSpy failed(&client, &QrzClient::lookupFailed);
    client.lookup(QStringLiteral("W1AW"));
    QCOMPARE(failed.count(), 1);
    QCOMPARE(failed.first().at(0).toString(), QStringLiteral("QRZ returned an unreadable reply."));
}

void TstQrzLookup::subscription_message_is_the_notice()
{
    Script script;
    script.lookupBody = kPartial;
    QrzClient client;
    client.setTransportForTest(scripted(&script));
    client.setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    QSignalSpy ready(&client, &QrzClient::lookupReady);
    client.lookup(QStringLiteral("W1AW"));
    QCOMPARE(ready.count(), 1);
    QCOMPARE(ready.first().at(0).value<QrzRecord>().fname, QStringLiteral("ARRL"));
    QCOMPARE(ready.first().at(1).toString(),
             QStringLiteral("A subscription is required to obtain the complete data"));
}

void TstQrzLookup::sign_in_does_not_look_up()
{
    Script script;
    QrzClient client;
    client.setTransportForTest(scripted(&script));
    client.setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    QSignalSpy in(&client, &QrzClient::signedIn);
    QSignalSpy failed(&client, &QrzClient::signInFailed);
    client.signIn();
    QCOMPARE(in.count(), 1);
    QCOMPARE(failed.count(), 0);
    QCOMPARE(script.logins, 1);
    QCOMPARE(script.lookups, 0);
    client.signIn();
    QCOMPARE(script.logins, 1);
    QCOMPARE(in.count(), 2);
}

void TstQrzLookup::primary_image_url_is_the_callsign_picture()
{
    const QString html = QStringLiteral(
        "<img src=\"https://static.qrz.com/ads/1.gif\" alt=\"ad\">"
        "<img alt=\"Primary Image for W1AW\" "
        "src=\"https://cdn-bio.qrz.com/w/w1aw/pic.jpg?p=1&amp;x=2\">");
    QCOMPARE(qrzPrimaryImageUrl(html),
             QStringLiteral("https://cdn-bio.qrz.com/w/w1aw/pic.jpg?p=1&x=2"));
    QCOMPARE(qrzPrimaryImageUrl(QStringLiteral("<img src=\"https://cdn-bio.qrz.com/w/w4kzo/a.jpg\">")),
             QStringLiteral("https://cdn-bio.qrz.com/w/w4kzo/a.jpg"));
    QVERIFY(qrzPrimaryImageUrl(QStringLiteral("<img src=\"https://static.qrz.com/ads/1.gif\" alt=\"ad\">")).isEmpty());
}

void TstQrzLookup::applet_shows_the_record()
{
    Script script;
    QrzApplet applet(nullptr);
    applet.client()->setTransportForTest(scripted(&script));
    QImage image(8, 8, QImage::Format_RGB32);
    image.fill(Qt::red);
    QByteArray png;
    QBuffer buffer(&png);
    QVERIFY(buffer.open(QIODevice::WriteOnly));
    QVERIFY(image.save(&buffer, "PNG"));
    applet.setImageTransportForTest([&png](const QUrl&, const QrzApplet::ImageHandler& deliver) {
        deliver(png, {});
    });
    auto* user = applet.findChild<QLineEdit*>(QStringLiteral("qrzUsername"));
    auto* pass = applet.findChild<QLineEdit*>(QStringLiteral("qrzPassword"));
    auto* call = applet.findChild<QLineEdit*>(QStringLiteral("qrzCall"));
    auto* button = applet.findChild<QPushButton*>(QStringLiteral("qrzLookupButton"));
    auto* signIn = applet.findChild<QPushButton*>(QStringLiteral("qrzSignIn"));
    auto* signedIn = applet.findChild<QLabel*>(QStringLiteral("qrzSignedIn"));
    auto* name = applet.findChild<QLabel*>(QStringLiteral("qrzName"));
    auto* photo = applet.findChild<QLabel*>(QStringLiteral("qrzPhoto"));
    QVERIFY(user && pass && call && button && signIn && signedIn && name && photo);
    QCOMPARE(photo->alignment(), Qt::AlignRight | Qt::AlignTop);
    applet.show();
    user->setText(QStringLiteral("W4KZO"));
    pass->setText(QStringLiteral("secret"));
    QVERIFY(!call->isVisible());
    signIn->click();
    QVERIFY(!pass->isVisible());
    QVERIFY(call->isVisible());
    auto* result = applet.findChild<QWidget*>(QStringLiteral("qrzResult"));
    QVERIFY(result);
    QVERIFY(!result->isVisible());
    QVERIFY(signedIn->isVisible());
    QVERIFY(signedIn->text().contains(QStringLiteral("W4KZO")));
    call->setText(QStringLiteral("aa7bq"));
    button->click();
    QTRY_COMPARE(name->text(), QStringLiteral("FRED \"The Boss\" LLOYD"));
    QVERIFY(result->isVisible());
    QVERIFY(name->isVisible());
    bool sawGrid = false;
    bool sawClass = false;
    bool sawEqsl = false;
    bool sawMail = false;
    for (QLabel* label : applet.findChildren<QLabel*>()) {
        if (label->text().contains(QStringLiteral("DM32af"))) { sawGrid = true; }
        if (label->text().contains(QStringLiteral("Extra"))) { sawClass = true; }
        if (label->text().contains(QStringLiteral("eQSL yes"))) { sawEqsl = true; }
        if (label->text().contains(QStringLiteral("mailto:aa7bq@example.com"))) { sawMail = true; }
    }
    QVERIFY(sawGrid);
    QVERIFY(sawClass);
    QVERIFY(sawEqsl);
    QVERIFY(sawMail);
    QCOMPARE(call->text(), QStringLiteral("AA7BQ"));
    QVERIFY(applet.photoVisibleForTest());
    QVERIFY(!pass->isVisible());
}

QTEST_MAIN(TstQrzLookup)
#include "tst_qrz_lookup.moc"
