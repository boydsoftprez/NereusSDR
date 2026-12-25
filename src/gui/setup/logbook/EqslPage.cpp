// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original logbook pages of Setup.
#include "EqslPage.h"

#include "gui/logbook/LogbookLook.h"

#include <QHBoxLayout>

namespace NereusSDR {

using namespace LogbookLook;

namespace {
const QString kEqsl = QStringLiteral("eqsl");
} // namespace

EqslPage::EqslPage(RadioModel* model, QWidget* parent) : ServicePage(tr("eQSL"), model, {kEqsl}, parent)
{
    QVBoxLayout* column = section(tr("Account"), runsOnCore(isRemote()));
    m_strip = strip(column, kEqsl);
    m_form = signInForm(column, kEqsl, {{QStringLiteral("user"), tr("Username"), tr("Your callsign at eQSL"), false},
                                        {QStringLiteral("password"), tr("Password"), {}, true}});

    column = section(tr("What to do by itself"));
    m_send = sendSwitch(column, kEqsl, tr("Send new contacts"), tr("As soon as you log them."));
    auto* const line = new QHBoxLayout;
    line->setSpacing(6);
    m_retry = button(line, QStringLiteral("eqslRetry"), tr("Try again now"));
    m_check = button(line, QStringLiteral("eqslCheckInbox"), tr("Check for cards"));
    line->addStretch(1);
    column->addLayout(line);
    m_checked = words(column, QStringLiteral("eqslChecked"));
    m_said = words(column, QStringLiteral("eqslSaid"), {}, false);
    m_said->hide();

    column = section(tr("QTH nicknames"));
    words(column, QStringLiteral("eqslPlacesHelp"),
          tr("eQSL keeps each place you operate from under a QTH nickname. Type it here as it is in your eQSL profile. "
             "Leave one empty to send nothing from there."));
    m_places = new LocationTable(QStringLiteral("eqslPlaces"), tr("Nickname at eQSL"), column->parentWidget());
    column->addWidget(m_places);

    const auto change = [this](const QString& what, const QJsonObject& more) {
        ask(kEqsl, what, more, [this](const QJsonObject& answer) {
            const bool ok = answer.value("ok").toBool();
            setWords(m_said, ok ? QString() : reasonIn(answer));
            m_said->setVisible(!ok);
            askAgain();
        });
    };
    connect(m_retry, &QPushButton::clicked, this, [change] { change(QStringLiteral("retry"), {}); });
    connect(m_check, &QPushButton::clicked, this, [change] { change(QStringLiteral("checkInbox"), {}); });
    connect(m_places, &LocationTable::chosen, this, [change](const QString& location, const QVariant& nickname) {
        change(QStringLiteral("set"), {{"location", location}, {"nickname", nickname.toString()}});
    });
    refresh();
}

void EqslPage::refresh()
{
    showStrip(m_strip, kEqsl, tr("Signed in. Cards are collected every night."), tr("Sends and collects electronic QSL cards."));
    showForm(m_form, kEqsl);
    const QJsonObject json = stateOf(kEqsl);
    const QString why = !blocked(kEqsl).isEmpty() ? blocked(kEqsl)
        : !json.value("signedIn").toBool() ? tr("Sign in to eQSL first.") : QString();
    m_send->set(json.value("enabled").toBool());
    m_send->setBlocked(why);
    disable(m_retry, why);
    disable(m_check, why);
    const QString last = when(json.value("inboxAt").toString());
    setWords(m_checked, last.isEmpty() ? QString() : tr("Cards were last collected %1.").arg(last));
    m_checked->setVisible(!last.isEmpty());
    QVector<LocationTable::Row> rows;
    for (const QJsonValue& value : json.value("locations").toArray()) {
        const QJsonObject one = value.toObject();
        const QString name = one.value("location").toString();
        const int waiting = one.value("waiting").toInt();
        rows.append({name, name.isEmpty() ? tr("No location named") : name, waiting > 0 ? tr("%1 waiting").arg(contacts(waiting)) : QString(),
                     one.value("nickname").toString(),
                     one.value("unknown").toBool() ? tr("eQSL has no place with this nickname. Check the spelling in your eQSL profile.")
                                                   : QString()});
    }
    m_places->fill(rows, {});
    m_places->setEnabled(why.isEmpty());
}

} // namespace NereusSDR
