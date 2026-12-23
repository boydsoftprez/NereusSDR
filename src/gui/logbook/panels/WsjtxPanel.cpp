// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "WsjtxPanel.h"

#include "core/logbook/WsjtxLogging.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"

#include <QHBoxLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr int kMostRows = 50;

// "20m FT8 18:30"
QString whereAndWhen(const LogEntry& entry)
{
    QStringList parts;
    for (const QString& part : {entry.band, entry.mode == u"MFSK" && !entry.submode.isEmpty() ? entry.submode : entry.mode}) {
        if (!part.isEmpty()) { parts << part; }
    }
    parts << entry.timeOn.toUTC().toString(QStringLiteral("HH:mm"));
    return parts.join(u' ');
}

QLabel* wrapped(const QString& name, int px, const char* tone, QWidget* parent, bool bold = false)
{
    QLabel* const label = makeLabel(name, px, tone, parent, bold);
    label->setWordWrap(true);
    return label;
}

} // namespace

WsjtxPanel::WsjtxPanel(WsjtxLogging* logging, QWidget* parent) : LogbookPanel(parent), m_logging(logging)
{
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* inside = new QWidget(scroll);
    m_column = new QVBoxLayout(inside);
    m_column->setContentsMargins(10, 8, 10, 8);
    m_column->setSpacing(8);

    // A name and what it does beside its button.
    const auto row = [&](QLabel* head, QLabel* words, const QString& buttonName) {
        auto* line = new QHBoxLayout;
        line->setSpacing(10);
        auto* text = new QVBoxLayout;
        text->setSpacing(2);
        text->addWidget(head);
        text->addWidget(words);
        line->addLayout(text, 1);
        QPushButton* const button = makeButton(buttonName, {}, inside);
        line->addWidget(button, 0, Qt::AlignTop);
        m_column->addLayout(line);
        return button;
    };
    m_status = wrapped(QStringLiteral("wsjtxStatus"), 13, Style::kTextPrimary, inside, true);
    m_help = wrapped(QStringLiteral("wsjtxHelp"), 12, Style::kTextSecondary, inside);
    m_listen = row(m_status, m_help, QStringLiteral("wsjtxListen"));
    connect(m_listen, &QPushButton::clicked, m_logging, [this] { m_logging->setListening(!m_logging->isListening()); });

    QLabel* const automatic = wrapped(QStringLiteral("wsjtxAutomaticTitle"), 13, Style::kTextPrimary, inside, true);
    automatic->setText(tr("Log finished contacts by themselves"));
    QLabel* const automaticWords = wrapped(QStringLiteral("wsjtxAutomaticWords"), 12, Style::kTextSecondary, inside);
    automaticWords->setText(tr("When this is off, each one waits here for you. One that looks like a duplicate always does."));
    m_automatic = row(automatic, automaticWords, QStringLiteral("wsjtxAutomatic"));
    m_automatic->setCheckable(true);
    m_automatic->setAccessibleName(automatic->text());
    connect(m_automatic, &QPushButton::toggled, m_logging, &WsjtxLogging::setAutomatic);

    m_notice = wrapped(QStringLiteral("wsjtxNotice"), 12, Style::kAmberText, inside);
    m_column->addWidget(m_notice);
    m_heldTitle = wrapped(QStringLiteral("wsjtxHeldTitle"), 13, Style::kAmberText, inside, true);
    m_column->addWidget(m_heldTitle);
    m_loggedTitle = wrapped(QStringLiteral("wsjtxLoggedTitle"), 13, Style::kTextPrimary, inside, true);
    m_loggedTitle->setText(tr("Logged from WSJT-X"));
    m_column->addWidget(m_loggedTitle);
    m_column->addStretch();
    scroll->setWidget(inside);
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->addWidget(scroll);
    connect(m_logging, &WsjtxLogging::changed, this, &WsjtxPanel::refresh);
    refresh();
}

QString WsjtxPanel::title() const { return LogbookLayouts::panelTitle(id()); }

void WsjtxPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    m_logging->readHeld();
}

void WsjtxPanel::refresh()
{
    const auto put = [](QLabel* label, const QString& words) {
        setWords(label, words);
        label->setVisible(!words.isEmpty());
    };
    put(m_status, m_logging->statusText());
    put(m_help, m_logging->helpText());
    const bool listening = m_logging->isListening();
    m_listen->setText(listening ? tr("Stop") : tr("Listen"));
    m_listen->setAccessibleName(listening ? tr("Stop listening for WSJT-X") : tr("Listen for WSJT-X"));
    {
        const QSignalBlocker blocker(m_automatic);
        m_automatic->setChecked(m_logging->isAutomatic());
    }
    m_automatic->setText(m_logging->isAutomatic() ? tr("On") : tr("Off"));
    put(m_notice, m_logging->notice());
    drawHeld();
    drawLogged();
}

