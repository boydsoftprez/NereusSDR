// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#include "ServicePage.h"

#include "core/logbook/ServiceQueue.h"
#include "gui/logbook/LogbookLook.h"
#include "gui/logbook/ServiceStates.h"
#include "models/RadioModel.h"
#include "models/logbook/LogbookAccess.h"

#include <QCheckBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLocale>
#include <QSignalBlocker>
#include <QTimer>

#include <memory>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr int kLabelWide = 120;
constexpr int kFieldWide = 420;

QString firstSentence(const QString& words)
{
    const qsizetype end = words.indexOf(QStringLiteral(". "));
    return end < 0 ? words : words.left(end + 1);
}

QCheckBox* makeBox(const QString& name, const QString& words, QWidget* parent)
{
    auto* const box = new QCheckBox(words, parent);
    box->setObjectName(name);
    box->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kCheckBoxStyle), box)
                       + WorkspacePreview::lookQss(Style::darkPageDisabledRules(), box));
    return box;
}

} // namespace

// ---- how a service is ------------------------------------------------------

ServiceStrip::ServiceStrip(const QString& name, QWidget* parent) : QWidget(parent)
{
    setObjectName(name);
    setAttribute(Qt::WA_StyledBackground);
    auto* const column = new QVBoxLayout(this);
    column->setContentsMargins(12, 8, 12, 8);
    column->setSpacing(2);
    m_title = makeLabel(QStringLiteral("stripTitle"), 13, Style::kTextPrimary, this, true);
    m_words = makeLabel(QStringLiteral("stripWords"), 12, Style::kTextPrimary, this);
    for (QLabel* const label : {m_title, m_words}) {
        label->setWordWrap(true);
        column->addWidget(label);
    }
}

QColor ServiceStrip::colour(Look look)
{
    switch (look) {
    case Look::Working: return WorkspacePreview::statusColour(QColor(QLatin1String(Style::kGreenText)), "ok");
    case Look::Waiting: return WorkspacePreview::statusColour(QColor(QLatin1String(Style::kAmberText)), "measured");
    case Look::Broken: return WorkspacePreview::statusColour(QColor(QLatin1String(Style::kRedBorder)), "danger");
    case Look::Busy: return LogbookLook::colour(Style::kAccent, "accent");
    case Look::Off: break;
    }
    return LogbookLook::colour(Style::kTextSecondary, "text-secondary");
}

void ServiceStrip::tell(Look look, const QString& title, const QString& words)
{
    setWords(m_title, title);
    setWords(m_words, words);
    m_words->setVisible(!words.isEmpty());
    const QColor line = colour(look);
    const QString style = QStringLiteral("QWidget#%1 { background: rgba(%2,%3,%4,0.10); border: 1px solid %5; "
                                         "border-left: 4px solid %5; border-radius: 3px; }")
                              .arg(objectName()).arg(line.red()).arg(line.green()).arg(line.blue()).arg(line.name());
    if (styleSheet() != style) { setStyleSheet(style); }
}

// ---- a sign-in ---------------------------------------------------------------

