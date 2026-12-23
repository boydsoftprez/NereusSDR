// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "ContactEntry.h"

#include "StationViews.h"
#include "gui/logbook/LogbookLook.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LogbookAccess.h"
#include "models/logbook/PlaceNames.h"

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace NereusSDR {

using namespace LogbookLook;
using Origin = ContactInProgress::Origin;

namespace {

const QStringList& bands()
{
    static const QStringList names{"160m", "80m", "60m", "40m", "30m", "20m", "17m", "15m", "12m", "10m", "6m", "2m", "70cm"};
    return names;
}

const QStringList& modes()
{
    static const QStringList names{"SSB", "CW", "FT8", "FT4", "RTTY", "PSK31", "JS8", "AM", "FM", "DIGITALVOICE"};
    return names;
}

} // namespace

ContactEntry::ContactEntry(ContactInProgress* contact, const QString& logWords, QWidget* parent)
    : QWidget(parent), m_contact(contact)
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(6);
    m_notice = makeLabel(QStringLiteral("logNotice"), 12, Style::kAmberText, this);
    m_notice->setWordWrap(true);
    column->addWidget(m_notice);

    auto* top = new QHBoxLayout;
    top->setSpacing(8);
    auto* names = new QVBoxLayout;
    names->setSpacing(4);
    m_call = new QLineEdit(this);
    m_call->setObjectName(QStringLiteral("call"));
    m_call->setAccessibleName(tr("Callsign"));
    m_call->setPlaceholderText(tr("Callsign"));
    m_call->setMaxLength(24);
    m_call->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QLineEdit { background: %1; border: 1px solid %2; border-radius: 3px; color: %3; padding: 2px 6px; }")
            .arg(Style::kInsetBg, Style::kAccent, QLatin1String(kCallColour)), m_call));
    QFont big = Workspace::monoFont(m_call->font(), 22, QFont::Bold);
    big.setCapitalization(QFont::AllUppercase);
    m_call->setFont(big);
    names->addWidget(m_call);
    m_who = makeLabel(QStringLiteral("who"), 13, Style::kTextPrimary, this);
    m_who->setWordWrap(true);
    names->addWidget(m_who);
    top->addLayout(names, 1);
    top->addWidget(new StationPhoto(contact, {58, 58}, this), 0, Qt::AlignTop);
    column->addLayout(top);
    m_where = makeLabel(QStringLiteral("where"), 13, Style::kGreenText, this);
    m_where->setWordWrap(true);
    column->addWidget(m_where);
    connect(contact->places(), &PlaceNames::changed, this, &ContactEntry::refresh);
    column->addWidget(new StationLamps(contact, this));

    m_pickers = new QWidget(this);
    auto* picks = new QHBoxLayout(m_pickers);
    picks->setContentsMargins(0, 0, 0, 0);
    picks->setSpacing(6);
    const auto picker = [&](const QString& name, const QString& title, const QString& adifName, const QStringList& choices) {
        auto* box = new QComboBox(m_pickers);
        box->setObjectName(name);
        box->setAccessibleName(title);
        box->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle), box));
        box->setPlaceholderText(title);
        box->addItems(choices);
        box->setCurrentIndex(-1);
        box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        connect(box, &QComboBox::activated, this, [this, box, adifName] { m_contact->type(adifName, box->currentText()); });
        picks->addWidget(box, 1);
        return box;
    };
    m_band = picker(QStringLiteral("bandPicker"), tr("Band"), QStringLiteral("BAND"), bands());
    m_mode = picker(QStringLiteral("modePicker"), tr("Mode"), QStringLiteral("MODE"), modes());
    column->addWidget(m_pickers);

    auto* reports = new QHBoxLayout;
    reports->setSpacing(6);
    reports->addWidget(makeField(QStringLiteral("sent"), tr("Sent"), QStringLiteral("RST_SENT")), 2);
    reports->addWidget(makeField(QStringLiteral("received"), tr("Rcvd"), QStringLiteral("RST_RCVD")), 2);
    reports->addWidget(makeField(QStringLiteral("grid"), tr("Grid"), QStringLiteral("GRIDSQUARE")), 4);
    column->addLayout(reports);
    auto* words = new QHBoxLayout;
    words->setSpacing(6);
    words->addWidget(makeField(QStringLiteral("name"), tr("Name"), QStringLiteral("NAME")), 1);
    words->addWidget(makeField(QStringLiteral("comment"), tr("Comment"), QStringLiteral("COMMENT")), 1);
    column->addLayout(words);

    m_buttons = new QHBoxLayout;
    m_buttons->setSpacing(5);
    m_log = makeButton(QStringLiteral("save"), logWords, this);
    m_log->setStyleSheet(m_log->styleSheet() + WorkspacePreview::lookQss(
        QStringLiteral("QPushButton:enabled { background: %1; color: %2; border: 1px solid %3; }")
            .arg(Style::kGreenBg, Style::kTextPrimary, Style::kGreenBorder), m_log));
    QPushButton* const clear = makeButton(QStringLiteral("clear"), tr("Clear"), this);
    m_buttons->addWidget(m_log);
    m_buttons->addWidget(clear);
    column->addLayout(m_buttons);
    m_status = makeLabel(QStringLiteral("status"), 12, Style::kTextSecondary, this);
    m_status->setWordWrap(true);
    column->addWidget(m_status);

    connect(m_log, &QPushButton::clicked, m_contact, &ContactInProgress::log);
    connect(clear, &QPushButton::clicked, this, [this] {
        m_contact->clear();
        focusCall();
    });
    connect(m_call, &QLineEdit::textEdited, this, [this](const QString& text) {
        m_said.clear();
        m_contact->setCall(text);
    });
    m_call->installEventFilter(this);
    connect(contact, &ContactInProgress::changed, this, &ContactEntry::refresh);
    connect(contact, &ContactInProgress::notLogged, this, [this](const QString& reason) {
        m_said = reason;
        m_failed = true;
        m_call->deselect();
        refresh();
    });
    connect(contact, &ContactInProgress::logged, this, [this] {
        const LogbookAccess* const log = m_contact->logbook();
        say(log && log->waiting() > 0 ? savedWords() + tr(". Waiting for the Core.") : savedWords());
        // Not when the operator is at work somewhere else in the program.
        if (isVisible() && focusWidget() && focusWidget()->hasFocus()) { focusCall(); }
    });
    refresh();
}

