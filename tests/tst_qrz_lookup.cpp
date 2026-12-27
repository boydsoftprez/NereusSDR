// no-port-check: NereusSDR-original.
// QRZ XML lookup: session, encoded password, and the applet card.
// Modification history (NereusSDR):
//   2026-12-22 - Lookups through the Core, the way back to this computer's own
//                 sign-in, and the offer to the Core. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-01 - An expired saved session found by the rotor's quiet lookup
//                 does not hide the next panel lookup's failure. J.J. Boyd
//                 (KG4VCF), AI-assisted via Claude Code / Opus 5.5.
//   2026-12-01 - Stay logged in saves the session key and the next panel
//                 looks up with it. A Session Timeout drops the key.
//                 Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-11-30 - QRZ position steers the rotor: QrzBeam (lat/lon before
//                 the grid, FN31pr to JO65 heading and distance, the wait),
//                 the quiet lookup, and the card's beam line and Turn beam.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code
//                 (Opus 5.5).
//   2026-11-30 - JJ's shape change: the page-scrape test is gone; a record
//                 without an image makes no photo request and says why; a
//                 refused photo says it could not be loaded; Lookup on QRZ
//                 picks the panel or the browser; the sign-in form opens a
//                 typed call on QRZ.com and says where a remembered password
//                 is kept; the same call twice asks QRZ once. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code (Opus 5.5).
//   2026-11-30 - Remember password: off by default saves no password,
//                 ticked saves it, unticked deletes it. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code (Opus 5.5).
//   2026-11-30 - Review fixes: the exact query bytes for a password with
//                 "+", "%41", "&", "=", a space and non-ASCII, on the seam
//                 and on the wire; an HTTP error never shows the password;
//                 a cut-off reply fails; plain-text labels; https-only
//                 photos; the saved login waits for the panel to show; the
//                 Qrz/Username and Qrz/Password keys. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code (Opus 5.5).
//   2026-11-30 - New. Brian Sutton (W4KZO), AI-assisted via xAI Grok.
#include <QtTest>

#include <QBuffer>
#include <QCheckBox>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrlQuery>

#include "gui/applets/QrzApplet.h"
#include "core/qrz/QrzClient.h"
#include "core/AppSettings.h"
#include "core/GreatCircle.h"
#include "core/QrzBeam.h"
#include "models/RotorCommandSink.h"
#include "models/logbook/ContactInProgress.h"
#include "fakes/FakeLogbookAccess.h"

#include <cmath>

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

// A login reply cut off after its Key.
const QByteArray kCutLogin = R"(<?xml version="1.0" ?>
<QRZDatabase version="1.34">
  <Session>
    <Key>abc123session</Key>
)";

// A lookup reply cut off part way through the Callsign.
const QByteArray kCutCall = R"(<?xml version="1.0" ?>
<QRZDatabase version="1.34">
  <Callsign>
    <call>AA7BQ</call>
    <fname>FRED L</fname>
)";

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
    void init();
    void password_is_encoded_in_the_login_url();
    void login_on_the_wire_is_encoded_and_an_http_error_hides_the_password();
    void cut_off_replies_fail();
    void session_timeout_logs_in_again_once();
    void not_found_does_not_log_in_again();
    void connection_refused_does_not_retry();
    void missing_credentials_does_not_call_qrz();
    void unreadable_reply_fails();
    void subscription_message_is_the_notice();
    void sign_in_does_not_look_up();
    void applet_shows_the_record();
    void applet_shows_qrz_text_as_plain_text();
    void applet_refuses_a_plain_http_photo();
    void saved_login_waits_for_the_panel_to_show();
    void remember_password_off_by_default_saves_no_password();
    void remember_password_ticked_saves_it();
    void remember_password_unticked_deletes_it();
    void stay_logged_in_reopens_on_the_session_key();
    void quiet_lookup_expiry_does_not_hide_the_next_panel_failure();
    void record_without_image_asks_for_no_photo_and_says_why();
    void lookup_routes_to_the_panel_only_with_credentials();
    void sign_in_form_opens_a_call_on_qrz_and_says_where_the_password_is_kept();
    void same_call_twice_asks_qrz_once();
    void beam_position_prefers_lat_lon_then_grid();
    void beam_aim_fn31pr_to_jo65();
    void beam_wait_takes_the_first_of_answer_and_timeout();
    void quiet_lookup_shares_the_cache_and_sends_no_signal();
    void card_shows_the_beam_and_turns_the_rotor();
    void card_greys_turn_beam_with_the_reason();
    void lookups_go_through_a_core_that_is_signed_in();
    void this_computer_looks_up_when_the_core_cannot();
    void a_refused_core_password_brings_the_form_back();
    void a_saved_sign_in_is_offered_to_the_core_once();
    void beside_the_qso_log_it_is_only_the_card();
    void beside_the_qso_log_it_is_smaller();
    void beside_the_qso_log_the_core_sign_in_opens_setup();
    void beside_the_qso_log_this_computer_signs_in_and_out();
};

void TstQrzLookup::init()
{
    AppSettings::instance().remove(QStringLiteral("Qrz/Username"));
    AppSettings::instance().remove(QStringLiteral("Qrz/Password"));
    AppSettings::instance().remove(QStringLiteral("Qrz/RememberPassword"));
    AppSettings::instance().remove(QStringLiteral("Qrz/StayLoggedIn"));
    AppSettings::instance().remove(QStringLiteral("Qrz/SessionKey"));
    AppSettings::instance().remove(QStringLiteral("Qrz/CoreOfferAnswered"));
}

namespace {

// Signs the applet in through its own form.
void signInThroughForm(QrzApplet& applet)
{
    auto* user = applet.findChild<QLineEdit*>(QStringLiteral("qrzUsername"));
    auto* pass = applet.findChild<QLineEdit*>(QStringLiteral("qrzPassword"));
    auto* signIn = applet.findChild<QPushButton*>(QStringLiteral("qrzSignIn"));
    QVERIFY(user && pass && signIn);
    user->setText(QStringLiteral("W4KZO"));
    pass->setText(QStringLiteral("secret"));
    signIn->click();
}

} // namespace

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
    // QUrlQuery leaves "+" (read by the server as a space) and takes "%41"
    // as already encoded. The bytes sent must decode to exactly this.
    Script script;
    QrzClient client;
    client.setTransportForTest(scripted(&script));
    client.setCredentials(QStringLiteral("W4KZO"), QStringLiteral("a+b%41&c= d") + QChar(0x00E9));
    client.lookup(QStringLiteral("W1AW"));
    QCOMPARE(script.logins, 1);
    QCOMPARE(script.loginUrl.scheme(), QStringLiteral("https"));
    QCOMPARE(script.loginUrl.host(), QStringLiteral("xmldata.qrz.com"));
    QCOMPARE(script.loginUrl.path(), QStringLiteral("/xml/current/"));
    QCOMPARE(script.loginUrl.toEncoded(),
             QByteArray("https://xmldata.qrz.com/xml/current/"
                        "?username=W4KZO&password=a%2Bb%2541%26c%3D%20d%C3%A9&agent=NereusSDR"));
    QCOMPARE(qrzEncodeQuery({{QStringLiteral("s"), QStringLiteral("k+1")},
                             {QStringLiteral("callsign"), QStringLiteral("VP2E/W1AW")}}),
             QByteArray("s=k%2B1&callsign=VP2E%2FW1AW"));
}

