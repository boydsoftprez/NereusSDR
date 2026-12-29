// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original changes to many logged contacts.
#include "LogWorkBar.h"

#include "LogChanger.h"
#include "LogbookLook.h"
#include "models/logbook/LogbookAccess.h"

#include <QHBoxLayout>

namespace NereusSDR {

using namespace LogbookLook;

LogWorkBar::LogWorkBar(LogbookAccess* logbook, QWidget* parent) : QWidget(parent), m_work(LogWork::of(logbook))
{
    setObjectName(QStringLiteral("logWork"));
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QWidget#logWork { background: %1; border-bottom: 1px solid %2; }").arg(Style::kButtonBg, Style::kBorder), this));
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(8, 3, 6, 3);
    m_words = makeLabel(QStringLiteral("logWorkWords"), 12, Style::kTextPrimary, this);
    m_words->setWordWrap(true);
    row->addWidget(m_words, 1);
    m_stop = makeButton(QStringLiteral("logWorkStop"), tr("Stop"), this);
    m_undo = makeButton(QStringLiteral("logWorkUndo"), tr("Undo"), this);
    m_close = makeButton(QStringLiteral("logWorkClose"), tr("Close"), this);
    for (QPushButton* const button : {m_stop, m_undo, m_close}) { row->addWidget(button); }
    hide();
    if (!m_work) { return; }
    connect(m_stop, &QPushButton::clicked, m_work, &LogWork::stop);
    connect(m_undo, &QPushButton::clicked, this, [this] {
        m_undo->setEnabled(false);
        if (m_work) { m_work->undo(); }
    });
    connect(m_close, &QPushButton::clicked, m_work, &LogWork::setTold);
    m_patience.setSingleShot(true);
    m_patience.setInterval(kPatienceMs);
    connect(&m_patience, &QTimer::timeout, this, [this] {
        m_long = true;
        refresh();
    });
    connect(m_work, &LogWork::changed, this, &LogWorkBar::refresh);
    refresh();
}

void LogWorkBar::refresh()
{
    const bool busy = m_work && m_work->isBusy();
    if (!busy) {
        m_patience.stop();
        m_long = false;
    } else if (!m_long && !m_patience.isActive()) {
        m_patience.start();
    }
    const LogWork::Untold untold = m_work && !busy ? m_work->untold() : LogWork::Untold();
    if (busy) {
        setWords(m_words, m_work->isStopping() ? tr("Stopping…")
                                               : tr("Changing your log: %1.").arg(partInWords(m_work->done(), m_work->asked())));
    } else {
        setWords(m_words, untold.words);
    }
    m_stop->setVisible(busy);
    m_stop->setEnabled(busy && !m_work->isStopping());
    m_undo->setVisible(!untold.group.isNull());
    m_undo->setEnabled(true);
    m_close->setVisible(!busy);
    setVisible(busy ? m_long : !untold.words.isEmpty());
}

} // namespace NereusSDR
