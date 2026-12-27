// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original questions of the station logbook.
#include "QuestionView.h"

#include "core/logbook/ContactFields.h"
#include "core/logbook/ServiceQueue.h"
#include "core/wavelog/WavelogV2Client.h"
#include "gui/logbook/FlowLayout.h"
#include "gui/logbook/LogChanger.h"
#include "gui/logbook/LogbookLook.h"
#include "models/logbook/LogbookAccess.h"

#include <QButtonGroup>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLocale>
#include <QSet>
#include <QVBoxLayout>

#include <algorithm>
#include <tuple>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

bool isRefilled(const LogQuestion& question) { return question.details.value("refilled").toBool(); }

QString whenIn(const LogContact& contact)
{
    return QuestionView::tr("%1 UTC").arg(contact.entry.timeOn.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm")));
}

QString bandAndMode(const LogContact& contact)
{
    return QStringLiteral("%1 %2").arg(contact.entry.band.trimmed().toLower(),
                                       ContactFields::modeName(contact.entry.mode, contact.entry.submode)).trimmed();
}

QString shown(const QString& value) { return value.trimmed().isEmpty() ? QuestionView::tr("Nothing") : value.simplified(); }

} // namespace

// One question. Its buttons stand as they are while it is asked again or the
// Core comes and goes, so that what was picked stays picked.
class QuestionView::Card final : public QWidget {
public:
    Card(const Item& item, QuestionView* view) : QWidget(view), m_view(view), m_item(item)
    {
        setObjectName(QStringLiteral("question"));
        setAttribute(Qt::WA_StyledBackground);
        const QColor line = WorkspacePreview::statusColour(QColor(QLatin1String(Style::kAmberText)), "measured");
        setStyleSheet(QStringLiteral("QWidget#question { background: rgba(%1,%2,%3,0.10); border: 1px solid rgba(%1,%2,%3,0.55); "
                                     "border-radius: 4px; }").arg(line.red()).arg(line.green()).arg(line.blue()));
        m_column = new QVBoxLayout(this);
        m_column->setContentsMargins(12, 10, 12, 10);
        m_column->setSpacing(7);
        auto* top = new QHBoxLayout;
        m_title = makeLabel(QStringLiteral("questionTitle"), 15, Style::kTextPrimary, this, true);
        m_title->setWordWrap(true);
        top->addWidget(m_title, 1);
        QPushButton* const show = makeButton(QStringLiteral("questionShow"), tr("Show in log"), this);
        connect(show, &QPushButton::clicked, this, [this] {
            LogFilter filter;
            filter.contacts = m_item.question.contacts;
            emit m_view->contactsWanted(filter);
        });
        top->addWidget(show, 0, Qt::AlignTop);
        m_column->addLayout(top);
        m_words = makeLabel(QStringLiteral("questionWords"), 12, Style::kTextSecondary, this);
        m_words->setWordWrap(true);
        m_column->addWidget(m_words);

        switch (item.question.kind) {
        case QuestionKind::BothChanged: makeChanged(); break;
        case QuestionKind::GoneFromWavelog: makeGone(); break;
        case QuestionKind::SameContact: makeSame(); break;
        }
        m_problem = makeLabel(QStringLiteral("questionProblem"), 12, Style::kAmberText, this);
        m_problem->setWordWrap(true);
        m_column->addWidget(m_problem);
        refresh();
    }

    bool isAbout(const Item& item) const
    {
        const auto same = [](const LogContact& a, const LogContact& b) { return a.uid == b.uid && a.rev == b.rev; };
        return item.question.kind == m_item.question.kind && item.question.details == m_item.question.details
            && item.question.contacts == m_item.question.contacts
            && std::equal(item.contacts.cbegin(), item.contacts.cend(), m_item.contacts.cbegin(), m_item.contacts.cend(), same);
    }

