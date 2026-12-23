// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "AlertsPanel.h"

#include "core/logbook/ContactFields.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "models/logbook/LiveSpots.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QRegularExpression>
#include <QScrollArea>
#include <QVBoxLayout>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr const char* kBands[] = {"160m", "80m", "60m", "40m", "30m", "20m", "17m", "15m", "12m", "10m", "6m", "4m", "2m", "70cm"};
constexpr int kSideBySide = 300; // Below this the buttons go under the words.

} // namespace

AlertRule AlertsPanel::ruleFor(const QString& who, int need, const QString& band, const QString& mode, QString* problem)
{
    AlertRule rule;
    const QString wanted = who.simplified();
    // The first so many of the ranking.
    for (int i = 0; i < need; ++i) { rule.needs.append(static_cast<SpotNeed>(i)); }
    QString name;
    if (!wanted.isEmpty()) {
        const QString country = ContactFields::countryNamed(wanted);
        static const QRegularExpression call(QStringLiteral("^(?=.{1,16}$)([A-Z]{1,3}|[A-Z0-9/]*[0-9][A-Z0-9/]*)$"));
        if (!country.isEmpty()) {
            rule.countries = {country};
            name = country;
        } else if (call.match(wanted.toUpper()).hasMatch()) {
            rule.calls = {wanted.toUpper()};
            name = tr("Callsigns that begin with %1").arg(wanted.toUpper());
        } else {
            if (problem) { *problem = tr("%1 is not a callsign, a prefix or a country in the list.").arg(wanted); }
            return {};
        }
        if (need > 0) {
            const QString words[] = {tr("new country"), tr("new country or band"), tr("anything new"), tr("new or not confirmed")};
            name = tr("%1, %2").arg(name, words[need - 1]);
        }
    } else if (need > 0) {
        const QString words[] = {tr("Any new country"), tr("Any new country or band"), tr("Anything new"),
                                 tr("Anything new or not confirmed")};
        name = words[need - 1];
    } else if (band.isEmpty() && mode.isEmpty()) {
        return {}; // Nothing is chosen yet.
    } else {
        name = tr("Any callsign");
    }
    if (!band.isEmpty()) {
        rule.bands = {band};
        name = tr("%1 on %2").arg(name, band);
    }
    if (!mode.isEmpty()) {
        rule.modes = {mode};
        name = tr("%1, %2").arg(name, mode == u"PHONE" ? tr("phone") : mode == u"DATA" ? tr("data") : mode);
    }
    rule.name = name;
    return rule;
}

AlertsPanel::AlertsPanel(LiveSpots* spots, QWidget* parent) : LogbookPanel(parent), m_spots(spots)
{
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    auto* inside = new QWidget(scroll);
    inside->setAutoFillBackground(false);
    m_column = new QVBoxLayout(inside);
    m_column->setContentsMargins(8, 8, 8, 8);
    m_column->setSpacing(6);
    m_empty = makeLabel(QStringLiteral("alertsEmpty"), 13, Style::kTextSecondary, inside);
    m_empty->setText(tr("No alerts so far. Choose what to be told of when it is spotted."));
    m_empty->setWordWrap(true);
    m_column->addWidget(m_empty);

    m_who = new QLineEdit(inside);
    m_who->setObjectName(QStringLiteral("alertWho"));
    m_who->setPlaceholderText(tr("Callsign, prefix or country"));
    m_who->setAccessibleName(m_who->placeholderText());
    m_who->setMaxLength(60);
    m_who->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kLineEditStyle), m_who));
    m_who->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_add = makeButton(QStringLiteral("alertAdd"), tr("Add alert"), inside);
    auto* first = new QHBoxLayout;
    first->setSpacing(6);
    first->addWidget(m_who, 1);
    first->addWidget(m_add);
    m_column->addLayout(first);
    m_choices = new QHBoxLayout;
    m_choices->setSpacing(4);
    const auto picker = [&](const QString& name, const QString& title, int share) {
        auto* box = new QComboBox(inside);
        box->setObjectName(name);
        box->setAccessibleName(title);
        box->setToolTip(title);
        box->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle), box));
        box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        m_choices->addWidget(box, share);
        connect(box, &QComboBox::currentIndexChanged, this, [this] { showAdd(); });
        return box;
    };
    m_need = picker(QStringLiteral("alertNeed"), tr("What it has to be"), 5);
    m_band = picker(QStringLiteral("alertBand"), tr("On which band"), 4);
    m_mode = picker(QStringLiteral("alertMode"), tr("In which mode"), 4);
    m_column->addLayout(m_choices);
    m_status = makeLabel(QStringLiteral("alertStatus"), 12, Style::kAmberText, inside);
    m_status->setWordWrap(true);
    m_column->addWidget(m_status);
    m_column->addStretch();
    scroll->setWidget(inside);
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->addWidget(scroll);

    m_need->addItems({tr("New or not"), tr("New country"), tr("New country or band"), tr("Anything new"), tr("New or not confirmed")});
    m_band->addItem(tr("All bands"), QString());
    for (const char* band : kBands) { m_band->addItem(QString::fromLatin1(band), QString::fromLatin1(band)); }
    m_mode->addItem(tr("All modes"), QString());
    m_mode->addItem(tr("Phone"), QStringLiteral("PHONE"));
    m_mode->addItem(tr("CW"), QStringLiteral("CW"));
    m_mode->addItem(tr("Data"), QStringLiteral("DATA"));
    connect(m_who, &QLineEdit::textChanged, this, [this] { showAdd(); });
    connect(m_who, &QLineEdit::returnPressed, this, &AlertsPanel::add);
    connect(m_add, &QPushButton::clicked, this, &AlertsPanel::add);
    connect(spots, &LiveSpots::rulesChanged, this, &AlertsPanel::showRules);
    connect(spots, &LiveSpots::changed, this, &AlertsPanel::showCounts);
    showRules();
    showAdd();
}

