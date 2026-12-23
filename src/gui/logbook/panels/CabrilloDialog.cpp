// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original contest log files.
#include "CabrilloDialog.h"

#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookWorker.h"
#include "gui/logbook/LogExporter.h"
#include "gui/logbook/LogbookLook.h"
#include "models/logbook/LogbookAccess.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLocale>
#include <QPlainTextEdit>
#include <QVBoxLayout>

#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

// Kept for the next contest. The name, the address and the email are not:
// settings go along in a support bundle.
constexpr auto kLocation = "LogbookContestLocation";
constexpr auto kClub = "LogbookContestClub";

struct Choice {
    const char* words;
    const char* tag;
};

} // namespace

CabrilloDialog* CabrilloDialog::open(LogbookAccess* logbook, const ContestSession& contest, QWidget* parent)
{
    auto* dialog = new CabrilloDialog(logbook, contest, parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->QDialog::open();
    return dialog;
}

CabrilloDialog::CabrilloDialog(LogbookAccess* logbook, const ContestSession& contest, QWidget* parent)
    : QDialog(parent), m_logbook(logbook)
{
    setObjectName(QStringLiteral("cabrilloDialog"));
    setWindowTitle(tr("Export Cabrillo"));
    setStyleSheet(WorkspacePreview::lookQss(QStringLiteral("QDialog#cabrilloDialog { background: %1; }").arg(Style::kAppBg), this));
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(16, 12, 16, 12);
    column->setSpacing(8);
    m_title = makeLabel(QStringLiteral("cabrilloTitle"), 15, Style::kTextPrimary, this, true);
    m_title->setWordWrap(true);
    column->addWidget(m_title);
    auto* rows = new QGridLayout;
    rows->setHorizontalSpacing(10);
    rows->setVerticalSpacing(6);
    rows->setColumnStretch(1, 1);
    rows->setColumnStretch(3, 1);
    int at = 0;
    const auto add = [&](const QString& words, QWidget* field, int side, bool wide = false) {
        QLabel* const label = makeLabel(field->objectName() + QStringLiteral("Title"), 13, Style::kTextSecondary, this);
        label->setText(words);
        label->setBuddy(field);
        field->setAccessibleName(words);
        rows->addWidget(label, at, side * 2, field->inherits("QPlainTextEdit") ? Qt::AlignTop : Qt::AlignVCenter);
        rows->addWidget(field, at, side * 2 + 1, 1, wide ? 3 : 1);
        if (side == 1 || wide) { ++at; }
    };
    const auto combo = [this](const char* key, const QList<Choice>& choices) {
        auto* box = new QComboBox(this);
        box->setObjectName(QString::fromLatin1(key));
        box->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle) + Style::darkPageDisabledRules(), box));
        for (const Choice& one : choices) { box->addItem(tr(one.words), QString::fromLatin1(one.tag)); }
        connect(box, &QComboBox::currentIndexChanged, this, &CabrilloDialog::check);
        return box;
    };
    const auto edit = [this](const char* key) {
        auto* field = new QLineEdit(this);
        field->setObjectName(QString::fromLatin1(key));
        dressField(field);
        connect(field, &QLineEdit::textChanged, this, &CabrilloDialog::check);
        return field;
    };
    const auto lines = [this](const char* key, int count) {
        auto* field = new QPlainTextEdit(this);
        field->setObjectName(QString::fromLatin1(key));
        field->setTabChangesFocus(true);
        field->setStyleSheet(WorkspacePreview::lookQss(
            QStringLiteral("QPlainTextEdit { background: %1; color: %2; border: 1px solid %3; border-radius: 3px; }")
                .arg(Style::kInsetBg, Style::kTextPrimary, Style::kInsetBorder), field));
        field->setFixedHeight(field->fontMetrics().lineSpacing() * count + 14);
        return field;
    };
    m_operator = combo("cabrilloOperator", {{QT_TR_NOOP("Single operator"), "SINGLE-OP"}, {QT_TR_NOOP("Several operators"), "MULTI-OP"},
                                            {QT_TR_NOOP("Check log only"), "CHECKLOG"}});
    add(tr("Operators"), m_operator, 0);
    m_transmitter = combo("cabrilloTransmitter", {{QT_TR_NOOP("One"), "ONE"}, {QT_TR_NOOP("Two"), "TWO"},
                                                  {QT_TR_NOOP("Unlimited"), "UNLIMITED"}});
    add(tr("Transmitters"), m_transmitter, 1);
    m_power = combo("cabrilloPower", {{QT_TR_NOOP("High"), "HIGH"}, {QT_TR_NOOP("Low"), "LOW"}, {QT_TR_NOOP("QRP"), "QRP"}});
    add(tr("Power"), m_power, 0);
    m_assisted = combo("cabrilloAssisted", {{QT_TR_NOOP("No"), "NON-ASSISTED"}, {QT_TR_NOOP("Yes, with spots"), "ASSISTED"}});
    add(tr("Assisted"), m_assisted, 1);
    m_band = combo("cabrilloBand", {{QT_TR_NOOP("All bands"), "ALL"}, {"160m", "160M"}, {"80m", "80M"}, {"40m", "40M"},
                                    {"20m", "20M"}, {"15m", "15M"}, {"10m", "10M"}});
    add(tr("Band entered"), m_band, 0);
    m_location = edit("cabrilloLocation");
    m_location->setMaxLength(8);
    m_location->setPlaceholderText(tr("Section or DX"));
    add(tr("Location"), m_location, 1);
    m_noCategories = makeLabel(QStringLiteral("cabrilloNoCategories"), 12, Style::kTextSecondary, this);
    m_noCategories->setText(tr("Field Day has no categories here: your class is in what you send. Its rules take this file in place "
                               "of a dupe sheet, and the entry itself is made on the ARRL's web page."));
    m_noCategories->setWordWrap(true);
    rows->addWidget(m_noCategories, at++, 0, 1, 4);
    m_name = edit("cabrilloName");
    add(tr("Name"), m_name, 0);
    m_club = edit("cabrilloClub");
    add(tr("Club"), m_club, 1);
    m_email = edit("cabrilloEmail");
    add(tr("Email"), m_email, 0);
    m_operators = edit("cabrilloOperators");
    m_operators->setPlaceholderText(tr("Their callsigns"));
    add(tr("Operated by"), m_operators, 1);
    m_address = lines("cabrilloAddress", 3);
    add(tr("Address"), m_address, 0, true);
    m_soapbox = lines("cabrilloSoapbox", 2);
    add(tr("Comment"), m_soapbox, 0, true);
    column->addLayout(rows);
    QLabel* const kept = makeLabel(QStringLiteral("cabrilloKept"), 12, Style::kTextSecondary, this);
    kept->setText(tr("The name, the address and the email go into the file only. They are not kept here."));
    kept->setWordWrap(true);
    column->addWidget(kept);
    m_problem = makeLabel(QStringLiteral("cabrilloProblem"), 12, Style::kAmberText, this);
    m_problem->setWordWrap(true);
    column->addWidget(m_problem);
    column->addStretch();
    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    QPushButton* const cancel = makeButton(QStringLiteral("cabrilloCancel"), tr("Cancel"), this);
    cancel->setAutoDefault(false);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    buttons->addWidget(cancel);
    m_save = makeButton(QStringLiteral("cabrilloSave"), tr("Save file…"), this, true);
    m_save->setDefault(true);
    connect(m_save, &QPushButton::clicked, this, [this] {
        const QString call = QString(m_session.call).replace(u'/', u'-').toLower();
        const QString path = QFileDialog::getSaveFileName(this, tr("Export Cabrillo"), call + QStringLiteral(".cbr"),
                                                          tr("Cabrillo files (*.cbr *.log)"));
        if (!path.isEmpty()) { saveTo(path); }
    });
    buttons->addWidget(m_save);
    column->addLayout(buttons);
    resize(620, 480);
    const AppSettings& settings = AppSettings::instance();
    m_club->setText(settings.value(QString::fromLatin1(kClub)).toString());

    using Read = std::pair<ContestSession, ContestScore>;
    if (LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr) {
        log->ask<Read>(this, [contest](LogbookStore& store) {
            const ContestSession session = contest.isKnown() ? contest : ContestBook::latest(store).value_or(ContestSession());
            return Read{session, Contests::score(store, session, QDateTime::currentDateTimeUtc())};
        }, [this](const Read& read) { take(read.first, read.second); });
    } else {
        take({}, {});
    }
    check();
}