    const LogQuestion& question() const { return m_item.question; }
    void setBlocked(const QString& reason)
    {
        m_blocked = reason;
        refresh();
    }
    void setBusy(bool busy, const QString& refusal)
    {
        m_busy = busy;
        m_refusal = refusal;
        refresh();
    }

private:
    QString call() const
    {
        const QString named = m_item.question.details.value("call").toString();
        const QString call = named.isEmpty() && !m_item.contacts.isEmpty() ? m_item.contacts.first().entry.call : named;
        return call.trimmed().isEmpty() ? tr("A contact") : call.trimmed().toUpper();
    }

    QPushButton* answer(QLayout* row, const char* name, const QString& words, const QJsonObject& choice, bool main = false)
    {
        QPushButton* const button = makeButton(QLatin1String(name), words, this, main);
        connect(button, &QPushButton::clicked, this, [this, choice] { m_view->send(m_item.question.id, choice); });
        row->addWidget(button);
        m_answers.append(button);
        return button;
    }

    void makeChanged()
    {
        m_title->setText(tr("%1 was changed here and in Wavelog").arg(call()));
        QStringList about;
        if (!m_item.contacts.isEmpty()) { about << whenIn(m_item.contacts.first()) << bandAndMode(m_item.contacts.first()); }
        about.removeAll(QString());
        m_words->setText((about.isEmpty() ? QString() : about.join(QStringLiteral(" · ")) + QStringLiteral(". "))
                         + tr("Click the one that is right on each line."));
        auto* grid = new QGridLayout;
        grid->setHorizontalSpacing(6);
        grid->setVerticalSpacing(5);
        grid->setColumnStretch(1, 1);
        grid->setColumnStretch(2, 1);
        for (const auto& [column, side, words] : {std::tuple{1, "ours", tr("Use all from here")}, {2, "theirs", tr("Use all from Wavelog")}}) {
            QPushButton* const all = makeButton(column == 1 ? QStringLiteral("useOurs") : QStringLiteral("useTheirs"), words, this);
            all->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            connect(all, &QPushButton::clicked, this, [this, side = QString::fromLatin1(side)] {
                for (QPushButton* const button : std::as_const(m_picks)) {
                    if (button->property("side").toString() == side) { button->click(); }
                }
            });
            grid->addWidget(all, 0, column);
            m_answers.append(all);
        }
        int row = 1;
        for (const QJsonValue& value : m_item.question.details.value("lines").toArray()) {
            const QJsonObject line = value.toObject();
            const QString field = line.value("field").toString();
            QLabel* const name = makeLabel(QStringLiteral("questionField"), 12, Style::kTextSecondary, this);
            name->setText(fieldInWords(field));
            grid->addWidget(name, row, 0);
            auto* group = new QButtonGroup(this);
            for (const char* const side : {"ours", "theirs"}) {
                const bool ours = side == QLatin1StringView("ours");
                const QString words = shown(line.value(QLatin1StringView(side)).toString());
                // The text of a button takes an & for a shortcut.
                QPushButton* const pick = makeButton(QStringLiteral("pick_%1_%2").arg(field, QLatin1String(side)),
                                                     QString(words).replace(u'&', QStringLiteral("&&")), this);
                pick->setCheckable(true);
                pick->setStyleSheet(pick->styleSheet() + QStringLiteral("QPushButton { text-align: left; }"));
                pick->setProperty("side", QLatin1String(side));
                pick->setAccessibleName(ours ? tr("%1 here: %2").arg(fieldInWords(field), words)
                                             : tr("%1 in Wavelog: %2").arg(fieldInWords(field), words));
                pick->setToolTip(words.toHtmlEscaped());
                pick->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
                group->addButton(pick);
                connect(pick, &QPushButton::toggled, this, [this, field, side](bool on) {
                    if (on) { m_chosen.insert(field, QLatin1String(side)); }
                    refresh();
                });
                grid->addWidget(pick, row, ours ? 1 : 2);
                m_picks.append(pick);
            }
            ++row;
        }
        m_lines = row - 1;
        m_column->addLayout(grid);
        auto* buttons = new QHBoxLayout;
        m_save = makeButton(QStringLiteral("questionSave"), tr("Save to both logs"), this, true);
        connect(m_save, &QPushButton::clicked, this, [this] {
            m_view->send(m_item.question.id, {{"choice", "merge"}, {"fields", m_chosen}, {"state", m_item.question.details.value("state")}});
        });
        buttons->addWidget(m_save);
        m_left = makeLabel(QStringLiteral("questionLeft"), 12, Style::kTextSecondary, this);
        buttons->addWidget(m_left, 1);
        m_column->addLayout(buttons);
    }

