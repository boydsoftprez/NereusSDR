// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "StationViews.h"

#include "core/SpotSourceHost.h"
#include "core/StationRotorController.h"
#include "core/logbook/ContactFields.h"
#include "gui/applets/QrzApplet.h"
#include "gui/logbook/CountryFlags.h"
#include "gui/logbook/LogbookLook.h"
#include "models/RotorCommandSink.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/ContestInProgress.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLocale>
#include <QPainter>
#include <QVBoxLayout>

#include <cmath>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr int kCheckRotorMs = 1000;
constexpr const char* kBands[] = {"160m", "80m", "60m", "40m", "30m", "20m", "17m", "15m", "12m", "10m", "6m", "2m", "70cm"};
constexpr const char* kGroups[] = {"PHONE", "CW", "DATA"};

QColor green() { return WorkspacePreview::statusColour(QColor(QLatin1String(Style::kGreenText)), "ok"); }
QColor amber() { return WorkspacePreview::statusColour(QColor(QLatin1String(Style::kAmberText)), "measured"); }
QColor red() { return WorkspacePreview::statusColour(QColor(QLatin1String(Style::kRedBorder)), "danger"); }

QString fieldName(const QString& adifName)
{
    if (adifName == u"NAME") { return QObject::tr("name"); }
    if (adifName == u"GRIDSQUARE") { return QObject::tr("grid"); }
    if (adifName == u"QTH") { return QObject::tr("place"); }
    if (adifName == u"STATE") { return QObject::tr("state"); }
    return QObject::tr("county");
}

} // namespace

// ---- lamps ----------------------------------------------------------------

class StationLamps::Lamp final : public QWidget {
public:
    static constexpr int kHeight = 19;
    static constexpr int kAround = 3; // Clear of the words, at each side.

    Lamp(const QString& name, const QString& words, const QColor& light, QWidget* parent)
        : QWidget(parent), m_words(words), m_light(light)
    {
        setObjectName(name);
        show(false, {});
    }
    using QWidget::show;
    void show(bool lit, const QString& why)
    {
        m_lit = lit;
        setProperty("lit", lit);
        setToolTip(why);
        setAccessibleName(lit ? tr("%1: yes").arg(m_words) : tr("%1: no").arg(m_words));
        update();
    }
    int needs(int px) const { return QFontMetrics(fontOf(px)).horizontalAdvance(m_words) + 1 + 2 * kAround; }
    void setTextSize(int px)
    {
        m_px = px;
        setProperty("needs", needs(px));
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF box = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        p.setPen(m_lit ? m_light : colour(Style::kBorderSubtle, "border"));
        p.setBrush(m_lit ? QBrush(m_light) : QBrush(Qt::NoBrush));
        p.drawRoundedRect(box, 2, 2);
        p.setFont(fontOf(m_px));
        p.setPen(m_lit ? QColor(QStringLiteral("#06101a")) : colour(Style::kDisabledText, "text-tertiary"));
        p.drawText(rect(), Qt::AlignCenter, m_words);
    }

private:
    QFont fontOf(int px) const
    {
        QFont font = this->font();
        font.setWeight(QFont::Bold);
        font.setPixelSize(px);
        return font;
    }
    const QString m_words;
    const QColor m_light;
    int m_px{10};
    bool m_lit{false};
};

// How many stand beside each other, how wide each column is and how large the
// words are. Each column gets what its own words need, and an equal part of
// what is left, so that every lamp can be read whole.
struct StationLamps::Fit {
    int px{10};
    QVector<int> columns;
};

