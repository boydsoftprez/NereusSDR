// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/applets/QrzApplet.cpp  (NereusSDR)
// =================================================================
//
// Modification history (NereusSDR):
//   2026-12-27 - While the QSO Log is showing, the panel is only the
//                 station's card: the callsign is typed there. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-23 - Signing in leads to Setup when the Core can keep the
//                 sign-in, and what the Core's log says of QRZ shows at once.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-22 - When the Core is signed in to QRZ, lookups and photos come
//                 from it, and this computer's own sign-in is used when it
//                 has no answer. A line with two buttons offers a saved
//                 sign-in to a Core without one, until it is answered.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-01 - Review fix: an expired session found by the rotor's quiet
//                 lookup no longer swallows the next panel lookup failure;
//                 only a panel lookup in flight expects the failure that
//                 follows sessionExpired. J.J. Boyd (KG4VCF), AI-assisted
//                 via Claude Code / Opus 5.5.
//   2026-12-01 - Stay logged in saves the QRZ session key, not the
//                 password, and the next launch opens signed in until QRZ
//                 ends the session. Brian Sutton (W4KZO), AI-assisted via
//                 xAI Grok.
//   2026-11-30 - Clear on the lookup form drops the last result and
//                 returns to the centered empty form. Brian Sutton
//                 (W4KZO), AI-assisted via xAI Grok.
//   2026-11-30 - QRZ position steers the rotor: under the card, "Beam 47°
//                 (long path 227°), 7,420 km (4,610 mi)" from the station's
//                 grid square to the QRZ location (lat/lon, else the grid),
//                 and Turn beam to the short path, greyed with the reason
//                 when there is no rotor, no grid square or no location.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code
//                 (Opus 5.5).
//   2026-11-30 - JJ's shape change (review I4, I5): the public callsign
//                 page is no longer downloaded or read, and no request
//                 poses as a browser. The photo comes only from the XML
//                 image, https, with the NereusSDR agent; without one the
//                 photo area says why. Lookup on QRZ opens the browser
//                 when no username and password are at hand
//                 (routeQrzLookup). The sign-in form has its own Open on
//                 QRZ.com. A line under Remember password says where it is
//                 kept. Sign-out clears the client's lookup cache.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code
//                 (Opus 5.5).
//   2026-11-30 - Remember password check box on the sign-in form, off by
//                 default (JJ's decision on review I2). Qrz/Password is
//                 kept only while it is ticked; unticking removes it at
//                 once; otherwise the password stays in memory for the
//                 session. Qrz/RememberPassword holds the box ("True" /
//                 "False"). J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code (Opus 5.5).
//   2026-11-30 - Review fixes: settings keys Qrz/Username and
//                 Qrz/Password; QRZ text shows as plain text, never as
//                 markup; the photo and page downloads stop past their
//                 size cap and need https; the saved login signs in when
//                 the panel is first shown or the first lookup runs, not
//                 at launch; the panel asks its container for the leftover
//                 height (containerStackFill) instead of changing the
//                 container's layout; old detail lines are deleted later,
//                 not with a raw delete. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code (Opus 5.5).
//   2026-11-30 - Sign-in and the lookup form use the panel fill and
//                 border. Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-11-30 - Larger card type. The email address opens the mail app.
//                 Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-11-30 - The right-hand photo is back to 220 by 180.
//                 Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-11-30 - The photo sits on the right of the details, and the
//                 other-calls line is gone. Brian Sutton (W4KZO),
//                 AI-assisted via xAI Grok.
//   2026-11-30 - The card drops latitude, county, license dates, zones,
//                 DXCC, and time zone, and the remaining lines are larger.
//                 Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-11-30 - Signed-in state hides the account fields. The lookup
//                 photo is fetched with a browser referer. Brian Sutton
//                 (W4KZO), AI-assisted via xAI Grok.
//   2026-11-30 - New. Brian Sutton (W4KZO), AI-assisted via xAI Grok.
// =================================================================

#include "QrzApplet.h"

#include "core/AppSettings.h"
#include "core/QrzBeam.h"
#include "core/SpotSourceHost.h"
#include "core/StationRotorController.h"
#include "core/qrz/QrzLookupService.h"
#include "gui/logbook/LogbookLook.h"
#include "models/RadioModel.h"
#include "models/RotorCommandSink.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LogbookAccess.h"

#include <QCheckBox>
#include <QJsonArray>
#include <QDesktopServices>
#include <QEvent>
#include <QFrame>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPixmap>
#include <QPushButton>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <memory>

