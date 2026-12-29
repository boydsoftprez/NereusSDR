// =================================================================
// tests/tst_vfo_flag_digit_wheel.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test infrastructure.
//
// "Wheel over a digit tunes that digit" (Setup > General > Options, off by
// default): off, the wheel over the flag's frequency tunes by the step as
// before; on, it moves the digit under the pointer, which is lit, and a turn
// keeps its digit while the pointer stays put although the flag slides.
//
// Modification history (NereusSDR):
//   2026-12-25 - Written by J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code. The feature is Joe Torrey's (WD5Y) idea.
// =================================================================
#include <QtTest/QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QLabel>
#include <QMouseEvent>
#include <QSignalSpy>
#include <QWheelEvent>

#include "core/AppSettings.h"
#include "core/ConnectionState.h"
#include "core/settings/SettingsScope.h"
#include "gui/SpectrumWidget.h"
#include "gui/setup/GeneralOptionsPage.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/widgets/VfoWidget.h"

using namespace NereusSDR;

namespace {

constexpr double kHz = 14225000.0;
constexpr int    kStepHz = 100;

struct Pan {
    SpectrumWidget sw;
    VfoWidget* flag{nullptr};
    explicit Pan(double hz = kHz)
    {
        sw.resize(800, 400);
        sw.setFrequencyRange(hz, 80000.0);
        sw.setConnectionState(ConnectionState::Connected);
        sw.setStepSize(kStepHz);
        flag = sw.addVfoWidget(1);
        flag->setFrequency(hz);
        flag->setStepHz(kStepHz);
        sw.show();
        sw.updateVfoPositions();
        QCoreApplication::processEvents();
        // A test run without the system's fonts draws every character as a
        // wide box. Small enough, they all still fit beside blank space.
        if (!drawsDigits()) {
            QWidget* label = flag->childAt(flag->digitBoxForTest(0).center());
            label->setStyleSheet(label->styleSheet() + QStringLiteral("font-size: 14px;"));
            QCoreApplication::processEvents();
        }
    }
    static bool drawsDigits()
    {
        const auto drawn = [](const QString& digit) {
            QLabel label(digit);
            label.resize(40, 40);
            return label.grab().toImage();
        };
        return drawn(QStringLiteral("8")) != drawn(QStringLiteral("1"));
    }
    QPoint digit(int place) const { return flag->digitBoxForTest(place).center(); }
};

// Qt passes a real wheel event up from a child that ignores it, but not one
// a test makes, so this passes it up.
void wheelOn(QWidget* target, QPointF local, QPointF global, int notches)
{
    while (target) {
        QWheelEvent event(local, global, QPoint(), QPoint(0, 120 * notches), Qt::NoButton, Qt::NoModifier,
                          Qt::NoScrollPhase, false);
        QApplication::sendEvent(target, &event);
        if (event.isAccepted() || target->isWindow()) { return; }
        local += target->pos();
        target = target->parentWidget();
    }
}

// One notch over the flag at `at`, through the child there, as the app sends it.
void wheel(VfoWidget* flag, QPoint at, int notches)
{
    QWidget* target = flag->childAt(at);
    if (!target) { target = flag; }
    wheelOn(target, target->mapFrom(flag, at), flag->mapToGlobal(at), notches);
}

void hover(VfoWidget* flag, QPoint at)
{
    QWidget* target = flag->childAt(at);
    if (!target) { target = flag; }
    QMouseEvent move(QEvent::MouseMove, QPointF(target->mapFrom(flag, at)), QPointF(flag->mapToGlobal(at)),
                     Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(target, &move);
}

} // namespace

class TestVfoFlagDigitWheel : public QObject {
    Q_OBJECT
private slots:
    void init()
    {
        AppSettings::instance().remove(QLatin1String(VfoWidget::kWheelTunesDigitsKey));
        AppSettings::instance().remove(VfoWidget::collapsedSettingsKey(1));
    }

    void off_by_default_and_the_wheel_is_the_step()
    {
        QVERIFY(!VfoWidget::wheelTunesDigits());
        Pan p;
        hover(p.flag, p.digit(6));
        QCOMPARE(p.flag->litDigitPlaceForTest(), -1);
        wheel(p.flag, p.digit(6), 1);
        QCOMPARE(p.flag->frequency(), kHz + kStepHz);
        QCOMPARE(p.flag->litDigitPlaceForTest(), -1);
        QCOMPARE(classifySettingsKey(QString::fromLatin1(VfoWidget::kWheelTunesDigitsKey)),
                 SettingsScope::OperatorLocal);
    }

