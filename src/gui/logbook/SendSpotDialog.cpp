// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original sending of spots.
#include "SendSpotDialog.h"

#include "LogbookLook.h"
#include "core/SpotSourceHost.h"
#include "core/logbook/ParkNames.h"
#include "core/logbook/SpotSender.h"
#include "core/logbook/SummitList.h"
#include "models/logbook/LogbookAccess.h"
#include "models/logbook/PlaceNames.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QLineEdit>
#include <QUrl>
#include <QVBoxLayout>

#include <cmath>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

QString mayHaveGone(const QString& why)
{
    return QString(why + u' ' + SendSpotDialog::tr("The spot may have been sent.")).trimmed();
}

QString notOffered() { return SendSpotDialog::tr("This Core does not offer sending spots."); }

} // namespace

SendSpotDialog::SendSpotDialog(const Ways& ways, const Station& station, QWidget* parent)
    : QDialog(parent), m_logbook(ways.logbook), m_sources(ways.sources), m_places(ways.places), m_ways(ways)
{
    setObjectName(QStringLiteral("sendSpot"));
    setWindowTitle(station.call.trimmed().isEmpty() ? tr("Send a spot") : tr("Spot %1").arg(station.call.trimmed().toUpper()));
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QDialog#sendSpot { background: %1; }").arg(Style::kAppBg), this));
    setMinimumWidth(460);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(14, 12, 14, 12);
    column->setSpacing(10);

    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(3);
    grid->setColumnStretch(0, 3);
    grid->setColumnStretch(1, 3);
    grid->setColumnStretch(2, 2);
    m_call = addField(grid, 0, 0, 1, QStringLiteral("spotCall"), tr("Callsign"), station.call.trimmed().toUpper());
    m_mhz = addField(grid, 0, 1, 1, QStringLiteral("spotMhz"), tr("MHz"),
                     station.hz > 0 ? QString::number(static_cast<double>(station.hz) / 1.0e6, 'f', 4) : QString());
    m_mode = addField(grid, 0, 2, 1, QStringLiteral("spotMode"), tr("Mode"), station.mode);
    m_reference = addField(grid, 2, 0, 3, QStringLiteral("spotReference"), tr("Park or summit"), station.reference);
    m_reference->setPlaceholderText(tr("US-0001 or W1/AM-001"));
    column->addLayout(grid);
    m_named = makeLabel(QStringLiteral("spotNamed"), 12, Style::kGreenText, this);
    m_named->setWordWrap(true);
    column->addWidget(m_named);
    auto* more = new QGridLayout;
    more->setVerticalSpacing(3);
    // What helps others to find it. A comment for the operator's own log is not
    // for everyone, so that one is not here.
    const QString helps = QString(station.mode + u' ' + station.reference).trimmed();
    m_comment = addField(more, 0, 0, 1, QStringLiteral("spotComment"), tr("Comment"),
                         helps.size() <= SpotSender::kMostComment ? helps : station.mode);
    m_count = makeLabel(QStringLiteral("spotCount"), 11, Style::kTextSecondary, this);
    more->addWidget(m_count, 0, 0, Qt::AlignRight);
    column->addLayout(more);

    QLabel* const heading = makeLabel(QStringLiteral("spotLineTitle"), 12, Style::kTextSecondary, this);
    heading->setText(tr("This is what goes out"));
    column->addWidget(heading);
    m_line = makeLabel(QStringLiteral("spotLine"), 14, Style::kAmberText, this, false, true);
    m_line->setWordWrap(true);
    m_line->setAccessibleName(tr("This is what goes out"));
    m_line->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    m_line->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QLabel { background: %1; border: 1px solid %2; border-radius: 3px; color: %3; padding: 7px 9px; }")
            .arg(Style::kInsetBg, Style::kBorderSubtle, Style::kAmberText), m_line));
    column->addWidget(m_line);

    m_send = addPlace(column, QStringLiteral("cluster"), tr("DX cluster"),
                      tr("Everyone watching the cluster sees it, with your callsign"), tr("Send spot"));
    m_send->setStyleSheet(m_send->styleSheet() + WorkspacePreview::lookQss(
        QStringLiteral("QPushButton:enabled { background: %1; color: %2; border: 1px solid %3; }")
            .arg(Style::kGreenBg, Style::kTextPrimary, Style::kGreenBorder), m_send));
    m_pota = addPlace(column, QStringLiteral("pota"), tr("POTA"), QString(), tr("Copy and open POTA"));
    m_sota = addPlace(column, QStringLiteral("sota"), tr("SOTAwatch"), QString(), tr("Copy and open SOTAwatch"));

    m_status = makeLabel(QStringLiteral("spotStatus"), 13, Style::kTextPrimary, this);
    m_status->setWordWrap(true);
    column->addWidget(m_status);
    column->addStretch();
    auto* last = new QHBoxLayout;
    m_hub = makeButton(QStringLiteral("spotHub"), tr("Open Spot Hub"), this);
    last->addWidget(m_hub);
    last->addStretch();
    QPushButton* const close = makeButton(QStringLiteral("spotClose"), tr("Close"), this);
    last->addWidget(close);
    column->addLayout(last);
    // Enter is for the fields. A spot only goes with a press on its button.
    for (QPushButton* const button : findChildren<QPushButton*>()) {
        button->setAutoDefault(false);
        button->setDefault(false);
    }

    connect(m_send, &QPushButton::clicked, this, &SendSpotDialog::send);
    connect(m_pota, &QPushButton::clicked, this, [this] { openPage(QStringLiteral("pota")); });
    connect(m_sota, &QPushButton::clicked, this, [this] { openPage(QStringLiteral("sota")); });
    connect(close, &QPushButton::clicked, this, &QDialog::close);
    connect(m_hub, &QPushButton::clicked, this, [this] {
        if (m_ways.openSpotHub) { m_ways.openSpotHub(); }
    });
    for (QLineEdit* const field : {m_call, m_mhz, m_mode, m_reference, m_comment}) {
        connect(field, &QLineEdit::textChanged, this, [this] {
            m_said.clear();
            refresh();
        });
    }
    if (m_logbook) { connect(m_logbook, &LogbookAccess::stateChanged, this, &SendSpotDialog::refresh); }
    if (m_sources) { connect(m_sources, &SpotSourceHost::sourcesChanged, this, &SendSpotDialog::refresh); }
    if (m_places) { connect(m_places, &PlaceNames::changed, this, &SendSpotDialog::refresh); }
    refresh();
}

