// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "WsjtxPanel.h"

#include "core/logbook/WsjtxLogging.h"
#include "gui/logbook/BandColours.h"
#include "gui/logbook/CountryFlags.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "models/logbook/LiveSpots.h"

#include <QHBoxLayout>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr int kMostRows = 50;

// "20m FT8 18:30"
QString whereAndWhen(const LogEntry& entry)
{
    QStringList parts;
    for (const QString& part : {entry.band, entry.mode == u"MFSK" && !entry.submode.isEmpty() ? entry.submode : entry.mode}) {
        if (!part.isEmpty()) { parts << part; }
    }
    parts << entry.timeOn.toUTC().toString(QStringLiteral("HH:mm"));
    return parts.join(u' ');
}

QLabel* wrapped(const QString& name, int px, const char* tone, QWidget* parent, bool bold = false)
{
    QLabel* const label = makeLabel(name, px, tone, parent, bold);
    label->setWordWrap(true);
    return label;
}

} // namespace

// A station as one button: callsign, band, country and why it is needed. In a
// narrow panel the last two go below.
class WsjtxPanel::NeededRow final : public QPushButton {
public:
    explicit NeededRow(QWidget* parent) : QPushButton(parent)
    {
        setObjectName(QStringLiteral("neededStation"));
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setFixedHeight(kLine);
    }
    void setSpot(const RankedSpot& spot)
    {
        m_spot = spot;
        setAccessibleName(QStringList{spot.call, spot.band, spot.country, SpotRanking::words(spot)}.join(QStringLiteral(", ")));
        setToolTip(tr("%1 MHz. Click to tune.").arg(spotMhz(spot.hz)));
        update();
    }
    void hold() { m_held = m_spot.index; }
    int held() const { return m_held; }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QPushButton::resizeEvent(event);
        setFixedHeight(width() < kNarrow ? 2 * kLine - 6 : kLine);
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (underMouse() || hasFocus()) {
            QColor over = colour(Style::kAccent, "accent");
            over.setAlpha(36);
            p.setPen(Qt::NoPen);
            p.setBrush(over);
            p.drawRoundedRect(rect(), 3, 3);
        }
        const auto write = [&](const QRect& at, const QString& words, const QColor& tone, int px, bool bold, Qt::Alignment align) {
            QFont font = this->font();
            font.setPixelSize(px);
            font.setBold(bold);
            p.setFont(font);
            p.setPen(tone);
            p.drawText(at, align | Qt::AlignVCenter, p.fontMetrics().elidedText(words, Qt::ElideRight, at.width()));
        };
        const bool narrow = width() < kNarrow;
        const int left = 4;
        const int callWide = 84;
        write({left, 0, callWide, kLine}, m_spot.call, QColor(QLatin1String(kCallColour)), 13, true, Qt::AlignLeft);
        const QRect pill(left + callWide + 4, 4, 42, kLine - 8);
        p.setPen(Qt::NoPen);
        p.setBrush(bandColour(m_spot.band));
        p.drawRoundedRect(pill, 3, 3);
        write(pill, m_spot.band, QColor(QStringLiteral("#06101a")), 11, true, Qt::AlignHCenter);
        QFont small = font();
        small.setPixelSize(12);
        const QString why = SpotRanking::words(m_spot);
        const int whyWide = QFontMetrics(small).horizontalAdvance(why) + 14;
        const int y = narrow ? kLine - 6 : 0;
        const QRect tag(width() - whyWide - 2, y + 3, whyWide, kLine - 6);
        const QColor tone = needColour(m_spot.need);
        p.setBrush(Qt::NoBrush);
        p.setPen(tone);
        p.drawRoundedRect(QRectF(tag).adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);
        write(tag, why, tone, 12, false, Qt::AlignHCenter);
        const int from = narrow ? left : pill.right() + 10;
        const QRect named = CountryFlags::drawBeside(&p, {from, y, tag.left() - 8 - from, kLine}, m_spot.country, QFontMetrics(small));
        write(named, m_spot.country, colour(Style::kTextPrimary, "text-primary"), 12, false, Qt::AlignLeft);
    }