StationLamps::StationLamps(ContactInProgress* contact, QWidget* parent) : QWidget(parent), m_contact(contact)
{
    setObjectName(QStringLiteral("stationLamps"));
    QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
    const QColor orange(QStringLiteral("#ff8c2e"));
    const QColor blue = colour(Style::kAccent, "accent");
    m_lamps = {new Lamp("lampNewCountry", tr("NEW COUNTRY"), red(), this),
               new Lamp("lampNewBand", tr("NEW BAND"), orange, this),
               new Lamp("lampNewMode", tr("NEW MODE"), amber(), this),
               new Lamp("lampDupe", tr("DUPE"), red(), this),
               new Lamp("lampNeedQsl", tr("NEED QSL"), amber(), this),
               new Lamp("lampAlert", tr("ALERT"), orange, this),
               new Lamp("lampLotw", tr("LoTW"), green(), this),
               new Lamp("lampQrz", tr("QRZ"), blue, this)};
    m_height = heightForWidth(240);
    connect(contact, &ContactInProgress::changed, this, &StationLamps::refresh);
    refresh();
}

StationLamps::Fit StationLamps::fitTo(int width) const
{
    constexpr int kLargest = 10;
    constexpr int kSmallest = 9;
    Fit fit;
    for (const int across : {4, 2, 1}) {
        for (fit.px = kLargest; fit.px >= kSmallest; --fit.px) {
            fit.columns = QVector<int>(across, 0);
            for (int i = 0; i < m_lamps.size(); ++i) {
                fit.columns[i % across] = std::max(fit.columns.at(i % across), m_lamps.at(i)->needs(fit.px));
            }
            int spare = width - (across - 1) * kGap;
            for (const int column : std::as_const(fit.columns)) { spare -= column; }
            if (spare < 0) { continue; }
            for (int i = 0; i < across; ++i) { fit.columns[i] += spare * (i + 1) / across - spare * i / across; }
            return fit;
        }
    }
    fit.px = kSmallest;
    fit.columns = {width};
    return fit;
}

int StationLamps::heightForWidth(int width) const
{
    const int across = static_cast<int>(fitTo(width).columns.size());
    const int lines = (static_cast<int>(m_lamps.size()) + across - 1) / across;
    return lines * Lamp::kHeight + (lines - 1) * kGap;
}

void StationLamps::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    const Fit fit = fitTo(width());
    const int across = static_cast<int>(fit.columns.size());
    int x = 0;
    for (int i = 0; i < m_lamps.size(); ++i) {
        if (i % across == 0) { x = 0; }
        const int wide = fit.columns.at(i % across);
        m_lamps.at(i)->setTextSize(fit.px);
        m_lamps.at(i)->setGeometry(x, i / across * (Lamp::kHeight + kGap), wide, Lamp::kHeight);
        x += wide + kGap;
    }
    if (const int high = heightForWidth(width()); high != m_height) {
        m_height = high;
        updateGeometry();
    }
}

void StationLamps::refresh()
{
    const WorkedStatus is = m_contact->worked();
    const QString country = is.country;
    const QString band = m_contact->value("BAND");
    m_lamps[0]->show(is.newCountry, is.newCountry ? tr("%1 is not in your log.").arg(country) : QString());
    m_lamps[1]->show(is.newBand, is.newBand ? tr("%1 is not in your log on %2.").arg(country, band) : QString());
    m_lamps[2]->show(is.newMode, is.newMode ? tr("%1 is not in your log in this mode on %2.").arg(country, band) : QString());
    const ContestInProgress& contest = *m_contact->contest();
    m_lamps[3]->show(is.dupe, is.dupe && contest.isRunning()
        ? tr("Already in this contest on %1. You can log it again, and it does not count.").arg(band)
        : is.dupe ? tr("Worked on this band and mode at %1 UTC. You can log it again.")
                                            .arg(QLocale().toString(is.dupeAt.toUTC(), QStringLiteral("d MMM yyyy HH:mm"))) : QString());
    m_lamps[4]->show(is.needQsl, !is.needQsl ? QString()
        : tr("No contact with %1 is confirmed.").arg(is.needState.isEmpty() ? country : is.needState));
    const QString alert = m_contact->alert();
    m_lamps[5]->show(!alert.isEmpty(), alert.isEmpty() || m_contact->call().isEmpty() ? alert : tr("Your alert: %1").arg(alert));
    const bool inLog = std::any_of(m_contact->earlier().cbegin(), m_contact->earlier().cend(), [](const LogContact& row) {
        const QString received = row.field("LOTW_QSL_RCVD").trimmed().toUpper();
        return received == u"Y" || received == u"V";
    });
    const bool lotw = inLog || m_contact->record().value("lotw").toString() == u"yes";
    m_lamps[6]->show(lotw, lotw ? tr("They confirm with LoTW.") : QString());
    const bool qrz = m_contact->lookup() == ContactInProgress::Lookup::Found;
    m_lamps[7]->show(qrz, qrz ? tr("QRZ has this callsign.") : m_contact->lookupProblem());
}