QLineEdit* SendSpotDialog::addField(QGridLayout* grid, int row, int column, int span, const QString& name,
                                    const QString& title, const QString& text)
{
    QLabel* const caption = makeLabel(name + QStringLiteral("Title"), 12, Style::kTextSecondary, this);
    caption->setText(title);
    auto* edit = new QLineEdit(text, this);
    edit->setObjectName(name);
    edit->setAccessibleName(title);
    edit->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kLineEditStyle), edit));
    caption->setBuddy(edit);
    grid->addWidget(caption, row, column, 1, span);
    grid->addWidget(edit, row + 1, column, 1, span);
    return edit;
}

QPushButton* SendSpotDialog::addPlace(QVBoxLayout* column, const QString& name, const QString& title, const QString& does,
                                      const QString& button)
{
    auto* row = new QHBoxLayout;
    row->setSpacing(10);
    auto* words = new QVBoxLayout;
    words->setSpacing(1);
    QLabel* const head = makeLabel(name + QStringLiteral("Title"), 13, Style::kTextPrimary, this, true);
    head->setText(title);
    QLabel* const text = makeLabel(name + QStringLiteral("Words"), 12, Style::kTextSecondary, this);
    text->setText(does);
    text->setWordWrap(true);
    words->addWidget(head);
    words->addWidget(text);
    row->addLayout(words, 1);
    QPushButton* const press = makeButton(name + QStringLiteral("Button"), button, this);
    row->addWidget(press, 0, Qt::AlignVCenter);
    column->addLayout(row);
    return press;
}

qint64 SendSpotDialog::hz() const
{
    bool ok = false;
    const double mhz = m_mhz->text().trimmed().replace(u',', u'.').toDouble(&ok);
    return ok && std::isfinite(mhz) && mhz > 0.0 && mhz < 1.0e6 ? std::llround(mhz * 1.0e6) : 0;
}

QString SendSpotDialog::line() const { return SpotSender::clusterLine(m_call->text(), hz(), m_comment->text()); }

QString SendSpotDialog::clusterProblem() const
{
    if (!m_logbook) { return tr("The logbook is not open, and it sends the spots."); }
    if (m_notOffered || m_logbook->state() == LogbookAccess::State::NeedsNewerCore) { return notOffered(); }
    if (m_logbook->state() != LogbookAccess::State::Ready) { return m_logbook->unavailableReason(); }
    if (!m_sources || m_sources->state(SpotSourceHost::kDxCluster) != SpotSourceHost::kConnected) {
        return tr("The DX cluster is not connected.");
    }
    return {};
}

QString SendSpotDialog::problem() const
{
    if (const QString why = SpotSender::problem(m_call->text(), hz(), m_comment->text()); !why.isEmpty()) { return why; }
    return clusterProblem();
}