namespace NereusSDR {

namespace {

constexpr char kEditStyle[] =
    "QLineEdit { background: #1a2a3a; border: 1px solid #304050; color: #c8d8e8;"
    " border-radius: 3px; padding: 4px 6px; font-size: 15px; }";
constexpr char kPanelStyle[] =
    "QFrame#qrzAccountForm, QFrame#qrzLookupForm {"
    " background: #172535; border: 1px solid #304050; border-radius: 6px; }";
constexpr char kButtonStyle[] =
    "QPushButton { background: #1a2a3a; border: 1px solid #205070; color: #c8d8e8;"
    " border-radius: 4px; padding: 4px 8px; font-size: 14px; }"
    "QPushButton:pressed { background: #0070c0; border-color: #0090e0; color: #ffffff; }"
    "QPushButton:disabled { background: #141c26; border-color: #253040; color: #506070; }";

constexpr char kUsernameKey[] = "Qrz/Username";
constexpr char kPasswordKey[] = "Qrz/Password";
constexpr char kRememberKey[] = "Qrz/RememberPassword";
constexpr char kStayKey[] = "Qrz/StayLoggedIn";
constexpr char kSessionKey[] = "Qrz/SessionKey";
// "True" once the operator has answered the offer to use the sign-in on the Core.
constexpr char kOfferAnsweredKey[] = "Qrz/CoreOfferAnswered";
constexpr int kTransferTimeoutMs = 15000;
// Largest photo taken.
constexpr qint64 kMaxImageBytes = 2 * 1024 * 1024;
constexpr char kFlagGap[] = "    "; // Between eQSL, Paper QSL and LoTW.
constexpr char kStyleProperty[] = "qrzStyle";
constexpr int kFormMargin = 12;
constexpr int kPhotoWidth = 220;
constexpr int kPhotoHeight = 180;

QrzRecord recordFrom(const QJsonObject& json)
{
    const auto text = [&json](const char* name) { return json.value(QLatin1StringView(name)).toString(); };
    QrzRecord record;
    record.call = text("call");
    record.nameFmt = text("name");
    record.attn = text("attn");
    record.street = text("street");
    record.city = text("city");
    record.state = text("state");
    record.zip = text("zip");
    record.county = text("county");
    record.country = text("country");
    record.grid = text("grid");
    record.lat = text("lat");
    record.lon = text("lon");
    record.licenseClass = text("class");
    record.previousCall = text("previousCall");
    record.born = text("born");
    record.email = text("email");
    record.pageUrl = text("web");
    record.qslMgr = text("qslVia");
    record.lotw = text("lotw");
    record.eqsl = text("eqsl");
    record.paperQsl = text("mailQsl");
    record.imageUrl = text("photoUrl");
    return record;
}

// Stops a download once it passes its cap, so a large body is never read.
void capDownload(QNetworkReply* reply, qint64 maxBytes)
{
    QObject::connect(reply, &QNetworkReply::downloadProgress, reply,
                     [reply, maxBytes](qint64 received, qint64 total) {
        if (received > maxBytes || total > maxBytes) {
            reply->abort();
        }
    });
}

QString displayName(const QrzRecord& record)
{
    if (!record.nameFmt.isEmpty()) {
        return record.nameFmt;
    }
    const QString both = QStringLiteral("%1 %2").arg(record.fname, record.name).simplified();
    if (!both.isEmpty()) {
        return both;
    }
    return record.nickname;
}

QString qthLine(const QrzRecord& record)
{
    QString city = record.city;
    if (!record.state.isEmpty()) {
        city = city.isEmpty() ? record.state : city + QStringLiteral(", ") + record.state;
    }
    if (!record.zip.isEmpty()) {
        city = city.isEmpty() ? record.zip : city + QLatin1Char(' ') + record.zip;
    }
    return city;
}

QString licenseName(const QString& code)
{
    const QString trimmed = code.trimmed();
    const QString letter = trimmed.toUpper();
    if (letter == QLatin1String("E")) { return QStringLiteral("Extra"); }
    if (letter == QLatin1String("A")) { return QStringLiteral("Advanced"); }
    if (letter == QLatin1String("G")) { return QStringLiteral("General"); }
    if (letter == QLatin1String("T")) { return QStringLiteral("Technician"); }
    if (letter == QLatin1String("N")) { return QStringLiteral("Novice"); }
    return trimmed;
}

QString yesNo(const QString& value)
{
    const QString flag = value.trimmed().toLower();
    if (flag == QLatin1String("1") || flag == QLatin1String("y") || flag == QLatin1String("yes")) {
        return QStringLiteral("yes");
    }
    if (flag == QLatin1String("0") || flag == QLatin1String("n") || flag == QLatin1String("no")) {
        return QStringLiteral("no");
    }
    return {};
}

} // namespace

QrzApplet::QrzApplet(RadioModel* model, QWidget* parent)
    : AppletWidget(model, parent)
    , m_client(new QrzClient(this))
    , m_network(new QNetworkAccessManager(this))
    , m_rotorCommands(model)
{
    // The container gives this panel the leftover height. placeFields()
    // centers the sign-in in it, or puts a finished lookup at the top.
    setProperty("containerStackFill", true);
    buildUi();
    connect(m_client, &QrzClient::signedIn, this, [this]() { showSignedIn(); });
    connect(m_client, &QrzClient::sessionExpired, this, [this]() {
        // Only the panel's own lookup is followed by lookupFailed; the
        // rotor's quiet lookup sends sessionExpired alone.
        m_sessionJustExpired = m_panelLookupPending;
        m_awaitingSignIn = false;
        clearSavedSession();
        showAccountForm();
        m_loginStatus->setText(tr("QRZ ended the session. Sign in again."));
        dress(m_loginStatus, QStringLiteral(
            "QLabel { color: #e07070; font-size: 15px; background: transparent; }"));
    });
    connect(m_client, &QrzClient::signInFailed, this, [this](const QString& error) {
        m_awaitingSignIn = false;
        m_refusedHere = true;
        showAccountForm();
        m_loginStatus->setText(error);
        dress(m_loginStatus, QStringLiteral(
            "QLabel { color: #e07070; font-size: 15px; background: transparent; }"));
    });
    connect(m_client, &QrzClient::lookupReady, this, [this](const QrzRecord& record, const QString& notice) {
        m_panelLookupPending = false;
        m_sessionJustExpired = false;
        showSignedIn();
        // The operator has moved on to another callsign.
        if (m_contact && m_hereCall != m_contact->call()) { return; }
        showRecord(record, notice);
        if (m_contact) {
            const QScopedValueRollback<bool> answering(m_answering, true);
            QrzRecord known = record;
            if (known.call.isEmpty()) { known.call = m_hereCall; }
            m_contact->answerLookup(m_hereCall, true, QrzLookupService::jsonOf(known), notice);
            m_followed = followed();
        }
    });
    connect(m_client, &QrzClient::lookupFailed, this, [this](const QString& error) {
        m_panelLookupPending = false;
        if (m_contact) {
            const QScopedValueRollback<bool> answering(m_answering, true);
            m_contact->answerLookup(m_hereCall, false, {}, error);
            m_followed = followed();
        }
        if (m_sessionJustExpired) {
            m_sessionJustExpired = false;
            return;
        }
        const QString lower = error.toLower();
        if (lower.contains(QStringLiteral("password")) || lower.contains(QStringLiteral("username"))) {
            m_refusedHere = true; // Not tried again at every callsign.
            showAccountForm();
            showFailure(error);
            return;
        }
        if (m_contact && m_hereCall != m_contact->call()) { return; }
        if (lower.contains(QStringLiteral("subscription"))) {
            showSignedIn();
            m_lookupDone = true;
            m_resultPane->setVisible(true);
            clearDetails();
            setStatus(qrzNormalizeCall(m_call->text()), QStringLiteral("#c8d8e8"));
            m_notice->setText(error);
            m_notice->setVisible(true);
            placeFields();
            showPhotoReason(tr("No photo: QRZ shares photos with XML subscribers only."));
            return;
        }
        showFailure(error);
    });
    if (model != nullptr) {
        // A remote Core's link comes and goes, and with it the rotor.
        connect(model, &RadioModel::stationLinkStateChanged, this, [this]() { updateBeam(); });
    }
    loadAccount();
    if (model != nullptr) {
        setLogbook(model->logbook());
        setContact(model->contactInProgress());
    }
}

void QrzApplet::setLogbook(LogbookAccess* logbook)
{
    if (m_logbook) { disconnect(m_logbook, nullptr, this, nullptr); }
    m_logbook = logbook;
    if (logbook != nullptr) {
        connect(logbook, &LogbookAccess::stateChanged, this, &QrzApplet::refreshCore);
        connect(logbook, &LogbookAccess::documentChanged, this, [this] {
            QJsonObject told;
            for (const QJsonValue& one : m_logbook->document().value("services").toArray()) {
                if (one.toObject().value("id").toString() == QLatin1String("qrz")) { told = one.toObject(); }
            }
            if (told != std::exchange(m_coreTold, told)) { refreshCore(); }
        });
    }
    refreshCore();
}

void QrzApplet::setContact(ContactInProgress* contact)
{
    if (m_contact) {
        disconnect(m_contact, nullptr, this, nullptr);
        m_contact->setFallback({});
    }
    m_contact = contact;
    if (contact == nullptr) { return; }
    connect(contact, &ContactInProgress::changed, this, &QrzApplet::followContact);
    contact->setFallback([self = QPointer<QrzApplet>(this)](const QString& call, bool asked) {
        if (!self) { return false; }
        if (!asked && self->m_refusedHere) {
            self->m_contact->answerLookup(call, false, {}, tr("QRZ did not take the sign-in. Sign in again on the QRZ panel."));
            return true;
        }
        // The reason is then the Core's.
        if (!asked && !self->signedInHere()) { return false; }
        self->m_hereCall = call;
        self->lookupHere(call);
        return true;
    });
    followContact();
}

QString QrzApplet::followed() const
{
    return QStringLiteral("%1 %2 %3").arg(m_contact->call()).arg(static_cast<int>(m_contact->lookup())).arg(m_contact->isFromCore());
}

// Shows the station of the contact, wherever its callsign was typed.
void QrzApplet::followContact()
{
    if (!m_contact || m_answering) { return; }
    using Lookup = ContactInProgress::Lookup;
    const QString call = m_contact->call();
    if (m_call->text().trimmed().toUpper() != call) { m_call->setText(call); }
    if (m_browserCall->text().trimmed().toUpper() != call) { m_browserCall->setText(call); }
    showInLog();
    const Lookup state = m_contact->lookup();
    const QString now = followed();
    if (now != m_followed) {
        m_followed = now;
        ++m_generation; // A photo still on its way is of another station.
        if (state == Lookup::Found) {
            showRecord(recordFrom(m_contact->record()), m_contact->lookupProblem(), m_contact->isFromCore());
        } else if (state == Lookup::NotFound) {
            showFailure(tr("Callsign not found."));
        } else if (state == Lookup::Failed) {
            const QString reason = m_contact->lookupProblem();
            showFailure(reason.isEmpty() ? tr("The Core did not answer.") : reason);
            refreshCore();
        } else {
            m_lookupDone = false;
            m_resultPane->setVisible(false);
            clearDetails();
            if (call.isEmpty()) {
                showNoCallsign();
            } else {
                setStatus(state == Lookup::Waiting ? tr("Looking up %1...").arg(call) : call, QStringLiteral("#c8d8e8"));
            }
            placeFields();
        }
    }
    if (state == Lookup::Found && m_contact->isFromCore() && !photoVisibleForTest() && !m_contact->photo().isEmpty()) {
        applyImage(m_contact->photo(), m_generation);
    }
}

// What the log has of the station, also without a QRZ sign-in.
void QrzApplet::showInLog()
{
    QStringList lines;
    if (m_contact->lookup() != ContactInProgress::Lookup::Found) {
        QStringList known;
        for (const char* field : {"NAME", "QTH", "STATE", "GRIDSQUARE"}) {
            const QString text = m_contact->value(QString::fromLatin1(field)).trimmed();
            if (!text.isEmpty()) { known << text; }
        }
        if (!known.isEmpty()) { lines << known.join(QStringLiteral(", ")); }
    }
    const QString sentence = m_contact->sentence();
    if (!sentence.isEmpty()) { lines << sentence; }
    m_inLog->setText(lines.join(u'\n'));
    arrangeParts();
}

void QrzApplet::askCore(const QJsonObject& request, std::function<void(const QJsonObject&)> done)
{
    if (!m_logbook) {
        done({});
        return;
    }
    m_logbook->ask(request, [self = QPointer<QrzApplet>(this), done = std::move(done)](const QJsonObject& reply) {
        if (self) { done(reply); }
    });
}

// Whether the Core is signed in to QRZ. An older one never is.
void QrzApplet::refreshCore()
{
    if (!m_logbook || m_logbook->state() != LogbookAccess::State::Ready) {
        m_coreSignedIn = false;
        m_coreCanSignIn = false;
        m_coreProblem.clear();
        showCore();
        return;
    }
    askCore({{"type", "service"}, {"service", "qrz"}, {"do", "state"}}, [this](const QJsonObject& reply) {
        const bool was = m_coreSignedIn;
        m_coreSignedIn = reply.value("signedIn").toBool() && reply.value("state").toString() != QLatin1String("broken");
        m_coreProblem = reply.value("problem").toString();
        m_coreCanSignIn = reply.value("canSignIn").toBool();
        showCore();
        if (m_coreSignedIn && !was) { showContactAgain(); }
    });
}

void QrzApplet::showCore()
{
    if (m_coreSignedIn) {
        m_showsCore = true;
        // This computer needs no session of its own.
        m_signInWhenShown = false;
        m_awaitingSignIn = false;
        m_accountForm->setVisible(false);
        m_lookupPane->setVisible(true);
        m_signOut->setEnabled(signedInHere());
        placeFields();
    } else if (m_showsCore) {
        m_showsCore = false;
        m_signOut->setEnabled(true);
        if (signedInHere()) {
            m_signedIn->setText(tr("Signed in as %1").arg(m_client->username()));
        } else {
            showAccountForm();
            if (!m_coreProblem.isEmpty()) {
                m_loginStatus->setText(m_coreProblem);
                dress(m_loginStatus, QStringLiteral(
                    "QLabel { color: #e07070; font-size: 15px; background: transparent; }"));
            }
        }
    }
    arrangeParts();
}

// What can be seen besides the card.
void QrzApplet::arrangeParts()
{
    const bool asksSignIn = !m_accountForm->isHidden();
    for (QWidget* const part : std::initializer_list<QWidget*>{m_call, m_lookupButton, m_clearButton, m_browserCall, m_browserOpen}) {
        if (m_cardOnly) { part->clearFocus(); } // Or Turn beam is next to get it.
        part->setVisible(!m_cardOnly);
    }
    m_setUp->setVisible(m_coreCanSignIn || m_cardOnly);
    m_setUp->setToolTip(m_coreCanSignIn ? tr("Opens Setup. One sign-in then works for every device.") : QString());
    m_ownSignIn->setVisible(!m_coreCanSignIn && (!m_cardOnly || m_ownOpen));
    m_change->setVisible(m_coreCanSignIn && !m_cardOnly);
    if (m_coreSignedIn) {
        m_signedIn->setText(!signedInHere() ? tr("The Core is signed in to QRZ for every device.")
            : m_cardOnly ? tr("Signed in as %1").arg(m_client->username())
            : tr("The Core is signed in to QRZ for every device. This computer is signed in as %1 too.")
                  .arg(m_client->username()));
    }
    // Beside the QSO Log only for its Sign out. The Core's is in Setup.
    m_signedInRow->setVisible(!asksSignIn && (!m_cardOnly || signedInHere()));
    m_inLog->setVisible(!m_inLog->text().isEmpty() && !(m_cardOnly && asksSignIn));
    const AppSettings& settings = AppSettings::instance();
    const auto isTrue = [&settings](const char* name) {
        return settings.value(QString::fromLatin1(name)).toString() == QLatin1String("True");
    };
    m_offer->setVisible(!m_cardOnly && !m_coreSignedIn && m_coreCanSignIn && isTrue(kRememberKey) && !isTrue(kOfferAnsweredKey)
                        && !settings.value(QString::fromLatin1(kUsernameKey)).toString().trimmed().isEmpty()
                        && !settings.value(QString::fromLatin1(kPasswordKey)).toString().isEmpty());
}

void QrzApplet::setCardOnly(bool on)
{
    if (m_cardOnly == on) { return; }
    m_cardOnly = on;
    m_ownOpen = false;
    const QList<QWidget*> parts = findChildren<QWidget*>();
    for (QWidget* const part : parts) {
        const QVariant style = part->property(kStyleProperty);
        if (style.isValid()) { dress(part, style.toString()); }
    }
    sizePhoto();
    auto* const form = static_cast<QVBoxLayout*>(m_lookupForm->layout());
    const int margin = on ? 0 : kFormMargin;
    form->setContentsMargins(margin, margin, margin, margin);
    m_lookupForm->setStyleSheet(on ? QString() : QString::fromLatin1(kPanelStyle));
    // The sign-in goes below the card, also for the Tab key.
    if (on) {
        m_lookupPane->layout()->addWidget(m_signedInRow);
        setTabOrder(m_openPage, m_signOut);
    } else {
        form->insertWidget(0, m_signedInRow);
        // In pairs: the list form of setTabOrder() is not in Qt 6.4 (Ubuntu 24.04).
        setTabOrder(m_signOut, m_change);
        setTabOrder(m_change, m_offerUse);
        setTabOrder(m_offerUse, m_offerLater);
        setTabOrder(m_offerLater, m_call);
        setTabOrder(m_call, m_lookupButton);
        setTabOrder(m_lookupButton, m_clearButton);
        setTabOrder(m_clearButton, m_turnBeam);
        setTabOrder(m_turnBeam, m_openPage);
    }
    arrangeParts();
    if (m_call->text().trimmed().isEmpty() && m_resultPane->isHidden()) {
        m_lookupDone = false;
        showNoCallsign();
    }
    placeFields();
}

// Sets the look of a part with text. `style` is the one of the panel by itself;
// beside the QSO Log the text and the buttons are as large as those there.
void QrzApplet::dress(QWidget* part, const QString& style)
{
    part->setProperty(kStyleProperty, style);
    if (auto* const label = qobject_cast<QLabel*>(part); label && label->text().contains(QLatin1String(kFlagGap))) {
        // Beside the QSO Log no "yes" or "no" goes to the next line alone.
        static const QRegularExpression inside(QStringLiteral("(?<=\\S)[ \\x{A0}](?=\\S)"));
        label->setText(label->text().replace(inside, m_cardOnly ? QString(QChar::Nbsp) : QStringLiteral(" ")));
    }
    if (!m_cardOnly) {
        part->setStyleSheet(style);
    } else if (auto* const button = qobject_cast<QPushButton*>(part)) {
        LogbookLook::dressButton(button);
    } else if (auto* const field = qobject_cast<QLineEdit*>(part)) {
        LogbookLook::dressField(field);
    } else {
        // What the QSO Log's words are given, as all in a panel are.
        static const QRegularExpression size(QStringLiteral("font-size: \\d+px"));
        const int px = part == m_name ? kTextPx + LogbookLook::kNameStepPx : kTextPx;
        QString small = style;
        small.replace(size, QStringLiteral("font-size: %1px").arg(px));
        if (part == m_name) { small.replace(QLatin1String("font-weight: 600"), QLatin1String("font-weight: bold")); }
        part->setStyleSheet(small);
    }
}

void QrzApplet::showNoCallsign()
{
    setStatus(m_cardOnly ? tr("Enter a callsign in the QSO Log.") : tr("Enter a callsign."), QStringLiteral("#9ab0c0"));
}

// After a sign-in. There is no Lookup to press beside the QSO Log.
void QrzApplet::showContactAgain()
{
    if (!m_cardOnly || !m_contact || m_contact->call().isEmpty() || m_panelLookupPending) { return; }
    m_followed.clear();
    followContact();
    if (m_contact->lookup() == ContactInProgress::Lookup::Failed) { m_contact->lookUpNow(); }
}

void QrzApplet::offerToCore()
{
    m_offerUse->setEnabled(false);
    m_offerLater->setEnabled(false);
    const AppSettings& settings = AppSettings::instance();
    askCore({{"type", "service"}, {"service", "qrz"}, {"do", "signIn"},
             {"user", settings.value(QString::fromLatin1(kUsernameKey)).toString().trimmed()},
             {"password", settings.value(QString::fromLatin1(kPasswordKey)).toString()}},
            [this](const QJsonObject& reply) {
        m_offerUse->setEnabled(true);
        m_offerLater->setEnabled(true);
        if (!reply.value("ok").toBool()) {
            const QString reason = reply.value("reason").toString();
            m_offerText->setText(reason.isEmpty() ? tr("The Core did not answer.") : reason);
            return;
        }
        AppSettings& settings = AppSettings::instance();
        settings.setValue(QString::fromLatin1(kOfferAnsweredKey), QStringLiteral("True"));
        // The Core keeps it encrypted now, so the readable one here goes, and
        // nothing is left that would write it again.
        settings.remove(QString::fromLatin1(kPasswordKey));
        clearSavedSession();
        m_signInWhenShown = false;
        m_awaitingSignIn = false;
        m_password->clear();
        m_client->setCredentials(m_username->text().trimmed(), QString{});
        m_coreSignedIn = true;
        showCore();
    });
}

void QrzApplet::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    // The host prepends the title from appletTitle(). A second bar here
    // would stack two headers, as CatApplet avoids.