QWidget* ContactEntry::makeField(const QString& name, const QString& title, const QString& adifName)
{
    auto* box = new QWidget(this);
    auto* column = new QVBoxLayout(box);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(2);
    auto* head = new QHBoxLayout;
    head->setSpacing(4);
    QLabel* const caption = makeLabel(name + QStringLiteral("Title"), 12, Style::kTextSecondary, box);
    caption->setText(title);
    head->addWidget(caption);
    auto* mark = new QLabel(box);
    mark->setObjectName(name + QStringLiteral("Origin"));
    mark->setTextFormat(Qt::PlainText);
    mark->setStyleSheet(QStringLiteral("QLabel { color: #06101a; background: %1; border-radius: 2px; padding: 0 3px; "
                                       "font-size: 9px; font-weight: bold; }")
                            .arg(WorkspacePreview::statusColour(QColor(QLatin1String(Style::kAmberText)), "measured").name()));
    head->addWidget(mark);
    head->addStretch();
    column->addLayout(head);
    auto* edit = new QLineEdit(box);
    edit->setObjectName(name);
    edit->setAccessibleName(title);
    edit->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kLineEditStyle), edit));
    edit->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    caption->setBuddy(edit);
    edit->installEventFilter(this);
    connect(edit, &QLineEdit::textEdited, this, [this, adifName](const QString& text) { m_contact->type(adifName, text); });
    column->addWidget(edit);
    m_fields.insert(adifName, edit);
    m_marks.insert(adifName, mark);
    return box;
}

void ContactEntry::focusCall()
{
    m_call->setFocus();
    m_call->selectAll();
}

void ContactEntry::say(const QString& words)
{
    m_said = words;
    m_failed = false;
    refresh();
}

