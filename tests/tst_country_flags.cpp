// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original test of the flags beside the logbook's countries.
#include "core/logbook/ContactFields.h"
#include "gui/logbook/CountryFlags.h"

#include <QAccessible>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QRegularExpression>
#include <QSet>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QWidget>
#include <QXmlStreamReader>
#include <QtTest>

using namespace NereusSDR;

namespace {

struct Row {
    int number{0};
    QString prefix, code;
};

QVector<Row> tableRows()
{
    QVector<Row> out;
    QFile file(QStringLiteral(":/dxcc-flags.csv"));
    if (!file.open(QIODevice::ReadOnly)) { return out; }
    for (const QString& line : QString::fromUtf8(file.readAll()).split(u'\n')) {
        const QStringList parts = line.split(u',');
        if (!line.startsWith(u'#') && parts.first().toInt() > 0) { out.append({parts.at(0).toInt(), parts.at(1), parts.at(2)}); }
    }
    return out;
}

QColor at(const QPixmap& flag, double x, double y)
{
    const QImage image = flag.toImage();
    return image.pixelColor(static_cast<int>(x * image.width()), static_cast<int>(y * image.height()));
}

} // namespace

class TestCountryFlags : public QObject {
    Q_OBJECT
private slots:
    void everyFlagOfTheTableHasItsPicture()
    {
        QSet<QString> named;
        for (const Row& row : tableRows()) {
            const QPixmap flag = CountryFlags::flag(row.number, 2);
            QVERIFY2(flag.isNull() == row.code.isEmpty(), qPrintable(row.prefix));
            if (!row.code.isEmpty()) { named.insert(row.code.toLower() + QStringLiteral(".svg")); }
        }
        const QStringList files = QDir(QStringLiteral(":/flags")).entryList();
        QCOMPARE(QSet<QString>(files.cbegin(), files.cend()), named); // And none that is not used.
        QCOMPARE(named.size(), 256);
        QVERIFY(CountryFlags::flag(0, 2).isNull());
        QVERIFY(CountryFlags::flag(28, 2).isNull());  // A deleted country.
        QVERIFY(CountryFlags::flag(167, 2).isNull()); // Market Reef, which has none.
    }

    // They came from outside: drawings, and nothing else.
    void everyPictureIsAPlainDrawing()
    {
        const QSet<QString> elements{"svg", "g", "defs", "path", "circle", "ellipse", "rect", "use", "clipPath",
                                     "linearGradient", "radialGradient", "stop"};
        static const QRegularExpression outside(QStringLiteral("url\\((?!#)|//|data:|script|expression|@import|\\\\"),
                                                QRegularExpression::CaseInsensitiveOption);
        for (const QString& name : QDir(QStringLiteral(":/flags")).entryList()) {
            QFile file(QStringLiteral(":/flags/") + name);
            QVERIFY(file.open(QIODevice::ReadOnly));
            QXmlStreamReader xml(&file);
            while (!xml.atEnd()) {
                const QXmlStreamReader::TokenType token = xml.readNext();
                QVERIFY2(token != QXmlStreamReader::DTD && token != QXmlStreamReader::ProcessingInstruction
                             && token != QXmlStreamReader::EntityReference, qPrintable(name));
                if (token == QXmlStreamReader::Characters) { QVERIFY2(xml.isWhitespace(), qPrintable(name)); }
                if (token != QXmlStreamReader::StartElement) { continue; }
                QVERIFY2(elements.contains(xml.name().toString()), qPrintable(name + u' ' + xml.name().toString()));
                for (const QXmlStreamAttribute& one : xml.attributes()) {
                    const QString what = name + u' ' + one.qualifiedName().toString() + u'=' + one.value().left(60).toString();
                    QVERIFY2(!one.name().startsWith(u"on", Qt::CaseInsensitive), qPrintable(what));
                    QVERIFY2(one.name() != u"href" || one.value().startsWith(u'#'), qPrintable(what));
                    QVERIFY2(!outside.match(one.value().toString()).hasMatch(), qPrintable(what));
                }
            }
            QVERIFY2(!xml.hasError(), qPrintable(name + u' ' + xml.errorString()));
        }
    }

    void drawnSharpWithAnEdgeAndKept()
    {
        const QPixmap flag = CountryFlags::flag(227, 2); // France.
        QCOMPARE(flag.size(), QSize(32, 24));
        QCOMPARE(flag.deviceIndependentSize(), QSizeF(16, 12));
        QCOMPARE(CountryFlags::flag(227, 2).cacheKey(), flag.cacheKey());
        QCOMPARE(CountryFlags::flag(227, 1).size(), QSize(16, 12));
        QCOMPARE(CountryFlags::flag(227, 1.5, 24).size(), QSize(48, 36));
        QVERIFY(at(flag, 0.15, 0.5).blue() > 60 && at(flag, 0.15, 0.5).red() < 30);
        QVERIFY(at(flag, 0.5, 0.5).lightness() > 240);
        QVERIFY(at(flag, 0.85, 0.5).red() > 180 && at(flag, 0.85, 0.5).blue() < 100);
        QVERIFY(at(flag, 0.5, 0).lightness() < 215); // White, but for its edge.
        // Stars, which Qt left out of the picture as it came.
        const QImage states = CountryFlags::flag(291, 2, 48).toImage();
        int white = 0;
        for (int x = 4; x < states.width() / 2; ++x) {
            for (int y = 4; y < states.height() / 2; ++y) { white += states.pixelColor(x, y).lightness() > 200; }
        }
        QVERIFY2(white > 200, qPrintable(QString::number(white)));
    }

