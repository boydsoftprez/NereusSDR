// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#include "WsjtxPage.h"

#include "core/AppSettings.h"
#include "core/logbook/ServiceQueue.h"
#include "core/logbook/WsjtxLogging.h"
#include "gui/logbook/LogbookLook.h"
#include "models/RadioModel.h"

#include <QClipboard>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QSignalBlocker>

namespace NereusSDR {

using namespace LogbookLook;
using Look = ServiceStrip::Look;

namespace {
constexpr auto kAddress = "WsjtxAddress";
constexpr auto kPort = "WsjtxPort";
constexpr auto kUsual = "224.0.0.1"; // Several programs on one computer can hear it.
constexpr auto kAnyone = "0.0.0.0";
constexpr int kUsualPort = 2237;
} // namespace

WsjtxPage::WsjtxPage(RadioModel* model, QWidget* parent)
    : ServicePage(tr("WSJT-X"), model, {}, parent), m_wsjtx(model ? model->findChild<WsjtxLogging*>() : nullptr)
{
    const AppSettings& settings = AppSettings::instance();
    QVBoxLayout* column = section(tr("Connection"), runsHere(isRemote()));
    m_strip = strip(column, QStringLiteral("wsjtx"));
    m_listen = new ServiceSwitch(QStringLiteral("wsjtxListen"), tr("Listen for WSJT-X"),
                                 tr("Its finished contacts come here, and its decodes show on the panadapter."), column->parentWidget());
    column->addWidget(m_listen);
    auto* line = new QHBoxLayout;
    line->setSpacing(6);
    QLabel* const where = makeLabel(QStringLiteral("fieldLabel"), 12, Style::kTextSecondary, this);
    where->setText(tr("WSJT-X runs on"));
    line->addWidget(where);
    const QString here = thisMachine();
    m_here = button(line, QStringLiteral("wsjtxHere"), QString(here.left(1).toUpper() + here.mid(1)));
    m_there = button(line, QStringLiteral("wsjtxElsewhere"), tr("Another computer"));
    for (QPushButton* const one : {m_here, m_there}) { one->setCheckable(true); }
    line->addStretch(1);
    column->addLayout(line);
    line = new QHBoxLayout;
    line->setSpacing(6);
    const auto name = [this, &line](const QString& text) {
        QLabel* const label = makeLabel(QStringLiteral("fieldLabel"), 12, Style::kTextSecondary, this);
        label->setText(text);
        line->addWidget(label);
    };
    name(tr("Listen on"));
    m_address = new QLineEdit(settings.value(QLatin1String(kAddress), QLatin1String(kUsual)).toString(), this);
    m_address->setObjectName(QStringLiteral("wsjtxAddress"));
    m_address->setAccessibleName(tr("Listen on"));
    dressField(m_address);
    m_address->setMaximumWidth(160);
    line->addWidget(m_address);
    name(tr("Port"));
    m_port = new QLineEdit(settings.value(QLatin1String(kPort), kUsualPort).toString(), this);
    m_port->setObjectName(QStringLiteral("wsjtxPort"));
    m_port->setAccessibleName(tr("Port"));
    m_port->setValidator(new QIntValidator(1, 65535, m_port));
    dressField(m_port);
    m_port->setMaximumWidth(80);
    line->addWidget(m_port);
    m_use = button(line, QStringLiteral("wsjtxUse"), tr("Save"), true);
    line->addStretch(1);
    column->addLayout(line);
    m_said = words(column, QStringLiteral("wsjtxSaid"), {}, false);
    m_said->hide();

    column = section(tr("In WSJT-X"));
    words(column, QStringLiteral("wsjtxHelp"), tr("Open Settings, then Reporting, and set these two:"));
    auto* const grid = new QGridLayout;
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(5);
    const auto copied = [this, grid](int row, const QString& what, const QString& id) {
        QLabel* const label = makeLabel(QStringLiteral("fieldLabel"), 12, Style::kTextSecondary, this);
        label->setText(what);
        grid->addWidget(label, row, 0);
        QLabel* const value = makeLabel(id, 13, Style::kTextPrimary, this, true, true);
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        grid->addWidget(value, row, 1);
        QPushButton* const copy = makeButton(id + QStringLiteral("Copy"), tr("Copy"), this);
        copy->setAutoDefault(false);
        copy->setAccessibleName(tr("Copy %1").arg(what));
        connect(copy, &QPushButton::clicked, this, [value] { QGuiApplication::clipboard()->setText(value->text()); });
        grid->addWidget(copy, row, 2);
        return value;
    };
    m_server = copied(0, tr("UDP Server"), QStringLiteral("wsjtxServer"));
    m_serverPort = copied(1, tr("UDP Server port number"), QStringLiteral("wsjtxServerPort"));
    grid->setColumnStretch(3, 1);
    column->addLayout(grid);
    m_serverHelp = words(column, QStringLiteral("wsjtxServerHelp"));

    column = section(tr("Finished contacts"));
    m_automatic = new ServiceSwitch(QStringLiteral("wsjtxAutomatic"), tr("Log them by themselves"),
                                    tr("A callsign you logged a few minutes ago waits for you either way."), column->parentWidget());
    column->addWidget(m_automatic);
    m_notice = words(column, QStringLiteral("wsjtxNotice"), {}, false);

    const QHostAddress saved(m_address->text());
    m_elsewhere = saved == QHostAddress(QHostAddress::AnyIPv4);
    connect(m_here, &QPushButton::clicked, this, [this] {
        m_elsewhere = false;
        if (QHostAddress(m_address->text()) == QHostAddress(QHostAddress::AnyIPv4)) { m_address->setText(QLatin1String(kUsual)); }
        refresh();
    });
    connect(m_there, &QPushButton::clicked, this, [this] {
        m_elsewhere = true;
        m_address->setText(QLatin1String(kAnyone));
        refresh();
    });
    connect(m_address, &QLineEdit::textEdited, this, &WsjtxPage::refresh);
    connect(m_port, &QLineEdit::textEdited, this, &WsjtxPage::refresh);
    connect(m_use, &QPushButton::clicked, this, [this] { listen(true); });
    connect(m_listen, &ServiceSwitch::pressed, this, &WsjtxPage::listen);
    connect(m_automatic, &ServiceSwitch::pressed, this, [this](bool on) {
        if (m_wsjtx) { m_wsjtx->setAutomatic(on); }
    });
    if (m_wsjtx) { connect(m_wsjtx, &WsjtxLogging::changed, this, &WsjtxPage::refresh); }
    refresh();
}

void WsjtxPage::listen(bool on)
{
    if (!m_wsjtx) { return; }
    if (!on) {
        m_wsjtx->setListening(false);
        refresh();
        return;
    }
    const QHostAddress address(m_address->text().trimmed());
    const bool hasAddress = address.protocol() == QAbstractSocket::IPv4Protocol;
    if (!hasAddress || !m_port->hasAcceptableInput()) {
        setWords(m_said, hasAddress ? tr("Enter a port from 1 to 65535.")
                                    : tr("Enter an address with four numbers, such as %1.").arg(QLatin1String(kUsual)));
        m_said->show();
        m_listen->set(m_wsjtx->isListening());
        return;
    }
    m_said->hide();
    // It reads both when it starts.
    if (m_wsjtx->isListening()) { m_wsjtx->setListening(false); }
    AppSettings::instance().setValue(QLatin1String(kAddress), address.toString());
    AppSettings::instance().setValue(QLatin1String(kPort), m_port->text().toInt());
    m_wsjtx->setListening(true);
    refresh();
}

QString WsjtxPage::ownAddress()
{
    for (const QNetworkInterface& one : QNetworkInterface::allInterfaces()) {
        const auto flags = one.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp) || flags.testFlag(QNetworkInterface::IsLoopBack)
            || flags.testFlag(QNetworkInterface::IsPointToPoint)) { continue; }
        for (const QNetworkAddressEntry& entry : one.addressEntries()) {
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !entry.ip().isLinkLocal()) { return entry.ip().toString(); }
        }
    }
    return {};
}