private:
    static constexpr int kLine = 26;
    static constexpr int kNarrow = 340;
    RankedSpot m_spot;
    int m_held{-1};
};

WsjtxPanel::WsjtxPanel(WsjtxLogging* logging, QWidget* parent) : LogbookPanel(parent), m_logging(logging)
{
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* inside = new QWidget(scroll);
    m_column = new QVBoxLayout(inside);
    m_column->setContentsMargins(10, 8, 10, 8);
    m_column->setSpacing(8);

    // A name and what it does beside its button.
    const auto row = [&](QLabel* head, QLabel* words, const QString& buttonName) {
        auto* line = new QHBoxLayout;
        line->setSpacing(10);
        auto* text = new QVBoxLayout;
        text->setSpacing(2);
        text->addWidget(head);
        text->addWidget(words);
        line->addLayout(text, 1);
        QPushButton* const button = makeButton(buttonName, {}, inside);
        line->addWidget(button, 0, Qt::AlignTop);
        m_column->addLayout(line);
        return button;
    };
    m_status = wrapped(QStringLiteral("wsjtxStatus"), 13, Style::kTextPrimary, inside, true);
    m_help = wrapped(QStringLiteral("wsjtxHelp"), 12, Style::kTextSecondary, inside);
    m_listen = row(m_status, m_help, QStringLiteral("wsjtxListen"));
    connect(m_listen, &QPushButton::clicked, m_logging, [this] { m_logging->setListening(!m_logging->isListening()); });

    QLabel* const automatic = wrapped(QStringLiteral("wsjtxAutomaticTitle"), 13, Style::kTextPrimary, inside, true);
    automatic->setText(tr("Log finished contacts by themselves"));
    QLabel* const automaticWords = wrapped(QStringLiteral("wsjtxAutomaticWords"), 12, Style::kTextSecondary, inside);
    automaticWords->setText(tr("When this is off, each one waits here for you. One that looks like a duplicate always does."));
    m_automatic = row(automatic, automaticWords, QStringLiteral("wsjtxAutomatic"));
    m_automatic->setCheckable(true);
    m_automatic->setAccessibleName(automatic->text());
    connect(m_automatic, &QPushButton::toggled, m_logging, &WsjtxLogging::setAutomatic);

    m_notice = wrapped(QStringLiteral("wsjtxNotice"), 12, Style::kAmberText, inside);
    m_column->addWidget(m_notice);
    m_heldTitle = wrapped(QStringLiteral("wsjtxHeldTitle"), 13, Style::kAmberText, inside, true);
    m_column->addWidget(m_heldTitle);
    m_loggedTitle = wrapped(QStringLiteral("wsjtxLoggedTitle"), 13, Style::kTextPrimary, inside, true);
    m_loggedTitle->setText(tr("Logged from WSJT-X"));
    m_column->addWidget(m_loggedTitle);
    m_neededTitle = wrapped(QStringLiteral("neededTitle"), 13, Style::kTextPrimary, inside, true);
    m_neededTitle->setText(tr("FT8 callsigns you need"));
    m_refused = wrapped(QStringLiteral("neededRefused"), 12, Style::kAmberText, inside);
    m_neededNone = wrapped(QStringLiteral("neededNone"), 12, Style::kTextSecondary, inside);
    for (QLabel* const label : {m_neededTitle, m_refused, m_neededNone}) {
        m_column->addWidget(label);
        label->hide();
    }
    auto* needed = new QVBoxLayout;
    needed->setSpacing(0);
    for (int i = 0; i < kMostNeeded; ++i) {
        auto* row = new NeededRow(inside);
        row->hide();
        needed->addWidget(row);
        m_needed.append(row);
        // It may show another station by the time the button is up again.
        connect(row, &QPushButton::pressed, this, [row] { row->hold(); });
        connect(row, &QPushButton::clicked, this, [this, row] {
            if (!m_go) { return; }
            const QString why = m_go(row->held());
            setWords(m_refused, why);
            m_refused->setVisible(!why.isEmpty());
        });
    }
    m_column->addLayout(needed);
    m_column->addStretch();
    scroll->setWidget(inside);
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->addWidget(scroll);
    connect(m_logging, &WsjtxLogging::changed, this, &WsjtxPanel::refresh);
    refresh();
}

