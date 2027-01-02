// =================================================================
// tests/tst_digital_voice_heard_ui.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test.
//
// The digital voice mode heard, on the receiver flag (R-DV-19): a button in the
// empty space before the TX badge that moves nothing, takes a short name or
// gives way when there is no room, and sets the mode as the mode list does. The panel's
// row is in tst_rade_applet and the menu entry in tst_mode_menu_rade.
//
// Modification history (NereusSDR):
//   2027-01-01 - Written by J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QApplication>
#include <QComboBox>
#include <QFontInfo>
#include <QFontMetrics>
#include <QLabel>
#include <QPushButton>

#include "core/AppSettings.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/widgets/VfoWidget.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;

namespace {

const QStringList kNames{QStringLiteral("RADE V1"), QStringLiteral("RADE V2"), QStringLiteral("NORA V1"),
                         QStringLiteral("NORA V2"), QStringLiteral("PACE V1"), QStringLiteral("MONDRIAN")};

const QStringList kShortNames{QStringLiteral("RADE1"), QStringLiteral("RADE2"), QStringLiteral("NORA1"),
                              QStringLiteral("NORA2"), QStringLiteral("PACE"), QStringLiteral("MOND")};

QSet<int> modesBelow(int count)
{
    QSet<int> modes;
    for (int mode = 0; mode < count; ++mode) { modes.insert(mode); }
    return modes;
}

struct Flag {
    RadioModel radio{RadioModel::Role::Remote};
    SliceModel* slice{nullptr};
    QWidget host;
    VfoWidget* flag{nullptr};
    QPushButton* heard{nullptr};

    explicit Flag(DSPMode mode = DSPMode::USB, int modes = kDspModeCount)
    {
        radio.setStationConnectionState(ConnectionState::Connected);
        radio.setStationRadeV2Enabled(true);
        radio.setStationRadeAutoEnabled(true);
        radio.setStationModes(modesBelow(modes));
        radio.setStationHearsDigitalVoice(true);
        radio.addSliceWithStationId(0);
        slice = radio.activeSlice();
        slice->setDspMode(mode);
        host.resize(600, 500);
        flag = new VfoWidget(&host);
        flag->setSliceIndex(0);
        flag->setRadioModel(&radio);
        flag->setSlice(slice);
        flag->setMode(mode);
        flag->setFilter(100, 2800);
        QObject::connect(slice, &SliceModel::dspModeChanged, flag, &VfoWidget::setMode);
        QObject::connect(flag, &VfoWidget::modeChanged, slice, [s = slice](DSPMode m) { s->setDspMode(m); });
        heard = flag->findChild<QPushButton*>(QStringLiteral("VfoHeardVoice"));
        host.show();
        flag->show();
        settle();
    }

    void settle() const
    {
        flag->adjustSize();
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }

    // Everything on the flag but the button.
    QList<QWidget*> others() const
    {
        QList<QWidget*> out;
        for (QWidget* w : flag->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
            if (w != heard && !w->isWindow() && w->isVisible()) { out.append(w); }
        }
        return out;
    }
    QList<QRect> places() const
    {
        QList<QRect> out{QRect(QPoint(), flag->size())};
        for (const QWidget* w : others()) { out.append(w->geometry()); }
        return out;
    }
    bool overlaps() const
    {
        const QList<QWidget*> all = others();
        return std::any_of(all.cbegin(), all.cend(),
                           [this](const QWidget* w) { return w->geometry().intersects(heard->geometry()); });
    }
};

} // namespace