void TstQrzLookup::login_on_the_wire_is_encoded_and_an_http_error_hides_the_password()
{
    // QRZ answers 503. Qt's own error text for that quotes the request URL,
    // password and all; the operator must see fixed words instead.
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    QByteArray requestLine;
    connect(&server, &QTcpServer::newConnection, &server, [&server, &requestLine]() {
        QTcpSocket* socket = server.nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, socket, [socket, &requestLine]() {
            if (!requestLine.isEmpty() || !socket->canReadLine()) {
                return;
            }
            requestLine = socket->readLine().trimmed();
            socket->write("HTTP/1.1 503 Service Unavailable\r\n"
                          "Content-Length: 0\r\nConnection: close\r\n\r\n");
            socket->disconnectFromHost();
        });
    });
    QrzClient client;
    client.setEndpointForTest(QUrl(QStringLiteral("http://127.0.0.1:%1/xml/current/").arg(server.serverPort())));
    const QString password = QStringLiteral("a+b%41&c= d");
    client.setCredentials(QStringLiteral("W4KZO"), password);
    QSignalSpy failed(&client, &QrzClient::signInFailed);
    client.signIn();
    QTRY_COMPARE_WITH_TIMEOUT(failed.count(), 1, 10000);
    QCOMPARE(requestLine,
             QByteArray("GET /xml/current/?username=W4KZO&password=a%2Bb%2541%26c%3D%20d"
                        "&agent=NereusSDR HTTP/1.1"));
    const QString shown = failed.first().at(0).toString();
    QCOMPARE(shown, QStringLiteral("QRZ answered with error 503. Try again later."));
    QVERIFY(!shown.contains(QStringLiteral("a+b")));
    QVERIFY(!shown.contains(QStringLiteral("password")));
    QCOMPARE(qrzNetworkErrorText(QNetworkReply::HostNotFoundError, 0),
             QStringLiteral("Could not reach QRZ. Check the internet connection."));
    QCOMPARE(qrzNetworkErrorText(QNetworkReply::OperationCanceledError, 0),
             QStringLiteral("QRZ did not answer in time."));
}

void TstQrzLookup::cut_off_replies_fail()
{
    Script script;
    script.loginBody = kCutLogin;
    QrzClient client;
    client.setTransportForTest(scripted(&script));
    client.setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    QSignalSpy in(&client, &QrzClient::signedIn);
    QSignalSpy inFailed(&client, &QrzClient::signInFailed);
    client.signIn();
    QCOMPARE(in.count(), 0);
    QCOMPARE(inFailed.count(), 1);
    QCOMPARE(inFailed.first().at(0).toString(), QStringLiteral("QRZ returned an unreadable reply."));

    Script cut;
    cut.lookupBody = kCutCall;
    QrzClient lookupClient;
    lookupClient.setTransportForTest(scripted(&cut));
    lookupClient.setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    QSignalSpy ready(&lookupClient, &QrzClient::lookupReady);
    QSignalSpy failed(&lookupClient, &QrzClient::lookupFailed);
    lookupClient.lookup(QStringLiteral("AA7BQ"));
    QCOMPARE(ready.count(), 0);
    QCOMPARE(failed.count(), 1);
    QCOMPARE(failed.first().at(0).toString(), QStringLiteral("QRZ returned an unreadable reply."));
    QCOMPARE(cut.logins, 1);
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
    auto* clear = applet.findChild<QPushButton*>(QStringLiteral("qrzClearButton"));
    QVERIFY(clear);
    clear->click();
    QVERIFY(!result->isVisible());
    QVERIFY(call->text().isEmpty());
    QCOMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzStatus"))->text(),
             QStringLiteral("Enter a callsign."));
    QVERIFY(!pass->isVisible());
    QCOMPARE(AppSettings::instance().value(QStringLiteral("Qrz/Username")).toString(), QStringLiteral("W4KZO"));
}

void TstQrzLookup::applet_shows_qrz_text_as_plain_text()
{
    // Whatever the call's owner typed on QRZ is shown as text, never markup.
    Script script;
    script.lookupBody = QByteArray(kCall)
                            .replace("<name_fmt>FRED \"The Boss\" LLOYD</name_fmt>",
                                     "<name_fmt>&lt;b&gt;FRED&lt;/b&gt;</name_fmt>")
                            .replace("<country>United States</country>",
                                     "<country>&lt;i&gt;Here&lt;/i&gt;</country>");
    QrzApplet applet(nullptr);
    applet.client()->setTransportForTest(scripted(&script));
    applet.setImageTransportForTest([](const QUrl&, const QrzApplet::ImageHandler&) {});
    applet.client()->setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    applet.lookup(QStringLiteral("AA7BQ"));
    auto* name = applet.findChild<QLabel*>(QStringLiteral("qrzName"));
    QVERIFY(name);
    QCOMPARE(name->text(), QStringLiteral("<b>FRED</b>"));
    QCOMPARE(name->textFormat(), Qt::PlainText);
    bool sawCountry = false;
    for (QLabel* label : applet.findChildren<QLabel*>(QStringLiteral("qrzDetail"))) {
        if (label->text() == QStringLiteral("<i>Here</i>")) {
            sawCountry = true;
            QCOMPARE(label->textFormat(), Qt::PlainText);
        }
    }
    QVERIFY(sawCountry);
}

void TstQrzLookup::applet_refuses_a_plain_http_photo()
{
    Script script;
    script.lookupBody = QByteArray(kCall).replace("https://files.qrz.com", "http://files.qrz.com");
    QrzApplet applet(nullptr);
    applet.client()->setTransportForTest(scripted(&script));
    int fetches = 0;
    applet.setImageTransportForTest([&fetches](const QUrl&, const QrzApplet::ImageHandler&) { ++fetches; });
    applet.client()->setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    applet.lookup(QStringLiteral("AA7BQ"));
    auto* name = applet.findChild<QLabel*>(QStringLiteral("qrzName"));
    QVERIFY(name);
    QCOMPARE(name->text(), QStringLiteral("FRED \"The Boss\" LLOYD"));
    QCOMPARE(fetches, 0);
    QVERIFY(!applet.photoVisibleForTest());
    QCOMPARE(applet.photoReasonForTest(), QStringLiteral("The photo could not be loaded."));
}

void TstQrzLookup::saved_login_waits_for_the_panel_to_show()
{
    AppSettings::instance().setValue(QStringLiteral("Qrz/RememberPassword"), QStringLiteral("True"));
    AppSettings::instance().setValue(QStringLiteral("Qrz/Username"), QStringLiteral("W4KZO"));
    AppSettings::instance().setValue(QStringLiteral("Qrz/Password"), QStringLiteral("secret"));
    Script script;
    QrzApplet applet(nullptr);
    applet.client()->setTransportForTest(scripted(&script));
    QCoreApplication::processEvents();
    QCOMPARE(script.logins, 0);
    applet.show();
    QTRY_COMPARE(script.logins, 1);
    QCOMPARE(script.lookups, 0);
    auto* signedIn = applet.findChild<QLabel*>(QStringLiteral("qrzSignedIn"));
    QVERIFY(signedIn);
    QTRY_COMPARE(signedIn->text(), QStringLiteral("Signed in as W4KZO"));
}

void TstQrzLookup::remember_password_off_by_default_saves_no_password()
{
    Script script;
    QrzApplet applet(nullptr);
    applet.client()->setTransportForTest(scripted(&script));
    auto* remember = applet.findChild<QCheckBox*>(QStringLiteral("qrzRememberPassword"));
    QVERIFY(remember);
    QVERIFY(!remember->isChecked());
    signInThroughForm(applet);
    QCOMPARE(script.logins, 1);
    AppSettings& settings = AppSettings::instance();
    QCOMPARE(settings.value(QStringLiteral("Qrz/Username")).toString(), QStringLiteral("W4KZO"));
    QVERIFY(!settings.contains(QStringLiteral("Qrz/Password")));
    // The password still works for this session.
    QVERIFY(applet.client()->hasCredentials());
}

void TstQrzLookup::remember_password_ticked_saves_it()
{
    Script script;
    QrzApplet applet(nullptr);
    applet.client()->setTransportForTest(scripted(&script));
    auto* remember = applet.findChild<QCheckBox*>(QStringLiteral("qrzRememberPassword"));
    QVERIFY(remember);
    remember->setChecked(true);
    QCOMPARE(AppSettings::instance().value(QStringLiteral("Qrz/RememberPassword")).toString(),
             QStringLiteral("True"));
    signInThroughForm(applet);
    QCOMPARE(AppSettings::instance().value(QStringLiteral("Qrz/Password")).toString(), QStringLiteral("secret"));

    // A new panel starts ticked and with the saved password.
    QrzApplet again(nullptr);
    auto* rememberAgain = again.findChild<QCheckBox*>(QStringLiteral("qrzRememberPassword"));
    QVERIFY(rememberAgain && rememberAgain->isChecked());
    QVERIFY(again.client()->hasCredentials());
}