void WsjtxPage::refresh()
{
    const QString none = m_wsjtx ? QString() : tr("There is no log in this window.");
    m_here->setChecked(!m_elsewhere);
    m_there->setChecked(m_elsewhere);
    if (!m_wsjtx) {
        m_strip->tell(Look::Off, tr("Not available now"), none);
    } else {
        using Hearing = WsjtxLogging::Hearing;
        const Hearing hearing = m_wsjtx->hearing();
        const bool wanted = m_wsjtx->isListening();
        const QString status = m_wsjtx->statusText();
        const qsizetype end = status.indexOf(QStringLiteral(". "));
        const QString title = end < 0 ? status : status.left(end + 1);
        QString more = end < 0 ? QString() : status.mid(end + 2);
        if (hearing == Hearing::NotHeardYet) { more = tr("Open WSJT-X and match the two settings shown below."); }
        if (hearing == Hearing::Off && !wanted) { more = tr("Logs your finished FT8 and FT4 contacts."); }
        m_strip->tell(hearing == Hearing::Heard ? Look::Working : hearing == Hearing::NotHeardYet ? Look::Busy
                      : wanted ? Look::Broken : Look::Off, title, more);
        m_listen->set(wanted);
        m_automatic->set(m_wsjtx->isAutomatic());
    }
    m_listen->setBlocked(none);
    m_automatic->setBlocked(none);
    disable(m_use, none);
    const QString own = m_elsewhere ? ownAddress() : m_address->text().trimmed();
    setWords(m_server, own.isEmpty() ? tr("The address of %1").arg(thisMachine()) : own);
    setWords(m_serverPort, m_port->text());
    setWords(m_serverHelp, m_elsewhere ? tr("The address is %1's, as the other computer sees it. Its firewall has to let the port in.").arg(thisMachine())
                                       : QString());
    m_serverHelp->setVisible(m_elsewhere);
    const QString notice = m_wsjtx ? m_wsjtx->notice() : QString();
    setWords(m_notice, notice);
    m_notice->setVisible(!notice.isEmpty());
}

} // namespace NereusSDR