    void makeGone()
    {
        const QJsonObject& details = m_item.question.details;
        const int count = std::max<int>(details.value("count").toInt(), int(m_item.question.contacts.size()));
        const bool many = details.value("checkFirst").toBool();
        QStringList calls;
        for (const QJsonValue& one : details.value("calls").toArray()) { calls << one.toString(); }
        const QString some = calls.isEmpty() ? QString()
            : count > calls.size()           ? tr("Among them: %1.").arg(calls.join(QStringLiteral(", ")))
                                             : tr("They are: %1.").arg(calls.join(QStringLiteral(", ")));
        auto* line = new QWidget(this);
        auto* buttons = new FlowLayout(line, 6);
        if (details.value("corrected").toBool()) {
            m_title->setText(tr("%1 are different in Wavelog now").arg(contactsInWords(count)));
            m_words->setText(tr("That is a lot at once. You may have corrected them in Wavelog, or an older backup of Wavelog was "
                                "restored. Nothing was changed in either log, and nothing is sent to Wavelog until you answer. "
                                "A backup is made before anything is changed here.") + (some.isEmpty() ? QString() : u' ' + some));
            answer(buttons, "useWavelog", tr("Use Wavelog's details here"), {{"choice", "useWavelog"}});
            answer(buttons, "firstLook", tr("Compare both logs again"), {{"choice", "firstLook"}}, true);
        } else if (isRefilled(m_item.question)) {
            m_title->setText(tr("Wavelog may have been replaced or filled again"));
            m_words->setText(tr("%1 have another callsign or start time in Wavelog than here. Nothing was changed in either log, and "
                                "nothing is sent to Wavelog until you answer. If this is the right Wavelog, both logs are compared "
                                "again from the start, and you see the counts before anything is changed. If it is not, enter "
                                "the right address in Setup.").arg(contactsInWords(count)) + (some.isEmpty() ? QString() : u' ' + some));
            answer(buttons, "firstLook", tr("Compare both logs again"), {{"choice", "firstLook"}}, true);
        } else {
            m_title->setText(many ? tr("%1 are gone from Wavelog").arg(contactsInWords(count))
                                  : tr("%1 was deleted in Wavelog").arg(call()));
            QStringList about;
            if (!many && !m_item.contacts.isEmpty()) {
                about << whenIn(m_item.contacts.first()) << bandAndMode(m_item.contacts.first());
                about.removeAll(QString());
            }
            m_words->setText(many ? tr("That is a lot at once, so check Wavelog before you delete them here. They may have been removed "
                                       "by mistake, or this key may no longer see them. A backup is made first either way.")
                                        + (some.isEmpty() ? QString() : u' ' + some)
                                  : (about.isEmpty() ? QString() : about.join(QStringLiteral(" · ")) + QStringLiteral(". "))
                                        + tr("It is still in your log here."));
            answer(buttons, "putBack", tr("Keep, and put back in Wavelog"), {{"choice", "putBack"}}, true);
            answer(buttons, "deleteHere", many ? tr("Delete %1 here too").arg(contactsInWords(count)) : tr("Delete here too"),
                   {{"choice", "deleteHere"}});
        }
        m_column->addWidget(line);
    }