    auto* body = new QWidget(this);
    auto* vbox = new QVBoxLayout(body);
    vbox->setContentsMargins(6, 4, 6, 6);
    vbox->setSpacing(4);

    m_lookupPane = new QWidget(body);
    m_lookupPane->setObjectName(QStringLiteral("qrzLookupPane"));
    auto* lookupLayout = new QVBoxLayout(m_lookupPane);
    lookupLayout->setContentsMargins(0, 0, 0, 0);
    lookupLayout->setSpacing(8);
    m_lookupPane->setVisible(false);

    auto* lookupForm = new QFrame(m_lookupPane);
    m_lookupForm = lookupForm;
    lookupForm->setObjectName(QStringLiteral("qrzLookupForm"));
    lookupForm->setStyleSheet(QString::fromLatin1(kPanelStyle));
    auto* lookupFormLayout = new QVBoxLayout(lookupForm);
    lookupFormLayout->setContentsMargins(kFormMargin, kFormMargin, kFormMargin, kFormMargin);
    lookupFormLayout->setSpacing(8);

    m_signedInRow = new QWidget(lookupForm);
    m_signedInRow->setObjectName(QStringLiteral("qrzSignedInRow"));
    // A plain widget is given the panel's own dark background here, which shows
    // as a strip across the card.
    m_signedInRow->setStyleSheet(QStringLiteral("QWidget#qrzSignedInRow { background: transparent; }"));
    auto* signedInLayout = new QHBoxLayout(m_signedInRow);
    signedInLayout->setContentsMargins(0, 0, 0, 0);
    signedInLayout->setSpacing(4);
    m_signedIn = new QLabel(m_signedInRow);
    m_signedIn->setTextFormat(Qt::PlainText);
    m_signedIn->setObjectName(QStringLiteral("qrzSignedIn"));
    dress(m_signedIn, QStringLiteral(
        "QLabel { color: #c8d8e8; font-size: 15px; background: transparent; }"));
    signedInLayout->addWidget(m_signedIn, 1);
    m_signedIn->setWordWrap(true);
    auto* signOutButton = new QPushButton(tr("Sign out"), m_signedInRow);
    m_signOut = signOutButton;
    signOutButton->setObjectName(QStringLiteral("qrzSignOut"));
    dress(signOutButton, QString::fromLatin1(kButtonStyle));
    signedInLayout->addWidget(signOutButton);
    m_change = new QPushButton(tr("Setup…"), m_signedInRow);
    m_change->setObjectName(QStringLiteral("qrzSetupChange"));
    m_change->setToolTip(tr("Change or remove the Core's QRZ sign-in"));
    dress(m_change, QString::fromLatin1(kButtonStyle));
    m_change->setVisible(false);
    connect(m_change, &QPushButton::clicked, this, &QrzApplet::setupWanted);
    signedInLayout->addWidget(m_change);
    m_signedInRow->setVisible(false);
    lookupFormLayout->addWidget(m_signedInRow);