// ---- photo ----------------------------------------------------------------

StationPhoto::StationPhoto(ContactInProgress* contact, const QSize& box, QWidget* parent) : QWidget(parent), m_contact(contact)
{
    setObjectName(QStringLiteral("stationPhoto"));
    setFixedSize(box);
    connect(contact, &ContactInProgress::changed, this, &StationPhoto::refresh);
    refresh();
}

void StationPhoto::refresh()
{
    const QByteArray bytes = m_contact->photo();
    if (bytes != m_bytes) {
        m_bytes = bytes;
        QPixmap picture;
        picture.loadFromData(bytes);
        const qreal ratio = devicePixelRatioF();
        m_picture = picture.isNull() ? picture
                                     : picture.scaled(size() * ratio, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        m_picture.setDevicePixelRatio(ratio);
        update();
    }
    setVisible(!m_picture.isNull());
}

void StationPhoto::paintEvent(QPaintEvent*)
{
    if (m_picture.isNull()) { return; }
    QPainter p(this);
    const QSizeF size = m_picture.deviceIndependentSize();
    p.drawPixmap(QPointF((width() - size.width()) / 2, (height() - size.height()) / 2), m_picture);
    p.setPen(colour(Style::kBorderSubtle, "border"));
    p.drawRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5)); // Nothing of the photo outside it.
}

// ---- beam -----------------------------------------------------------------

std::optional<QrzBeam::Aim> BeamButton::aimAt(const ContactInProgress& contact)
{
    const std::optional<GeoPosition> to = contact.position();
    return to ? QrzBeam::aim(SpotSourceHost::freedvGridSquare(), *to) : std::nullopt;
}

BeamButton::BeamButton(ContactInProgress* contact, RotorCommandSink* rotor, QWidget* parent, QWidget* beside)
    : QWidget(parent), m_contact(contact), m_rotor(rotor)
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(4);
    auto* row = new QHBoxLayout;
    row->setSpacing(8);
    column->addLayout(row);
    m_button = makeButton(QStringLiteral("turnBeam"), tr("Turn beam"), this);
    m_words = makeLabel(QStringLiteral("turnBeamWords"), 12, Style::kTextSecondary, this);
    m_words->setWordWrap(true);
    row->addWidget(m_button);
    if (beside) {
        row->addWidget(beside);
        row->addStretch();
        column->addWidget(m_words);
    } else {
        row->addWidget(m_words, 1);
    }
    connect(m_button, &QPushButton::clicked, this, &BeamButton::turn);
    connect(contact, &ContactInProgress::changed, this, &BeamButton::refresh);
    m_timer.setInterval(kCheckRotorMs);
    connect(&m_timer, &QTimer::timeout, this, &BeamButton::refresh);
    refresh();
}

void BeamButton::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    m_timer.start();
    refresh();
}

void BeamButton::hideEvent(QHideEvent* event)
{
    m_timer.stop();
    QWidget::hideEvent(event);
}

