// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#include "LogbookOverviewPage.h"

#include "core/SpotSourceHost.h"
#include "core/logbook/ServiceQueue.h"
#include "core/logbook/WsjtxLogging.h"
#include "gui/logbook/LogbookLook.h"
#include "gui/logbook/ServiceStates.h"
#include "models/RadioModel.h"
#include "models/logbook/LogbookAccess.h"

#include <QHBoxLayout>

namespace NereusSDR {

using namespace LogbookLook;
using Look = ServiceStrip::Look;

namespace {

// Those with a sign-in, which can be tried without changing anything.
const QStringList kTested{QStringLiteral("wavelog"), QStringLiteral("qrz"), QStringLiteral("qrzLogbook"),
                          QStringLiteral("eqsl"), QStringLiteral("lotw")};

Look lookOfOne(const QJsonObject& json)
{
    const QString state = json.value("state").toString();
    if (state == u"broken") { return Look::Broken; }
    if (!json.value("problem").toString().isEmpty()) { return Look::Waiting; }
    if (state == u"ok" || state == u"on" || state == u"waiting") { return Look::Working; }
    return Look::Off;
}

} // namespace

Look LogbookOverviewPage::lookOf(const QVector<QJsonObject>& states)
{
    Look out = Look::Off;
    for (const QJsonObject& json : states) {
        const Look one = lookOfOne(json);
        if (one == Look::Broken || out == Look::Broken) {
            out = Look::Broken;
        } else if (one == Look::Waiting || out == Look::Waiting) {
            out = Look::Waiting;
        } else if (one == Look::Working) {
            out = one;
        }
    }
    return out;
}

LogbookOverviewPage::LogbookOverviewPage(RadioModel* model, QWidget* parent)
    : ServicePage(tr("Logbook services"), model, kTested, parent), m_wsjtx(model ? model->findChild<WsjtxLogging*>() : nullptr)
{
    auto* const top = new QHBoxLayout;
    m_summary = makeLabel(QStringLiteral("overviewSummary"), 13, Style::kTextPrimary, this);
    m_summary->setWordWrap(true);
    top->addWidget(m_summary, 1);
    m_testAll = button(top, QStringLiteral("overviewTestAll"), tr("Test everything"));
    connect(m_testAll, &QPushButton::clicked, this, &LogbookOverviewPage::testAll);
    addContent(top);
    const struct {
        const char* page;
        const char* does;
        QStringList services;
        bool here;
    } rows[]{
        {"Wavelog", QT_TR_NOOP("Your online log. Changes go both ways."), {QStringLiteral("wavelog")}, false},
        {"QRZ", QT_TR_NOOP("Fills in names, places and photos, and keeps your QRZ logbook up to date."),
         {QStringLiteral("qrz"), QStringLiteral("qrzLogbook")}, false},
        {"LoTW", QT_TR_NOOP("ARRL confirmations, for DXCC and Worked All States."), {QStringLiteral("lotw")}, true},
        {"eQSL", QT_TR_NOOP("Sends and collects electronic QSL cards."), {QStringLiteral("eqsl")}, false},
        {"WSJT-X", QT_TR_NOOP("Logs your finished FT8 and FT4 contacts."), {QStringLiteral("wsjtx")}, true},
        {"Spots", QT_TR_NOOP("Brings in spots and sends yours."), {QStringLiteral("cluster")}, false},
    };
    for (const auto& one : rows) {
        const QString page = QString::fromLatin1(one.page);
        auto* const box = new QWidget(this);
        box->setObjectName(QStringLiteral("overview") + page);
        auto* const line = new QHBoxLayout(box);
        line->setContentsMargins(0, 7, 0, 7);
        line->setSpacing(10);
        auto* const dot = new QLabel(box);
        dot->setFixedSize(9, 9);
        line->addWidget(dot);
        auto* const about = new QVBoxLayout;
        about->setSpacing(1);
        auto* const head = new QHBoxLayout;
        head->setSpacing(8);
        QLabel* const name = makeLabel(QStringLiteral("serviceName"), 13, Style::kTextPrimary, box, true);
        name->setText(page);
        head->addWidget(name);
        QLabel* const where = makeLabel(QStringLiteral("runsOn"), 12, Style::kTextSecondary, box);
        where->setText(one.here ? runsHere(isRemote()) : runsOnCore(isRemote()));
        head->addWidget(where);
        head->addStretch(1);
        about->addLayout(head);
        QLabel* const does = makeLabel(QStringLiteral("serviceDoes"), 12, Style::kTextSecondary, box);
        does->setText(tr(one.does));
        does->setWordWrap(true);
        about->addWidget(does);
        QLabel* const state = makeLabel(QStringLiteral("serviceState"), 12, Style::kTextPrimary, box);
        state->setWordWrap(true);
        about->addWidget(state);
        line->addLayout(about, 1);
        QPushButton* const open = button(line, QStringLiteral("overviewOpen") + page, tr("Open"));
        open->setAccessibleName(tr("Open %1").arg(page));
        connect(open, &QPushButton::clicked, this, [this, page] { emit pageWanted(page); });
        addContent(box);
        m_rows.append({page, one.services, dot, state, open});
    }
    if (m_wsjtx) { connect(m_wsjtx, &WsjtxLogging::changed, this, &LogbookOverviewPage::refresh); }
    if (model && model->spotSourceHost()) {
        connect(model->spotSourceHost(), &SpotSourceHost::sourcesChanged, this, &LogbookOverviewPage::refresh);
    }
    refresh();
}

QVector<QJsonObject> LogbookOverviewPage::statesOf(const Row& row) const
{
    if (row.page == u"WSJT-X") {
        if (!m_wsjtx || !m_wsjtx->isListening()) { return {}; }
        const bool silent = m_wsjtx->problem() != ServiceProblem::None;
        return {QJsonObject{{"state", "ok"}, {"problem", silent ? m_wsjtx->statusText() : m_wsjtx->notice()}}};
    }
    if (row.page == u"Spots") {
        const RadioModel* const radio = const_cast<LogbookOverviewPage*>(this)->model();
        const SpotSourceHost* const host = radio ? radio->spotSourceHost() : nullptr;
        if (!host || host->dxClusterState() == SpotSourceHost::kOff) { return {}; }
        if (host->dxClusterState() == SpotSourceHost::kError) {
            return {QJsonObject{{"state", "broken"}, {"problem", problemText(QStringLiteral("cluster"), ServiceProblem::NoAnswer, 0)}}};
        }
        return {QJsonObject{{"state", "ok"}}};
    }
    QVector<QJsonObject> out;
    for (const QString& service : row.services) { out.append(stateOf(service)); }
    return out;
}

void LogbookOverviewPage::refresh()
{
    const QString why = coreBlocked();
    int setUp = 0;
    int bad = 0;
    for (const Row& row : std::as_const(m_rows)) {
        const bool here = row.page == u"WSJT-X";
        const QVector<QJsonObject> states = statesOf(row);
        const Look look = !why.isEmpty() && !here ? Look::Off : lookOf(states);
        setUp += look != Look::Off;
        bad += look == Look::Broken || look == Look::Waiting;
        const QString color = ServiceStrip::colour(look).name();
        row.dot->setStyleSheet(QStringLiteral("background: %1; border-radius: 4px;").arg(color));
        QStringList words;
        for (qsizetype i = 0; i < states.size() && (why.isEmpty() || here); ++i) {
            const QString service = row.services.value(i);
            const QString problem = states.at(i).value("problem").toString();
            const int waiting = states.at(i).value("waiting").toInt();
            const QString said = m_said.value(service);
            if (!problem.isEmpty()) {
                words << problem;
            } else if (waiting > 0) {
                words << (waiting == 1 ? tr("%1: 1 contact is waiting to go.").arg(serviceName(service))
                                       : tr("%1: %2 are waiting to go.").arg(serviceName(service), contacts(waiting)));
            }
            if (!said.isEmpty() && said != problem) { words << said; }
        }
        if (words.isEmpty()) {
            words << (!why.isEmpty() && !here ? why : look == Look::Off ? tr("Not set up") : tr("Working"));
        }
        setWords(row.state, words.join(u' '));
        row.state->setStyleSheet(QStringLiteral("QLabel { color: %1; background: transparent; }")
            .arg(look == Look::Broken || look == Look::Waiting ? color : LogbookLook::colour(Style::kTextSecondary, "text-secondary").name()));
        const bool fix = look == Look::Broken || look == Look::Waiting;
        row.open->setText(look == Look::Off && why.isEmpty() ? tr("Set up") : fix ? tr("Fix…") : tr("Open"));
    }
    setWords(m_summary, !why.isEmpty() ? QString()
        : setUp == 0 ? tr("Nothing is connected. Your log works without any of these, so add only what you use.")
        : bad == 1   ? tr("1 needs a look. Everything else is working.")
        : bad > 1    ? tr("%1 need a look. Everything else is working.").arg(bad)
                     : tr("Everything you set up is working."));
    bool any = false;
    for (const QString& service : kTested) { any = any || stateOf(service).value("signedIn").toBool(); }
    m_testAll->setText(m_testing > 0 ? tr("Testing…") : tr("Test everything"));
    disable(m_testAll, !why.isEmpty() ? why : !any ? tr("Nothing is signed in.") : m_testing > 0 ? tr("Testing…") : QString());
}

// Only what tries the sign-in that is in use. It adds, changes and deletes nothing.
void LogbookOverviewPage::testAll()
{
    m_said.clear();
    for (const QString& service : kTested) {
        if (!stateOf(service).value("signedIn").toBool()) { continue; }
        ++m_testing;
        m_said.insert(service, tr("Asking %1…").arg(serviceName(service)));
        ask(service, QStringLiteral("test"), {}, [this, service](const QJsonObject& answer) {
            --m_testing;
            m_said.insert(service, answer.value("ok").toBool() ? tr("%1 answered, and the sign-in works.").arg(serviceName(service))
                                                               : reasonIn(answer));
            refresh();
            if (m_testing == 0) { askAgain(); }
        });
    }
    refresh();
}

} // namespace NereusSDR