    m_offer = new QWidget(lookupForm);
    m_offer->setObjectName(QStringLiteral("qrzCoreOffer"));
    m_offer->setStyleSheet(QStringLiteral("QWidget#qrzCoreOffer { background: transparent; }"));
    auto* offerLayout = new QVBoxLayout(m_offer);
    offerLayout->setContentsMargins(0, 0, 0, 0);
    offerLayout->setSpacing(4);
    m_offerText = new QLabel(tr("Use this sign-in on the Core for every device?"), m_offer);
    m_offerText->setObjectName(QStringLiteral("qrzCoreOfferText"));
    m_offerText->setWordWrap(true);
    m_offerText->setTextFormat(Qt::PlainText);
    dress(m_offerText, QStringLiteral(
        "QLabel { color: #c8d8e8; font-size: 14px; background: transparent; }"));
    offerLayout->addWidget(m_offerText);
    auto* offerRow = new QHBoxLayout;
    offerRow->setSpacing(4);
    m_offerUse = new QPushButton(tr("Use on the Core"), m_offer);
    m_offerUse->setObjectName(QStringLiteral("qrzCoreOfferUse"));
    dress(m_offerUse, QString::fromLatin1(kButtonStyle));
    offerRow->addWidget(m_offerUse);
    m_offerLater = new QPushButton(tr("Not now"), m_offer);
    m_offerLater->setObjectName(QStringLiteral("qrzCoreOfferNotNow"));
    dress(m_offerLater, QString::fromLatin1(kButtonStyle));
    offerRow->addWidget(m_offerLater);
    offerRow->addStretch();
    offerLayout->addLayout(offerRow);
    m_offer->setVisible(false);
    lookupFormLayout->addWidget(m_offer);
    connect(m_offerUse, &QPushButton::clicked, this, &QrzApplet::offerToCore);
    connect(m_offerLater, &QPushButton::clicked, this, [this]() {
        AppSettings::instance().setValue(QString::fromLatin1(kOfferAnsweredKey), QStringLiteral("True"));
        showCore();
    });

    auto* callRow = new QHBoxLayout;
    callRow->setSpacing(4);
    m_call = new QLineEdit(lookupForm);
    m_call->setObjectName(QStringLiteral("qrzCall"));
    m_call->setPlaceholderText(tr("Callsign"));
    dress(m_call, QString::fromLatin1(kEditStyle));
    m_call->setClearButtonEnabled(true);
    callRow->addWidget(m_call, 1);
    m_lookupButton = new QPushButton(tr("Lookup"), lookupForm);
    m_lookupButton->setObjectName(QStringLiteral("qrzLookupButton"));
    dress(m_lookupButton, QString::fromLatin1(kButtonStyle));
    callRow->addWidget(m_lookupButton);
    auto* clearButton = new QPushButton(tr("Clear"), lookupForm);
    m_clearButton = clearButton;
    clearButton->setObjectName(QStringLiteral("qrzClearButton"));
    dress(clearButton, QString::fromLatin1(kButtonStyle));
    callRow->addWidget(clearButton);
    lookupFormLayout->addLayout(callRow);

    m_status = new QLabel(lookupForm);
    m_status->setObjectName(QStringLiteral("qrzStatus"));
    m_status->setWordWrap(true);
    m_status->setTextFormat(Qt::PlainText);
    showNoCallsign();
    lookupFormLayout->addWidget(m_status);
    lookupLayout->addWidget(lookupForm);

    m_resultPane = new QWidget(m_lookupPane);
    m_resultPane->setObjectName(QStringLiteral("qrzResult"));
    auto* resultLayout = new QVBoxLayout(m_resultPane);
    resultLayout->setContentsMargins(0, 8, 0, 0);
    resultLayout->setSpacing(8);
    m_resultPane->setVisible(false);

    auto* card = new QHBoxLayout;
    card->setSpacing(12);
    card->setAlignment(Qt::AlignTop);

    auto* info = new QWidget(m_lookupPane);
    auto* infoLayout = new QVBoxLayout(info);
    infoLayout->setContentsMargins(0, 0, 0, 0);
    infoLayout->setSpacing(6);

    m_name = new QLabel(info);
    m_name->setObjectName(QStringLiteral("qrzName"));
    m_name->setWordWrap(true);
    m_name->setTextFormat(Qt::PlainText);
    m_name->setTextInteractionFlags(Qt::TextSelectableByMouse);
    dress(m_name, QStringLiteral(
        "QLabel { color: #f4f7fb; font-size: 22px; font-weight: 600; }"));
    m_name->setVisible(false);
    infoLayout->addWidget(m_name);

    auto* details = new QWidget(info);
    details->setObjectName(QStringLiteral("qrzDetails"));
    m_detailsLayout = new QVBoxLayout(details);
    m_detailsLayout->setContentsMargins(0, 0, 0, 0);
    m_detailsLayout->setSpacing(5);
    infoLayout->addWidget(details);
    infoLayout->addStretch();
    card->addWidget(info, 1);

