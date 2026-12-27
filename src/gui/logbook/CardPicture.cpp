// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original picture of a QSL card.
#include "CardPicture.h"

#include "core/logbook/Activations.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/MapGeometry.h"
#include "gui/logbook/panels/MapOutlines.h"
#include "gui/styles/WorkspaceStyle.h"

#include <QCoreApplication>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QSaveFile>

#include <algorithm>
#include <cmath>

namespace NereusSDR::CardPicture {
namespace {

constexpr double kWide = kSize.width();
constexpr double kHigh = kSize.height();
constexpr double kLeft = kWide * 0.05;
constexpr double kInBox = kWide * 0.08;
constexpr double kBoxText = kWide * 0.84;
constexpr int kDotsPerMeter = 11811; // 300 to the inch.

// One line, with nothing in it that could move or turn the text.
QString oneLine(const QString& text)
{
    QString out = text.simplified();
    out.removeIf([](QChar c) { return c.category() == QChar::Other_Control || c.category() == QChar::Other_Format; });
    return out;
}

// Smaller where it would not fit, and cut where that is not enough.
void write(QPainter& p, double x, double baseline, double width, QFont font, const QString& text)
{
    const int full = font.pixelSize();
    double wide = QFontMetricsF(font).horizontalAdvance(text);
    if (wide > width) {
        font.setPixelSize(std::max(full * 55 / 100, int(full * width / wide)));
        while (font.pixelSize() > full * 55 / 100 && QFontMetricsF(font).horizontalAdvance(text) > width) {
            font.setPixelSize(font.pixelSize() - 1);
        }
    }
    p.setFont(font);
    p.drawText(QPointF(x, baseline), QFontMetricsF(font).elidedText(text, Qt::ElideRight, width));
}

QFont sans(int px, QFont::Weight weight)
{
    QFont font;
    font.setPixelSize(px);
    font.setWeight(weight);
    return font;
}

void nightSky(QPainter& p)
{
    QLinearGradient sky(0, 0, 0, kHigh);
    sky.setColorAt(0, QColor(0x0a, 0x10, 0x30));
    sky.setColorAt(0.6, QColor(0x1f, 0x3f, 0x63));
    sky.setColorAt(1, QColor(0xd9, 0x89, 0x4a));
    p.fillRect(QRectF(0, 0, kWide, kHigh), sky);
    QRandomGenerator stars(1912); // The same sky on every card.
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 170; ++i) {
        const double x = stars.bounded(kWide);
        const double y = stars.bounded(kHigh * 0.56);
        p.setBrush(QColor(255, 255, 255, 50 + stars.bounded(180)));
        p.drawEllipse(QPointF(x, y), 1.2 + stars.bounded(1.6), 1.2 + stars.bounded(1.6));
    }
    const QColor dark(0x07, 0x0b, 0x12);
    QPainterPath hills(QPointF(0, kHigh));
    for (int i = 0; i <= 48; ++i) {
        const double t = i / 48.0;
        hills.lineTo(kWide * t, kHigh * (0.70 + 0.035 * std::sin(t * 12 * 1.9 / 2) + 0.03 * std::sin(t * 23 + 1)));
    }
    hills.lineTo(kWide, kHigh);
    hills.closeSubpath();
    p.setBrush(dark);
    p.drawPath(hills);
    p.setPen(QPen(dark, 9, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(kWide * 0.82, kHigh * 0.76), QPointF(kWide * 0.82, kHigh * 0.20));
    p.drawLine(QPointF(kWide * 0.68, kHigh * 0.24), QPointF(kWide * 0.96, kHigh * 0.24));
    for (const double x : {0.70, 0.77, 0.86, 0.94}) {
        p.drawLine(QPointF(kWide * x, kHigh * 0.18), QPointF(kWide * x, kHigh * 0.30));
    }
}

void beamMap(QPainter& p, const Facts& facts)
{
    p.fillRect(QRectF(0, 0, kWide, kHigh), QColor(0x06, 0x09, 0x0d));
    if (!facts.home) { return; }
    const double radius = kHigh * 0.62;
    p.save();
    p.translate(kWide * 0.74, kHigh * 0.42);
    p.setPen(Qt::NoPen);
    p.setBrush(MapColours::kSea);
    p.drawEllipse(QPointF(0, 0), radius, radius);
    p.setBrush(MapColours::kLand);
    p.drawPath(QTransform::fromScale(radius, radius).map(MapOutlines::shared().beamLand(*facts.home)));
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(MapColours::kLine, 3));
    for (const double part : {0.25, 0.5, 0.75, 1.0}) { p.drawEllipse(QPointF(0, 0), radius * part, radius * part); }
    if (facts.station) {
        // From the middle every way is straight.
        const QPointF at = MapGeometry::beam(*facts.home, *facts.station) * radius;
        p.setPen(QPen(MapColours::kBeam, 9, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(0, 0), at);
        p.setPen(Qt::NoPen);
        p.setBrush(MapColours::kBeam);
        p.drawEllipse(at, 14, 14);
    }
    p.setPen(Qt::NoPen);
    p.setBrush(MapColours::kChosen);
    p.drawEllipse(QPointF(0, 0), 11, 11);
    p.restore();
}

} // namespace

Facts factsOf(const LogContact& contact, const QString& myCall, const QString& myGrid)
{
    const auto field = [&contact](const char* name) { return oneLine(contact.field(QString::fromLatin1(name))); };
    const LogEntry& entry = contact.entry;
    Facts out;
    out.myCall = field("STATION_CALLSIGN").toUpper();
    if (out.myCall.isEmpty()) { out.myCall = oneLine(myCall).toUpper(); }
    out.myGrid = ContactFields::normalized(QStringLiteral("MY_GRIDSQUARE"), entry.myGridSquare);
    // The grid in the settings is that of home, and not of a park or a summit.
    const bool portable = !Activations::ownPlaces(contact, Activation::Program::Pota).isEmpty()
        || !Activations::ownPlaces(contact, Activation::Program::Sota).isEmpty();
    if (out.myGrid.isEmpty() && !portable) { out.myGrid = ContactFields::normalized(QStringLiteral("MY_GRIDSQUARE"), myGrid); }
    out.myGrid = out.myGrid.toUpper(); // As the logbook shows it.

    LogEntry me;
    me.call = out.myCall;
    const ContactFields::Derived here = ContactFields::derive(me);
    const QString state = field("MY_STATE");
    const bool american = QStringList{QStringLiteral("K"), QStringLiteral("KL"), QStringLiteral("KH6")}.contains(here.entityPrefix);
    QStringList place{field("MY_CITY"), american ? ContactFields::usStates().value(state.toUpper(), state) : state};
    place.removeAll(QString());
    if (place.size() < 2 && !(american && !state.isEmpty())) { place << (field("MY_COUNTRY").isEmpty() ? here.country : field("MY_COUNTRY")); }
    place.removeAll(QString());
    out.myPlace = place.join(QStringLiteral(", "));

    out.call = oneLine(entry.call).toUpper();
    out.name = oneLine(entry.name);
    out.band = ContactFields::normalized(QStringLiteral("BAND"), entry.band);
    if (out.band.isEmpty()) { out.band = ContactFields::bandOf(entry.freqMHz); }
    out.mode = oneLine(ContactFields::modeName(entry.mode, entry.submode));
    out.report = oneLine(entry.rstSent);
    out.utc = entry.timeOn.toUTC();
    if (const auto square = MapGeometry::gridSquare(out.myGrid.left(6))) {
        out.home = square->middle();
    } else {
        out.home = ContactFields::positionOf(out.myCall);
    }
    if (const auto there = ContactFields::placeOf(entry)) { out.station = there->position; }
    return out;
}

QImage draw(Design design, const Facts& facts)
{
    QImage out(kSize, QImage::Format_RGB32);
    out.fill(Qt::black);
    QPainter p(&out);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const bool plain = design == Design::Plain;
    if (design == Design::NightSky) {
        nightSky(p);
    } else if (design == Design::BeamMap) {
        beamMap(p, facts);
    } else {
        QLinearGradient paper(0, 0, 0, kHigh);
        paper.setColorAt(0, QColor(0xf4, 0xf1, 0xe8));
        paper.setColorAt(1, QColor(0xe3, 0xdd, 0xcc));
        p.fillRect(QRectF(0, 0, kWide, kHigh), paper);
    }

    const QColor ink = plain ? QColor(0x1d, 0x2b, 0x3a) : QColor(Qt::white);
    p.setPen(ink);
    write(p, kLeft, kHigh * 0.20, kWide * 0.9, sans(206, QFont::ExtraBold), oneLine(facts.myCall));
    QStringList from{oneLine(facts.myPlace), oneLine(facts.myGrid)};
    from.removeAll(QString());
    write(p, kLeft, kHigh * 0.29, kWide * 0.9, sans(59, QFont::Medium), from.join(QStringLiteral(" \u00b7 ")));

    p.fillRect(QRectF(kLeft, kHigh * 0.66, kWide * 0.9, kHigh * 0.27), plain ? QColor(0x1d, 0x2b, 0x3a, 24) : QColor(0, 0, 0, 168));
    const QString name = oneLine(facts.name);
    write(p, kInBox, kHigh * 0.765, kBoxText, sans(72, QFont::DemiBold),
          QCoreApplication::translate("CardPicture", "To %1").arg(oneLine(facts.call)) + (name.isEmpty() ? QString() : QStringLiteral("   ") + name));
    QStringList details;
    if (facts.utc.isValid()) { details << facts.utc.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm")) + QStringLiteral(" UTC"); }
    details << oneLine(facts.band) << oneLine(facts.mode);
    if (!oneLine(facts.report).isEmpty()) { details << QStringLiteral("RST ") + oneLine(facts.report); }
    details.removeAll(QString());
    write(p, kInBox, kHigh * 0.865, kBoxText, Workspace::monoFont(QFont(), 56, QFont::Normal), details.join(QStringLiteral("  ")));
    p.end();
    out.setDotsPerMeterX(kDotsPerMeter);
    out.setDotsPerMeterY(kDotsPerMeter);
    return out;
}

bool save(const QImage& picture, const QString& path, QString* problem)
{
    QSaveFile file(path);
    const bool ok = file.open(QIODevice::WriteOnly) && picture.save(&file, "PNG") && file.commit();
    if (!ok && problem) { *problem = file.errorString(); }
    return ok;
}

} // namespace NereusSDR::CardPicture