QString WsjtxPanel::title() const { return LogbookLayouts::panelTitle(id()); }

void WsjtxPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    m_logging->readHeld();
    drawNeeded();
}

void WsjtxPanel::refresh()
{
    const auto put = [](QLabel* label, const QString& words) {
        setWords(label, words);
        label->setVisible(!words.isEmpty());
    };
    put(m_status, m_logging->statusText());
    put(m_help, m_logging->helpText());
    const bool listening = m_logging->isListening();
    m_listen->setText(listening ? tr("Stop") : tr("Listen"));
    m_listen->setAccessibleName(listening ? tr("Stop listening for WSJT-X") : tr("Listen for WSJT-X"));
    {
        const QSignalBlocker blocker(m_automatic);
        m_automatic->setChecked(m_logging->isAutomatic());
    }
    m_automatic->setText(m_logging->isAutomatic() ? tr("On") : tr("Off"));
    put(m_notice, m_logging->notice());
    drawHeld();
    drawLogged();
}

void WsjtxPanel::setSpots(LiveSpots* spots, GoToSpot go)
{
    if (m_spots) { disconnect(m_spots, nullptr, this, nullptr); }
    m_spots = spots;
    m_go = std::move(go);
    if (spots) {
        connect(spots, &LiveSpots::changed, this, [this] {
            if (isVisible()) { drawNeeded(); }
        });
    }
    drawNeeded();
}

void WsjtxPanel::drawNeeded()
{
    qsizetype count = 0;
    if (m_spots) {
        for (const RankedSpot& spot : m_spots->spots()) { // The best first.
            if (count == m_needed.size() || spot.need == SpotNeed::Worked) { break; }
            if (spot.mode == u"FT8") { m_needed.at(count++)->setSpot(spot); }
        }
        const QString why = m_spots->problem();
        setWords(m_neededNone, why.isEmpty() ? tr("None right now.") : why);
    }
    for (qsizetype i = 0; i < m_needed.size(); ++i) { m_needed.at(i)->setVisible(i < count); }
    m_neededTitle->setVisible(m_spots);
    m_neededNone->setVisible(m_spots && count == 0);
}

void WsjtxPanel::drawHeld()
{
    const QList<WsjtxLogging::Held>& held = m_logging->held();
    QStringList now;
    for (const auto& contact : held) {
        now << contact.uid.toString() << contact.why << (m_logging->isSaving(contact.uid) ? QStringLiteral("saving") : QString());
    }
    const QString shown = now.join(u'\n');
    if (m_held && shown == m_heldNow) { return; }
    m_heldNow = shown;
    m_heldTitle->setText(tr("Waiting for you"));
    m_heldTitle->setVisible(!held.isEmpty());
    if (m_held) {
        m_column->removeWidget(m_held);
        m_held->hide();
        m_held->deleteLater(); // The button that was pressed may be in it.
    }
    m_held = new QWidget(m_heldTitle->parentWidget());
    auto* rows = new QVBoxLayout(m_held);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(8);
    for (const auto& contact : held.first(qMin<qsizetype>(held.size(), kMostRows))) {
        auto* line = new QHBoxLayout;
        line->setSpacing(6);
        auto* text = new QVBoxLayout;
        text->setSpacing(1);
        QLabel* const call = wrapped(QStringLiteral("heldCall"), 14, kCallColour, m_held, true);
        call->setText(contact.entry.call);
        QLabel* const where = wrapped(QStringLiteral("heldWhere"), 12, Style::kTextPrimary, m_held);
        where->setText(whereAndWhen(contact.entry));
        text->addWidget(call);
        text->addWidget(where);
        line->addLayout(text, 1);
        QPushButton* const log = makeButton(QStringLiteral("heldLog"), tr("Log it"), m_held);
        QPushButton* const skip = makeButton(QStringLiteral("heldSkip"), tr("Skip"), m_held);
        log->setAccessibleName(tr("Log %1").arg(contact.entry.call));
        skip->setAccessibleName(tr("Skip %1").arg(contact.entry.call));
        for (QPushButton* const button : {log, skip}) {
            button->setEnabled(!m_logging->isSaving(contact.uid));
            line->addWidget(button, 0, Qt::AlignTop);
        }
        connect(log, &QPushButton::clicked, m_logging, [this, uid = contact.uid] { m_logging->logHeld(uid); });
        connect(skip, &QPushButton::clicked, m_logging, [this, uid = contact.uid] { m_logging->skip(uid); });
        auto* box = new QVBoxLayout;
        box->setSpacing(2);
        box->addLayout(line);
        QLabel* const why = wrapped(QStringLiteral("heldWhy"), 12, Style::kTextSecondary, m_held);
        why->setText(m_logging->isSaving(contact.uid) ? tr("Saving…") : contact.why);
        box->addWidget(why);
        rows->addLayout(box);
    }
    if (held.size() > kMostRows) {
        QLabel* const more = wrapped(QStringLiteral("heldMore"), 12, Style::kTextSecondary, m_held);
        more->setText(tr("%1 more wait after these.").arg(held.size() - kMostRows));
        rows->addWidget(more);
    }
    m_column->insertWidget(m_column->indexOf(m_heldTitle) + 1, m_held);
    m_held->setVisible(!held.isEmpty());
}