    m_photo = new QLabel(m_lookupPane);
    m_photo->setObjectName(QStringLiteral("qrzPhoto"));
    m_photo->setAlignment(Qt::AlignRight | Qt::AlignTop);
    m_photo->setVisible(false);
    card->addWidget(m_photo, 0, Qt::AlignRight | Qt::AlignTop);
    resultLayout->addLayout(card);

    m_notice = new QLabel(m_resultPane);
    m_notice->setObjectName(QStringLiteral("qrzNotice"));
    m_notice->setWordWrap(true);
    m_notice->setTextFormat(Qt::PlainText);
    m_notice->setVisible(false);
    dress(m_notice, QStringLiteral("QLabel { color: #8ea0b0; font-size: 15px; }"));
    resultLayout->addWidget(m_notice);

    // The beam heading to the station and Turn beam.
    auto* beamRow = new QHBoxLayout;
    beamRow->setSpacing(8);
    m_beam = new QLabel(m_resultPane);
    m_beam->setObjectName(QStringLiteral("qrzBeam"));
    m_beam->setWordWrap(true);
    m_beam->setTextFormat(Qt::PlainText);
    m_beam->setTextInteractionFlags(Qt::TextSelectableByMouse);
    dress(m_beam, QStringLiteral("QLabel { color: #dce6f0; font-size: 15px; }"));
    m_beam->setVisible(false);
    beamRow->addWidget(m_beam, 1);
    m_turnBeam = new QPushButton(tr("Turn beam"), m_resultPane);
    m_turnBeam->setObjectName(QStringLiteral("qrzTurnBeam"));
    dress(m_turnBeam, QString::fromLatin1(kButtonStyle));
    m_turnBeam->setEnabled(false);
    beamRow->addWidget(m_turnBeam, 0, Qt::AlignRight);
    resultLayout->addLayout(beamRow);
    m_beamStatus = new QLabel(m_resultPane);
    m_beamStatus->setObjectName(QStringLiteral("qrzBeamStatus"));
    m_beamStatus->setWordWrap(true);
    m_beamStatus->setTextFormat(Qt::PlainText);
    dress(m_beamStatus, QStringLiteral("QLabel { color: #e07070; font-size: 14px; }"));
    m_beamStatus->setVisible(false);
    resultLayout->addWidget(m_beamStatus);

    m_openPage = new QPushButton(tr("Open on QRZ.com"), m_resultPane);
    m_openPage->setObjectName(QStringLiteral("qrzOpenPage"));
    dress(m_openPage, QString::fromLatin1(kButtonStyle));
    m_openPage->setEnabled(false);
    resultLayout->addWidget(m_openPage);
    lookupLayout->addWidget(m_resultPane);
    vbox->addWidget(m_lookupPane);

    m_accountForm = new QFrame(body);
    m_accountForm->setObjectName(QStringLiteral("qrzAccountForm"));
    m_accountForm->setStyleSheet(QString::fromLatin1(kPanelStyle));
    auto* formLayout = new QVBoxLayout(m_accountForm);
    formLayout->setContentsMargins(12, 12, 12, 12);
    formLayout->setSpacing(8);
    m_setUp = new QPushButton(tr("Sign in to QRZ…"), m_accountForm);
    m_setUp->setObjectName(QStringLiteral("qrzSetUp"));
    dress(m_setUp, QString::fromLatin1(kButtonStyle));
    m_setUp->setVisible(false);
    connect(m_setUp, &QPushButton::clicked, this, [this]() {
        if (m_coreCanSignIn) {
            emit setupWanted();
            return;
        }
        m_ownOpen = !m_ownOpen;
        arrangeParts();
        if (m_ownOpen) { m_username->setFocus(); }
    });
    formLayout->addWidget(m_setUp);
    m_ownSignIn = new QWidget(m_accountForm);
    m_ownSignIn->setObjectName(QStringLiteral("qrzOwnSignIn"));
    m_ownSignIn->setStyleSheet(QStringLiteral("QWidget#qrzOwnSignIn { background: transparent; }"));
    formLayout->addWidget(m_ownSignIn);
    auto* accountLayout = new QVBoxLayout(m_ownSignIn);
    accountLayout->setContentsMargins(0, 0, 0, 0);
    accountLayout->setSpacing(8);
    m_username = new QLineEdit(m_accountForm);
    m_username->setObjectName(QStringLiteral("qrzUsername"));
    m_username->setPlaceholderText(tr("QRZ username"));
    dress(m_username, QString::fromLatin1(kEditStyle));
    accountLayout->addWidget(m_username);
    m_password = new QLineEdit(m_accountForm);
    m_password->setObjectName(QStringLiteral("qrzPassword"));
    m_password->setPlaceholderText(tr("Password"));
    m_password->setEchoMode(QLineEdit::Password);
    dress(m_password, QString::fromLatin1(kEditStyle));
    accountLayout->addWidget(m_password);
    const auto checkStyle = QStringLiteral(
        "QCheckBox { color: #c8d8e8; font-size: 14px; background: transparent; }");
    const auto noteStyle = QStringLiteral(
        "QLabel { color: #8ea0b0; font-size: 12px; background: transparent; }");
    const auto addChoice = [accountLayout](QCheckBox* box, QLabel* note) {
        auto* block = new QVBoxLayout;
        block->setSpacing(2);
        block->setContentsMargins(0, 0, 0, 0);
        block->addWidget(box);
        block->addWidget(note);
        accountLayout->addLayout(block);
    };
    m_remember = new QCheckBox(tr("Remember password"), m_accountForm);
    m_remember->setObjectName(QStringLiteral("qrzRememberPassword"));
    dress(m_remember, checkStyle);
    m_remember->setChecked(
        AppSettings::instance().value(QString::fromLatin1(kRememberKey), QStringLiteral("False"))
            .toString() == QLatin1String("True"));
    auto* rememberNote = new QLabel(
        tr("Saved in NereusSDR's settings file on this computer, not encrypted."), m_accountForm);
    rememberNote->setObjectName(QStringLiteral("qrzRememberNote"));
    rememberNote->setWordWrap(true);
    rememberNote->setTextFormat(Qt::PlainText);
    dress(rememberNote, noteStyle);
    addChoice(m_remember, rememberNote);
    m_stay = new QCheckBox(tr("Stay logged in"), m_accountForm);
    m_stay->setObjectName(QStringLiteral("qrzStayLoggedIn"));
    dress(m_stay, checkStyle);
    m_stay->setChecked(
        AppSettings::instance().value(QString::fromLatin1(kStayKey), QStringLiteral("False"))
            .toString() == QLatin1String("True"));
    auto* stayNote = new QLabel(
        tr("Saves session in NereusSDR's settings file on this computer until it expires, not encrypted."),
        m_accountForm);
    stayNote->setObjectName(QStringLiteral("qrzStayNote"));
    stayNote->setWordWrap(true);
    stayNote->setTextFormat(Qt::PlainText);
    dress(stayNote, noteStyle);
    addChoice(m_stay, stayNote);
    auto* signIn = new QPushButton(tr("Sign in"), m_accountForm);
    signIn->setObjectName(QStringLiteral("qrzSignIn"));
    dress(signIn, QString::fromLatin1(kButtonStyle));
    accountLayout->addWidget(signIn);
    m_loginStatus = new QLabel(tr("Sign in with your QRZ username and password."), m_accountForm);
    m_loginStatus->setObjectName(QStringLiteral("qrzLoginStatus"));
    m_loginStatus->setWordWrap(true);
    m_loginStatus->setTextFormat(Qt::PlainText);
    dress(m_loginStatus, QStringLiteral("QLabel { color: #9ab0c0; font-size: 15px; background: transparent; }"));
    formLayout->addWidget(m_loginStatus);
    // No QRZ login: the call's page still opens in the browser.
    auto* browserRow = new QHBoxLayout;
    browserRow->setSpacing(4);
    m_browserCall = new QLineEdit(m_accountForm);
    m_browserCall->setObjectName(QStringLiteral("qrzBrowserCall"));
    m_browserCall->setPlaceholderText(tr("Callsign"));
    dress(m_browserCall, QString::fromLatin1(kEditStyle));
    m_browserCall->setClearButtonEnabled(true);
    browserRow->addWidget(m_browserCall, 1);
    auto* browserOpen = new QPushButton(tr("Open on QRZ.com"), m_accountForm);
    m_browserOpen = browserOpen;
    browserOpen->setObjectName(QStringLiteral("qrzBrowserOpenPage"));
    dress(browserOpen, QString::fromLatin1(kButtonStyle));
    browserOpen->setEnabled(false);
    browserRow->addWidget(browserOpen);
    formLayout->addLayout(browserRow);
    vbox->insertWidget(0, m_accountForm);
    m_inLog = new QLabel(body);
    m_inLog->setObjectName(QStringLiteral("qrzInLog"));
    m_inLog->setTextFormat(Qt::PlainText);
    m_inLog->setWordWrap(true);
    dress(m_inLog, QStringLiteral("QLabel { color: #80c890; font-size: 14px; background: transparent; }"));
    m_inLog->setVisible(false);
    vbox->addWidget(m_inLog);
    vbox->insertStretch(0, 1);
    vbox->addStretch(1);
    m_bodyLayout = vbox;
    body->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);

    root->addWidget(body);
    placeFields();

    connect(m_lookupButton, &QPushButton::clicked, this, [this]() { lookup(m_call->text()); });
    connect(clearButton, &QPushButton::clicked, this, [this]() { clearLookup(); });
    connect(m_call, &QLineEdit::returnPressed, this, [this]() { lookup(m_call->text()); });
    connect(m_call, &QLineEdit::textChanged, this, [this](const QString& text) {
        m_openPage->setEnabled(!qrzNormalizeCall(text).isEmpty());
    });
    const auto typed = [this](const QString& text) {
        if (m_contact) { m_contact->setCall(text); }
    };
    connect(m_call, &QLineEdit::textEdited, this, typed);
    connect(m_browserCall, &QLineEdit::textEdited, this, typed);
    connect(m_openPage, &QPushButton::clicked, this, [this]() { openPage(m_call->text()); });
    connect(m_turnBeam, &QPushButton::clicked, this, [this]() { turnBeam(); });
    connect(m_browserCall, &QLineEdit::textChanged, this, [browserOpen](const QString& text) {
        browserOpen->setEnabled(!qrzNormalizeCall(text).isEmpty());
    });
    connect(browserOpen, &QPushButton::clicked, this, [this]() { openPage(m_browserCall->text()); });
    connect(m_browserCall, &QLineEdit::returnPressed, this, [this]() { openPage(m_browserCall->text()); });
    connect(signIn, &QPushButton::clicked, this, [this]() { beginSignIn(); });
    connect(m_password, &QLineEdit::returnPressed, this, [this]() { beginSignIn(); });
    connect(signOutButton, &QPushButton::clicked, this, [this]() { signOut(); });
    connect(m_remember, &QCheckBox::toggled, this, [](bool on) {
        AppSettings& settings = AppSettings::instance();
        settings.setValue(QString::fromLatin1(kRememberKey),
                          on ? QStringLiteral("True") : QStringLiteral("False"));
        // Unticked, the stored password goes at once. Ticked, it is saved
        // at the next sign-in.
        if (!on) {
            settings.remove(QString::fromLatin1(kPasswordKey));
        }
    });
    connect(m_stay, &QCheckBox::toggled, this, [this](bool on) {
        AppSettings& settings = AppSettings::instance();
        settings.setValue(QString::fromLatin1(kStayKey),
                          on ? QStringLiteral("True") : QStringLiteral("False"));
        if (!on) {
            settings.remove(QString::fromLatin1(kSessionKey));
        } else {
            persistSession();
        }
    });
}

