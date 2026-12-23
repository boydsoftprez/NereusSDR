// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#include "SentPanels.h"

#include "LogbookLayouts.h"
#include "LogbookLook.h"
#include "core/AppSettings.h"

#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>

namespace NereusSDR {

namespace {
constexpr auto kSentKey = "Logbook/InMainWindow";
}

SentPanels::SentPanels(QObject* parent) : QObject(parent)
{
    const QJsonObject saved = QJsonDocument::fromJson(
        AppSettings::instance().value(QLatin1String(kSentKey)).toString().toUtf8()).object();
    const QStringList known = LogbookLayouts::panelIds();
    for (auto it = saved.begin(); it != saved.end(); ++it) {
        if (known.contains(it.key())) { 
            const QJsonObject away = it.value().toObject();
            m_away.insert(it.key(), {away.value("layout").toString(), away.value("stays").toBool()});
        }
    }
}

void SentPanels::send(const QString& id, const QString& layout)
{
    if (m_away.contains(id)) { return; }
    m_away.insert(id, {layout, false});
    save();
    emit sent(id);
}

void SentPanels::setStays(const QString& id)
{
    const auto away = m_away.find(id);
    if (away == m_away.end() || away->stays) { return; }
    away->stays = true;
    save();
}

void SentPanels::takeBack(const QString& id)
{
    if (!m_away.contains(id)) { return; }
    const bool stays = m_away.take(id).stays;
    save();
    emit returned(id, stays);
}

void SentPanels::save()
{
    QJsonObject json;
    for (auto it = m_away.cbegin(); it != m_away.cend(); ++it) { 
        json.insert(it.key(), QJsonObject{{"layout", it->layout}, {"stays", it->stays}});
    }
    AppSettings::instance().setValue(QLatin1String(kSentKey),
                                     QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact)));
}

PutBackBar::PutBackBar(SentPanels* sent, const QString& id, std::function<void()> putBack, QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("putBack_") + id);
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(6, 3, 6, 3);
    QLabel* const words = LogbookLook::makeLabel(QStringLiteral("putBackWords"), 11, Style::kTextSecondary, this);
    words->setText(tr("From the logbook window"));
    row->addWidget(words, 1);
    QPushButton* const button = LogbookLook::makeButton(QStringLiteral("putBack"), tr("Put back"), this);
    row->addWidget(button);
    connect(button, &QPushButton::clicked, this, [putBack = std::move(putBack)] { putBack(); });
    const auto refresh = [this, sent, id] { setVisible(sent->isAway(id)); };
    connect(sent, &SentPanels::sent, this, refresh);
    connect(sent, &SentPanels::returned, this, refresh);
    refresh();
}

} // namespace NereusSDR
