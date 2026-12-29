// no-port-check: NereusSDR-original test for JJ's speaker volume fill, the
// visible zoom track, the plot backgrounds that follow their container and
// two reference details of the workspace preview (src/gui/styles/
// WorkspaceComponents componentize(), WorkspacePreview::dataBackground(),
// ParametricEqWidget, AmpViewChart, SpectrumOverlayPanel and the visual
// tool's LongpathLook::themed()).
//
// Covers, with the switch on: the PC and RADIO speaker volume sliders keep a
// filled side up to the handle (D24) and every other slider stays unfilled
// (D5); the zoom bar's track is the dark inset with a grey rim all round,
// 8 px overall, with a 16 px handle (D27); the TX CFC / TX EQ plot and the amp
// view chart take their container's background (D22); the Longpath
// reference column keeps Longpath's own spin arrows; the overlay's step
// attenuator check box shows the decided checked indicator at its size.
// With the switch off, today's sheets and colours exactly. JJ's D29: every
// track, read from the rendered pixels, is the dark button fill inside a
// 1 px text-inactive rim, the same on all four sides; disabled, the inset
// inside a border-muted rim; the zoom track keeps its dark inset with the
// D29 rim; a filled speaker slider's unfilled part is the D29 track.
//
// Modification history (NereusSDR):
//   2026-10-09 - Written for the speaker volume fill, the zoom track and
//                 the plot backgrounds. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-09 - The RADIO fill and the Audio Setup reason lines take the
//                 workspace amber (JJ's choice A).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-09 - The zoom track test follows JJ's D27: the dark track with
//                 the grey rim, 8 px overall, the handle 16 px.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-10 - JJ's D29: the slider track read from its pixels (normal,
//                 disabled, the zoom track, a filled speaker slider); the
//                 unfilled and zoom cases take the D29 rim and fill.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-10 - The filled PC and RADIO sliders' unfilled part read at
//                 1x and 2x, enabled and disabled.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-11 - The Core speaker card's volume slider is marked as a
//                 filled speaker slider.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

#include <QtTest/QtTest>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QFile>
#include <QHash>
#include <QImage>
#include <QLabel>
#include <QLayout>
#include <QSlider>
#include <QStyle>
#include <QStyleOptionButton>
#include <QStyleOptionSlider>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <utility>

#include "gui/AmpViewChart.h"
#include "gui/ComboStyle.h"
#include "gui/SpinBoxStyle.h"
#include "gui/SpectrumOverlayPanel.h"
#include "gui/StyleConstants.h"
#include "gui/setup/CoreSpeakerCard.h"
#include "gui/styles/AppTheme.h"
#include "gui/styles/WorkspacePalette.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/widgets/MasterOutputWidget.h"
#include "gui/widgets/ParametricEqWidget.h"
#include "gui/widgets/VfoStyles.h"
#include "models/RadioModel.h"
#include "visual/LongpathControlStyles.h"

using namespace NereusSDR;