void QrzApplet::persistSession()
{
    if (m_stay == nullptr || !m_stay->isChecked()) {
        return;
    }
    const QString key = m_client->sessionKey();
    if (key.isEmpty()) {
        return;
    }
    AppSettings::instance().setValue(QString::fromLatin1(kSessionKey), key);
}

void QrzApplet::clearSavedSession()
{
    AppSettings::instance().remove(QString::fromLatin1(kSessionKey));
}

void QrzApplet::loadAccount()
{
    AppSettings& settings = AppSettings::instance();
    const QString username = settings.value(QString::fromLatin1(kUsernameKey)).toString();
    QString password;
    if (m_remember->isChecked()) {
        password = settings.value(QString::fromLatin1(kPasswordKey)).toString();
    } else {
        // Not remembered: nothing of the password stays in settings.
        settings.remove(QString::fromLatin1(kPasswordKey));
    }
    QString session;
    if (m_stay->isChecked()) {
        session = settings.value(QString::fromLatin1(kSessionKey)).toString();
    } else {
        settings.remove(QString::fromLatin1(kSessionKey));
    }
    m_username->setText(username);
    m_password->setText(password);
    m_client->setCredentials(username.trimmed(), password);
    if (!session.isEmpty() && !username.trimmed().isEmpty()) {
        m_client->restoreSession(session);
        m_accountForm->setVisible(false);
        m_lookupPane->setVisible(true);
        m_signedIn->setText(tr("Signed in as %1").arg(username.trimmed()));
        m_signedInRow->setVisible(true);
        if (!m_lookupDone) {
            m_resultPane->setVisible(false);
            showNoCallsign();
        }
        placeFields();
        return;
    }
    if (!username.trimmed().isEmpty() && !password.isEmpty()) {
        m_accountForm->setVisible(false);
        m_signedIn->setText(tr("Signing in as %1...").arg(username.trimmed()));
        m_signedInRow->setVisible(true);
        m_awaitingSignIn = true;
        // Signs in when the panel is first shown, or the first lookup does
        // it. A hidden panel does not call QRZ at every launch.
        m_signInWhenShown = true;
        return;
    }
    showAccountForm();
}

void QrzApplet::saveAccount()
{
    const QString username = m_username->text().trimmed();
    const QString password = m_password->text();
    AppSettings& settings = AppSettings::instance();
    settings.setValue(QString::fromLatin1(kUsernameKey), username);
    if (m_remember->isChecked()) {
        settings.setValue(QString::fromLatin1(kPasswordKey), password);
    } else {
        settings.remove(QString::fromLatin1(kPasswordKey));
    }
    m_client->setCredentials(username, password);
}

void QrzApplet::beginSignIn()
{
    m_signInWhenShown = false;
    m_refusedHere = false;
    m_client->setCredentials(m_username->text().trimmed(), m_password->text());
    m_awaitingSignIn = true;
    m_loginStatus->setText(tr("Signing in..."));
    dress(m_loginStatus, QStringLiteral(
        "QLabel { color: #c8d8e8; font-size: 15px; background: transparent; }"));
    m_client->signIn();
}

void QrzApplet::showSignedIn()
{
    m_ownOpen = false;
    const bool wasWaiting = m_awaitingSignIn;
    m_awaitingSignIn = false;
    saveAccount();
    m_accountForm->setVisible(false);
    m_lookupPane->setVisible(true);
    persistSession();
    m_signedIn->setText(tr("Signed in as %1").arg(m_client->username()));
    m_signedInRow->setVisible(true);
    if (!m_lookupDone) {
        m_resultPane->setVisible(false);
        if (wasWaiting) {
            showNoCallsign();
        }
    }
    placeFields();
    showCore();
    if (wasWaiting) { showContactAgain(); }
}

void QrzApplet::showAccountForm()
{
    m_lookupDone = false;
    m_signedInRow->setVisible(false);
    m_lookupPane->setVisible(false);
    if (m_resultPane != nullptr) {
        m_resultPane->setVisible(false);
    }
    m_accountForm->setVisible(true);
    arrangeParts();
    placeFields();
}

void QrzApplet::signOut()
{
    m_ownOpen = false;
    m_signInWhenShown = false;
    m_awaitingSignIn = false;
    m_password->clear();
    AppSettings::instance().remove(QString::fromLatin1(kPasswordKey));
    clearSavedSession();
    m_client->setCredentials(m_username->text().trimmed(), QString{});
    m_client->clearCache();
    showAccountForm();
    clearDetails();
    m_loginStatus->setText(tr("Sign in with your QRZ username and password."));
    dress(m_loginStatus, QStringLiteral("QLabel { color: #9ab0c0; font-size: 15px; background: transparent; }"));
    showCore();
}

void QrzApplet::lookup(const QString& callsign)
{
    const QString call = qrzNormalizeCall(callsign);
    // The lookup signs in itself when there is no session yet.
    m_signInWhenShown = false;
    m_call->setText(call);
    if (m_accountForm->isVisible()) {
        m_client->setCredentials(m_username->text().trimmed(), m_password->text());
    }
    if (m_contact && !call.isEmpty()) {
        m_refusedHere = false;
        m_contact->setCall(call);
        m_contact->lookUpNow();
        followContact();
        return;
    }
    ++m_generation;
    clearDetails();
    if (call.isEmpty()) {
        showFailure(tr("Enter a callsign."));
        return;
    }
    setStatus(tr("Looking up %1...").arg(call), QStringLiteral("#c8d8e8"));
    if (m_coreSignedIn) {
        lookupOnCore(call);
    } else {
        lookupHere(call);
    }
}