SignInForm::SignInForm(const QString& service, const QVector<Field>& fields, QWidget* parent) : QWidget(parent)
{
    setObjectName(service + QStringLiteral("SignIn"));
    auto* const column = new QVBoxLayout(this);
    column->setContentsMargins(0, 4, 0, 0);
    column->setSpacing(6);
    m_replace = makeButton(service + QStringLiteral("Replace"), tr("Replace…"), this);
    for (const Field& field : fields) {
        auto* const line = new QHBoxLayout;
        line->setSpacing(8);
        QLabel* const label = makeLabel(QStringLiteral("fieldLabel"), 12, Style::kTextSecondary, this);
        label->setText(field.label);
        label->setMinimumWidth(kLabelWide);
        line->addWidget(label);
        auto* const edit = new QLineEdit(this);
        edit->setObjectName(service + field.name.left(1).toUpper() + field.name.mid(1));
        dressField(edit);
        edit->setMaximumWidth(kFieldWide);
        edit->setPlaceholderText(field.hint);
        edit->setAccessibleName(field.label);
        if (field.secret) {
            edit->setEchoMode(QLineEdit::Password);
            edit->setInputMethodHints(Qt::ImhHiddenText | Qt::ImhSensitiveData | Qt::ImhNoPredictiveText);
        }
        label->setBuddy(edit);
        QLabel* const saved = makeLabel(edit->objectName() + QStringLiteral("Saved"), 12, Style::kTextPrimary, this);
        saved->setText(tr("Saved"));
        line->addWidget(edit, 1);
        line->addWidget(saved);
        if (field.secret) { line->addWidget(m_replace); }
        line->addStretch(field.secret ? 1 : 0);
        column->addLayout(line);
        m_rows.append({field, edit, saved});
        connect(edit, &QLineEdit::returnPressed, this, &SignInForm::press);
        connect(edit, &QLineEdit::textEdited, this, &SignInForm::edited);
    }
    auto* const line = new QHBoxLayout;
    line->setSpacing(6);
    line->addSpacing(kLabelWide + 8);
    m_test = makeButton(service + QStringLiteral("Test"), tr("Test and save"), this, true);
    m_cancel = makeButton(service + QStringLiteral("Cancel"), tr("Cancel"), this);
    m_signOut = makeButton(service + QStringLiteral("Disconnect"), tr("Disconnect"), this);
    for (QPushButton* const one : {m_replace, m_test, m_cancel, m_signOut}) { one->setAutoDefault(false); }
    for (QPushButton* const one : {m_test, m_cancel, m_signOut}) { line->addWidget(one); }
    line->addStretch(1);
    column->addLayout(line);
    m_said = makeLabel(service + QStringLiteral("Said"), 12, Style::kTextPrimary, this);
    m_said->setWordWrap(true);
    m_said->hide();
    column->addWidget(m_said);
    connect(m_replace, &QPushButton::clicked, this, [this] {
        m_replacing = true;
        say({}, false);
        refresh();
        m_rows.first().edit->setFocus();
    });
    connect(m_cancel, &QPushButton::clicked, this, [this] {
        say({}, false);
        done();
        emit edited();
    });
    connect(m_test, &QPushButton::clicked, this, &SignInForm::press);
    connect(m_signOut, &QPushButton::clicked, this, &SignInForm::signOutWanted);
    refresh();
}

void SignInForm::press()
{
    if (!m_test->isEnabled()) { return; }
    if (!isEntering()) {
        emit testWanted({});
        return;
    }
    for (const Row& row : std::as_const(m_rows)) {
        if (row.edit->text().trimmed().isEmpty()) {
            say(tr("Enter the %1.").arg(row.field.label.toLower()), true);
            row.edit->setFocus();
            return;
        }
    }
    emit testWanted(typed());
}

QJsonObject SignInForm::typed() const
{
    QJsonObject out;
    for (const Row& row : m_rows) {
        out.insert(row.field.name, row.field.secret ? row.edit->text() : row.edit->text().trimmed());
    }
    return out;
}

void SignInForm::setSignedIn(bool signedIn)
{
    if (signedIn == m_signedIn) { return; }
    m_signedIn = signedIn;
    refresh();
}

void SignInForm::setBlocked(const QString& why)
{
    if (why == m_blocked) { return; }
    m_blocked = why;
    refresh();
}

void SignInForm::setBusy(bool busy)
{
    m_busy = busy;
    refresh();
}

void SignInForm::setKept(const QString& field, const QString& words)
{
    for (const Row& row : std::as_const(m_rows)) {
        if (row.field.name == field) { setWords(row.saved, words.isEmpty() ? tr("Saved") : words); }
    }
}

void SignInForm::say(const QString& words, bool isProblem)
{
    setWords(m_said, words);
    m_said->setVisible(!words.isEmpty());
    m_said->setStyleSheet(QStringLiteral("QLabel { color: %1; background: transparent; }")
        .arg(isProblem ? ServiceStrip::colour(ServiceStrip::Look::Broken).name()
                       : LogbookLook::colour(Style::kTextPrimary, "text").name()));
}

void SignInForm::done()
{
    for (const Row& row : std::as_const(m_rows)) { row.edit->clear(); }
    m_replacing = false;
    refresh();
}

void SignInForm::clearSecret()
{
    for (const Row& row : std::as_const(m_rows)) {
        if (row.field.secret) { row.edit->clear(); }
    }
}