void BeamButton::refresh()
{
    const std::optional<QrzBeam::Aim> aim = aimAt(*m_contact);
    QString reason;
    if (!m_rotor) {
        reason = StationRotorController::noRotorReason();
    } else if (QString why; !m_rotor->rotorControlAvailable(&why)) {
        reason = why.isEmpty() ? StationRotorController::noRotorReason() : why;
    } else if (!GreatCircle::fromMaidenhead(SpotSourceHost::freedvGridSquare())) {
        reason = QrzApplet::noStationGridReason();
    } else if (m_contact->call().isEmpty()) {
        reason = tr("Enter a callsign.");
    } else if (!aim) {
        reason = tr("There is no location for this callsign.");
    }
    m_button->setEnabled(reason.isEmpty());
    const int heading = aim ? static_cast<int>(std::lround(aim->shortPathDeg)) % 360 : 0;
    m_button->setText(aim ? tr("Turn beam %1°").arg(heading) : tr("Turn beam"));
    QStringList words;
    if (aim) {
        const QLocale locale;
        const bool miles = locale.measurementSystem() != QLocale::MetricSystem;
        const double far = miles ? aim->distanceKm / 1.609344 : aim->distanceKm;
        words << tr("%1 %2").arg(locale.toString(std::llround(far)), miles ? tr("mi") : tr("km"));
    }
    if (!reason.isEmpty()) {
        words << reason;
        m_refused.clear();
    } else if (!m_refused.isEmpty()) {
        words << m_refused;
    }
    setWords(m_words, words.join(QStringLiteral(" · ")));
    m_button->setToolTip(aim ? QrzBeam::aimText(*aim) : reason);
}

void BeamButton::turn()
{
    const std::optional<QrzBeam::Aim> aim = aimAt(*m_contact);
    if (!m_rotor || !aim) { return; }
    m_refused.clear();
    QString why;
    // The rotor's Core works out the way around its end stop.
    if (!m_rotor->requestRotorTarget(aim->shortPathDeg, -1.0, &why)) { m_refused = why; }
    refresh();
}

// ---- bands and modes ------------------------------------------------------

WorkedTable::WorkedTable(ContactInProgress* contact, QWidget* parent) : QWidget(parent), m_contact(contact)
{
    setObjectName(QStringLiteral("workedTable"));
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(4);
    m_title = makeLabel(QStringLiteral("workedTitle"), 12, Style::kTextSecondary, this);
    m_title->setWordWrap(true);
    column->addWidget(m_title);
    connect(contact, &ContactInProgress::changed, this, &WorkedTable::refresh);
    refresh();
}

