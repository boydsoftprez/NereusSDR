// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#include "QrzPage.h"

#include "gui/logbook/LogbookLook.h"

#include <QHBoxLayout>

namespace NereusSDR {

using namespace LogbookLook;

namespace {
const QString kLookups = QStringLiteral("qrz");
const QString kLogbook = QStringLiteral("qrzLogbook");
} // namespace

QrzPage::QrzPage(RadioModel* model, QWidget* parent)
    : ServicePage(tr("QRZ"), model, {kLookups, kLogbook}, parent)
{
    QVBoxLayout* column = section(tr("Lookups"), runsOnCore(isRemote()));
    m_lookups = strip(column, kLookups);
    m_user = signInForm(column, kLookups, {{QStringLiteral("user"), tr("Username"), tr("Your QRZ username"), false},
                                           {QStringLiteral("password"), tr("Password"), {}, true}});

    column = section(tr("Your QRZ logbook"), runsOnCore(isRemote()));
    m_logbook = strip(column, kLogbook);
    m_key = signInForm(column, kLogbook, {{QStringLiteral("key"), tr("Logbook key"), {}, true}});
    words(column, QStringLiteral("qrzKeyHelp"),
          tr("The key is on your logbook's Settings page on QRZ.com. It is not your password, and it needs a QRZ subscription."));
    m_other = new QWidget(column->parentWidget());
    auto* const other = new QHBoxLayout(m_other);
    other->setContentsMargins(0, 0, 0, 0);
    m_otherWords = makeLabel(QStringLiteral("qrzOtherWords"), 12, Style::kAmberText, m_other);
    m_otherWords->setWordWrap(true);
    other->addWidget(m_otherWords, 1);
    m_accept = button(other, QStringLiteral("qrzAccept"), tr("Yes, use this logbook"));
    m_other->hide();
    column->addWidget(m_other);
    m_send = sendSwitch(column, kLogbook, tr("Send new contacts"), tr("As soon as you log them. Corrections and deletions are not sent to QRZ."));
    m_nightly = new ServiceSwitch(QStringLiteral("qrzNightly"), tr("Bring back confirmations every night"),
                                  tr("They do not count for DXCC."), column->parentWidget());
    column->addWidget(m_nightly);
    auto* const line = new QHBoxLayout;
    line->setSpacing(6);
    m_retry = button(line, QStringLiteral("qrzRetry"), tr("Try again now"));
    m_check = button(line, QStringLiteral("qrzCheck"), tr("Check for confirmations"));
    m_compare = button(line, QStringLiteral("qrzPanel"), tr("Compare the two logs…"));
    line->addStretch(1);
    column->addLayout(line);
    m_checked = words(column, QStringLiteral("qrzChecked"));
    m_said = words(column, QStringLiteral("qrzSaid"), {}, false);
    m_said->hide();

    const auto change = [this](const QString& what, const QJsonObject& more) {
        ask(kLogbook, what, more, [this](const QJsonObject& answer) {
            const bool ok = answer.value("ok").toBool();
            setWords(m_said, ok ? QString() : reasonIn(answer));
            m_said->setVisible(!ok);
            if (!ok) { refresh(); }
            askAgain();
        });
    };
    connect(m_accept, &QPushButton::clicked, this, [change] { change(QStringLiteral("set"), {{"acceptCallsign", true}}); });
    connect(m_nightly, &ServiceSwitch::pressed, this, [change](bool on) { change(QStringLiteral("set"), {{"confirmations", on}}); });
    connect(m_retry, &QPushButton::clicked, this, [change] { change(QStringLiteral("retry"), {}); });
    connect(m_check, &QPushButton::clicked, this, [change] { change(QStringLiteral("checkConfirmations"), {}); });
    connect(m_compare, &QPushButton::clicked, this, [this] { emit panelWanted(kLogbook); });
    refresh();
}

void QrzPage::refresh()
{
    showStrip(m_lookups, kLookups, tr("Signed in. Names, places and photos are filled in on every device."),
              tr("Fills in names, places and photos as you type a callsign."));
    showForm(m_user, kLookups);
    const QJsonObject json = stateOf(kLogbook);
    const QString callsign = json.value("callsign").toString();
    showStrip(m_logbook, kLogbook, callsign.isEmpty() ? tr("The key works.") : tr("Connected to the logbook of %1 on QRZ.").arg(callsign),
              tr("Sends contacts to your QRZ logbook and brings back what is only there."));
    showForm(m_key, kLogbook);
    const bool other = json.value("otherCallsign").toBool();
    m_other->setVisible(other);
    setWords(m_otherWords, tr("This key is for the logbook of %1, which is not your station's callsign. Nothing is sent or read "
                              "until you say so.").arg(callsign));
    const bool signedIn = json.value("signedIn").toBool();
    const QString why = !blocked(kLogbook).isEmpty() ? blocked(kLogbook) : !signedIn ? tr("Enter the logbook key first.")
        : other ? tr("Say first whether to use this logbook.") : QString();
    disable(m_accept, blocked(kLogbook));
    m_send->set(json.value("enabled").toBool());
    m_send->setBlocked(why);
    m_nightly->set(json.value("nightly").toBool());
    m_nightly->setBlocked(why);
    disable(m_retry, why);
    disable(m_check, why);
    // The panel asks about another callsign's logbook itself.
    disable(m_compare, other ? blocked(kLogbook) : why);
    const QString last = when(json.value("confirmationsAt").toString());
    setWords(m_checked, last.isEmpty() ? QString() : tr("Confirmations were last read %1.").arg(last));
    m_checked->setVisible(!last.isEmpty());
}

} // namespace NereusSDR