void TstQrzLookup::remember_password_unticked_deletes_it()
{
    Script script;
    QrzApplet applet(nullptr);
    applet.client()->setTransportForTest(scripted(&script));
    auto* remember = applet.findChild<QCheckBox*>(QStringLiteral("qrzRememberPassword"));
    QVERIFY(remember);
    remember->setChecked(true);
    signInThroughForm(applet);
    QVERIFY(AppSettings::instance().contains(QStringLiteral("Qrz/Password")));
    remember->setChecked(false);
    QVERIFY(!AppSettings::instance().contains(QStringLiteral("Qrz/Password")));
    QCOMPARE(AppSettings::instance().value(QStringLiteral("Qrz/RememberPassword")).toString(),
             QStringLiteral("False"));
}

void TstQrzLookup::stay_logged_in_reopens_on_the_session_key()
{
    Script script;
    QrzApplet applet(nullptr);
    applet.client()->setTransportForTest(scripted(&script));
    auto* stay = applet.findChild<QCheckBox*>(QStringLiteral("qrzStayLoggedIn"));
    QVERIFY(stay);
    QVERIFY(!stay->isChecked());
    stay->setChecked(true);
    QCOMPARE(AppSettings::instance().value(QStringLiteral("Qrz/StayLoggedIn")).toString(),
             QStringLiteral("True"));
    signInThroughForm(applet);
    QCOMPARE(script.logins, 1);
    QVERIFY(!AppSettings::instance().contains(QStringLiteral("Qrz/Password")));
    QCOMPARE(AppSettings::instance().value(QStringLiteral("Qrz/SessionKey")).toString(),
             QStringLiteral("abc123session"));
    stay->setChecked(false);
    QVERIFY(!AppSettings::instance().contains(QStringLiteral("Qrz/SessionKey")));
    stay->setChecked(true);
    QCOMPARE(AppSettings::instance().value(QStringLiteral("Qrz/SessionKey")).toString(),
             QStringLiteral("abc123session"));

    Script next;
    QrzApplet again(nullptr);
    again.client()->setTransportForTest(scripted(&next));
    again.show();
    QCOMPARE(next.logins, 0);
    auto* signedIn = again.findChild<QLabel*>(QStringLiteral("qrzSignedIn"));
    QVERIFY(signedIn);
    QVERIFY(signedIn->isVisible());
    QCOMPARE(signedIn->text(), QStringLiteral("Signed in as W4KZO"));
    QVERIFY(!again.client()->hasCredentials());
    QVERIFY(again.client()->hasSession());
    again.lookup(QStringLiteral("AA7BQ"));
    QCOMPARE(next.logins, 0);
    QCOMPARE(next.lookups, 1);

    next.lookupBody = kTimeout;
    again.lookup(QStringLiteral("W1AW"));
    QCOMPARE(next.logins, 0);
    QCOMPARE(next.lookups, 2);
    QVERIFY(!AppSettings::instance().contains(QStringLiteral("Qrz/SessionKey")));
    auto* form = again.findChild<QWidget*>(QStringLiteral("qrzAccountForm"));
    auto* status = again.findChild<QLabel*>(QStringLiteral("qrzLoginStatus"));
    QVERIFY(form && form->isVisible());
    QVERIFY(status);
    QCOMPARE(status->text(), QStringLiteral("QRZ ended the session. Sign in again."));
}

void TstQrzLookup::quiet_lookup_expiry_does_not_hide_the_next_panel_failure()
{
    // A saved session key from an earlier run, no password.
    AppSettings::instance().setValue(QStringLiteral("Qrz/StayLoggedIn"), QStringLiteral("True"));
    AppSettings::instance().setValue(QStringLiteral("Qrz/Username"), QStringLiteral("W4KZO"));
    AppSettings::instance().setValue(QStringLiteral("Qrz/SessionKey"), QStringLiteral("abc123session"));
    Script script;
    QrzApplet applet(nullptr);
    applet.client()->setTransportForTest(scripted(&script));
    applet.show();
    QVERIFY(applet.client()->hasSession());
    QVERIFY(!applet.client()->hasCredentials());

    // The rotor's quiet lookup finds the key expired: the form comes up.
    script.lookupBody = kTimeout;
    int answers = 0;
    applet.client()->lookupQuietly(QStringLiteral("W1AW"), [&answers](bool found, const QrzRecord&) {
        QVERIFY(!found);
        ++answers;
    });
    QCOMPARE(answers, 1);
    QCOMPARE(script.logins, 0);
    auto* form = applet.findChild<QWidget*>(QStringLiteral("qrzAccountForm"));
    QVERIFY(form && form->isVisible());

    // The next panel lookup fails, and the panel says so.
    auto* pass = applet.findChild<QLineEdit*>(QStringLiteral("qrzPassword"));
    QVERIFY(pass);
    pass->setText(QStringLiteral("secret"));
    script.lookupBody = kMissing;
    applet.lookup(QStringLiteral("G1SRDD"));
    QCOMPARE(script.logins, 1);
    auto* status = applet.findChild<QLabel*>(QStringLiteral("qrzStatus"));
    QVERIFY(status);
    QCOMPARE(status->text(), QStringLiteral("Not found: g1srdd"));
}

void TstQrzLookup::record_without_image_asks_for_no_photo_and_says_why()
{
    int requests = 0;
    int photoRequests = 0;
    QByteArray body = kCall;
    body.replace("<image>https://files.qrz.com/q/aa7bq/aa7bq.jpg</image>", "");
    QrzApplet applet(nullptr);
    applet.client()->setTransportForTest([&](const QUrl& url, const QrzClient::ReplyHandler& deliver) {
        ++requests;
        const QUrlQuery query(url);
        deliver(query.hasQueryItem(QStringLiteral("username")) ? kLogin : body, QString{});
    });
    applet.setImageTransportForTest([&photoRequests](const QUrl&, const QrzApplet::ImageHandler&) {
        ++photoRequests;
    });
    applet.client()->setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    applet.lookup(QStringLiteral("AA7BQ"));
    QCoreApplication::processEvents();
    auto* name = applet.findChild<QLabel*>(QStringLiteral("qrzName"));
    QVERIFY(name);
    QCOMPARE(name->text(), QStringLiteral("FRED \"The Boss\" LLOYD"));
    // Login and lookup only: no photo request, no callsign page.
    QCOMPARE(requests, 2);
    QCOMPARE(photoRequests, 0);
    QVERIFY(!applet.photoVisibleForTest());
    QCOMPARE(applet.photoReasonForTest(), QStringLiteral("No photo on file at QRZ."));
    auto* open = applet.findChild<QPushButton*>(QStringLiteral("qrzOpenPage"));
    QVERIFY(open && open->isEnabled());

    // A non-subscriber record says the photo needs a subscription.
    QrzApplet partial(nullptr);
    Script script;
    script.lookupBody = kPartial;
    partial.client()->setTransportForTest(scripted(&script));
    partial.setImageTransportForTest([&photoRequests](const QUrl&, const QrzApplet::ImageHandler&) {
        ++photoRequests;
    });
    partial.client()->setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    partial.lookup(QStringLiteral("W1AW"));
    QCOMPARE(photoRequests, 0);
    QCOMPARE(partial.photoReasonForTest(),
             QStringLiteral("No photo: QRZ shares photos with XML subscribers only."));
}

