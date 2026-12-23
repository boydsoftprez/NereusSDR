// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original editor for logged contacts.
#include "ContactEditor.h"

#include "core/AdifLog.h"
#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LogbookWire.h"
#include "core/logbook/LogbookWorker.h"
#include "gui/logbook/LogChanger.h"
#include "gui/logbook/PanelButton.h"
#include "models/logbook/LogbookAccess.h"

#include <QComboBox>
#include <QGridLayout>
#include <QJsonArray>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTimeZone>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

const QString kTime = QStringLiteral("TIME");
const QStringList kModes{QStringLiteral("USB"),    QStringLiteral("LSB"),   QStringLiteral("SSB"),   QStringLiteral("CW"),
                         QStringLiteral("FT8"),    QStringLiteral("FT4"),   QStringLiteral("AM"),    QStringLiteral("FM"),
                         QStringLiteral("RTTY"),   QStringLiteral("PSK31"), QStringLiteral("PSK63"), QStringLiteral("FREEDV"),
                         QStringLiteral("VARA HF"), QStringLiteral("OLIVIA")};

QDateTime timeIn(const QString& text)
{
    const QString words = text.simplified();
    for (const char* const format : {"yyyy-MM-dd HH:mm:ss", "yyyy-MM-dd HH:mm"}) {
        const QDateTime at = QDateTime::fromString(words, QString::fromLatin1(format));
        if (at.isValid()) { return QDateTime(at.date(), at.time(), QTimeZone::utc()); }
    }
    return {};
}

QString megahertz(QString text) { return text.trimmed().replace(u',', u'.'); }

// The names an operator knows, for the history.
QString nameFor(const QString& field)
{
    static const QHash<QString, const char*> names{
        {QStringLiteral("CALL"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "Callsign")},
        {QStringLiteral("QSO_DATE"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "Date")},
        {QStringLiteral("TIME_ON"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "Time")},
        {QStringLiteral("FREQ"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "MHz")},
        {QStringLiteral("BAND"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "Band")},
        {QStringLiteral("MODE"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "Mode")},
        {QStringLiteral("RST_SENT"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "Sent")},
        {QStringLiteral("RST_RCVD"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "Received")},
        {QStringLiteral("NAME"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "Name")},
        {QStringLiteral("GRIDSQUARE"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "Grid")},
        {QStringLiteral("QTH"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "QTH")},
        {QStringLiteral("STATE"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "State")},
        {QStringLiteral("COUNTRY"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "Country")},
        {QStringLiteral("TX_PWR"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "Power")},
        {QStringLiteral("COMMENT"), QT_TRANSLATE_NOOP("NereusSDR::ContactEditor", "Comment")}};
    const auto name = names.constFind(field);
    return name == names.cend() ? field : ContactEditor::tr(*name);
}

QString inWords(const LogChange& change)
{
    const QString at = change.madeAt.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm"));
    QString what = change.action == LogAction::Add    ? ContactEditor::tr("Logged")
        : change.action == LogAction::Delete          ? ContactEditor::tr("Deleted")
        : change.action == LogAction::Restore         ? ContactEditor::tr("Restored")
        : change.fields.isEmpty()                     ? change.title // Why something was not done.
                                                      : ContactEditor::tr("Edited");
    if (change.action == LogAction::Add && change.source == LogSource::Import) { what = ContactEditor::tr("Imported from a file"); }
    if (!change.device.isEmpty()) { what = ContactEditor::tr("%1 on %2").arg(what, change.device); }
    QStringList fields;
    if (change.action == LogAction::Edit) {
        for (auto it = change.fields.cbegin(); it != change.fields.cend(); ++it) {
            if (it.key().startsWith(u"APP_NEREUS")) { continue; }
            const auto shown = [](const QString& value) { return value.isEmpty() ? ContactEditor::tr("nothing") : value.simplified(); };
            fields << ContactEditor::tr("%1 from %2 to %3").arg(nameFor(it.key()), shown(it->first), shown(it->second));
        }
    }
    return ContactEditor::tr("%1 UTC  %2").arg(at, what) + (fields.isEmpty() ? QString() : QStringLiteral(": ") + fields.join(u"; "));
}

} // namespace