bool ContactEntry::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) {
        auto* const key = static_cast<QKeyEvent*>(event);
        const bool enter = key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter;
        const bool plain = (key->modifiers() & ~Qt::KeypadModifier) == Qt::NoModifier;
        if (plain && (enter || key->key() == Qt::Key_Escape)) {
            event->accept();
            // Holding Enter down is one contact, not one for each repeat.
            if (event->type() == QEvent::KeyPress && !key->isAutoRepeat()) {
                if (enter) {
                    // The next callsign can be typed over this one at once.
                    m_contact->log();
                    if (m_contact->isSaving() || m_contact->call().isEmpty()) { focusCall(); }
                } else {
                    m_said.clear();
                    m_contact->clear();
                    focusCall();
                }
            }
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void ContactEntry::refresh()
{
    const ContactInProgress& contact = *m_contact;
    // Not while it says the same, so that the cursor stays where it is.
    const auto put = [](QLineEdit* edit, const QString& text, bool same) {
        if (same) { return; }
        edit->setText(text);
        if (!edit->hasFocus()) { edit->setCursorPosition(0); }
    };
    put(m_call, contact.call(), m_call->text().trimmed().toUpper() == contact.call());
    for (auto it = m_fields.cbegin(); it != m_fields.cend(); ++it) {
        const QString text = contact.value(it.key());
        put(it.value(), text, it.value()->text() == text);
        const Origin from = contact.origin(it.key());
        QLabel* const mark = m_marks.value(it.key());
        setWords(mark, from == Origin::Log ? tr("LOG") : from == Origin::Qrz ? tr("QRZ") : QString());
        mark->setVisible(!mark->text().isEmpty());
        mark->setToolTip(from == Origin::Log ? tr("From an earlier contact") : from == Origin::Qrz ? tr("From QRZ") : QString());
    }
    const QString place = contact.value("QTH");
    const QString state = contact.value("STATE");
    QStringList who;
    for (const QString& part : {contact.worked().country, place, state}) {
        if (!part.trimmed().isEmpty()) { who << part.trimmed(); }
    }
    setWords(m_who, who.join(QStringLiteral(", ")));
    const QString where = contact.places()->words(contact.value("POTA_REF"), contact.value("SOTA_REF"));
    setWords(m_where, where);
    m_where->setVisible(!where.isEmpty());

    const auto pick = [&contact](QComboBox* box, const QString& name) {
        const QSignalBlocker quiet(box);
        const int at = box->findText(contact.value(name));
        if (box->currentIndex() != at) { box->setCurrentIndex(at); }
    };
    pick(m_band, QStringLiteral("BAND"));
    pick(m_mode, QStringLiteral("MODE"));
    m_band->setVisible(contact.picksBand());
    m_pickers->setVisible(contact.picksBand() || contact.picksMode());

    const QString problem = contact.problem();
    m_log->setEnabled(problem.isEmpty() && !contact.isSaving());
    m_log->setToolTip(problem);
    const QString notice = contact.notice();
    setWords(m_notice, notice);
    m_notice->setVisible(!notice.isEmpty());

    // What was wrong is gone once something else is.
    if (m_failed && contact.call().isEmpty() && problem.isEmpty()) { m_said.clear(); }
    const bool busy = contact.isSaving();
    if (busy && !m_saving) {
        m_savedCall = contact.call();
        m_savedBand = contact.value("BAND");
    }
    m_saving = busy;
    const bool waits = contact.lookup() == ContactInProgress::Lookup::Waiting;
    const QString asks = waits ? tr("Asking QRZ about %1…").arg(contact.call())
        : contact.lookup() == ContactInProgress::Lookup::NotFound ? tr("QRZ does not have %1.").arg(contact.call()) : QString();
    // An empty form that only lacks the callsign has nothing wrong with it.
    const bool idle = contact.call().isEmpty() && problem == tr("Enter a callsign.");
    setWords(m_status, busy ? tr("Saving…") : !m_said.isEmpty() ? m_said
        : !problem.isEmpty() && !idle ? problem : asks.isEmpty() ? contact.sentence() : asks);
}

} // namespace NereusSDR