    void makeSame()
    {
        m_title->setText(tr("Is this the same contact?"));
        m_words->setText(tr("%1 is in your log twice. Keeping one fills its blanks from the other, which goes to Deleted.").arg(call()));
        auto* grid = new QGridLayout;
        grid->setHorizontalSpacing(6);
        for (int i = 0; i < m_item.contacts.size() && i < 2; ++i) {
            const LogContact& contact = m_item.contacts.at(i);
            QLabel* const words = makeLabel(QStringLiteral("questionContact%1").arg(i + 1), 12, Style::kTextPrimary, this);
            words->setWordWrap(true);
            QStringList lines{contact.entry.call.trimmed().toUpper(), whenIn(contact), bandAndMode(contact)};
            for (const char* const field : {"RST_SENT", "RST_RCVD", "NAME", "GRIDSQUARE", "COMMENT"}) {
                const QString value = contact.field(QLatin1String(field)).simplified();
                if (!value.isEmpty()) { lines << tr("%1: %2").arg(fieldInWords(QLatin1String(field)), value); }
            }
            lines.removeAll(QString());
            words->setText(lines.join(u'\n'));
            grid->addWidget(words, 0, i, Qt::AlignTop);
            grid->setColumnStretch(i, 1);
        }
        m_column->addLayout(grid);
        auto* line = new QWidget(this);
        auto* buttons = new FlowLayout(line, 6);
        answer(buttons, "keepOne", tr("Yes, keep one"), {{"choice", "keepOne"}}, true);
        answer(buttons, "keepBoth", tr("No, keep both"), {{"choice", "keepBoth"}});
        m_column->addWidget(line);
    }

    void refresh()
    {
        const bool can = m_blocked.isEmpty() && !m_busy;
        for (QPushButton* const button : std::as_const(m_answers)) {
            button->setEnabled(can);
            button->setToolTip(m_blocked);
        }
        for (QPushButton* const button : std::as_const(m_picks)) { button->setEnabled(can); }
        if (m_save) {
            const int left = m_lines - int(m_chosen.size());
            m_save->setEnabled(can && left == 0);
            setWords(m_left, left == 0 ? tr("Everything else already matches.") : left == 1 ? tr("1 line left to pick")
                                                                                            : tr("%1 lines left to pick").arg(left));
        }
        if (m_problem) {
            setWords(m_problem, m_busy ? tr("Saving your answer…") : !m_blocked.isEmpty() ? m_blocked : m_refusal);
            m_problem->setVisible(!m_problem->text().isEmpty());
        }
    }

    QuestionView* const m_view;
    const Item m_item;
    QVBoxLayout* m_column;
    QLabel* m_title;
    QLabel* m_words;
    QLabel* m_left{nullptr};
    QLabel* m_problem{nullptr};
    QPushButton* m_save{nullptr};
    QVector<QPushButton*> m_answers, m_picks;
    QJsonObject m_chosen;
    int m_lines{0};
    QString m_blocked, m_refusal;
    bool m_busy{false};
};

QuestionView::QuestionView(LogbookAccess* logbook, QWidget* parent) : QWidget(parent), m_logbook(logbook)
{
    setObjectName(QStringLiteral("questions"));
    m_column = new QVBoxLayout(this);
    m_column->setContentsMargins(0, 0, 0, 0);
    m_column->setSpacing(6);
    m_title = makeLabel(QStringLiteral("questionsTitle"), 13, Style::kAmberText, this, true);
    m_title->setText(tr("Waiting for your answer"));
    m_column->addWidget(m_title);
    m_more = makeLabel(QStringLiteral("questionsMore"), 12, Style::kTextSecondary, this);
    m_column->addWidget(m_more);
    if (logbook) { connect(logbook, &LogbookAccess::stateChanged, this, &QuestionView::refresh); }
    hide();
}