    void each_digit_moves_its_own_place_data()
    {
        QTest::addColumn<int>("place");
        QTest::addColumn<double>("unit");
        double unit = 1.0;
        for (int place = 0; place < 8; ++place, unit *= 10.0) {
            QTest::addRow("place %d", place) << place << unit;
        }
    }
    void each_digit_moves_its_own_place()
    {
        QFETCH(int, place);
        QFETCH(double, unit);
        VfoWidget::setWheelTunesDigits(true);
        Pan p;
        QVERIFY(!p.flag->digitBoxForTest(place).isEmpty());
        QSignalSpy tuned(p.flag, &VfoWidget::frequencyChanged);
        hover(p.flag, p.digit(place));
        QCOMPARE(p.flag->litDigitPlaceForTest(), place);
        wheel(p.flag, p.digit(place), 1);
        QCOMPARE(p.flag->frequency(), kHz + unit);
        wheel(p.flag, p.digit(place), -1);
        QCOMPARE(p.flag->frequency(), kHz);
        QCOMPARE(tuned.count(), 2);
    }

    void points_take_the_nearer_digit_and_blank_space_the_step()
    {
        VfoWidget::setWheelTunesDigits(true);
        Pan p;
        // Between the MHz and kHz digits: left half 1 MHz, right half 100 kHz.
        const QRect mhz = p.flag->digitBoxForTest(6);
        const QRect khz = p.flag->digitBoxForTest(5);
        QVERIFY(khz.left() - mhz.right() > 4);
        wheel(p.flag, QPoint(mhz.right() + 2, mhz.center().y()), 1);
        QCOMPARE(p.flag->frequency(), kHz + 1000000.0);
        p.flag->setFrequency(kHz);
        wheel(p.flag, QPoint(khz.left() - 2, mhz.center().y()), 1);
        QCOMPARE(p.flag->frequency(), kHz + 100000.0);
        // Right of the last digit is still the last digit.
        p.flag->setFrequency(kHz);
        const QRect last = p.flag->digitBoxForTest(0);
        wheel(p.flag, QPoint(last.right() + 3, last.center().y()), 1);
        QCOMPARE(p.flag->frequency(), kHz + 1.0);
        // Left of the first digit, and below the frequency: the step.
        p.flag->setFrequency(kHz);
        const QPoint blank(p.flag->digitBoxForTest(7).left() - 6, last.center().y());
        hover(p.flag, blank);
        QCOMPARE(p.flag->litDigitPlaceForTest(), -1);
        wheel(p.flag, blank, 1);
        QCOMPARE(p.flag->frequency(), kHz + kStepHz);
        wheel(p.flag, QPoint(p.flag->width() / 2, p.flag->height() - 2), 1);
        QCOMPARE(p.flag->frequency(), kHz + 2 * kStepHz);
    }

    void carries_and_stops_at_the_limits()
    {
        VfoWidget::setWheelTunesDigits(true);
        {
            Pan p(14999000.0);
            wheel(p.flag, p.digit(3), 1);
            QCOMPARE(p.flag->frequency(), 15000000.0);
            wheel(p.flag, p.digit(3), -1);
            QCOMPARE(p.flag->frequency(), 14999000.0);
        }
        {
            // 9.999.999 up a hertz grows a digit; the place under the
            // pointer keeps its spot.
            Pan p(9999999.0);
            const QRect before = p.flag->digitBoxForTest(0);
            wheel(p.flag, p.digit(0), 1);
            QCOMPARE(p.flag->frequency(), 10000000.0);
            QCOMPARE(p.flag->digitBoxForTest(0), before);
        }
        {
            // A step past the highest or lowest frequency does nothing: it
            // used to land on the limit, far from the digit being turned.
            Pan p(54000000.0);
            wheel(p.flag, p.digit(7), 1);
            QCOMPARE(p.flag->frequency(), 54000000.0);
        }
        {
            Pan p(700000.0);
            wheel(p.flag, p.digit(6), -1);
            QCOMPARE(p.flag->frequency(), 700000.0);
        }
    }

    void a_turn_keeps_its_digit_while_the_pointer_stays()
    {
        VfoWidget::setWheelTunesDigits(true);
        Pan p;
        const QPoint at = p.digit(4);
        const QPointF pointer = p.flag->mapToGlobal(at);
        wheel(p.flag, at, 1);
        QCOMPARE(p.flag->frequency(), kHz + 10000.0);
        // The flag has slid: the same spot on the screen is now another
        // part of it.
        const QPoint slid = p.digit(1);
        QWidget* label = p.flag->childAt(slid);
        QVERIFY(label);
        wheelOn(label, label->mapFrom(p.flag, slid), pointer, 1);
        QCOMPARE(p.flag->frequency(), kHz + 20000.0);
        // It has slid away altogether: the pan gets the notch.
        wheelOn(&p.sw, QPointF(20, 200), pointer, 1);
        QCOMPARE(p.flag->frequency(), kHz + 30000.0);
        QCOMPARE(p.flag->litDigitPlaceForTest(), 4);
        // The pointer moves: the digit under it, by its own place.
        hover(p.flag, p.digit(2));
        QCOMPARE(p.flag->litDigitPlaceForTest(), 2);
        wheel(p.flag, p.digit(2), -1);
        QCOMPARE(p.flag->frequency(), kHz + 29900.0);
    }