void SignInForm::refresh()
{
    const bool entering = isEntering();
    const bool usable = m_blocked.isEmpty() && !m_busy;
    for (const Row& row : std::as_const(m_rows)) {
        row.edit->setVisible(entering);
        row.edit->setEnabled(usable);
        row.saved->setVisible(!entering);
    }
    m_replace->setVisible(!entering);
    m_cancel->setVisible(m_signedIn && m_replacing);
    m_signOut->setVisible(m_signedIn && !m_replacing);
    m_test->setText(m_busy ? tr("Testing…") : entering ? tr("Test and save") : tr("Test"));
    for (QPushButton* const one : {m_replace, m_test, m_signOut}) {
        one->setEnabled(usable);
        one->setToolTip(m_blocked);
    }
}

// ---- a switch ------------------------------------------------------------------

ServiceSwitch::ServiceSwitch(const QString& name, const QString& words, const QString& more, QWidget* parent)
    : QWidget(parent), m_words(more)
{
    auto* const column = new QVBoxLayout(this);
    column->setContentsMargins(0, 2, 0, 2);
    column->setSpacing(1);
    m_box = makeBox(name, words, this);
    column->addWidget(m_box);
    m_more = makeLabel(name + QStringLiteral("More"), 12, Style::kTextSecondary, this);
    m_more->setWordWrap(true);
    m_more->setIndent(22);
    column->addWidget(m_more);
    setBlocked({});
    connect(m_box, &QCheckBox::clicked, this, &ServiceSwitch::pressed);
}

void ServiceSwitch::set(bool on)
{
    const QSignalBlocker quiet(m_box);
    m_box->setChecked(on);
}

bool ServiceSwitch::isOn() const { return m_box->isChecked(); }

void ServiceSwitch::setMore(const QString& words)
{
    m_words = words;
    if (m_box->isEnabled()) { setBlocked({}); }
}

void ServiceSwitch::setBlocked(const QString& why)
{
    m_box->setEnabled(why.isEmpty());
    setWords(m_more, why.isEmpty() ? m_words : why);
    m_more->setVisible(!m_more->text().isEmpty());
    m_box->setAccessibleDescription(m_more->text());
}

// ---- locations -------------------------------------------------------------------

LocationTable::LocationTable(const QString& name, const QString& goesTo, QWidget* parent) : QWidget(parent), m_goesTo(goesTo)
{
    setObjectName(name);
    m_grid = new QGridLayout(this);
    m_grid->setContentsMargins(0, 0, 0, 0);
    m_grid->setHorizontalSpacing(14);
    m_grid->setVerticalSpacing(5);
    m_grid->setColumnStretch(0, 1);
    m_grid->setColumnStretch(1, 1);
}

QString LocationTable::wordsFor(const Row& row) { return row.detail.isEmpty() ? row.name : tr("%1  ·  %2").arg(row.name, row.detail); }