void WsjtxPanel::drawLogged()
{
    QStringList now;
    for (const auto& contact : m_logging->logged()) { now << contact.entry.call << whereAndWhen(contact.entry); }
    const QString shown = now.join(u'\n');
    if (m_logged && shown == m_loggedNow) { return; }
    m_loggedNow = shown;
    if (m_logged) {
        m_column->removeWidget(m_logged);
        m_logged->hide();
        m_logged->deleteLater();
    }
    m_logged = new QWidget(m_loggedTitle->parentWidget());
    auto* rows = new QVBoxLayout(m_logged);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(3);
    for (const auto& contact : m_logging->logged()) {
        const LogEntry& entry = contact.entry;
        auto* line = new QHBoxLayout;
        line->setSpacing(8);
        QLabel* const call = makeLabel(QStringLiteral("loggedCall"), 13, kCallColour, m_logged, true);
        call->setText(entry.call);
        QLabel* const where = makeLabel(QStringLiteral("loggedWhere"), 12, Style::kTextSecondary, m_logged);
        where->setText(whereAndWhen(entry));
        line->addWidget(call, 1);
        line->addWidget(where);
        rows->addLayout(line);
        const QString tag = contact.first == u"country" ? tr("New country")
            : contact.first == u"band"  ? tr("New on %1").arg(entry.band)
            : contact.first == u"state" ? tr("New state") : QString();
        if (contact.country.isEmpty() && tag.isEmpty()) { continue; }
        auto* more = new QHBoxLayout;
        more->setSpacing(8);
        QLabel* const country = makeLabel(QStringLiteral("loggedCountry"), 12, Style::kTextPrimary, m_logged);
        country->setText(contact.country);
        country->setToolTip(contact.country.toHtmlEscaped());
        country->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        CountryFlags::putBeside(country, contact.country);
        more->addWidget(country, 1);
        if (!tag.isEmpty()) {
            QLabel* const label = makeLabel(QStringLiteral("loggedTag"), 12, Style::kAmberText, m_logged, true);
            label->setText(tag);
            more->addWidget(label);
        }
        rows->addLayout(more);
    }
    if (m_logging->logged().isEmpty()) {
        QLabel* const none = wrapped(QStringLiteral("loggedNone"), 12, Style::kTextSecondary, m_logged);
        none->setText(tr("None since NereusSDR started."));
        rows->addWidget(none);
    }
    m_column->insertWidget(m_column->indexOf(m_loggedTitle) + 1, m_logged);
    m_logged->show();
}

} // namespace NereusSDR
