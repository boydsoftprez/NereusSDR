// Ported from Thetis MeterManager.cs [v2.10.3.15].
// Modification history (NereusSDR):
//   2026-12-16 - Anchor the ANAN S reading while the over-S9 suffix changes.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-16 - ANAN insets, RX and TX modes, peak hold and face choices.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-13 - Per-meter ANAN menu and focused settings.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-13 - Animate ANAN needles between measured readings.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-13 - Black alloy cross dial. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-13 - Label classic watt scales in plain decimal notation.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-16 - G2e supply fallback for the stock ANAN voltage needle.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-12 - Exclude secondary MMIO needles from radio sample ages.
//   2026-12-12 - Original procedural dials, grouped ANAN pointers and matched SWR guides.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-29 - The clock face accepts a face height of one pixel. The
//                 stack uses that as its preferred height and can be
//                 shorter. J.J. Boyd (KG4VCF), AI-assisted via xAI Grok.
//   2026-10-26 - PR 677 review fix wave (I5): a Signal history face saves
//                 trace 2 under trace2Channel and keeps "channels" at one
//                 entry (savedConfiguration), so v2026.10.1 still loads it;
//                 a record from this branch's earlier heads (trace 2 inside
//                 "channels") still loads. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-10-26 - Colours at their defaults follow the workspace look when
//                 drawn (ItemColourLook.h); saved colours are unchanged.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Clock face: a new (thetisFormat) face sizes its title,
//                 time and date lines as Thetis's renderClock does (1, 1.9
//                 and 0.9 of the font size). J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-10-26 - Fix wave R1: darkFaceArtAvailable, for the editor.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Final review fix wave (M2): trace 2's veil shows why it has
//                 no reading instead of "--". J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Contest face: its mode grid shows the ten modes it showed
//                 before the twelve-mode grid (SPEC and DRM hidden), so the
//                 face keeps its two rows of mode buttons. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - VFO display face: displayMode (Source slice, All slices,
//                 Slice A and on), vfoLayout, vfoShowBandText and the
//                 clsVfoDisplay colour keys (title, small digits, band text,
//                 split back, split, digit highlight, RX, TX, lock, sync,
//                 background); a key an edit or record carries wins over its
//                 "vfo" record, a face saved without them looks the same;
//                 new VFO display faces take kVfoPresetThetisDefaults.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Clock: thetisFormat draws Thetis's strings (12 hour h:mm:ss
//                 with am / pm apart, ddd d MMM yyyy, titles local / utc);
//                 new clock faces take kClockPresetThetisDefaults, a saved
//                 clock without the key keeps yyyy-MM-dd and its earlier time
//                 format. The clock reads ClockItem's time source.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Signal history: trace 2 (a second channel) reads its own
//                 source (trace2Context, a slice per trace) or data source
//                 variable 2, keeps its own samples and draws its own line,
//                 readout and unavailable veil; a saved one-trace face loads
//                 padded with trace 2 off; new faces take the Thetis trace
//                 colors. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-26 - Signal text options: show type (the PK / AVG / FFT glyph)
//                 and type color, the uV and dBm sub lines and their color,
//                 and the peak value color; new faces take
//                 kSignalTextThetisDefaults. Saved faces keep their look.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Magic eye options: eye size, bezel size and bezel image
//                 (a bundled resource or a file the user picked), the
//                 history fields; new eyes take kMagicEyeThetisDefaults.
//                 Saved eyes keep their look. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - ANAN, Cross and Power/SWR per-item options: power limit,
//                 power scale color, peak hold and peak value colors, other
//                 needles color, shadow and ANAN dark mode, with Thetis
//                 new-item defaults; MMIO variables 2+ drive the matching
//                 ANAN / Cross needle. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-26 - Fade on RX / TX: the 25% legacy fade applies only to a
//                 composite without the entry fade keys. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-12 - Shared accessory display readings and independent legal
//                 marker / display scale by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-10-04 — Selected RX source identity and RX-only presentation reset by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-04 — Make bounded clock float rounding explicit by J.J. Boyd
//                 (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-03 — Restore full approved source typography at ordinary sizes and
//                 reserve painted readout rows by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-10-03 — Retain dim calibrated parked ANAN pointers without fabricating
//                 readings by J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-03 — Responsive object text and measured role fitting by J.J. Boyd
//                 (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-03 — Fit compact source lettering inside rounded glass by J.J. Boyd
//                 (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-03 — Readable minimum ANAN readout fonts and measured row reflow by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-03 — Approved full-wave art, source lettering and three-orb calibrated
//                 presentation by J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//                 Source calibration remains authoritative; the presentation adapts
//                 the original shared pivot into the approved three visible hubs.
//   2026-10-03 — Owned human Nereus face composition and typed provider support by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-03 — Reserve distinct Signal font lines in stack faces by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-10-03 — Independent history sampling cadence by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-10-03 — Draw ANAN selector once in the static layer by J.J. Boyd
//                 (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-02 — Effective contextual draft properties and portable settings by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-02 — Native complete faces by J.J. Boyd (KG4VCF), with AI-assisted
// transformation via OpenAI Codex.
/*  MeterManager.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2020-2026 Richard Samphire MW0LGE

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

The author can be reached by email at

mw0lge@grange-lane.co.uk
*/
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

// --- From Common.cs ---
//=================================================================
// common.cs
//=================================================================
// PowerSDR is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2012  FlexRadio Systems
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//
// You may contact us via email at: gpl@flexradio.com.
// Paper mail may be sent to: 
//    FlexRadio Systems
//    4616 W. Howard Lane  Suite 1-150
//    Austin, TX 78728
//    USA
//
//=================================================================
// Continual modifications Copyright (C) 2019-2026 Richard Samphire (MW0LGE)
//=================================================================
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//