namespace {

// The zoom bar's sheet under the pans (MainWindow, "Zoom slider bar below
// spectrum"), as the program sets it.
const char* const kZoomBarSheet =
    "QSlider { background: #0a0a14; }"
    "QSlider::groove:horizontal { background: #1a2a3a; height: 6px; border-radius: 3px; }"
    "QSlider::handle:horizontal { background: #00b4d8; width: 14px; margin: -4px 0; border-radius: 7px; }";

// A Setup page's threshold slider sheet (DspSetupPages kSlider), as the
// page sets it.
const char* const kThresholdSheet =
    "QSlider::groove:horizontal { background: #1a2a3a; height: 4px; border-radius: 2px; }"
    "QSlider::handle:horizontal { background: #00b4d8; width: 12px; height: 12px; "
    "border-radius: 6px; margin: -4px 0; }";

// The Audio Setup reason lines (AudioOutputsPage kReason), as the page
// sets them.
const char* const kReasonSheet = "QLabel { color: #e0a030; font-size: 11px; }";

class ProbeSlider : public QSlider
{
public:
    using QSlider::QSlider;
    QRect handleRect()
    {
        QStyleOptionSlider o;
        initStyleOption(&o);
        return style()->subControlRect(QStyle::CC_Slider, &o, QStyle::SC_SliderHandle, this);
    }
    QRect grooveRect()
    {
        QStyleOptionSlider o;
        initStyleOption(&o);
        return style()->subControlRect(QStyle::CC_Slider, &o, QStyle::SC_SliderGroove, this);
    }
};

// The brightest gray in a picture of words, whatever the font smooths them to:
// small Windows fonts never reach the words' exact color.
int brightest(const QImage& img)
{
    int most = 0;
    for (int y = 0; y < img.height(); ++y) {
        for (int x = 0; x < img.width(); ++x) { most = std::max(most, qGray(img.pixel(x, y))); }
    }
    return most;
}

QColor role(const char* r)
{
    return Workspace::WorkspacePalette::glassAndDepth().color(QString::fromLatin1(r));
}

double luminance(const QColor& c)
{
    const auto lin = [](double v) {
        return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
}

double contrast(const QColor& a, const QColor& b)
{
    const double la = luminance(a);
    const double lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

// The most common colour inside `r` of `img`.
QColor commonColour(const QImage& img, const QRect& r)
{
    QHash<QRgb, int> counts;
    for (int y = r.top(); y <= r.bottom(); ++y) {
        for (int x = r.left(); x <= r.right(); ++x) {
            ++counts[img.pixel(x, y) | 0xff000000u];
        }
    }
    QRgb best = 0;
    int most = -1;
    for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
        if (it.value() > most) {
            most = it.value();
            best = it.key();
        }
    }
    return QColor::fromRgb(best);
}

class WorkspaceApp
{
public:
    WorkspaceApp()
        : m_app(qobject_cast<QApplication*>(QCoreApplication::instance()))
        , m_palette(m_app->palette())
        , m_sheet(m_app->styleSheet())
    {
        WorkspacePreview::setEnabledForTest(true);
        applyWorkspacePalette(*m_app);
    }
    ~WorkspaceApp()
    {
        m_app->setStyleSheet(m_sheet);
        m_app->setPalette(m_palette);
        WorkspacePreview::setEnabledForTest(false);
    }
    WorkspaceApp(const WorkspaceApp&) = delete;
    WorkspaceApp& operator=(const WorkspaceApp&) = delete;

private:
    QApplication* m_app;
    QPalette m_palette;
    QString m_sheet;
};

// A speaker-sized slider (100 x 16, as the title bar sets it) at 60 %.
ProbeSlider* speakerSlider(QWidget& host, const char* sheet, bool filled)
{
    auto* s = new ProbeSlider(Qt::Horizontal, &host);
    if (filled) {
        s->setProperty(WorkspacePreview::kFilledSliderProperty, true);
    }
    s->setRange(0, 100);
    s->setValue(60);
    s->setFixedSize(100, 16);
    s->setStyleSheet(QLatin1String(sheet));
    return s;
}

// The colour of the groove halfway between its left end and the handle.
QColor leftOfHandle(ProbeSlider* s)
{
    const QRect hr = s->handleRect();
    const QImage img = s->grab().toImage();
    return img.pixelColor(hr.left() / 2, hr.center().y());
}

// The slider as its window draws it (the host's background around it).
QImage drawnSlider(QWidget& host, QSlider* s)
{
    return host.grab().toImage().copy(s->geometry());
}

// The rows of column `x` that are not the surround (row 0).
QVector<QColor> trackColumn(const QImage& img, int x)
{
    const QColor bar = img.pixelColor(x, 0);
    int top = -1;
    int bottom = -1;
    for (int y = 0; y < img.height(); ++y) {
        if (img.pixelColor(x, y) != bar) {
            if (top < 0) {
                top = y;
            }
            bottom = y;
        }
    }
    QVector<QColor> out;
    for (int y = top; top >= 0 && y <= bottom; ++y) {
        out << img.pixelColor(x, y);
    }
    return out;
}

QString names(const QVector<QColor>& cs)
{
    QStringList out;
    for (const QColor& c : cs) {
        out << c.name();
    }
    return out.join(QLatin1Char(' '));
}

// D29: `rows` rows, the first and last `rim`, the ones between `fill`.
bool isTrack(const QVector<QColor>& col, int rows, const QColor& rim, const QColor& fill)
{
    if (col.size() != rows || col.front() != rim || col.back() != rim) {
        return false;
    }
    for (int i = 1; i + 1 < col.size(); ++i) {
        if (col.at(i) != fill) {
            return false;
        }
    }
    return true;
}

// A horizontal slider, 160 x 16 at 60 %, in `host`.
ProbeSlider* trackSlider(QWidget& host, const char* sheet)
{
    auto* s = new ProbeSlider(Qt::Horizontal, &host);
    s->setRange(0, 100);
    s->setValue(60);
    s->setGeometry(10, 10, 160, 16);
    if (sheet != nullptr) {
        s->setStyleSheet(QLatin1String(sheet));
    }
    return s;
}

} // namespace

class TestWorkspaceSlidersPlots : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        WorkspacePreview::setEnabledForTest(false);
    }

    // D24: the PC speaker volume keeps its filled side, today's #00b4d8
    // through the translation: the accent role.
    void pcSpeakerSliderIsFilled()
    {
        WorkspaceApp look;
        QWidget host;
        ProbeSlider* s = speakerSlider(host, HeaderVolumeStyle::kPcSlider, true);
        WorkspacePreview::themeSubtree(&host);
        QCOMPARE(s->size(), QSize(100, 16));
        const QColor fill = leftOfHandle(s);
        QVERIFY2(fill == role("accent"), qPrintable(fill.name()));
        // D5's handle stays: the accent rim at its left edge.
        const QRect hr = s->handleRect();
        const QColor rim = s->grab().toImage().pixelColor(hr.left(), hr.center().y());
        QVERIFY2(rim == role("accent"), qPrintable(rim.name()));
    }

    // D24: the RADIO speaker volume keeps its filled side when enabled
    // (today's #e0a030 through the translation: the workspace amber,
    // JJ's choice A) and, as today, shows no fill when disabled.
    void radioSpeakerSliderIsFilled()
    {
        WorkspaceApp look;
        QWidget host;
        ProbeSlider* s = speakerSlider(host, HeaderVolumeStyle::kRadioSlider, true);
        WorkspacePreview::themeSubtree(&host);
        const QColor fill = leftOfHandle(s);
        QVERIFY2(fill == role("measured"), qPrintable(fill.name()));
        QCOMPARE(role("measured"), QColor(QStringLiteral("#d8a55f")));
        s->setEnabled(false);
        const QColor off = leftOfHandle(s);
        QVERIFY2(off == role("inset"), qPrintable(off.name()));
    }

    // D24: the Core speaker card's volume (Setup > Audio > Outputs, a window
    // connected to a Core) is a speaker volume with the PC slider's sheet,
    // so the card marks it to keep its filled side.
    void coreSpeakerSliderIsMarkedFilled()
    {
        RadioModel model;
        CoreSpeakerCard card(&model, nullptr);
        auto* volume = card.findChild<QSlider*>(QStringLiteral("coreSpeakerVolume"));
        QVERIFY(volume != nullptr);
        QVERIFY(volume->property(WorkspacePreview::kFilledSliderProperty).toBool());
        QCOMPARE(volume->styleSheet(), QLatin1String(HeaderVolumeStyle::kPcSlider));
    }

    // The Audio Setup "No radio connected" lines take the same workspace
    // amber as the RADIO fill.
    void radioSpeakerReasonTakesTheAmber()
    {
        WorkspaceApp look;
        QWidget host;
        auto* reason = new QLabel(QStringLiteral("No radio connected"), &host);
        reason->setStyleSheet(QLatin1String(kReasonSheet));
        WorkspacePreview::themeSubtree(&host);
        reason->ensurePolished();
        const QColor c = reason->palette().color(QPalette::WindowText);
        QVERIFY2(c == role("measured"), qPrintable(c.name()));
    }

    // D5: a slider with the same sheet that is not a speaker volume, and
    // every other sheet-styled slider, keeps no filled side: the groove
    // left of the handle is the D29 track's button fill.
    void otherSlidersStayUnfilled()
    {
        WorkspaceApp look;
        QWidget host;
        ProbeSlider* s = speakerSlider(host, HeaderVolumeStyle::kPcSlider, false);
        WorkspacePreview::themeSubtree(&host);
        const QColor groove = leftOfHandle(s);
        QVERIFY2(groove == role("button"), qPrintable(groove.name()));
    }

    // D27 (JJ's choice 3): the zoom bar's track stays the dark inset with a
    // brighter grey rim on every side, 6 px inside a 1 px rim (8 px
    // overall); the handle stays 16 px overall. D29: the rim is the
    // text-inactive rim, so both long edges read against the bar at about
    // 2.8:1. A slider with the zoom bar's sheet that is not marked keeps the
    // D29 track.
    void zoomTrackIsVisible()
    {
        WorkspaceApp look;
        const auto make = [](QWidget& host, bool visible) {
            auto* s = new ProbeSlider(Qt::Horizontal, &host);
            if (visible) {
                s->setProperty(WorkspacePreview::kVisibleTrackProperty, true);
            }
            s->setRange(1, 768);
            s->setValue(1);
            s->setFixedSize(400, 20);
            s->setStyleSheet(QLatin1String(kZoomBarSheet));
            WorkspacePreview::themeSubtree(&host);
            return s;
        };
        QWidget host;
        ProbeSlider* s = make(host, true);
        const QImage img = s->grab().toImage();
        // A column clear of the handle: the rows that differ from the bar.
        const int x = s->width() - 40;
        const QColor bar = img.pixelColor(x, 0);
        int top = -1;
        int bottom = -1;
        for (int y = 0; y < img.height(); ++y) {
            if (img.pixelColor(x, y) != bar) {
                if (top < 0) {
                    top = y;
                }
                bottom = y;
            }
        }
        QVERIFY2(top >= 0, qPrintable(bar.name()));
        QCOMPARE(bottom - top + 1, 8);
        QCOMPARE(img.pixelColor(x, top), role("text-inactive"));
        QCOMPARE(img.pixelColor(x, bottom), role("text-inactive"));
        for (int y = top + 1; y < bottom; ++y) {
            QVERIFY2(img.pixelColor(x, y) == role("inset"), qPrintable(img.pixelColor(x, y).name()));
        }
        const double edge = contrast(role("text-inactive"), bar);
        QVERIFY2(edge > 2.7 && edge < 2.9, qPrintable(QString::number(edge)));
        // The handle stays 16 px overall: the drawn rows through its middle.
        const int hx = s->handleRect().center().x();
        int handleRows = 0;
        for (int y = 0; y < img.height(); ++y) {
            if (img.pixelColor(hx, y) != bar) {
                ++handleRows;
            }
        }
        QCOMPARE(handleRows, 16);
        // Not marked: the D29 track.
        QWidget plainHost;
        ProbeSlider* plain = make(plainHost, false);
        const QImage pimg = plain->grab().toImage();
        const QColor groove = pimg.pixelColor(plain->width() - 40, plain->grooveRect().center().y());
        QVERIFY2(groove == role("button"), qPrintable(groove.name()));
    }

    // D29 (JJ, 2026-10-09): every slider track, as drawn, is the button
    // fill inside a 1 px text-inactive rim, the same colour on all four
    // sides: a sheet's groove (a Setup threshold slider, an applet slider),
    // a slider no sheet styles, and a vertical one. Columns on both sides
    // of the handle, clear of the rounded ends.
    void sliderTrackIsVisible()
    {
        WorkspaceApp look;
        const QColor rim = role("text-inactive");
        const QColor fill = role("button");
        QCOMPARE(rim, QColor(QStringLiteral("#58585e")));
        QCOMPARE(fill, QColor(QStringLiteral("#1a1a1e")));
        QWidget host;
        host.resize(400, 200);
        ProbeSlider* threshold = trackSlider(host, kThresholdSheet);
        ProbeSlider* bare = trackSlider(host, nullptr);
        bare->move(10, 40);
        auto* vertical = new ProbeSlider(Qt::Vertical, &host);
        vertical->setRange(0, 100);
        vertical->setValue(60);
        vertical->setGeometry(200, 10, 16, 160);
        vertical->setStyleSheet(kSliderStyle.toString());
        WorkspacePreview::themeSubtree(&host);
        for (ProbeSlider* s : { threshold, bare }) {
            const QImage img = drawnSlider(host, s);
            for (int x : { 20, s->width() - 20 }) {
                const QVector<QColor> col = trackColumn(img, x);
                QVERIFY2(isTrack(col, 6, rim, fill), qPrintable(QStringLiteral("x %1: %2").arg(x).arg(names(col))));
            }
        }
        // The vertical track: a row clear of the handle, read across.
        const QImage vimg = drawnSlider(host, vertical).transformed(QTransform().rotate(90));
        const QVector<QColor> row = trackColumn(vimg, 20);
        QVERIFY2(isTrack(row, 6, rim, fill), qPrintable(names(row)));
    }

    // D29, settled with it: a disabled track is the inset inside a
    // border-muted rim on all four sides (the disabled unticked box, D10),
    // also where the sheet has its own disabled groove rule (the dark page
    // style's).
    void disabledSliderTrackIsMuted()
    {
        WorkspaceApp look;
        const QColor rim = role("border-muted");
        const QColor fill = role("inset");
        QCOMPARE(rim, QColor(QStringLiteral("#3d3d41")));
        QWidget host;
        host.resize(400, 200);
        ProbeSlider* threshold = trackSlider(host, kThresholdSheet);
        ProbeSlider* bare = trackSlider(host, nullptr);
        bare->move(10, 40);
        const QByteArray paged = QByteArray(kThresholdSheet) + Style::darkPageDisabledRules().toLatin1();
        ProbeSlider* page = trackSlider(host, paged.constData());
        page->move(10, 70);
        WorkspacePreview::themeSubtree(&host);
        for (ProbeSlider* s : { threshold, bare, page }) {
            s->setEnabled(false);
        }
        for (ProbeSlider* s : { threshold, bare, page }) {
            const QImage img = drawnSlider(host, s);
            for (int x : { 20, s->width() - 20 }) {
                const QVector<QColor> col = trackColumn(img, x);
                QVERIFY2(isTrack(col, 6, rim, fill), qPrintable(QStringLiteral("x %1: %2").arg(x).arg(names(col))));
            }
        }
        // Enabled again: the D29 track.
        threshold->setEnabled(true);
        const QVector<QColor> col = trackColumn(drawnSlider(host, threshold), 20);
        QVERIFY2(isTrack(col, 6, role("text-inactive"), role("button")), qPrintable(names(col)));
    }

    // A locked slider's handle is the grey of a locked ticked box, rim and
    // fill, so it cannot be taken for one that moves: a Setup slider, one no
    // sheet styles, a vertical one, and sheets with a disabled handle rule of
    // their own (the dark page style's, the speaker sliders').
    void disabledSliderHandleIsGrey()
    {
        WorkspaceApp look;
        const QColor grey(QString::fromLatin1(Workspace::kDisabledText));
        const QColor accent = role("accent");
        QWidget host;
        host.resize(400, 200);
        const QByteArray paged = QByteArray(kThresholdSheet) + Style::darkPageDisabledRules().toLatin1();
        ProbeSlider* threshold = trackSlider(host, kThresholdSheet);
        ProbeSlider* bare = trackSlider(host, nullptr);
        bare->move(10, 40);
        ProbeSlider* page = trackSlider(host, paged.constData());
        page->move(10, 70);
        ProbeSlider* speaker = speakerSlider(host, HeaderVolumeStyle::kPcSlider, true);
        speaker->move(10, 100);
        auto* vertical = new ProbeSlider(Qt::Vertical, &host);
        vertical->setRange(0, 100);
        vertical->setValue(60);
        vertical->setGeometry(300, 10, 16, 160);
        vertical->setStyleSheet(kSliderStyle.toString());
        WorkspacePreview::themeSubtree(&host);
        const auto accentPixels = [&accent](const QImage& img, const QRect& r) {
            int count = 0;
            for (int y = r.top(); y <= r.bottom(); ++y) {
                for (int x = r.left(); x <= r.right(); ++x) {
                    count += img.pixelColor(x, y) == accent ? 1 : 0;
                }
            }
            return count;
        };
        for (ProbeSlider* s : { threshold, bare, page, speaker, vertical }) {
            const QRect hr = s->handleRect().intersected(s->rect());
            QVERIFY(accentPixels(drawnSlider(host, s), hr) > 0);
            s->setEnabled(false);
            const QImage off = drawnSlider(host, s);
            QCOMPARE(accentPixels(off, hr), 0);
            QCOMPARE(off.pixelColor(hr.left(), hr.center().y()), grey);
            s->setEnabled(true);
            QVERIFY(accentPixels(drawnSlider(host, s), hr) > 0);
        }
        QCOMPARE(drawnSlider(host, threshold).size(), threshold->size());
    }

    // A drop-down you cannot use is gray too: one with the Setup pages' own
    // sheet, and one whose sheet grays only its text.
    void disabledDropDownIsGrey()
    {
        WorkspaceApp look;
        const QColor fill(QString::fromLatin1(Workspace::kDisabledBg));
        const QColor text(QString::fromLatin1(Workspace::kDisabledText));
        const QColor liveText(QString::fromLatin1(Workspace::kTextPrimary));
        QWidget host;
        host.resize(300, 160);
        const QString setup = QString::fromLatin1(Style::kComboStyle);
        const QStringList sheets = {setup, setup + QStringLiteral("QComboBox:disabled { color: #506070; }")};
        for (int i = 0; i < sheets.size(); ++i) {
            auto* combo = new QComboBox(&host);
            combo->addItem(QStringLiteral("MMMMMMMM"));
            combo->setStyleSheet(sheets.at(i));
            combo->setGeometry(10, 10 + 40 * i, 200, 26);
        }
        WorkspacePreview::themeSubtree(&host);
        const auto count = [](const QImage& img, const QColor& colour) {
            int n = 0;
            for (int y = 0; y < img.height(); ++y) {
                for (int x = 0; x < img.width(); ++x) { n += img.pixelColor(x, y) == colour ? 1 : 0; }
            }
            return n;
        };
        for (QComboBox* combo : host.findChildren<QComboBox*>()) {
            combo->ensurePolished();
            const QImage live = combo->grab().toImage();
            QVERIFY(brightest(live) > 150);
            const QSize size = combo->sizeHint();
            combo->setEnabled(false);
            const QImage off = combo->grab().toImage();
            QCOMPARE(count(off, liveText), 0);
            QVERIFY(brightest(off) <= qGray(text.rgb()) + 1);
            QVERIFY(brightest(off) > qGray(text.rgb()) / 2);
            QCOMPARE(off.pixelColor(off.width() - 30, off.height() / 2), fill);
            QCOMPARE(combo->sizeHint(), size);
            combo->setEnabled(true);
            QVERIFY(combo->grab().toImage() == live);
        }
        // Translating a translated sheet changes nothing.
        const QString once = WorkspacePreview::lookQss(setup);
        QCOMPARE(WorkspacePreview::lookQss(once), once);
    }

    // The example words in an empty box that cannot be used are the same gray
    // as the words of a box that has some.
    void disabledPlaceholderIsTheDisabledGrey()
    {
        WorkspaceApp look;
        QWidget host;
        host.resize(300, 120);
        host.setStyleSheet(QStringLiteral("QLineEdit { background: #1a2a3a; color: #c8d8e8;"
                                          " border: 1px solid #205070; padding: 2px 6px; }")
                           + Style::darkPageDisabledRules());
        auto* words = new QLineEdit(QStringLiteral("MMMMMMMM"), &host);
        words->setGeometry(10, 10, 160, 28);
        auto* example = new QLineEdit(&host);
        example->setPlaceholderText(QStringLiteral("MMMMMMMM"));
        example->setGeometry(10, 50, 160, 28);
        host.show();
        WorkspacePreview::themeSubtree(&host);
        words->setEnabled(false);
        example->setEnabled(false);
        QCOMPARE(brightest(example->grab().toImage()), brightest(words->grab().toImage()));
        QVERIFY(brightest(words->grab().toImage()) > 60);
    }

    // A push button likewise, from its own sheet or its panel's: gray when it
    // cannot be used, the same to the pixel when it can again. One left
    // checked still shows it.
    void disabledButtonIsGrey()
    {
        WorkspaceApp look;
        const QColor text(QString::fromLatin1(Workspace::kDisabledText));
        const QString sheet = QStringLiteral(
            "QPushButton { background: #1a2a3a; color: #c8d8e8; border: 1px solid #205070;"
            " border-radius: 3px; padding: 4px 8px; }"
            "QPushButton:hover { background: #203040; }");
        QWidget host;
        host.resize(300, 200);
        QWidget panel(&host);
        panel.setGeometry(0, 60, 300, 140);
        panel.setStyleSheet(sheet);
        auto* own = new QPushButton(QStringLiteral("MMMMMMMM"), &host);
        own->setStyleSheet(sheet);
        own->setGeometry(10, 10, 160, 28);
        auto* panels = new QPushButton(QStringLiteral("MMMMMMMM"), &panel);
        panels->setGeometry(10, 10, 160, 28);
        auto* toggle = new QPushButton(QStringLiteral("MMMMMMMM"), &panel);
        toggle->setCheckable(true);
        toggle->setStyleSheet(sheet + QStringLiteral(
            "QPushButton:checked { background: #006040; color: #00ff88; border-color: #00a060; }"));
        toggle->setGeometry(10, 50, 160, 28);
        host.show();
        WorkspacePreview::themeSubtree(&host);
        for (QPushButton* button : {own, panels, toggle}) {
            button->ensurePolished();
            const QImage live = button->grab().toImage();
            const QSize size = button->sizeHint();
            QVERIFY(brightest(live) > 150);
            button->setEnabled(false);
            const QImage off = button->grab().toImage();
            QVERIFY(brightest(off) <= qGray(text.rgb()) + 1);
            QVERIFY(brightest(off) > qGray(text.rgb()) / 2);
            QCOMPARE(button->sizeHint(), size);
            button->setEnabled(true);
            QVERIFY(button->grab().toImage() == live);
        }
        toggle->setChecked(true);
        const QImage lit = toggle->grab().toImage();
        toggle->setEnabled(false);
        QCOMPARE(brightest(toggle->grab().toImage()), brightest(lit));
        const QString once = WorkspacePreview::lookQss(sheet, own);
        QCOMPARE(WorkspacePreview::lookQss(once, own), once);
    }

    // A drop-down with the shared sheets draws the app's arrow.
    void sharedDropDownSheetsDrawTheArrow()
    {
        WorkspaceApp look;
        QWidget host;
        host.resize(300, 100);
        QWidget page(&host);
        page.setGeometry(0, 50, 300, 50);
        Style::applyDarkPageStyle(&page);
        auto* own = new QComboBox(&host);   // empty, so only the arrow is drawn on it
        own->setStyleSheet(QString::fromLatin1(Style::kComboStyle));
        auto* pages = new QComboBox(&page);
        for (QComboBox* combo : {own, pages}) { combo->setGeometry(10, 10, 200, 26); }
        WorkspacePreview::themeSubtree(&host);
        for (QComboBox* combo : {own, pages}) {
            combo->ensurePolished();
            const QRect arrow(combo->width() - 20, 5, 16, combo->height() - 10);
            QVERIFY(brightest(combo->grab(arrow).toImage()) > 150);
        }
    }

    // Its arrow too, where the sheet draws the app's own (the transmit
    // panel's profile list), at the same size and place.
    void disabledDropDownArrowIsGrey()
    {
        WorkspaceApp look;
        QWidget host;
        host.resize(300, 60);
        auto* combo = new QComboBox(&host);   // empty, so only the arrow is drawn on it
        applyComboStyle(combo);
        combo->setGeometry(10, 10, 200, combo->height());
        WorkspacePreview::themeSubtree(&host);
        const QRect arrow(combo->width() - 18, 4, 14, combo->height() - 8);
        const auto shown = [&] { return combo->grab(arrow).toImage(); };
        const QImage live = shown();
        QVERIFY(brightest(live) > 150);
        combo->setEnabled(false);
        const int gray = qGray(QColor(QString::fromLatin1(Workspace::kDisabledText)).rgb());
        QVERIFY(brightest(shown()) <= gray + 1);
        QVERIFY(brightest(shown()) > gray / 2);
        combo->setEnabled(true);
        QVERIFY(shown() == live);
        const QString once = combo->styleSheet();
        QCOMPARE(WorkspacePreview::lookQss(once, combo), once);
    }

    // So are a check box, a round choice, a number box with its arrows and a
    // group with a tick, ticked or not: with the Setup pages' own sheets, one
    // whose sheet has another gray, none, and in a panel that colors its text.
    // Usable again, each is what it was, to the pixel, and no size changes.
    void disabledTicksAndNumbersAreGrey()
    {
        WorkspaceApp look;
        const QColor text(QString::fromLatin1(Workspace::kDisabledText));
        const QColor liveText(QString::fromLatin1(Workspace::kTextPrimary));
        QWidget host;
        host.resize(700, 700);
        const QStringList panels = {
            QString(), QStringLiteral("QWidget { background: #0f0f1a; color: #c8d8e8; }"),
            QStringLiteral("#panel { color: #c8d8e8; }")};
        QList<QWidget*> all;
        const auto put = [&all](QWidget* w, const QString& sheet, const QRect& at) {
            w->setStyleSheet(sheet);
            w->setGeometry(at);
            all << w;
        };
        const QString words = QStringLiteral("MMMMMMMM");
        for (int p = 0; p < panels.size(); ++p) {
            auto* panel = new QWidget(&host);
            panel->setObjectName(QStringLiteral("panel"));
            panel->setStyleSheet(panels.at(p));
            panel->setGeometry(0, 230 * p, 700, 220);
            for (int own = 0; own < 3; ++own) {
                const int x = 10 + 220 * own;
                const auto sheet = [own](const char* live, const char* type) {
                    return own == 0 ? QString() : QLatin1String(live)
                        + (own == 1 ? QString() : QStringLiteral("%1:disabled { color: #506070; }")
                                                      .arg(QLatin1String(type)));
                };
                for (const bool on : {false, true}) {
                    auto* box = new QCheckBox(words, panel);
                    box->setChecked(on);
                    put(box, sheet(Style::kCheckBoxStyle, "QCheckBox"), QRect(x, on ? 30 : 5, 200, 22));
                    auto* round = new QRadioButton(words, panel);
                    round->setAutoExclusive(false);
                    round->setChecked(on);
                    put(round, sheet(Style::kRadioButtonStyle, "QRadioButton"), QRect(x, on ? 80 : 55, 200, 22));
                }
                auto* number = new QSpinBox(panel);
                number->setRange(0, 9999);
                number->setValue(4444);
                put(number, sheet(Style::kSpinBoxStyle, "QSpinBox"), QRect(x, 105, 120, 26));
                auto* decimal = new QDoubleSpinBox(panel);
                decimal->setRange(0, 9999);
                decimal->setValue(444.44);
                put(decimal, sheet(Style::kDoubleSpinBoxStyle, "QDoubleSpinBox"), QRect(x, 135, 120, 26));
                auto* group = new QGroupBox(words, panel);
                group->setCheckable(true);
                put(group, sheet(Style::kGroupBoxStyle, "QGroupBox"), QRect(x, 165, 200, 50));
            }
        }
        auto* small = new QSpinBox(&host);
        small->setRange(0, 9999);
        small->setValue(4444);
        applySpinBoxStyle(small);
        small->move(300, 670);
        all << small;
        host.show();
        WorkspacePreview::themeSubtree(&host);
        const auto count = [](const QImage& img, const QColor& colour) {
            int n = 0;
            for (int y = 0; y < img.height(); ++y) {
                for (int x = 0; x < img.width(); ++x) { n += img.pixelColor(x, y) == colour ? 1 : 0; }
            }
            return n;
        };
        QHash<QWidget*, QImage> live;
        QHash<QWidget*, QSize> size;
        for (QWidget* w : std::as_const(all)) {
            live.insert(w, w->grab().toImage());
            size.insert(w, w->sizeHint());
            w->setEnabled(false);
        }
        for (qsizetype i = 0; i < all.size(); ++i) {
            QWidget* const w = all.at(i);
            const QByteArray name = QByteArray(w->metaObject()->className()) + ' ' + QByteArray::number(i)
                + ' ' + w->styleSheet().toUtf8();
            const QImage off = w->grab().toImage();
            QVERIFY2(count(off, liveText) == 0, name.constData());
            QVERIFY2(brightest(live.value(w)) > 150, name.constData());
            QVERIFY2(brightest(off) <= qGray(text.rgb()) + 1, name.constData());
            QVERIFY2(brightest(off) > qGray(text.rgb()) / 2, name.constData());
            QVERIFY2(w->sizeHint() == size.value(w), name.constData());
            if (auto* number = qobject_cast<QAbstractSpinBox*>(w)) {
                const QRect right(off.width() - 18, 0, 18, off.height());
                QVERIFY2(count(live.value(w).copy(right), liveText) > 0, name.constData());
                QVERIFY2(count(off.copy(right), text) > 0, name.constData());
                Q_UNUSED(number);
            }
        }
        // Ticked and not ticked still differ.
        for (qsizetype i = 0; i + 2 < all.size(); ++i) {
            if (all.at(i)->inherits("QAbstractButton") && !all.at(i)->property("checked").toBool()) {
                QVERIFY(all.at(i)->grab().toImage() != all.at(i + 2)->grab().toImage());
            }
        }
        for (QWidget* w : std::as_const(all)) {
            w->setEnabled(true);
            QVERIFY2(w->grab().toImage() == live.value(w), w->metaObject()->className());
        }
        // Translating a translated sheet changes nothing.
        const QString once = WorkspacePreview::lookQss(QString::fromLatin1(Style::kSpinBoxStyle));
        QCOMPARE(WorkspacePreview::lookQss(once), once);
    }

    // D29 with D24: a filled speaker slider keeps its fill left of the
    // handle; right of it the groove is the D29 track.
    void filledSliderUnfilledPartIsTheTrack()
    {
        WorkspaceApp look;
        QWidget host;
        host.resize(300, 100);
        ProbeSlider* s = speakerSlider(host, HeaderVolumeStyle::kPcSlider, true);
        s->move(10, 10);
        WorkspacePreview::themeSubtree(&host);
        const QImage img = drawnSlider(host, s);
        const QVector<QColor> right = trackColumn(img, s->width() - 12);
        QVERIFY2(isTrack(right, 6, role("text-inactive"), role("button")), qPrintable(names(right)));
        const QRect hr = s->handleRect();
        QVERIFY2(img.pixelColor(hr.left() / 2, hr.center().y()) == role("accent"),
                 qPrintable(img.pixelColor(hr.left() / 2, hr.center().y()).name()));
    }

    // D29 at the capture scales: the unfilled part of the PC and of the
    // RADIO speaker slider, drawn at 1x and at 2x (the mac profile), is the
    // D29 track, one rim row per logical pixel; a disabled RADIO slider is
    // the disabled track; the filled side keeps its colour. (The preview
    // tool's scenes hold both sliders at full volume or offline, so the
    // unfilled part is read here.)
    void filledSliderUnfilledPartAtBothScales()
    {
        WorkspaceApp look;
        const auto column = [](QWidget& host, const QSlider* s, int scale) {
            QImage img(host.size() * scale, QImage::Format_ARGB32_Premultiplied);
            img.setDevicePixelRatio(scale);
            img.fill(Qt::transparent);
            host.render(&img);
            const QRect g = s->geometry();
            const QImage part = img.copy(g.x() * scale, g.y() * scale, g.width() * scale, g.height() * scale);
            return trackColumn(part, (g.width() - 12) * scale);
        };
        const auto band = [](const QColor& rim, const QColor& fill, int scale) {
            QVector<QColor> want;
            want.fill(rim, scale);
            want += QVector<QColor>(4 * scale, fill);
            want += QVector<QColor>(scale, rim);
            return want;
        };
        for (const int scale : { 1, 2 }) {
            for (const char* sheet : { HeaderVolumeStyle::kPcSlider, HeaderVolumeStyle::kRadioSlider }) {
                QWidget host;
                host.resize(300, 100);
                ProbeSlider* s = speakerSlider(host, sheet, true);
                s->move(10, 10);
                WorkspacePreview::themeSubtree(&host);
                const QVector<QColor> on = column(host, s, scale);
                QVERIFY2(on == band(role("text-inactive"), role("button"), scale),
                         qPrintable(QStringLiteral("%1x enabled: %2").arg(scale).arg(names(on))));
                s->setEnabled(false);
                const QVector<QColor> off = column(host, s, scale);
                QVERIFY2(off == band(role("border-muted"), role("inset"), scale),
                         qPrintable(QStringLiteral("%1x disabled: %2").arg(scale).arg(names(off))));
            }
        }
        QCOMPARE(role("text-inactive"), QColor(QStringLiteral("#58585e")));
        QCOMPARE(role("button"), QColor(QStringLiteral("#1a1a1e")));
        QCOMPARE(role("border-muted"), QColor(QStringLiteral("#3d3d41")));
        QCOMPARE(role("inset"), QColor(QStringLiteral("#050507")));
    }

    // D22: the TX CFC / TX EQ plot takes its container's background (the
    // dialog's app-bg), and so does its margin; a user container background
    // shows through.
    void parametricPlotFollowsTheContainer()
    {
        {
            WorkspaceApp look;
            QWidget host;
            auto* w = new ParametricEqWidget(&host);
            w->setEditorPresentationEnabled(true);
            w->resize(600, 300);
            const QImage img = w->grab().toImage();
            const QRect plot = w->plotRect().toAlignedRect().adjusted(2, 2, -2, -2);
            QCOMPARE(commonColour(img, plot), role("app-bg"));
            QCOMPARE(commonColour(img, QRect(0, 0, 8, 8)), role("app-bg"));
            const QColor user(QStringLiteral("#2a1e14"));
            host.setProperty(WorkspacePreview::kUserBackgroundProperty, user);
            const QImage userImg = w->grab().toImage();
            QCOMPARE(commonColour(userImg, plot), user);
        }
        QWidget host;
        auto* w = new ParametricEqWidget(&host);
        w->setEditorPresentationEnabled(true);
        w->resize(600, 300);
        const QImage img = w->grab().toImage();
        const QRect plot = w->plotRect().toAlignedRect().adjusted(2, 2, -2, -2);
        QCOMPARE(commonColour(img, plot), QColor(QStringLiteral("#0a0a18")));
        QCOMPARE(commonColour(img, QRect(0, 0, 8, 8)), QColor(QStringLiteral("#0f0f1a")));
    }

    // D22: the amp view chart takes its container's background; today's
    // Thetis black with the switch off.
    void ampViewChartFollowsTheContainer()
    {
        {
            WorkspaceApp look;
            AmpViewChart chart;
            chart.resize(500, 300);
            const QImage img = chart.grab().toImage();
            QCOMPARE(commonColour(img, img.rect()), role("app-bg"));
        }
        AmpViewChart chart;
        chart.resize(500, 300);
        const QImage img = chart.grab().toImage();
        QCOMPARE(commonColour(img, img.rect()), QColor(Qt::black));
    }

    // The Longpath reference column draws Longpath's own spin arrows
    // (#c8d8e8, Longpath resources/icons/spin-up.svg), not the workspace
    // variants, also while the preview is on.
    void referenceColumnKeepsLongpathsArrows()
    {
        WorkspaceApp look;
        const QString sheet = QStringLiteral(
            "QSpinBox::up-arrow { image: url(:/icons/spin-up.svg); }"
            "QSpinBox::down-arrow { image: url(:/icons/spin-down.svg); }");
        const QString out = Preview::LongpathLook::themed(sheet);
        QVERIFY2(out.contains(QStringLiteral(":/icons/spin-up.svg")), qPrintable(out));
        QVERIFY2(out.contains(QStringLiteral(":/icons/spin-down.svg")), qPrintable(out));
        QVERIFY2(!out.contains(QStringLiteral("workspace")), qPrintable(out));
        QFile f(QStringLiteral(":/icons/spin-up.svg"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(f.readAll()).contains(QStringLiteral("fill=\"#c8d8e8\"")));
    }

    // D6 + D10: the overlay's step attenuator check box, checked, shows the
    // decided checked indicator (selected-border rim) at today's size.
    void attCheckBoxTakesTheDecidedCheckedState()
    {
        const auto indicatorOf = [](QCheckBox* check) {
            QStyleOptionButton option;
            option.initFrom(check);
            return check->style()->subElementRect(QStyle::SE_CheckBoxIndicator, &option, check);
        };
        QSize todaySize;
        {
            QWidget host;
            host.resize(600, 400);
            new SpectrumOverlayPanel(&host);
            auto* check = host.findChild<QCheckBox*>(QStringLiteral("attEnableCheck"));
            QVERIFY(check != nullptr);
            check->setEnabled(true);
            check->setChecked(true);
            check->parentWidget()->layout()->activate();
            todaySize = check->sizeHint();
        }
        WorkspaceApp look;
        QWidget host;
        host.resize(600, 400);
        new SpectrumOverlayPanel(&host);
        auto* check = host.findChild<QCheckBox*>(QStringLiteral("attEnableCheck"));
        QVERIFY(check != nullptr);
        // Offline the panel disables the box (no step attenuator); the
        // scene shows it enabled.
        check->setEnabled(true);
        check->setChecked(true);
        QWidget* flyout = check->parentWidget();
        WorkspacePreview::themeSubtree(flyout);
        flyout->layout()->activate();
        QCOMPARE(check->sizeHint(), todaySize);
        const QRect ind = indicatorOf(check);
        QVERIFY(!ind.isEmpty());
        const QImage img = check->grab().toImage();
        const QColor rim = img.pixelColor(ind.left(), ind.center().y());
        QVERIFY2(rim == role("selected-border"), qPrintable(rim.name()));
        const QColor fill = img.pixelColor(ind.center());
        QVERIFY2(fill.blue() > fill.red() + 40, qPrintable(fill.name()));
    }

    // With the switch off: the speaker and zoom sheets come back as they
    // were, and the plots keep today's colours (above).
    void switchOffKeepsTodaysLook()
    {
        QWidget host;
        ProbeSlider* pc = speakerSlider(host, HeaderVolumeStyle::kPcSlider, true);
        auto* zoom = new QSlider(Qt::Horizontal, &host);
        zoom->setProperty(WorkspacePreview::kVisibleTrackProperty, true);
        zoom->setStyleSheet(QLatin1String(kZoomBarSheet));
        WorkspacePreview::themeSubtree(&host);
        QCOMPARE(pc->styleSheet(), QString::fromLatin1(HeaderVolumeStyle::kPcSlider));
        QCOMPARE(zoom->styleSheet(), QString::fromLatin1(kZoomBarSheet));
        QCOMPARE(WorkspacePreview::lookQss(QString::fromLatin1(HeaderVolumeStyle::kRadioSlider), pc),
                 QString::fromLatin1(HeaderVolumeStyle::kRadioSlider));
        const QColor fill = leftOfHandle(pc);
        QVERIFY2(fill == QColor(QStringLiteral("#00b4d8")), qPrintable(fill.name()));
    }

    void cleanupTestCase()
    {
        WorkspacePreview::setEnabledForTest(false);
    }
};

QTEST_MAIN(TestWorkspaceSlidersPlots)
#include "tst_workspace_sliders_plots.moc"