void WorkedTable::refresh()
{
    const QString country = m_contact->worked().country;
    QStringList shows{country};
    QHash<QString, QString> cells;
    for (const WorkedOn& on : m_contact->workedOn()) {
        cells.insert(on.band + on.modeGroup, on.confirmed ? QStringLiteral("C") : QStringLiteral("W"));
        shows << on.band + on.modeGroup + cells.value(on.band + on.modeGroup);
    }
    QSet<QString> theirs;
    for (const LogContact& row : m_contact->earlier()) {
        const QString key = ContactFields::normalized("BAND", row.field("BAND"))
            + ContactFields::modeGroup(row.entry.mode, row.entry.submode);
        if (!theirs.contains(key)) { shows << key; }
        theirs.insert(key);
    }
    if (shows == m_shown) { return; }
    m_shown = shows;
    if (m_grid) { m_grid->hide(); std::exchange(m_grid, nullptr)->deleteLater(); }
    setWords(m_title, country.isEmpty() ? QString()
        : cells.isEmpty() ? tr("%1 is not in your log.").arg(country)
                          : tr("%1: C confirmed, W worked, boxed with this callsign").arg(country));
    CountryFlags::putBeside(m_title, country);
    m_title->setVisible(!country.isEmpty());
    if (cells.isEmpty()) { return; }
    m_grid = new QWidget(this);
    auto* grid = new QGridLayout(m_grid);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(2);
    const QString titles[] = {tr("Phone"), tr("CW"), tr("Data")};
    for (int i = 0; i < 3; ++i) {
        QLabel* const title = makeLabel(QStringLiteral("workedMode"), 11, Style::kTextSecondary, m_grid);
        title->setText(titles[i]);
        title->setAlignment(Qt::AlignCenter);
        grid->addWidget(title, 0, i + 1);
        grid->setColumnStretch(i + 1, 1);
    }
    int line = 1;
    for (const char* name : kBands) {
        const QString band = QString::fromLatin1(name);
        const bool any = std::any_of(std::cbegin(kGroups), std::cend(kGroups),
                                     [&](const char* group) { return cells.contains(band + QLatin1String(group)); });
        if (!any) { continue; }
        QLabel* const title = makeLabel(QStringLiteral("workedBand"), 12, Style::kTextPrimary, m_grid);
        title->setText(band);
        grid->addWidget(title, line, 0);
        for (int i = 0; i < 3; ++i) {
            const QString key = band + QLatin1String(kGroups[i]);
            const QString is = cells.value(key);
            auto* cell = new QLabel(is.isEmpty() ? QStringLiteral("–") : is, m_grid);
            cell->setObjectName(QStringLiteral("worked_") + key);
            cell->setAlignment(Qt::AlignCenter);
            cell->setFixedHeight(18);
            const QString light = is == u"C" ? green().name() : is == u"W" ? amber().name()
                                                                         : colour(Style::kTextTertiary, "text-tertiary").name();
            cell->setStyleSheet(QStringLiteral("QLabel { color: %1; font-size: 12px; font-weight: bold; background: transparent; "
                                               "border: 1px solid %2; border-radius: 2px; }")
                                    .arg(light, theirs.contains(key) ? light : QStringLiteral("transparent")));
            cell->setToolTip(is == u"C" ? tr("Confirmed") : is == u"W" ? tr("Worked, not confirmed") : tr("Not worked"));
            grid->addWidget(cell, line, i + 1);
        }
        ++line;
    }
    layout()->addWidget(m_grid);
    m_grid->show();
}

// ---- earlier contacts -----------------------------------------------------

EarlierContacts::EarlierContacts(ContactInProgress* contact, std::function<void()> showAll, QWidget* parent, const QString& title)
    : QWidget(parent), m_contact(contact), m_heading(title.isEmpty() ? tr("Earlier contacts") : title)
{
    setObjectName(QStringLiteral("earlierContacts"));
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(4);
    m_title = makeLabel(QStringLiteral("earlierTitle"), 12, Style::kTextSecondary, this);
    m_all = makeButton(QStringLiteral("earlierShowAll"), tr("Show in the log"), this);
    connect(m_all, &QPushButton::clicked, this, [showAll = std::move(showAll)] { showAll(); });
    auto* head = new QHBoxLayout;
    head->addWidget(m_title, 1);
    head->addWidget(m_all);
    column->addLayout(head);
    auto* row = new QHBoxLayout;
    m_status = makeLabel(QStringLiteral("earlierStatus"), 12, Style::kTextPrimary, this);
    m_status->setWordWrap(true);
    m_undo = makeButton(QStringLiteral("earlierUndo"), tr("Undo"), this);
    row->addWidget(m_status, 1);
    row->addWidget(m_undo);
    column->addLayout(row);
    connect(m_undo, &QPushButton::clicked, this, [this] {
        m_contact->undoFill([self = QPointer<EarlierContacts>(this)](const ApplyResult& result) {
            const bool failed = result.status == ApplyResult::Status::Failed || result.status == ApplyResult::Status::Refused;
            if (self) { self->say(failed ? result.reason : tr("The details are blank again.")); }
        });
    });
    say({});
    connect(contact, &ContactInProgress::changed, this, &EarlierContacts::refresh);
    refresh();
}

