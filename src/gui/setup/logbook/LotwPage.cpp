// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#include "LotwPage.h"

#include "core/logbook/ServiceQueue.h"
#include "gui/logbook/LogbookLook.h"
#include "models/RadioModel.h"
#include "models/logbook/LotwSigner.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QProcess>
#include <QUrl>

namespace NereusSDR {

using namespace LogbookLook;
using Look = ServiceStrip::Look;

namespace {

const QString kLotw = QStringLiteral("lotw");
constexpr auto kDownload = "https://www.arrl.org/tqsl-download";
// The table's choices. A TQSL location has a sign before its name, which can be anything.
const QString kNotSent = QStringLiteral("-");
const QString kNotChosen = QStringLiteral("?");
const QString kNamed = QStringLiteral("=");
constexpr qsizetype kCallsNamed = 5;

} // namespace

LotwPage::LotwPage(RadioModel* model, QWidget* parent)
    : ServicePage(tr("LoTW"), model, {kLotw}, parent), m_signer(model ? model->findChild<LotwSigner*>() : nullptr)
{
    QVBoxLayout* column = section(tr("TQSL"), runsHere(isRemote()));
    m_strip = strip(column, QStringLiteral("tqsl"));
    m_program = words(column, QStringLiteral("lotwProgram"), {}, false);
    m_program->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* line = new QHBoxLayout;
    line->setSpacing(6);
    m_open = button(line, QStringLiteral("lotwOpen"), tr("Open TQSL"));
    m_choose = button(line, QStringLiteral("lotwChoose"), tr("Choose…"));
    m_again = button(line, QStringLiteral("lotwCheckAgain"), tr("Look again"));
    line->addStretch(1);
    column->addLayout(line);
    words(column, QStringLiteral("lotwHelp"),
          isRemote() ? tr("Only TQSL can sign for LoTW, so contacts go while %1 is on and NereusSDR is open. The rest wait on the Core.").arg(thisMachine())
                     : tr("Only TQSL can sign for LoTW, so contacts go while NereusSDR is open. The rest wait in your log."));

    column = section(tr("What to do by itself"));
    m_send = sendSwitch(column, kLotw, tr("Send new contacts"), tr("Once a day, signed by TQSL."));
    line = new QHBoxLayout;
    line->setSpacing(6);
    m_retry = button(line, QStringLiteral("lotwRetry"), tr("Try again now"));
    line->addStretch(1);
    column->addLayout(line);
    m_said = words(column, QStringLiteral("lotwSaid"), {}, false);
    m_said->hide();
    m_leftLine = new QWidget(column->parentWidget());
    line = new QHBoxLayout(m_leftLine);
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(8);
    m_left = makeLabel(QStringLiteral("lotwLeftOut"), 12, Style::kAmberText, m_leftLine);
    m_left->setWordWrap(true);
    line->addWidget(m_left, 1);
    m_leftAgain = button(line, QStringLiteral("lotwLeftOutAgain"), tr("Send them again"));
    m_leftLine->hide();
    column->addWidget(m_leftLine);

    column = section(tr("TQSL locations"));
    m_places = new LocationTable(QStringLiteral("lotwPlaces"), tr("Signed as"), column->parentWidget());
    column->addWidget(m_places);

    column = section(tr("Confirmations"), runsOnCore(isRemote()));
    m_website = strip(column, kLotw);
    words(column, QStringLiteral("lotwWebsiteHelp"), tr("Your LoTW website sign-in. It is only used to collect confirmations."));
    m_form = signInForm(column, kLotw, {{QStringLiteral("user"), tr("Username"), tr("Your LoTW username"), false},
                                        {QStringLiteral("password"), tr("Password"), {}, true}});
    line = new QHBoxLayout;
    line->setSpacing(6);
    m_check = button(line, QStringLiteral("lotwCheckConfirmations"), tr("Check for confirmations"));
    line->addStretch(1);
    column->addLayout(line);
    m_checked = words(column, QStringLiteral("lotwChecked"));

    const auto change = [this](const QString& what, const QJsonObject& more) {
        ask(kLotw, what, more, [this](const QJsonObject& answer) {
            const bool ok = answer.value("ok").toBool();
            setWords(m_said, ok ? QString() : reasonIn(answer));
            m_said->setVisible(!ok);
            // Not only in an hour.
            if (ok && m_signer) { m_signer->work(); }
            askAgain();
        });
    };
    connect(m_retry, &QPushButton::clicked, this, [change] { change(QStringLiteral("retry"), {}); });
    connect(m_leftAgain, &QPushButton::clicked, this, [change] { change(QStringLiteral("retry"), {{"leftOut", true}}); });
    connect(m_check, &QPushButton::clicked, this, [this, change] {
        change(QStringLiteral("since"), {{"date", stateOf(kLotw).value("since").toString().left(10)}});
    });
    connect(m_places, &LocationTable::chosen, this, [this, change](const QString& location, const QVariant& value) {
        const QString chosen = value.toString();
        QJsonObject more{{"location", location}};
        if (chosen == kNotSent) {
            more.insert("send", false);
        } else if (chosen != kNotChosen) {
            const QString name = chosen.mid(kNamed.size());
            more.insert("tqsl", name);
            // Another computer can have one of the same name for another station.
            for (const TqslRunner::Location& one : m_signer ? m_signer->locations() : QVector<TqslRunner::Location>()) {
                if (one.name != name) { continue; }
                more.insert("callsign", one.callsign);
                more.insert("grid", one.grid);
            }
        }
        change(QStringLiteral("set"), more);
    });
    connect(m_choose, &QPushButton::clicked, this, &LotwPage::chooseProgram);
    connect(m_again, &QPushButton::clicked, this, [this] {
        if (m_signer) { m_signer->work(); }
        refresh();
    });
    connect(m_open, &QPushButton::clicked, this, [this] {
        const QString program = m_signer ? m_signer->program() : QString();
        if (program.isEmpty()) {
            QDesktopServices::openUrl(QUrl(QString::fromLatin1(kDownload)));
        } else {
            QProcess::startDetached(program, {});
        }
    });
    if (m_signer) { connect(m_signer, &LotwSigner::changed, this, &LotwPage::refresh); }
    refresh();
}

void LotwPage::chooseProgram()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Choose TQSL"), QDir::rootPath());
    if (path.isEmpty() || !m_signer) { return; }
    if (!m_signer->choose(path)) {
        setWords(m_program, tr("%1 is not a program. Nothing was changed.").arg(QDir::toNativeSeparators(path)));
        return;
    }
    refresh();
}