ContactEditor::ContactEditor(LogbookAccess* logbook, QWidget* parent, std::function<QDateTime()> now)
    : QDialog(parent), m_logbook(logbook), m_now(std::move(now)), m_changer(new LogChanger(logbook, this))
{
    setObjectName(QStringLiteral("contactEditor"));
    setWindowTitle(tr("Edit contact"));
    setStyleSheet(WorkspacePreview::lookQss(QStringLiteral("QDialog#contactEditor { background: %1; }").arg(Style::kAppBg), this));
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(16, 12, 16, 12);
    column->setSpacing(6);
    m_title = makeLabel(QStringLiteral("editorTitle"), 18, Style::kTextPrimary, this, true);
    column->addWidget(m_title);
    m_words = makeLabel(QStringLiteral("editorWords"), 12, Style::kTextSecondary, this);
    m_words->setWordWrap(true);
    column->addWidget(m_words);

    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(3);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(4, 1);
    grid->setColumnMinimumWidth(1, 190);
    grid->setColumnMinimumWidth(2, 10);
    grid->setColumnMinimumWidth(4, 190);
    addField(grid, 0, 0, QStringLiteral("CALL"), tr("Callsign"));
    addField(grid, 1, 0, kTime, tr("Time (UTC)"));
    addField(grid, 2, 0, QStringLiteral("FREQ"), tr("MHz"));
    addField(grid, 3, 0, QStringLiteral("BAND"), tr("Band"), ContactFields::bandNames());
    addField(grid, 4, 0, QStringLiteral("MODE"), tr("Mode"), kModes);
    addField(grid, 5, 0, QStringLiteral("RST_SENT"), tr("Sent"));
    addField(grid, 6, 0, QStringLiteral("RST_RCVD"), tr("Received"));
    addField(grid, 0, 3, QStringLiteral("NAME"), tr("Name"));
    addField(grid, 1, 3, QStringLiteral("GRIDSQUARE"), tr("Grid"));
    addField(grid, 2, 3, QStringLiteral("QTH"), tr("QTH"));
    addField(grid, 3, 3, QStringLiteral("STATE"), tr("State"));
    addField(grid, 4, 3, QStringLiteral("COUNTRY"), tr("Country"), ContactFields::countryNames());
    addField(grid, 5, 3, QStringLiteral("TX_PWR"), tr("Power (W)"));
    addField(grid, 6, 3, QStringLiteral("COMMENT"), tr("Comment"));
    column->addLayout(grid);

    m_historyBox = new QWidget(this);
    auto* history = new QVBoxLayout(m_historyBox);
    history->setContentsMargins(0, 4, 0, 0);
    history->setSpacing(3);
    QLabel* const heading = makeLabel(QStringLiteral("editorHistoryTitle"), 12, Style::kTextSecondary, m_historyBox);
    heading->setText(tr("History"));
    history->addWidget(heading);
    m_history = new QPlainTextEdit(m_historyBox);
    m_history->setObjectName(QStringLiteral("editorHistory"));
    m_history->setAccessibleName(tr("History"));
    m_history->setReadOnly(true);
    m_history->setTabChangesFocus(true);
    m_history->setFixedHeight(84);
    QFont small = m_history->font();
    small.setPixelSize(12);
    m_history->setFont(small);
    m_history->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QPlainTextEdit { background: %1; color: %2; border: 1px solid %3; border-radius: 3px; }")
            .arg(Style::kInsetBg, Style::kTextPrimary, Style::kInsetBorder), m_history));
    history->addWidget(m_history);
    column->addWidget(m_historyBox);

    m_message = makeLabel(QStringLiteral("editorMessage"), 12, Style::kAmberText, this);
    m_message->setWordWrap(true);
    m_message->hide();
    column->addWidget(m_message);
    column->addStretch(1);
    auto* buttons = new QHBoxLayout;
    m_save = makePanelButton(QStringLiteral("editorSave"), tr("Save"), this, true);
    m_save->setDefault(true);
    connect(m_save, &QPushButton::clicked, this, &ContactEditor::save);
    QPushButton* const cancel = makePanelButton(QStringLiteral("editorCancel"), tr("Cancel"), this);
    cancel->setAutoDefault(false);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    buttons->addWidget(m_save);
    buttons->addWidget(cancel);
    buttons->addStretch(1);
    column->addLayout(buttons);
}

ContactEditor::~ContactEditor() = default;