void QrzApplet::lookupHere(const QString& call)
{
    m_panelLookupPending = true;
    m_client->lookup(call);
}

void QrzApplet::lookupOnCore(const QString& call)
{
    askCore({{"type", "lookup"}, {"call", call}, {"photo", false}},
            [this, call, generation = m_generation](const QJsonObject& reply) {
        // Another device may have signed it out, or QRZ refused the password.
        if (!reply.value("ok").toBool()) { refreshCore(); }
        if (generation != m_generation) { return; }
        if (!reply.value("ok").toBool()) {
            if (signedInHere()) {
                lookupHere(call);
                return;
            }
            const QString reason = reply.value("reason").toString();
            showFailure(reason.isEmpty() ? tr("The Core did not answer.") : reason);
        } else if (reply.value("found").toBool()) {
            showRecord(recordFrom(reply.value("record").toObject()), reply.value("problem").toString(), true);
        } else {
            showFailure(tr("Callsign not found."));
        }
    });
}

void QrzApplet::lookupQuietly(const QString& callsign, QrzClient::RecordHandler done)
{
    if (!m_coreSignedIn) {
        m_client->lookupQuietly(callsign, std::move(done));
        return;
    }
    askCore({{"type", "lookup"}, {"call", callsign}, {"photo", false}},
            [this, callsign, done = std::move(done)](const QJsonObject& reply) {
        if (!reply.value("ok").toBool()) {
            m_client->lookupQuietly(callsign, done); // Answers at once without a sign-in here.
            return;
        }
        done(reply.value("found").toBool(), recordFrom(reply.value("record").toObject()));
    });
}

void QrzApplet::clearLookup()
{
    // Drop a lookup that is still on its way back, and return to the
    // empty centered form.
    if (m_contact) { m_contact->clear(); }
    ++m_generation;
    m_lookupDone = false;
    m_call->clear();
    if (m_resultPane != nullptr) {
        m_resultPane->setVisible(false);
    }
    clearDetails();
    showNoCallsign();
    placeFields();
}

void QrzApplet::clearDetails()
{
    m_photo->clear();
    m_photoImage = {};
    dress(m_photo, QString{});
    m_photo->setWordWrap(false);
    m_photo->setFixedSize(0, 0);
    m_photo->setVisible(false);
    m_notice->clear();
    m_notice->setVisible(false);
    m_name->clear();
    m_name->setVisible(false);
    showDetailLines({});
    m_position.reset();
    if (m_beamStatus != nullptr) {
        m_beamStatus->clear();
        m_beamStatus->setVisible(false);
    }
    updateBeam();
}

void QrzApplet::showDetailLines(const QStringList& lines)
{
    if (m_detailsLayout == nullptr) {
        return;
    }
    while (m_detailsLayout->count() > 0) {
        const std::unique_ptr<QLayoutItem> item(m_detailsLayout->takeAt(0));
        if (QWidget* old = item->widget()) {
            old->hide();
            old->deleteLater();
        }
    }
    const QRegularExpression emailAddress(
        QStringLiteral("^[A-Z0-9._%+\\-]+@[A-Z0-9.\\-]+\\.[A-Z]{2,}$"),
        QRegularExpression::CaseInsensitiveOption);
    for (const QString& line : lines) {
        auto* label = new QLabel(m_detailsLayout->parentWidget());
        label->setObjectName(QStringLiteral("qrzDetail"));
        label->setWordWrap(true);
        if (emailAddress.match(line.trimmed()).hasMatch()) {
            const QString address = line.trimmed();
            const QUrl mailto(QStringLiteral("mailto:") + address);
            label->setTextFormat(Qt::RichText);
            label->setTextInteractionFlags(Qt::TextBrowserInteraction);
            label->setOpenExternalLinks(true);
            label->setCursor(Qt::PointingHandCursor);
            label->setText(QStringLiteral("<a href=\"%1\">%2</a>")
                               .arg(mailto.toString(QUrl::FullyEncoded).toHtmlEscaped(),
                                    address.toHtmlEscaped()));
        } else {
            label->setTextFormat(Qt::PlainText);
            label->setTextInteractionFlags(Qt::TextSelectableByMouse);
            label->setText(line);
        }
        dress(label, QStringLiteral(
            "QLabel { color: #dce6f0; font-size: 17px; }"
            "QLabel a { color: #8ec5ff; text-decoration: none; }"));
        m_detailsLayout->addWidget(label);
    }
}

QStringList QrzApplet::recordLines(const QrzRecord& record) const
{
    QStringList lines;
    const auto add = [&lines](const QString& line) {
        if (!line.isEmpty()) {
            lines.append(line);
        }
    };
    add(record.attn);
    add(record.street);
    add(qthLine(record));
    add(record.country);
    add(record.grid.isEmpty() ? QString{} : tr("Grid %1").arg(record.grid));
    add(record.licenseClass.isEmpty() ? QString{} : tr("Class %1").arg(licenseName(record.licenseClass)));
    add(record.previousCall.isEmpty() ? QString{} : tr("Was %1").arg(record.previousCall));
    add(record.email);
    add(record.pageUrl);
    add(record.qslMgr.isEmpty() ? QString{} : tr("QSL via %1").arg(record.qslMgr));
    QStringList flags;
    if (const QString eqsl = yesNo(record.eqsl); !eqsl.isEmpty()) { flags.append(tr("eQSL %1").arg(eqsl)); }
    if (const QString paper = yesNo(record.paperQsl); !paper.isEmpty()) { flags.append(tr("Paper QSL %1").arg(paper)); }
    if (const QString lotw = yesNo(record.lotw); !lotw.isEmpty()) { flags.append(tr("LoTW %1").arg(lotw)); }
    add(flags.join(QLatin1String(kFlagGap)));
    return lines;
}

void QrzApplet::setStatus(const QString& text, const QString& color)
{
    m_status->setText(text);
    dress(m_status, QStringLiteral(
        "QLabel { color: %1; font-size: 17px; background: transparent; }").arg(color));
}

void QrzApplet::showRecord(const QrzRecord& record, const QString& notice, bool fromCore)
{
    m_lookupDone = true;
    m_resultPane->setVisible(true);
    const QString name = displayName(record);
    m_name->setText(name);
    m_name->setVisible(!name.isEmpty());
    showDetailLines(recordLines(record));
    setStatus(record.call.isEmpty() ? qrzNormalizeCall(m_call->text()) : record.call, QStringLiteral("#c8d8e8"));
    m_notice->setText(notice);
    m_notice->setVisible(!notice.isEmpty());
    placeFields();
    m_position = QrzBeam::position({record.lat, record.lon, record.grid});
    m_beamStatus->clear();
    m_beamStatus->setVisible(false);
    updateBeam();
    if (!record.imageUrl.isEmpty() && fromCore && m_contact) {
        return; // The contact has it, or is asking. followContact() shows it.
    }
    if (!record.imageUrl.isEmpty() && fromCore) {
        fetchCorePhoto(record.call, m_generation);
    } else if (!record.imageUrl.isEmpty()) {
        fetchImage(record.imageUrl, m_generation);
    } else if (notice.contains(QStringLiteral("subscri"), Qt::CaseInsensitive)) {
        // Non-subscribers get no image field; QRZ's notice says so.
        showPhotoReason(tr("No photo: QRZ shares photos with XML subscribers only."));
    } else {
        showPhotoReason(tr("No photo on file at QRZ."));
    }
}

void QrzApplet::showFailure(const QString& error)
{
    m_lookupDone = true;
    if (m_resultPane != nullptr) {
        m_resultPane->setVisible(false);
    }
    placeFields();
    clearDetails();
    setStatus(error, QStringLiteral("#e07070"));
}

void QrzApplet::placeFields()
{
    // The QSO Log has the callsign of a card right above it.
    m_lookupForm->setVisible(!m_cardOnly || m_resultPane->isHidden() || !m_notice->text().isEmpty());
    const bool top = m_lookupDone || m_cardOnly;
    if (m_bodyLayout != nullptr && m_bodyLayout->count() >= 2) {
        // Centered: the space splits above and below. Done: it all goes
        // below, so the card sits at the top of the leftover height.
        m_bodyLayout->setStretch(0, top ? 0 : 1);
        m_bodyLayout->setStretch(m_bodyLayout->count() - 1, 1);
    }
    setSizePolicy(QSizePolicy::Expanding, top ? QSizePolicy::Preferred : QSizePolicy::Expanding);
}