void LocationTable::fill(const QVector<Row>& rows, const QVector<Choice>& choices)
{
    // A list that is open, or a field being typed in, is not taken away for the
    // same again.
    if (m_shown && rows == m_rows && choices == m_choices) { return; }
    // Nor is it when only the words beside it are others, as each time a
    // contact is logged.
    const auto isSame = [](const Row& a, const Row& b) { return a.id == b.id && a.name == b.name && a.value == b.value && a.note == b.note; };
    if (m_shown && choices == m_choices && std::equal(rows.cbegin(), rows.cend(), m_rows.cbegin(), m_rows.cend(), isSame)) {
        for (qsizetype i = 0; i < rows.size(); ++i) { m_names.at(i)->setText(wordsFor(rows.at(i))); }
        m_rows = rows;
        return;
    }
    // One that is being typed in would save the half of it as it goes.
    const QList<QLineEdit*> edits = findChildren<QLineEdit*>();
    if (std::any_of(edits.cbegin(), edits.cend(), [](const QLineEdit* edit) { return !edit->signalsBlocked() && edit->isModified(); })) {
        return; // The next time.
    }
    for (QLineEdit* const edit : edits) { edit->blockSignals(true); }
    m_names.clear();
    m_shown = true;
    m_rows = rows;
    m_choices = choices;
    while (QLayoutItem* const taken = m_grid->takeAt(0)) {
        const std::unique_ptr<QLayoutItem> item(taken);
        if (QWidget* const old = item->widget()) {
            old->hide();
            old->deleteLater();
        }
    }
    if (rows.isEmpty()) {
        QLabel* const none = makeLabel(QStringLiteral("tableEmpty"), 12, Style::kTextSecondary, this);
        none->setText(tr("Your station locations show here once you have some."));
        none->setWordWrap(true);
        m_grid->addWidget(none, 0, 0, 1, 2);
        return;
    }
    int at = 0;
    for (const QString& head : {tr("When you log from"), m_goesTo}) {
        QLabel* const label = makeLabel(QStringLiteral("tableHead"), 12, Style::kTextSecondary, this, true);
        label->setText(head);
        m_grid->addWidget(label, 0, at++);
    }
    int line = 1;
    for (const Row& row : rows) {
        QLabel* const name = makeLabel(QStringLiteral("rowName"), 12, Style::kTextPrimary, this);
        name->setText(wordsFor(row));
        m_names.append(name);
        name->setWordWrap(true);
        m_grid->addWidget(name, line, 0);
        QWidget* field = nullptr;
        if (choices.isEmpty()) {
            auto* const edit = new QLineEdit(row.value.toString(), this);
            edit->setObjectName(objectName() + QStringLiteral("Row%1").arg(line));
            dressField(edit);
            connect(edit, &QLineEdit::editingFinished, this, [this, edit, id = row.id, before = row.value.toString()] {
                edit->setModified(false);
                if (edit->text().trimmed() != before) { emit chosen(id, edit->text().trimmed()); }
            });
            field = edit;
        } else {
            auto* const list = new QComboBox(this);
            list->setObjectName(objectName() + QStringLiteral("Row%1").arg(line));
            list->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle), list)
                                + WorkspacePreview::lookQss(Style::darkPageDisabledRules(), list));
            list->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            list->setMinimumContentsLength(16);
            for (const Choice& choice : choices) { list->addItem(choice.words, choice.value); }
            const auto place = std::find_if(choices.cbegin(), choices.cend(), [&row](const Choice& c) { return c.value == row.value; });
            if (place == choices.cend()) { list->addItem(tr("%1 (not there now)").arg(row.value.toString()), row.value); }
            list->setCurrentIndex(int(place - choices.cbegin()));
            connect(list, &QComboBox::activated, this, [this, list, id = row.id] { emit chosen(id, list->currentData()); });
            field = list;
        }
        field->setAccessibleName(tr("Where %1 goes").arg(row.name));
        m_grid->addWidget(field, line++, 1);
        if (!row.note.isEmpty()) {
            QLabel* const note = makeLabel(QStringLiteral("rowNote"), 12, Style::kAmberText, this);
            note->setText(row.note);
            note->setWordWrap(true);
            m_grid->addWidget(note, line++, 0, 1, 2);
        }
    }
}

// ---- a page ------------------------------------------------------------------------

QString ServicePage::thisMachine() { return tr("this computer"); }

QString ServicePage::runsOnCore(bool remote) { return remote ? tr("Runs on the Core") : tr("Runs on this computer"); }
QString ServicePage::runsHere(bool remote) { return remote ? tr("Runs on %1").arg(thisMachine()) : tr("Runs on this computer"); }

ServicePage::ServicePage(const QString& title, RadioModel* model, const QStringList& services, QWidget* parent)
    : SetupPage(title, model, parent), m_states(new ServiceStates(model ? model->logbook() : nullptr, services, this))
{
    m_notice = makeLabel(QStringLiteral("logbookNotice"), 13, Style::kAmberText, this, true);
    m_notice->setWordWrap(true);
    m_notice->hide();
    addContent(m_notice);
    // Queued, because the page is not whole yet.
    connect(m_states, &ServiceStates::changed, this, [this] {
        setWords(m_notice, coreBlocked());
        m_notice->setVisible(!m_notice->text().isEmpty());
        showBefore();
        refresh();
    }, Qt::QueuedConnection);
}

bool ServicePage::isRemote() const
{
    const RadioModel* const radio = const_cast<ServicePage*>(this)->model();
    return radio && radio->role() == RadioModel::Role::Remote;
}

LogbookAccess* ServicePage::logbook() const
{
    const RadioModel* const radio = const_cast<ServicePage*>(this)->model();
    return radio ? radio->logbook() : nullptr;
}

QJsonObject ServicePage::stateOf(const QString& service) const { return m_states->of(service); }

