#pragma once
// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/applets/QrzApplet.h  (NereusSDR)
// =================================================================
//
// QRZ lookup container (Containers > Applets, id "Qrz", "QRZ"). The
// operator's own username and password, kept in AppSettings. A lookup
// from a spot, the panadapter or this panel fills the card.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-27 - setCardOnly: only the station's card while the QSO Log is
//                 showing. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-23 - Signing in leads to Setup when the Core can keep the
//                 sign-in. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-22 - The panel shows the station of the contact being entered, with
//                 what the log has of it. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-22 - Lookups go through the Core when it is signed in to QRZ, and
//                 a saved sign-in is offered to the Core once. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-01 - m_panelLookupPending: the rotor's quiet lookup no longer
//                 arms m_sessionJustExpired. J.J. Boyd (KG4VCF),
//                 AI-assisted via Claude Code / Opus 5.5.
//   2026-12-01 - noLocationReason says "callsign", not "station" (the
//                 Core's word). Brian Sutton (W4KZO), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-01 - Stay logged in keeps the QRZ session key in settings and
//                 restores it with no password. Remember password is
//                 unchanged. Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-11-30 - The card's beam line (heading, long path, distance) and
//                 Turn beam, from the QRZ location and the station's grid
//                 square; setRotorCommandsForTest. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code (Opus 5.5).
//   2026-11-30 - JJ's shape change: no callsign-page download (photo only
//                 from the XML image, with a reason sentence when there is
//                 none); credentialsAvailable, qrzBrowserPageUrl and
//                 routeQrzLookup (Lookup on QRZ opens the browser without a
//                 login); Open on QRZ.com on the sign-in form.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code
//                 (Opus 5.5).
//   2026-11-30 - m_remember, the Remember password check box. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code (Opus 5.5).
//   2026-11-30 - Review fixes: m_signInWhenShown (a saved login signs in
//                 on first show or first lookup). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code (Opus 5.5).
//   2026-11-30 - Sign-in and the empty lookup are centered. A finished
//                 lookup is top-aligned. Brian Sutton (W4KZO),
//                 AI-assisted via xAI Grok.
//   2026-11-30 - The photo sits on the left, and the card shows the
//                 full-record fields QRZ returns. Brian Sutton (W4KZO),
//                 AI-assisted via xAI Grok.
//   2026-11-30 - Login is the only view until the session starts. A missing
//                 XML image is taken from the public callsign page.
//                 Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-11-30 - New. Brian Sutton (W4KZO), AI-assisted via xAI Grok.
// =================================================================

#include "gui/NereusGuiExport.h"
#include "gui/applets/AppletWidget.h"
#include "core/GreatCircle.h"
#include "core/qrz/QrzClient.h"

#include <QByteArray>
#include <QImage>
#include <QJsonObject>
#include <QPointer>
#include <QStringList>
#include <QUrl>

#include <functional>
#include <optional>

class QCheckBox;
class QEvent;
class QFrame;
class QLabel;
class QLineEdit;
class QVBoxLayout;
class QNetworkAccessManager;
class QPushButton;
class QWidget;

namespace NereusSDR {

class ContactInProgress;
class LogbookAccess;
class RotorCommandSink;

class NEREUS_GUI_EXPORT QrzApplet : public AppletWidget {
    Q_OBJECT
public:
    explicit QrzApplet(RadioModel* model, QWidget* parent = nullptr);

    QString appletId() const override { return QStringLiteral("qrz"); }
    QString appletTitle() const override { return QStringLiteral("QRZ"); }
    void syncFromModel() override {}

    // Looks the call up and shows the result on this panel.
    void lookup(const QString& callsign);
    QrzClient* client() const { return m_client; }
    bool photoVisibleForTest() const;
    // The sentence shown in the photo area when there is no photo, or
    // empty while a photo shows or none has been asked for.
    QString photoReasonForTest() const;
    // Looks the call up for the rotor, and shows nothing of it.
    void lookupQuietly(const QString& callsign, QrzClient::RecordHandler done);
    // The Core signs in, or a username and password or a saved QRZ session are
    // at hand here.
    bool credentialsAvailable() const;