void CabrilloDialog::take(const ContestSession& session, const ContestScore& score)
{
    m_session = session;
    m_score = score;
    m_known = true;
    if (session.isKnown()) {
        setWords(m_title, tr("%1, %2 with %3 points").arg(Contests::nameOf(session.contest), session.call, QLocale().toString(score.total)));
    }
    const bool fieldDay = Contests::isFieldDay(session.contest);
    for (QComboBox* const box : {m_operator, m_assisted, m_band, m_power, m_transmitter}) { box->setEnabled(!fieldDay); }
    m_noCategories->setVisible(fieldDay);
    m_operators->setText(session.call);
    QString location = AppSettings::instance().value(QString::fromLatin1(kLocation)).toString();
    if (fieldDay) {
        location = session.sent.section(u' ', 1, 1);
    } else if (location.isEmpty()) {
        // Only stations in the United States and Canada are in a section.
        LogEntry own;
        own.call = session.call;
        static const QStringList kWithSections{"K", "KL", "KH6", "KP4", "KP2", "KH2", "KH0", "KH8", "VE"};
        const QString country = ContactFields::derive(own).entityPrefix;
        if (!country.isEmpty() && !kWithSections.contains(country)) { location = QStringLiteral("DX"); }
    }
    m_location->setText(location);
    check();
}