QString ServicePage::coreBlocked() const
{
    const LogbookAccess* const log = logbook();
    if (!log) { return tr("There is no log in this window."); }
    if (log->state() == LogbookAccess::State::NeedsNewerCore) { return tr("This Core needs an update for the logbook."); }
    if (log->state() == LogbookAccess::State::Ready) { return {}; }
    const QString why = log->unavailableReason();
    return why.isEmpty() ? tr("The Core is not connected. You can change this once it is back.") : why;
}

QString ServicePage::blocked(const QString& service) const
{
    if (const QString why = coreBlocked(); !why.isEmpty()) { return why; }
    const QJsonObject json = stateOf(service);
    if (json.contains("failed")) { return reasonIn(json.value("failed").toObject()); }
    return json.isEmpty() ? tr("Asking how this service is…") : QString();
}

QString ServicePage::signInBlocked(const QString& service) const
{
    if (const QString why = blocked(service); !why.isEmpty()) { return why; }
    const QJsonValue can = stateOf(service).value("canSignIn");
    if (can.toBool()) { return {}; }
    const QString noPlace = tr("This Core has no safe place to keep a sign-in.");
    if (can.isBool()) { return noPlace; }
    if (service != u"wavelog") { return tr("This service is not ready in this version."); }
    // Wavelog does not run there. The Core's QRZ part, which keeps its sign-in
    // in the same place, knows whether there is one.
    const QJsonValue place = stateOf(QStringLiteral("qrz")).value("canSignIn");
    return place.isBool() && !place.toBool() ? noPlace : tr("Wavelog is not running on this Core.");
}

QString ServicePage::reasonIn(const QJsonObject& answer)
{
    if (answer.value("unknown").toBool()) { return tr("This service is not ready in this version."); }
    const QString reason = answer.value("reason").toString();
    return reason.isEmpty() ? tr("The Core did not answer. Try again in a moment.") : reason;
}

void ServicePage::ask(const QString& service, const QString& what, QJsonObject more, std::function<void(const QJsonObject&)> done,
                      int tries)
{
    constexpr int kAgainMs = 1000;
    constexpr int kMostTries = 60;
    LogbookAccess* const log = logbook();
    if (!log) { return; }
    more.insert("type", "service");
    more.insert("service", service);
    more.insert("do", what);
    log->ask(more, [service, what, more, done, tries, self = QPointer<ServicePage>(this)](const QJsonObject& answer) {
        if (!self) { return; }
        if (answer.value("busy").toBool() && tries < kMostTries) {
            QTimer::singleShot(kAgainMs, self.data(), [=] { self->ask(service, what, more, done, tries + 1); });
            return;
        }
        done(answer);
    });
}

void ServicePage::askAgain() { m_states->refresh(); }

void ServicePage::showEvent(QShowEvent* event)
{
    SetupPage::showEvent(event);
    m_states->watch(true);
    emit m_states->changed();
}

void ServicePage::hideEvent(QHideEvent* event)
{
    SetupPage::hideEvent(event);
    m_states->watch(false);
}

QVBoxLayout* ServicePage::section(const QString& title, const QString& runs)
{
    auto* const box = new QWidget(this);
    auto* const column = new QVBoxLayout(box);
    column->setContentsMargins(0, 8, 0, 10);
    column->setSpacing(6);
    auto* const line = new QHBoxLayout;
    QLabel* const name = makeLabel(QStringLiteral("sectionTitle"), 14, Style::kTextPrimary, box, true);
    name->setText(title);
    line->addWidget(name);
    line->addStretch(1);
    if (!runs.isEmpty()) {
        QLabel* const where = makeLabel(QStringLiteral("runsOn"), 12, Style::kTextSecondary, box);
        where->setText(runs);
        line->addWidget(where);
    }
    column->addLayout(line);
    auto* const rule = new QWidget(box);
    rule->setFixedHeight(1);
    rule->setAttribute(Qt::WA_StyledBackground);
    rule->setStyleSheet(QStringLiteral("background: %1;").arg(LogbookLook::colour(Style::kBorder, "border").name()));
    column->addWidget(rule);
    addContent(box);
    return column;
}

QLabel* ServicePage::words(QVBoxLayout* column, const QString& name, const QString& text, bool dim)
{
    QLabel* const label = makeLabel(name, 12, dim ? Style::kTextSecondary : Style::kTextPrimary, column->parentWidget());
    label->setWordWrap(true);
    label->setText(text);
    column->addWidget(label);
    return label;
}