QString AlertsPanel::title() const { return LogbookLayouts::panelTitle(id()); }

void AlertsPanel::resizeEvent(QResizeEvent* event)
{
    fitWidth();
    LogbookPanel::resizeEvent(event);
}

void AlertsPanel::fitWidth()
{
    const auto way = width() < kSideBySide ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;
    for (QBoxLayout* const line : std::as_const(m_lines)) { line->setDirection(way); }
    m_choices->setDirection(way);
}

AlertRule AlertsPanel::choice(QString* problem) const
{
    return ruleFor(m_who->text(), m_need->currentIndex(), m_band->currentData().toString(), m_mode->currentData().toString(), problem);
}

void AlertsPanel::showAdd()
{
    const bool can = !m_spots->problem().isEmpty() ? false : !choice(nullptr).name.isEmpty() || !m_who->text().trimmed().isEmpty();
    m_add->setEnabled(can);
    m_add->setToolTip(can ? QString() : tr("Choose what to be told of first"));
    setWords(m_status, m_spots->problem());
    m_status->setVisible(!m_status->text().isEmpty());
}

void AlertsPanel::add()
{
    if (!m_add->isEnabled()) { return; }
    const auto say = [this](const QString& words) {
        setWords(m_status, words);
        m_status->setVisible(!words.isEmpty());
    };
    QString problem;
    const AlertRule rule = choice(&problem);
    if (rule.name.isEmpty()) {
        say(problem);
        return;
    }
    m_spots->saveRule(rule, [this, self = QPointer<AlertsPanel>(this), say](const QString& reason) {
        if (!self) { return; }
        if (reason.isEmpty()) {
            m_who->clear();
            for (QComboBox* const box : {m_need, m_band, m_mode}) { box->setCurrentIndex(0); }
        }
        say(reason);
    });
}