void TstQrzLookup::lookup_routes_to_the_panel_only_with_credentials()
{
    QStringList panel;
    QList<QUrl> browser;
    const auto showPanel = [&panel](const QString& call) { panel.append(call); };
    const auto openUrl = [&browser](const QUrl& url) { browser.append(url); };

    // No login at all: the browser, at the same page as before the panel.
    QrzApplet applet(nullptr);
    QVERIFY(!applet.credentialsAvailable());
    routeQrzLookup(&applet, QStringLiteral("W1AW"), showPanel, openUrl);
    QVERIFY(panel.isEmpty());
    QCOMPARE(browser.size(), 1);
    QCOMPARE(browser.first(), QUrl(QStringLiteral("https://www.qrz.com/db/W1AW")));

    // No panel in this window: the browser too.
    routeQrzLookup(nullptr, QStringLiteral("W1AW"), showPanel, openUrl);
    QCOMPARE(browser.size(), 2);

    // A username alone is not enough.
    applet.client()->setCredentials(QStringLiteral("W4KZO"), QString{});
    routeQrzLookup(&applet, QStringLiteral("W1AW"), showPanel, openUrl);
    QCOMPARE(browser.size(), 3);
    QVERIFY(panel.isEmpty());

    // Entered this session: the panel.
    applet.client()->setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    routeQrzLookup(&applet, QStringLiteral("W1AW"), showPanel, openUrl);
    QCOMPARE(panel, QStringList{QStringLiteral("W1AW")});
    QCOMPARE(browser.size(), 3);

    // Saved (Remember password ticked): the panel.
    AppSettings::instance().setValue(QStringLiteral("Qrz/RememberPassword"), QStringLiteral("True"));
    AppSettings::instance().setValue(QStringLiteral("Qrz/Username"), QStringLiteral("W4KZO"));
    AppSettings::instance().setValue(QStringLiteral("Qrz/Password"), QStringLiteral("secret"));
    QrzApplet fresh(nullptr);
    fresh.client()->setCredentials(QString{}, QString{});
    QVERIFY(fresh.credentialsAvailable());
    routeQrzLookup(&fresh, QStringLiteral("K1ABC"), showPanel, openUrl);
    QCOMPARE(panel.size(), 2);
    QCOMPARE(panel.last(), QStringLiteral("K1ABC"));
    QCOMPARE(browser.size(), 3);
}

void TstQrzLookup::sign_in_form_opens_a_call_on_qrz_and_says_where_the_password_is_kept()
{
    QrzApplet applet(nullptr);
    applet.show();
    auto* pass = applet.findChild<QLineEdit*>(QStringLiteral("qrzPassword"));
    auto* call = applet.findChild<QLineEdit*>(QStringLiteral("qrzBrowserCall"));
    auto* open = applet.findChild<QPushButton*>(QStringLiteral("qrzBrowserOpenPage"));
    auto* note = applet.findChild<QLabel*>(QStringLiteral("qrzRememberNote"));
    auto* stayNote = applet.findChild<QLabel*>(QStringLiteral("qrzStayNote"));
    QVERIFY(pass && call && open && note && stayNote);
    QVERIFY(pass->isVisible());
    QVERIFY(call->isVisible());
    QVERIFY(open->isVisible());
    QVERIFY(!open->isEnabled());
    call->setText(QStringLiteral("w1aw"));
    QVERIFY(open->isEnabled());
    QVERIFY(note->isVisible());
    QCOMPARE(note->text(),
             QStringLiteral("Saved in NereusSDR's settings file on this computer, not encrypted."));
    QVERIFY(stayNote->isVisible());
    QCOMPARE(stayNote->text(),
             QStringLiteral("Saves session in NereusSDR's settings file on this computer until it expires, not encrypted."));
}

void TstQrzLookup::same_call_twice_asks_qrz_once()
{
    Script script;
    QrzClient client;
    client.setTransportForTest(scripted(&script));
    client.setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    QSignalSpy ready(&client, &QrzClient::lookupReady);
    client.lookup(QStringLiteral("aa7bq"));
    client.lookup(QStringLiteral(" AA7BQ "));
    QCOMPARE(ready.count(), 2);
    QCOMPARE(script.lookups, 1);
    QCOMPARE(ready.at(1).at(0).value<QrzRecord>().call, QStringLiteral("AA7BQ"));

    // "Not found" is not kept.
    Script missing;
    missing.lookupBody = kMissing;
    QrzClient other;
    other.setTransportForTest(scripted(&missing));
    other.setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    other.lookup(QStringLiteral("G1SRDD"));
    other.lookup(QStringLiteral("G1SRDD"));
    QCOMPARE(missing.lookups, 2);

    // Sign-out and a new username forget the records.
    client.clearCache();
    client.lookup(QStringLiteral("AA7BQ"));
    QCOMPARE(script.lookups, 2);
    client.setCredentials(QStringLiteral("K1ABC"), QStringLiteral("secret"));
    client.lookup(QStringLiteral("AA7BQ"));
    QCOMPARE(script.lookups, 3);
}

namespace {

class FakeRotor : public RotorCommandSink {
public:
    QList<double> targets;
    bool available = true;
    QString unavailableReason =
        QStringLiteral("This Core does not control a rotor. Updating the Core may help.");
    bool accept = true;
    QString refusal = QStringLiteral("The rotor is not connected.");

    bool rotorControlAvailable(QString* reason) const override
    {
        if (!available && reason != nullptr) { *reason = unavailableReason; }
        return available;
    }
    bool requestRotorTarget(double azimuthDeg, double, QString* reason) override
    {
        if (!accept) {
            if (reason != nullptr) { *reason = refusal; }
            return false;
        }
        targets.append(azimuthDeg);
        return true;
    }
    bool requestStopRotor(QString*) override { return true; }
    bool requestTurnRotorToCall(const QString&, bool, QString*) override { return true; }
    bool requestNudgeRotor(Nudge, bool, QString*) override { return true; }
    bool requestConfigureRotor(const Setup&, QString*) override { return true; }
    bool requestRotorPresets(const QString&, QString*) override { return true; }
    quint32 lastRotorCommandId() const override { return 0; }
};

const QString kGridKey = QStringLiteral("FreeDvReporter/GridSquare");

QString degreeSign()
{
    return QString(QChar(0x00B0));
}

} // namespace

void TstQrzLookup::beam_position_prefers_lat_lon_then_grid()
{
    const QrzReply reply = parseQrzXml(kCall);
    QCOMPARE(reply.callsign.lat, QStringLiteral("33.7"));
    QCOMPARE(reply.callsign.lon, QStringLiteral("-111.8"));

    const auto both = QrzBeam::position({reply.callsign.lat, reply.callsign.lon, reply.callsign.grid});
    QVERIFY(both.has_value());
    QCOMPARE(both->latitudeDeg, 33.7);
    QCOMPARE(both->longitudeDeg, -111.8);

    const GeoPosition jo65 = *GreatCircle::fromMaidenhead(QStringLiteral("JO65"));
    const QList<QrzLocation> gridOnly = {
        {QString{}, QString{}, QStringLiteral("JO65")},
        {QStringLiteral("55.5"), QString{}, QStringLiteral("JO65")},
        {QStringLiteral("north"), QStringLiteral("13"), QStringLiteral("JO65")},
        {QStringLiteral("95"), QStringLiteral("13"), QStringLiteral("JO65")},
        {QStringLiteral("55"), QStringLiteral("190"), QStringLiteral("JO65")},
        {QStringLiteral("0"), QStringLiteral("0"), QStringLiteral("JO65")},
    };
    for (const QrzLocation& location : gridOnly) {
        const auto at = QrzBeam::position(location);
        QVERIFY(at.has_value());
        QCOMPARE(at->latitudeDeg, jo65.latitudeDeg);
        QCOMPARE(at->longitudeDeg, jo65.longitudeDeg);
    }
    QVERIFY(!QrzBeam::position({}).has_value());
    QVERIFY(!QrzBeam::position({QString{}, QString{}, QStringLiteral("ZZ99")}).has_value());
}

void TstQrzLookup::beam_aim_fn31pr_to_jo65()
{
    const GeoPosition jo65 = *GreatCircle::fromMaidenhead(QStringLiteral("JO65"));
    const auto aim = QrzBeam::aim(QStringLiteral("FN31pr"), jo65);
    QVERIFY(aim.has_value());
    QCOMPARE(aim->shortPathDeg, *GreatCircle::bearingFromGrid(QStringLiteral("FN31pr"), jo65));
    QCOMPARE(aim->longPathDeg, GreatCircle::longPathBearingDeg(aim->shortPathDeg));
    // Worked separately on the same sphere: 43.905 degrees, 6064.2 km.
    QVERIFY(std::abs(aim->shortPathDeg - 43.905) < 0.001);
    QVERIFY(std::abs(aim->longPathDeg - 223.905) < 0.001);
    QVERIFY(std::abs(aim->distanceKm - 6064.2) < 0.1);
    QCOMPARE(QrzBeam::aimText(*aim, QLocale(QLocale::English, QLocale::UnitedStates)),
             QStringLiteral("Beam 44%1 (long path 224%1), 6,064 km (3,768 mi)").arg(degreeSign()));
    QVERIFY(!QrzBeam::aim(QString{}, jo65).has_value());
    QVERIFY(!QrzBeam::aim(QStringLiteral("FN3"), jo65).has_value());
}