CabrilloHeader CabrilloDialog::header() const
{
    CabrilloHeader out;
    out.session = m_session;
    out.location = m_location->text().trimmed().toUpper();
    if (!Contests::isFieldDay(m_session.contest)) {
        out.categoryOperator = m_operator->currentData().toString();
        out.categoryAssisted = m_assisted->currentData().toString();
        out.categoryBand = m_band->currentData().toString();
        out.categoryPower = m_power->currentData().toString();
        out.categoryTransmitter = m_transmitter->currentData().toString();
    }
    out.claimedScore = m_score.total;
    out.club = m_club->text();
    out.name = m_name->text();
    out.address = m_address->toPlainText().split(u'\n', Qt::SkipEmptyParts);
    out.email = m_email->text();
    out.operators = m_operators->text();
    out.soapbox = m_soapbox->toPlainText().split(u'\n', Qt::SkipEmptyParts);
    out.createdBy = QStringLiteral("NereusSDR %1").arg(QCoreApplication::applicationVersion()).trimmed();
    return out;
}

void CabrilloDialog::check()
{
    if (!m_save) { return; } // Still being made.
    const QString location = m_location->text().trimmed().toUpper();
    QString why;
    if (!m_known) {
        why = tr("Reading the contest…");
    } else if (!m_session.isKnown()) {
        why = tr("There is no contest in this logbook yet. Start one in the Contest panel.");
    } else if (m_score.contacts + m_score.dupes + m_score.outside == 0) {
        why = m_score.problem.isEmpty() ? tr("Log a contact first.") : m_score.problem;
    } else if (location != u"DX" && !Contests::sections().contains(location)) {
        why = tr("Enter your ARRL or RAC section as the location, or DX.");
    }
    setWords(m_problem, why);
    m_save->setEnabled(why.isEmpty() && !m_busy);
}

void CabrilloDialog::saveTo(const QString& path)
{
    const CabrilloHeader above = header();
    if (!Contests::isFieldDay(m_session.contest)) {
        AppSettings::instance().setValue(QString::fromLatin1(kLocation), above.location);
    }
    AppSettings::instance().setValue(QString::fromLatin1(kClub), above.club);
    LogExporter::Job job;
    job.path = path;
    job.filter.contestId = m_session.contest;
    job.filter.from = m_session.started;
    job.cabrillo = above;
    m_busy = true;
    check();
    LogExporter::run(m_logbook, this, job, [this](bool ok, const QString& words) {
        m_busy = false;
        check();
        if (!ok) {
            setWords(m_problem, words);
            return;
        }
        emit exported(words);
        accept();
    });
}

} // namespace NereusSDR