void ContactEditor::addField(QGridLayout* grid, int row, int column, const QString& name, const QString& title,
                             const QStringList& choices)
{
    QLabel* const label = makeLabel(QStringLiteral("editorLabel_") + name, 12, Style::kTextSecondary, this);
    label->setText(title);
    Field field;
    if (choices.isEmpty()) {
        field.edit = new QLineEdit(this);
        field.edit->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kLineEditStyle), field.edit));
        connect(field.edit, &QLineEdit::textEdited, this, [this, name] { edited(name); });
        field.widget = field.edit;
    } else {
        field.list = new QComboBox(this);
        field.list->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        field.list->setMaxVisibleItems(16);
        field.list->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle), field.list));
        for (const QString& choice : choices) { field.list->addItem(choice, choice); }
        connect(field.list, &QComboBox::activated, this, [this, name] { edited(name); });
        field.widget = field.list;
    }
    field.widget->setObjectName(QStringLiteral("editor_") + name);
    field.widget->setAccessibleName(title);
    label->setBuddy(field.widget);
    field.problem = makeLabel(QStringLiteral("editorProblem_") + name, 12, Style::kRedBorder, this);
    field.problem->setWordWrap(true);
    field.problem->hide();
    grid->addWidget(label, row * 2, column);
    grid->addWidget(field.widget, row * 2, column + 1);
    grid->addWidget(field.problem, row * 2 + 1, column + 1);
    m_fields.insert(name, field);
}

QString ContactEditor::problemAt(const QString& name) const
{
    const Field field = m_fields.value(name);
    return field.problem && !field.problem->isHidden() ? field.problem->text() : QString();
}

void ContactEditor::setProblem(const QString& name, const QString& words)
{
    const Field field = m_fields.value(name);
    if (!field.problem) { return; }
    setWords(field.problem, words);
    field.problem->setVisible(!words.isEmpty());
    field.widget->setAccessibleDescription(words);
}

// As tall as what is in it, which is more when a problem takes two lines.
void ContactEditor::fit()
{
    layout()->activate();
    const int wide = std::max(width(), layout()->totalMinimumSize().width());
    resize(wide, layout()->hasHeightForWidth() ? layout()->totalHeightForWidth(wide) : layout()->totalSizeHint().height());
}

void ContactEditor::setBusy(bool busy)
{
    for (const Field& field : std::as_const(m_fields)) { field.widget->setEnabled(!busy); }
    m_save->setEnabled(!busy && !m_contacts.isEmpty());
}

void ContactEditor::open(QVector<QUuid> contacts)
{
    const int opened = ++m_opened;
    m_loading = true;
    m_contacts.clear();
    for (auto it = m_fields.cbegin(); it != m_fields.cend(); ++it) { setProblem(it.key(), {}); }
    m_message->hide();
    m_title->setText(contacts.size() == 1 ? tr("Edit contact") : tr("Edit %1").arg(contactsInWords(contacts.size())));
    QString words = tr("Only the fields you change are saved.");
    if (contacts.size() >= LogbookBackups::kLargeChange) { words += u' ' + tr("The log is backed up first."); }
    m_words->setText(words);
    m_historyBox->setVisible(contacts.size() == 1);
    setBusy(true);
    fit();
    QDialog::open();
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) {
        m_loading = false;
        m_message->setText(tr("There is no logbook in this window."));
        m_message->show();
        return;
    }
    struct Reading {
        QVector<QUuid> contacts;
        QVector<LogContact> found;
        qsizetype next{0};
        QString problem;
    };
    const auto reading = std::make_shared<Reading>(Reading{std::move(contacts), {}, 0, {}});
    log->inBatches(this, [reading](LogbookStore& store) {
        const qsizetype to = std::min<qsizetype>(reading->contacts.size(), reading->next + LogbookStore::kBatch);
        for (; reading->next < to; ++reading->next) {
            const std::optional<LogContact> contact = store.contact(reading->contacts.at(reading->next));
            if (!store.error().isEmpty()) {
                reading->problem = store.error();
                return false;
            }
            if (contact && !contact->deletedAt.isValid()) { reading->found.append(*contact); }
        }
        return reading->next < reading->contacts.size();
    }, [this, reading, opened] {
        if (opened != m_opened) { return; }
        m_loading = false;
        if (!reading->problem.isEmpty() || reading->found.isEmpty()) {
            m_message->setText(reading->problem.isEmpty() ? tr("This contact is not in the log any more.") : reading->problem);
            m_message->show();
            return;
        }
        m_contacts = reading->found;
        fill();
        setBusy(false);
        if (m_contacts.size() == 1) { askHistory(m_contacts.first().uid); }
        const Field& first = m_fields[m_contacts.size() == 1 ? QStringLiteral("CALL") : QStringLiteral("COMMENT")];
        first.widget->setFocus();
    });
}

