// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook.
#include "RunningBar.h"

#include "LogbookLook.h"
#include "models/logbook/ActivationInProgress.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/ContestInProgress.h"

#include <QHBoxLayout>
#include <QMenu>
#include <QPointer>

#include <algorithm>

namespace NereusSDR {

using namespace LogbookLook;

RunningBar::RunningBar(ContactInProgress* contact, bool inHeader, QWidget* parent) : QWidget(parent), m_contact(contact), m_inHeader(inHeader)
{
    setObjectName(QStringLiteral("running"));
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(inHeader ? 8 : 0, 0, 0, 0);
    row->setSpacing(6);
    m_words = makeLabel(QStringLiteral("runningWords"), 12, Style::kAmberText, this);
    if (!inHeader) { m_words->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); }
    row->addWidget(m_words, 1);
    m_finish = makeButton(QStringLiteral("runningFinish"), tr("Finish"), this);
    m_finish->setAutoDefault(false);
    m_menu = new QMenu(m_finish);
    m_menu->setObjectName(QStringLiteral("runningMenu"));
    row->addWidget(m_finish);
    connect(m_finish, &QPushButton::clicked, this, [this] {
        const QList<Run> all = runs();
        if (all.size() == 1) { all.first().end(); }
    });
    // A contest that changes says so through the contact.
    connect(contact, &ContactInProgress::changed, this, &RunningBar::refresh);
    connect(contact->activation(), &ActivationInProgress::changed, this, &RunningBar::refresh);
    refresh();
}

QList<RunningBar::Run> RunningBar::runs()
{
    QList<Run> out;
    const auto done = [self = QPointer<RunningBar>(this)](const QString& problem) {
        if (!self) { return; }
        self->m_problem = problem;
        self->refresh();
    };
    ActivationInProgress* const activation = m_contact->activation();
    for (const auto program : {Activation::Program::Pota, Activation::Program::Sota}) {
        if (!activation->isRunning(program)) { continue; }
        const QString place = activation->activation(program).reference;
        out.append({tr("Activating %1").arg(place), tr("Finish %1").arg(place), activation->unavailableReason(),
                    [activation, program, done] { activation->finish(program, done); }});
    }
    ContestInProgress* const contest = m_contact->contest();
    if (contest->isRunning()) {
        const QString name = Contests::nameOf(contest->session().contest);
        out.append({name, tr("End %1").arg(name), contest->unavailableReason(), [contest, done] { contest->end(done); }});
    }
    return out;
}

void RunningBar::refresh()
{
    const QList<Run> all = runs();
    if (all.isEmpty()) { m_problem.clear(); }
    QStringList words, reasons;
    bool canEnd = false;
    for (const Run& run : all) {
        words << run.words;
        if (!run.cannot.isEmpty() && !reasons.contains(run.cannot)) { reasons << run.cannot; }
        canEnd = canEnd || run.cannot.isEmpty();
    }
    m_all = m_problem.isEmpty() ? words.join(QStringLiteral(" · ")) : m_problem;
    const bool one = all.size() == 1;
    const QString button = one && all.first().finish.startsWith(tr("End %1").arg(QString())) ? tr("End") : tr("Finish");
    if (m_finish->text() != button) { m_finish->setText(button); }
    m_finish->setAccessibleName(one ? all.first().finish : tr("Finish"));
    m_finish->setEnabled(canEnd);
    m_finish->setToolTip((canEnd ? tr("Every contact is logged with it until you finish it") : reasons.join(u' ')).toHtmlEscaped());
    if (!m_menu->isVisible()) {
        m_menu->clear();
        for (const Run& run : all) {
            QAction* const action = m_menu->addAction(QString(run.finish).replace(u'&', QStringLiteral("&&")));
            action->setEnabled(run.cannot.isEmpty());
            connect(action, &QAction::triggered, this, run.end);
        }
    }
    m_finish->setMenu(all.size() > 1 ? m_menu : nullptr);
    m_words->setAccessibleName(m_all);
    m_words->setToolTip(m_all.toHtmlEscaped());
    setVisible(!all.isEmpty());
    fit();
}

// One line, however long the names are. The whole of it is in the tooltip.
void RunningBar::fit()
{
    const int room = m_inHeader ? 220
                                : width() - m_finish->sizeHint().width() - layout()->spacing();
    setWords(m_words, m_words->fontMetrics().elidedText(m_all, Qt::ElideRight, std::max(room, 40)));
}

void RunningBar::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    fit();
}

} // namespace NereusSDR