    // Replaces the photo download. deliver(body, error) is the image bytes,
    // or an empty body and the reason it did not arrive.
    using ImageHandler = std::function<void(const QByteArray& body, const QString& error)>;
    using ImageTransport = std::function<void(const QUrl& url, const ImageHandler& deliver)>;
    void setImageTransportForTest(ImageTransport transport) { m_imageTransport = std::move(transport); }
    // Tests: the rotor Turn beam sends to. The default is the window's
    // RadioModel.
    void setRotorCommandsForTest(RotorCommandSink* commands);
    // Where the Core is asked. The default is the window's RadioModel's.
    void setLogbook(LogbookAccess* logbook);
    // The contact this panel shows the station of, and for which it asks QRZ
    // when the Core does not. The default is the window's RadioModel's.
    void setContact(ContactInProgress* contact);
    // While the QSO Log is showing: the station's card, without a callsign box
    // of its own, as large as what is in the QSO Log. MainWindow says when.
    void setCardOnly(bool on);

signals:
    // To Setup's QRZ page, where the Core's sign-in is.
    void setupWanted();

public:
    static QString noLocationReason() { return tr("QRZ has no location for this callsign."); }
    static QString noStationGridReason() { return tr("Set your grid square in Setup to aim the beam."); }

private:
    void buildUi();
    void saveAccount();
    void loadAccount();
    void persistSession();
    void clearSavedSession();
    void beginSignIn();
    void showSignedIn();
    void showAccountForm();
    void signOut();
    void showRecord(const QrzRecord& record, const QString& notice, bool fromCore = false);
    void askCore(const QJsonObject& request, std::function<void(const QJsonObject&)> done);
    void lookupHere(const QString& call);
    void lookupOnCore(const QString& call);
    void fetchCorePhoto(const QString& call, int generation);
    bool signedInHere() const { return m_client->hasCredentials() || m_client->hasSession(); }
    void refreshCore();
    void showCore();
    void offerToCore();
    void showFailure(const QString& error);
    void clearDetails();
    void clearLookup();
    void setStatus(const QString& text, const QString& color);
    void showDetailLines(const QStringList& lines);
    QStringList recordLines(const QrzRecord& record) const;
    void fetchImage(const QString& url, int generation);
    void applyImage(const QByteArray& bytes, int generation);
    void showPhotoReason(const QString& reason);
    void openPage(const QString& callsign);
    void followContact();
    QString followed() const;
    void showInLog();
    void updateBeam();
    void turnBeam();
    void placeFields();
    void arrangeParts();
    void dress(QWidget* part, const QString& style);
    void sizePhoto();
    void showNoCallsign();
    void showContactAgain();
    bool event(QEvent* event) override;

    QrzClient* m_client = nullptr;
    QPointer<LogbookAccess> m_logbook;
    QPointer<ContactInProgress> m_contact;
    QString m_hereCall;           // What this computer asked QRZ about last.
    bool m_answering{false};      // Telling the contact what this panel shows already.
    bool m_refusedHere{false};    // QRZ does not take the sign-in here.
    QString m_followed;           // What the panel shows of the contact.
    QLabel* m_inLog = nullptr;
    bool m_coreSignedIn = false; // With a password that QRZ takes.
    QString m_coreProblem;
    bool m_coreCanSignIn = false;
    QJsonObject m_coreTold; // Of QRZ, in the document of the Core's log.
    QWidget* m_ownSignIn = nullptr; // This computer's own, for a Core that keeps none.
    QPushButton* m_setUp = nullptr;
    QPushButton* m_change = nullptr;
    bool m_showsCore = false; // The signed-in line is about the Core.
    QWidget* m_offer = nullptr;
    QLabel* m_offerText = nullptr;
    QPushButton* m_offerUse = nullptr;
    QPushButton* m_offerLater = nullptr;
    QPushButton* m_signOut = nullptr;
    QNetworkAccessManager* m_network = nullptr;
    QLineEdit* m_call = nullptr;
    QPushButton* m_lookupButton = nullptr;
    QPushButton* m_clearButton = nullptr;
    QFrame* m_lookupForm = nullptr;
    bool m_cardOnly = false;
    bool m_ownOpen = false; // With only the card: this computer's sign-in was asked for.
    QLabel* m_status = nullptr;
    QLabel* m_loginStatus = nullptr;
    QLabel* m_notice = nullptr;
    QWidget* m_lookupPane = nullptr;
    QWidget* m_resultPane = nullptr;
    QVBoxLayout* m_bodyLayout = nullptr;
    QLabel* m_name = nullptr;
    QVBoxLayout* m_detailsLayout = nullptr;
    QLabel* m_photo = nullptr;
    QImage m_photoImage; // As it came.
    QPushButton* m_openPage = nullptr;
    QFrame* m_accountForm = nullptr;
    QWidget* m_signedInRow = nullptr;
    QLabel* m_signedIn = nullptr;
    QLineEdit* m_username = nullptr;
    QLineEdit* m_password = nullptr;
    QCheckBox* m_remember = nullptr;
    QCheckBox* m_stay = nullptr;
    // lookupFailed follows sessionExpired for the same reply. The form is
    // already up, so that failure does not paint over it.
    bool m_sessionJustExpired = false;
    // A panel lookup is waiting for lookupReady or lookupFailed. The
    // rotor's quiet lookup never sets it.
    bool m_panelLookupPending = false;
    QLineEdit* m_browserCall = nullptr;
    QPushButton* m_browserOpen = nullptr;
    QLabel* m_beam = nullptr;
    QPushButton* m_turnBeam = nullptr;
    QLabel* m_beamStatus = nullptr;
    RotorCommandSink* m_rotorCommands = nullptr;
    // The shown record's QRZ location, if it has one.
    std::optional<GeoPosition> m_position;
    ImageTransport m_imageTransport;
    bool m_awaitingSignIn = false;
    bool m_lookupDone = false;
    bool m_signInWhenShown = false;
    int m_generation = 0;
};

// The call's QRZ page in a browser, in the form Lookup on QRZ used before
// this panel existed.
NEREUS_GUI_EXPORT QUrl qrzBrowserPageUrl(const QString& call);

// Lookup on QRZ from a spot menu. With a username and password at hand,
// showPanel(call) looks it up on the panel; otherwise openUrl gets the
// call's QRZ page. A null applet always opens the page.
NEREUS_GUI_EXPORT void routeQrzLookup(const QrzApplet* applet, const QString& call,
                                      const std::function<void(const QString&)>& showPanel,
                                      const std::function<void(const QUrl&)>& openUrl);

} // namespace NereusSDR