void TstQrzLookup::beam_wait_takes_the_first_of_answer_and_timeout()
{
    QObject context;
    const GeoPosition jo65 = *GreatCircle::fromMaidenhead(QStringLiteral("JO65"));
    QList<std::optional<GeoPosition>> decided;
    const auto decide = [&decided](std::optional<GeoPosition> at) { decided.append(at); };
    QrzBeam::Answer pending;
    const QrzBeam::Lookup slow = [&pending](const QString&, const QrzBeam::Answer& answer) {
        pending = answer;
        return true;
    };

    // No lookup, or QRZ cannot be asked: none, at once.
    QrzBeam::awaitPosition(&context, QrzBeam::Lookup{}, QStringLiteral("OZ1ABC"), 30, decide);
    QrzBeam::awaitPosition(&context, [](const QString&, const QrzBeam::Answer&) { return false; },
                           QStringLiteral("OZ1ABC"), 30, decide);
    QCOMPARE(decided.size(), 2);
    QVERIFY(!decided.at(0).has_value());
    QVERIFY(!decided.at(1).has_value());

    // Answered at once.
    QrzBeam::awaitPosition(&context, [jo65](const QString&, const QrzBeam::Answer& answer) {
        answer(jo65);
        return true;
    }, QStringLiteral("OZ1ABC"), 30, decide);
    QCOMPARE(decided.size(), 3);
    QVERIFY(decided.at(2).has_value());

    // No answer: none after the wait, and the late answer is ignored.
    QrzBeam::awaitPosition(&context, slow, QStringLiteral("OZ1ABC"), 30, decide);
    QCOMPARE(decided.size(), 3);
    QTRY_COMPARE(decided.size(), 4);
    QVERIFY(!decided.at(3).has_value());
    pending(jo65);
    QCOMPARE(decided.size(), 4);

    // Answered inside the wait: the timer adds nothing after it.
    QrzBeam::awaitPosition(&context, slow, QStringLiteral("OZ1ABC"), 30, decide);
    pending(jo65);
    QCOMPARE(decided.size(), 5);
    QVERIFY(decided.at(4).has_value());
    QTest::qWait(60);
    QCOMPARE(decided.size(), 5);
}

void TstQrzLookup::quiet_lookup_shares_the_cache_and_sends_no_signal()
{
    Script script;
    QrzClient client;
    client.setTransportForTest(scripted(&script));
    QSignalSpy ready(&client, &QrzClient::lookupReady);
    QSignalSpy failed(&client, &QrzClient::lookupFailed);
    QList<std::pair<bool, QString>> answers;
    const auto done = [&answers](bool found, const QrzRecord& record) {
        answers.append({found, record.lat + QLatin1Char(',') + record.lon});
    };

    // No credentials: not found, nothing asked.
    client.lookupQuietly(QStringLiteral("aa7bq"), done);
    QCOMPARE(answers.size(), 1);
    QVERIFY(!answers.at(0).first);
    QCOMPARE(script.logins + script.lookups, 0);

    client.setCredentials(QStringLiteral("W4KZO"), QStringLiteral("secret"));
    client.lookupQuietly(QStringLiteral("aa7bq"), done);
    QCOMPARE(answers.size(), 2);
    QVERIFY(answers.at(1).first);
    QCOMPARE(answers.at(1).second, QStringLiteral("33.7,-111.8"));
    QCOMPARE(script.logins, 1);
    QCOMPARE(script.lookups, 1);
    QCOMPARE(ready.count(), 0);
    // The panel's lookup of the same call comes from memory, and so does
    // the next quiet one.
    client.lookup(QStringLiteral("AA7BQ"));
    QCOMPARE(script.lookups, 1);
    QCOMPARE(ready.count(), 1);
    client.lookupQuietly(QStringLiteral(" AA7BQ "), done);
    QCOMPARE(answers.size(), 3);
    QVERIFY(answers.at(2).first);
    QCOMPARE(script.lookups, 1);
    QCOMPARE(ready.count(), 1);

    // Not found: false, and no signal for the panel.
    script.lookupBody = kMissing;
    client.lookupQuietly(QStringLiteral("G1SRDD"), done);
    QCOMPARE(answers.size(), 4);
    QVERIFY(!answers.at(3).first);
    QCOMPARE(failed.count(), 0);
    QCOMPARE(ready.count(), 1);
}

void TstQrzLookup::card_shows_the_beam_and_turns_the_rotor()
{
    AppSettings::instance().setValue(kGridKey, QStringLiteral("FN31pr"));
    Script script;
    FakeRotor rotor;
    QrzApplet applet(nullptr);
    applet.setRotorCommandsForTest(&rotor);
    applet.client()->setTransportForTest(scripted(&script));
    applet.setImageTransportForTest([](const QUrl&, const QrzApplet::ImageHandler&) {});
    applet.show();
    signInThroughForm(applet);
    applet.lookup(QStringLiteral("aa7bq"));

    auto* beam = applet.findChild<QLabel*>(QStringLiteral("qrzBeam"));
    auto* turn = applet.findChild<QPushButton*>(QStringLiteral("qrzTurnBeam"));
    auto* status = applet.findChild<QLabel*>(QStringLiteral("qrzBeamStatus"));
    QVERIFY(beam && turn && status);
    // AA7BQ's lat/lon, not the centre of DM32af.
    const auto aim = QrzBeam::aim(QStringLiteral("FN31pr"), GeoPosition{33.7, -111.8});
    QVERIFY(aim.has_value());
    QVERIFY(beam->isVisible());
    QCOMPARE(beam->text(), QrzBeam::aimText(*aim));
    QVERIFY(beam->text().startsWith(QStringLiteral("Beam 268") + degreeSign()));
    QVERIFY(turn->isVisible());
    QVERIFY(turn->isEnabled());
    QVERIFY(turn->toolTip().isEmpty());

    turn->click();
    QCOMPARE(rotor.targets.size(), 1);
    QCOMPARE(rotor.targets.at(0), aim->shortPathDeg);
    QVERIFY(!status->isVisible());

    rotor.accept = false;
    turn->click();
    QVERIFY(status->isVisible());
    QCOMPARE(status->text(), rotor.refusal);
    rotor.accept = true;
    turn->click();
    QVERIFY(!status->isVisible());
    QCOMPARE(rotor.targets.size(), 2);
    AppSettings::instance().remove(kGridKey);
}

