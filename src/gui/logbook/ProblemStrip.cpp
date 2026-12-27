// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original problem strip of the station logbook.
#include "ProblemStrip.h"

#include "LogChanger.h"
#include "LogbookLook.h"
#include "ServiceStates.h"
#include "core/AppSettings.h"
#include "core/logbook/ServiceQueue.h"
#include "models/logbook/LogbookAccess.h"

#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>
#include <chrono>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr auto kLater = "Logbook/Later";
// Those that hold contacts back first.
const QStringList kServices{QStringLiteral("wavelog"), QStringLiteral("lotw"), QStringLiteral("eqsl"),
                            QStringLiteral("qrzLogbook"), QStringLiteral("qrz"), QStringLiteral("wsjtx"),
                            QStringLiteral("cluster"), QStringLiteral("pota"), QStringLiteral("sota")};

QString firstSentence(const QString& words)
{
    const qsizetype end = words.indexOf(QStringLiteral(". "));
    return end < 0 ? words : words.left(end + 1);
}

// The same trouble with another count is no news.
QString nameOf(const LogbookProblem& problem)
{
    static const QRegularExpression numbers(QStringLiteral("[0-9][0-9.,]*"));
    return problem.service + u':' + firstSentence(problem.words).remove(numbers);
}

QStringList putAway(const QDate& today)
{
    const QJsonObject saved = QJsonDocument::fromJson(
        AppSettings::instance().value(QLatin1String(kLater)).toString().toUtf8()).object();
    if (saved.value("day").toString() != today.toString(Qt::ISODate)) { return {}; }
    QStringList out;
    for (const QJsonValue& one : saved.value("problems").toArray()) { out.append(one.toString()); }
    return out;
}

} // namespace

QVector<LogbookProblem> logbookProblems(const LogbookAccess* logbook, const ServiceStates& services,
                                        const QVector<LogbookProblem>& local)
{
    QVector<LogbookProblem> severe;
    QVector<LogbookProblem> other;
    const bool log = logbook && logbook->log();
    const QJsonObject document = logbook ? logbook->document() : QJsonObject();
    const QString here = document.value("problem").toString();
    const QString there = document.value("logProblem").toString();
    if (log && !here.isEmpty()) { severe.append({QStringLiteral("log"), here}); }
    if (!there.isEmpty() && there != here) {
        severe.append({QStringLiteral("log"), ProblemStrip::tr("The Core has no log it can use. %1").arg(there)});
    }
    if (log && logbook->state() == LogbookAccess::State::NotConnected) {
        other.append({QStringLiteral("core"), problemText(QStringLiteral("core"), ServiceProblem::NoAnswer, logbook->waiting()), false});
    }
    for (const QString& id : kServices) {
        const QJsonObject service = services.of(id);
        const QString state = service.value("state").toString();
        const QString words = service.value("problem").toString();
        if (state == "broken") {
            severe.append({id, words.isEmpty() ? ProblemStrip::tr("%1 is not working.").arg(serviceName(id)) : words});
        } else if (state != "off" && !words.isEmpty()) {
            other.append({id, words, false});
        }
        for (const LogbookProblem& one : local) {
            if (one.service == id && !one.words.isEmpty()) { (one.severe ? severe : other).append(one); }
        }
    }
    // Backups asks whether to add them.
    if (const int only = document.value("onlyHere").toInt(); log && only > 0) {
        other.append({QStringLiteral("backup"), ProblemStrip::tr("%1 only on this computer. The log on the Core does not have %2.")
                                                    .arg(contactsAreInWords(only), only == 1 ? ProblemStrip::tr("it") : ProblemStrip::tr("them")), false});
    }
    const QString backup = document.value("backup").toObject().value("problem").toString();
    if (!backup.isEmpty()) { other.append({QStringLiteral("backup"), backup, false}); }
    return severe + other;
}