void EarlierContacts::say(const QString& words)
{
    setWords(m_status, words);
    m_status->setVisible(!words.isEmpty());
}

void EarlierContacts::refresh()
{
    const QVector<LogContact>& all = m_contact->earlier();
    m_undo->setVisible(m_contact->canUndoFill());
    QStringList shows{m_contact->call()};
    for (qsizetype i = 0; i < std::min<qsizetype>(all.size(), kMostRows); ++i) {
        shows << all[i].uid.toString() + QString::number(all[i].rev) + m_contact->blanksOf(all[i]).join(u',');
    }
    shows << QString::number(all.size());
    if (shows == m_shown) { return; }
    if (m_shown.value(0) != shows.first()) { say({}); }
    m_shown = shows;
    // A button in it may be the one that was pressed.
    if (m_rows) { m_rows->hide(); std::exchange(m_rows, nullptr)->deleteLater(); }
    m_title->setVisible(!all.isEmpty());
    m_all->setVisible(!all.isEmpty());
    setWords(m_title, all.size() > kMostRows ? tr("%1, the latest %2 of %3").arg(m_heading).arg(kMostRows).arg(all.size())
                                             : m_heading);
    if (all.isEmpty()) { return; }
    m_rows = new QWidget(this);
    auto* grid = new QGridLayout(m_rows);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(3);
    grid->setColumnStretch(3, 1);
    // Two lines for each, so that it fits the narrowest panel.
    for (int i = 0; i < std::min<qsizetype>(all.size(), kMostRows); ++i) {
        const LogContact& contact = all[i];
        const auto cell = [&](int column, const QString& text, const char* tone) {
            QLabel* const label = makeLabel(QStringLiteral("earlierCell"), 12, tone, m_rows);
            label->setText(text);
            grid->addWidget(label, 2 * i, column);
            return label;
        };
        cell(0, QLocale().toString(contact.entry.timeOn.toUTC().date(), QStringLiteral("d MMM yyyy")), Style::kTextPrimary);
        cell(1, contact.entry.band, Style::kGreenText);
        cell(2, ContactFields::modeName(contact.entry.mode, contact.entry.submode), Style::kTextPrimary);
        QLabel* const name = makeLabel(QStringLiteral("earlierCell"), 12, Style::kTextSecondary, m_rows);
        name->setText(contact.entry.name);
        name->setToolTip(contact.entry.name.toHtmlEscaped());
        name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        grid->addWidget(name, 2 * i + 1, 0, 1, 2);
        QStringList blanks = m_contact->blanksOf(contact);
        for (QString& blank : blanks) { blank = fieldName(blank); }
        QPushButton* const fill = makeButton(QStringLiteral("earlierFill"), blanks.isEmpty() ? tr("Nothing to fill") : tr("Fill blanks"), m_rows);
        fill->setEnabled(!blanks.isEmpty());
        fill->setToolTip(blanks.isEmpty() ? tr("It has every detail known here.")
                                          : tr("Adds the %1 to this contact.").arg(blanks.join(QStringLiteral(", "))));
        connect(fill, &QPushButton::clicked, this, [this, contact, fill, words = blanks.join(QStringLiteral(", "))] {
            fill->setEnabled(false);
            m_contact->fill(contact, [self = QPointer<EarlierContacts>(this), words](const ApplyResult& result) {
                if (!self) { return; }
                const bool failed = result.status == ApplyResult::Status::Failed || result.status == ApplyResult::Status::Refused;
                self->say(failed ? result.reason : tr("Added the %1.").arg(words));
                if (failed) {
                    self->m_shown.clear();
                    self->refresh();
                    self->say(result.reason);
                }
            });
        });
        grid->addWidget(fill, 2 * i + 1, 2, 1, 2, Qt::AlignRight);
    }
    layout()->addWidget(m_rows);
    m_rows->show();
}

} // namespace NereusSDR