    void everyCountryOfTheLogIsInTheTable()
    {
        QSet<int> numbers;
        for (const QString& name : ContactFields::countryNames()) {
            const int number = CountryFlags::numberOf(name);
            QVERIFY2(number > 0, qPrintable(name));
            numbers.insert(number);
        }
        QCOMPARE(numbers.size(), 340);
        QCOMPARE(CountryFlags::numberOf("Scotland"), 279);
        QCOMPARE(CountryFlags::numberOf("Germany, or so"), 0);
        QCOMPARE(CountryFlags::numberOf(QString()), 0);
    }

    void aNameKeepsItsEnd()
    {
        QImage sheet(400, 40, QImage::Format_ARGB32_Premultiplied);
        QPainter p(&sheet);
        const QFontMetrics metrics = p.fontMetrics();
        const int name = metrics.horizontalAdvance("Japan");
        const auto left = [&](int wide, const QString& country = "Japan") {
            return CountryFlags::drawBeside(&p, {10, 0, wide, 20}, country, metrics).left() - 10;
        };
        QCOMPARE(left(name + CountryFlags::kRoom), CountryFlags::kRoom);
        QCOMPARE(left(name + CountryFlags::kRoom - 1), 0); // It fits only without.
        QCOMPARE(left(name), 0);
        QCOMPARE(left(name - 1), CountryFlags::kRoom); // It had no room before either.
        QCOMPARE(left(CountryFlags::kRoom), name > CountryFlags::kRoom ? 0 : left(CountryFlags::kRoom));
        QCOMPARE(left(300, "Market Reef"), 0);

        QWidget table;
        QStyleOptionViewItem cell;
        cell.widget = &table;
        cell.fontMetrics = metrics;
        cell.text = "Japan";
        const int margins = 2 * (table.style()->pixelMetric(QStyle::PM_FocusFrameHMargin, &cell, &table) + 1);
        // In the log every row has its flag. A name without room for both is shortened.
        for (int wide = CountryFlags::kWide + margins; wide <= name + 2 * margins + CountryFlags::kWide + 4; ++wide) {
            cell.rect = {0, 0, wide, 23};
            cell.icon = {};
            CountryFlags::putInCell(&cell);
            QVERIFY2(!cell.icon.isNull(), qPrintable(QString::number(wide)));
        }
        cell.text = "Market Reef";
        cell.icon = {};
        CountryFlags::putInCell(&cell);
        QVERIFY(cell.icon.isNull());
    }

    void aLabelSaysItsNameAlone()
    {
        QLabel label("Japan");
        label.resize(200, 20);
        label.show(); // A hidden one hears of its new size later.
        CountryFlags::putBeside(&label, "Japan");
        QCOMPARE(label.contentsMargins().left(), CountryFlags::kRoom);
        const QAccessibleInterface* const says = QAccessible::queryAccessibleInterface(&label);
        QCOMPARE(says->text(QAccessible::Name), QString("Japan"));
        QCOMPARE(says->childCount(), 0);
        const auto shows = [&label] {
            const QImage image = label.grab().toImage();
            for (int x = 0; x < image.width() * CountryFlags::kWide / label.width(); ++x) {
                for (int y = 0; y < image.height(); ++y) {
                    const QColor dot = image.pixelColor(x, y);
                    if (dot.red() > 150 && dot.blue() < 100 && dot.green() < 60) { return true; }
                }
            }
            return false;
        };
        QVERIFY(shows());
        label.resize(label.fontMetrics().horizontalAdvance("Japan") + 2, 20); // Too narrow for both.
        QCOMPARE(label.contentsMargins().left(), 0);
        QVERIFY(!shows());
        label.resize(200, 20);
        QVERIFY(shows());
        label.setText("Market Reef");
        CountryFlags::putBeside(&label, "Market Reef");
        QCOMPARE(label.contentsMargins().left(), 0);
        QVERIFY(!shows());
    }

    void aFlagAddsNoLineToWrappedWords()
    {
        const QString words = "Japan: worked before";
        QLabel label(words);
        label.setWordWrap(true);
        label.show();
        const int all = label.fontMetrics().horizontalAdvance(words);
        label.resize(all + 2, 40); // One line, but not with the flag.
        CountryFlags::putBeside(&label, "Japan");
        QCOMPARE(label.contentsMargins().left(), 0);
        label.resize(all + CountryFlags::kRoom + 2, 40);
        QCOMPARE(label.contentsMargins().left(), CountryFlags::kRoom);
        label.resize(all - 2, 40); // Two lines either way.
        QCOMPARE(label.contentsMargins().left(), CountryFlags::kRoom);
    }
};

QTEST_MAIN(TestCountryFlags)
#include "tst_country_flags.moc"