class TestDigitalVoiceHeardUi : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        AppSettings::instance().clear();
        WorkspacePreview::installLiveTheming(*qobject_cast<QApplication*>(QCoreApplication::instance()));
    }
    void cleanup() { AppSettings::instance().clear(); }

    void nothingElseMoves_data()
    {
        QTest::addColumn<QString>("antenna");
        QTest::addColumn<bool>("bypass");
        QTest::addColumn<bool>("tag");
        QTest::addColumn<int>("stretch");
        // The longest names a radio has (SkuUiProfile), BYPS beside them, and a
        // tag as wide as SPLIT after the TX badge.
        for (const int stretch : {100, 150}) {
            for (const char* antenna : {"ANT1", "XVTR"}) {
                for (const bool bypass : {false, true}) {
                    for (const bool tag : {false, true}) {
                        QTest::addRow("%s bypass %d tag %d font %d%%", antenna, bypass, tag, stretch)
                            << QString::fromLatin1(antenna) << bypass << tag << stretch;
                    }
                }
            }
        }
    }
    void nothingElseMoves()
    {
        QFETCH(QString, antenna);
        QFETCH(bool, bypass);
        QFETCH(bool, tag);
        QFETCH(int, stretch);
        Flag f;
        QFont font = f.flag->font();
        font.setStretch(stretch);
        f.flag->setFont(font);
        f.flag->setRxAntenna(antenna);
        f.flag->findChild<QPushButton*>(QStringLiteral("m_rxBypassBtn"))->setVisible(bypass);
        for (QLabel* label : f.flag->findChildren<QLabel*>()) {
            if (label->text() == QStringLiteral("SPLIT")) { label->setVisible(tag); }
        }
        f.settle();
        QVERIFY(!f.heard->isVisible());
        const QList<QRect> before = f.places();
        QHash<QString, QString> modeShownAs;
        for (const QString& name : kNames) {
            for (const char* state : {"on", "ended"}) {
                f.slice->setDigitalVoiceHeard(name + QLatin1Char('|') + QLatin1String(state));
                f.settle();
                QCOMPARE(f.places(), before);
                if (!f.heard->isVisible()) {
                    QVERIFY2(tag || bypass || stretch > 100, "the plain flag has room for every name");
                    continue;
                }
                QVERIFY(!f.overlaps());
                QVERIFY(f.flag->rect().contains(f.heard->geometry()));
                const QString text = f.heard->text();
                QVERIFY(f.heard->fontMetrics().horizontalAdvance(text) <= f.heard->width() - 2);
                // What is shown stands for this mode and no other.
                QCOMPARE(modeShownAs.value(text, name), name);
                modeShownAs.insert(text, name);
                if (text != name) {
                    QCOMPARE(text, kShortNames.at(kNames.indexOf(name)));
                    QVERIFY(f.heard->toolTip().contains(name));
                    QVERIFY(tag || bypass || stretch > 100);
                }
            }
        }
        f.slice->setDigitalVoiceHeard({});
        f.settle();
        QVERIFY(!f.heard->isVisible());
        QCOMPARE(f.places(), before);
    }

    // BYPS is always there on a 100D, 200D or Orion MkII.
    void besideBypassEveryShortNameShows_data()
    {
        QTest::addColumn<QString>("antenna");
        QTest::newRow("ANT1") << QStringLiteral("ANT1");
        QTest::newRow("XVTR") << QStringLiteral("XVTR");
    }
    void besideBypassEveryShortNameShows()
    {
        QFETCH(QString, antenna);
        Flag f;
        // The Mac's widths, where the row was measured, on any computer: NORA2
        // in bold 11 px text is 41 px there, and a wider font is narrowed.
        constexpr int kMeasured = 41;
        QFont font = f.flag->font();
        QFont bold = font;
        bold.setBold(true);
        bold.setPixelSize(11);
        const int here = QFontMetrics(bold).horizontalAdvance(QStringLiteral("NORA2"));
        font.setStretch(std::min(100, 100 * kMeasured / here));
        f.flag->setFont(font);
        f.flag->setRxAntenna(antenna);
        f.flag->findChild<QPushButton*>(QStringLiteral("m_rxBypassBtn"))->show();
        f.settle();
        const QList<QRect> before = f.places();
        QStringList shown;
        QSet<int> narrow;
        for (const QString& name : kNames) {
            f.slice->setDigitalVoiceHeard(name + QStringLiteral("|on"));
            f.settle();
            QVERIFY2(f.heard->isVisible(), qPrintable(name));
            shown.append(f.heard->text());
            // The look's smallest text is 11 px; the letters are narrower.
            QCOMPARE(QFontInfo(f.heard->font()).pixelSize(), 11);
            QVERIFY(f.heard->font().bold());
            narrow.insert(f.heard->font().stretch());
            QVERIFY(f.heard->fontMetrics().horizontalAdvance(f.heard->text()) <= f.heard->width() - 4);
            QVERIFY(f.heard->toolTip().contains(name));
            QVERIFY(!f.overlaps());
            QCOMPARE(f.places(), before);
        }
        QCOMPARE(shown, kShortNames);
        QCOMPARE(QSet<QString>(shown.cbegin(), shown.cend()).size(), kNames.size());
        QCOMPARE(narrow.size(), 1);
        // With room again, the whole name in its own letters.
        f.flag->findChild<QPushButton*>(QStringLiteral("m_rxBypassBtn"))->hide();
        f.settle();
        QCOMPARE(f.heard->text(), kNames.constLast());
        const int letters = f.heard->font().stretch();
        QVERIFY(letters == 0 || letters == f.flag->font().stretch());  // 0: as the row
    }

    void aClickIsAChoiceFromTheList()
    {
        // The same mode, chosen from the flag's list on another slice.
        Flag listed;
        for (QComboBox* combo : listed.flag->findChildren<QComboBox*>()) {
            const int row = combo->findText(QStringLiteral("NORA V2 (USB)"));
            if (row >= 0) { combo->setCurrentIndex(row); }
        }
        QCOMPARE(listed.slice->dspMode(), DSPMode::NORA2);

        Flag f;
        const double dial = f.slice->frequency();
        f.slice->setDigitalVoiceHeard(QStringLiteral("NORA V2|on"));
        QCOMPARE(f.heard->text(), QStringLiteral("NORA V2"));
        QCOMPARE(f.heard->accessibleName(), QStringLiteral("NORA V2"));
        QCOMPARE(f.heard->toolTip(), QStringLiteral("Heard here. Click to switch this receiver to NORA V2."));
        QTest::mouseClick(f.heard, Qt::LeftButton);
        QCOMPARE(f.slice->dspMode(), DSPMode::NORA2);
        QCOMPARE(f.slice->frequency(), dial);
        QCOMPARE(f.slice->filterLow(), listed.slice->filterLow());
        QCOMPARE(f.slice->filterHigh(), listed.slice->filterHigh());
        QVERIFY(!f.heard->isVisible());

        // From the keyboard, in gray after the signal ended.
        f.slice->setDigitalVoiceHeard(QStringLiteral("MONDRIAN|ended"));
        QVERIFY(f.heard->isVisible() && f.heard->isEnabled());
        QVERIFY(f.heard->styleSheet().contains(QStringLiteral("#7e7e85")));
        f.heard->setFocus(Qt::TabFocusReason);
        QTest::keyClick(f.heard, Qt::Key_Space);
        QCOMPARE(f.slice->dspMode(), DSPMode::MONDRIAN);
    }

    void theLowerSidebandKeepsItsSideband()
    {
        Flag f(DSPMode::LSB);
        f.slice->setDigitalVoiceHeard(QStringLiteral("PACE V1|on"));
        QVERIFY(f.heard->isVisible() && !f.heard->isEnabled());
        QCOMPARE(f.heard->toolTip(), QStringLiteral("NereusSDR receives PACE V1 on USB only."));
        f.slice->setDigitalVoiceHeard(QStringLiteral("RADE V2|on"));
        QVERIFY(f.heard->isEnabled());
        f.heard->click();
        QCOMPARE(f.slice->dspMode(), DSPMode::RADE2_L);
    }

    void aModeThatCannotBeChosenIsGrayAndSaysWhy()
    {
        Flag f(DSPMode::USB, 16);   // an older list of modes: RADE only
        const QString gray = QStringLiteral("#7e7e85");
        f.slice->setDigitalVoiceHeard(QStringLiteral("NORA V1|on"));
        QVERIFY(f.heard->isVisible() && !f.heard->isEnabled());
        QVERIFY(f.heard->styleSheet().contains(gray));
        QCOMPARE(f.heard->toolTip(), QStringLiteral("NereusSDR does not have NORA V1."));
        f.slice->setDigitalVoiceHeard(QStringLiteral("NORA V2|on"));
        QVERIFY(!f.heard->isEnabled());
        QCOMPARE(f.heard->toolTip(), QStringLiteral("Update the Core to use NORA V2."));
        f.slice->setDigitalVoiceHeard(QStringLiteral("RADE V1|on"));
        QVERIFY(f.heard->isEnabled());
        // Another operator's slice, as the mode list is held for it.
        VfoWidget::SliceAccess access;
        access.state = VfoWidget::SliceAccess::State::Listening;
        access.heldReason = QStringLiteral("Another device controls this slice.");
        f.flag->setSliceAccess(access);
        QVERIFY(f.heard->isVisible() && !f.heard->isEnabled());
        QCOMPARE(f.heard->toolTip(), access.heldReason);
        f.heard->click();
        QCOMPARE(f.slice->dspMode(), DSPMode::USB);
    }

    void theWorkspaceLookLeavesItsColors()
    {
        Flag f;
        const auto fill = [&f] { return f.heard->grab().toImage().pixelColor(4, f.heard->height() / 2).name(); };
        f.slice->setDigitalVoiceHeard(QStringLiteral("NORA V2|on"));
        QCOMPARE(fill(), QStringLiteral("#221b38"));
        f.slice->setDigitalVoiceHeard(QStringLiteral("NORA V2|ended"));
        QCOMPARE(fill(), QStringLiteral("#111114"));
        f.slice->setDigitalVoiceHeard(QStringLiteral("NORA V1|on"));
        QCOMPARE(fill(), QStringLiteral("#111114"));
    }

    void itShowsOnlyWhenThereIsSomethingToSay()
    {
        Flag f(DSPMode::NORA2);
        f.slice->setDigitalVoiceHeard(QStringLiteral("NORA V2|ended"));
        QVERIFY(!f.heard->isVisible());
        f.slice->setDigitalVoiceHeard(QStringLiteral("MONDRIAN|on"));
        QVERIFY(f.heard->isVisible());
        f.radio.setShowDigitalVoiceHeard(false);
        QVERIFY(!f.heard->isVisible());
        f.radio.setShowDigitalVoiceHeard(true);
        QVERIFY(f.heard->isVisible());
        // The Core went away: the last value is not news any more.
        f.radio.setStationHearsDigitalVoice(false);
        QVERIFY(!f.heard->isVisible());
    }

    void aFoldedFlagShowsItOnUnfold()
    {
        Flag f;
        f.slice->setDigitalVoiceHeard(QStringLiteral("NORA V2|on"));
        f.flag->setCollapsed(true);
        QVERIFY(!f.heard->isVisible());
        f.slice->setDigitalVoiceHeard(QStringLiteral("PACE V1|on"));
        QVERIFY(!f.heard->isVisible());
        f.flag->setCollapsed(false);
        f.settle();
        QVERIFY(f.heard->isVisible());
        QCOMPARE(f.heard->text(), QStringLiteral("PACE V1"));
        QVERIFY(!f.overlaps());
        f.flag->setCollapsed(true);
        f.slice->setDigitalVoiceHeard({});
        f.flag->setCollapsed(false);
        f.settle();
        QVERIFY(!f.heard->isVisible());
    }
};

QTEST_MAIN(TestDigitalVoiceHeardUi)
#include "tst_digital_voice_heard_ui.moc"
