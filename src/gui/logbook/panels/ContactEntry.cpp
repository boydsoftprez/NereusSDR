// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "ContactEntry.h"

#include "StationViews.h"
#include "core/logbook/ContactFields.h"
#include "gui/logbook/CountryFlags.h"
#include "gui/logbook/LogbookLook.h"
#include "gui/logbook/RunningBar.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/ContestInProgress.h"
#include "models/logbook/LogbookAccess.h"
#include "models/logbook/StationPlaces.h"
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
    static const QStringList names{"SSB", "USB", "LSB", "CW", "AM", "FM", "FREEDV", "DIGITALVOICE",
                                   "FT8", "FT4", "RTTY", "PSK31", "JS8"};
    return names;
}

void addMode(QComboBox* box, const QString& name)
{
    const auto [mode, submode] = ContactFields::modeNamed(name);
    box->addItem(ContactFields::modeWords(mode, submode), name);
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
    column->addWidget(new RunningBar(contact, false, this));

    auto* top = new QHBoxLayout;
    top->setSpacing(8);
    auto* names = new QVBoxLayout;
    names->setSpacing(4);
    m_call = new QLineEdit(this);
    m_call->setObjectName(QStringLiteral("call"));
    m_call->setAccessibleName(tr("Callsign"));
    m_call->setPlaceholderText(tr("Callsign"));
    m_call->setMaxLength(24);
    dressField(m_call, QStringLiteral("QLineEdit { background: %1; border: 1px solid %2; border-radius: 3px; color: %3; padding: 2px 6px; }")
                           .arg(Style::kInsetBg, Style::kAccent, QLatin1String(kCallColour)), colour(Style::kAccent, "accent"));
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

    auto* pickers = new QWidget(this);
    auto* picks = new QHBoxLayout(pickers);
    picks->setContentsMargins(0, 0, 0, 0);
    picks->setSpacing(6);
    const auto picker = [&](const QString& name, const QString& title, const QString& adifName, int share) {
        auto* box = new QComboBox(pickers);
        box->setObjectName(name);
        box->setAccessibleName(title);
        box->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle), box));
        box->setPlaceholderText(title);
        box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        connect(box, &QComboBox::activated, this, [this, box, adifName] { m_contact->type(adifName, box->currentData().toString()); });
        picks->addWidget(box, share);
        return box;
    };
    m_band = picker(QStringLiteral("bandPicker"), tr("Band"), QStringLiteral("BAND"), 1);
    for (const QString& band : bands()) { m_band->addItem(band, band); }
    m_band->setCurrentIndex(-1);
    m_mode = picker(QStringLiteral("modePicker"), tr("Mode"), QStringLiteral("MODE"), 2);
    for (const QString& mode : modes()) { addMode(m_mode, mode); }
    m_mode->setCurrentIndex(-1);
    m_mode->setToolTip(tr("The mode this contact is logged with"));
    m_mode->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_mode->installEventFilter(this);

    auto* reports = new QHBoxLayout;
    reports->setSpacing(6);
    reports->addWidget(makeField(QStringLiteral("sent"), tr("Sent"), QStringLiteral("RST_SENT")), 2);
    reports->addWidget(makeField(QStringLiteral("received"), tr("Rcvd"), QStringLiteral("RST_RCVD")), 2);
    m_grid = makeField(QStringLiteral("grid"), tr("Grid"), QStringLiteral("GRIDSQUARE"));
    reports->addWidget(m_grid, 4);
    m_exchange = makeField(QStringLiteral("exchange"), tr("Zone"), QStringLiteral("SRX_STRING"));
    reports->addWidget(m_exchange, 4);
    column->addLayout(reports);
    auto* words = new QHBoxLayout;
    words->setSpacing(6);
    m_words = {makeField(QStringLiteral("name"), tr("Name"), QStringLiteral("NAME")),
               makeField(QStringLiteral("comment"), tr("Comment"), QStringLiteral("COMMENT"))};
    for (QWidget* const field : std::as_const(m_words)) { words->addWidget(field, 1); }
    column->addLayout(words);
    m_sends = makeLabel(QStringLiteral("contestSends"), 13, Style::kTextPrimary, this);
    m_sends->setWordWrap(true);
    column->addWidget(m_sends);

    m_from = new QWidget(this);
    auto* from = new QHBoxLayout(m_from);
    from->setContentsMargins(0, 0, 0, 0);
    from->setSpacing(6);
    QLabel* const fromWords = makeLabel(QStringLiteral("locationTitle"), 12, Style::kTextSecondary, m_from);
    fromWords->setText(tr("From"));
    from->addWidget(fromWords);
    m_place = new QComboBox(m_from);
    m_place->setObjectName(QStringLiteral("locationPicker"));
    m_place->setAccessibleName(tr("Your station location"));
    m_place->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle), m_place));
    m_place->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    connect(m_place, &QComboBox::activated, this, [this] {
        if (StationPlaces* const places = m_contact->stationPlaces()) { places->use(m_place->currentData().toString()); }
    });
    from->addWidget(m_place, 1);
    m_choices = new QBoxLayout(QBoxLayout::TopToBottom);
    m_choices->setSpacing(6);
    m_choices->addWidget(pickers);
    m_choices->addWidget(m_from, 1);
    column->addLayout(m_choices);

    m_buttons = new QHBoxLayout;
    m_buttons->setSpacing(5);
    m_log = makeButton(QStringLiteral("save"), logWords, this, true);
    QPushButton* const clear = makeButton(QStringLiteral("clear"), tr("Clear"), this);
    m_buttons->addWidget(m_log);
    m_buttons->addWidget(clear);
    column->addLayout(m_buttons);
    m_status = makeLabel(QStringLiteral("status"), 12, Style::kTextSecondary, this);
    m_status->setWordWrap(true);
    column->addWidget(m_status);
    m_back = makeButton(QStringLiteral("goBack"), {}, this);
    m_back->setToolTip(tr("A spot took its place. This brings back what you had typed."));
    column->addWidget(m_back, 0, Qt::AlignLeft);
    connect(m_back, &QPushButton::clicked, this, [this] {
        m_said.clear();
        m_contact->goBack();
        focusCall();
    });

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
    dressField(edit);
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
    if (watched == m_mode) { // Scrolling the panel does not change the mode.
        if (event->type() != QEvent::Wheel) { return QWidget::eventFilter(watched, event); }
        event->ignore();
        return true;
    }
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