void SendSpotDialog::refresh()
{
    const QString said = SpotSender::problem(m_call->text(), hz(), m_comment->text());
    setWords(m_line, said.isEmpty() ? line() : tr("Nothing so far. %1").arg(said));
    setWords(m_count, tr("%1 of %2 characters").arg(m_comment->text().trimmed().size()).arg(SpotSender::kMostComment));
    for (QLineEdit* const field : {m_call, m_mhz, m_mode, m_reference, m_comment}) { field->setEnabled(!m_sending); }

    const QString no = clusterProblem();
    QLabel* const cluster = findChild<QLabel*>(QStringLiteral("clusterWords"));
    const bool again = !m_sentLine.isEmpty() && m_sentLine == line();
    setWords(cluster, !no.isEmpty() ? no : again ? tr("This spot has been sent. Change it to send another.")
                                                 : tr("Everyone watching the cluster sees it, with your callsign"));
    m_send->setEnabled(problem().isEmpty() && !m_sending && !again);
    m_send->setToolTip(problem());
    m_send->setText(m_sending ? tr("Sending…") : tr("Send spot"));
    // Where the cluster is turned on.
    m_hub->setVisible(static_cast<bool>(m_ways.openSpotHub));

    const QString reference = m_reference->text().trimmed();
    const QString park = ParkNames::parksIn(reference);
    const QString summit = SummitList::summitIn(reference);
    const QString station = SpotSender::problem(m_call->text(), hz(), {});
    const auto page = [&](const char* name, QPushButton* button, const QString& found, const QString& program, const QString& needs) {
        const QString why = found.isEmpty() ? needs : station;
        button->setEnabled(why.isEmpty());
        setWords(findChild<QLabel*>(QLatin1String(name)),
                 why.isEmpty() ? tr("Copies the details and opens the %1 page. You enter them there.").arg(program) : why);
    };
    page("potaWords", m_pota, park, tr("POTA"), tr("Needs a park, such as US-0001."));
    page("sotaWords", m_sota, summit, tr("SOTAwatch"), tr("Needs a summit, such as W1/AM-001."));
    const QString named = reference.isEmpty() ? QString()
        : park.isEmpty() && summit.isEmpty()  ? tr("This does not look like a park or a summit.")
        : m_places                            ? m_places->words(park, summit)
                                              : PlaceNames::shortWords(park, summit);
    setWords(m_named, named);
    m_named->setVisible(!named.isEmpty());

    setWords(m_status, m_said);
    m_status->setVisible(!m_said.isEmpty());
    m_status->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QLabel { color: %1; background: transparent; }")
            .arg(QLatin1String(m_good ? Style::kGreenText : Style::kAmberText)), m_status));
}

void SendSpotDialog::say(const QString& words, bool good)
{
    m_said = words;
    m_good = good;
    refresh();
}

void SendSpotDialog::send()
{
    if (m_sending || !problem().isEmpty()) { return; }
    const QString call = m_call->text().trimmed().toUpper();
    const QString line = this->line();
    m_sending = true;
    say(tr("Sending…"), true);
    // Once. Whatever comes of it, it is not sent again by itself.
    m_logbook->ask({{"type", "spot"}, {"call", call}, {"hz", hz()}, {"comment", m_comment->text().trimmed()},
                    {"to", QJsonArray{"cluster"}}},
                   [self = QPointer<SendSpotDialog>(this), tell = m_ways.tell, call, line](const QJsonObject& reply) {
        const bool open = self && self->isVisible();
        if (open) {
            self->sent(call, line, reply);
            return;
        }
        if (!tell) { return; }
        const QJsonObject result = reply.value("results").toArray().at(0).toObject();
        const bool ok = reply.value("ok").toBool() && result.value("ok").toBool();
        const QString why = result.value("text").toString().isEmpty() ? reply.value("reason").toString()
                                                                      : result.value("text").toString();
        tell(ok ? SendSpotDialog::tr("Spot of %1 sent to the DX cluster.").arg(call)
                 : SendSpotDialog::tr("Spot of %1: %2")
                       .arg(call, reply.value("unanswered").toBool() ? mayHaveGone(why)
                                : reply.value("unknown").toBool()    ? notOffered()
                                                                     : why), ok);
    });
}

void SendSpotDialog::sent(const QString& call, const QString& line, const QJsonObject& reply)
{
    m_sending = false;
    const QJsonObject result = reply.value("results").toArray().at(0).toObject();
    if (reply.value("ok").toBool() && result.value("ok").toBool()) {
        m_sentLine = line;
        say(tr("Spot of %1 sent to the DX cluster.").arg(call), true);
    } else if (reply.value("ok").toBool()) {
        const QString why = result.value("text").toString();
        say(why.isEmpty() ? mayHaveGone(tr("The Core did not say what became of it.")) : why, false);
    } else if (reply.value("unknown").toBool()) {
        m_notOffered = true;
        say(notOffered(), false);
    } else if (reply.value("unanswered").toBool()) {
        say(mayHaveGone(reply.value("reason").toString()), false);
    } else {
        say(reply.value("reason").toString(), false);
    }
}

void SendSpotDialog::openPage(const QString& kind)
{
    const bool summit = kind == u"sota";
    const QString found = summit ? SummitList::summitIn(m_reference->text()) : ParkNames::parksIn(m_reference->text());
    if (found.isEmpty() || !SpotSender::problem(m_call->text(), hz(), {}).isEmpty()) { return; }
    QGuiApplication::clipboard()->setText(
        SpotSender::pageDetails(kind, m_call->text(), hz(), m_mode->text(), found, m_comment->text()));
    const QUrl address(SpotSender::pageAddress(kind));
    const bool opened = m_ways.openPage ? m_ways.openPage(address) : QDesktopServices::openUrl(address);
    const QString program = summit ? tr("SOTAwatch") : tr("POTA");
    say(opened ? tr("Copied. Paste it on the %1 page.").arg(program)
               : tr("Copied. The browser did not open, so go to %1 yourself.").arg(address.host()), opened);
}

} // namespace NereusSDR
