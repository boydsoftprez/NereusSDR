// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#include "SpotsPage.h"

#include "core/AppSettings.h"
#include "core/SpotSourceHost.h"
#include "core/logbook/ServiceQueue.h"
#include "core/logbook/SummitList.h"
#include "gui/logbook/LogbookLook.h"
#include "models/RadioModel.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/PlaceNames.h"

#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QLocale>

namespace NereusSDR {

using namespace LogbookLook;
using Look = ServiceStrip::Look;

namespace {
// As the Spot Hub has them.
constexpr auto kHost = "DxClusterHost";
constexpr auto kPort = "DxClusterPort";
constexpr auto kCall = "DxClusterCallsign";
constexpr auto kAutomatic = "DxClusterAutoConnect";
constexpr auto kUsualHost = "dxc.nc7j.com";
constexpr int kUsualPort = 7300;
} // namespace

SpotsPage::SpotsPage(RadioModel* model, QWidget* parent)
    : ServicePage(tr("Spots"), model, {QStringLiteral("pota"), QStringLiteral("sota")}, parent)
{
    const AppSettings& settings = AppSettings::instance();
    SpotSourceHost* const host = model ? model->spotSourceHost() : nullptr;
    QVBoxLayout* column = section(tr("DX cluster"), runsOnCore(isRemote()));
    m_cluster = strip(column, QStringLiteral("cluster"));
    auto* const form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignLeft);
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(6);
    const auto field = [this, form](const QString& name, const QString& label, QWidget* edit) {
        QLabel* const words = makeLabel(QStringLiteral("fieldLabel"), 12, Style::kTextSecondary, this);
        words->setText(label);
        words->setMinimumWidth(110);
        edit->setObjectName(name);
        edit->setAccessibleName(label);
        form->addRow(words, edit);
    };
    m_host = new QLineEdit(settings.value(QLatin1String(kHost), QLatin1String(kUsualHost)).toString(), this);
    m_port = new QLineEdit(settings.value(QLatin1String(kPort), kUsualPort).toString(), this);
    m_port->setValidator(new QIntValidator(1, 65535, m_port));
    m_call = new QLineEdit(settings.value(QLatin1String(kCall), settings.value(QStringLiteral("User/Callsign"))).toString(), this);
    field(QStringLiteral("clusterHost"), tr("Server"), m_host);
    field(QStringLiteral("clusterPort"), tr("Port"), m_port);
    field(QStringLiteral("clusterCall"), tr("Sign in as"), m_call);
    for (QLineEdit* const edit : {m_host, m_call}) {
        dressField(edit);
        edit->setMaximumWidth(420);
        connect(edit, &QLineEdit::returnPressed, this, &SpotsPage::connectCluster);
    }
    dressField(m_port);
    m_port->setMaximumWidth(80);
    column->addLayout(form);
    auto* line = new QHBoxLayout;
    line->setSpacing(6);
    m_connect = button(line, QStringLiteral("clusterConnect"), tr("Save and connect"), true);
    m_disconnect = button(line, QStringLiteral("clusterDisconnect"), tr("Disconnect"));
    line->addStretch(1);
    column->addLayout(line);
    m_said = words(column, QStringLiteral("clusterSaid"), {}, false);
    m_said->hide();
    m_automatic = new ServiceSwitch(QStringLiteral("clusterAutomatic"), isRemote() ? tr("Connect by itself when the Core starts") : tr("Connect by itself when NereusSDR starts"), {},
                                    column->parentWidget());
    column->addWidget(m_automatic);

    column = section(tr("SOTAwatch"), runsOnCore(isRemote()));
    auto* const spots = new ServiceSwitch(QStringLiteral("sotaSpots"), tr("SOTAwatch spots"), {}, column->parentWidget());
    spots->setBlocked(SummitList::spotsReason());
    column->addWidget(spots);
    m_summits = words(column, QStringLiteral("sotaList"), {}, false);
    words(column, QStringLiteral("sotaHelp"),
          tr("Names summits in spots and in your log. Download the summits list, a file named summitslist.csv, from the SOTA website, "
             "then choose it here."));
    line = new QHBoxLayout;
    m_choose = button(line, QStringLiteral("sotaChoose"), tr("Choose summits file…"));
    line->addStretch(1);
    column->addLayout(line);
    m_summitsSaid = words(column, QStringLiteral("sotaSaid"), {}, false);
    m_summitsSaid->hide();

    column = section(tr("POTA"), runsOnCore(isRemote()));
    words(column, QStringLiteral("potaHelp"), tr("Uses your callsign. Nothing to set up."));
    m_parks = words(column, QStringLiteral("potaList"), {}, false);