bool QrzApplet::event(QEvent* event)
{
    const bool handled = AppletWidget::event(event);
    // The container sets the vertical policy after it reparents this applet.
    // Place again once that call has returned.
    if (event->type() == QEvent::Show || event->type() == QEvent::ParentChange) {
        QTimer::singleShot(0, this, [this]() { placeFields(); });
    }
    if (event->type() == QEvent::Show && !m_coreSignedIn) {
        // Another device may have signed the Core in meanwhile.
        QTimer::singleShot(0, this, [this]() { refreshCore(); });
    }
    if (event->type() == QEvent::Show && m_signInWhenShown) {
        // After the show returns, so a lookup that showed the panel runs
        // first and signs in itself.
        QTimer::singleShot(0, this, [this]() {
            if (m_signInWhenShown) {
                m_signInWhenShown = false;
                m_client->signIn();
            }
        });
    }
    return handled;
}

bool QrzApplet::photoVisibleForTest() const
{
    return m_photo != nullptr && m_photo->isVisible() && m_photo->pixmap().isNull() == false;
}

QString QrzApplet::photoReasonForTest() const
{
    if (m_photo == nullptr || !m_photo->pixmap().isNull()) {
        return {};
    }
    return m_photo->text();
}

bool QrzApplet::credentialsAvailable() const
{
    if (m_coreSignedIn || signedInHere()) {
        return true;
    }
    const AppSettings& settings = AppSettings::instance();
    if (settings.value(QString::fromLatin1(kUsernameKey)).toString().trimmed().isEmpty()) {
        return false;
    }
    const bool remember = settings.value(QString::fromLatin1(kRememberKey)).toString()
        == QLatin1String("True");
    const bool stay = settings.value(QString::fromLatin1(kStayKey)).toString()
        == QLatin1String("True");
    return (remember && !settings.value(QString::fromLatin1(kPasswordKey)).toString().isEmpty())
        || (stay && !settings.value(QString::fromLatin1(kSessionKey)).toString().isEmpty());
}

// The Core checked it and made it small. Without one the place stays empty.
void QrzApplet::fetchCorePhoto(const QString& call, int generation)
{
    askCore({{"type", "lookup"}, {"call", call}, {"photo", true}}, [this, generation](const QJsonObject& reply) {
        const QByteArray photo = QByteArray::fromBase64(reply.value("photo").toString().toLatin1());
        if (generation == m_generation && !photo.isEmpty()) { applyImage(photo, generation); }
    });
}

void QrzApplet::fetchImage(const QString& url, int generation)
{
    QUrl imageUrl(url.trimmed());
    if (imageUrl.scheme().isEmpty()) {
        const QString text = url.trimmed();
        imageUrl = QUrl(text.startsWith(QStringLiteral("//"))
                            ? QStringLiteral("https:") + text
                            : QStringLiteral("https://") + text);
    }
    // https only. The redirect policy below keeps it https.
    if (imageUrl.scheme() != QLatin1String("https")) {
        showPhotoReason(tr("The photo could not be loaded."));
        return;
    }
    if (m_imageTransport) {
        m_imageTransport(imageUrl, [this, generation](const QByteArray& body, const QString&) {
            applyImage(body, generation);
        });
        return;
    }
    QNetworkRequest req(imageUrl);
    req.setTransferTimeout(kTransferTimeoutMs);
    // The app's own name, as QrzClient sends. A host that refuses it gets
    // the "could not be loaded" sentence; NereusSDR never poses as a browser.
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("NereusSDR"));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply* reply = m_network->get(req);
    capDownload(reply, kMaxImageBytes);
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation]() {
        reply->deleteLater();
        if (generation != m_generation) {
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            showPhotoReason(tr("The photo could not be loaded."));
            return;
        }
        applyImage(reply->readAll(), generation);
    });
}

void QrzApplet::applyImage(const QByteArray& bytes, int generation)
{
    if (generation != m_generation) {
        return;
    }
    QImage image;
    if (bytes.isEmpty() || bytes.size() > kMaxImageBytes || !image.loadFromData(bytes)) {
        showPhotoReason(tr("The photo could not be loaded."));
        return;
    }
    m_photoImage = image;
    dress(m_photo, QString{});
    m_photo->setWordWrap(false);
    sizePhoto();
    m_photo->setVisible(true);
    if (m_contact && !m_contact->isFromCore()) { m_contact->setPhoto(m_hereCall, bytes); }
}

// The photo, or the sentence in its place, in the size for what is beside it.
void QrzApplet::sizePhoto()
{
    if (m_photoImage.isNull()) {
        if (!m_photo->text().isEmpty()) { m_photo->setFixedWidth(m_cardOnly ? kPhotoWidth / 2 : kPhotoWidth); }
        return;
    }
    QSize size = m_photoImage.size().scaled(kPhotoWidth, kPhotoHeight, Qt::KeepAspectRatio);
    if (m_cardOnly) {
        // All of it, and no side shorter than the logbook window's.
        const QSize small = m_photoImage.size().scaled(LogbookLook::kStationPhotoPx, LogbookLook::kStationPhotoPx,
                                                       Qt::KeepAspectRatioByExpanding);
        size = size.boundedTo(small);
    }
    m_photo->setPixmap(QPixmap::fromImage(m_photoImage.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)));
    m_photo->setFixedSize(size);
}

void QrzApplet::showPhotoReason(const QString& reason)
{
    m_photoImage = {};
    // Plain words in the photo area. The Open on QRZ.com button stays.
    m_photo->clear();
    m_photo->setTextFormat(Qt::PlainText);
    m_photo->setWordWrap(true);
    dress(m_photo, QStringLiteral(
        "QLabel { color: #8ea0b0; font-size: 14px; background: transparent; }"));
    m_photo->setMinimumSize(0, 0);
    m_photo->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    m_photo->setText(reason);
    sizePhoto();
    m_photo->setVisible(true);
}

void QrzApplet::openPage(const QString& callsign)
{
    const QString call = qrzNormalizeCall(callsign);
    if (call.isEmpty()) {
        return;
    }
    const QByteArray encoded = QUrl::toPercentEncoding(call, "/");
    QDesktopServices::openUrl(QUrl(QStringLiteral("https://www.qrz.com/db/")
                                   + QString::fromUtf8(encoded)));
}

void QrzApplet::setRotorCommandsForTest(RotorCommandSink* commands)
{
    m_rotorCommands = commands;
    updateBeam();
}

void QrzApplet::updateBeam()
{
    if (m_beam == nullptr || m_turnBeam == nullptr) {
        return;
    }
    const QString grid = SpotSourceHost::freedvGridSquare();
    const std::optional<QrzBeam::Aim> aim =
        m_position ? QrzBeam::aim(grid, *m_position) : std::nullopt;
    m_beam->setText(aim ? QrzBeam::aimText(*aim) : QString{});
    m_beam->setVisible(aim.has_value());

    // Greyed with the reason, never hidden: no rotor, then no grid square,
    // then no location.
    QString reason;
    if (m_rotorCommands == nullptr) {
        reason = StationRotorController::noRotorReason();
    } else if (QString why; !m_rotorCommands->rotorControlAvailable(&why)) {
        reason = why.isEmpty() ? StationRotorController::noRotorReason() : why;
    } else if (!GreatCircle::fromMaidenhead(grid).has_value()) {
        reason = noStationGridReason();
    } else if (!m_position) {
        reason = noLocationReason();
    }
    m_turnBeam->setEnabled(reason.isEmpty());
    m_turnBeam->setToolTip(reason);
}

void QrzApplet::turnBeam()
{
    updateBeam();
    if (!m_turnBeam->isEnabled() || !m_position) {
        return;
    }
    const std::optional<QrzBeam::Aim> aim =
        QrzBeam::aim(SpotSourceHost::freedvGridSquare(), *m_position);
    if (!aim) {
        return;
    }
    QString reason;
    const bool sent = m_rotorCommands->requestRotorTarget(aim->shortPathDeg, -1.0, &reason);
    m_beamStatus->setText(sent ? QString{} : reason);
    m_beamStatus->setVisible(!sent && !reason.isEmpty());
}

QUrl qrzBrowserPageUrl(const QString& call)
{
    // The same URL the spot menus opened before the QRZ panel.
    return QUrl(QStringLiteral("https://www.qrz.com/db/") + call);
}

void routeQrzLookup(const QrzApplet* applet, const QString& call,
                    const std::function<void(const QString&)>& showPanel,
                    const std::function<void(const QUrl&)>& openUrl)
{
    if (applet != nullptr && applet->credentialsAvailable()) {
        showPanel(call);
        return;
    }
    openUrl(qrzBrowserPageUrl(call));
}

} // namespace NereusSDR