    void locked_or_listened_does_nothing()
    {
        VfoWidget::setWheelTunesDigits(true);
        Pan p;
        p.flag->setLocked(true);
        hover(p.flag, p.digit(5));
        wheel(p.flag, p.digit(5), 1);
        QCOMPARE(p.flag->frequency(), kHz);
        QCOMPARE(p.flag->litDigitPlaceForTest(), -1);
        p.flag->setLocked(false);
        VfoWidget::SliceAccess access;
        access.state = VfoWidget::SliceAccess::State::Listening;
        p.flag->setSliceAccess(access);
        wheel(p.flag, p.digit(5), 1);
        QCOMPARE(p.flag->frequency(), kHz);
        QCOMPARE(p.flag->litDigitPlaceForTest(), -1);
    }

    void double_click_still_types()
    {
        VfoWidget::setWheelTunesDigits(true);
        Pan p;
        const QPoint at = p.digit(3);
        QWidget* label = p.flag->childAt(at);
        QMouseEvent click(QEvent::MouseButtonDblClick, QPointF(label->mapFrom(p.flag, at)),
                          QPointF(p.flag->mapToGlobal(at)), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(label, &click);
        QVERIFY(p.flag->frequencyEditOpen());
    }

    void the_setup_switch_applies_at_once()
    {
        Pan p;
        GeneralOptionsPage page(nullptr);
        auto* box = page.findChild<QCheckBox*>(QStringLiteral("chkWheelTunesDigit"));
        QVERIFY(box);
        QVERIFY(!box->isChecked());
        box->setChecked(true);
        QCOMPARE(AppSettings::instance().value(QLatin1String(VfoWidget::kWheelTunesDigitsKey)).toString(),
                 QStringLiteral("True"));
        hover(p.flag, p.digit(3));
        QCOMPARE(p.flag->litDigitPlaceForTest(), 3);
        box->setChecked(false);
        QCOMPARE(p.flag->litDigitPlaceForTest(), -1);
        wheel(p.flag, p.digit(3), 1);
        QCOMPARE(p.flag->frequency(), kHz + kStepHz);
    }

    // The lit box sits behind its own digit: change that digit alone, and
    // only the inside of its box is drawn differently.
    void the_box_holds_the_digit()
    {
        if (!Pan::drawsDigits()) { QSKIP("No fonts here, so every digit looks the same"); }
        constexpr double kEights = 18888888.0;
        VfoWidget::setWheelTunesDigits(true);
        Pan p(kEights);
        const auto drawn = [&] {
            QLabel* label = qobject_cast<QLabel*>(p.flag->childAt(p.digit(3)));
            return label ? label->grab().toImage() : QImage();
        };
        const QImage eights = drawn();
        QVERIFY(!eights.isNull());
        const qreal scale = eights.devicePixelRatio();
        const int labelLeft = p.flag->childAt(p.digit(3))->mapTo(p.flag, QPoint(0, 0)).x();
        double unit = 1.0;
        for (int place = 0; place < 7; ++place, unit *= 10.0) {
            const QRect box = p.flag->digitBoxForTest(place).translated(-labelLeft, 0);
            p.flag->setFrequency(kEights - 7.0 * unit);   // that 8 becomes a 1
            const QImage one = drawn();
            QCOMPARE(one.size(), eights.size());
            int first = -1;
            int last = -1;
            for (int x = 0; x < one.width(); ++x) {
                for (int y = 0; y < one.height(); ++y) {
                    if (one.pixel(x, y) == eights.pixel(x, y)) { continue; }
                    if (first < 0) { first = x; }
                    last = x;
                    break;
                }
            }
            QVERIFY2(first >= 0 && first >= (box.left() - 1) * scale && last <= (box.right() + 2) * scale,
                     qPrintable(QStringLiteral("place %1: drawn %2..%3, box %4..%5")
                                    .arg(place).arg(first).arg(last).arg(box.left()).arg(box.right())));
            p.flag->setFrequency(kEights);
        }
    }

    // Pictures for the eye, only when asked: NEREUS_CAPTURE_DIR.
    void capture()
    {
        const QString dir = qEnvironmentVariable("NEREUS_CAPTURE_DIR");
        if (dir.isEmpty()) { QSKIP("NEREUS_CAPTURE_DIR is not set"); }
        WorkspacePreview::setEnabledForTest(true);
        VfoWidget::setWheelTunesDigits(true);
        Pan p;
        WorkspacePreview::themeSubtree(p.flag);
        QCoreApplication::processEvents();
        const auto shot = [&](const QString& name) {
            QVERIFY(p.sw.grab(p.flag->geometry().adjusted(-10, 0, 30, 4)).save(dir + QLatin1Char('/') + name));
        };
        shot(QStringLiteral("digit-wheel-not-over.png"));
        hover(p.flag, p.digit(3));
        shot(QStringLiteral("digit-wheel-1khz-lit.png"));
        hover(p.flag, p.digit(7));
        shot(QStringLiteral("digit-wheel-10mhz-lit.png"));
        VfoWidget::setWheelTunesDigits(false);
        hover(p.flag, p.digit(3));
        shot(QStringLiteral("digit-wheel-off.png"));
    }
};

QTEST_MAIN(TestVfoFlagDigitWheel)
#include "tst_vfo_flag_digit_wheel.moc"