void TstQrzLookup::card_greys_turn_beam_with_the_reason()
{
    AppSettings::instance().setValue(kGridKey, QStringLiteral("FN31pr"));
    Script script;
    FakeRotor rotor;
    QrzApplet applet(nullptr);
    applet.setRotorCommandsForTest(&rotor);
    applet.client()->setTransportForTest(scripted(&script));
    applet.setImageTransportForTest([](const QUrl&, const QrzApplet::ImageHandler&) {});
    applet.show();
    signInThroughForm(applet);
    auto* beam = applet.findChild<QLabel*>(QStringLiteral("qrzBeam"));
    auto* turn = applet.findChild<QPushButton*>(QStringLiteral("qrzTurnBeam"));
    QVERIFY(beam && turn);

    // A record with no location.
    script.lookupBody = kPartial;
    applet.lookup(QStringLiteral("W1AW"));
    QVERIFY(turn->isVisible());
    QVERIFY(!turn->isEnabled());
    QCOMPARE(turn->toolTip(), QrzApplet::noLocationReason());
    QVERIFY(!beam->isVisible());

    // No grid square of ours.
    script.lookupBody = kCall;
    const QString userGrid = AppSettings::instance().value(QStringLiteral("User/GridSquare")).toString();
    AppSettings::instance().remove(QStringLiteral("User/GridSquare"));
    AppSettings::instance().remove(kGridKey);
    applet.lookup(QStringLiteral("AA7BQ"));
    QVERIFY(turn->isVisible());
    QVERIFY(!turn->isEnabled());
    QCOMPARE(turn->toolTip(), QrzApplet::noStationGridReason());
    QVERIFY(!beam->isVisible());

    // No rotor this window can turn.
    AppSettings::instance().setValue(kGridKey, QStringLiteral("FN31pr"));
    rotor.available = false;
    applet.lookup(QStringLiteral("AA7BQ"));
    QVERIFY(beam->isVisible());
    QVERIFY(!turn->isEnabled());
    QCOMPARE(turn->toolTip(), rotor.unavailableReason);
    applet.setRotorCommandsForTest(nullptr);
    QVERIFY(!turn->isEnabled());
    QCOMPARE(turn->toolTip(), QStringLiteral("No rotor is set up on this Core."));
    QVERIFY(rotor.targets.isEmpty());

    AppSettings::instance().remove(kGridKey);
    if (!userGrid.isEmpty()) {
        AppSettings::instance().setValue(QStringLiteral("User/GridSquare"), userGrid);
    }
}

namespace {

const QJsonObject kCoreSignedIn{{"ok", true}, {"signedIn", true}, {"canSignIn", true}, {"state", "ok"}, {"problem", ""}};
const QJsonObject kCoreWithout{{"ok", true}, {"signedIn", false}, {"canSignIn", true}, {"state", "off"}, {"problem", ""}};

QByteArray redPicture()
{
    QImage image(8, 8, QImage::Format_RGB32);
    image.fill(Qt::red);
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return png;
}

void saveSignIn()
{
    AppSettings::instance().setValue(QStringLiteral("Qrz/RememberPassword"), QStringLiteral("True"));
    AppSettings::instance().setValue(QStringLiteral("Qrz/Username"), QStringLiteral("W4KZO"));
    AppSettings::instance().setValue(QStringLiteral("Qrz/Password"), QStringLiteral("secret"));
}

} // namespace

void TstQrzLookup::lookups_go_through_a_core_that_is_signed_in()
{
    Script script;
    Test::FakeLogbookAccess core;
    core.answer = kCoreSignedIn;
    QrzApplet applet(nullptr);
    applet.client()->setTransportForTest(scripted(&script));
    applet.setLogbook(&core);
    applet.show();
    QVERIFY(applet.credentialsAvailable());
    QVERIFY(!applet.findChild<QWidget*>(QStringLiteral("qrzAccountForm"))->isVisible());
    QCOMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzSignedIn"))->text(),
             QStringLiteral("The Core is signed in to QRZ for every device."));
    QVERIFY(!applet.findChild<QPushButton*>(QStringLiteral("qrzSignOut"))->isEnabled());

    // The one answer has what both the record and the photo are read from.
    core.answer = QJsonObject{{"ok", true}, {"signedIn", true}, {"found", true}, {"problem", ""}, {"source", "qrz"},
                              {"photo", QString::fromLatin1(redPicture().toBase64())},
                              {"record", QJsonObject{{"call", "K1ABCD"}, {"name", "Invented Person"}, {"class", "E"},
                                                     {"grid", "FN31"}, {"lat", "41.5"}, {"lon", "-72.5"}, {"lotw", "yes"},
                                                     {"photoUrl", "https://photos.example/a.jpg"}}}};
    applet.lookup(QStringLiteral("k1abcd"));
    QCOMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzName"))->text(), QStringLiteral("Invented Person"));
    QStringList lines;
    for (QLabel* label : applet.findChildren<QLabel*>(QStringLiteral("qrzDetail"))) { lines << label->text(); }
    QVERIFY(lines.contains(QStringLiteral("Class Extra")));
    QVERIFY(lines.contains(QStringLiteral("LoTW yes")));
    QVERIFY(applet.photoVisibleForTest());
    QCOMPARE(core.asked.last(), (QJsonObject{{"type", "lookup"}, {"call", "K1ABCD"}, {"photo", true}}));

    // The rotor asks the same way.
    QString at;
    applet.lookupQuietly(QStringLiteral("K1ABCD"), [&at](bool found, const QrzRecord& record) {
        at = found ? record.lat + u',' + record.lon : QString();
    });
    QCOMPARE(at, QStringLiteral("41.5,-72.5"));

    // No photo is no error.
    core.answer.insert("photo", "");
    applet.lookup(QStringLiteral("K1ABCD"));
    QVERIFY(!applet.photoVisibleForTest());
    QVERIFY(applet.photoReasonForTest().isEmpty());

    core.answer = QJsonObject{{"ok", true}, {"signedIn", true}, {"found", false}, {"problem", ""}};
    applet.lookup(QStringLiteral("K1ABCE"));
    QCOMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzStatus"))->text(), QStringLiteral("Callsign not found."));
    QCOMPARE(script.logins + script.lookups, 0);
}

void TstQrzLookup::this_computer_looks_up_when_the_core_cannot()
{
    saveSignIn();
    Script script;
    Test::FakeLogbookAccess core;
    core.answer = kCoreWithout;
    QrzApplet applet(nullptr);
    applet.client()->setTransportForTest(scripted(&script));
    applet.setLogbook(&core);
    // The Core has no sign-in.
    applet.lookup(QStringLiteral("AA7BQ"));
    QCOMPARE(script.lookups, 1);
    for (const QJsonObject& request : core.asked) { QCOMPARE(request.value("do").toString(), QStringLiteral("state")); }
    // An older Core.
    core.setState(LogbookAccess::State::NeedsNewerCore, QStringLiteral("Update the Core."));
    const qsizetype asked = core.asked.size();
    applet.lookup(QStringLiteral("W1AW"));
    QCOMPARE(script.lookups, 2);
    QCOMPARE(core.asked.size(), asked);
    // One that is signed in and gets no answer from QRZ.
    core.answer = kCoreSignedIn;
    core.setState(LogbookAccess::State::Ready, {});
    core.answer = QJsonObject{{"ok", false}, {"signedIn", true}, {"found", false}, {"reason", "No answer."}};
    applet.lookup(QStringLiteral("K1ABCD"));
    QCOMPARE(core.asked.at(asked + 1).value("type").toString(), QStringLiteral("lookup"));
    QCOMPARE(script.lookups, 3);
    QCOMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzName"))->text(), QStringLiteral("FRED \"The Boss\" LLOYD"));
}

void TstQrzLookup::a_refused_core_password_brings_the_form_back()
{
    Test::FakeLogbookAccess core;
    core.answer = kCoreSignedIn;
    QrzApplet applet(nullptr);
    applet.setLogbook(&core);
    applet.show();
    core.answer = QJsonObject{{"ok", false}, {"signedIn", true}, {"state", "broken"}, {"reason", "Sign in again."},
                              {"problem", "Sign in again."}};
    applet.lookup(QStringLiteral("K1ABCD"));
    QVERIFY(applet.findChild<QWidget*>(QStringLiteral("qrzAccountForm"))->isVisible());
    QCOMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzLoginStatus"))->text(), QStringLiteral("Sign in again."));
}

