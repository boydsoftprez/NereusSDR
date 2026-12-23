// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "StationViews.h"

#include "core/SpotSourceHost.h"
#include "core/StationRotorController.h"
#include "core/logbook/ContactFields.h"
#include "gui/applets/QrzApplet.h"
#include "gui/logbook/LogbookLook.h"
#include "models/RotorCommandSink.h"
#include "models/logbook/ContactInProgress.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLocale>
#include <QPainter>
#include <QVBoxLayout>

#include <cmath>
#include <numbers>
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
    Lamp(const QString& name, const QString& words, const QString& shortWords, const QColor& light, QWidget* parent)
        : QWidget(parent), m_words(words), m_short(shortWords), m_light(light)
    {
        setObjectName(name);
        setFixedHeight(19);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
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

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF box = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        p.setPen(m_lit ? m_light : colour(Style::kBorderSubtle, "border"));
        p.setBrush(m_lit ? QBrush(m_light) : QBrush(Qt::NoBrush));
        p.drawRoundedRect(box, 2, 2);
        QFont font = this->font();
        font.setWeight(QFont::Bold);
        QString words = m_words;
        for (int px = 10; px >= 8; --px) {
            font.setPixelSize(px);
            if (QFontMetrics(font).horizontalAdvance(words) <= width() - 4) { break; }
            if (px == 8) {
                words = m_short;
                font.setPixelSize(10);
            }
        }
        p.setFont(font);
        p.setPen(m_lit ? QColor(QStringLiteral("#06101a")) : colour(Style::kDisabledText, "text-tertiary"));
        p.drawText(rect(), Qt::AlignCenter, words);
    }

private:
    const QString m_words, m_short;
    const QColor m_light;
    bool m_lit{false};
};

StationLamps::StationLamps(ContactInProgress* contact, QWidget* parent) : QWidget(parent), m_contact(contact)
{
    setObjectName(QStringLiteral("stationLamps"));
    auto* grid = new QGridLayout(this);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(3);
    const QColor orange(QStringLiteral("#ff8c2e"));
    const QColor blue = colour(Style::kAccent, "accent");
    m_lamps = {new Lamp("lampNewCountry", tr("NEW COUNTRY"), tr("COUNTRY"), red(), this),
               new Lamp("lampNewBand", tr("NEW BAND"), tr("BAND"), orange, this),
               new Lamp("lampNewMode", tr("NEW MODE"), tr("MODE"), amber(), this),
               new Lamp("lampDupe", tr("DUPE"), tr("DUPE"), red(), this),
               new Lamp("lampNeedQsl", tr("NEED QSL"), tr("QSL"), amber(), this),
               new Lamp("lampAlert", tr("ALERT"), tr("ALERT"), orange, this),
               new Lamp("lampLotw", tr("LoTW"), tr("LoTW"), green(), this),
               new Lamp("lampQrz", tr("QRZ"), tr("QRZ"), blue, this)};
    for (int i = 0; i < m_lamps.size(); ++i) {
        grid->addWidget(m_lamps[i], i / 4, i % 4);
        grid->setColumnStretch(i % 4, 1);
    }
    connect(contact, &ContactInProgress::changed, this, &StationLamps::refresh);
    refresh();
}