ServiceStrip* ServicePage::strip(QVBoxLayout* column, const QString& service)
{
    auto* const out = new ServiceStrip(service + QStringLiteral("Strip"), column->parentWidget());
    column->addWidget(out);
    return out;
}

QPushButton* ServicePage::button(QHBoxLayout* row, const QString& name, const QString& words, bool main)
{
    QPushButton* const out = makeButton(name, words, this, main);
    out->setAutoDefault(false);
    row->addWidget(out);
    return out;
}

void ServicePage::disable(QPushButton* button, const QString& why)
{
    button->setEnabled(why.isEmpty());
    button->setToolTip(why);
}

void ServicePage::showStrip(ServiceStrip* strip, const QString& service, const QString& working, const QString& does)
{
    using Look = ServiceStrip::Look;
    if (const QString why = blocked(service); !why.isEmpty()) {
        const bool asking = coreBlocked().isEmpty() && stateOf(service).isEmpty();
        strip->tell(asking ? Look::Busy : Look::Off, asking ? tr("Checking…") : tr("Not available now"), why);
        return;
    }
    const QJsonObject json = stateOf(service);
    const QString state = json.value("state").toString();
    const QString problem = json.value("problem").toString();
    const int waiting = json.value("waiting").toInt();
    if (!json.value("canSignIn").toBool() && !json.value("signedIn").toBool()) {
        strip->tell(Look::Off, tr("Not set up"), signInBlocked(service));
    } else if (!problem.isEmpty()) {
        const QString title = firstSentence(problem);
        strip->tell(state == u"broken" ? Look::Broken : Look::Waiting, title, problem.mid(title.size()).trimmed());
    } else if (!json.value("signedIn").toBool()) {
        strip->tell(Look::Off, tr("Not set up"), does);
    } else if (state == u"off" && json.contains("enabled")) {
        strip->tell(Look::Off, tr("Signed in. Nothing is sent."), does);
    } else if (state == u"broken") {
        strip->tell(Look::Broken, tr("%1 is not working.").arg(serviceName(service)), {});
    } else if (waiting > 0) {
        strip->tell(Look::Waiting, waiting == 1 ? tr("1 contact is waiting to go") : tr("%1 are waiting to go").arg(contacts(waiting)),
                    working);
    } else {
        strip->tell(Look::Working, tr("Working"), working);
    }
}

SignInForm* ServicePage::signInForm(QVBoxLayout* column, const QString& service, const QVector<SignInForm::Field>& fields)
{
    auto* const form = new SignInForm(service, fields, column->parentWidget());
    column->addWidget(form);
    connect(form, &SignInForm::testWanted, this, [this, form, service](const QJsonObject& entered) {
        const bool keep = !entered.isEmpty();
        const bool before = stateOf(service).value("signedIn").toBool();
        form->setBusy(true);
        form->say(tr("Asking %1…").arg(serviceName(service)), false);
        ask(service, keep ? QStringLiteral("signIn") : QStringLiteral("test"), entered, [this, form, keep, before](const QJsonObject& answer) {
            form->setBusy(false);
            if (!answer.value("ok").toBool()) {
                form->clearSecret();
                form->say(reasonIn(answer) + (keep && before ? u' ' + tr("The one from before is still in use.") : QString()), true);
            } else {
                form->say(!keep ? tr("It works.") : answer.value("newAccount").toBool()
                    ? tr("It works, and is saved. This is another account than before, so nothing is sent until you turn that on below.")
                    : tr("It works, and is saved."), false);
                if (keep) { form->done(); }
            }
            askAgain();
        });
    });
    connect(form, &SignInForm::signOutWanted, this, [this, form, service] {
        form->setBusy(true);
        ask(service, QStringLiteral("signOut"), {}, [this, form, service](const QJsonObject& answer) {
            form->setBusy(false);
            const bool ok = answer.value("ok").toBool();
            form->say(ok ? tr("%1 is disconnected. Your log is unchanged.").arg(serviceName(service)) : reasonIn(answer), !ok);
            askAgain();
        });
    });
    return form;
}

void ServicePage::showForm(SignInForm* form, const QString& service)
{
    form->setBlocked(signInBlocked(service));
    form->setSignedIn(stateOf(service).value("signedIn").toBool());
}