    connect(m_connect, &QPushButton::clicked, this, &SpotsPage::connectCluster);
    connect(m_disconnect, &QPushButton::clicked, this, [host] { host->disconnectCluster(); });
    connect(m_automatic, &ServiceSwitch::pressed, this, [](bool on) {
        AppSettings::instance().setValue(QLatin1String(kAutomatic), on ? QStringLiteral("True") : QStringLiteral("False"));
    });
    connect(m_choose, &QPushButton::clicked, this, &SpotsPage::useSummits);
    if (host) {
        connect(host, &SpotSourceHost::sourcesChanged, this, &SpotsPage::refresh);
        connect(host, &SpotSourceHost::sourceRefused, this, [this](const QString& source, const QString& reason) {
            if (source != SpotSourceHost::kDxCluster) { return; }
            setWords(m_said, reason);
            m_said->show();
        });
    }
    refresh();
}

void SpotsPage::connectCluster()
{
    SpotSourceHost* const host = model() ? model()->spotSourceHost() : nullptr;
    if (!host || !m_connect->isEnabled()) { return; }
    const QString server = m_host->text().trimmed();
    const QString call = m_call->text().trimmed().toUpper();
    if (!m_port->hasAcceptableInput()) {
        setWords(m_said, tr("Enter a port from 1 to 65535."));
        m_said->show();
        return;
    }
    if (server.isEmpty() || call.isEmpty()) {
        setWords(m_said, tr("Enter the server and your callsign."));
        m_said->show();
        return;
    }
    m_said->hide();
    AppSettings& settings = AppSettings::instance();
    settings.setValue(QLatin1String(kHost), server);
    settings.setValue(QLatin1String(kPort), m_port->text().toInt());
    settings.setValue(QLatin1String(kCall), call);
    if (host->dxClusterState() != SpotSourceHost::kOff) { host->disconnectCluster(); }
    host->connectCluster(server, static_cast<quint16>(m_port->text().toInt()), call);
}

void SpotsPage::useSummits()
{
    ContactInProgress* const contact = model() ? model()->contactInProgress() : nullptr;
    PlaceNames* const places = contact ? contact->places() : nullptr;
    const QString path = places ? QFileDialog::getOpenFileName(this, tr("Choose the summits list"), {}, tr("Summits list (*.csv);;All files (*)"))
                                : QString();
    if (path.isEmpty()) { return; }
    m_choose->setEnabled(false);
    setWords(m_summitsSaid, tr("Reading the file…"));
    m_summitsSaid->show();
    places->useSummitsFile(path, [self = QPointer<SpotsPage>(this)](const QString& problem, int count) {
        if (!self) { return; }
        setWords(self->m_summitsSaid, !problem.isEmpty() ? problem
                                      : tr("Done. %1 summits are known now.").arg(QLocale(QLocale::English, QLocale::UnitedStates).toString(count)));
        self->askAgain();
        self->refresh();
    });
}

QString SpotsPage::listWords(const QString& service, const QString& one, const QString& many) const
{
    const QJsonObject json = stateOf(service);
    const QString problem = json.value("problem").toString();
    if (!problem.isEmpty()) { return problem; }
    return json.value("state").toString() == u"on"
        ? many.arg(QLocale(QLocale::English, QLocale::UnitedStates).toString(json.value("count").toInt())) : one;
}

void SpotsPage::refresh()
{
    const SpotSourceHost* const host = model() ? model()->spotSourceHost() : nullptr;
    const QString state = host ? host->dxClusterState() : SpotSourceHost::kOff;
    if (!host) {
        m_cluster->tell(Look::Off, tr("Not available now"), {});
    } else if (state == SpotSourceHost::kConnected) {
        m_cluster->tell(Look::Working, tr("Connected"), tr("Spots come in, and yours go out when you press Send."));
    } else if (state == SpotSourceHost::kConnecting) {
        m_cluster->tell(Look::Busy, tr("Connecting…"), {});
    } else if (state == SpotSourceHost::kError) {
        const QString problem = problemText(QStringLiteral("cluster"), ServiceProblem::NoAnswer, 0);
        m_cluster->tell(Look::Broken, tr("The DX cluster does not answer."), problem.section(QStringLiteral(". "), 1, 2) + u'.');
    } else {
        m_cluster->tell(Look::Off, tr("Not connected"), tr("Brings in spots and sends yours."));
    }
    disable(m_connect, host ? QString() : tr("There are no spots in this window."));
    disable(m_disconnect, state == SpotSourceHost::kOff ? tr("It is not connected.") : QString());
    m_automatic->set(AppSettings::instance().value(QLatin1String(kAutomatic), "False").toString() == u"True");
    const QString why = coreBlocked();
    setWords(m_summits, !why.isEmpty() ? why : listWords(QStringLiteral("sota"), tr("There is no list of summits."), tr("%1 summits are known.")));
    setWords(m_parks, !why.isEmpty() ? why : listWords(QStringLiteral("pota"), tr("There is no list of parks. The Core fetches it by itself."),
                                                       tr("%1 parks are known.")));
    disable(m_choose, why);
}

} // namespace NereusSDR