void StationLamps::refresh()
{
    const WorkedStatus is = m_contact->worked();
    const QString country = is.country;
    const QString band = m_contact->value("BAND");
    m_lamps[0]->show(is.newCountry, is.newCountry ? tr("%1 is not in your log yet.").arg(country) : QString());
    m_lamps[1]->show(is.newBand, is.newBand ? tr("%1 is not in your log on %2 yet.").arg(country, band) : QString());
    m_lamps[2]->show(is.newMode, is.newMode ? tr("%1 is not in your log in this mode on %2 yet.").arg(country, band) : QString());
    m_lamps[3]->show(is.dupe, is.dupe ? tr("Worked on this band and mode at %1 UTC. You can log it again.")
                                            .arg(QLocale().toString(is.dupeAt.toUTC(), QStringLiteral("d MMM yyyy HH:mm"))) : QString());
    m_lamps[4]->show(is.needQsl, !is.needQsl ? QString()
        : tr("No contact with %1 is confirmed yet.").arg(is.needState.isEmpty() ? country : is.needState));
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
    p.drawRect(rect().adjusted(0, 0, -1, -1));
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

BeamMap::BeamMap(ContactInProgress* contact, QWidget* parent) : QWidget(parent), m_contact(contact)
{
    setObjectName(QStringLiteral("beamMap"));
    setFixedHeight(170);
    connect(contact, &ContactInProgress::changed, this, [this] { update(); });
}

void BeamMap::paintEvent(QPaintEvent*)
{
    constexpr double kHalfWay = 20015.0; // Kilometers to the other side of the world.
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPointF middle = QRectF(rect()).center();
    const double radius = std::min(width(), height()) / 2.0 - 13;
    p.setPen(colour(Style::kBorder, "border"));
    p.setBrush(WorkspacePreview::dataBackground(QColor(QLatin1String(Style::kInsetBg)), "inset", this));
    p.drawEllipse(middle, radius, radius);
    p.setBrush(Qt::NoBrush);
    p.setPen(colour(Style::kBorderSubtle, "border"));
    for (const double ring : {0.25, 0.5, 0.75}) { p.drawEllipse(middle, radius * ring, radius * ring); }
    QFont small = font();
    small.setPixelSize(11);
    p.setFont(small);
    p.setPen(colour(Style::kTextSecondary, "text-secondary"));
    const auto at = [&](double degrees, double part) {
        const double angle = degrees * std::numbers::pi / 180;
        return middle + QPointF(std::sin(angle), -std::cos(angle)) * radius * part;
    };
    const QString names[] = {tr("N"), tr("E"), tr("S"), tr("W")};
    for (int i = 0; i < 4; ++i) {
        const QPointF where = at(i * 90, 1 + 7 / radius);
        p.drawText(QRectF(where - QPointF(8, 8), QSizeF(16, 16)), Qt::AlignCenter, names[i]);
    }
    const std::optional<QrzBeam::Aim> aim = BeamButton::aimAt(*m_contact);
    if (aim) {
        p.setPen(QPen(amber(), 1.2, Qt::DashLine));
        p.drawLine(middle, at(aim->longPathDeg, 1));
        p.setPen(QPen(amber(), 2));
        const QPointF there = at(aim->shortPathDeg, std::min(1.0, aim->distanceKm / kHalfWay));
        p.drawLine(middle, there);
        p.setPen(Qt::NoPen);
        p.setBrush(amber());
        p.drawEllipse(there, 4, 4);
    }
    p.setPen(Qt::NoPen);
    p.setBrush(colour(Style::kTextPrimary, "text-primary"));
    p.drawEllipse(middle, 3, 3);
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
        : cells.isEmpty() ? tr("%1 is not in your log yet.").arg(country)
                          : tr("%1: C confirmed, W worked, boxed with this station").arg(country));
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

EarlierContacts::EarlierContacts(ContactInProgress* contact, QWidget* parent) : QWidget(parent), m_contact(contact)
{
    setObjectName(QStringLiteral("earlierContacts"));
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(4);
    m_title = makeLabel(QStringLiteral("earlierTitle"), 12, Style::kTextSecondary, this);
    column->addWidget(m_title);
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
            if (self) { setWords(self->m_status, failed ? result.reason : tr("The details are blank again.")); }
        });
    });
    connect(contact, &ContactInProgress::changed, this, &EarlierContacts::refresh);
    refresh();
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
    if (m_shown.value(0) != shows.first()) { m_status->clear(); }
    m_shown = shows;
    // A button in it may be the one that was pressed.
    if (m_rows) { m_rows->hide(); std::exchange(m_rows, nullptr)->deleteLater(); }
    m_title->setVisible(!all.isEmpty());
    setWords(m_title, all.size() > kMostRows ? tr("Earlier contacts, the latest %1 of %2").arg(kMostRows).arg(all.size())
                                             : tr("Earlier contacts"));
    if (all.isEmpty()) { return; }
    m_rows = new QWidget(this);
    auto* grid = new QGridLayout(m_rows);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(3);
    grid->setColumnStretch(3, 1);
    for (int i = 0; i < std::min<qsizetype>(all.size(), kMostRows); ++i) {
        const LogContact& contact = all[i];
        const auto cell = [&](int column, const QString& text, const char* tone) {
            QLabel* const label = makeLabel(QStringLiteral("earlierCell"), 12, tone, m_rows);
            label->setText(text);
            grid->addWidget(label, i, column);
        };
        cell(0, QLocale().toString(contact.entry.timeOn.toUTC().date(), QStringLiteral("d MMM yyyy")), Style::kTextPrimary);
        cell(1, contact.entry.band, Style::kGreenText);
        cell(2, contact.entry.mode, Style::kTextPrimary);
        cell(3, contact.entry.name, Style::kTextSecondary);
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
                setWords(self->m_status, failed ? result.reason : tr("Added the %1.").arg(words));
                if (failed) {
                    self->m_shown.clear();
                    self->refresh();
                    setWords(self->m_status, result.reason);
                }
            });
        });
        grid->addWidget(fill, i, 4);
    }
    layout()->addWidget(m_rows);
    m_rows->show();
}

} // namespace NereusSDR