ServiceSwitch* ServicePage::sendSwitch(QVBoxLayout* column, const QString& service, const QString& text, const QString& more)
{
    QWidget* const parent = column->parentWidget();
    auto* const out = new ServiceSwitch(service + QStringLiteral("Send"), text, more, parent);
    column->addWidget(out);
    auto* const question = new QWidget(parent);
    question->setObjectName(service + QStringLiteral("Older"));
    auto* const inside = new QVBoxLayout(question);
    inside->setContentsMargins(22, 0, 0, 4);
    inside->setSpacing(5);
    QLabel* const asks = words(inside, service + QStringLiteral("OlderWords"), {}, false);
    auto* const line = new QHBoxLayout;
    line->setSpacing(6);
    QPushButton* const onlyNew = button(line, service + QStringLiteral("OnlyNew"), tr("Only new ones from now on"), true);
    QPushButton* const all = button(line, service + QStringLiteral("SendOlder"), tr("Send them too"));
    line->addStretch(1);
    inside->addLayout(line);
    question->hide();
    column->addWidget(question);
    QLabel* const said = words(column, service + QStringLiteral("SendSaid"));
    said->hide();
    const auto send = [this, service, out, question, asks, said](const QJsonObject& request) {
        question->hide();
        ask(service, QStringLiteral("set"), request, [this, service, out, question, asks, said](const QJsonObject& answer) {
            if (answer.value("needsStart").toBool()) {
                const int older = answer.value("older").toInt();
                setWords(asks, tr("%1 has not had %2 from before today.").arg(serviceName(service), contacts(older)));
                question->show();
                out->set(false);
                return;
            }
            const bool ok = answer.value("ok").toBool();
            setWords(said, ok ? QString() : reasonIn(answer));
            said->setVisible(!ok);
            if (!ok) { out->set(stateOf(service).value("enabled").toBool()); }
            askAgain();
        });
    };
    // Contacts from before sending was turned on stay here, and that is said.
    auto* const before = new QWidget(parent);
    auto* const beside = new QHBoxLayout(before);
    beside->setContentsMargins(22, 0, 0, 0);
    beside->setSpacing(8);
    QLabel* const left = makeLabel(service + QStringLiteral("BeforeWords"), 12, Style::kTextPrimary, before);
    left->setWordWrap(true);
    beside->addWidget(left, 1);
    QPushButton* const those = button(beside, service + QStringLiteral("SendBefore"), tr("Send them too"));
    before->hide();
    column->addWidget(before);
    m_before.insert(service, {before, left});
    connect(those, &QPushButton::clicked, this, [send] { send({{"enabled", true}, {"older", true}}); });
    connect(out, &ServiceSwitch::pressed, this, [send](bool on) { send({{"enabled", on}}); });
    connect(onlyNew, &QPushButton::clicked, this, [send] { send({{"enabled", true}, {"older", false}}); });
    connect(all, &QPushButton::clicked, this, [send] { send({{"enabled", true}, {"older", true}}); });
    return out;
}

void ServicePage::showBefore()
{
    for (auto it = m_before.cbegin(); it != m_before.cend(); ++it) {
        const QJsonObject json = stateOf(it.key());
        const int count = json.value("before").toInt();
        const QString day = json.value("beforeDay").toString();
        setWords(it->words, count == 1 ? tr("1 contact from before %1 was not sent.").arg(day)
                                       : tr("%1 from before %2 were not sent.").arg(contacts(count), day));
        it->line->setVisible(count > 0 && blocked(it.key()).isEmpty());
    }
}

QString ServicePage::contacts(qint64 count)
{
    return count == 1 ? tr("1 contact") : tr("%1 contacts").arg(QLocale(QLocale::English, QLocale::UnitedStates).toString(count));
}

QString ServicePage::when(const QString& iso)
{
    const QDateTime at = QDateTime::fromString(iso, Qt::ISODate).toLocalTime();
    if (!at.isValid()) { return {}; }
    const QString time = at.toString(QStringLiteral("HH:mm"));
    return at.date() == QDate::currentDate() ? tr("today at %1").arg(time)
                                             : tr("%1 at %2").arg(at.date().toString(QStringLiteral("yyyy-MM-dd")), time);
}

} // namespace NereusSDR