QString ContactEditor::valueOf(const LogContact& contact, const QString& name)
{
    const LogEntry& entry = contact.entry;
    if (name == kTime) { return entry.timeOn.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")); }
    if (name == u"MODE") { return ContactFields::modeName(entry.mode, entry.submode); }
    if (name == u"BAND") { return entry.band.trimmed().toLower(); }
    if (name == u"COUNTRY") { return ContactFields::derive(entry).country; }
    return contact.field(name).trimmed();
}

void ContactEditor::fill()
{
    const LogContact& first = m_contacts.first();
    m_title->setText(m_contacts.size() == 1 ? first.entry.call.trimmed().toUpper()
                                            : tr("Edit %1").arg(contactsInWords(m_contacts.size())));
    for (auto it = m_fields.begin(); it != m_fields.end(); ++it) {
        Field& field = it.value();
        field.common = valueOf(first, it.key());
        field.different = std::any_of(m_contacts.cbegin(), m_contacts.cend(), [&](const LogContact& contact) {
            return valueOf(contact, it.key()) != field.common;
        });
        if (field.different) { field.common.clear(); }
        if (field.edit) { field.edit->setPlaceholderText(field.different ? tr("(different)") : QString()); }
        put(field, field.common, false);
    }
}

void ContactEditor::put(Field& field, const QString& value, bool changed)
{
    field.changed = changed;
    if (field.edit) {
        field.edit->setText(value);
        field.edit->setCursorPosition(0);
        return;
    }
    // The first line of a list is for no change, or for nothing at all.
    if (field.list->itemData(0).isNull() || field.list->itemData(0).toString().isEmpty()) { field.list->removeItem(0); }
    field.list->insertItem(0, field.different ? tr("(different)") : tr("Not set"), field.different ? QVariant() : QVariant(QString()));
    int index = field.different && !changed ? 0 : field.list->findData(value);
    if (index < 0) {
        field.list->addItem(value, value);
        index = field.list->count() - 1;
    }
    field.list->setCurrentIndex(index);
}

QString ContactEditor::valueIn(const QString& name) const
{
    const Field field = m_fields.value(name);
    return field.edit ? field.edit->text().trimmed() : field.list->currentData().toString();
}

void ContactEditor::edited(const QString& name)
{
    Field& field = m_fields[name];
    field.changed = valueIn(name) != field.common;
    setProblem(name, {});
    m_message->hide();
    if (name == u"FREQ") {
        bool number = false;
        const QString band = ContactFields::bandOf(megahertz(valueIn(name)).toDouble(&number));
        Field& bands = m_fields[QStringLiteral("BAND")];
        if (!field.changed) {
            put(bands, bands.common, false);
        } else if (number && !band.isEmpty()) {
            put(bands, band, band != bands.common);
        }
    }
    if (name == u"BAND") { setProblem(QStringLiteral("FREQ"), {}); }
    if (name == u"FREQ") { setProblem(QStringLiteral("BAND"), {}); }
}

bool ContactEditor::readFields(QMap<QString, QString>& out)
{
    bool ok = true;
    for (auto it = m_fields.cbegin(); it != m_fields.cend(); ++it) {
        if (!it->changed) { continue; }
        const QString value = valueIn(it.key());
        if (it.key() == kTime) {
            const QDateTime at = timeIn(value);
            if (!at.isValid()) {
                setProblem(kTime, value.isEmpty() ? tr("Enter the date and time.") : tr("Write the time as 2026-03-14 18:05."));
                ok = false;
                continue;
            }
            out.insert(QStringLiteral("QSO_DATE"), at.toString(QStringLiteral("yyyyMMdd")));
            out.insert(QStringLiteral("TIME_ON"), at.toString(QStringLiteral("HHmmss")));
        } else if (it.key() == u"MODE") {
            const auto [mode, submode] = ContactFields::modeNamed(value);
            out.insert(QStringLiteral("MODE"), mode);
            out.insert(QStringLiteral("SUBMODE"), submode);
        } else if (it.key() == u"FREQ") {
            bool number = false;
            const double mhz = megahertz(value).toDouble(&number);
            if (!value.isEmpty() && (!number || mhz <= 0)) {
                setProblem(it.key(), tr("%1 is not a frequency in MHz.").arg(value));
                ok = false;
                continue;
            }
            out.insert(it.key(), megahertz(value));
        } else if (it.key() == u"TX_PWR") {
            bool number = false;
            const double watts = megahertz(value).toDouble(&number);
            if (!value.isEmpty() && (!number || watts < 0)) {
                setProblem(it.key(), tr("%1 is not a number of watts.").arg(value));
                ok = false;
                continue;
            }
            out.insert(it.key(), megahertz(value));
        } else {
            out.insert(it.key(), it.key() == u"CALL" ? value.toUpper() : value);
        }
    }
    return ok;
}

void ContactEditor::save()
{
    if (m_loading || m_contacts.isEmpty() || m_changer->isBusy()) { return; }
    for (auto it = m_fields.cbegin(); it != m_fields.cend(); ++it) { setProblem(it.key(), {}); }
    QMap<QString, QString> fields;
    bool ok = readFields(fields);
    LogChanger::Job job;
    for (const LogContact& contact : std::as_const(m_contacts)) {
        ContactChange change{contact.uid, LogAction::Edit, contact.rev, {}};
        for (auto it = fields.cbegin(); it != fields.cend(); ++it) {
            // A country that was worked out has to be saved to be the operator's.
            const bool country = it.key() == u"COUNTRY" && ContactFields::derive(contact.entry).country != it.value();
            if (country || !ContactFields::sameValue(it.key(), contact.field(it.key()), it.value())) {
                change.fields.insert(it.key(), it.value());
            }
        }
        if (change.fields.isEmpty()) { continue; }
        QMap<QString, QString> after = LogbookStore::fieldsIn(
            contact.adif.isEmpty() ? contact.entry.toAdifRecord().toUtf8() : contact.adif);
        for (auto it = change.fields.cbegin(); it != change.fields.cend(); ++it) { after.insert(it.key(), it.value()); }
        const bool noCall = after.value(QStringLiteral("CALL")).trimmed().isEmpty();
        if (noCall) { after.insert(QStringLiteral("CALL"), QStringLiteral("K1A")); } // One is needed to read the rest.
        const QVector<LogEntry> parsed = AdifLog::parse(LogbookStore::recordFrom(after));
        QVector<ContactFields::Problem> problems = ContactFields::findProblems(parsed.value(0), m_now());
        if (noCall) { problems.append({QStringLiteral("CALL"), tr("Enter a callsign.")}); }
        for (const ContactFields::Problem& problem : std::as_const(problems)) {
            // What was wrong before and is left alone does not stand in the way.
            const QString name = problem.field == u"TIME_ON" ? kTime : problem.field;
            const bool pair = name == u"FREQ" || name == u"BAND";
            const bool touched = pair ? m_fields.value(QStringLiteral("FREQ")).changed || m_fields.value(QStringLiteral("BAND")).changed
                                      : m_fields.value(name).changed;
            if (!touched) { continue; }
            ok = false;
            if (problemAt(name).isEmpty()) {
                setProblem(name, m_contacts.size() == 1
                                     ? problem.words
                                     : tr("%1: %2").arg(contact.entry.call.trimmed().toUpper(), problem.words));
            }
        }
        job.changes.append(change);
    }
    fit();
    if (!ok) {
        for (const Field& field : std::as_const(m_fields)) {
            if (!field.problem->isHidden()) {
                field.widget->setFocus();
                break;
            }
        }
        return;
    }
    if (job.changes.isEmpty()) {
        accept();
        return;
    }
    const qsizetype count = job.changes.size();
    job.title = tr("Edited %1").arg(contactsInWords(count));
    setBusy(true);
    m_changer->run(job, [this](const LogChanger::Outcome& outcome) {
        setBusy(false);
        if (outcome.done == 0) {
            m_message->setText(outcome.problem);
            m_message->show();
            return;
        }
        QStringList words{tr("Changed %1.").arg(contactsInWords(outcome.done))};
        if (!outcome.problem.isEmpty()) { words << outcome.problem; }
        accept();
        emit saved(words.join(u' '), outcome.group);
    });
}

void ContactEditor::askHistory(const QUuid& contact)
{
    const QString reason = m_logbook->unavailableReason();
    if (m_logbook->state() != LogbookAccess::State::Ready) {
        m_history->setPlainText(tr("The Core keeps the history. %1").arg(reason));
        return;
    }
    m_history->setPlainText(tr("Asking the Core…"));
    m_logbook->ask({{"type", "history"}, {"uid", contact.toString(QUuid::WithoutBraces)}},
                   [self = QPointer<ContactEditor>(this), opened = m_opened](const QJsonObject& answer) {
        if (!self || opened != self->m_opened) { return; }
        if (!answer.value("ok").toBool()) {
            self->m_history->setPlainText(tr("The history could not be read. %1").arg(answer.value("reason").toString()));
            return;
        }
        QStringList lines;
        for (const QJsonValue& value : answer.value("changes").toArray()) {
            if (const std::optional<LogChange> change = LogbookWire::changeFrom(value.toObject())) { lines << inWords(*change); }
        }
        if (answer.value("more").toBool()) { lines << tr("Older changes are not shown."); }
        self->m_history->setPlainText(lines.isEmpty() ? tr("No changes are recorded for this contact.") : lines.join(u'\n'));
    });
}

} // namespace NereusSDR