void LotwPage::refresh()
{
    const QJsonObject json = stateOf(kLotw);
    const QString program = m_signer ? m_signer->program() : QString();
    const bool on = json.value("enabled").toBool();
    const QString problem = json.value("problem").toString();
    const int waiting = json.value("waiting").toInt();
    const int left = json.value("leftOut").toInt();
    if (!m_signer) {
        m_strip->tell(Look::Off, tr("Not available now"), tr("There is no log in this window."));
    } else if (program.isEmpty()) {
        m_strip->tell(on ? Look::Broken : Look::Off, tr("TQSL is not on %1").arg(thisMachine()),
                      tr("LoTW contacts have to be signed by TQSL, ARRL's free program. Install it, or choose where it is."));
    } else if (m_signer->isSigning()) {
        m_strip->tell(Look::Busy, tr("Signing and sending…"), tr("This can take a minute."));
    } else if (!problem.isEmpty() && problemIn(kLotw, problem) != ServiceProblem::PasswordRefused) {
        const qsizetype end = problem.indexOf(QStringLiteral(". "));
        m_strip->tell(json.value("state").toString() == u"broken" ? Look::Broken : Look::Waiting,
                      end < 0 ? problem : problem.left(end + 1), end < 0 ? QString() : problem.mid(end + 2));
    } else if (!on) {
        m_strip->tell(Look::Off, tr("TQSL is ready. Sending is off."), tr("Turn on sending below."));
    } else {
        qint64 unchosen = 0;
        for (const QJsonValue& value : json.value("locations").toArray()) {
            if (!value.toObject().value("chosen").toBool()) { unchosen += value.toObject().value("waiting").toInt(); }
        }
        m_strip->tell(waiting + unchosen + left > 0 ? Look::Waiting : Look::Working, tr("TQSL is ready"),
                      unchosen > 0 ? (unchosen == 1 ? tr("1 contact waits until you choose its TQSL location below.")
                                                    : tr("%1 wait until you choose their TQSL location below.").arg(contacts(unchosen)))
                      : waiting > 0 ? tr("%1 to go. They are sent once a day.").arg(contacts(waiting)) : left > 0 ? tr("Nothing waits, but TQSL left some contacts out. See below.")
                                    : tr("Everything is sent."));
    }
    setWords(m_program, program.isEmpty() ? QString() : QDir::toNativeSeparators(program));
    m_program->setVisible(!program.isEmpty());
    m_open->setText(program.isEmpty() ? tr("Get TQSL from ARRL") : tr("Open TQSL"));
    disable(m_choose, m_signer ? QString() : tr("There is no log in this window."));

    const QString why = blocked(kLotw);
    m_send->set(on);
    m_send->setBlocked(why);
    disable(m_retry, !why.isEmpty() ? why : on ? QString() : tr("Turn on sending first."));

    QStringList calls;
    for (const QJsonValue& one : json.value("leftOutContacts").toArray()) {
        if (const QString call = one["call"].toString(); calls.size() < kCallsNamed && !calls.contains(call)) { calls << call; }
    }
    setWords(m_left, json.value("leftOutWords").toString()
                         + (calls.isEmpty() ? QString() : u' ' + tr("The latest: %1.").arg(calls.join(QStringLiteral(", ")))));
    m_leftLine->setVisible(left > 0);
    disable(m_leftAgain, !why.isEmpty() ? why : on ? QString() : tr("Turn on sending first."));

    QVector<LocationTable::Choice> choices{{tr("Choose…"), kNotChosen}};
    if (m_signer && !program.isEmpty()) {
        for (const TqslRunner::Location& one : m_signer->locations()) {
            choices.append({one.callsign.isEmpty() ? one.name : tr("%1 (%2)").arg(one.name, one.callsign), QString(kNamed + one.name)});
        }
    }
    QVector<LocationTable::Row> rows;
    for (const QJsonValue& value : json.value("locations").toArray()) {
        const QJsonObject one = value.toObject();
        const QString name = one.value("location").toString();
        const QString tqsl = one.value("tqsl").toString();
        const int left = one.value("waiting").toInt();
        const QString chosen = !one.value("chosen").toBool() ? kNotChosen : !one.value("send").toBool() ? kNotSent : QString(kNamed + tqsl);
        const auto has = [&choices](const QString& wanted) {
            return std::any_of(choices.cbegin(), choices.cend(), [&wanted](const LocationTable::Choice& c) { return c.value.toString() == wanted; });
        };
        // Another computer has it.
        if (chosen.startsWith(kNamed) && !has(chosen)) { choices.append({tr("%1 (not on %2)").arg(tqsl, thisMachine()), chosen}); }
        rows.append({name, name.isEmpty() ? tr("No location named") : name, left > 0 ? tr("%1 waiting").arg(contacts(left)) : QString(), chosen, {}});
    }
    choices.append({tr("Do not send"), kNotSent});
    m_places->fill(rows, choices);
    m_places->setEnabled(why.isEmpty());

    // This part is about the website only.
    const bool signedIn = json.value("signedIn").toBool();
    const bool refused = problemIn(kLotw, problem) == ServiceProblem::PasswordRefused;
    if (!why.isEmpty()) {
        const bool asking = coreBlocked().isEmpty() && json.isEmpty();
        m_website->tell(asking ? Look::Busy : Look::Off, asking ? tr("Checking…") : tr("Not available now"), why);
    } else if (refused) {
        m_website->tell(Look::Broken, tr("LoTW refused the password."), tr("Enter it again."));
    } else if (signedIn) {
        m_website->tell(Look::Working, tr("Signed in"), tr("Confirmations are collected every night."));
    } else {
        const QString no = signInBlocked(kLotw);
        m_website->tell(Look::Off, tr("Not set up"), no.isEmpty() ? tr("ARRL confirmations count for DXCC and Worked All States.") : no);
    }
    showForm(m_form, kLotw);
    disable(m_check, !why.isEmpty() ? why : signedIn ? QString() : tr("Sign in to LoTW first."));
    const QString last = when(json.value("confirmationsAt").toString());
    setWords(m_checked, last.isEmpty() ? QString() : tr("Confirmations were last read %1.").arg(last));
    m_checked->setVisible(!last.isEmpty());
}

} // namespace NereusSDR