void AlertsPanel::showRules()
{
    for (QWidget* const row : std::as_const(m_rows)) {
        row->hide();
        row->deleteLater();
    }
    m_rows.clear();
    m_counts.clear();
    m_lines.clear();
    QWidget* const inside = m_who->parentWidget();
    for (const AlertRule& rule : m_spots->rules()) {
        auto* row = new QWidget(inside);
        row->setObjectName(QStringLiteral("alertRow"));
        row->setAttribute(Qt::WA_StyledBackground);
        row->setStyleSheet(WorkspacePreview::lookQss(
            QStringLiteral("QWidget#alertRow { border: 1px solid %1; border-radius: 3px; }").arg(Style::kBorderSubtle), row));
        auto* line = new QHBoxLayout(row);
        line->setContentsMargins(8, 5, 6, 5);
        line->setSpacing(4);
        auto* words = new QVBoxLayout;
        words->setSpacing(1);
        QLabel* const name = makeLabel(QStringLiteral("alertName"), 13, rule.on ? Style::kTextPrimary : Style::kTextSecondary, row);
        name->setText(rule.name);
        name->setWordWrap(true);
        QLabel* const count = makeLabel(QStringLiteral("alertCount"), 12, Style::kTextSecondary, row);
        count->setWordWrap(true);
        words->addWidget(name);
        words->addWidget(count);
        line->addLayout(words, 1);
        auto* buttons = new QHBoxLayout;
        buttons->setSpacing(4);
        buttons->addStretch();
        line->addLayout(buttons);
        m_lines.append(line);
        const auto button = [&](const QString& id, const QString& text, const QString& tip) {
            QPushButton* const out = makeButton(id, text, row);
            out->setToolTip(tip);
            out->setAccessibleName(tr("%1: %2").arg(rule.name, tip));
            buttons->addWidget(out);
            return out;
        };
        const auto failed = [self = QPointer<AlertsPanel>(this)](const QString& reason) {
            if (!self || reason.isEmpty()) { return; }
            setWords(self->m_status, reason);
            self->m_status->show();
            self->showRules(); // As it is saved.
        };
        QPushButton* const sound = button(QStringLiteral("alertSound"), tr("Sound"),
                                          rule.sound ? tr("Plays a sound. Press for none.") : tr("Makes no sound. Press for one."));
        QPushButton* const on = button(QStringLiteral("alertOn"), rule.on ? tr("On") : tr("Off"),
                                       rule.on ? tr("Turn this alert off") : tr("Turn this alert on"));
        QPushButton* const remove = button(QStringLiteral("alertRemove"), QStringLiteral("✕"), tr("Remove this alert"));
        for (const auto& [box, checked] : {std::pair{sound, rule.sound}, {on, rule.on}}) {
            box->setCheckable(true);
            box->setChecked(checked);
        }
        connect(sound, &QPushButton::clicked, this, [this, rule, failed](bool checked) {
            AlertRule changed = rule;
            changed.sound = checked;
            m_spots->saveRule(changed, failed);
        });
        connect(on, &QPushButton::clicked, this, [this, rule, failed](bool checked) {
            AlertRule changed = rule;
            changed.on = checked;
            m_spots->saveRule(changed, failed);
        });
        connect(remove, &QPushButton::clicked, this, [this, id = rule.id, failed] { m_spots->removeRule(id, failed); });
        m_column->insertWidget(1 + static_cast<int>(m_rows.size()), row); // After the words for none.
        m_rows.append(row);
        m_counts.append(count);
    }
    m_empty->setVisible(m_rows.isEmpty());
    fitWidth();
    showCounts();
}

void AlertsPanel::showCounts()
{
    showAdd();
    for (qsizetype i = 0; i < m_counts.size() && i < m_spots->rules().size(); ++i) {
        const int many = m_spots->heardNow(m_spots->rules().at(i));
        setWords(m_counts.at(i), many == 0 ? tr("None on the air now") : tr("%1 on the air now").arg(many));
    }
}

// ---- the strip -------------------------------------------------------------

AlertStrip::AlertStrip(LiveSpots* spots, GoToSpot go, QWidget* parent) : QWidget(parent), m_spots(spots), m_go(std::move(go))
{
    setObjectName(QStringLiteral("alertStrip"));
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QWidget#alertStrip { background: %1; border-bottom: 1px solid %2; }").arg(Style::kPanelBg, Style::kAccent), this));
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(14, 5, 8, 5);
    m_words = makeLabel(QStringLiteral("alertStripWords"), 13, Style::kTextPrimary, this);
    m_words->setWordWrap(true);
    row->addWidget(m_words, 1);
    m_tune = makeButton(QStringLiteral("alertStripTune"), tr("Tune"), this);
    row->addWidget(m_tune);
    QPushButton* const dismiss = makeButton(QStringLiteral("alertStripDismiss"), tr("Dismiss"), this);
    row->addWidget(dismiss);
    connect(m_tune, &QPushButton::clicked, this, [this] {
        if (m_spots->told().isEmpty()) { return; }
        m_refused = m_go ? m_go(m_spots->told().first().index) : QString();
        if (m_refused.isEmpty()) {
            m_spots->dismissTold();
        } else {
            refresh();
        }
    });
    connect(dismiss, &QPushButton::clicked, spots, &LiveSpots::dismissTold);
    connect(spots, &LiveSpots::toldChanged, this, [this] {
        m_refused.clear();
        refresh();
    });
    refresh();
}

void AlertStrip::refresh()
{
    const QString words = m_spots->toldWords();
    setWords(m_words, m_refused.isEmpty() ? words : words + u' ' + m_refused);
    if (!words.isEmpty()) {
        const QString tip = tr("Tunes to %1 and fills in the callsign").arg(m_spots->told().first().call);
        m_tune->setText(tr("Tune to %1").arg(m_spots->told().first().call));
        m_tune->setToolTip(tip);
    }
    setVisible(!words.isEmpty());
}

} // namespace NereusSDR