void TstQrzLookup::a_saved_sign_in_is_offered_to_the_core_once()
{
    const auto signInsSent = [](const Test::FakeLogbookAccess& core) {
        return std::count_if(core.asked.cbegin(), core.asked.cend(), [](const QJsonObject& request) {
            return request.value("do").toString() == QLatin1String("signIn");
        });
    };
    Test::FakeLogbookAccess core;
    core.answer = kCoreWithout;
    Script script;
    const auto open = [&](QrzApplet& applet) {
        applet.client()->setTransportForTest(scripted(&script));
        applet.setLogbook(&core);
        applet.show();
        QTRY_COMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzSignedIn"))->text(), QStringLiteral("Signed in as W4KZO"));
    };
    const auto offer = [](QrzApplet& applet) { return applet.findChild<QWidget*>(QStringLiteral("qrzCoreOffer")); };
    const auto press = [](QrzApplet& applet, const char* name) {
        applet.findChild<QPushButton*>(QString::fromLatin1(name))->click();
    };
    {
        // Nothing is saved here, so there is nothing to offer.
        QrzApplet applet(nullptr);
        applet.client()->setTransportForTest(scripted(&script));
        applet.setLogbook(&core);
        signInThroughForm(applet);
        QVERIFY(offer(applet)->isHidden());
    }
    saveSignIn();
    {
        QrzApplet applet(nullptr);
        open(applet);
        QVERIFY(offer(applet)->isVisible());
        QCOMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzCoreOfferText"))->text(),
                 QStringLiteral("Use this sign-in on the Core for every device?"));
        QCOMPARE(signInsSent(core), 0);
        // The Core could not. The offer stays, with the reason.
        core.answer = QJsonObject{{"ok", false}, {"reason", "Not kept."}};
        press(applet, "qrzCoreOfferUse");
        QCOMPARE(signInsSent(core), 1);
        QVERIFY(offer(applet)->isVisible());
        QCOMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzCoreOfferText"))->text(), QStringLiteral("Not kept."));
        core.answer = kCoreSignedIn;
        press(applet, "qrzCoreOfferUse");
        QCOMPARE(core.asked.last(), (QJsonObject{{"type", "service"}, {"service", "qrz"}, {"do", "signIn"},
                                                 {"user", "W4KZO"}, {"password", "secret"}}));
        QVERIFY(!offer(applet)->isVisible());
        // The Core keeps it now, so nothing readable is left here.
        QVERIFY(!applet.findChild<QPushButton*>(QStringLiteral("qrzSignOut"))->isEnabled());
        QVERIFY(!AppSettings::instance().contains(QStringLiteral("Qrz/Password")));
        QVERIFY(!AppSettings::instance().contains(QStringLiteral("Qrz/SessionKey")));
    }
    saveSignIn();
    AppSettings::instance().remove(QStringLiteral("Qrz/CoreOfferAnswered"));
    core.answer = kCoreWithout;
    {
        QrzApplet applet(nullptr);
        open(applet);
        QVERIFY(offer(applet)->isVisible());
        press(applet, "qrzCoreOfferNotNow");
        QVERIFY(!offer(applet)->isVisible());
    }
    QrzApplet later(nullptr);
    open(later);
    QVERIFY(!offer(later)->isVisible());
    QCOMPARE(signInsSent(core), 2);
}

namespace {
// Of the named widgets, those that can be seen.
QStringList seen(const QrzApplet& applet, const QStringList& names)
{
    QStringList out;
    for (const QString& name : names) {
        const auto* const widget = applet.findChild<QWidget*>(name);
        if (!widget) { return {QStringLiteral("no ") + name}; }
        if (widget->isVisible()) { out << name; }
    }
    return out;
}
const QStringList kBox{"qrzCall", "qrzLookupButton", "qrzClearButton"};
QString statusOf(const QrzApplet& applet) { return applet.findChild<QLabel*>(QStringLiteral("qrzStatus"))->text(); }
} // namespace

void TstQrzLookup::beside_the_qso_log_it_is_only_the_card()
{
    Test::FakeLogbookAccess core;
    core.answer = kCoreSignedIn;
    ContactInProgress contact;
    contact.setLogbook(&core);
    QrzApplet applet(nullptr);
    applet.setLogbook(&core);
    applet.setContact(&contact);
    applet.show();
    applet.activateWindow();
    const QJsonObject record{{"call", "K1ABCD"}, {"name", "Invented Person"}, {"grid", "FN31"}};
    contact.setCall(QStringLiteral("K1ABCD"));
    contact.answerLookup(QStringLiteral("K1ABCD"), true, record, {});
    QCOMPARE(seen(applet, kBox), kBox);
    applet.findChild<QLineEdit*>(QStringLiteral("qrzCall"))->setFocus();

    applet.setCardOnly(true);
    QCOMPARE(seen(applet, kBox + QStringList{"qrzSignedIn", "qrzSignOut", "qrzSetupChange"}), QStringList());
    const QStringList card{"qrzName", "qrzDetails", "qrzTurnBeam", "qrzOpenPage"};
    const QStringList line{"qrzStatus"}; // The QSO Log has the callsign, so not above a card.
    QCOMPARE(seen(applet, card + line), card);
    QVERIFY(applet.findChild<QPushButton*>(QStringLiteral("qrzOpenPage"))->isEnabled());
    // Nothing got the focus of the box, least of all Turn beam.
    QVERIFY(!applet.focusWidget() || !applet.focusWidget()->hasFocus());

    contact.clear();
    QCOMPARE(statusOf(applet), QStringLiteral("Enter a callsign in the QSO Log."));
    applet.resize(400, 600);
    const auto* const status = applet.findChild<QLabel*>(QStringLiteral("qrzStatus"));
    const auto top = [&applet, status] { return status->mapTo(&applet, QPoint()).y(); };
    QTRY_COMPARE(top(), 4); // The panel's margin.
    applet.setCardOnly(false);
    QTRY_VERIFY(top() > 200);
    QCOMPARE(statusOf(applet), QStringLiteral("Enter a callsign."));
    applet.setCardOnly(true);
    QCOMPARE(statusOf(applet), QStringLiteral("Enter a callsign in the QSO Log."));

    // The other words are the same as with the box.
    core.holds = true;
    contact.setCall(QStringLiteral("K1ABCE"));
    contact.lookUpNow();
    QCOMPARE(statusOf(applet), QStringLiteral("Looking up K1ABCE..."));
    QCOMPARE(seen(applet, card + line), line);
    contact.answerLookup(QStringLiteral("K1ABCE"), false, {}, {});
    QCOMPARE(statusOf(applet), QStringLiteral("Callsign not found."));
    QCOMPARE(seen(applet, line), line);
    contact.setCall(QStringLiteral("K1ABCF"));
    contact.lookUpNow();
    contact.answerLookup(QStringLiteral("K1ABCF"), false, {}, QStringLiteral("No answer."));
    QCOMPARE(statusOf(applet), QStringLiteral("No answer."));
    QCOMPARE(seen(applet, line), line);
    // With a notice the line stays.
    contact.setCall(QStringLiteral("K1ABCD"));
    contact.answerLookup(QStringLiteral("K1ABCD"), true, record, QStringLiteral("A notice."));
    QCOMPARE(seen(applet, line + card), line + card);
    QCOMPARE(statusOf(applet), QStringLiteral("K1ABCD"));
    contact.clear();
    core.holds = false;

    // Lookup on QRZ from a spot.
    core.answer = QJsonObject{{"ok", true}, {"signedIn", true}, {"found", true}, {"problem", ""}, {"record", record}};
    applet.lookup(QStringLiteral("k1abcd"));
    QCOMPARE(contact.call(), QStringLiteral("K1ABCD"));
    QCOMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzName"))->text(), QStringLiteral("Invented Person"));
    QCOMPARE(seen(applet, card + line), card);
    // The rotor's own.
    bool found = false;
    applet.lookupQuietly(QStringLiteral("K1ABCG"), [&found](bool is, const QrzRecord&) { found = is; });
    QVERIFY(found);
    QCOMPARE(contact.call(), QStringLiteral("K1ABCD"));

    applet.setCardOnly(false);
    QCOMPARE(seen(applet, kBox + card + line), kBox + card + line);
    QCOMPARE(applet.findChild<QLineEdit*>(QStringLiteral("qrzCall"))->text(), QStringLiteral("K1ABCD"));
    QCOMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzSignedIn"))->text(),
             QStringLiteral("The Core is signed in to QRZ for every device."));
}