ProblemStrip::ProblemStrip(QWidget* parent, std::function<QDateTime()> now)
    : QWidget(parent), m_now(now ? std::move(now) : [] { return QDateTime::currentDateTime(); })
{
    setObjectName(QStringLiteral("logbookTrouble"));
    setAttribute(Qt::WA_StyledBackground);
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(14, 5, 8, 5);
    row->setSpacing(8);
    auto* words = new QVBoxLayout;
    words->setSpacing(1);
    m_title = makeLabel(QStringLiteral("logbookTroubleTitle"), 13, Style::kTextPrimary, this, true);
    m_words = makeLabel(QStringLiteral("logbookTroubleWords"), 12, Style::kTextPrimary, this);
    for (QLabel* const label : {m_title, m_words}) {
        label->setWordWrap(true);
        words->addWidget(label);
    }
    row->addLayout(words, 1);
    m_more = makeLabel(QStringLiteral("logbookTroubleMore"), 12, Style::kTextSecondary, this);
    row->addWidget(m_more);
    QPushButton* const fix = makeButton(QStringLiteral("logbookFix"), tr("Fix…"), this, true);
    connect(fix, &QPushButton::clicked, this, [this] { emit fixRequested(m_service); });
    row->addWidget(fix);
    QPushButton* const later = makeButton(QStringLiteral("logbookLater"), tr("Later"), this);
    later->setToolTip(tr("Puts this away until midnight"));
    connect(later, &QPushButton::clicked, this, &ProblemStrip::later);
    row->addWidget(later);
    hide();
    m_midnight.setSingleShot(true);
    connect(&m_midnight, &QTimer::timeout, this, &ProblemStrip::refresh);
}

void ProblemStrip::setProblems(const QVector<LogbookProblem>& problems)
{
    if (problems == m_problems && !m_service.isEmpty() == !isHidden()) { return; }
    m_problems = problems;
    refresh();
}

void ProblemStrip::later()
{
    const QDate today = m_now().date();
    QStringList away = putAway(today);
    for (const LogbookProblem& problem : std::as_const(m_problems)) { away.append(nameOf(problem)); }
    away.removeDuplicates();
    AppSettings::instance().setValue(QLatin1String(kLater), QString::fromUtf8(QJsonDocument(QJsonObject{
        {"day", today.toString(Qt::ISODate)}, {"problems", QJsonArray::fromStringList(away)}}).toJson(QJsonDocument::Compact)));
    refresh();
}

void ProblemStrip::refresh()
{
    const QDateTime now = m_now();
    const QStringList away = putAway(now.date());
    m_midnight.stop();
    if (!away.isEmpty()) {
        // No longer than a minute, as the computer may sleep or its clock be set.
        const QDateTime next = now.date().addDays(1).startOfDay();
        m_midnight.start(std::chrono::milliseconds(std::clamp<qint64>(now.msecsTo(next) + 1, 1, 60 * 1000)));
    }
    QVector<LogbookProblem> shown = m_problems;
    shown.removeIf([&away](const LogbookProblem& problem) { return away.contains(nameOf(problem)); });
    m_service = shown.isEmpty() ? QString() : shown.first().service;
    if (!shown.isEmpty()) {
        const LogbookProblem& first = shown.first();
        const QString title = firstSentence(first.words);
        setWords(m_title, title);
        setWords(m_words, first.words.mid(title.size()).trimmed());
        m_words->setVisible(!m_words->text().isEmpty());
        setWords(m_more, shown.size() > 1 ? tr("%1 more").arg(shown.size() - 1) : QString());
        QStringList rest;
        for (qsizetype i = 1; i < shown.size(); ++i) { rest.append(firstSentence(shown.at(i).words).toHtmlEscaped()); }
        m_more->setToolTip(rest.join(QStringLiteral("<br>")));
        m_more->setVisible(shown.size() > 1);
        const QColor line = first.severe ? WorkspacePreview::statusColour(QColor(QLatin1String(Style::kRedBorder)), "danger")
                                         : WorkspacePreview::statusColour(QColor(QLatin1String(Style::kAmberText)), "measured");
        setStyleSheet(QStringLiteral("QWidget#logbookTrouble { background: rgba(%1,%2,%3,0.14); border: 1px solid %4; "
                                     "border-left: 4px solid %4; }").arg(line.red()).arg(line.green()).arg(line.blue()).arg(line.name()));
    }
    setVisible(!shown.isEmpty());
}

} // namespace NereusSDR