void WsjtxPanel::drawHeld()
{
    const QList<WsjtxLogging::Held>& held = m_logging->held();
    QStringList now;
    for (const auto& contact : held) {
        now << contact.uid.toString() << contact.why << (m_logging->isSaving(contact.uid) ? QStringLiteral("saving") : QString());
    }
    const QString shown = now.join(u'\n');
    if (m_held && shown == m_heldNow) { return; }
    m_heldNow = shown;
    m_heldTitle->setText(tr("Waiting for you"));
    m_heldTitle->setVisible(!held.isEmpty());
    if (m_held) {
        m_column->removeWidget(m_held);
        m_held->hide();
        m_held->deleteLater(); // The button that was pressed may be in it.
    }
    m_held = new QWidget(m_heldTitle->parentWidget());
    auto* rows = new QVBoxLayout(m_held);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(8);
    for (const auto& contact : held.first(qMin<qsizetype>(held.size(), kMostRows))) {
        auto* line = new QHBoxLayout;
        line->setSpacing(6);
        auto* text = new QVBoxLayout;
        text->setSpacing(1);
        QLabel* const call = wrapped(QStringLiteral("heldCall"), 14, kCallColour, m_held, true);
        call->setText(contact.entry.call);
        QLabel* const where = wrapped(QStringLiteral("heldWhere"), 12, Style::kTextPrimary, m_held);
        where->setText(whereAndWhen(contact.entry));
        text->addWidget(call);
        text->addWidget(where);
        line->addLayout(text, 1);
        QPushButton* const log = makeButton(QStringLiteral("heldLog"), tr("Log it"), m_held);
        QPushButton* const skip = makeButton(QStringLiteral("heldSkip"), tr("Skip"), m_held);
        log->setAccessibleName(tr("Log %1").arg(contact.entry.call));
        skip->setAccessibleName(tr("Skip %1").arg(contact.entry.call));
        for (QPushButton* const button : {log, skip}) {
            button->setEnabled(!m_logging->isSaving(contact.uid));
            line->addWidget(button, 0, Qt::AlignTop);
        }
        connect(log, &QPushButton::clicked, m_logging, [this, uid = contact.uid] { m_logging->logHeld(uid); });
        connect(skip, &QPushButton::clicked, m_logging, [this, uid = contact.uid] { m_logging->skip(uid); });
        auto* box = new QVBoxLayout;
        box->setSpacing(2);
        box->addLayout(line);
        QLabel* const why = wrapped(QStringLiteral("heldWhy"), 12, Style::kTextSecondary, m_held);
        why->setText(m_logging->isSaving(contact.uid) ? tr("Saving…") : contact.why);
        box->addWidget(why);
        rows->addLayout(box);
    }
    if (held.size() > kMostRows) {
        QLabel* const more = wrapped(QStringLiteral("heldMore"), 12, Style::kTextSecondary, m_held);
        more->setText(tr("%1 more wait after these.").arg(held.size() - kMostRows));
        rows->addWidget(more);
    }
    m_column->insertWidget(m_column->indexOf(m_heldTitle) + 1, m_held);
    m_held->setVisible(!held.isEmpty());
}

void WsjtxPanel::drawLogged()
{
    QStringList now;
    for (const LogEntry& entry : m_logging->logged()) { now << entry.call << whereAndWhen(entry); }
    const QString shown = now.join(u'\n');
    if (m_logged && shown == m_loggedNow) { return; }
    m_loggedNow = shown;
    if (m_logged) {
        m_column->removeWidget(m_logged);
        m_logged->hide();
        m_logged->deleteLater();
    }
    m_logged = new QWidget(m_loggedTitle->parentWidget());
    auto* rows = new QVBoxLayout(m_logged);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(3);
    for (const LogEntry& entry : m_logging->logged()) {
        auto* line = new QHBoxLayout;
        line->setSpacing(8);
        QLabel* const call = makeLabel(QStringLiteral("loggedCall"), 13, kCallColour, m_logged, true);
        call->setText(entry.call);
        QLabel* const where = makeLabel(QStringLiteral("loggedWhere"), 12, Style::kTextSecondary, m_logged);
        where->setText(whereAndWhen(entry));
        line->addWidget(call, 1);
        line->addWidget(where);
        rows->addLayout(line);
    }
    if (m_logging->logged().isEmpty()) {
        QLabel* const none = wrapped(QStringLiteral("loggedNone"), 12, Style::kTextSecondary, m_logged);
        none->setText(tr("None since NereusSDR started."));
        rows->addWidget(none);
    }
    m_column->insertWidget(m_column->indexOf(m_loggedTitle) + 1, m_logged);
    m_logged->show();
}

} // namespace NereusSDR