void QuestionView::setQuestions(const QVector<Item>& items, int all)
{
    QSet<QUuid> open;
    for (const Item& item : items) { open.insert(item.question.id); }
    for (auto it = m_cards.begin(); it != m_cards.end();) {
        if (open.contains(it.key())) {
            ++it;
            continue;
        }
        it.value()->hide();
        it.value()->deleteLater();
        it = m_cards.erase(it);
    }
    for (int i = 0; i < items.size(); ++i) {
        Card*& card = m_cards[items.at(i).question.id];
        if (card && !card->isAbout(items.at(i))) {
            card->hide();
            card->deleteLater();
            card = nullptr;
        }
        if (!card) { card = new Card(items.at(i), this); }
        m_column->removeWidget(card);
        m_column->insertWidget(1 + i, card);
        card->show();
    }
    const int more = all - int(items.size());
    setWords(m_more, more > 0 ? tr("%1 more after these").arg(QLocale().toString(more)) : QString());
    m_more->setVisible(more > 0);
    setVisible(!items.isEmpty());
    refresh();
}

void QuestionView::setWavelog(const QJsonObject& state)
{
    m_wavelog = state;
    refresh();
}

QString QuestionView::blocked(const LogQuestion& question) const
{
    if (!m_logbook) { return tr("There is no logbook in this window."); }
    if (m_logbook->state() != LogbookAccess::State::Ready) {
        const QString reason = m_logbook->unavailableReason();
        return m_logbook->state() == LogbookAccess::State::NotConnected || reason.isEmpty()
            ? tr("You can answer once the Core is connected.") : reason;
    }
    // The other answers are about this log alone, or are what Wavelog waits for.
    if (question.kind == QuestionKind::SameContact || isRefilled(question)) { return {}; }
    if (m_wavelog.value("state").toString() == "off") { return tr("Wavelog is turned off. You can answer once it is on in Setup."); }
    const QString words = m_wavelog.value("problem").toString();
    switch (problemIn(QStringLiteral("wavelog"), words)) {
    case ServiceProblem::KeyRefused:
    case ServiceProblem::NoAnswer:
    case ServiceProblem::BadAnswer:
    case ServiceProblem::TooOld:
        return tr("You can answer once Wavelog is fixed. %1").arg(words);
    case ServiceProblem::KeyLacksPermission:
        for (const char* const scope : {WavelogV2Client::kReadContacts, WavelogV2Client::kWriteContacts, WavelogV2Client::kDeleteContacts}) {
            if (words.contains(WavelogV2Client::permissionName(QString::fromLatin1(scope)))) {
                return tr("You can answer once the Wavelog key has this permission. %1").arg(words);
            }
        }
        return {};
    default:
        return {};
    }
}

void QuestionView::refresh()
{
    for (auto it = m_cards.cbegin(); it != m_cards.cend(); ++it) { it.value()->setBlocked(blocked(it.value()->question())); }
}

void QuestionView::send(const QUuid& question, QJsonObject answer)
{
    Card* const card = m_cards.value(question);
    if (!card || !m_logbook) { return; }
    card->setBusy(true, {});
    answer.insert("type", "answer");
    answer.insert("question", question.toString(QUuid::WithoutBraces));
    m_logbook->ask(answer, [self = QPointer<QuestionView>(this), question, compare = answer.value("choice") == "firstLook"](const QJsonObject& reply) {
        Card* const card = self ? self->m_cards.value(question) : nullptr;
        if (!self) { return; }
        if (!reply.value("ok").toBool()) {
            const QString reason = reply.value("reason").toString();
            if (card) { card->setBusy(false, reason.isEmpty() ? tr("The answer was not saved. Try again.") : reason); }
            return;
        }
        // The log says when the question is closed. Until then it waits.
        emit self->answered(reply.value("note").toString());
        if (self && compare) { emit self->compareWanted(); }
    });
}

} // namespace NereusSDR