void TstQrzLookup::beside_the_qso_log_it_is_smaller()
{
    Test::FakeLogbookAccess core;
    core.answer = kCoreSignedIn;
    ContactInProgress contact;
    contact.setLogbook(&core);
    QrzApplet applet(nullptr);
    applet.setLogbook(&core);
    applet.setContact(&contact);
    applet.show();
    const auto look = [&applet] {
        QStringList out;
        for (const QWidget* const part : applet.findChildren<QWidget*>()) { out << part->objectName() + part->styleSheet(); }
        return out;
    };
    const auto px = [&applet](const char* name) {
        auto* const part = applet.findChild<QWidget*>(QString::fromLatin1(name));
        part->ensurePolished();
        return part->font().pixelSize();
    };
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    QImage picture(400, 300, QImage::Format_RGB32);
    picture.fill(Qt::red);
    QVERIFY(picture.save(&buffer, "PNG"));
    applet.setImageTransportForTest([&png](const QUrl&, const QrzApplet::ImageHandler& deliver) { deliver(png, {}); });
    const auto answer = [&contact](const char* call, const char* photo) {
        const QString asked = QString::fromLatin1(call);
        contact.setCall(asked);
        contact.answerLookup(asked, true, {{"call", asked}, {"name", "Invented Person"}, {"mailQsl", "no"}, {"lotw", "yes"}, {"photoUrl", photo}}, {});
    };
    answer("K1ABCD", "https://example.invalid/a.png");
    contact.setPhoto(QStringLiteral("K1ABCD"), png);
    const auto* const photo = applet.findChild<QLabel*>(QStringLiteral("qrzPhoto"));
    QCOMPARE(photo->size(), QSize(220, 165));
    const auto flags = [&applet] { return applet.findChildren<QLabel*>(QStringLiteral("qrzDetail")).constLast()->text(); };
    const QStringList large = look();
    QCOMPARE(flags(), QStringLiteral("Paper QSL no    LoTW yes"));
    QCOMPARE(px("qrzName"), 22);
    QCOMPARE(px("qrzDetail"), 17);

    applet.setCardOnly(true);
    QCOMPARE(flags(), QStringLiteral("Paper QSL no    LoTW yes").replace(QRegularExpression("(?<=\\w) (?=\\w)"), QString(QChar::Nbsp)));
    QCOMPARE(px("qrzName"), 12);
    for (const char* name : {"qrzDetail", "qrzStatus", "qrzLoginStatus", "qrzRememberPassword", "qrzRememberNote"}) {
        QCOMPARE(px(name), 11);
    }
    QCOMPARE(px("qrzUsername"), 12); // As the fields of the QSO Log.
    QVERIFY(applet.photoVisibleForTest());
    QCOMPARE(photo->size(), QSize(114, 86));
    // What comes later too.
    answer("K1ABCE", "");
    QCOMPARE(px("qrzDetail"), 11);
    QCOMPARE(photo->width(), 110); // The words in its place.
    answer("K1ABCD", "https://example.invalid/a.png");
    contact.setPhoto(QStringLiteral("K1ABCD"), png);
    QCOMPARE(photo->size(), QSize(114, 86));

    applet.setCardOnly(false);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); // The lines of before.
    QStringList now = look();
    QStringList before = large;
    now.sort();
    before.sort();
    QCOMPARE(now, before);
    QCOMPARE(flags(), QStringLiteral("Paper QSL no    LoTW yes"));
    QCOMPARE(px("qrzName"), 22);
    QCOMPARE(px("qrzDetail"), 17);
    QCOMPARE(photo->size(), QSize(220, 165));
}

void TstQrzLookup::beside_the_qso_log_the_core_sign_in_opens_setup()
{
    Test::FakeLogbookAccess core;
    core.answer = kCoreWithout;
    QrzApplet applet(nullptr);
    applet.setLogbook(&core);
    applet.show();
    const QStringList own{"qrzUsername", "qrzPassword", "qrzSignIn", "qrzBrowserCall", "qrzBrowserOpenPage"};
    applet.setCardOnly(true);
    QCOMPARE(seen(applet, kBox + own), QStringList());
    QCOMPARE(seen(applet, {"qrzSetUp", "qrzLoginStatus"}), (QStringList{"qrzSetUp", "qrzLoginStatus"}));
    QSignalSpy setup(&applet, &QrzApplet::setupWanted);
    applet.findChild<QPushButton*>(QStringLiteral("qrzSetUp"))->click();
    QCOMPARE(setup.count(), 1);
    QCOMPARE(seen(applet, own), QStringList());
    applet.setCardOnly(false);
    QCOMPARE(seen(applet, own), (QStringList{"qrzBrowserCall", "qrzBrowserOpenPage"}));

    // Signed in there, the station of the entry follows by itself.
    applet.setCardOnly(true);
    ContactInProgress contact;
    contact.setLogbook(&core);
    applet.setContact(&contact);
    contact.setCall(QStringLiteral("K1ABCD"));
    contact.answerLookup(QStringLiteral("K1ABCD"), false, {}, QStringLiteral("QRZ is not set up."));
    QCOMPARE(seen(applet, {"qrzSetUp", "qrzStatus"}), QStringList{"qrzSetUp"});
    core.answer = kCoreSignedIn;
    core.answer.insert("found", true);
    core.answer.insert("record", QJsonObject{{"call", "K1ABCD"}, {"name", "Invented Person"}});
    core.setState(LogbookAccess::State::Ready, {});
    QCOMPARE(seen(applet, {"qrzSetUp", "qrzStatus", "qrzName"}), QStringList{"qrzName"});
    QCOMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzName"))->text(), QStringLiteral("Invented Person"));
}

void TstQrzLookup::beside_the_qso_log_this_computer_signs_in_and_out()
{
    Script script;
    QrzApplet applet(nullptr); // No Core that keeps a sign-in.
    applet.client()->setTransportForTest(scripted(&script));
    applet.show();
    applet.setCardOnly(true);
    const QStringList own{"qrzUsername", "qrzPassword", "qrzSignIn"};
    auto* const open = applet.findChild<QPushButton*>(QStringLiteral("qrzSetUp"));
    QVERIFY(open->isVisible());
    QVERIFY(open->toolTip().isEmpty()); // It does not open Setup here.
    QCOMPARE(seen(applet, own + QStringList{"qrzBrowserCall"}), QStringList());
    QSignalSpy setup(&applet, &QrzApplet::setupWanted);
    ContactInProgress contact;
    applet.setContact(&contact);
    contact.setCall(QStringLiteral("AA7BQ"));
    contact.answerLookup(QStringLiteral("AA7BQ"), false, {}, QStringLiteral("QRZ is not set up."));
    open->click();
    QCOMPARE(setup.count(), 0);
    QCOMPARE(seen(applet, own), own);
    signInThroughForm(applet);
    QCOMPARE(script.lookups, 1);
    QCOMPARE(statusOf(applet), QStringLiteral("AA7BQ"));
    QVERIFY(applet.findChild<QWidget*>(QStringLiteral("qrzName"))->isVisible());
    contact.clear();
    QCOMPARE(seen(applet, own + QStringList{"qrzSetUp"}), QStringList());
    QCOMPARE(statusOf(applet), QStringLiteral("Enter a callsign in the QSO Log."));
    QCOMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzSignedIn"))->text(), QStringLiteral("Signed in as W4KZO"));
    auto* const out = applet.findChild<QPushButton*>(QStringLiteral("qrzSignOut"));
    QVERIFY(out->isVisible() && out->isEnabled());

    // Also while the Core is signed in too.
    Test::FakeLogbookAccess core;
    core.answer = kCoreSignedIn;
    applet.setLogbook(&core);
    QCOMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzSignedIn"))->text(), QStringLiteral("Signed in as W4KZO"));
    QVERIFY(out->isVisible() && out->isEnabled());
    applet.setCardOnly(false);
    QCOMPARE(applet.findChild<QLabel*>(QStringLiteral("qrzSignedIn"))->text(),
             QStringLiteral("The Core is signed in to QRZ for every device. This computer is signed in as W4KZO too."));
    applet.setCardOnly(true);
    applet.setLogbook(nullptr);

    out->click();
    QVERIFY(!applet.credentialsAvailable());
    QCOMPARE(seen(applet, own + QStringList{"qrzSignOut"}), QStringList());
    QVERIFY(open->isVisible());
}

QTEST_MAIN(TstQrzLookup)
#include "tst_qrz_lookup.moc"