void ContactEntry::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    fitPickers();
}

// The mode and the location share a line where the longest mode leaves enough
// room for the location.
void ContactEntry::fitPickers()
{
    constexpr int kPlace = 165;
    const int mode = m_mode->sizeHint().width();
    const bool one = !m_contact->picksBand() && width() >= mode + m_choices->spacing() + kPlace;
    m_mode->setMinimumWidth(one ? mode : 0);
    m_choices->setDirection(one ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
}

void ContactEntry::showPlaces()
{
    const StationPlaces* const places = m_contact->stationPlaces();
    m_from->setVisible(places);
    if (!places) { return; }
    const QSignalBlocker quiet(m_place);
    const QVector<QJsonObject>& all = places->all();
    bool same = m_place->count() == all.size();
    for (int i = 0; same && i < all.size(); ++i) {
        same = m_place->itemData(i).toString() == all.at(i).value("id").toString()
            && m_place->itemText(i) == StationPlaces::inWords(all.at(i), QStringLiteral(" · "));
    }
    if (!same) {
        m_place->clear();
        for (const QJsonObject& place : all) {
            m_place->addItem(StationPlaces::inWords(place, QStringLiteral(" · ")), place.value("id").toString());
        }
    }
    m_place->setPlaceholderText(all.isEmpty() ? tr("No locations saved") : tr("Choose your location"));
    m_place->setEnabled(!all.isEmpty());
    m_place->setToolTip(all.isEmpty() ? tr("Add one under Your station locations in the logbook.") : QString());
    m_place->setCurrentIndex(m_place->findData(places->inUse()));
}

void ContactEntry::refreshContest()
{
    const ContestInProgress& contest = *m_contact->contest();
    const bool runs = contest.isRunning();
    m_grid->setVisible(!runs);
    m_exchange->setVisible(runs);
    for (QWidget* const field : std::as_const(m_words)) { field->setVisible(!runs); }
    m_sends->setVisible(runs);
    if (!runs) { return; }
    const ContestSession& session = contest.session();
    const bool fieldDay = Contests::isFieldDay(session.contest);
    setWords(findChild<QLabel*>(QStringLiteral("exchangeTitle")), fieldDay ? tr("Class, section") : tr("Zone"));
    m_fields.value(QStringLiteral("SRX_STRING"))->setAccessibleName(fieldDay ? tr("Class and section") : tr("Zone"));
    QStringList words{tr("You send %1.").arg(fieldDay ? session.sent
        : m_contact->value(QStringLiteral("RST_SENT")).trimmed() + u' ' + session.sent)};
    if (contest.number() > 0) {
        words << tr("Contact %1.").arg(contest.number());
    } else if (!contest.unavailableReason().isEmpty()) {
        words << tr("The Core cannot be reached, so contacts are saved without a number.");
    }
    const QString mode = ContactFields::modeGroup(m_contact->value(QStringLiteral("MODE")), m_contact->value(QStringLiteral("SUBMODE")));
    if (const QString why = contest.outside(m_contact->value(QStringLiteral("BAND")), mode); !why.isEmpty()) { words << why; }
    setWords(m_sends, words.join(u' '));
}

void ContactEntry::refresh()
{
    showPlaces();
    const ContactInProgress& contact = *m_contact;
    refreshContest();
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
    CountryFlags::putBeside(m_who, contact.worked().country);
    const QString where = contact.places()->words(contact.value("POTA_REF"), contact.value("SOTA_REF"));
    setWords(m_where, where);
    m_where->setVisible(!where.isEmpty());

    const auto pick = [](QComboBox* box, const QString& name) {
        const QSignalBlocker quiet(box);
        const int at = box->findData(name);
        if (box->currentIndex() != at) { box->setCurrentIndex(at); }
    };
    pick(m_band, contact.value(QStringLiteral("BAND")));
    const QString mode = ContactFields::modeName(contact.value(QStringLiteral("MODE")), contact.value(QStringLiteral("SUBMODE")));
    if (!mode.isEmpty() && m_mode->findData(mode) < 0) { addMode(m_mode, mode); } // The radio has some that are not listed.
    pick(m_mode, mode);
    m_band->setVisible(contact.picksBand());
    fitPickers();

    const QString problem = contact.problem();
    m_log->setEnabled(problem.isEmpty() && !contact.isSaving());
    m_log->setToolTip(problem);
    const std::optional<QString> before = contact.replaced();
    m_back->setVisible(before.has_value());
    if (before) { m_back->setText(before->isEmpty() ? tr("Bring back what you typed") : tr("Go back to %1").arg(*before)); }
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