// Modification history (NereusSDR):
//   2026-12-12 - Exclude secondary MMIO needles from radio sample ages.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-12 - Apply the approved workspace-only 11 px text minimum.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-12 - Separate workspace power tick ink without changing fitted fonts.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#include "gui/styles/WorkspacePreview.h"
#include "CompositePresetItem.h"
#include "gui/meters/ItemColourLook.h"
#include "AnanFaceRenderer.h"
#include "AnanDialOptions.h"
#include "CrossDialAlloy.h"
#include "../ResponsiveText.h"
#include "gui/meters/MeterPoller.h"
#include "core/LogCategories.h"
#include "gui/meters/BandButtonItem.h"
#include "gui/meters/ModeButtonItem.h"
#include "gui/meters/VfoDisplayItem.h"
#include "gui/meters/ClockItem.h"
#include "gui/meters/MagicEyeItem.h"
#include "gui/meters/SignalTextItem.h"
#include <QPainter>
#include <QGuiApplication>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <QImage>
#include <QLinearGradient>
#include <QFontMetrics>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMouseEvent>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
namespace NereusSDR {
namespace {
// Runtime child placement is a view of a composite face, not an edit to the
// imported primitive records. Save only layout state; live readings, colors,
// button state and event effects remain on their existing children.
class TransientChildLayout {
public:
    TransientChildLayout(const QVector<MeterItem*>& children,ButtonBoxItem* bands,ButtonBoxItem* modes)
        : m_bands(bands),m_modes(modes),m_bandRatio(bands?bands->heightRatio():0),m_modeRatio(modes?modes->heightRatio():0) {
        for(MeterItem* child:children) { m_rectangles.append({child,{child->x(),child->y(),child->itemWidth(),child->itemHeight()}}); }
    }
    ~TransientChildLayout() {
        for(const SavedRect& saved:m_rectangles) { saved.item->setRect(saved.rect.x(),saved.rect.y(),saved.rect.width(),saved.rect.height()); }
        if(m_bands) { m_bands->setHeightRatio(m_bandRatio); }
        if(m_modes) { m_modes->setHeightRatio(m_modeRatio); }
    }
private:
    struct SavedRect { MeterItem* item; QRectF rect; };
    QVector<SavedRect> m_rectangles;
    ButtonBoxItem* m_bands;
    ButtonBoxItem* m_modes;
    float m_bandRatio,m_modeRatio;
};
// From Thetis MeterManager.cs:23814-23829 [v2.10.3.15]
const QMap<double,QPointF> kSignal{{-127,QPointF(0.076,0.31)},{-121,QPointF(0.131,0.272)},{-115,QPointF(0.189,0.254)},{-109,QPointF(0.233,0.211)},{-103,QPointF(0.284,0.207)},{-97,QPointF(0.326,0.177)},{-91,QPointF(0.374,0.177)},{-85,QPointF(0.414,0.151)},{-79,QPointF(0.459,0.168)},{-73,QPointF(0.501,0.142)},{-63,QPointF(0.564,0.172)},{-53,QPointF(0.63,0.164)},{-43,QPointF(0.695,0.203)},{-33,QPointF(0.769,0.211)},{-23,QPointF(0.838,0.272)},{-13,QPointF(0.926,0.31)}};
// From Thetis MeterManager.cs:23855-23857 [v2.10.3.15]
const QMap<double,QPointF> kVolts{{10,QPointF(0.559,0.756)},{12.5,QPointF(0.605,0.772)},{15,QPointF(0.665,0.784)}};
// From Thetis MeterManager.cs:23884-23894 [v2.10.3.15]
const QMap<double,QPointF> kAmps{{0,QPointF(0.199,0.576)},{2,QPointF(0.27,0.54)},{4,QPointF(0.333,0.516)},{6,QPointF(0.393,0.504)},{8,QPointF(0.448,0.492)},{10,QPointF(0.499,0.492)},{12,QPointF(0.554,0.488)},{14,QPointF(0.608,0.5)},{16,QPointF(0.667,0.516)},{18,QPointF(0.728,0.54)},{20,QPointF(0.799,0.576)}};
// From Thetis MeterManager.cs:23955-23964 [v2.10.3.15]
const QMap<double,QPointF> kPower{{0,QPointF(0.099,0.352)},{5,QPointF(0.164,0.312)},{10,QPointF(0.224,0.28)},{25,QPointF(0.335,0.236)},{30,QPointF(0.367,0.228)},{40,QPointF(0.436,0.22)},{50,QPointF(0.499,0.212)},{60,QPointF(0.559,0.216)},{100,QPointF(0.751,0.272)},{150,QPointF(0.899,0.352)}};
// From Thetis MeterManager.cs:24017-24022 [v2.10.3.15]
const QMap<double,QPointF> kSwr{{1,QPointF(0.152,0.468)},{1.5,QPointF(0.28,0.404)},{2,QPointF(0.393,0.372)},{2.5,QPointF(0.448,0.36)},{3,QPointF(0.499,0.36)},{10,QPointF(0.847,0.476)}};
// From Thetis MeterManager.cs:24048-24054 [v2.10.3.15]
const QMap<double,QPointF> kCompression{{0,QPointF(0.249,0.68)},{5,QPointF(0.342,0.64)},{10,QPointF(0.425,0.624)},{15,QPointF(0.499,0.62)},{20,QPointF(0.571,0.628)},{25,QPointF(0.656,0.64)},{30,QPointF(0.751,0.688)}};
// From Thetis MeterManager.cs:24082-24084 [v2.10.3.15]
const QMap<double,QPointF> kAlcGroup{{-30,QPointF(0.295,0.804)},{0,QPointF(0.332,0.784)},{25,QPointF(0.499,0.756)}};
// From Thetis MeterManager.cs:24166-24180 [v2.10.3.15]
const QMap<double,QPointF> kForward{{0,QPointF(0.052,0.732)},{5,QPointF(0.146,0.528)},{10,QPointF(0.188,0.434)},{15,QPointF(0.235,0.387)},{20,QPointF(0.258,0.338)},{25,QPointF(0.303,0.313)},{30,QPointF(0.321,0.272)},{35,QPointF(0.361,0.257)},{40,QPointF(0.381,0.223)},{50,QPointF(0.438,0.181)},{60,QPointF(0.483,0.155)},{70,QPointF(0.532,0.13)},{80,QPointF(0.577,0.111)},{90,QPointF(0.619,0.098)},{100,QPointF(0.662,0.083)}};
// From Thetis MeterManager.cs:24237-24255 [v2.10.3.15]
const QMap<double,QPointF> kReflected{{0,QPointF(0.948,0.74)},{0.25,QPointF(0.913,0.7)},{0.5,QPointF(0.899,0.638)},{0.75,QPointF(0.875,0.594)},{1,QPointF(0.854,0.538)},{2,QPointF(0.814,0.443)},{3,QPointF(0.769,0.4)},{4,QPointF(0.744,0.351)},{5,QPointF(0.702,0.321)},{6,QPointF(0.682,0.285)},{7,QPointF(0.646,0.268)},{8,QPointF(0.626,0.234)},{9,QPointF(0.596,0.228)},{10,QPointF(0.569,0.196)},{12,QPointF(0.524,0.166)},{14,QPointF(0.476,0.14)},{16,QPointF(0.431,0.121)},{18,QPointF(0.393,0.109)},{20,QPointF(0.349,0.098)}};

QJsonObject channelConfig(double attack,double release,int history,bool show,const QColor& color,const QColor& range,QPointF offset={},QPointF radius={1,1},double length=1) {
    return {{"attack",attack},{"decay",release},{"updateIntervalMs",100},{"historyMs",history},{"ignoreHistoryMs",2000},
            {"showHistory",show},{"peakHold",false},{"visible",true},{"color",color.name(QColor::HexArgb)},
            {"historyColor",range.name(QColor::HexArgb)},{"offsetX",offset.x()},{"offsetY",offset.y()},
            {"radiusX",radius.x()},{"radiusY",radius.y()},{"lengthFactor",length},{"strokeWidth",2.5},
            {"shadow",true},{"onlyWhenRx",false},{"onlyWhenTx",false},{"displayGroup",0},{"normalisePower",false},{"counterClockwise",false}};
}
QColor color(const QJsonObject& c,const char* key) { return QColor(c.value(key).toString()); }
struct AnanFaceGeometry { QRectF skin,window,needles,readout,selector; double scale,readoutFont; int columns; double nameHeight,valueHeight,peakHeight; };
QRectF fitAspect(const QRectF& box,double aspect) {
    const double width=qMax(0.0,qMin(box.width(),box.height()/aspect));
    return {box.center().x()-width/2,box.center().y()-width*aspect/2,width,width*aspect};
}
AnanFaceGeometry ananGeometry(const QRectF& outer,int fontSize,bool showReadout,bool showPeak,int readoutCount,double requestedCellWidth) {
    int columns=qMin(qMax(1,readoutCount),outer.width()<420?2:outer.width()<600?3:4);
    const double header=qMin(qMax(14.0,22*outer.width()/720),outer.height()*.2);
    double readoutFont=qMax(12.0,fontSize*outer.width()/720),readoutHeight=0;
    double nameHeight=0,valueHeight=0,peakHeight=0;
    for(int pass=0;pass<5;++pass) {
        QFont font=QGuiApplication::font(); font.setBold(true); font.setItalic(false); font.setPixelSize(WorkspacePreview::readableTextPixelSize(qMax(12,qRound(readoutFont))));
        QFont heading=font; heading.setPixelSize(WorkspacePreview::readableTextPixelSize(qMax(11,qRound(readoutFont*.75))));
        QFont peak=font; peak.setPixelSize(WorkspacePreview::readableTextPixelSize(qMax(11,qRound(readoutFont*.7))));
        nameHeight=QFontMetricsF(heading).height(); valueHeight=QFontMetricsF(font).height();
        peakHeight=showPeak?QFontMetricsF(peak).height():0;
        const double cell=nameHeight+valueHeight+peakHeight+4;
        const double maximum=qMax(0.0,outer.height()-header-12);
        if(showReadout && pass==0) {
            // Reserve the configured role text at its requested font size.
            // Reflow only if the added rows fit; live samples cannot change
            // this stable width budget or make the face jump between layouts.
            while(columns>1 && outer.width()/columns<requestedCellWidth &&
                ((readoutCount+columns-2)/(columns-1))*cell<=maximum) {
                --columns;
            }
        }
        readoutHeight=showReadout?((readoutCount+columns-1)/columns)*cell:0;
        if(readoutHeight<=maximum) { break; }
        // A short allocation gets additional columns before any proportional
        // reduction. The ordinary360px minimum keeps its two-column layout.
        const int maximumColumns=qMin(readoutCount,qMax(columns,int(outer.width()/90)));
        if(columns<maximumColumns) { ++columns; continue; }
        const double reduced=qMax(12.0,readoutFont*maximum/qMax(1.0,readoutHeight));
        if(reduced==readoutFont) { break; }
        readoutFont=reduced;
    }
    // Allocations unable to hold the minimum text are below the configured
    // face minimum. Keep fonts readable; never shrink them invisibly to fit.
    readoutHeight=qMin(readoutHeight,qMax(0.0,outer.height()-header-1));
    const QRectF skin=fitAspect(outer.adjusted(0,header,0,-readoutHeight),AnanFace::kHeight/AnanFace::kWidth);
    const double scale=skin.width()/AnanFace::kWidth;
    const QRectF window(skin.left()+84*scale,skin.top()+76*scale,1687*scale,678*scale);
    return {skin,window,skin,QRectF(outer.left(),outer.bottom()-readoutHeight,outer.width(),readoutHeight),
        QRectF(outer.right()-qMin(outer.width()*.48,190*outer.width()/720),outer.top(),qMin(outer.width()*.48,186*outer.width()/720),header),scale,readoutFont,columns,nameHeight,valueHeight,peakHeight};
}
// Thetis draws the time at FontSize * 1.9f and am / pm at FontSize * 0.8f.
// From Thetis MeterManager.cs:40523,40525 [v2.10.3.15]
constexpr float kClockTimeFontScale=1.9f;
constexpr float kClockAmPmFontScale=0.8f;
// The title draws at FontSize and the date at FontSize * 0.9f.
// From Thetis MeterManager.cs:40515-40516,40533 [v2.10.3.15]
constexpr float kClockTitleFontScale=1.0f;
constexpr float kClockDateFontScale=0.9f;
// The am / pm share of the time line (NereusSDR layout; Thetis offsets it
// w * 0.228f from the time's start, MeterManager.cs:40525 [v2.10.3.15]).
constexpr double kClockAmPmShare=0.22;
// The VFO display face's colour keys beyond vfoFrequencyColor,
// vfoModeColor, vfoFilterColor and vfoBandColor. Thetis sets the same
// colours on a VFO display group from MeterManager.cs:28052-28070 and the
// background from :28095 [v2.10.3.15].
struct VfoColourKey {
    const char* key;
    void (VfoDisplayItem::*set)(const QColor&);
    QColor (VfoDisplayItem::*get)() const;
};
constexpr VfoColourKey kVfoColourKeys[]{
    {"vfoTitleColor",&VfoDisplayItem::setTitleColour,&VfoDisplayItem::titleColour},                         // vfo.TypeColour = igs.TitleColor
    {"vfoSmallDigitsColor",&VfoDisplayItem::setFrequencySmallColour,&VfoDisplayItem::frequencySmallColour}, // vfo.FrequencyColourSmall
    {"vfoBandTextColor",&VfoDisplayItem::setBandTextColour,&VfoDisplayItem::bandTextColour},                // vfo.BandTextColour
    {"vfoSplitBackColor",&VfoDisplayItem::setSplitBackColour,&VfoDisplayItem::splitBackColour},             // vfo.SplitBackColour = igs.LowColor
    {"vfoSplitColor",&VfoDisplayItem::setSplitColour,&VfoDisplayItem::splitColour},                         // vfo.SplitColour = igs.HighColor
    {"vfoDigitHighlightColor",&VfoDisplayItem::setDigitHighlightColour,&VfoDisplayItem::digitHighlightColour}, // vfo.DigitHighlightColour = igs.PowerScaleColour
    {"vfoRxColor",&VfoDisplayItem::setRxColour,&VfoDisplayItem::rxColour},                                  // vfo.RxColour = igs.PeakValueColour
    {"vfoTxColor",&VfoDisplayItem::setTxColour,&VfoDisplayItem::txColour},                                  // vfo.TxColour = igs.PeakHoldMarkerColor
    {"vfoLockColor",&VfoDisplayItem::setLockColour,&VfoDisplayItem::lockColour},                            // vfo.LockColour
    {"vfoSyncColor",&VfoDisplayItem::setSyncColour,&VfoDisplayItem::syncColour},                            // vfo.SyncColour
    {"vfoBackgroundColor",&VfoDisplayItem::setBackgroundColour,&VfoDisplayItem::backgroundColour},          // solidColor.Colour = igs.Colour
};
// The largest display mode a face takes: the last fixed slice.
constexpr int kMaxVfoDisplayMode=VfoDisplayItem::kFixedSliceModeBase+VfoDisplayItem::kMaxSliceCount-1;
QColor onDarkGlass(QColor requested) {
    // Contrast adaptation changes display only: alpha and stored color survive.
    if(requested.lightnessF()<.38) { return QColor(224,231,237,requested.alpha()); }
    return requested;
}
}
CompositePresetItem::CompositePresetItem(Face face,QObject* parent):MeterItem(parent),m_face(face) { initialise(); }
void CompositePresetItem::initialise() {
    static const QStringList kinds{"PowerSwrPreset","AnanMM","CrossNeedle","MagicEyePreset","SignalTextPreset","HistoryGraphPreset","VfoDisplayPreset","ClockPreset","ContestPreset"};
    m_kind=kinds[int(m_face)];
    const QStringList titles{"Power / SWR","ANAN multi meter","Cross needle","Magic eye","Signal","Signal history","VFO display","Clock","Contest controls"};
    m_config={{"kind",m_kind},{"schema",1},{"title",titles[int(m_face)]},{"showTitle",true},{"titleColor","#ffa9a9a9"},
              {"backdropColor","#ff202020"},{"lowColor","#ffc8d8e8"},{"highColor","#ffff4444"},{"showReadout",true},
              {"showPeakValue",true},{"fontSize",18},{"faceHeight",m_face==Face::PowerSwr ? 144 : m_face==Face::Anan ? 300 : m_face==Face::Cross ? 260 : m_face==Face::Contest ? 280 : m_face==Face::Eye ? 180 : 120},
              {"fadeRx",false},{"fadeTx",false},{"displayGroup",1},{"clockMode","Both"},{"showDate",true},{"show24Hour",true},
              {"historyCapacity",300},{"historyMs",60000},{"autoScale",true},{"minValue",-140},{"maxValue",0},{"units","dBm"}};
    // Per-item options. These starting values paint as the faces did before
    // the options existed: power limit 0 follows the shared power scale, a
    // blank color keeps the face's own ink. New items take the Thetis
    // tables (applyNewItemDefaults).
    if(m_face==Face::PowerSwr || m_face==Face::Anan || m_face==Face::Cross) { m_config["powerLimitW"]=0.0; m_config["peakHoldColor"]=QString(); }
    if(m_face==Face::PowerSwr || m_face==Face::Anan) { m_config["peakValueColor"]=QString(); }
    if(m_face==Face::Anan || m_face==Face::Cross) { m_config["powerScaleColor"]=QString(); m_config["subNeedleColor"]=QString(); m_config["shadow"]=true; }
    if(m_face==Face::Anan || m_face==Face::Cross) {
        m_config["classicDial"]=false; // Preserve saved layouts without this key.
        m_config["darkMode"]=false;
    }
    // Eye and bezel size 1 and no bezel: the eye as it painted before.
    if(m_face==Face::Eye) { m_config["eyeScale"]=1.0; m_config["bezelScale"]=1.0; m_config["bezelImage"]=QString(); }
    // Signal text: no type glyph, no sub line, a blank peak value color
    // (the face's low color): the text as it painted before.
    if(m_face==Face::SignalText) { m_config["showType"]=false; m_config["typeColor"]="#ff808080"; m_config["showSubMarker"]=false; m_config["subMarkerColor"]="#ff808080"; m_config["peakValueColor"]=QString(); }
    m_faceArtBase=QStringLiteral(":/meters/anan-approved-clean.jpg");
    const auto add=[&](QString name,int binding,QString units,QMap<double,QPointF> calibration,QJsonObject c) {
        c["bindingId"]=binding; c["name"]=name; c["units"]=units; m_channels.append({name,units,binding,calibration,{},c});
    };
    if(m_face==Face::PowerSwr) {
        // From Thetis MeterManager.cs:25198-25236,25326-25338 [v2.10.3.15]
        QJsonObject power=channelConfig(.8,.1,2000,true,Qt::yellow,QColor(255,0,0,128)); power["normalisePower"]=true;
        add("Power",MeterBinding::TxPower,"W",{{0,{0,0}},{5,{.1875,0}},{10,{.375,0}},{50,{.5625,0}},{100,{.75,0}},{120,{.99,0}}},power);
        add("SWR",MeterBinding::TxSwr,"",{{1,{0,0}},{1.5,{.25,0}},{2,{.5,0}},{3,{.75,0}},{5,{.99,0}}},channelConfig(.8,.1,2000,true,Qt::yellow,QColor(255,165,0,128)));
    } else if(m_face==Face::Cross) {
        // From Thetis MeterManager.cs:24151-24165,24221-24236 [v2.10.3.15]
        // image x to y ratio
        //0.325f;
        //0.5f;
        QJsonObject forward=channelConfig(.2,.1,4000,true,Qt::black,QColor(255,0,0,96),{.322,.611},{1,1},1.62); forward["normalisePower"]=true;
        QJsonObject reverse=channelConfig(.2,.1,4000,true,Qt::black,QColor(100,149,237,96),{-.322,.611},{1,1},1.62); reverse["normalisePower"]=true; reverse["counterClockwise"]=true;
        add("Forward",MeterBinding::TxPower,"W",kForward,forward); add("Reflected",MeterBinding::TxReversePower,"W",kReflected,reverse);
        m_config["backdropColor"]="#fff1eee2"; m_config["lowColor"]="#ff203040";
    } else if(m_face==Face::Anan) {
        // From Thetis MeterManager.cs:23797-24080 [v2.10.3.15] — separate source dynamics and display groups.
        //0.1f;
        // 0.05f;
        //0.325f;
        //0.5f;
        // alc_comp
        const QPointF offset(.004,.736), radius(1,.58);
        const auto needle=[&](double attack,double decay,int history,bool show,QColor c,double length,int group,bool rx,bool tx) {
            QJsonObject n=channelConfig(attack,decay,history,show,c,QColor(c.red(),c.green(),c.blue(),64),offset,radius,length);
            n["displayGroup"]=group; n["onlyWhenRx"]=rx; n["onlyWhenTx"]=tx; return n;
        };
        m_config["smoothNeedles"] = true;
        m_config["showInsets"] = true;
        m_config["signalPeak"] = false;
        m_config["rxPeakHold"] = false;
        m_config["peakDecay"] = 10;
        m_config["txInset"] = MeterBinding::TxPower;
        m_config["dialTheme"] = AnanDial::kOriginal;
        add("Signal",MeterBinding::SignalAvg,"dBm",kSignal,needle(.8,.2,4000,true,{233,51,50},1.65,0,true,false));
        add("Volts",MeterBinding::HwVolts,"V",kVolts,needle(.2,.2,500,false,Qt::black,.75,0,false,false));
        add("Amps",MeterBinding::HwAmps,"A",kAmps,needle(.2,.2,500,false,Qt::black,1.15,4,false,true));
        QJsonObject power=needle(.2,.1,4000,true,{233,51,50},1.55,1,false,true); power["normalisePower"]=true;
        add("Power",MeterBinding::TxPower,"W",kPower,power);
        QJsonObject swr=needle(.2,.1,4000,true,Qt::black,1.36,1,false,true); swr["historyColor"]="#406495ed";
        add("SWR",MeterBinding::TxSwr,"",kSwr,swr);
        add("Compression",MeterBinding::TxAlcGain,"dB",kCompression,needle(.2,.1,4000,false,Qt::black,.96,2,false,true));
        add("ALC group",MeterBinding::TxAlcGroup,"dB",kAlcGroup,needle(.2,.1,4000,false,Qt::black,.75,3,false,true));
        m_config["backdropColor"]="#fff1eee2"; m_config["lowColor"]="#ff203040";
    } else if(m_face==Face::Eye || m_face==Face::SignalText || m_face==Face::History) {
        // From Thetis MeterManager.cs:23572-23618,23018-23031 [v2.10.3.15]
        const bool eye=m_face==Face::Eye;
        add("Signal",MeterBinding::SignalAvg,"dBm",eye ? QMap<double,QPointF>{{-127,{0,0}},{-73,{.85,0}},{-13,{1,0}}} : QMap<double,QPointF>{{-133,{0,0}},{-73,{.5,0}},{-13,{.99,0}}},channelConfig(eye?.2:.8,eye?.05:.2,4000,!eye,eye?QColor(Qt::green):QColor(Qt::yellow),QColor(255,0,0,128)));
        if(m_face==Face::SignalText) { m_config["fontSize"]=56; }
        // Trace 2: the same reading on its own source, off until it has one
        // (no trace2Context). Red sets it apart from trace 1's yellow.
        if(m_face==Face::History) { add("Trace 2",MeterBinding::SignalAvg,"dBm",{{-133,{0,0}},{-73,{.5,0}},{-13,{.99,0}}},channelConfig(.8,.2,4000,true,QColor(Qt::red),QColor(255,0,0,128))); }
    }
    if(m_face==Face::Vfo || m_face==Face::Contest) {
        m_vfo=new VfoDisplayItem(this); m_vfo->setModeLabel({}); m_vfo->setBandLabel({}); m_vfo->setFilterLabel({}); m_vfo->setFrequency(0); m_vfo->setUnavailableText("No live slice reading");
    }
    if(m_face==Face::Contest) {
        m_bands=new BandButtonItem(this); m_bands->setColumns(5); m_modes=new ModeButtonItem(this); m_modes->setColumns(5);
        // The face lays out two rows of five mode buttons (layoutChildren).
        // The mode grid's SPEC and DRM stay hidden here, so the face keeps
        // the ten modes it showed before the twelve-mode grid.
        m_modes->setVisibleBits(m_modes->visibleBits() & ~((1u<<int(DSPMode::SPEC))|(1u<<int(DSPMode::DRM))));
        m_bands->setAllButtonsAvailable(false,"No live slice is attached"); m_modes->setAllButtonsAvailable(false,"No live slice is attached");
    }
    if(m_face==Face::Clock || m_face==Face::Contest) { m_clock=new ClockItem(this,false); }
    // Off: yyyy-MM-dd and the earlier time format, as the clock painted
    // before the option existed. New clock faces take
    // kClockPresetThetisDefaults (applyNewItemDefaults).
    if(m_clock) { m_config["thetisFormat"]=false; }
    setBindingId(m_channels.isEmpty() ? -1 : m_channels.first().binding); configureDynamics();
}
QString CompositePresetItem::typeId() const {
    static const QStringList ids{"meter.powerSwr","meter.ananMulti","meter.crossNeedle","meter.magicEye","meter.signalText","meter.historyGraph","meter.vfoDisplay","meter.clock","meter.contest"}; return ids[int(m_face)];
}
void CompositePresetItem::configureDynamics() {
    if (m_face == Face::Anan) {
        if (m_motionTimer) { m_motionTimer->stop(); }
        m_motion.fill(NeedleMotion{}, m_channels.size());
        m_txInset.reset();
        resetAnanPeak();
    }
    m_ananSupplyActive = false;
    m_radioPairConfirmed=false;
    m_crossInput={-1,-1};
    for(Channel& channel:m_channels) { const QJsonObject& c=channel.config; channel.dynamics.configure(c["attack"].toDouble(),c["decay"].toDouble(),c["updateIntervalMs"].toInt(),c["historyMs"].toInt(),c["ignoreHistoryMs"].toInt()); channel.dynamics.reset(channel.calibration.firstKey()-(m_aboveS9 && isReceiveSignalBinding(channel.binding)?20:0)); }
    m_samples.clear(); m_lastFrame=-1; m_lastHistorySample=-1;
    m_samples2.clear(); m_lastHistorySample2=-1;
}
QSet<int> CompositePresetItem::readingBindings() const
{
    QSet<int> result;
    for (int i = 0; i < m_channels.size(); ++i) {
        // Match pushBindingValue. A secondary MMIO needle does not read
        // this radio binding, but another needle may still need it.
        if (channelFromMmio(i) || readsOwnSource(i)) {
            continue;
        }
        // A main needle fed by its own data source (MMIO) keeps that value;
        // the radio binding is not read for it.
        if (i == 0 && hasMmioBinding()) {
            continue;
        }
        const int id = i == 0 ? bindingId() : m_channels[i].binding;
        if (id >= 0) {
            result.insert(id);
        }
    }
    if (m_face == Face::Anan && m_config["showInsets"].toBool()) {
        // Never subscribe to the radio behind a mapped MMIO needle.
        const int binding = m_config["txInset"].toInt();
        bool mapped = false;
        for (const auto& channel : m_channels) {
            if (channel.binding == binding) { mapped = true; break; }
        }
        if (!mapped) { result.insert(binding); }
    }
    return result;
}
void CompositePresetItem::applyHeldPowerValues()
{
    bool restored = false;
    for (int i = 0; i < m_channels.size(); ++i) {
        const int binding = i == 0 ? bindingId() : m_channels[i].binding;
        if (binding != MeterBinding::TxPower
            && binding != MeterBinding::TxReversePower
            && binding != MeterBinding::TxSwr) {
            continue;
        }
        // A channel fed by the data source (MMIO) keeps its own last
        // transmitted value; the radio-binding cache never saw it.  Replaying
        // a missing radio value here used to zero the reflected needle.
        bool haveValue = false;
        double value = 0.0;
        const bool fromMmio = hasMmioBinding() && (i == 0 || channelFromMmio(i));
        if (fromMmio) {
            const auto held = m_lastMmioPower.constFind(i);
            if (held != m_lastMmioPower.constEnd()) { value = *held; haveValue = true; }
        }
        if (!haveValue) {
            const auto cached = m_lastPowerReading.constFind(binding);
            if (cached != m_lastPowerReading.constEnd()) {
                value = *cached;
                haveValue = true;
            } else if (binding == MeterBinding::TxSwr) {
                // A face that never saw SWR still reads 1.0 rather than 0.
                value = 1.0;
                haveValue = true;
            }
        }
        if (!haveValue) { continue; }
        setBindingUnavailable(binding, QString());
        setBindingSupport(binding, BindingSupport::Supported);
        m_channels[i].dynamics.push(value, true);
        if (i == 0) { m_value = value; }
        restored = true;
    }
    if (restored) { markPresentationDirty(true); }
}

void CompositePresetItem::setReadingHold(bool on)
{
    if (on == m_readingHold) { return; }
    m_readingHold = on;
    if (!on) { return; }
    // Enabling Hold off-air: the live readings have already gone to zero, so
    // restore the last transmitted power/reflected/SWR into the channels.
    applyHeldPowerValues();
}

void CompositePresetItem::pushBindingValue(int binding, double reading)
{
    pushSample(binding, reading, std::nullopt);
}

void CompositePresetItem::pushHardwareVoltage(double pa, std::optional<double> supply)
{
    pushSample(MeterBinding::HwVolts, pa, supply);
}

void CompositePresetItem::setAnanSupplyActive(bool active)
{
    if (m_ananSupplyActive == active) { return; }
    m_ananSupplyActive = active;
    m_motion[1] = {};
    // A PA peak or previous needle position cannot describe a different sensor.
    m_channels[1].dynamics.reset(m_channels[1].calibration.firstKey());
    markPresentationDirty(true);
}

QString CompositePresetItem::channelDisplayName(int channel) const
{
    if (channel < 0 || channel >= m_channels.size()) { return {}; }
    return channel == 1 && m_ananSupplyActive ? QStringLiteral("PSU") : m_channels[channel].name;
}

void CompositePresetItem::pushSample(int binding, double reading, std::optional<double> supply)
{
    if (binding == MeterBinding::TxReversePower && m_displayPowerTop > 0.0 && followsPowerOutput()) {
        return;
    }
    // Hold: keep the last transmitted power/reflected/SWR even while Hold is
    // off, so switching Hold on after unkey can bring the needles back. Cache
    // only while transmitting: 0 W reflected and 1.0 SWR are valid TX readings
    // and must be kept, while the off-air zeros must not replace them.
    if (transmitting() && std::isfinite(reading)
        && (binding == MeterBinding::TxPower
            || binding == MeterBinding::TxReversePower
            || binding == MeterBinding::TxSwr)) {
        m_lastPowerReading.insert(binding, reading);
        // The face's own data source (MMIO) does not pass through the radio
        // binding cache above; keep its channel 0 value for Hold too.  The
        // largest sample survives the unkey decay.
        if (hasMmioBinding() && binding == bindingId()) {
            const auto existing = m_lastMmioPower.constFind(0);
            if (existing == m_lastMmioPower.constEnd() || reading > *existing) {
                m_lastMmioPower.insert(0, reading);
            }
        }
    }
    // Hold: off-air, the TX power / reflected / SWR needles keep the last
    // transmitted reading. Other bindings (signal, temps) stay live.
    if (m_readingHold
        && (binding == MeterBinding::TxPower
            || binding == MeterBinding::TxReversePower
            || binding == MeterBinding::TxSwr)) {
        return;
    }
    if (binding == MeterBinding::HwVolts && m_face == Face::Anan) {
        const Channel& volts = m_channels[1];
        setAnanSupplyActive(supply && std::isfinite(*supply) && !isNoMeterReading(*supply)
            && volts.binding == binding && !channelFromMmio(1)
            && volts.name == QStringLiteral("Volts") && volts.units == QStringLiteral("V")
            && bindingSupport(binding) != BindingSupport::Unsupported
            && bindingUnavailableReason(binding).isEmpty());
    }
    const bool available=bindingSupport(binding)!=BindingSupport::Unsupported && bindingUnavailableReason(binding).isEmpty() && std::isfinite(reading) && (hasMmioBinding() || !isNoMeterReading(reading));
    if (m_face == Face::Anan) {
        if (!available && binding == bindingId()) { resetAnanPeak(); }
        if (m_tx && binding == m_config["txInset"].toInt()) {
            std::optional<double> next;
            if (binding == MeterBinding::HwVolts && m_ananSupplyActive) {
                next = supply;
            } else if (available && !isNoMeterReading(reading)) {
                next = reading;
            }
            if (next != m_txInset) {
                m_txInset = next;
                markPresentationDirty(false);
            }
        }
    }
    for(int i=0;i<m_channels.size();++i) {
        if(channelFromMmio(i) || readsOwnSource(i)) { continue; }
        if(binding==(i==0?bindingId():m_channels[i].binding)) {
            const bool hadReading=m_channels[i].dynamics.hasReading();
            if (m_face==Face::Cross) {
                double& raw=i==0 ? m_crossInput.rx() : m_crossInput.ry();
                if (!available || raw!=reading) { m_radioPairConfirmed=false; }
                raw=available ? reading : -1;
            }
            if (i == 1 && m_ananSupplyActive && supply) {
                m_channels[i].dynamics.push(*supply, true);
            } else {
                m_channels[i].dynamics.push(reading, available);
                if (!available && m_face == Face::Anan) { m_motion[i] = {}; }
            }
            if(m_face==Face::Anan && bindingSupport(binding)==BindingSupport::Unknown && hadReading!=m_channels[i].dynamics.hasReading()) { markPresentationDirty(true); }
            if(i==0) { m_value=reading; }
        }
    }
}
void CompositePresetItem::setBindingUnavailable(int binding,const QString& reason) {
    MeterItem::setBindingUnavailable(binding,reason);
    if (!reason.isEmpty()) { clearAnanReading(binding); }
    if (binding == MeterBinding::HwVolts && !reason.isEmpty()) { setAnanSupplyActive(false); }
    if(!reason.isEmpty()) {
        if (m_face==Face::Cross && readingBindings().contains(binding)) { m_radioPairConfirmed=false; }
        for(int i=0;i<m_channels.size();++i) {
            if(channelFromMmio(i) || readsOwnSource(i)) { continue; }
            if(binding==(i==0?bindingId():m_channels[i].binding)) {
                const bool hadReading=m_channels[i].dynamics.hasReading();
                m_channels[i].dynamics.push(0,false);
                if (m_face == Face::Anan) { m_motion[i] = {}; }
                if(m_face==Face::Anan && bindingSupport(binding)==BindingSupport::Unknown && hadReading) { markPresentationDirty(true); }
            }
        }
    }
}
void CompositePresetItem::setBindingSupport(int binding,BindingSupport support) {
    if(bindingSupport(binding)==support) { return; }
    MeterItem::setBindingSupport(binding,support);
    clearAnanReading(binding);
    if (binding == MeterBinding::HwVolts) { setAnanSupplyActive(false); }
    if (m_face==Face::Cross && readingBindings().contains(binding)) { m_radioPairConfirmed=false; }
    for(int i=0;i<m_channels.size();++i) {
        if(readsOwnSource(i)) { continue; }
        if (binding == (i == 0 ? bindingId() : m_channels[i].binding)) {
            m_channels[i].dynamics.push(0,false);
            if (m_face == Face::Anan) { m_motion[i] = {}; }
        }
    }
    markPresentationDirty(true);
}
void CompositePresetItem::clearAnanReading(int binding)
{
    if (m_face != Face::Anan) { return; }
    if (binding == bindingId()) { resetAnanPeak(); }
    if (binding == m_config["txInset"].toInt() && m_txInset) {
        m_txInset.reset();
        markPresentationDirty(false);
    }
}

void CompositePresetItem::resetAnanPeak()
{
    if (m_signalPeak && !m_motion.isEmpty()) { m_motion[0] = {}; }
    m_signalPeak.reset();
    m_heldPeak.reset();
    m_peakStart = -1;
    m_holdUntil = -1;
    markPresentationDirty(false);
}

bool CompositePresetItem::showSignalPeak() const
{
    return !m_tx && !hasMmioBinding() && bindingId() == MeterBinding::SignalPeak
        && m_config["signalPeak"].toBool();
}

bool CompositePresetItem::advanceAnanPeaks(qint64 now, double level)
{
    // Match SMeterWidget's two independent indicators on the existing
    // presentation clock. Never feed a held value into the measurement.
    if (m_tx || hasMmioBinding() || !isReceiveSignalBinding(bindingId())) { return false; }
    if (now < m_lastFrame) { resetAnanPeak(); }
    const auto oldPeak = m_signalPeak;
    const auto oldHold = m_heldPeak;
    if (showSignalPeak()) {
        constexpr qint64 kResetMs = 10000;
        constexpr double kDecayDbPerMs = 0.5 / 50.0;
        if (!m_signalPeak || now - m_peakStart >= kResetMs) {
            m_peakStart = now;
            m_signalPeak = level;
        } else {
            m_signalPeak = qMax(level, *m_signalPeak - (now - m_lastFrame) * kDecayDbPerMs);
        }
    }
    if (m_config["rxPeakHold"].toBool()) {
        constexpr qint64 kHoldMs = 1000; // SMeterWidget::m_peakHoldTimeMs
        if (!m_heldPeak || level >= *m_heldPeak) {
            m_heldPeak = level;
            m_holdUntil = now + kHoldMs;
        } else if (now > m_holdUntil) {
            const double seconds = (now - qMax(m_holdUntil, m_lastFrame)) / 1000.0;
            m_heldPeak = qMax(level, *m_heldPeak - seconds * m_config["peakDecay"].toInt());
        }
    }
    return oldPeak != m_signalPeak || oldHold != m_heldPeak;
}

double CompositePresetItem::displayedNeedleValue(int index) const
{
    if (index < 0 || index >= m_channels.size()) { return 0.0; }
    const auto& dynamics = m_channels[index].dynamics;
    if (index >= m_motion.size() || !m_motion[index].ready || !dynamics.hasReading()) {
        return dynamics.value();
    }
    return m_motion[index].shown;
}

void CompositePresetItem::animateNeedles()
{
    bool moving = false;
    bool changed = false;
    for (int i = 0; i < m_motion.size(); ++i) {
        auto& motion = m_motion[i];
        if (!motion.elapsed.isValid()) { continue; }
        const auto& dynamics = m_channels[i].dynamics;
        if (!dynamics.hasReading() || !channelVisible(i)) {
            motion = {};
            continue;
        }
        const double fraction = qMin(1.0, double(motion.elapsed.elapsed()) / motion.durationMs);
        const double target = i == 0 && m_signalPeak ? *m_signalPeak : dynamics.value();
        motion.shown = std::lerp(motion.start, target, fraction);
        changed = true;
        if (fraction >= 1.0) { motion.elapsed.invalidate(); }
        else { moving = true; }
    }
    if (!moving) { m_motionTimer->stop(); }
    if (changed) { emit needleMoved(); }
}

bool CompositePresetItem::advanceMeter(qint64 now) {
    bool changed=false;
    // A restarted presentation clock cannot retain samples from its future.
    // Channel dynamics keep their independent sampling/reset policy.
    if(m_face==Face::History && m_lastFrame>=0 && now<m_lastFrame) {
        changed=!m_samples.isEmpty() || !m_samples2.isEmpty(); m_samples.clear(); m_lastHistorySample=-1;
        m_samples2.clear(); m_lastHistorySample2=-1;
    }
    const auto oldSize=m_samples.size(); m_samples.removeIf([&](const Sample& sample) { return now-sample.time>=m_config["historyMs"].toInt(); }); changed=(m_samples.size()!=oldSize) || changed;
    const auto oldSize2=m_samples2.size(); m_samples2.removeIf([&](const Sample& sample) { return now-sample.time>=m_config["historyMs"].toInt(); }); changed=(m_samples2.size()!=oldSize2) || changed;
    for (int i = 0; i < m_channels.size(); ++i) {
        Channel& channel = m_channels[i];
        const double before = i == 0 && m_signalPeak ? *m_signalPeak : channel.dynamics.value();
        changed = channel.dynamics.advance(now) || changed;
        if (m_face != Face::Anan) { continue; }
        auto& motion = m_motion[i];
        if (!channelVisible(i) || !channel.dynamics.hasReading()) {
            motion = {};
            continue;
        }
        // Only the pointer interpolates. Readouts, peaks and the history fan
        // keep their sampled values. Start a new source at its first reading.
        if (i == 0) { changed = advanceAnanPeaks(now, channel.dynamics.value()) || changed; }
        const double target = i == 0 && m_signalPeak ? *m_signalPeak : channel.dynamics.value();
        constexpr int kFrameMs = 33; // SMeterWidget::kNeedleAnimationIntervalMs
        const int interval = channel.config["updateIntervalMs"].toInt();
        if (!motion.ready || !m_config["smoothNeedles"].toBool(true) || interval <= kFrameMs || !receivers(SIGNAL(needleMoved()))) {
            motion.elapsed.invalidate();
            motion.shown = target;
            motion.ready = true;
        } else if (before != target) {
            motion.start = motion.shown;
            motion.durationMs = qMin(interval, 3 * kFrameMs);
            motion.elapsed.start();
            if (!m_motionTimer) {
                m_motionTimer = new QTimer(this);
                m_motionTimer->setTimerType(Qt::PreciseTimer);
                m_motionTimer->setInterval(kFrameMs);
                connect(m_motionTimer, &QTimer::timeout, this, &CompositePresetItem::animateNeedles);
            }
            if (!m_motionTimer->isActive()) { m_motionTimer->start(); }
        }
    }
    if (m_face==Face::Cross) {
        const bool guides=crossGuidesAvailable();
        if (m_lastCrossGuides!=guides) {
            m_lastCrossGuides=guides;
            markPresentationDirty(true);
        }
    }
    if(m_face==Face::History && !m_channels.isEmpty() && m_channels[0].dynamics.hasReading() && (m_lastHistorySample<0 || now-m_lastHistorySample>=m_channels[0].config["updateIntervalMs"].toInt())) {
        m_samples.append({now,m_channels[0].dynamics.value()}); m_lastHistorySample=now; const int duration=m_config["historyMs"].toInt(); m_samples.removeIf([&](const Sample& s) { return now-s.time>=duration; });
        const int extra=m_samples.size()-m_config["historyCapacity"].toInt(); if(extra>0) { m_samples.remove(0,extra); } changed=true;
    }
    // Trace 2 samples its own reading on its own clock.
    if(m_face==Face::History && trace2Shown() && m_channels[1].dynamics.hasReading() && (m_lastHistorySample2<0 || now-m_lastHistorySample2>=m_channels[1].config["updateIntervalMs"].toInt())) {
        m_samples2.append({now,m_channels[1].dynamics.value()}); m_lastHistorySample2=now;
        const int extra=m_samples2.size()-m_config["historyCapacity"].toInt(); if(extra>0) { m_samples2.remove(0,extra); } changed=true;
    }
    const bool clock=m_clock && (m_lastFrame<0 || now/250!=m_lastFrame/250); m_lastFrame=now; const bool dirty=m_presentationDirty; m_presentationDirty=false; return changed || clock || dirty;
}
void CompositePresetItem::resetForTxTransition(bool tx) { m_tx=tx; if (tx) { m_lastMmioPower.clear(); } configureDynamics(); if(m_face==Face::Anan) { markPresentationDirty(true); } if(m_vfo) { m_vfo->setTransmitting(tx); } if(m_bands) { m_bands->setTransmitting(tx); m_modes->setTransmitting(tx); } if (!tx && m_readingHold) { applyHeldPowerValues(); } }
void CompositePresetItem::resetRxSource()
{
    if (hasMmioBinding()) { return; }
    if (m_face == Face::Anan) { resetAnanPeak(); }
    bool changed = false;
    for (int i = 0; i < m_channels.size(); ++i) {
        const int binding = i == 0 ? bindingId() : m_channels[i].binding;
        if (binding < MeterBinding::SignalPeak || binding > MeterBinding::PbSnr) { continue; }
        if (channelFromMmio(i) || readsOwnSource(i)) { continue; }
        Channel& channel = m_channels[i];
        if (m_face == Face::Anan) { m_motion[i] = {}; }
        channel.dynamics.reset(channel.calibration.firstKey() - (m_aboveS9 && isReceiveSignalBinding(binding) ? 20 : 0));
        if (i == 0) {
            m_value = kNoMeterReadingDbm;
            m_samples.clear();
            m_lastHistorySample = -1;
        }
        changed = true;
    }
    if (changed) { markPresentationDirty(m_face == Face::Anan); }
}
int CompositePresetItem::mmioChannel(int index) const {
    // ANAN: MMIOVariableIndex 0..6 on Signal, Volts, Amps, Power, SWR,
    // Compression and ALC group, our channels 0..6.
    // From Thetis MeterManager.cs:23799,23842,23870,23939,24002,24034,24066 [v2.10.3.15]
    // Thetis's ApplySettingsForMeterGroup leaves them unapplied for ANANMM:
    //TODO ananmm not done yet [original inline comment from MeterManager.cs:27906]
    // Cross: variable 0 is Forward (PWR), 1 is Reflected (REVERSE_PWR).
    // From Thetis MeterManager.cs:22656,24152,24222,27906-27918 [v2.10.3.15]
    // Signal history: variable 2 is the right axis, trace 2.
    // From Thetis MeterManager.cs:22670,26952-26955,18132-18163 [v2.10.3.15]
    if(index<0 || index>=m_channels.size()) { return -1; }
    if(m_face==Face::Anan || m_face==Face::Cross) { return index; }
    if(m_face==Face::History && index==1) { return 1; }
    return -1;
}
void CompositePresetItem::setSecondaryValue(int index,double value) {
    const int i=mmioChannel(index);
    if(i<1) { return; }
    if (i == 1) { setAnanSupplyActive(false); }
    const int binding=m_channels[i].binding;
    const bool hadReading=m_channels[i].dynamics.hasReading();
    // Keep each data-source channel's last transmitted value.  Hold replays it
    // after unkey, so SWR and reflected stay at the TX reading like power.
    // Keep the largest sample: the forward power collapses at unkey and the
    // helper's computed reflected power follows it to zero in the same poll,
    // so "last sample" would freeze the decay instead of the transmission.
    if (transmitting() && std::isfinite(value)) {
        const auto existing = m_lastMmioPower.constFind(i);
        if (existing == m_lastMmioPower.constEnd() || value > *existing) {
            m_lastMmioPower.insert(i, value);
        }
    } else if (m_readingHold) {
        const auto held = m_lastMmioPower.constFind(i);
        if (held != m_lastMmioPower.constEnd()) { value = *held; }
    }
    m_channels[i].dynamics.push(value,std::isfinite(value));
    if (m_face == Face::Anan && !std::isfinite(value)) { m_motion[i] = {}; }
    if(m_face==Face::Anan && bindingSupport(binding)!=BindingSupport::Supported && hadReading!=m_channels[i].dynamics.hasReading()) { markPresentationDirty(true); }
}
bool CompositePresetItem::trace2Shown() const {
    return m_face==Face::History && m_channels.size()>1 && (m_config.value(QStringLiteral("trace2Context")).isObject() || channelFromMmio(1));
}
QJsonObject CompositePresetItem::trace2SourceContext(const QJsonObject& entryContext) const {
    if(!trace2Shown() || !m_config.value(QStringLiteral("trace2Context")).isObject()) { return {}; }
    QJsonObject context=trace2Context();
    // A trace that names no radio session reads the entry's.
    const QString session=entryContext.value(QStringLiteral("sessionId")).toString();
    if(!context.contains(QStringLiteral("sessionId")) && !session.isEmpty()) { context[QStringLiteral("sessionId")]=session; }
    return context;
}
void CompositePresetItem::pushTrace2Value(double reading) {
    if(!trace2Shown() || trace2FromDataSource()) { return; }
    const bool available=m_trace2Unavailable.isEmpty() && std::isfinite(reading) && !isNoMeterReading(reading);
    m_channels[1].dynamics.push(reading,available);
}
void CompositePresetItem::resetTrace2() {
    if(m_face!=Face::History || m_channels.size()<2) { return; }
    Channel& channel=m_channels[1];
    channel.dynamics.reset(channel.calibration.firstKey()-(m_aboveS9 && isReceiveSignalBinding(channel.binding)?20:0));
    m_samples2.clear(); m_lastHistorySample2=-1; markPresentationDirty();
}
void CompositePresetItem::setTrace2Unavailable(const QString& reason) {
    if(m_face!=Face::History || m_channels.size()<2 || m_trace2Unavailable==reason) { return; }
    m_trace2Unavailable=reason;
    if(!reason.isEmpty() && !trace2FromDataSource()) { m_channels[1].dynamics.push(0,false); }
    markPresentationDirty(true);
}
bool CompositePresetItem::darkFaceArtAvailable() const {
    if(m_config.value("classicDial").toBool()) { return true; }
    return !m_faceArtBase.isEmpty() && ImageItem::variantPath(m_faceArtBase,true,0.0)!=ImageItem::variantPath(m_faceArtBase,false,0.0);
}
QString CompositePresetItem::trace2ReadoutText() const {
    if(!m_trace2Unavailable.isEmpty()) { return m_trace2Unavailable; }
    if(m_channels.size()<2 || !m_channels[1].dynamics.hasReading()) { return QStringLiteral("--"); }
    return QString::number(m_channels[1].dynamics.value(),'f',1)+QLatin1Char(' ')+m_config["units"].toString();
}
QRectF CompositePresetItem::trace2ReadoutRect(int width,int height) const {
    // Bottom right, beside the "Recent" line: paintHistory's arithmetic.
    const QRectF outer=pixelRect(width,height);
    const double scale=objectTextScale(outer,{260,120});
    const QRectF r=outer.adjusted(44*scale,28*scale,-14*scale,-22*scale);
    return {outer.left()+outer.width()*.66,r.bottom()+3*scale,outer.width()*.34-4*scale,18*scale};
}
bool CompositePresetItem::primaryNeedle(int channel) const {
    // From Thetis MeterManager.cs:23793,23933,24148 [v2.10.3.15] — ni.Primary:
    // ANAN Signal and Power, Cross Forward. The others take SubMarkerColour
    // (MeterManager.cs:27987 [v2.10.3.15]).
    if(m_face==Face::Anan) { return channel==0 || channel==3; }
    return channel==0;
}
QColor CompositePresetItem::optionalColor(const char* key,const QColor& fallback) const {
    const QString value=m_config.value(QLatin1String(key)).toString();
    return value.isEmpty()?fallback:lookColor(m_config,key);
}
QColor CompositePresetItem::lookColor(const QJsonObject& config,const char* key) const {
    // Faces name their keys "<kind>.<key>", channels "<kind>.<channel>.<key>".
    QString field=m_kind+QLatin1Char('.');
    if (&config!=&m_config) {
        // A user-editable caption is not a workspace colour field.
        QString name=config.value(QLatin1String("name")).toString();
        if (m_face==Face::Cross) {
            name=&config==&m_channels[0].config ? QStringLiteral("Forward") : QStringLiteral("Reflected");
        }
        field+=name+QLatin1Char('.');
    }
    return ItemColourLook::effective(field+QLatin1String(key),color(config,key),this);
}
QString CompositePresetItem::faceArtPath(double diagonalPx) const {
    // From Thetis MeterManager.cs:27997 [v2.10.3.15] — the primary image takes
    // the group's DarkMode; renderImage picks the -dark file when present.
    return ImageItem::variantPath(m_faceArtBase,m_config.value(QStringLiteral("darkMode")).toBool(false),diagonalPx);
}
void CompositePresetItem::applyNewItemDefaults() {
    MeterItem::applyNewItemDefaults();
    if(m_face==Face::Clock) {
        // New clock faces draw Thetis's time and date strings
        // (kClockPresetThetisDefaults, CompositePresetItem.h).
        const ClockPresetThetisDefaults& d=kClockPresetThetisDefaults;
        if(!applyConfiguration({{"thetisFormat",d.thetisFormat},{"show24Hour",d.show24Hour}})) { qCWarning(lcMeter)<<"Composite new-item defaults rejected"<<typeId(); }
        return;
    }
    if(m_face==Face::Vfo) {
        // New VFO display faces take the VFO display item's Thetis values
        // (kVfoPresetThetisDefaults, CompositePresetItem.h). The Contest
        // face's VFO keeps its look.
        const VfoPresetThetisDefaults& d=kVfoPresetThetisDefaults; const VfoDisplayThetisDefaults& v=d.display;
        const auto hex=[](QRgb rgb) { return QColor::fromRgb(rgb).name(QColor::HexArgb); };
        const QJsonObject edit{{"displayMode",d.displayMode},{"vfoLayout",int(v.layout)},{"vfoShowBandText",v.showBandText},
            {"vfoFrequencyColor",hex(v.frequencyColour)},{"vfoModeColor",hex(v.modeColour)},{"vfoFilterColor",hex(v.filterColour)},{"vfoBandColor",hex(v.bandColour)},
            {"vfoTitleColor",hex(v.titleColour)},{"vfoSmallDigitsColor",hex(v.frequencySmallColour)},{"vfoBandTextColor",hex(v.bandTextColour)},
            {"vfoSplitBackColor",hex(v.splitBackColour)},{"vfoSplitColor",hex(v.splitColour)},{"vfoDigitHighlightColor",hex(v.digitHighlightColour)},
            {"vfoRxColor",hex(v.rxColour)},{"vfoTxColor",hex(v.txColour)},{"vfoLockColor",hex(v.lockColour)},{"vfoSyncColor",hex(v.syncColour)},
            {"vfoBackgroundColor",hex(v.backColour)}};
        if(!applyConfiguration(edit)) { qCWarning(lcMeter)<<"Composite new-item defaults rejected"<<typeId(); }
        return;
    }
    if(m_face==Face::Eye) {
        // New magic eyes take Thetis's AddMagicEye / clsMagicEyeItem values
        // (kMagicEyeThetisDefaults, MagicEyeItem.h). Thetis's "eye-bezel"
        // art is not bundled, so a new eye starts with no bezel.
        const MagicEyeItemThetisDefaults& d=kMagicEyeThetisDefaults;
        QJsonArray channels=configuration()["channels"].toArray();
        QJsonObject signal=channels.first().toObject();
        signal["attack"]=double(d.attackRatio); signal["decay"]=double(d.decayRatio);
        signal["color"]=QColor::fromRgb(d.colour).name(QColor::HexArgb);
        signal["bindingId"]=d.bindingId; signal["showHistory"]=d.showHistory;
        signal["historyMs"]=d.historyDurationMs; signal["ignoreHistoryMs"]=d.ignoreHistoryMs;
        signal["historyColor"]=QColor::fromRgba(d.historyColour).name(QColor::HexArgb);
        channels[0]=signal;
        const QJsonObject edit{{"eyeScale",double(d.eyeScale)},{"bezelScale",double(d.bezelScale)},{"bezelImage",QString()},{"channels",channels}};
        if(!applyConfiguration(edit)) { qCWarning(lcMeter)<<"Composite new-item defaults rejected"<<typeId(); }
        return;
    }
    if(m_face==Face::SignalText) {
        // New signal text faces take Thetis's AddSMeterBarText and
        // clsSignalText values (kSignalTextThetisDefaults, SignalTextItem.h).
        const SignalTextItemThetisDefaults& d=kSignalTextThetisDefaults;
        QJsonArray channels=configuration()["channels"].toArray();
        QJsonObject signal=channels.first().toObject();
        signal["attack"]=double(d.attackRatio); signal["decay"]=double(d.decayRatio);
        signal["color"]=QColor::fromRgb(d.fontColour).name(QColor::HexArgb);
        signal["bindingId"]=d.bindingId; signal["showHistory"]=d.showHistory; signal["peakHold"]=d.peakHold;
        signal["historyMs"]=d.historyDurationMs; signal["ignoreHistoryMs"]=d.ignoreHistoryMs;
        channels[0]=signal;
        const auto name=[](QRgb rgb) { return QColor::fromRgb(rgb).name(QColor::HexArgb); };
        const QJsonObject edit{{"backdropColor",name(d.backgroundColour)},{"fontSize",int(d.fontSize)},{"showReadout",d.showValue},
            {"showPeakValue",d.showPeakValue},{"peakValueColor",name(d.peakValueColour)},{"showSubMarker",d.showSubMarker},
            {"subMarkerColor",name(d.subMarkerColour)},{"showType",d.showType},{"typeColor",name(d.typeColour)},{"channels",channels}};
        if(!applyConfiguration(edit)) { qCWarning(lcMeter)<<"Composite new-item defaults rejected"<<typeId(); }
        return;
    }
    if(m_face==Face::History) {
        // New signal history faces take Thetis's trace colors: axis 0 Red,
        // axis 1 Yellow. Trace 2 starts off, as Thetis's _show_scale_1.
        // From Thetis MeterManager.cs:17530-17531 [v2.10.3.15]
        QJsonArray channels=configuration()["channels"].toArray();
        QJsonObject first=channels[0].toObject(); first["color"]=QColor(Qt::red).name(QColor::HexArgb); channels[0]=first;
        QJsonObject second=channels[1].toObject(); second["color"]=QColor(Qt::yellow).name(QColor::HexArgb); channels[1]=second;
        if(!applyConfiguration({{"channels",channels}})) { qCWarning(lcMeter)<<"Composite new-item defaults rejected"<<typeId(); }
        return;
    }
    const CompositeFaceThetisDefaults* defaults=m_face==Face::Anan?&kAnanThetisDefaults:m_face==Face::Cross?&kCrossThetisDefaults:m_face==Face::PowerSwr?&kPowerSwrThetisDefaults:nullptr;
    if(!defaults) { return; }
    const auto name=[](QRgb rgb) { return rgb==0?QString():QColor::fromRgba(rgb).name(QColor::HexArgb); };
    QJsonObject edit;
    const QJsonObject values{{"powerLimitW",defaults->powerLimitW},{"powerScaleColor",name(defaults->powerScaleColour)},
        {"peakHoldColor",name(defaults->peakHoldColour)},{"peakValueColor",name(defaults->peakValueColour)},
        {"subNeedleColor",name(defaults->subNeedleColour)},{"shadow",defaults->shadow},{"classicDial",true},{"darkMode",defaults->darkMode}};
    for(auto it=values.begin();it!=values.end();++it) { if(m_config.contains(it.key())) { edit[it.key()]=it.value(); } }
    if(!applyConfiguration(edit)) { qCWarning(lcMeter)<<"Composite new-item defaults rejected"<<typeId(); }
}
void CompositePresetItem::setPowerScale(int watts) {
    if(watts>0 && (watts!=m_powerScale || m_displayPowerTop>0.0)) {
        m_radioPairConfirmed=false;
        if (m_displayPowerTop > 0.0) { resetCrossPowerSource(); }
        m_powerScale=watts; m_displayPowerTop=0.0; m_legalMarkerW=0.0;
        markPresentationDirty(true);
    }
}
void CompositePresetItem::setPowerScale(int visualLimitWatts,double topWatts) {
    if(visualLimitWatts<=0 || topWatts<=0.0) { return; }
    if(m_displayPowerTop!=topWatts || m_legalMarkerW!=visualLimitWatts) {
        m_radioPairConfirmed=false;
        if (m_displayPowerTop <= 0.0) { resetCrossPowerSource(); }
        m_displayPowerTop=topWatts; m_legalMarkerW=visualLimitWatts;
        markPresentationDirty(true);
    }
}
bool CompositePresetItem::hasLegalMarker(int i) const {
    return i>=0 && i<m_channels.size() && legalMarkerW()>0.0
        && (i==0?bindingId():m_channels[i].binding)==MeterBinding::TxPower
        && m_channels[i].config["normalisePower"].toBool();
}
double CompositePresetItem::powerBasisForChannel(int i) const {
    const Channel& channel=m_channels[i];
    // Per-item power limit: value *= 100 / MaxPower on the needles Thetis
    // gives it (ANAN Power, Cross Forward and Reflected, the PWR bar).
    // From Thetis MeterManager.cs:27960,27985,28292 [v2.10.3.15]
    const double limit=m_config.value(QStringLiteral("powerLimitW")).toDouble(0.0);
    if(limit>0.0 && channel.config["normalisePower"].toBool()) { return limit; }
    if (m_displayPowerTop > 0.0 && i == 1 && followsPowerOutput()
        && channel.config["normalisePower"].toBool() && m_channels[0].calibration.lastKey() > 0.0) {
        // Use the forward channel's basis for both calibrated scales, as
        // on the radio. The default 100 and 20 endpoints stay in proportion.
        return m_displayPowerTop * 100.0 / m_channels[0].calibration.lastKey();
    }
    if(m_displayPowerTop>0.0 && (i==0?bindingId():channel.binding)==MeterBinding::TxPower
        && channel.calibration.lastKey()>0.0) {
        // Preserve every relative curve point; its existing endpoint maps
        // to the display top. The legal marker never defines this basis.
        return m_displayPowerTop*100.0/channel.calibration.lastKey();
    }
    return m_powerScale;
}
void CompositePresetItem::setFrequency(qint64 hz) { if(m_vfo && m_vfo->frequency()!=hz) { markPresentationDirty(); } if(m_vfo) { m_vfo->setFrequency(hz); m_vfo->setUnavailableText(hz>0?QString():QStringLiteral("No live slice reading")); } }
void CompositePresetItem::setModeLabel(const QString& text) { if(m_stateMode!=text) { m_stateMode=text; markPresentationDirty(); } if(m_vfo) { m_vfo->setModeLabel(text); } }
void CompositePresetItem::setBandLabel(const QString& text) { if(m_stateBand!=text) { m_stateBand=text; markPresentationDirty(); } if(m_vfo) { m_vfo->setBandLabel(text); } }
void CompositePresetItem::setUnavailableText(const QString& text) { if(m_stateUnavailable!=text) { m_stateUnavailable=text; markPresentationDirty(); } if(m_vfo) { m_vfo->setUnavailableText(text); } if(m_bands) { m_bands->setAllButtonsAvailable(text.isEmpty()&&!m_inert,text); m_modes->setAllButtonsAvailable(text.isEmpty()&&!m_inert,text); } }
QVector<MeterItem*> CompositePresetItem::internalItems() const { QVector<MeterItem*> result; for(auto* child:{static_cast<MeterItem*>(m_vfo),static_cast<MeterItem*>(m_bands),static_cast<MeterItem*>(m_modes),static_cast<MeterItem*>(m_clock)}) { if(child) { result.append(child); } } return result; }
void CompositePresetItem::setPreviewInert(bool inert) { m_inert=inert; for(MeterItem* child:internalItems()) { child->blockSignals(inert); } if(m_bands && inert) { m_bands->setAllButtonsAvailable(false,"Preview controls are inactive"); m_modes->setAllButtonsAvailable(false,"Preview controls are inactive"); } }
int CompositePresetItem::preferredFaceHeight() const {
    int height=m_config["faceHeight"].toInt();
    if(m_face==Face::SignalText) {
        // NereusSDR stack presentation reserves separate lines without rewriting
        // the imported face height or the user's chosen font.
        QFont font; font.setPixelSize(WorkspacePreview::readableTextPixelSize(m_config["fontSize"].toInt()));
        QFont peakFont; peakFont.setPixelSize(WorkspacePreview::readableTextPixelSize(14));
        QFont subFont; subFont.setPixelSize(WorkspacePreview::readableTextPixelSize(signalSubLinePixels()));
        const int lines=int(m_config["showTitle"].toBool())+int(m_config["showReadout"].toBool());
        height=qMax(height,lines*QFontMetrics(font).height()+
            (m_config["showPeakValue"].toBool()?QFontMetrics(peakFont).height():0)+
            (m_config.value("showSubMarker").toBool()?QFontMetrics(subFont).height():0)+12);
    }
    return height;
}
QSize CompositePresetItem::minimumFaceSize() const {
    int width=m_face==Face::Anan || m_face==Face::Cross || m_face==Face::Contest?360:260;
    if(m_face==Face::SignalText) {
        QFont font; font.setPixelSize(WorkspacePreview::readableTextPixelSize(m_config["fontSize"].toInt())); const QFontMetrics metrics(font);
        if(m_config["showTitle"].toBool()) { width=qMax(width,metrics.horizontalAdvance(m_config["title"].toString())+8); }
        if(m_config["showReadout"].toBool()) {
            for(double value:{m_config["minValue"].toDouble(),m_config["maxValue"].toDouble()}) { width=qMax(width,metrics.horizontalAdvance(signalReadout(value))+16); }
        }
    }
    return {width,preferredFaceHeight()};
}
double CompositePresetItem::channelValue(int i) const { return m_channels.value(i).dynamics.value(); }
double CompositePresetItem::channelPeak(int i) const { return m_channels.value(i).dynamics.maxHistory(); }
bool CompositePresetItem::channelHasReading(int i) const { return i>=0 && i<m_channels.size() && m_channels[i].dynamics.hasReading(); }
QString CompositePresetItem::channelUnits(int i) const { return m_channels.value(i).units; }
bool CompositePresetItem::channelVisible(int i) const {
    if(i<0 || i>=m_channels.size()) { return false; } const QJsonObject& c=m_channels[i].config;
    const int group=c["displayGroup"].toInt(); return c["visible"].toBool() && (!c["onlyWhenRx"].toBool() || !m_tx) && (!c["onlyWhenTx"].toBool() || m_tx) && (group==0 || m_config["displayGroup"].toInt()==0 || group==m_config["displayGroup"].toInt());
}
QPointF CompositePresetItem::calibratedPoint(int i,double value) const {
    if(i<0 || i>=m_channels.size()) { return {}; } const Channel& channel=m_channels[i]; const QJsonObject& c=channel.config;
    // From Thetis MeterManager.cs:41048-41118 [v2.10.3.15] — round raw values before source transforms.
    //[2.10.3.9]MW0LGE refactor for speed
    // The classic dials support sub-watt ranges. Preserve the raw input
    // until after the conversion so distinct milliwatt ticks stay distinct.
    if (!usesVectorDial()) { value=std::round(value*100)/100; }
    const int binding=i==0 ? bindingId() : channel.binding;
    if(m_aboveS9 && isReceiveSignalBinding(binding)) { value+=20; }
    if(c["normalisePower"].toBool()) { value*=100.0/powerBasisForChannel(i); }
    const auto& cal=channel.calibration; if(!std::isfinite(value)) { return cal.first(); } if(value<=cal.firstKey()) { return cal.first(); } if(value>=cal.lastKey()) { return cal.last(); }
    auto high=cal.upperBound(value), low=high; --low; const double t=(value-low.key())/(high.key()-low.key()); return low.value()+(high.value()-low.value())*t;
}
QPointF CompositePresetItem::needlePivot(int i,const QRectF& r) const {
    const QJsonObject c=m_channels.value(i).config;
    if(m_face==Face::Anan && !usesVectorDial()) { return AnanFace::toWidget(AnanFace::origin(i,c),r); }
    return r.center()+QPointF(r.width()*c["offsetX"].toDouble(),r.height()*c["offsetY"].toDouble());
}
static std::pair<QPainterPath,QPainterPath> classicGlass(const QRectF& r, bool cross)
{
    const double w=r.width();
    const auto at=[&](double x,double y) { return r.topLeft()+QPointF(x*w,y*r.height()); };
    QPainterPath window;
    window.addRoundedRect(r.adjusted(w*.009,w*.009,-w*.009,-w*.009),w*.023,w*.023);
    QPainterPath foot;
    foot.moveTo(at(0,1));
    foot.lineTo(at(0,cross?.71:.92));
    foot.lineTo(at(.31,.946));
    foot.lineTo(at(.69,.946));
    foot.lineTo(at(1,cross?.71:.92));
    foot.lineTo(at(1,1));
    foot.closeSubpath();
    return {window,foot};
}

bool CompositePresetItem::followsPowerOutput() const
{
    return m_face == Face::Cross && !hasAnyMmioBinding() && bindingId() == MeterBinding::TxPower
        && m_channels[1].binding == MeterBinding::TxReversePower;
}

void CompositePresetItem::updateOutputReflected(double watts)
{
    if (!followsPowerOutput() || m_displayPowerTop <= 0.0) {
        return;
    }
    // This is an accessory reading, independent of the radio's reverse
    // power binding. Mirrored values alone never confirm a common sample.
    m_radioPairConfirmed = false;
    const bool valid = std::isfinite(watts) && watts >= 0.0 && !isNoMeterReading(watts);
    m_crossInput.setY(valid ? watts : -1.0);
    m_channels[1].dynamics.push(valid ? watts : 0.0, valid);
}

void CompositePresetItem::resetCrossPowerSource()
{
    if (!followsPowerOutput()) { return; }
    // A gain/decay tail or held peak from the amplifier is not a radio sample.
    configureDynamics();
    markPresentationDirty(true);
}

void CompositePresetItem::confirmRadioPowerPair(double forward, double reflected)
{
    if (m_face != Face::Cross || !m_tx || !usesVectorDial()
        || hasAnyMmioBinding() || bindingId() != MeterBinding::TxPower
        || m_channels[1].binding != MeterBinding::TxReversePower) {
        return;
    }
    // Reset and newly created faces can have missed one or both identical
    // readings. Seed only missing needles, leaving the dynamics intact.
    if (m_crossInput.x() < 0) {
        pushBindingValue(MeterBinding::TxPower, forward);
    }
    if (m_crossInput.y() < 0) {
        pushBindingValue(MeterBinding::TxReversePower, reflected);
    }
    m_radioPairConfirmed = m_crossInput.x() == forward && m_crossInput.y() == reflected;
}

bool CompositePresetItem::crossGuidesAvailable() const
{
    if (m_face!=Face::Cross || !usesVectorDial() || !m_tx ||
        !m_radioPairConfirmed || m_displayPowerTop>0 || hasMmioBinding() || hasMmioBinding(1) ||
        bindingId()!=MeterBinding::TxPower || m_channels[1].binding!=MeterBinding::TxReversePower ||
        m_crossInput.x()<=0 || m_crossInput.y()<0 || m_crossInput.y()>=m_crossInput.x()) {
        return false;
    }
    const double forward=m_channels[0].dynamics.value();
    const double reflected=m_channels[1].dynamics.value();
    if (!std::isfinite(forward) || !std::isfinite(reflected) ||
        forward<=reflected || reflected<0) { return false; }
    for (int i=0; i<2; ++i) {
        const Channel& ch=m_channels[i];
        const double raw=i==0 ? m_crossInput.x() : m_crossInput.y();
        if (!channelVisible(i) || !ch.dynamics.hasReading() || ch.units!="W" ||
            !ch.config["normalisePower"].toBool() || raw>crossFullScale(i) ||
            ch.dynamics.value()>crossFullScale(i)) { return false; }
    }
    // Independently moved pivots or shortened needles may no longer meet.
    const QRectF dial(0, 0, 1, .782);
    const auto ray=[&](int i) {
        return QLineF(needlePivot(i,dial),needleTip(i,m_channels[i].dynamics.value(),dial));
    };
    QPointF intersection;
    static const auto glass=classicGlass(dial,true);
    return ray(0).intersects(ray(1),&intersection)==QLineF::BoundedIntersection
        && glass.first.contains(intersection) && !glass.second.contains(intersection);
}

double CompositePresetItem::crossFullScale(int i) const {
    const Channel& channel=m_channels[i];
    return channel.calibration.lastKey()
        *(channel.config["normalisePower"].toBool() ? powerBasisForChannel(i)/100. : 1.);
}
QPointF CompositePresetItem::needleTip(int i,double value,const QRectF& r) const {
    const QJsonObject c=m_channels.value(i).config;
    const QPointF pivot=needlePivot(i,r);
    if (m_face==Face::Cross && usesVectorDial() && i>=0 && i<m_channels.size()) {
        // Use the same linear relation between horizontal run per unit rise
        // and sqrt(watts) for ticks and needles. At fixed SWR the two square
        // roots are proportional. With level pivots, eliminating power from
        // the ray equations therefore gives a straight line of intersections.
        constexpr double kZeroRun=2.25;
        // With standard pivots 0.644 widths apart and 0.81-width
        // needles, both tips must reach the centre even at full scale.
        constexpr double kFullRun=.46;
        const double full=crossFullScale(i);
        const double fraction=std::isfinite(value) ? std::clamp(value/full,0.,1.) : 0.;
        const double run=std::lerp(kZeroRun,kFullRun,std::sqrt(fraction));
        const double rise=r.width()*.5*c["lengthFactor"].toDouble()/std::hypot(run,1.);
        return pivot+QPointF((i==0?-run:run)*rise*c["radiusX"].toDouble(),-rise*c["radiusY"].toDouble());
    }
    const QPointF target=calibratedPoint(i,value);
    if(m_face==Face::Anan && !usesVectorDial() && i>=0 && i<m_channels.size()) {
        const auto& calibration=m_channels[i].calibration;
        const double angle=AnanFace::angle(i,target,calibration.first(),calibration.last());
        return AnanFace::toWidget(AnanFace::atAngle(i,c,angle),r);
    }
    // From Thetis MeterManager.cs:40754-40763,40865-40880 [v2.10.3.15]
    // needle offset from centre
    // calc angle required
    // expand
    const double dx=(pivot.x()-r.left()-target.x()*r.width())/c["radiusX"].toDouble(),dy=(pivot.y()-r.top()-target.y()*r.height())/c["radiusY"].toDouble();
    const double angle=std::atan2(dy,dx)+M_PI; const double radius=r.width()/2*c["lengthFactor"].toDouble()
        * (m_face==Face::Anan && i==0 ? 1.065 : 1.0); // Leave room between S and power scales.
    return pivot+QPointF(std::cos(angle)*radius*c["radiusX"].toDouble(),std::sin(angle)*radius*c["radiusY"].toDouble());
}
bool CompositePresetItem::ananChannelIncluded(int i) const {
    const int binding=i==0?bindingId():m_channels[i].binding;
    return m_channels[i].config["visible"].toBool() && bindingSupport(binding)!=BindingSupport::Unsupported;
}
int CompositePresetItem::ananReadoutCount() const {
    int count=0;
    for(int i=0;i<m_channels.size();++i) { if(ananChannelIncluded(i) && channelVisible(i)) { ++count; } }
    return count;
}
double CompositePresetItem::ananReadoutCellWidth(double outerWidth) const {
    const double pixels=qMax(12.0,m_config["fontSize"].toDouble()*outerWidth/720);
    QFont value=QGuiApplication::font(); value.setBold(true); value.setItalic(false); value.setPixelSize(WorkspacePreview::readableTextPixelSize(qMax(12,qRound(pixels))));
    QFont heading=value; heading.setPixelSize(WorkspacePreview::readableTextPixelSize(qMax(11,qRound(pixels*.75))));
    QFont peak=value; peak.setPixelSize(WorkspacePreview::readableTextPixelSize(qMax(11,qRound(pixels*.7))));
    const QFontMetricsF values(value),headings(heading),peaks(peak);
    double width=0;
    for(int i=0;i<m_channels.size();++i) {
        if(!ananChannelIncluded(i) || !channelVisible(i)) { continue; }
        const Channel& channel=m_channels[i];
        width=qMax(width,headings.horizontalAdvance(channel.name));
        width=qMax(width,values.horizontalAdvance(QStringLiteral("-- ")+channel.units));
        if(m_config["showPeakValue"].toBool()) { width=qMax(width,peaks.horizontalAdvance(QStringLiteral("Peak --"))); }
        for(double endpoint:{channel.calibration.firstKey(),channel.calibration.lastKey()}) {
            const QString reading=i==0 && channel.units==QStringLiteral("dBm")?signalReadout(endpoint):
                QString::number(endpoint,'f',1)+" "+channel.units;
            width=qMax(width,values.horizontalAdvance(reading));
            if(m_config["showPeakValue"].toBool()) {
                width=qMax(width,peaks.horizontalAdvance(QStringLiteral("Peak %1").arg(endpoint,0,'f',1)));
            }
        }
    }
    return std::ceil(width)+6;
}
QRectF CompositePresetItem::ananNeedleRect(int width,int height) const {
    return ananGeometry(pixelRect(width,height),m_config["fontSize"].toInt(),m_config["showReadout"].toBool(),m_config["showPeakValue"].toBool(),ananReadoutCount(),ananReadoutCellWidth(pixelRect(width,height).width())).needles;
}
QRectF CompositePresetItem::ananGroupControlRect(int width,int height) const {
    return ananGeometry(pixelRect(width,height),m_config["fontSize"].toInt(),m_config["showReadout"].toBool(),m_config["showPeakValue"].toBool(),ananReadoutCount(),ananReadoutCellWidth(pixelRect(width,height).width())).selector;
}
int CompositePresetItem::signalSubLinePixels() const {
    // From Thetis MeterManager.cs:40596 [v2.10.3.15] — st.FontSize * 0.55f
    constexpr double kSubLineRatio=0.55;
    return qMax(1,int(std::lround(m_config["fontSize"].toInt()*kSubLineRatio)));
}
QString CompositePresetItem::signalReadout(double value) const { return formatSignalReading(value,m_unitMode,m_aboveS9,m_showDecimal); }
QString CompositePresetItem::formatSignalReading(double value,MeterUnit unit,bool aboveS9,bool decimal) {
    if(unit==MeterUnit::dBm) { return QString::number(value,'f',decimal?1:0)+" dBm"; }
    if(unit==MeterUnit::uV) { return QString::number(std::sqrt(50*std::pow(10.0,(value-30)/10))*1e6,'f',1)+QStringLiteral(" µV"); }
    // From Thetis Common.cs:888-934 [v2.10.3.15] — signal-text S and above-S9 buckets.
    // version that returns via out parameters the S reading, and the dbm over reading
    // Adjacent upstream attribution: the DarkMode region follows this helper.
    //MW0LGE [2.9.0.8]
    const double corrected=value+(aboveS9?20:0);
    const QList<double> thresholds{-124,-118,-112,-106,-100,-94,-88,-82,-76,-70,-66,-60,-56,-46,-36,-26,-16};
    const QList<int> over{0,0,0,0,0,0,0,0,0,0,5,10,15,20,30,40,50};
    for(int i=0;i<thresholds.size();++i) { if(corrected<=thresholds[i]) { return i<10?QStringLiteral("S%1").arg(i):QStringLiteral("S9+%1").arg(over[i]); } }
    return QStringLiteral("S9+60");
}
int CompositePresetItem::minimumConfiguredFaceHeight() const {
    // Clock is 1: the face scales to the height it is given.
    const QList<int> minimumHeights{144,300,260,180,120,120,120,1,280};
    return minimumHeights[int(m_face)];
}
QStringList CompositePresetItem::editableChannelFields(int channel) const {
    if(channel<0 || channel>=m_channels.size()) { return {}; }
    QStringList fields{"bindingId","attack","decay","updateIntervalMs","ignoreHistoryMs","color"};
    if(m_face==Face::PowerSwr || m_face==Face::Anan || m_face==Face::Cross || m_face==Face::SignalText) { fields.append({"historyMs","showHistory","peakHold","historyColor"}); }
    // Thetis applies the history fields to the eye (MeterManager.cs:27838-27840 [v2.10.3.15]).
    if(m_face==Face::Eye) { fields.append({"historyMs","showHistory","historyColor"}); }
    if(m_face==Face::PowerSwr || m_face==Face::Anan || m_face==Face::Cross) { fields.append({"name","units","visible"}); }
    if(m_face==Face::Anan || m_face==Face::Cross) { fields.append({"shadow","offsetX","offsetY","radiusX","radiusY","lengthFactor","strokeWidth","onlyWhenRx","onlyWhenTx","displayGroup"}); }
    // A face may map a second needle onto its arc with its own scale (the
    // WaveNode cross meters show SWR there) and skip the power normalisation.
    if(m_face==Face::Anan || m_face==Face::Cross) { fields.append({"normalisePower","calibration","showScaleLabels","showNeedle"}); }
    return fields;
}
QStringList CompositePresetItem::editableFields() const {
    QStringList fields{"x","y","w","h","faceHeight","fadeRx","fadeTx"};
    if(m_face!=Face::Vfo) { fields.append({"backdropColor","showTitle","fontSize"}); }
    if(m_face!=Face::Vfo && m_face!=Face::Contest && m_face!=Face::Clock) { fields.append({"titleColor","lowColor","showReadout","channels"}); }
    if(m_face==Face::SignalText || m_face==Face::Eye || m_face==Face::History) { fields.append("title"); }
    if(m_face==Face::SignalText) { fields.append({"showType","typeColor","showSubMarker","subMarkerColor","peakValueColor"}); }
    if(m_face==Face::PowerSwr || m_face==Face::Anan || m_face==Face::Cross || m_face==Face::SignalText) { fields.append("showPeakValue"); }
    if(m_face==Face::PowerSwr || m_face==Face::Anan || m_face==Face::Cross) { fields.append("highColor"); }
    if (m_face == Face::Anan) { fields.append({"displayGroup", "smoothNeedles", "showInsets", "signalPeak", "rxPeakHold", "peakDecay", "txInset", "dialTheme"}); }
    if(m_face==Face::PowerSwr || m_face==Face::Anan || m_face==Face::Cross) { fields.append({"powerLimitW","peakHoldColor"}); }
    if(m_face==Face::PowerSwr || m_face==Face::Anan) { fields.append("peakValueColor"); }
    if(m_face==Face::Anan || m_face==Face::Cross) { fields.append({"powerScaleColor","subNeedleColor","shadow"}); }
    if(m_face==Face::Anan || m_face==Face::Cross) { fields.append({"classicDial","darkMode"}); }
    if(m_face==Face::Eye) { fields.append({"eyeScale","bezelScale","bezelImage"}); }
    if(m_face==Face::History) { fields.append({"historyCapacity","historyMs","minValue","maxValue","autoScale","units","trace2Context"}); }
    if(m_clock) { fields.append({"clockMode","showDate","show24Hour","thetisFormat","clockTimeColor","clockDateColor","clockTitleColor"}); }
    if(m_vfo) { fields.append({"vfo","displayMode","vfoLayout","vfoShowBandText","vfoTitleColor","vfoFrequencyColor","vfoSmallDigitsColor","vfoModeColor","vfoFilterColor","vfoBandColor","vfoBandTextColor",
        "vfoSplitBackColor","vfoSplitColor","vfoDigitHighlightColor","vfoRxColor","vfoTxColor","vfoLockColor","vfoSyncColor","vfoBackgroundColor"}); }
    if(m_bands) { fields.append({"bands","modes"}); }
    if(!m_channels.isEmpty()) { fields.append("bindingId"); }
    return fields;
}
QJsonObject CompositePresetItem::configuration() const {
    QJsonObject c=m_config;
    const QStringList fields=editableFields();
    const QStringList known{"title","showTitle","titleColor","backdropColor","lowColor","highColor","showReadout","showPeakValue","fontSize","displayGroup","clockMode","showDate","show24Hour","historyCapacity","historyMs","autoScale","minValue","maxValue","units",
        "powerLimitW","peakHoldColor","peakValueColor","powerScaleColor","subNeedleColor","shadow","classicDial","darkMode","eyeScale","bezelScale","bezelImage",
        "showType","typeColor","showSubMarker","subMarkerColor","trace2Context","thetisFormat"};
    for(const QString& key:known) { if(!fields.contains(key)) { c.remove(key); } }
    if(m_vfo) { c["vfo"]=m_vfo->serialize(); c["vfoFrequencyColor"]=m_vfo->frequencyColour().name(QColor::HexArgb); c["vfoModeColor"]=m_vfo->modeColour().name(QColor::HexArgb); c["vfoFilterColor"]=m_vfo->filterColour().name(QColor::HexArgb); c["vfoBandColor"]=m_vfo->bandColour().name(QColor::HexArgb); }
    if(m_vfo) {
        c["displayMode"]=m_vfo->displayModeValue(); c["vfoLayout"]=int(m_vfo->layout()); c["vfoShowBandText"]=m_vfo->showBandText();
        for(const VfoColourKey& k:kVfoColourKeys) { c[QLatin1String(k.key)]=(m_vfo->*k.get)().name(QColor::HexArgb); }
    }
    if(m_bands) { c["bands"]=m_bands->serialize(); c["modes"]=m_modes->serialize(); }
    if(m_clock) { c["clockTimeColor"]=m_clock->timeColour().name(QColor::HexArgb); c["clockDateColor"]=m_clock->dateColour().name(QColor::HexArgb); c["clockTitleColor"]=m_clock->typeTitleColour().name(QColor::HexArgb); }
    c["x"]=x(); c["y"]=y(); c["w"]=itemWidth(); c["h"]=itemHeight(); c["bindingId"]=bindingId();
    QJsonArray channels; for(int i=0;i<m_channels.size();++i) { QJsonObject channel=m_channels[i].config; if(i==0) { channel["bindingId"]=bindingId(); } channels.append(channel); } c["channels"]=channels; return c;
}
QJsonObject CompositePresetItem::savedConfiguration() const {
    QJsonObject c=configuration();
    // v2026.10.1 takes a Signal history record only with its one channel
    // (it rejects any other count), so trace 2 is saved beside it.
    if(m_face==Face::History) {
        QJsonArray channels=c.value(QStringLiteral("channels")).toArray();
        if(channels.size()==2) { c.insert(QStringLiteral("trace2Channel"),channels.takeAt(1)); c.insert(QStringLiteral("channels"),channels); }
    }
    return c;
}
QString CompositePresetItem::serialize() const { return QString::fromUtf8(QJsonDocument(savedConfiguration()).toJson(QJsonDocument::Compact)); }
bool CompositePresetItem::deserialize(const QString& data) { const QJsonDocument json=QJsonDocument::fromJson(data.toUtf8()); return json.isObject() && json.object()["kind"]==m_kind && json.object()["schema"]==1 && applyConfiguration(json.object()); }
bool CompositePresetItem::applyConfiguration(const QJsonObject& requested) {
    // A saved Signal history face carries trace 2 as trace2Channel beside
    // its one channel (savedConfiguration); it applies as the second
    // channel. The key itself is never kept.
    QJsonObject edit=requested;
    if(edit.contains(QStringLiteral("trace2Channel"))) {
        const QJsonArray channels=edit.value(QStringLiteral("channels")).toArray();
        if(m_face==Face::History && m_channels.size()==2 && channels.size()==1) {
            if(!edit.value(QStringLiteral("trace2Channel")).isObject()) { return false; }
            QJsonArray both=channels; both.append(edit.value(QStringLiteral("trace2Channel"))); edit.insert(QStringLiteral("channels"),both);
        }
        edit.remove(QStringLiteral("trace2Channel"));
    }
    QJsonObject next=m_config; const QJsonObject current=configuration(); for(auto i=current.begin();i!=current.end();++i) { next[i.key()]=i.value(); } for(auto i=edit.begin();i!=edit.end();++i) { next[i.key()]=i.value(); }
    if(edit.contains("channels") && !edit.contains("bindingId") && !edit["channels"].toArray().isEmpty()) { next["bindingId"]=edit["channels"].toArray().first().toObject()["bindingId"]; }
    const QStringList editable=editableFields();
    for(auto i=edit.begin();i!=edit.end();++i) { if(m_config.contains(i.key()) && !editable.contains(i.key()) && i.key()!="schema" && i.key()!="kind" && i.value()!=m_config[i.key()]) { return false; } }
    if (m_face == Face::Anan) {
        for (const char* key : {"smoothNeedles", "showInsets", "signalPeak", "rxPeakHold"}) {
            if (!next[key].isBool()) { return false; }
        }
        if (!AnanDial::txChoice(next["txInset"].toInt(-1))
            || !AnanDial::validDecay(next["peakDecay"].toInt())
            || !AnanDial::validTheme(next["dialTheme"].toInt(-3))) { return false; }
    }
    if(next["schema"]!=1 || next["kind"]!=m_kind) { return false; }
    for(const QString& key:{QStringLiteral("x"),QStringLiteral("y"),QStringLiteral("w"),QStringLiteral("h"),QStringLiteral("minValue"),QStringLiteral("maxValue")}) { if(!next[key].isDouble() || !std::isfinite(next[key].toDouble()) || qAbs(next[key].toDouble())>std::numeric_limits<float>::max()) { return false; } }
    if(next["w"].toDouble()<=0 || next["h"].toDouble()<=0 || next["maxValue"].toDouble()<=next["minValue"].toDouble()) { return false; }
    for(const QString& key:{QStringLiteral("fontSize"),QStringLiteral("faceHeight"),QStringLiteral("historyMs"),QStringLiteral("historyCapacity"),QStringLiteral("displayGroup"),QStringLiteral("bindingId")}) { double v=next[key].toDouble(-1.5); if(!next[key].isDouble() || v!=std::floor(v) || v<-1 || v>1000000) { return false; } }
    if(next["fontSize"].toInt()<8 || next["faceHeight"].toInt()<minimumConfiguredFaceHeight() || next["historyMs"].toInt()<100 || next["historyCapacity"].toInt()<2) { return false; }
    for(const QString& key:{QStringLiteral("backdropColor"),QStringLiteral("titleColor"),QStringLiteral("lowColor"),QStringLiteral("highColor")}) { if(!next[key].isString() || !QColor(next[key].toString()).isValid()) { return false; } }
    for(const QString& key:{QStringLiteral("showTitle"),QStringLiteral("showReadout"),QStringLiteral("showPeakValue"),QStringLiteral("fadeRx"),QStringLiteral("fadeTx"),QStringLiteral("autoScale"),QStringLiteral("showDate"),QStringLiteral("show24Hour")}) { if(!next[key].isBool()) { return false; } }
    // Per-item options, validated only where the face has them.
    if(next.contains("powerLimitW")) {
        const QJsonValue limit=next["powerLimitW"];
        // 0 follows the radio's rating; otherwise the Setup range.
        if(!limit.isDouble() || !std::isfinite(limit.toDouble()) || (limit.toDouble()!=0.0 && (limit.toDouble()<kMinBarPowerLimitW || limit.toDouble()>kMaxBarPowerLimitW))) { return false; }
    }
    for(const QString& key:{QStringLiteral("peakHoldColor"),QStringLiteral("peakValueColor"),QStringLiteral("powerScaleColor"),QStringLiteral("subNeedleColor")}) {
        if(next.contains(key) && (!next[key].isString() || (!next[key].toString().isEmpty() && !QColor(next[key].toString()).isValid()))) { return false; }
    }
    for(const QString& key:{QStringLiteral("shadow"),QStringLiteral("classicDial"),QStringLiteral("darkMode"),QStringLiteral("showType"),QStringLiteral("showSubMarker"),QStringLiteral("thetisFormat")}) { if(next.contains(key) && !next[key].isBool()) { return false; } }
    for(const QString& key:{QStringLiteral("typeColor"),QStringLiteral("subMarkerColor")}) {
        if(next.contains(key) && (!next[key].isString() || !QColor(next[key].toString()).isValid())) { return false; }
    }
    for(const QString& key:{QStringLiteral("eyeScale"),QStringLiteral("bezelScale")}) {
        if(next.contains(key) && (!next[key].isDouble() || !(next[key].toDouble()>=MagicEyeItem::kMinEyeScale && next[key].toDouble()<=MagicEyeItem::kMaxEyeScale))) { return false; }
    }
    // A bezel is a bundled resource or a local file; never a URL to fetch.
    if(next.contains("bezelImage") && (!next["bezelImage"].isString() || next["bezelImage"].toString().contains(QStringLiteral("://")))) { return false; }
    if(!next["title"].isString() || !next["units"].isString() || !QStringList{"Both","UTC","Local"}.contains(next["clockMode"].toString())) { return false; }
    // Signal history saved before trace 2 carries one channel: it loads
    // padded with trace 2's own channel and trace 2 off, so it looks the same.
    if(m_face==Face::History && m_channels.size()==2 && next["channels"].toArray().size()==1) {
        QJsonArray padded=next["channels"].toArray(); padded.append(m_channels[1].config); next["channels"]=padded;
        if(!edit.contains("trace2Context")) { next.remove("trace2Context"); }
    }
    // Trace 2's source: null (or absent) turns it off; otherwise a slice
    // (sliceId, or the older 1-based rxSource) or Follow selected RX, and
    // optionally a radio session.
    if(next.contains("trace2Context") && next["trace2Context"].isNull()) { next.remove("trace2Context"); }
    if(next.contains("trace2Context")) {
        if(m_face!=Face::History || !next["trace2Context"].isObject()) { return false; }
        const QJsonObject source=next["trace2Context"].toObject();
        const bool follow=source.contains("rxSourceMode");
        if(follow && source["rxSourceMode"]!=QStringLiteral("followSelectedRx")) { return false; }
        for(const QString& key:{QStringLiteral("sliceId"),QStringLiteral("rxSource")}) {
            if(source.contains(key) && (!source[key].isDouble() || source[key].toDouble()!=std::floor(source[key].toDouble()) || source[key].toDouble()<(key==QStringLiteral("rxSource")?1:0) || source[key].toDouble()>1000000)) { return false; }
        }
        if(!follow && !source.contains("sliceId") && !source.contains("rxSource")) { return false; }
        if(source.contains("sessionId") && !source["sessionId"].isString()) { return false; }
    }
    const QJsonArray channels=next["channels"].toArray();
    if(channels.size()!=m_channels.size()) {
        // A cross meter may carry a third, readout-only source (reflected
        // power beside the forward and SWR needles). It has no needle.
        if(m_face==Face::Cross && channels.size()==m_channels.size()+1 && !m_channels.isEmpty()) {
            Channel extra=m_channels.last();
            extra.config[QStringLiteral("showNeedle")]=false;
            extra.config[QStringLiteral("visible")]=true;
            m_channels.append(extra);
        } else { return false; }
    }
    QVector<QJsonObject> checked;
    for(int i=0;i<channels.size();++i) {
        if(!channels[i].isObject()) { return false; } QJsonObject c=m_channels[i].config; const auto supplied=channels[i].toObject(); const QStringList editableChannel=editableChannelFields(i);
        for(auto j=supplied.begin();j!=supplied.end();++j) { if(c.contains(j.key()) && !editableChannel.contains(j.key()) && j.value()!=c[j.key()]) { return false; } c[j.key()]=j.value(); }
        for(const QString& key:{QStringLiteral("attack"),QStringLiteral("decay"),QStringLiteral("offsetX"),QStringLiteral("offsetY"),QStringLiteral("radiusX"),QStringLiteral("radiusY"),QStringLiteral("lengthFactor"),QStringLiteral("strokeWidth")}) { if(!c[key].isDouble() || !std::isfinite(c[key].toDouble())) { return false; } }
        if(c["attack"].toDouble()<0 || c["attack"].toDouble()>1 || c["decay"].toDouble()<0 || c["decay"].toDouble()>1 || c["radiusX"].toDouble()<=0 || c["radiusY"].toDouble()<=0 || c["lengthFactor"].toDouble()<=0 || c["strokeWidth"].toDouble()<=0) { return false; }
        for(const QString& key:{QStringLiteral("bindingId"),QStringLiteral("updateIntervalMs"),QStringLiteral("historyMs"),QStringLiteral("ignoreHistoryMs"),QStringLiteral("displayGroup")}) { const double v=c[key].toDouble(-1.5); if(!c[key].isDouble() || v!=std::floor(v) || v<-1 || v>1000000) { return false; } }
        if(c["updateIntervalMs"].toInt()<1 || c["historyMs"].toInt()<c["updateIntervalMs"].toInt() || c["ignoreHistoryMs"].toInt()<0) { return false; }
        for(const QString& key:{QStringLiteral("visible"),QStringLiteral("showHistory"),QStringLiteral("peakHold"),QStringLiteral("shadow"),QStringLiteral("onlyWhenRx"),QStringLiteral("onlyWhenTx"),QStringLiteral("normalisePower"),QStringLiteral("counterClockwise")}) { if(!c[key].isBool()) { return false; } }
        if(!QColor(c["color"].toString()).isValid() || !QColor(c["historyColor"].toString()).isValid() || !c["units"].isString() || !c["name"].isString()) { return false; } checked.append(c);
    }
    // Validate child records before mutating any live child.
    for(MeterItem* child:internalItems()) {
        const QString key=child==m_vfo ? "vfo" : child==m_bands ? "bands" : child==m_modes ? "modes" : "clock";
        if(next.contains(key)) { const QString raw=next[key].toString(); if(child==m_vfo) { VfoDisplayItem probe; if(!probe.deserialize(raw)) { return false; } } else if(child==m_bands) { BandButtonItem probe; if(!probe.deserialize(raw)) { return false; } } else if(child==m_modes) { ModeButtonItem probe; if(!probe.deserialize(raw)) { return false; } } else { ClockItem probe(nullptr,false); if(!probe.deserialize(raw)) { return false; } } }
    }
    for(const QString& key:{QStringLiteral("clockTimeColor"),QStringLiteral("clockDateColor"),QStringLiteral("clockTitleColor"),QStringLiteral("vfoFrequencyColor"),QStringLiteral("vfoModeColor"),QStringLiteral("vfoFilterColor"),QStringLiteral("vfoBandColor")}) { if(next.contains(key) && !QColor(next[key].toString()).isValid()) { return false; } }
    if(m_vfo) {
        for(const VfoColourKey& k:kVfoColourKeys) { const QLatin1String key(k.key); if(next.contains(key) && (!next[key].isString() || !QColor(next[key].toString()).isValid())) { return false; } }
        if(next.contains("vfoShowBandText") && !next["vfoShowBandText"].isBool()) { return false; }
        // A saved 1 (the earlier VFO B) is taken and becomes Slice B.
        if(next.contains("displayMode")) { const double v=next["displayMode"].toDouble(-1.5); if(!next["displayMode"].isDouble() || v!=std::floor(v) || v<0 || v>kMaxVfoDisplayMode) { return false; } }
        if(next.contains("vfoLayout")) { const QJsonValue v=next["vfoLayout"]; if(!v.isDouble() || (v.toDouble()!=int(VfoDisplayItem::Layout::Compact) && v.toDouble()!=int(VfoDisplayItem::Layout::Thetis))) { return false; } }
    }
    // Other needles color: an edit of the face option recolors every
    // non-primary needle, as Thetis sets ni.Colour = igs.SubMarkerColour
    // (MeterManager.cs:27987 [v2.10.3.15]). A saved record carries its
    // channels, so restoring never overwrites a needle's own color.
    if(!edit.contains("channels") && edit.contains("subNeedleColor") && !edit["subNeedleColor"].toString().isEmpty()) {
        for(int i=0;i<checked.size();++i) { if(!primaryNeedle(i)) { checked[i]["color"]=QColor(edit["subNeedleColor"].toString()).name(QColor::HexArgb); } }
    }
    m_config=next; setRect(next["x"].toDouble(),next["y"].toDouble(),next["w"].toDouble(),next["h"].toDouble()); setBindingId(next["bindingId"].toInt());
    for(int i=0;i<checked.size();++i) { m_channels[i].config=checked[i]; if(i==0) { m_channels[i].config["bindingId"]=bindingId(); } m_channels[i].binding=i==0?bindingId():checked[i]["bindingId"].toInt(); m_channels[i].name=checked[i]["name"].toString(); m_channels[i].units=checked[i]["units"].toString();
        // A face may map a value onto the arc with its own scale (the
        // WaveNode cross meters show SWR on the second needle). The map is
        // optional; without it the face's built-in calibration is kept.
        if(checked[i].contains(QStringLiteral("calibration"))) {
            const QJsonObject knots=checked[i].value(QStringLiteral("calibration")).toObject();
            QMap<double,QPointF> map;
            for(auto knot=knots.begin();knot!=knots.end();++knot) {
                bool ok=false; const double key=knot.key().toDouble(&ok);
                const QJsonArray point=knot.value().toArray();
                if(ok && point.size()==2 && point[0].isDouble() && point[1].isDouble()) { map.insert(key,QPointF(point[0].toDouble(),point[1].toDouble())); }
            }
            if(map.size()>=2) { m_channels[i].calibration=map; }
        }
    }
    for(MeterItem* child:internalItems()) { const QString key=child==m_vfo?"vfo":child==m_bands?"bands":child==m_modes?"modes":"clock"; if(next.contains(key)) { child->deserialize(next[key].toString()); } }

    if(m_vfo) { m_vfo->setFrequencyColour(QColor(next["vfoFrequencyColor"].toString())); m_vfo->setModeColour(QColor(next["vfoModeColor"].toString())); m_vfo->setFilterColour(QColor(next["vfoFilterColor"].toString())); m_vfo->setBandColour(QColor(next["vfoBandColor"].toString())); }
    if(m_vfo) {
        // A key the edit (or a saved record) carries wins over its "vfo"
        // record; a face saved before the keys keeps what its "vfo" record
        // gives it, so it looks the same.
        for(const VfoColourKey& k:kVfoColourKeys) { const QLatin1String key(k.key); if(edit.contains(key)) { (m_vfo->*k.set)(QColor(edit[key].toString())); } }
        if(edit.contains("vfoShowBandText")) { m_vfo->setShowBandText(edit["vfoShowBandText"].toBool()); }
        if(edit.contains("displayMode")) { m_vfo->setDisplayModeValue(edit["displayMode"].toInt()); }
        if(edit.contains("vfoLayout")) { m_vfo->setLayout(static_cast<VfoDisplayItem::Layout>(edit["vfoLayout"].toInt())); }
    }
    if(m_clock) { m_clock->setTimeColour(QColor(next["clockTimeColor"].toString())); m_clock->setDateColour(QColor(next["clockDateColor"].toString())); m_clock->setTypeTitleColour(QColor(next["clockTitleColor"].toString())); m_clock->setShow24Hour(next["show24Hour"].toBool()); m_clock->setShowType(next["showTitle"].toBool()); }
    configureDynamics(); markPresentationDirty(true); return true;
}
void CompositePresetItem::paintBar(QPainter& p,const QRectF& r,int index) {
    if(!m_channels[index].config["visible"].toBool()) { return; }
    const Channel& channel=m_channels[index]; const auto& c=channel.config;
    const double scale=objectTextScale(r,{260,72}),size=m_config["fontSize"].toInt()*scale;
    const double left=r.left()+18*scale,right=r.right()-18*scale,top=r.top()+28*scale,base=r.bottom()-14*scale;
    const auto pos=[&](double value) { return left+(right-left)*calibratedPoint(index,value).x(); };
    p.setPen(lookColor(m_config,"titleColor")); if(m_config["showTitle"].toBool()) {
        const double start=m_config["showReadout"].toBool()?.32:0,end=m_config["showPeakValue"].toBool()?.68:1;
        drawObjectText(p,QRectF(left+(right-left)*start,r.top()+2*scale,(right-left)*(end-start),22*scale),channel.name,size);
    }
    if(c["showHistory"].toBool() && channel.dynamics.hasReading()) { p.fillRect(QRectF(pos(channel.dynamics.minHistory()),top,pos(channel.dynamics.maxHistory())-pos(channel.dynamics.minHistory()),base-top),lookColor(c,"historyColor")); }
    p.setPen(QPen(lookColor(m_config,"lowColor"),2)); p.drawLine(QPointF(left,base),QPointF(right,base));
    struct TickLabel { QRectF box; QRectF ink; QString value; QFont font; };
    QVector<TickLabel> workspaceLabels;
    for(auto it=channel.calibration.begin();it!=channel.calibration.end();++it) {
        const double raw=c["normalisePower"].toBool() ? it.key()*powerBasisForChannel(index)/100.0 : it.key(); const double x=pos(raw);
        p.drawLine(QPointF(x,base),QPointF(x,base-10*scale)); QRectF label(x-22*scale,base-30*scale,44*scale,18*scale);
        const QString value=QString::number(raw,'g',4);
        if (WorkspacePreview::enabled()) {
            // The endpoint slot used to move a full22px inward. Long rescaled
            // values then collided with the next tick. Keep each value at its
            // calibrated x and move only enough to keep the actual glyphs in
            // the outer face. The font still fits the original slot, so text
            // already >=11px retains its final size exactly.
            const QFont fitted=fitObjectText(p.font(),size,value,label,false,Qt::TextSingleLine,p.device());
            const QFontMetricsF metrics(fitted,p.device());
            const double width=qMax(44*scale,metrics.horizontalAdvance(value)+4);
            label.setWidth(width); label.moveCenter(QPointF(x,label.center().y()));
            const double halfInk=metrics.horizontalAdvance(value)/2;
            const double center=qBound(r.left()+halfInk+2,x,r.right()-halfInk-2);
            label.moveCenter(QPointF(center,label.center().y()));
            // Preserve the original font propagation between fitted labels.
            // Actual ink includes italic bearings, unlike horizontal advance.
            const QRectF ink=metrics.tightBoundingRect(value).translated(label.center().x()-metrics.horizontalAdvance(value)/2,0);
            workspaceLabels.append({label,ink,value,fitted});
            p.setFont(fitted);
        } else {
            if(it==channel.calibration.begin()) { label.moveLeft(left); } else if(it.key()==channel.calibration.lastKey()) { label.moveRight(right); }
            drawObjectText(p,label,value,size);
        }
    }
    if(!workspaceLabels.isEmpty()) {
        constexpr double kMinimumTickInkGap=1.0;
        const auto move=[](TickLabel& label,double shift) {
            label.box.translate(shift,0); label.ink.translate(shift,0);
        };
        for(int i=0;i<workspaceLabels.size();++i) {
            TickLabel& label=workspaceLabels[i];
            if(label.ink.left()<r.left()) { move(label,std::ceil(r.left()-label.ink.left())); }
            if(label.ink.right()>r.right()) { move(label,-std::ceil(label.ink.right()-r.right())); }
            if(i>0) {
                const double overlap=workspaceLabels[i-1].ink.right()+kMinimumTickInkGap-label.ink.left();
                if(overlap>0) { move(label,std::ceil(overlap)); }
            }
        }
        // If a conflict reaches the right edge, keep the endpoint whole and
        // move only the preceding labels whose ink it would then crowd.
        TickLabel& last=workspaceLabels.last();
        if(last.ink.right()>r.right()) {
            move(last,-std::ceil(last.ink.right()-r.right()));
            for(int i=workspaceLabels.size()-2;i>=0;--i) {
                const double overlap=workspaceLabels[i].ink.right()+kMinimumTickInkGap-workspaceLabels[i+1].ink.left();
                if(overlap>0) { move(workspaceLabels[i],-std::ceil(overlap)); }
            }
        }
        // Whole logical-pixel shifts retain Qt's original fractional baseline
        // rounding; labels already clear of neighbors keep their rectangles.
        for(const TickLabel& label:workspaceLabels) {
            p.setFont(label.font); p.drawText(label.box,Qt::AlignCenter,label.value);
        }
    }
    if(hasLegalMarker(index)) {
        p.setPen(QPen(lookColor(m_config,"highColor"),2));
        p.drawLine(QPointF(pos(legalMarkerW()),base),QPointF(pos(legalMarkerW()),base-10*scale));
    }
    if(channel.dynamics.hasReading()) {
        if(c["peakHold"].toBool()) { p.setPen(QPen(optionalColor("peakHoldColor",lookColor(m_config,"highColor")),3)); p.drawLine(QPointF(pos(channel.dynamics.maxHistory()),top),QPointF(pos(channel.dynamics.maxHistory()),base)); }
        p.setPen(QPen(lookColor(c,"color"),3)); p.drawLine(QPointF(pos(channel.dynamics.value()),top),QPointF(pos(channel.dynamics.value()),base));
    }
    const auto reading=[&](double value) { return QString::number(value,'f',1)+(channel.units.isEmpty()?QString():" "+channel.units); };
    p.setPen(hasLegalMarker(index) && channel.dynamics.value()>=legalMarkerW()?lookColor(m_config,"highColor"):lookColor(c,"color")); if(m_config["showReadout"].toBool()) { drawObjectText(p,QRectF(left,r.top()+2*scale,(right-left)*.32-2*scale,22*scale),channel.dynamics.hasReading()?reading(channel.dynamics.value()):"--",size,Qt::AlignLeft|Qt::AlignVCenter); }
    p.setPen(optionalColor("peakValueColor",lookColor(m_config,"highColor"))); if(m_config["showPeakValue"].toBool()) { drawObjectText(p,QRectF(left+(right-left)*.68+2*scale,r.top()+2*scale,(right-left)*.32-2*scale,22*scale),channel.dynamics.hasReading()?reading(channel.dynamics.maxHistory()):"--",size,Qt::AlignRight|Qt::AlignVCenter); }
}
// A quiet smoked window under the calibrated marks. The falloff and
// reflected light scale with the glass, including at compact dock sizes.
static QBrush meterGlass(const QRectF& window)
{
    QLinearGradient light(window.topLeft(), window.bottomRight());
    light.setColorAt(0, QColor(22, 25, 29, 240));
    light.setColorAt(.32, QColor(46, 50, 54, 228));
    light.setColorAt(.65, QColor(11, 14, 18, 244));
    light.setColorAt(1, QColor(4, 6, 8, 250));
    return QBrush(light);
}

// Keep the dial in watts. Three significant figures are enough for
// fractional ticks, but amplifier ticks need all their whole digits.
static QString wattTick(double watts)
{
    if (watts == 0.0) {
        return QStringLiteral("0");
    }
    const int decimals = std::clamp(2 - int(std::floor(std::log10(std::abs(watts)))), 0, 10);
    QString number = QString::number(watts, 'f', decimals);
    if (decimals > 0) {
        while (number.endsWith(QLatin1Char('0'))) {
            number.chop(1);
        }
        if (number.endsWith(QLatin1Char('.'))) {
            number.chop(1);
        }
    }
    return number;
}

// Original vector artwork. All positions are derived from the active needle
// calibration, including the intersections on the reflected-power chart.
void CompositePresetItem::paintClassicDial(QPainter& p, const QRectF& r, bool background) {
    if (r.isEmpty()) { return; }
    const bool cross = m_face == Face::Cross;
    const int theme = cross ? AnanDial::kOriginal : m_config["dialTheme"].toInt(AnanDial::kOriginal);
    const auto* palette = theme >= 0 ? &VintageMeterFace::theme(theme) : nullptr;
    const bool flat = theme == AnanDial::kFlat;
    const bool dark = palette ? qGray(palette->faceTop) < 128 : flat || m_config["darkMode"].toBool();
    const double w = r.width();
    const QColor ink = palette ? QColor::fromRgb(palette->ink) : dark ? QColor("#f2eee1") : QColor("#212121");
    const QColor red = dark ? QColor("#ff6552") : QColor("#c1221b");
    const QColor blue = dark ? QColor("#7fcfff") : QColor("#155484");
    const QColor green = dark ? QColor("#6edc91") : QColor("#19804c");
    const QColor gold = dark ? QColor("#ffcc47") : QColor("#de9216");
    const auto at = [&](double x, double y) {
        return r.topLeft() + QPointF(x*w, y*r.height());
    };
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    const auto [window,foot]=classicGlass(r,cross);
    const bool alloy = cross && dark;
    if (background && flat) {
        p.fillPath(window, QColor("#0c0c0e"));
    } else if (background && alloy) {
        CrossDialAlloy::drawHousing(p, r, window, foot);
    } else if (background) {
        QLinearGradient rim(r.topLeft(),r.bottomLeft());
        rim.setColorAt(0,QColor("#797d7e"));
        rim.setColorAt(.09,QColor("#25292c"));
        rim.setColorAt(.9,QColor("#101214"));
        rim.setColorAt(1,QColor("#464849"));
        p.setPen(Qt::NoPen);
        p.setBrush(rim);
        p.drawRoundedRect(r,w*.032,w*.032);
        QRadialGradient paper(at(.48,.38),w*.62);
        paper.setColorAt(0,dark?QColor("#262728"):QColor("#fffbe6"));
        paper.setColorAt(.72,dark?QColor("#161719"):QColor("#f4eaca"));
        paper.setColorAt(1,dark?QColor("#0c0d0e"):QColor("#c5af85"));
        if (palette) {
            QLinearGradient card(r.topLeft(), r.bottomLeft());
            card.setColorAt(0, QColor::fromRgb(palette->faceTop));
            card.setColorAt(1, QColor::fromRgb(palette->faceBottom));
            p.fillPath(window, card);
        } else {
            p.fillPath(window, paper);
        }
        p.setClipPath(window,Qt::IntersectClip);
        // Fine horizontal grain, painted once on the static layer.
        for (int n=0; n<480; ++n) {
            p.setPen(QPen(QColor(0,0,0,(n*37)% (dark?31:10)),w*.00065));
            p.drawLine(at(0,n/480.),at(1,n/480.));
        }
        p.fillPath(foot,rim);
        for (double x : {.048,.952}) {
            const QPointF center=at(x,cross?.86:.08);
            QLinearGradient steel(center-QPointF(.012*w,.012*w),center+QPointF(.012*w,.012*w));
            steel.setColorAt(0,QColor("#646663"));
            steel.setColorAt(.38,QColor("#e1e1d8"));
            steel.setColorAt(1,QColor("#363a3d"));
            p.setBrush(steel);
            p.setPen(QPen(QColor("#3a3833"),.002*w));
            p.drawEllipse(center,.014*w,.014*w);
            const QPointF slot(.009*w,-.005*w);
            p.drawLine(center-slot,center+slot);
        }
    }
    p.setClipPath(window.subtracted(foot),Qt::IntersectClip);
    if (alloy) {
        p.setClipPath(window.subtracted(foot.translated(0, -.005*w)), Qt::IntersectClip);
    }
    if (!background) {
        for (int i=m_channels.size()-1; i>=0; --i) {
            const Channel& ch=m_channels[i];
            if (!channelVisible(i) || !ananChannelIncluded(i)) { continue; }
            const auto& c=ch.config;
            const QPointF pivot=needlePivot(i,r);
            const auto tip=[&](double v) { return needleTip(i,v,r); };
            const double width=qMax(1.,c["strokeWidth"].toDouble()*w/400.);
            const bool live=ch.dynamics.hasReading();
            if (live && c["showHistory"].toBool()) {
                QPainterPath fan(pivot);
                for (int j=0; j<=32; ++j) {
                    fan.lineTo(tip(std::lerp(ch.dynamics.minHistory(),ch.dynamics.maxHistory(),j/32.)));
                }
                p.fillPath(fan,lookColor(c,"historyColor"));
            }
            if (live && c["peakHold"].toBool()) {
                const QLineF peak(pivot,tip(ch.dynamics.maxHistory()));
                p.setPen(QPen(optionalColor("peakHoldColor",red),width*1.5));
                p.drawLine(peak.pointAt(.94),peak.p2());
            }
            const double minimum=ch.calibration.firstKey();
            const double parked=c["normalisePower"].toBool() ? minimum*powerBasisForChannel(i)/100. :
                minimum-(m_aboveS9 && isReceiveSignalBinding(i==0 ? bindingId() : ch.binding) ? 20 : 0);
            const QPointF end=tip(live ? displayedNeedleValue(i) : parked);
            if (faceShadow() && c["shadow"].toBool()) {
                const QPointF shift(.005*w,.005*w);
                p.setPen(QPen(QColor(0,0,0,55),width*1.5));
                p.drawLine(pivot+shift,end+shift);
            }
            QColor pointer=lookColor(c,"color");
            if (pointer==Qt::black) { pointer=cross ? (i==0 ? red : blue) : ink; }
            p.setPen(QPen(pointer,width,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(pivot,end);
            if (alloy) {
                const QPointF offset(0, -.24 * width);
                p.setPen(QPen(QColor(255, 255, 255, 128), .22 * width));
                p.drawLine(pivot + offset, end + offset);
            }
        }
        p.restore();
        return;
    }
    const auto label=[&](QPointF pos,const QString& text,QColor color,double size) {
        QFont font=p.font();
        font.setPixelSize(qMax(1,qRound(size*w)));
        font.setBold(true);
        p.setFont(font);
        p.setPen(color);
        p.drawText(QRectF(pos.x()-.12*w,pos.y()-.04*w,.24*w,.08*w),Qt::AlignCenter,text);
    };
    const bool paired = cross && crossGuidesAvailable();
    const bool referenceGrid = alloy && !paired && followsPowerOutput() &&
        m_channels[0].units == "W" && m_channels[1].units == "W" &&
        m_channels[0].config["normalisePower"].toBool() &&
        m_channels[1].config["normalisePower"].toBool();
    if (alloy) {
        p.save();
        QFont badge = p.font();
        badge.setLetterSpacing(QFont::AbsoluteSpacing, w * .005);
        p.setFont(badge);
        label(at(.5, .276), QStringLiteral("NEREUS"), ink, .032);
        p.setPen(QPen(blue, w * .002));
        p.drawLine(at(.417, .31), at(.583, .31));
        p.restore();
    }
    if (paired || referenceGrid) {
        struct Guide {
            QPainterPath line;
            double swr;
            QColor color;
            QPointF center;
        };
        QList<Guide> guides;
        QPainterPath mask;
        mask.addRect(r);
        // Invert RadioStatus.cpp:216-243 to plot reflected watts for each SWR.
        for (double swr : {1.1,1.2,1.5,2.,3.,5.,8.}) {
            const double ratio=std::pow((swr-1)/(swr+1),2);
            const QColor band=swr>=3 ? red : swr>=2 ? gold : green;
            QPainterPath curve;
            const double maximum=std::min(crossFullScale(0),crossFullScale(1)/ratio);
            // Sample in amplitude so even the lowest wattages are covered.
            // Keep the samples for independently repositioned pivots.
            for (int j=0; j<=128; ++j) {
                const double amplitude=j/128.;
                const double watts=maximum*amplitude*amplitude;
                QPointF point;
                const QLineF forward(needlePivot(0,r),needleTip(0,watts,r));
                const QLineF reverse(needlePivot(1,r),needleTip(1,watts*ratio,r));
                if (forward.intersects(reverse,&point)!=QLineF::BoundedIntersection) { continue; }
                if (curve.elementCount()==0) { curve.moveTo(point); } else { curve.lineTo(point); }
            }
            if (curve.isEmpty()) { continue; }
            if (referenceGrid) {
                p.strokePath(curve, QPen(QColor(205, 215, 224, 88), w * .0022));
                continue;
            }
            // Cut every guide behind the numerals, including its neighbours.
            // The three low-SWR lines are particularly close together.
            double position = swr == 1.1 ? .85 : swr == 1.2 ? .55 : swr == 8 ? .74 : .61;
            if (alloy) {
                position = swr == 1.1 ? .9 : swr == 1.2 ? .55 : swr == 5 ? .52 : .84;
            }
            const QPointF center = curve.pointAtPercent(position);
            guides.append(Guide{curve, swr, band, center});
            const double halfWidth = swr < 2 ? .027*w : .017*w;
            QPainterPath gap;
            gap.addRect(center.x() - halfWidth, center.y() - .017*w, halfWidth*2, .034*w);
            mask = mask.subtracted(gap);
        }
        p.save();
        p.setClipPath(mask, Qt::IntersectClip);
        for (const auto& guide : guides) {
            p.strokePath(guide.line, QPen(guide.color, w * .004));
        }
        p.restore();
        for (const auto& guide : guides) {
            label(guide.center, QString::number(guide.swr), guide.color == gold ? ink : guide.color,
                  alloy ? .027 : .032);
        }
        if (paired) { label(at(.26,.72),tr("SWR"),red,.04); }
    }
    if (cross) {
        for (int i=0;i<2;++i) {
            const Channel& ch=m_channels[i];
            QString name=ch.name;
            if (alloy && ch.units == "W" && name == (i == 0 ? "Forward" : "Reflected")) {
                p.save();
                p.translate(at(i == 0 ? .172 : .828, .16));
                p.rotate(i == 0 ? -28 : 28);
                label({}, i == 0 ? tr("FORWARD") : tr("REFLECTED"), ink, .033);
                label({0, w * .039}, tr("WATTS"), blue, .023);
                p.restore();
                continue;
            }
            if (i==0 && name=="Forward") { name=tr("FWD"); }
            if (i==1 && name=="Reflected") { name=tr("REF"); }
            const QRectF box(at(i==0?.025:.705,.058),QSizeF(.27*w,.075*w));
            p.setPen(i==0 ? red : blue);
            drawObjectText(p,box,(name+"  "+ch.units).trimmed(),.035*w);
        }
        if (!paired) { label(at(.26,.72),tr("SWR --"),ink,.031); }
    }
    const QStringList legends{"S","V","A","W","SWR","COMP","ALC"};
    for (int i=0; i<m_channels.size(); ++i) {
        if (!cross && !ananChannelIncluded(i)) { continue; }
        const Channel& ch=m_channels[i];
        const bool watts=ch.config["normalisePower"].toBool();
        const auto raw=[&](double key) {
            const int binding=i==0 ? bindingId() : ch.binding;
            return watts ? key*powerBasisForChannel(i)/100. :
                key-(m_aboveS9 && isReceiveSignalBinding(binding) ? 20 : 0);
        };
        const QPointF pivot=needlePivot(i,r);
        const auto mark=[&](double key) { return needleTip(i,raw(key),r); };
        const auto& cal=ch.calibration;
        const QColor powerInk=optionalColor("powerScaleColor",QColor("#808080"));
        const QColor base=!watts ? ink : powerInk!=QColor("#808080") ? powerInk : alloy ? ink : cross && i==0 ? red : blue;
        if (!cross) {
            const double gap=i==5?.078:(i==4 || i==6)?.063:i==3?.05:.038;
            const QPointF origin=mark(cal.firstKey());
            static const QStringList names{"Signal","Volts","Amps","Power","SWR","Compression","ALC group"};
            static const QStringList units{"dBm","V","A","W","","dB","dB"};
            const bool supply = i == 1 && m_ananSupplyActive;
            const QString legend = supply ? QStringLiteral("PSU")
                : ch.name != names[i] || ch.units != units[i] ? (ch.name+" "+ch.units).trimmed() : legends[i];
            const QPointF pos=i==1 ? mark(cal.lastKey())+QPointF(w*(supply ? .065 : .04),0) : origin-QPointF(w*gap,0);
            const double half=qMin(supply ? .055 : gap-.008,qMin(pos.x()-r.left(),r.right()-pos.x())/w-.01);
            p.setPen(base);
            drawObjectText(p,QRectF(pos.x()-half*w,pos.y()-.022*w,2*half*w,.044*w),legend,.026*w);
        }
        for (auto it=cal.begin(); it!=cal.end(); ++it) {
            const double key=it.key();
            const bool signal=!cross && i==0;
            const QColor pen=signal && key>-73 ? red : base;
            const QPointF tip=mark(key);
            const QLineF ray(pivot,tip);
            const QPointF unit=(tip-pivot)/qMax(.001,ray.length());
            if (it!=cal.begin()) {
                const double prev=std::prev(it).key();
                const bool swr=!cross && i==4;
                const bool alc=!cross && i==6;
                const QColor band=swr ? (key<=1.5?green:key<=2?gold:red) : alc ? red : pen;
                QPainterPath arc(mark(prev));
                if (cross) {
                    // Exact elliptical arcs, including at the sparsely marked low end.
                    const double radius=w*.5*ch.config["lengthFactor"].toDouble();
                    const double rx=radius*ch.config["radiusX"].toDouble();
                    const double ry=radius*ch.config["radiusY"].toDouble();
                    const auto angle=[&](QPointF point) {
                        return QLineF(QPointF(),QPointF((point.x()-pivot.x())/rx,(point.y()-pivot.y())/ry)).angle();
                    };
                    const double start=angle(mark(prev));
                    arc.arcTo(QRectF(pivot.x()-rx,pivot.y()-ry,2*rx,2*ry),start,angle(tip)-start);
                } else {
                    for (int n=1;n<=16;++n) { arc.lineTo(mark(std::lerp(prev,key,n/16.))); }
                }
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(band,w*(swr || alc?.012:signal && key>-73?.008:.0037)));
                p.drawPath(arc);
                const int steps=QLineF(mark(prev),tip).length()>.08*w ? 5 : 2;
                for (int n=1;n<steps;++n) {
                    const QPointF pt=mark(std::lerp(prev,key,double(n)/steps));
                    p.setPen(QPen(pen,w*.0017));
                    const QPointF radial=(pt-pivot)/qMax(.001,QLineF(pivot,pt).length());
                    p.drawLine(pt,pt-radial*w*.009);
                }
            }
            p.setPen(QPen(pen,w*.003));
            p.drawLine(tip,tip-unit*w*(cross?.025:.015));
            QString value = watts ? wattTick(raw(key)) : QString::number(key, 'g', 3);
            if (signal) { value=key<=-73 ? QString::number((key+127)/6) : "+"+QString::number(key+73); }
            if (signal && (key<=-73 ? int((key+127)/6)%2==0 : int(key+73)%20!=0)) { continue; }
            if (cross) {
                if (alloy && (key == (i == 0 ? 80 : 16))) {
                    label(tip + unit * w * .044, value, pen, .029);
                    continue;
                }
                if (i==0 && key>10 && (int(key)%10!=0 || (key>=50 && key!=60 && key!=100))) { continue; }
                if (i==1 && ((key<1 && key!=0) || (key>2 && int(key)%2!=0) || (key>8 && key!=12 && key!=20))) { continue; }
            } else if ((i==3 && (key==30 || key==40 || key==60)) || (i==6 && key==-30)) {
                continue;
            }
            const double shift = alloy && value.size() >= 3 ? .045 : cross ? .035 : .023;
            const double zeroInset = alloy ? .058 : .04;
            const QPointF pos = cross && key == 0
                ? tip + QPointF((i == 0 ? zeroInset : -zeroInset)*w, -.016*w) : tip + unit*w*shift;
            if (cross && key==cal.lastKey()) {
                label(at(i==0?.44:.56,.09),value,pen,.032);
            } else {
                label(pos,value,pen,alloy ? .029 : cross ? .034 : .026);
            }
        }
        if (hasLegalMarker(i)) {
            const QLineF marker(pivot,needleTip(i,legalMarkerW(),r));
            p.setPen(QPen(red,.006*w));
            p.drawLine(marker.pointAt(.95),marker.p2());
        }
    }
    p.restore();
}
void CompositePresetItem::paintNeedles(QPainter& p,const QRectF& outer,bool background) {
    if(m_face==Face::Anan) { paintAnan(p,outer,background); return; }
    if(usesVectorDial()) {
        const double line=qMin(outer.height()*.10,outer.width()*.065);
        const double header=m_config["showTitle"].toBool()?line:0;
        const double footer=m_config["showReadout"].toBool()?line:0;
        const QRectF dial=fitAspect(outer.adjusted(0,header,0,-footer),.782);
        paintClassicDial(p,dial,background);
        if(background && header>0) {
            p.setPen(onDarkGlass(color(m_config,"titleColor")));
            drawObjectText(p,{outer.left(),outer.top(),outer.width(),header},m_config["title"].toString(),line*.68);
        }
        if(!background && footer>0) {
            const double cell=outer.width()/2;
            for(int i=0;i<2;++i) {
                if(!channelVisible(i)) { continue; }
                const Channel& ch=m_channels[i];
                const int precision=ch.config["normalisePower"].toBool()
                    ? qBound(1,2-int(std::floor(std::log10(crossFullScale(i)))),6) : 1;
                QString reading=ch.name+"  "+(ch.dynamics.hasReading()
                    ? QString::number(ch.dynamics.value(),'f',precision) : QStringLiteral("--"))+" "+ch.units;
                if(ch.dynamics.hasReading() && m_config["showPeakValue"].toBool()) {
                    reading+=tr("  Peak %1").arg(ch.dynamics.maxHistory(),0,'f',precision);
                }
                p.setPen(onDarkGlass(color(ch.config,"color")));
                drawObjectText(p,{outer.left()+cell*i+4,outer.bottom()-line,cell-8,line},reading,line*.54);
            }
        }
        return;
    }
    const double scale=objectTextScale(outer,{360,260}),size=m_config["fontSize"].toInt()*scale;
    const double aspect=m_face==Face::Cross ? .782 : .512;
    const double width=qMax(0.0,qMin(outer.width()-24*scale,(outer.height()-73*scale)/aspect));
    const QRectF r(outer.center().x()-width/2,outer.top()+25*scale,width,width*aspect);
    const QColor backdrop = lookColor(m_config, "backdropColor");
    const bool dark = backdrop == QColor("#fff1eee2") || backdrop.lightnessF() < .45;
    const QColor ink = dark ? onDarkGlass(lookColor(m_config, "lowColor")) : lookColor(m_config, "lowColor");
    const auto pointerInk = [&](int channel) {
        const QColor selected = lookColor(m_channels[channel].config, "color");
        if (!dark || selected != Qt::black) { return selected; }
        return channel == 0 ? QColor("#ff6258") : QColor("#86dafa");
    };
    if (background && dark) {
        const QRectF bezel = outer.adjusted(3 * scale, 0, -3 * scale, -2 * scale);
        QLinearGradient metal(bezel.topLeft(), bezel.bottomLeft());
        metal.setColorAt(0, QColor("#787c7f"));
        metal.setColorAt(.10, QColor("#303337"));
        metal.setColorAt(.90, QColor("#191c20"));
        metal.setColorAt(1, QColor("#56595c"));
        p.save();
        p.setBrush(metal);
        p.setPen(QPen(QColor("#080a0c"), scale));
        p.drawRoundedRect(bezel, 12 * scale, 12 * scale);
        p.setBrush(meterGlass(bezel));
        p.drawRoundedRect(bezel.adjusted(5 * scale, 5 * scale, -5 * scale, -5 * scale), 9 * scale, 9 * scale);
        p.restore();
    }
    QFont font=WorkspacePreview::readableFont(p.font(), p.device());
    if(background) {
        p.setPen(lookColor(m_config,"titleColor")); if(m_config["showTitle"].toBool()) { drawObjectText(p,QRectF(outer.left()+4*scale,outer.top()+5*scale,outer.width()-8*scale,22*scale),m_config["title"].toString(),size); }
    }
    QPainterPath marks;
    if(background) {
        for(int i=0;i<m_channels.size();++i) {
            if(!channelVisible(i)) {continue;}
            if(!m_channels[i].config.value(QStringLiteral("showNeedle")).toBool(true)) {continue;}
            const Channel& channel=m_channels[i];QPainterPath arc;bool first=true;
            const QPointF pivot=needlePivot(i,r);
            for(auto it=channel.calibration.cbegin();it!=channel.calibration.cend();++it) {
                const double raw=channel.config["normalisePower"].toBool()?it.key()*powerBasisForChannel(i)/100.0:it.key();
                const QPointF tip=needleTip(i,raw,r),delta=tip-pivot;
                const QPointF direction=delta/qMax(.001,std::hypot(delta.x(),delta.y()));
                if(first) {arc.moveTo(tip);first=false;} else {arc.lineTo(tip);}
                marks.moveTo(tip);marks.lineTo(tip-direction*(7*scale));
            }
            marks.addPath(arc);
        }
    }
    QPainterPathStroker stroker;stroker.setWidth(3*scale);
    const QPainterPath markInk=stroker.createStroke(marks);
    QVector<QRectF> labelRegions;
    const QRectF body(outer.left(),outer.top()+25*scale,outer.width(),outer.height()-69*scale);
    for(int i=0;i<m_channels.size();++i) {
        if(!channelVisible(i)) { continue; } const Channel& channel=m_channels[i]; const QJsonObject& c=channel.config;
        if(!c.value(QStringLiteral("showNeedle")).toBool(true)) { continue; }
        const QPointF pivot=needlePivot(i,r); const double stroke=c["strokeWidth"].toDouble()*std::hypot(r.width(),r.height())/450;
        if(background) {
            if(hasLegalMarker(i)) {
                const QPointF tip=needleTip(i,legalMarkerW(),r);
                const QPointF direction=(tip-pivot)/qMax(.001,std::hypot(tip.x()-pivot.x(),tip.y()-pivot.y()));
                p.setPen(QPen(lookColor(m_config,"highColor"),1.5));
                p.drawLine(tip,tip-direction*(7*scale));
            }
            // From Thetis MeterManager.cs:28016 [v2.10.3.15] — power scale ink.
            const QColor selected = c["normalisePower"].toBool() ? optionalColor("powerScaleColor", ink) : ink;
            const QColor scaleInk = dark && selected == QColor("#808080")
                ? QColor("#c8d2da") : dark ? onDarkGlass(selected) : selected;
            // A secondary scale (SWR on a cross meter) is inked with its own
            // needle colour so the two number sets are told apart.
            const QColor labelInk=c["normalisePower"].toBool()?scaleInk:lookColor(c,"color");
            const bool showLabels=c.value(QStringLiteral("showScaleLabels")).toBool(true);
            QPainterPath arc; int n=0;
            for(auto it=channel.calibration.begin();it!=channel.calibration.end();++it,++n) {
                const double raw=c["normalisePower"].toBool()?it.key()*powerBasisForChannel(i)/100.0:it.key()-(m_aboveS9 && (channel.binding==MeterBinding::SignalPeak || channel.binding==MeterBinding::SignalAvg)?20:0);
                const QPointF tip=needleTip(i,raw,r); if(n==0) { arc.moveTo(tip); } else { arc.lineTo(tip); }
                const QPointF direction=(tip-pivot)/std::hypot(tip.x()-pivot.x(),tip.y()-pivot.y());
                p.setPen(QPen(scaleInk,1.5)); p.drawLine(tip,tip-direction*(7*scale));
                // Sparse labels keep all supported minimum sizes readable.
                if(showLabels && (n==0 || n==channel.calibration.size()-1 || (channel.units.isEmpty() && std::abs(raw*2.0-std::round(raw*2.0))<0.01) || (channel.calibration.size()>3 && (i==0 && m_face==Face::Anan ? it.key()==-73 : c["normalisePower"].toBool() ? it.key()==50 : (!channel.units.isEmpty() && n==channel.calibration.size()/2))))) {
                    const QPointF label=tip+direction*((m_face==Face::Anan && i==4 ? -20 : (m_face==Face::Cross && i>0 ? -13 : 13))*scale);
                    QRectF box(label.x()-25*scale,label.y()-10*scale,50*scale,20*scale);
                    const QString value=(!c["normalisePower"].toBool()&&channel.units.isEmpty())?QString::number(raw,'f',1):QString::number(raw,'g',4);
                    const QFont finalFont=fitObjectText(p.font(),size,value,box,false,Qt::TextSingleLine,p.device());
                    const QFontMetricsF metrics(finalFont,p.device());
                    const QRectF ink=metrics.tightBoundingRect(value);
                    const auto region=[&](const QRectF& candidate) {
                        return QRectF(candidate.center().x()-ink.width()/2-2*scale,candidate.center().y()-ink.height()/2-2*scale,ink.width()+4*scale,ink.height()+4*scale);
                    };
                    const auto clear=[&](const QRectF& candidate) {
                        const QRectF bounds=region(candidate);
                        return body.contains(bounds) && !markInk.intersects(bounds) &&
                            std::none_of(labelRegions.cbegin(),labelRegions.cend(),[&](const QRectF& prior) {return prior.intersects(bounds);});
                    };
                    bool placed=clear(box);
                    // Keep every required mark; search the nearest clear position
                    // around its calibrated location rather than dropping a value.
                    for(int distance=8;distance<=96 && !placed;distance+=8) {
                        for(const QPointF& offset:{QPointF(0,-1),QPointF(1,0),QPointF(-1,0),QPointF(0,1),QPointF(.707,-.707),QPointF(-.707,-.707),QPointF(.707,.707),QPointF(-.707,.707)}) {
                            const QRectF candidate=box.translated(offset*(distance*scale));
                            if(clear(candidate)) {box=candidate;placed=true;break;}
                        }
                    }
                    labelRegions.append(region(box));
                    p.setFont(finalFont);p.setPen(labelInk);p.drawText(box,Qt::AlignCenter,value);
                }
            }
            p.setPen(QPen(labelInk,1.5)); p.drawPath(arc);
            p.setPen(QPen(ink,1.5));
            const double y=outer.bottom()-44*scale-(m_face==Face::Anan && i==1 ? 16*scale : 0)
                + (WorkspacePreview::enabled() ? 2*scale : 0);
            if(m_config["showReadout"].toBool() && !property("waveNodeReadoutSeparate").toBool()) { const QString capt=channel.units.isEmpty()?channel.name:channel.name+" ("+channel.units+")"; drawObjectText(p,QRectF(outer.left()+outer.width()*i/m_channels.size()+4*scale,y,outer.width()/m_channels.size()-8*scale,18*scale),capt,size); }
            continue;
        }
        if(!channel.dynamics.hasReading()) { continue; }
        p.save();p.setClipRect(body,Qt::IntersectClip);
        // From Thetis MeterManager.cs:40780-40855 [v2.10.3.15] — recent smoothed min/max fan.
        // adds the closing line
        if(c["showHistory"].toBool()) {
            QPainterPath fan; fan.moveTo(pivot); const double minimum=channel.dynamics.minHistory(),maximum=channel.dynamics.maxHistory();
            for(int step=0;step<=30;++step) { fan.lineTo(needleTip(i,minimum+(maximum-minimum)*step/30,r)); } fan.closeSubpath(); p.fillPath(fan,lookColor(c,"historyColor"));
        }
        const auto draw=[&](double value,QColor needle) {
            const QPointF tip=needleTip(i,value,r);
            // From Thetis MeterManager.cs:40912-40928 [v2.10.3.15] — source needle shadow.
            //shadow?
            if(c["shadow"].toBool() && faceShadow()) { const double shift=stroke*1.5*((tip.x()-r.center().x())/(r.width()/2)); for(int n=0;n<8;++n) { p.setPen(QPen(QColor(0,0,0,12),stroke*3*(1-n/7.0))); p.drawLine(pivot+QPointF(shift,stroke*1.5),tip+QPointF(shift,stroke*1.5)); } }
            p.setPen(QPen(needle,stroke)); p.drawLine(pivot,tip);
        };
        if(c["peakHold"].toBool()) { draw(channel.dynamics.maxHistory(),optionalColor("peakHoldColor",lookColor(m_config,"highColor"))); } draw(channel.dynamics.value(), pointerInk(i));
        p.restore();
    }
    if(!background && m_config["showReadout"].toBool() && !property("waveNodeReadoutSeparate").toBool()) {
        // Small power readings (a well-matched reflected line is a few
        // milliwatts) would read 0.0 W at one decimal, so show watts below
        // 1 W in milliwatts instead. The cell is narrow, so the line is kept
        // short: a compact channel name, units once, peak without units.
        const auto readoutName=[](const QString& name) {
            if(name.compare(QLatin1String("Reflected"),Qt::CaseInsensitive)==0) { return QStringLiteral("REF"); }
            return name;
        };
        const auto readoutNumber=[](const Channel& c,double v,bool withUnits) {
            const bool mw=c.units==QLatin1String("W") && std::abs(v)<1.0;
            const bool swr=c.name.compare(QLatin1String("SWR"),Qt::CaseInsensitive)==0;
            QString text=(mw||swr)?QString::number(mw?v*1000.0:v,'f',2):QString::number(v,'f',1);
            if(withUnits&&!swr) { text+=mw?QStringLiteral("mW"):(QLatin1Char(' ')+c.units); }
            return text;
        };
        QStringList readings;
        for(int i=0;i<m_channels.size();++i) {
            if(!channelVisible(i)) { continue; }
            const auto& c=m_channels[i];
            const bool has=c.dynamics.hasReading();
            QString text=readoutName(c.name)+QLatin1Char(' ');
            text+=has?readoutNumber(c,c.dynamics.value(),true):QStringLiteral("--");
            // The small-value peak would double the line length and clip in
            // the narrow cell; the live value is the useful one there.
            if(m_config["showPeakValue"].toBool()&&has&&!text.startsWith(QLatin1String("REF "))) { text+=QStringLiteral(" [")+readoutNumber(c,c.dynamics.maxHistory(),false)+QLatin1Char(']'); }
            readings.append(text);
        }
        p.setFont(font);
        // Stack the readings instead of splitting the width: the cross meter
        // cells are narrow, and "REF 6.1mW" needs the whole width.
        const int lines=qMax(1,readings.size());
        const double strip=(lines>1?qMax(44.0,19.0*lines):26.0)*scale;
        const double lineHeight=strip/lines;
        // Lift the readout off the very bottom edge: the pivot and the
        // "Amp-In/Amp-Out" captions need that space.
        const double stripTop=outer.bottom()-strip-12*scale;
        p.fillRect(QRectF(outer.left(),stripTop,outer.width(),strip),lookColor(m_config,"backdropColor")); p.setPen(lookColor(m_config,"lowColor"));
        for(int i=0;i<readings.size();++i) {
            drawObjectText(p,QRectF(outer.left()+4*scale,stripTop+i*lineHeight,outer.width()-8*scale,lineHeight),readings[i],size*16/18);
        }
    }
    if(background && m_face==Face::Anan && m_tx) { p.setPen(ink); p.drawText(QRectF(outer.right()-100,outer.top()+2,96,22),Qt::AlignCenter,QStringList{"","Power/SWR","Compression","ALC group","Amps"}.value(m_config["displayGroup"].toInt())+" ▾"); }
}
bool CompositePresetItem::usesVectorDial() const
{
    // The shared palettes use ANAN's calibrated vector scales. Choosing
    // Original again restores the saved artwork and light/dark preference.
    return m_config["classicDial"].toBool()
        || (m_face == Face::Anan && m_config["dialTheme"].toInt(AnanDial::kOriginal) != AnanDial::kOriginal);
}

void CompositePresetItem::paintAnanInsets(QPainter& p, const QRectF& skin)
{
    const bool vector = usesVectorDial();
    const int theme = m_config["dialTheme"].toInt(AnanDial::kOriginal);
    const bool dark = theme >= 0 ? qGray(VintageMeterFace::theme(theme).faceTop) < 128
        : !vector || theme == AnanDial::kFlat || m_config["darkMode"].toBool();
    const QColor ink = dark ? QColor("#f6f2df") : QColor("#202223");
    const QColor accent = dark ? QColor("#ff6959") : QColor("#b51c14");
    const QColor sourceInk = dark ? QColor("#86d5ff") : QColor("#145081");
    const double w = skin.width();
    const double h = skin.height();
    const auto box = [&](double x, double y, double width, double height) {
        return QRectF(skin.left() + x*w, skin.top() + y*h, width*w, height*h);
    };
    if (!m_tx && m_signalPeak && channelHasReading(0) && channelVisible(0)
        && *m_signalPeak > channelValue(0) + 1.0) {
        const QPointF tip = needleTip(0, *m_signalPeak, skin);
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(accent);
        p.drawEllipse(tip, w * .007, w * .007);
        p.restore();
    }
    if (!m_tx && m_heldPeak && channelHasReading(0) && channelVisible(0)) {
        const QLineF mark(needlePivot(0, skin), needleTip(0, *m_heldPeak, skin));
        p.save();
        p.setPen(QPen(optionalColor("peakHoldColor", accent), qMax(1., w * .005)));
        p.drawLine(mark.pointAt(.955), mark.p2());
        p.restore();
    }
    if (!m_config["showInsets"].toBool() || w < 220) { return; }
    QString source;
    QString value;
    QString signal;
    if (m_tx) {
        const auto* mode = AnanDial::txChoice(m_config["txInset"].toInt());
        if (!mode) { return; }
        source = mode->binding == MeterBinding::HwVolts && m_ananSupplyActive
            ? QStringLiteral("PSU") : QString::fromLatin1(mode->title);
        auto sample = m_txInset;
        for (int i = 1; i < m_channels.size(); ++i) {
            if (m_channels[i].binding == mode->binding && channelFromMmio(i)) {
                sample = channelHasReading(i) ? std::optional<double>(channelValue(i)) : std::nullopt;
                break;
            }
        }
        value = sample ? QString::number(*sample, 'f', mode->decimals)
            + QString::fromLatin1(mode->unit) : QStringLiteral("--");
        signal = QStringLiteral("TX");
    } else {
        if (!ananChannelIncluded(0) || !channelVisible(0) || hasMmioBinding()) { return; }
        switch (bindingId()) {
        case MeterBinding::SignalMaxBin: source = QStringLiteral("Max Bin"); break;
        case MeterBinding::SignalAvg: source = QStringLiteral("Sig Avg"); break;
        case MeterBinding::SignalPeak:
            source = showSignalPeak() ? QStringLiteral("Signal Peak") : QStringLiteral("Signal");
            break;
        default: return;
        }
        if (channelHasReading(0)) {
            const double level = m_signalPeak.value_or(channelValue(0));
            signal = formatSignalReading(level, MeterUnit::S, m_aboveS9, false);
            value = QStringLiteral("%1 dBm").arg(level, 0, 'f', 0);
        } else {
            signal = QStringLiteral("--");
            value = QStringLiteral("-- dBm");
        }
    }

    // Stay clear of the printed ALC and voltage legends, including the
    // wider PSU legend. Use the actual glyph metrics at compact dock sizes.
    p.save();
    QFont font = WorkspacePreview::readableFont(p.font(), p.device());
    font.setBold(true);
    font.setItalic(false);
    const auto label = [&](const QRectF& area, const QString& line, double pixels, QColor color,
                           const QString& fitText = {}, Qt::Alignment align = Qt::AlignCenter) {
        font.setPixelSize(qMax(1, qRound(pixels)));
        const QFontMetricsF metrics(font, p.device());
        const double advance = metrics.horizontalAdvance(fitText.isEmpty() ? line : fitText);
        const double fit = qMin(1., qMin(area.width() / qMax(1., advance),
                                        area.height() / metrics.height()));
        const int size = qFloor(font.pixelSize() * fit);
        if (size < 7) { return; }
        font.setPixelSize(size);
        p.setFont(font);
        p.setPen(color);
        p.drawText(area, align, line);
    };
    const QRectF left = vector ? box(.027, .753, .185, .169) : box(.050, .704, .127, .155);
    label(left.adjusted(0, 0, 0, -left.height() * .53), source, w*.028, sourceInk);
    label(left.adjusted(0, left.height() * .47, 0, 0), value, w*.033, ink);
    const QRectF right = vector ? box(.768, .705, .195, .155) : box(.818, .70, .128, .155);
    const int plus = signal.indexOf(QLatin1Char('+'));
    const double pixels = right.width() * .238;
    if (m_tx || signal == QStringLiteral("--")) {
        label(right, signal, pixels, m_tx ? accent : ink);
    } else {
        // Keep the S reading at the original center. Reserve the same space
        // for every digit, then append the over-S9 value toward the bezel.
        const double column = right.width();
        const QRectF units = right.adjusted(.29 * column, 0, -.29 * column, 0);
        const double suffixLeft = units.right() + .02 * column;
        const double bezel = (vector ? .014 : .04) * w;
        const QRectF excess(suffixLeft, right.top(), skin.right() - bezel - suffixLeft, right.height());
        constexpr auto kAnchor = Qt::AlignLeft | Qt::AlignVCenter;
        label(units, plus < 0 ? signal : signal.left(plus), pixels, ink, QStringLiteral("S8"), kAnchor);
        if (plus >= 0) {
            label(excess, signal.mid(plus), pixels, accent, QStringLiteral("+60"), kAnchor);
        }
    }
    p.restore();
}

void CompositePresetItem::paintAnan(QPainter& p,const QRectF& outer,bool background) {
    using namespace AnanFace;
    const AnanFaceGeometry geometry=ananGeometry(outer,m_config["fontSize"].toInt(),m_config["showReadout"].toBool(),m_config["showPeakValue"].toBool(),ananReadoutCount(),ananReadoutCellWidth(outer.width()));
    const QRectF& skin=geometry.skin;
    if(skin.isEmpty()) { return; }
    const auto text=[&](const QRectF& box,const QString& value,double size,QColor ink,Qt::Alignment alignment=Qt::AlignCenter,int minimumPixels=1) {
        QFont font=WorkspacePreview::readableFont(p.font(), p.device()); font.setBold(true); font.setItalic(false); font.setPixelSize(WorkspacePreview::readableTextPixelSize(qMax(1,qRound(size))));
        const QFontMetricsF metrics(font);
        const double factor=qMin(1.0,qMin(box.width()/qMax(1.0,metrics.horizontalAdvance(value)),box.height()/qMax(1.0,metrics.height())));
        font.setPixelSize(WorkspacePreview::readableTextPixelSize(qMax(minimumPixels,qFloor(size*factor)))); p.setFont(font); p.setPen(ink); p.drawText(box,alignment,value);
    };
    const auto included=[&](int i) { return ananChannelIncluded(i); };
    if(background) {
        if(m_config["showTitle"].toBool()) {
            const double headingHeight=geometry.selector.height();
            text(QRectF(outer.left()+4,outer.top(),outer.width()-(m_tx?geometry.selector.width()+8:8),headingHeight),
                m_config["title"].toString(),geometry.readoutFont,onDarkGlass(color(m_config,"titleColor")),Qt::AlignLeft|Qt::AlignVCenter);
        }
        if(m_tx) {
            const QString group=QStringList{"All transmit meters","Power/SWR","Compression","ALC group","Amps"}.value(m_config["displayGroup"].toInt());
            text(geometry.selector,group+QStringLiteral(" ▾"),geometry.readoutFont,onDarkGlass(color(m_config,"lowColor")),Qt::AlignRight|Qt::AlignVCenter);
        }
    }
    if(!background && m_config["showReadout"].toBool() && !property("waveNodeReadoutSeparate").toBool()) {
        const int count=ananReadoutCount();
        const int columns=qMin(geometry.columns,qMax(1,count)),rows=qMax(1,(count+columns-1)/columns);
        const double width=geometry.readout.width()/columns,height=geometry.readout.height()/rows;
        int cell=0;
        for(int i=0;i<m_channels.size();++i) {
            if(!included(i) || !channelVisible(i)) { continue; }
            const Channel& channel=m_channels[i]; const bool available=channel.dynamics.hasReading();
            const QString unit=channel.units;
            const int precision=usesVectorDial() && channel.config["normalisePower"].toBool()
                ? qBound(1,2-int(std::floor(std::log10(powerBasisForChannel(i)))),6) : 1;
            const QString value=available?(i==0 && unit==QStringLiteral("dBm")?signalReadout(channel.dynamics.value()):QString::number(channel.dynamics.value(),'f',precision)+" "+unit):QStringLiteral("-- ")+unit;
            const QRectF box(geometry.readout.left()+cell%columns*width,geometry.readout.top()+cell/columns*height,width,height);
            const double contentHeight=geometry.nameHeight+geometry.valueHeight+geometry.peakHeight;
            const double top=box.top()+qMax(0.0,(height-contentHeight)/2);
            text(QRectF(box.left()+3,top,width-6,geometry.nameHeight),channelDisplayName(i),qMax(11.0,geometry.readoutFont*.75),onDarkGlass(color(m_config,"titleColor")),Qt::AlignCenter,11);
            text(QRectF(box.left()+3,top+geometry.nameHeight,width-6,geometry.valueHeight),value,geometry.readoutFont,onDarkGlass(color(channel.config,"color")),Qt::AlignCenter,12);
            if(m_config["showPeakValue"].toBool()) {
                text(QRectF(box.left()+3,top+geometry.nameHeight+geometry.valueHeight,width-6,geometry.peakHeight),available?QStringLiteral("Peak %1").arg(channel.dynamics.maxHistory(),0,'f',precision):QStringLiteral("Peak --"),qMax(11.0,geometry.readoutFont*.7),onDarkGlass(optionalColor("peakValueColor",color(m_config,"lowColor"))),Qt::AlignCenter,11);
            }
            ++cell;
        }
    }
    // The open lower right of the face is clear of the RX needle sweep.
    // Use the displayed reading, including Max Bin and the band correction.
    if(usesVectorDial()) {
        paintClassicDial(p,skin,background);
        if (!background) { paintAnanInsets(p, skin); }
        return;
    }
    const double scale=geometry.scale,fontRatio=m_config["fontSize"].toDouble()/18;
    QPainterPath glass; glass.addRoundedRect(geometry.window,44*scale,44*scale);
    static const QImage defaultArt(QStringLiteral(":/meters/anan-approved-clean.jpg"));
    const QString artPath=faceArtPath(std::hypot(skin.width(),skin.height()));
    if(artPath!=QStringLiteral(":/meters/anan-approved-clean.jpg") && artPath!=m_faceArtLoaded) { m_faceArtImage.load(artPath); m_faceArtLoaded=artPath; }
    const QImage& art=artPath==QStringLiteral(":/meters/anan-approved-clean.jpg")?defaultArt:m_faceArtImage;
    static const QImage hubs(QStringLiteral(":/meters/anan-approved-hubs.jpg"));
    const auto active=[&](int i) {
        const int binding=i==0?bindingId():m_channels[i].binding;
        return channelVisible(i) && (bindingSupport(binding)==BindingSupport::Supported || m_channels[i].dynamics.hasReading());
    };
    const auto raw=[&](int i,double key) {
        const Channel& channel=m_channels[i]; const int binding=i==0?bindingId():channel.binding;
        return channel.config["normalisePower"].toBool()?key*powerBasisForChannel(i)/100.0:
            key-(m_aboveS9 && isReceiveSignalBinding(binding)?20:0);
    };
    const auto theta=[&](int i,double value) {
        const Channel& channel=m_channels[i];
        return angle(i,calibratedPoint(i,value),channel.calibration.first(),channel.calibration.last());
    };
    const auto silver=[&](const QRectF& box) {
        QLinearGradient gradient(box.topLeft(),box.topRight());
        gradient.setColorAt(0,QColor("#c2cbd0")); gradient.setColorAt(.38,QColor("#fbfdff"));
        gradient.setColorAt(.68,QColor("#e3e9ec")); gradient.setColorAt(1,QColor("#b1bdc4"));
        return QBrush(gradient);
    };
    const QString powerScaleInk=m_config.value(QStringLiteral("powerScaleColor")).toString();
    const auto markInk=[&](int i,double key) {
        // From Thetis MeterManager.cs:28016 [v2.10.3.15] — power scale ink.
        if(i==3 && !powerScaleInk.isEmpty()) { return onDarkGlass(QColor(powerScaleInk)); }
        if(i==0 && key>-73) { return color(m_config,"highColor")==QColor("#ffff4444")?QColor("#ff1429"):color(m_config,"highColor"); }
        if(i==6 && key<0) { return QColor("#1bb9f4"); }
        return color(m_config,"lowColor")==QColor("#ff203040")?QColor("#e5eef3"):onDarkGlass(color(m_config,"lowColor"));
    };
    p.setRenderHint(QPainter::SmoothPixmapTransform,true);
    if(background) {
        p.drawImage(skin,art);
        p.fillPath(glass,meterGlass(geometry.window));
    }
    p.save(); p.setClipPath(glass,Qt::IntersectClip);
    if(background) {
        QVector<QPainterPath> paintedClearance;
        QVector<QRectF> occupied;
        const double clearance=3*qMin(1.0,skin.width()/600);
        const auto recordClearance=[&](const QPainterPath& path,double stroke) {
            // Measure the square caps/bevel joins actually painted by QPen;
            // segment distance alone underestimates their corner clearance.
            QPainterPathStroker stroker; stroker.setWidth(stroke+2*clearance);
            stroker.setCapStyle(Qt::SquareCap); stroker.setJoinStyle(Qt::BevelJoin);
            paintedClearance.append(stroker.createStroke(path));
        };
        const auto line=[&](const QPointF& a,const QPointF& b,double stroke,const QBrush& ink) {
            p.setPen(QPen(ink,stroke)); p.drawLine(a,b);
            QPainterPath path; path.moveTo(a); path.lineTo(b); recordClearance(path,stroke);
        };
        for(int i=0;i<m_channels.size();++i) {
            if(!included(i) || !hasLegalMarker(i)) { continue; }
            const QPointF tip=needleTip(i,legalMarkerW(),skin),pivot=needlePivot(i,skin);
            const QPointF direction=(tip-pivot)/qMax(.001,std::hypot(tip.x()-pivot.x(),tip.y()-pivot.y()));
            line(tip,tip-direction*(7*scale),qMax(1.0,1.5*scale),onDarkGlass(color(m_config,"highColor")));
        }
        const auto arc=[&](int i,double begin,double end,const QBrush& ink,double width) {
            QPainterPath path;
            const double stroke=qMax(1.0,width*scale);
            for(int step=0;step<=90;++step) {
                const QPointF point=toWidget(atAngle(i,m_channels[i].config,(begin+(end-begin)*step/90)*M_PI/180),skin);
                if(step==0) { path.moveTo(point); } else { path.lineTo(point); }
            }
            p.setPen(QPen(ink,stroke)); p.drawPath(path); recordClearance(path,stroke);
        };
        // Paint scales in the preview's outer-to-inner order. Every drawn arc
        // and tick participates in the numeric ink clearance measurement.
        const QVector<int> order{0,3,4,2,5,6,1};
        for(int i:order) {
            if(!included(i)) { continue; }
            p.save(); if (!channelVisible(i)) { p.setOpacity(p.opacity() * .22); }
            const Role& r=role(i); const QJsonObject& config=m_channels[i].config;
            const QBrush ink=color(m_config,"lowColor")==QColor("#ff203040")?silver(geometry.window):QBrush(onDarkGlass(color(m_config,"lowColor")));
            arc(i,r.paintStart,r.paintEnd,ink,7);
            if(i==0) { arc(i,theta(i,raw(i,-73))*180/M_PI,r.paintEnd,markInk(i,-53),8); }
            if(i==6) { arc(i,r.start,theta(i,raw(i,0))*180/M_PI,markInk(i,-30),8); }
            QMap<double,bool> ticks;
            for(double value:values()[i]) { ticks[value]=true; }
            const auto& calibration=m_channels[i].calibration;
            for(auto knot=calibration.cbegin();knot!=calibration.cend();++knot) {
                if(!ticks.contains(knot.key())) { ticks[knot.key()]=false; }
                const auto next=std::next(knot);
                if(next==calibration.cend()) { continue; }
                const int divisions=i==6?5:3;
                for(int step=1;step<divisions;++step) {
                    const double key=knot.key()+(next.key()-knot.key())*step/divisions;
                    if(!ticks.contains(key)) { ticks[key]=false; }
                }
            }
            for(auto tick=ticks.cbegin();tick!=ticks.cend();++tick) {
                const double value=raw(i,tick.key()); const QPointF tip=needleTip(i,value,skin);
                const QPointF normal=ellipseNormal(i,config,theta(i,value));
                const double length=i==0?(tick.value()?32:16):i==5?(tick.value()?12:8):(tick.value()?20:10);
                line(tip,tip+normal*(i==0?1:-1)*length*scale,qMax(.75,(tick.value()?7:4)*scale),markInk(i,tick.key()));
            }
            p.restore();
        }
        const QStringList defaultNames{"Signal","Volts","Amps","Power","SWR","Compression","ALC group"};
        const QStringList defaultUnits{"dBm","V","A","W","","dB","dB"};
        const QColor defaultNeedles[]{QColor(233,51,50),Qt::black,Qt::black,QColor(233,51,50),Qt::black,Qt::black,Qt::black};
        const QVector<QImage>& crops=glyphs();
        for(int j=0;j<identities().size();++j) {
            const Identity& identity=identities()[j]; const int i=identity.channel;
            if(!included(i)) { continue; }
            const Channel& channel=m_channels[i];
            QRectF box(toWidget(identity.box.topLeft(),skin),QSizeF(identity.box.width()*scale,identity.box.height()*scale));
            const double grow=fontRatio;
            const QPointF center=box.center(); box.setSize(box.size()*grow); box.moveCenter(center);
            const double pad=3*scale*grow;
            const QRectF destination=box.adjusted(-pad,-pad,pad,pad);
            p.save(); if (!channelVisible(i)) { p.setOpacity(p.opacity() * .22); }
            const QString displayName = channelDisplayName(i);
            const bool renamed=!identity.unit && displayName!=defaultNames[i];
            const bool reunit=identity.unit && channel.units!=defaultUnits[i];
            const bool recolor=color(channel.config,"color")!=defaultNeedles[i] || color(m_config,"lowColor")!=QColor("#ff203040");
            if(renamed || reunit || recolor) {
                QString label=identity.text;
                if(renamed && j!=1) { label=displayName.toUpper(); }
                if(reunit) { label=channel.units; }
                const QColor fallback=color(channel.config,"color")!=defaultNeedles[i]?onDarkGlass(color(channel.config,"color")):
                    color(m_config,"lowColor")!=QColor("#ff203040")?onDarkGlass(color(m_config,"lowColor")):QColor("#e5eef3");
                text(box,label,qMax(7.0,42*scale*grow),fallback);
            } else {
                p.drawImage(destination,crops[j]);
            }
            p.restore(); occupied.append(box);
        }
        for(int i:order) {
            if(!included(i)) { continue; }
            int numberIndex=0;
            double previousNumberX=-std::numeric_limits<double>::infinity();
            for(double key:values()[i]) {
                const double value=raw(i,key),a=theta(i,value);
                const QPointF tip=needleTip(i,value,skin),normal=ellipseNormal(i,m_channels[i].config,a),tangent(-normal.y(),normal.x());
                const int sign=i==0?1:-1;
                const QString label=i==0?(key<=-73?QString::number(qRound((key+127)/6)):QStringLiteral("+%1").arg(key+73)):
                    QString::number(raw(i,key),'g',4);
                const QVector<double>& majors=values()[i];
                const QPointF before=numberIndex>0?needleTip(i,raw(i,majors[numberIndex-1]),skin):
                    tip*2-needleTip(i,raw(i,majors[numberIndex+1]),skin);
                const QPointF after=numberIndex+1<majors.size()?needleTip(i,raw(i,majors[numberIndex+1]),skin):tip*2-before;
                const double lowTangent=QPointF::dotProduct(before-tip,tangent)/2;
                const double highTangent=QPointF::dotProduct(after-tip,tangent)/2;
                const QPointF pivot=needlePivot(i,skin),radius=radii(i,m_channels[i].config)*scale;
                const auto phase=[&](const QPointF& point) { return std::atan2((point.y()-pivot.y())/radius.y(),(point.x()-pivot.x())/radius.x()); };
                const double beforePhase=numberIndex>0?phase(before):2*a-phase(after);
                const double afterPhase=numberIndex+1<majors.size()?phase(after):2*a-beforePhase;
                const double lowPhase=(beforePhase+a)/2,highPhase=(afterPhase+a)/2;
                // Keep the nested main-scale numbers between their own arc
                // and the next inner arc. Angular association alone can put
                // a Current value into the COMP row at a compact size.
                const int innerChannel=i==3?4:i==4?2:i==2?5:-1;
                const QPointF innerRadius=innerChannel>=0?radii(innerChannel,m_channels[innerChannel].config)*scale:QPointF();
                const bool nested=innerChannel>=0 && included(innerChannel) &&
                    QLineF(pivot,needlePivot(innerChannel,skin)).length()<.001 &&
                    innerRadius.x()<radius.x() && innerRadius.y()<radius.y();
                const auto inRow=[&](const QPointF& point) {
                    if(!nested) { return true; }
                    const QPointF relative=point-pivot;
                    return std::hypot(relative.x()/radius.x(),relative.y()/radius.y())<1 &&
                        std::hypot(relative.x()/innerRadius.x(),relative.y()/innerRadius.y())>1;
                };
                const QRect source=i==0?signalBoxes()[numberIndex]:QRect();
                QPainterPath inkPath; QRectF inkBounds,box; bool found=false;
                const int nominalPixels=qMax(1,qRound(42*scale*fontRatio));
                int previousPixels=-1;
                // A number stays beside its own calibrated major tick. Search
                // normal offsets first; only fit its original numeric style
                // proportionally if this local region cannot hold nominal ink.
                for(double fit:{1.,.95,.9,.85,.8,.75,.7}) {
                    const int pixels=qMax(1,qRound(nominalPixels*fit));
                    if(i!=0 && pixels==previousPixels) { continue; }
                    previousPixels=pixels;
                    QFont font = WorkspacePreview::readableFont(QFont(QStringLiteral("Arial")), p.device()); font.setBold(true); font.setPixelSize(WorkspacePreview::readableTextPixelSize(pixels));
                    inkPath=QPainterPath(); inkPath.addText(QPointF(0,0),font,label); inkBounds=inkPath.boundingRect();
                    const double halfWidth=i==0?source.width()*scale*fontRatio*fit/2:inkBounds.width()/2;
                    const double halfHeight=i==0?source.height()*scale*fontRatio*fit/2:inkBounds.height()/2;
                    const double tickLength=i==0?32:i==5?12:20;
                    const double normalSupport=std::abs(normal.x())*halfWidth+std::abs(normal.y())*halfHeight;
                    const QPointF base=tip+normal*sign*(tickLength*scale+normalSupport+clearance+3.5*scale);
                    const auto place=[&](double along,double away) {
                        const QPointF center=base+tangent*along*scale+normal*sign*away*scale;
                        return QRectF(center.x()-halfWidth,center.y()-halfHeight,halfWidth*2,halfHeight*2);
                    };
                    const auto fits=[&](const QRectF& candidate) {
                        const double x=candidate.center().x(),along=QPointF::dotProduct(candidate.center()-tip,tangent);
                        const double angle=phase(candidate.center());
                        return x>previousNumberX && along>=lowTangent && along<=highTangent && angle>=lowPhase && angle<=highPhase && inRow(candidate.center()) && geometry.window.contains(candidate) &&
                            std::none_of(occupied.cbegin(),occupied.cend(),[&](const QRectF& prior) { return prior.adjusted(-clearance,-clearance,clearance,clearance).intersects(candidate); }) &&
                            std::none_of(paintedClearance.cbegin(),paintedClearance.cend(),[&](const QPainterPath& stroke) { return stroke.intersects(candidate); });
                    };
                    const QVector<double> normalOffsets{0,4,8,12,16,20,24,28,32,40,48,64,80,-4,-8};
                    for(double away:normalOffsets) {
                        const QRectF candidate=place(0,away);
                        if(fits(candidate)) { box=candidate; found=true; break; }
                    }
                    if(!found) {
                        QVector<QPointF> candidates;
                        for(int away=-8;away<=80;away+=2) { for(int along=-70;along<=70;along+=2) { if(along!=0) { candidates.append({double(along),double(away)}); } } }
                        std::stable_sort(candidates.begin(),candidates.end(),[](const QPointF& x,const QPointF& y) { return std::hypot(x.x(),x.y())<std::hypot(y.x(),y.y()); });
                        for(const QPointF& candidate:candidates) {
                            const QRectF alternative=place(candidate.x(),candidate.y());
                            if(fits(alternative)) { box=alternative; found=true; break; }
                        }
                    }
                    if(found) { break; }
                    box=place(0,0);
                }
                // Impossible imported geometry is diagnosed, never disguised by
                // moving a value to a different tick or silently omitting it.
                if(!found) { qCWarning(lcMeter)<<"ANAN numeric ink cannot fit calibrated tick neighborhood"<<i<<key<<skin.size(); }
                p.save(); if (!channelVisible(i)) { p.setOpacity(p.opacity() * .22); }
                if(i==0 && color(m_config,"lowColor")==QColor("#ff203040") && color(m_config,"highColor")==QColor("#ffff4444")) {
                    p.drawImage(box,crops[identities().size()+numberIndex]);
                } else {
                    inkPath.translate(box.center()-inkBounds.center());
                    QLinearGradient metal(box.topLeft(),box.bottomLeft());
                    metal.setColorAt(0,Qt::white); metal.setColorAt(.42,QColor("#eff3f5")); metal.setColorAt(1,QColor("#bcc5cc"));
                    const QBrush ink=i==0 && key>-73?QBrush(markInk(i,key)):i==6 && key<0?QBrush(QColor("#2bc2ff")):
                        i==3 && !powerScaleInk.isEmpty()?QBrush(markInk(i,key)):
                        color(m_config,"lowColor")==QColor("#ff203040")?QBrush(metal):QBrush(onDarkGlass(color(m_config,"lowColor")));
                    p.fillPath(inkPath,ink);
                }
                p.restore(); occupied.append(box); previousNumberX=box.center().x(); ++numberIndex;
            }
        }
    } else {
        // Shared needleTip is used by marks, live motion, history and peak hold.
        for(int i:QVector<int>{1,6,5,2,4,3,0}) {
            if (!included(i) || !channelVisible(i)) { continue; }
            const Channel& channel=m_channels[i]; const QJsonObject& config=channel.config;
            const bool live=active(i) && channel.dynamics.hasReading();
            const QPointF pivot=needlePivot(i,skin);
            // Parked pointers describe the face, not a measurement. Unknown
            // support is dimmer; no parked value enters dynamics or history.
            p.save();
            if(!live) {
                const int binding=i==0?bindingId():channel.binding;
                p.setOpacity(p.opacity()*(bindingSupport(binding)==BindingSupport::Supported?.5:.35));
            }
            if(live && config["showHistory"].toBool()) {
                QPainterPath fan; fan.moveTo(pivot);
                for(int step=0;step<=30;++step) { fan.lineTo(needleTip(i,channel.dynamics.minHistory()+(channel.dynamics.maxHistory()-channel.dynamics.minHistory())*step/30,skin)); }
                fan.closeSubpath(); p.fillPath(fan,color(config,"historyColor"));
            }
            const QColor defaultInk=i==0 || i==3?QColor(233,51,50):QColor(Qt::black);
            const auto draw=[&](double value,bool peak) {
                const QPointF tip=needleTip(i,value,skin); const QPointF delta=tip-pivot;
                const double length=qMax(.001,std::hypot(delta.x(),delta.y()));
                const QPointF direction=delta/length,normal(-direction.y(),direction.x());
                const double width=(i==0 || i==3?10:7)*scale*config["strokeWidth"].toDouble()/2.5;
                QPainterPath needle; needle.moveTo(pivot+normal*width); needle.lineTo(tip); needle.lineTo(pivot-normal*width); needle.lineTo(pivot-direction*22*scale); needle.closeSubpath();
                if(config["shadow"].toBool() && faceShadow()) { QPainterPath shadow=needle; shadow.translate(scale,scale); p.fillPath(shadow,QColor(0,0,0,150)); }
                QLinearGradient red(pivot,tip); red.setColorAt(0,QColor("#91001a")); red.setColorAt(.38,QColor("#ff5361")); red.setColorAt(.6,QColor("#ff182f")); red.setColorAt(1,QColor("#ba1028"));
                const QBrush ink=peak?QBrush(onDarkGlass(optionalColor("peakHoldColor",color(m_config,"highColor")))):color(config,"color")!=defaultInk?QBrush(onDarkGlass(color(config,"color"))):i==0 || i==3?QBrush(red):silver(QRectF(pivot,tip).normalized());
                p.fillPath(needle,ink);
                p.setPen(QPen(i==0 || i==3?QColor("#ffc0bd"):QColor(Qt::white),qMax(.55,2.4*scale)));
                p.drawLine(pivot,tip-direction*12*scale);
            };
            if(live && config["peakHold"].toBool()) { draw(channel.dynamics.maxHistory(),true); }
            draw(live?displayedNeedleValue(i):raw(i,channel.calibration.firstKey()),false);
            p.restore();
        }
        // Foreground circles follow every channel's edited origin. Coincident
        // source pivots share a crop; edited pivots receive their own crop.
        QVector<QPointF> paintedHubs;
        for(int i:QVector<int>{0,3,4,2,5,6,1}) {
            if (!included(i) || !channelVisible(i)) { continue; }
            const QPointF pivot=needlePivot(i,skin);
            if(std::any_of(paintedHubs.cbegin(),paintedHubs.cend(),[&](const QPointF& point) { return QLineF(point,pivot).length()<.001; })) { continue; }
            const Role& r=role(i); const double radius=r.hubRadius*scale;
            QPainterPath circle; circle.addEllipse(pivot,radius,radius);
            p.save(); p.setClipPath(circle,Qt::IntersectClip);
            p.drawImage(QRectF(pivot.x()-radius,pivot.y()-radius,2*radius,2*radius),hubs,
                QRectF(r.hub.x()-r.hubRadius,r.hub.y()-r.hubRadius,2*r.hubRadius,2*r.hubRadius));
            p.restore(); paintedHubs.append(pivot);
        }
    }
    p.restore();
    if(!background) {
        // Restore the approved lower metal lip after needle stems and hubs.
        p.drawImage(QRectF(skin.left(),skin.top()+754*scale,skin.width(),(kHeight-754)*scale),art,QRectF(0,754,kWidth,kHeight-754));
    }
    if (!background) { paintAnanInsets(p, skin); }
    // The readout is painted above, before the classic dial and the face art,
    // so the WaveNode separate-readout property is honoured there.
}
void CompositePresetItem::paintEye(QPainter& p,const QRectF& outer) {
    const double scale=objectTextScale(outer,{260,180});
    const QRectF box=outer.adjusted(outer.width()*.22,28*scale,-outer.width()*.22,-24*scale); const auto& channel=m_channels.first();
    // Eye and bezel each sized by their scale, centred in the eye box; 1 fills it.
    // From Thetis MeterManager.cs:27807-27880 [v2.10.3.15] (EyeScale, EyeBezelScale)
    const auto centred=[&box](double s) { return s>=1.0?box:QRectF(box.center().x()-box.width()*s/2,box.center().y()-box.height()*s/2,box.width()*s,box.height()*s); };
    const QRectF r=centred(m_config.value(QStringLiteral("eyeScale")).toDouble(1.0));
    const QColor bright=lookColor(channel.config,"color"),closed(int(bright.red()*.35),int(bright.green()*.35),int(bright.blue()*.35)),dim(int(bright.red()*.75),int(bright.green()*.75),int(bright.blue()*.75));
    // From Thetis MeterManager.cs:37249-37368 [v2.10.3.15] — closed ellipse and bright above-S9 overlap.
    // scale percX for overlap hard coded for now
    const double fraction=channel.dynamics.hasReading()?calibratedPoint(0,channel.dynamics.value()).x()/.85:0;
    p.setPen(Qt::NoPen); p.setBrush(fraction<=.01?closed:dim); p.drawEllipse(r);
    if(fraction>.01 && fraction<1) { const double half=(360-int(360*fraction))/2.0; p.setBrush(closed); p.drawPie(r,int((-90-half)*16),int(half*2*16)); }
    if(fraction>=1) { const double half=int(360*(fraction-1))/2.0; p.setBrush(bright); p.drawPie(r,int((-90-half)*16),int(half*2*16)); }
    // From Thetis MeterManager.cs:33977-34010 [v2.10.3.15] — horizontal closed-section slits.
    // do the slits slits either side
    //start bottom
    // calc radius point right side
    //to top
    // calc radius point left side
    // adds the closing line
    QPainterPath slit; slit.moveTo(r.center()+QPointF(0,r.height()*.03)); slit.lineTo(r.center()+QPointF(r.width()*.4,0)); slit.lineTo(r.center()-QPointF(0,r.height()*.03)); slit.lineTo(r.center()-QPointF(r.width()*.4,0)); slit.closeSubpath(); p.fillPath(slit,closed);
    p.setBrush(QColor(32,32,32)); p.setPen(Qt::NoPen); p.drawEllipse(r.center(),r.width()/6,r.width()/6);
    // The bezel image sits over the eye (Thetis img.ZOrder 3 over me.ZOrder 2,
    // MeterManager.cs:23583, 23601 [v2.10.3.15]).
    const QString bezel=m_config.value(QStringLiteral("bezelImage")).toString();
    if(bezel!=m_bezelLoaded) { m_bezelLoaded=bezel; m_bezelImage=bezel.isEmpty()?QImage():QImage(bezel); }
    if(!m_bezelImage.isNull()) { p.drawImage(centred(m_config.value(QStringLiteral("bezelScale")).toDouble(1.0)),m_bezelImage); }
    if(m_config["showReadout"].toBool()) { p.setPen(lookColor(m_config,"lowColor")); drawObjectText(p,QRectF(outer.left(),outer.bottom()-22*scale,outer.width(),20*scale),channel.dynamics.hasReading()?signalReadout(channel.dynamics.value()):QStringLiteral("--"),m_config["fontSize"].toInt()*scale*12/18); }
}
void CompositePresetItem::paintHistory(QPainter& p,const QRectF& outer) {
    const double scale=objectTextScale(outer,{260,120}),size=m_config["fontSize"].toInt()*scale*11/18;
    const QRectF r=outer.adjusted(44*scale,28*scale,-14*scale,-22*scale); double low=m_config["minValue"].toDouble(),high=m_config["maxValue"].toDouble();
    // Both traces share the scale, so two slices compare on one axis.
    const bool second=trace2Shown();
    QVector<Sample> scaled=m_samples; if(second && m_trace2Unavailable.isEmpty()) { scaled+=m_samples2; }
    if(m_config["autoScale"].toBool() && !scaled.isEmpty()) { low=scaled.first().value; high=low; for(const Sample& s:scaled) { low=qMin(low,s.value); high=qMax(high,s.value); } low-=3; high+=3; }
    p.setPen(lookColor(m_config,"lowColor"));
    for(int n=0;n<=4;++n) { const double y=r.bottom()-r.height()*n/4; p.drawLine(QPointF(r.left(),y),QPointF(r.right(),y)); drawObjectText(p,QRectF(outer.left(),y-8*scale,40*scale,16*scale),QString::number(low+(high-low)*n/4,'f',0),size,Qt::AlignRight|Qt::AlignVCenter); }
    const QRectF trace2Cell(outer.left()+outer.width()*.66,r.bottom()+3*scale,outer.width()*.34-4*scale,18*scale);
    drawObjectText(p,QRectF(r.left(),r.bottom()+3*scale,second?trace2Cell.left()-r.left()-4*scale:r.width(),18*scale),QStringLiteral("Recent %1 s · %2").arg(m_config["historyMs"].toInt()/1000).arg(m_config["units"].toString()),size);
    const qint64 latest=qMax(m_samples.isEmpty()?qint64(0):m_samples.last().time,second && !m_samples2.isEmpty()?m_samples2.last().time:qint64(0));
    const auto drawTrace=[&](const QVector<Sample>& samples,const QColor& ink) {
        QPainterPath path; bool first=true;
        for(const Sample& s:samples) { QPointF point(r.right()-(latest-s.time)*r.width()/m_config["historyMs"].toDouble(),r.bottom()-qBound(0.0,(s.value-low)/(high-low),1.0)*r.height()); if(first) { path.moveTo(point); first=false; } else { path.lineTo(point); } }
        p.setPen(QPen(ink,2)); p.drawPath(path);
    };
    if(second && m_trace2Unavailable.isEmpty()) { drawTrace(m_samples2,lookColor(m_channels[1].config,"color")); }
    drawTrace(m_samples,lookColor(m_channels.first().config,"color"));
    if(second) {
        // Trace 2's readout; with no reading here it takes the unavailable
        // veil (MeterWidget's) alone, and trace 1 keeps drawing.
        const Channel& trace=m_channels[1];
        if(!m_trace2Unavailable.isEmpty()) { p.fillRect(trace2Cell,QColor(0x0f,0x0f,0x1a,170)); }
        p.setPen(lookColor(trace.config,"color"));
        if(m_config["showReadout"].toBool() || !m_trace2Unavailable.isEmpty()) { drawObjectText(p,trace2Cell,trace2ReadoutText(),size,Qt::AlignRight|Qt::AlignVCenter); }
    }
    if(m_config["showReadout"].toBool()) { drawObjectText(p,QRectF(outer.left()+outer.width()*.66,outer.top()+2*scale,outer.width()*.34-4*scale,22*scale),m_channels.first().dynamics.hasReading()?QString::number(m_channels.first().dynamics.value(),'f',1)+" "+m_config["units"].toString():QStringLiteral("--"),size,Qt::AlignRight|Qt::AlignVCenter); }
}
void CompositePresetItem::layoutChildren(int width,int height) {
    const QRectF r=pixelRect(width,height); const auto place=[&](MeterItem* child,double y,double h) { if(child) { child->setRect(r.left()/width,(r.top()+r.height()*y)/height,r.width()/width,r.height()*h/height); } };
    if(m_face==Face::Contest) { place(m_vfo,0,.3); place(m_bands,.3,.35); place(m_modes,.65,.2); place(m_clock,.85,.15); }
    else { place(m_vfo,0,1); place(m_clock,0,1); }
    if(m_bands) {
        // Existing ButtonBox uses width-derived cells. Fit complete grids within each child viewport.
        m_bands->setHeightRatio(float(r.height()*.35*5/(3*r.width()*.96)));
        m_modes->setHeightRatio(float(r.height()*.2*5/(2*r.width()*.96)));
    }
}
void CompositePresetItem::paint(QPainter& p,int width,int height) { paintForLayer(p,width,height,Layer::Background); paintForLayer(p,width,height,Layer::OverlayDynamic); }
void CompositePresetItem::paintForLayer(QPainter& p,int width,int height,Layer layer) {
    const QRectF r=pixelRect(width,height); p.save(); p.setClipRect(r); p.setRenderHint(QPainter::Antialiasing,true);
    // Legacy fade: a composite saved with fadeRx / fadeTx and no entry fade
    // keys keeps the instant 25% opacity; with the keys (hasExplicitFade)
    // MeterWidget draws the animated veil instead.
    if(!hasExplicitFade() && ((m_tx && m_config["fadeTx"].toBool()) || (!m_tx && m_config["fadeRx"].toBool()))) { p.setOpacity(.25); }
    QFont font=WorkspacePreview::readableFont(p.font(), p.device()); font.setPixelSize(WorkspacePreview::readableTextPixelSize(m_config["fontSize"].toInt())); p.setFont(font);
    const double textScale=m_face==Face::Anan?1:objectTextScale(r,{m_face==Face::Cross || m_face==Face::Contest?360.:260.,
        m_face==Face::PowerSwr?144.:m_face==Face::Cross?260.:m_face==Face::Contest?280.:m_face==Face::Eye?180.:120.});
    const double textSize=m_config["fontSize"].toInt()*textScale;
    const bool signal=m_face==Face::SignalText;
    const double contentHeight=qMax(0.0,r.height()-12*textScale);
    const double titleWeight=m_config["showTitle"].toBool()?m_config["fontSize"].toInt():0;
    const double mainWeight=m_config["showReadout"].toBool()?m_config["fontSize"].toInt():0;
    const double peakWeight=m_config["showPeakValue"].toBool()?14:0;
    const bool signalSub=signal && m_config.value("showSubMarker").toBool();
    const double subWeight=signalSub?signalSubLinePixels():0;
    const double totalWeight=qMax(1.0,titleWeight+mainWeight+peakWeight+subWeight);
    const double signalTitleHeight=contentHeight*titleWeight/totalWeight;
    const double signalPeakHeight=contentHeight*peakWeight/totalWeight;
    const double signalSubHeight=contentHeight*subWeight/totalWeight;
    if(layer==Layer::Background) {
        QColor backdrop=lookColor(m_config,"backdropColor");
        // The cross meter's Dark mode swaps a light face for the dark one;
        // a face the user already made dark is kept as it is.
        if(m_face==Face::Cross && m_config.value(QStringLiteral("darkMode")).toBool(false)
           && backdrop.lightnessF()>.5) {
            backdrop=QColor(27,27,27,backdrop.alpha());
        }
        p.fillRect(r,(m_face==Face::Anan || m_face==Face::Cross) && backdrop==QColor("#fff1eee2")?QColor(8,14,20):backdrop);
        if(m_face==Face::Anan || m_face==Face::Cross) { paintNeedles(p,r,true); }
        else if(m_config["showTitle"].toBool() && !m_vfo && !m_clock && m_face!=Face::PowerSwr) {
            p.setPen(lookColor(m_config,"titleColor"));
            const QRectF title=signal ? QRectF(r.left()+4*textScale,r.top()+2*textScale,r.width()-8*textScale,signalTitleHeight) :
                QRectF(r.left()+4*textScale,r.top()+2*textScale,(m_face==Face::History && m_config["showReadout"].toBool()?r.width()*.66:r.width())-8*textScale,22*textScale);
            drawObjectText(p,title,m_config["title"].toString(),textSize);
        }
    } else if(layer==Layer::OverlayDynamic) {
        if(m_face==Face::PowerSwr) { for(int i=0;i<2;++i) { paintBar(p,QRectF(r.left(),r.top()+r.height()*i/2,r.width(),r.height()/2),i); } }
        if(m_face==Face::Anan || m_face==Face::Cross) { paintNeedles(p,r,false); }

        if(m_face==Face::Eye) { paintEye(p,r); }
        if(m_face==Face::History) { paintHistory(p,r); }
        if(m_face==Face::SignalText) {
            const Channel& c=m_channels.first();
            // Thetis ShowType: the PK / AVG / FFT glyph, top right.
            // From Thetis MeterManager.cs:40550-40578 [v2.10.3.15] — FontSize * 0.32
            if(m_config.value("showType").toBool()) {
                SignalTextItem::paintReadingTypeGlyph(p,r,bindingId(),lookColor(m_config,"typeColor"),font.family(),textSize*.32);
            }
            const QRectF main(r.left()+8*textScale,r.top()+2*textScale+signalTitleHeight,r.width()-16*textScale,contentHeight-signalTitleHeight-signalPeakHeight-signalSubHeight);
            p.setPen(lookColor(c.config,"color"));
            if(m_config["showReadout"].toBool()) { drawObjectText(p,main,c.dynamics.hasReading()?signalReadout(c.dynamics.value()):"--",textSize); }
            // Thetis ShowSubMarker: the dBm (left) and uV (right) of the
            // reading under it, in the sub color, and beside the peak in
            // the peak color. From Thetis MeterManager.cs:40592-40601,40617-40626 [v2.10.3.15]
            const auto subTexts=[](double dbm,bool has) {
                return has?QPair<QString,QString>(QString::number(dbm,'f',1)+QStringLiteral(" dBm"),QString::number(std::pow(10.0,(dbm+107.0)/20.0),'f',2)+QStringLiteral(" µV"))
                          :QPair<QString,QString>(QStringLiteral("-- dBm"),QStringLiteral("-- µV"));
            };
            if(signalSub) {
                const QRectF sub(r.left()+8*textScale,main.bottom(),r.width()-16*textScale,signalSubHeight);
                const auto texts=subTexts(c.dynamics.value(),c.dynamics.hasReading());
                p.setPen(lookColor(m_config,"subMarkerColor"));
                drawObjectText(p,QRectF(sub.left(),sub.top(),sub.width()/2,sub.height()),texts.first,signalSubLinePixels()*textScale,Qt::AlignLeft|Qt::AlignVCenter);
                drawObjectText(p,QRectF(sub.center().x(),sub.top(),sub.width()/2,sub.height()),texts.second,signalSubLinePixels()*textScale,Qt::AlignRight|Qt::AlignVCenter);
            }
            p.setPen(optionalColor("peakValueColor",lookColor(m_config,"lowColor")));
            if(m_config["showPeakValue"].toBool()) {
                const QRectF peak(r.left()+8*textScale,r.bottom()-10*textScale-signalPeakHeight,r.width()-16*textScale,signalPeakHeight);
                const QString peakText="Peak "+(c.dynamics.hasReading()?signalReadout(c.dynamics.maxHistory()):QStringLiteral("--"));
                if(!signalSub) { drawObjectText(p,peak,peakText,14*textScale); }
                else {
                    const double third=peak.width()/3;
                    const auto texts=subTexts(c.dynamics.maxHistory(),c.dynamics.hasReading());
                    drawObjectText(p,QRectF(peak.left(),peak.top(),third,peak.height()),texts.first,14*textScale,Qt::AlignLeft|Qt::AlignVCenter);
                    drawObjectText(p,QRectF(peak.left()+third,peak.top(),third,peak.height()),peakText,14*textScale);
                    drawObjectText(p,QRectF(peak.left()+2*third,peak.top(),third,peak.height()),texts.second,14*textScale,Qt::AlignRight|Qt::AlignVCenter);
                }
            }
            if(c.config["showHistory"].toBool() && c.dynamics.hasReading()) { const double a=calibratedPoint(0,c.dynamics.minHistory()).x(),b=calibratedPoint(0,c.dynamics.maxHistory()).x(); p.fillRect(QRectF(r.left()+r.width()*a,r.bottom()-3*textScale,r.width()*(b-a),3*textScale),lookColor(c.config,"historyColor")); }
            if(c.config["peakHold"].toBool() && c.dynamics.hasReading()) { const double x=r.left()+r.width()*calibratedPoint(0,c.dynamics.maxHistory()).x(); p.setPen(QPen(lookColor(c.config,"color"),2)); p.drawLine(QPointF(x,r.bottom()-8*textScale),QPointF(x,r.bottom())); }
        }
        const TransientChildLayout childLayout(internalItems(),m_bands,m_modes);
        layoutChildren(width,height);
        for(MeterItem* child:internalItems()) { if(child!=m_clock) { child->paint(p,width,height); } }
        if(m_clock) {
            p.setFont(font);
            // layoutChildren derives these from the owner's integer pixelRect;
            // keep its bounded float products and established text-fit rounding.
            const float clockLeft=m_clock->x()*width,clockTop=m_clock->y()*height;
            const float clockWidth=m_clock->itemWidth()*width,clockHeight=m_clock->itemHeight()*height;
            const QRectF clock(static_cast<qreal>(clockLeft),static_cast<qreal>(clockTop),
                               static_cast<qreal>(clockWidth),static_cast<qreal>(clockHeight)); const QString mode=m_config["clockMode"].toString();
            // ClockItem's time source (tests fix it); unset, the current time.
            const QDateTime local=m_clock->currentLocalTime(); const QDateTime utc=local.toUTC(); p.setPen(m_clock->timeColour());
            const bool thetis=m_config.value("thetisFormat").toBool(false);
            const auto display=[&](QDateTime time,QString title,QRectF rect) {
                const bool show24=m_config["show24Hour"].toBool();
                const QString fmt=show24?"HH:mm:ss":"hh:mm:ss AP";
                const bool titleOn=m_config["showTitle"].toBool(),dateOn=m_config["showDate"].toBool();
                // Thetis's proportions on a new (thetisFormat) face: the title
                // at FontSize, the time at 1.9x and the date at 0.9x, each line
                // as tall as its share (MeterManager.cs:40515-40533
                // [v2.10.3.15]). A saved face keeps equal lines and sizes.
                const double titleScale=thetis?kClockTitleFontScale:1.0,timeScale=thetis?kClockTimeFontScale:1.0,dateScale=thetis?kClockDateFontScale:1.0;
                const double weights=(titleOn?titleScale:0.0)+timeScale+(dateOn?dateScale:0.0);
                const auto lineHeight=[&](double scale) { return rect.height()*scale/weights; };
                // Child clock roles use the owning face scale, then measured fitting.
                // Contest already assigns a compact child rectangle; do not multiply twice.
                double top=rect.top();
                if(titleOn) { p.setPen(m_clock->typeTitleColour()); drawObjectText(p,QRectF(rect.left()+2*textScale,top,rect.width()-4*textScale,lineHeight(titleScale)),title,textSize*titleScale); top+=lineHeight(titleScale); }
                p.setPen(m_clock->timeColour());
                const QRectF timeBox(rect.left()+2*textScale,top,rect.width()-4*textScale,lineHeight(timeScale));
                if(thetis && !show24) {
                    // 12 hour: h:mm:ss, then am / pm apart in a smaller font.
                    // From Thetis MeterManager.cs:40491-40495,40521-40525 [v2.10.3.15]
                    //time [original inline comment from MeterManager.cs:40521]
                    const double amPmWidth=timeBox.width()*kClockAmPmShare;
                    drawObjectText(p,timeBox.adjusted(0,0,-amPmWidth,0),ClockItem::thetisTime(time,false),textSize*timeScale,Qt::AlignRight|Qt::AlignVCenter);
                    drawObjectText(p,QRectF(timeBox.right()-amPmWidth,timeBox.top(),amPmWidth,timeBox.height()),ClockItem::thetisAmPm(time),textSize*kClockAmPmFontScale,Qt::AlignLeft|Qt::AlignVCenter);
                } else {
                    drawObjectText(p,timeBox,thetis?ClockItem::thetisTime(time,show24):time.toString(fmt),textSize*timeScale);
                }
                top+=lineHeight(timeScale);
                //date [original inline comment from MeterManager.cs:40532]
                if(dateOn) { p.setPen(m_clock->dateColour()); drawObjectText(p,QRectF(rect.left()+2*textScale,top,rect.width()-4*textScale,lineHeight(dateScale)),thetis?ClockItem::thetisDate(time):time.toString("yyyy-MM-dd"),textSize*dateScale); }
            };
            // Thetis titles the halves "local" and "utc".
            // From Thetis MeterManager.cs:40515-40516 [v2.10.3.15]
            const QString localTitle=thetis?QStringLiteral("local"):QStringLiteral("Local"),utcTitle=thetis?QStringLiteral("utc"):QStringLiteral("UTC");
            if(mode=="Both") { display(local,localTitle,QRectF(clock.left(),clock.top(),clock.width()/2,clock.height())); display(utc,utcTitle,QRectF(clock.center().x(),clock.top(),clock.width()/2,clock.height())); } else { display(mode=="UTC"?utc:local,mode=="UTC"?utcTitle:localTitle,clock); }
        }
    }
    p.restore();
}
bool CompositePresetItem::handleMousePress(QMouseEvent* event,int w,int h) {
    if(m_inert) { return false; } const TransientChildLayout childLayout(internalItems(),m_bands,m_modes); layoutChildren(w,h);
    if(m_face==Face::Anan && m_tx && event->button()==Qt::LeftButton && ananGroupControlRect(w,h).contains(event->position())) { m_config["displayGroup"]=(m_config["displayGroup"].toInt()+1)%5; markPresentationDirty(true); return true; }
    for(MeterItem* child:internalItems()) { if(child->hitTest(event->position(),w,h) && child->handleMousePress(event,w,h)) { return true; } } return false;
}
bool CompositePresetItem::handleMouseRelease(QMouseEvent* e,int w,int h) { if(m_inert) { return false; } const TransientChildLayout childLayout(internalItems(),m_bands,m_modes); layoutChildren(w,h); bool result=false; for(MeterItem* child:internalItems()) { result=child->handleMouseRelease(e,w,h)||result; } return result; }
bool CompositePresetItem::handleMouseMove(QMouseEvent* e,int w,int h) { if(m_inert) { return false; } const TransientChildLayout childLayout(internalItems(),m_bands,m_modes); layoutChildren(w,h); bool result=false; for(MeterItem* child:internalItems()) { result=child->handleMouseMove(e,w,h)||result; } return result; }
bool CompositePresetItem::handleWheel(QWheelEvent* e,int w,int h) { if(m_inert) { return false; } const TransientChildLayout childLayout(internalItems(),m_bands,m_modes); layoutChildren(w,h); for(MeterItem* child:internalItems()) { if(child->hitTest(e->position(),w,h) && child->handleWheel(e,w,h)) { return true; } } return false; }
} // namespace NereusSDR
