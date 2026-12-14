// Ported from Thetis MeterManager.cs [v2.10.3.15].
// Modification history (NereusSDR):
//   2026-11-03 - Optional Instrument face on existing bar records, adapting
//                 Brian Sutton's PR #731 proposal; keep calibration, live
//                 dynamics and editor settings. J.J. Boyd (KG4VCF), with
//                 OpenAI Codex.
//   2026-10-26 - Colours at their defaults follow the workspace look when
//                 drawn (ItemColourLook.h); saved colours are unchanged.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - A new bar whose flavor name joins words (SignalMaxBin,
//                 SignalAvg, CfcGain, ...) takes the caption Thetis draws
//                 over it, its reading's name ("Signal Max FFT Bin"),
//                 instead of the upper-cased flavor ("SIGNALMAXBIN"). A
//                 saved layout keeps its stored label. A caption too long
//                 for its slot at the 11 px minimum ends in an ellipsis.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - txStage(), txStageOff() and applyTxStageState(): the EQ,
//                 Leveler, Leveler Gain, CFC, CFC Gain and Compressor bars
//                 dim while their TX stage is off, as Thetis's OnEQChanged,
//                 OnLevelerChanged, OnCFCChanged and OnCompandChanged do.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Standalone PWR, Reverse PWR and SWR bars (meter.pwr,
//                 meter.reversePwr, meter.swr): the TX power, reverse power
//                 and SWR readings, multi-point calibration, NormaliseTo100W
//                 with a powerLimitW key (0 follows the radio's rating) and
//                 the Thetis power scale labels. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Thetis bar colour set: lowColor/highColor (scale),
//                 showMarker, peakHoldColor, segLowColor/segHighColor,
//                 peakValueColor, subColor/showSub and showTitle keys.
//                 An absent key keeps today's paint, including the average
//                 marker at (169,169,169) and the white/red scale. New items
//                 take kBarPresetThetisDefaults per variant and a new custom
//                 bar 0/10/7.5, "?" and "Title". J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - A second data source (MMIO) variable drives the average
//                 marker (setSecondaryValue(1, ...)); the radio's average
//                 reading then leaves it alone. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - The meter.adcMax reason reads "ADC magnitude is not
//                 available", which makes no promise. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - meter.adcMax has no reading provider yet: its bar draws the
//                 unavailable veil with "ADC magnitude is not reported yet"
//                 instead of staying blank. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-10-08 - Workspace preview data colours (JJ's decision B): the
//                 default backdrop reads WorkspacePreview::dataBackground(),
//                 the role of the container around the meter or the user's
//                 colour for that container. Ink unchanged; a backdrop the
//                 user set is kept. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-04 — Selected RX source identity and RX-only presentation reset by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-03 — Responsive object text and measured role fitting by J.J. Boyd
//                 (KG4VCF), AI-assisted via OpenAI Codex.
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

// Modification history (NereusSDR):
//   2026-10-12 - Apply the approved workspace-only 11 px text minimum.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-26 - typeIdForFlavor: the one flavor-to-type conversion, shared
//                 by typeId(), the content registry and the legacy importer.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

#include "BarPresetItem.h"
#include "gui/InstrumentBarDrawing.h"
#include "gui/meters/ItemColourLook.h"
#include "PresetGeometry.h"
#include "CompositePresetItem.h"
#include "gui/meters/MeterPoller.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/TransmitModel.h"
#include <QPainter>
#include <QJsonDocument>
#include <algorithm>
#include <utility>
namespace NereusSDR {
namespace {
// ADC maximum magnitude has no core provider yet. Thetis reads ADC_MAX_MAG
// from the Protocol 2 high-priority packet, bytes 35-38 (From Thetis
// console.cs:47057,47221; ChannelMaster netInterface.c:159-166;
// network.c:721-722 [v2.10.3.15]), which NereusSDR does not parse. Until it
// does, the bar names the reason rather than drawing nothing.
QString adcMaxUnavailableText() { return QStringLiteral("ADC magnitude is not available"); }
bool adcMaxWithoutProvider(const BarPresetItem& item)
{
    return item.typeId()==QStringLiteral("meter.adcMax") && item.bindingId()<0 && !item.hasMmioBinding();
}
// The caption Thetis draws over a bar is its scale's reading name: each
// AddXxxBar sets cs.ReadingSource = cb.ReadingSource and cs.ShowType = true,
// and the H_SCALE paint draws scale.ReadingName (From Thetis
// MeterManager.cs:33413-33420 [v2.10.3.15]), which is
// MeterManager.ReadingName(reading) (:7012). Only the flavors whose
// upper-cased name would join words take it; the others keep theirs.
struct BarCaption { const char* flavor; const char* caption; };
constexpr BarCaption kThetisBarCaptions[] = {
    // From Thetis MeterManager.cs:22828,22857,22884-22886 and :2277 [v2.10.3.15]
    {"SignalAvg", "Signal Average"},
    // From Thetis MeterManager.cs:22832,22857,22884-22886 and :2311 [v2.10.3.15]
    {"SignalMaxBin", "Signal Max FFT Bin"},
    // From Thetis MeterManager.cs:24954 and :2279 [v2.10.3.15]
    {"CfcGain", "CFC Compression"},
    // From Thetis MeterManager.cs:24599 and :2294 [v2.10.3.15]
    {"LevelerGain", "Leveler Gain"},
    // From Thetis MeterManager.cs:24746 and :2272 [v2.10.3.15]
    {"AlcGain", "ALC Compression"},
    // From Thetis MeterManager.cs:24807 and :2273 [v2.10.3.15]
    {"AlcGroup", "ALC Group"},
    // From Thetis MeterManager.cs:23233 and :2269 [v2.10.3.15]
    {"AgcGain", "AGC Gain"},
    // From Thetis MeterManager.cs:22951 and :2313 [v2.10.3.15]
    {"AdcMax", "ADC Max Magnitude"},
    // From Thetis MeterManager.cs:23162 and :2274 [v2.10.3.15]
    {"PbSnr", "Estimated PBSNR"},
};
QString variantCaption(const QString& flavor)
{
    for (const BarCaption& c : kThetisBarCaptions) {
        if (flavor == QLatin1String(c.flavor)) { return QString::fromLatin1(c.caption); }
    }
    return flavor.toUpper();
}
// From Thetis MeterManager.cs:33385-33392 [v2.10.3.15] (tidyPower)
QString tidyPower(double power)
{
    const double remainder=power-std::floor(power);
    const int decimals=(remainder>=0.1 && power<=8.0) ? 1 : 0;
    return QString::number(power,'f',decimals);
}
}
BarPresetItem::BarPresetItem(QObject* parent) : MeterItem(parent) { configureAsCustom(-1,-30,12,QStringLiteral("Custom")); }
void BarPresetItem::configureDynamics() {
    if(isPowerFlavor()) { updatePowerScale(); }
    m_scaleCache=QImage(); m_staticDirty=true;
    // From Thetis MeterManager.cs:24340-24346,24662-24668 [v2.10.3.15]
    m_primary.configure(m_attack,m_release,m_interval,m_historyMs,m_ignoreMs);
    m_average.configure(m_attack,m_release,m_interval,(m_flavor=="Cfc" || m_flavor=="Agc" || m_flavor=="Adc")?m_interval:m_historyMs,m_ignoreMs);
    m_primary.reset(m_minimum); m_average.reset(m_minimum);
    if(adcMaxWithoutProvider(*this)) { setBindingUnavailable(bindingId(),adcMaxUnavailableText()); }
    else if(bindingUnavailableReason(-1)==adcMaxUnavailableText()) { MeterItem::setBindingUnavailable(-1,QString()); }
}
void BarPresetItem::resetColourSet() {
    m_scaleLow=Qt::white; m_scaleHigh=Qt::red; m_subColor=QColor(169,169,169);
    m_peakHoldColor=QColor(); m_peakValueColor=QColor(); m_segLowColor=QColor(); m_segHighColor=QColor();
    m_showMarker=true; m_showSub=true; m_showTitle=true;
}
void BarPresetItem::configureAsMic() {
    resetColourSet(); m_calibration.clear(); m_powerLimitW=0;
    // From Thetis MeterManager.cs:24327-24413 [v2.10.3.15]
    m_attack=.8; m_release=.1; m_middle=0; m_middlePosition=.665; m_redThreshold=0; m_historyMs=2000; m_marker=Qt::yellow; m_units="dB"; m_showHistory=true; m_peakHold=false; m_style="Line"; m_major={-20,-10,0,4,8,12}; m_minor={-25,-15,-5,2,6,10};
    m_flavor="Mic"; m_label="MIC"; setBindingId(MeterBinding::TxMicPeak); m_secondary=MeterBinding::TxMic;
    m_minimum=-30; m_maximum=12; m_calMinimum=-30; m_calMaximum=12; m_lowFill=Qt::white; m_historyColor=QColor(255,0,0,128); configureDynamics();
}
void BarPresetItem::configureAsAlc() {
    // From Thetis MeterManager.cs:24649-24734 [v2.10.3.15]
    configureAsMic(); m_flavor="Alc"; m_label="ALC"; setBindingId(MeterBinding::TxAlcPeak); m_secondary=MeterBinding::TxAlc;
    m_minimum=-30; m_maximum=12; m_historyColor=QColor(255,250,205,128); configureDynamics();
}
void BarPresetItem::configureAsCustom(int binding, double minimum, double maximum, const QString& label) {
    resetColourSet(); m_calibration.clear(); m_powerLimitW=0;
    m_flavor="Custom"; m_label=label; setBindingId(binding); m_secondary=-1;
    m_minimum=minimum; m_maximum=maximum; configureDynamics();
}
QStringList BarPresetItem::variants() { return {"Comp","Eq","Leveler","Cfc","CfcGain","LevelerGain","AlcGain","AlcGroup","Agc","AgcGain","Signal","SignalAvg","SignalMaxBin","Adc","AdcMax","PbSnr","Pwr","ReversePwr","Swr"}; }
bool BarPresetItem::configureVariant(const QString& flavor) {
    if(!variants().contains(flavor)) { return false; }
    configureAsMic(); m_flavor=flavor; m_label=variantCaption(flavor); m_secondary=-1;
    // From Thetis MeterManager.cs:24414-25090 [v2.10.3.15] — independent stage channels.
    if(flavor=="Comp") { setBindingId(MeterBinding::TxCompPeak); m_secondary=MeterBinding::TxComp; m_historyColor=QColor(255,218,185,128); }
    if(flavor=="Eq") { setBindingId(MeterBinding::TxEqPeak); m_secondary=MeterBinding::TxEq; m_historyColor=QColor(100,149,237,128); }
    if(flavor=="Leveler") { setBindingId(MeterBinding::TxLevelerPeak); m_secondary=MeterBinding::TxLeveler; m_historyColor=QColor(128,0,128,128); }
    if(flavor=="Cfc") { setBindingId(MeterBinding::TxCfcPeak); m_secondary=MeterBinding::TxCfc; m_historyColor=QColor(175,238,238,128); }
    if(flavor.endsWith("Gain")) {
        m_minimum=0; m_middle=20; m_middlePosition=.8; m_maximum=25; m_redThreshold=20; m_major={0,5,10,15,20,25}; m_minor={};
        if(flavor=="CfcGain") { setBindingId(MeterBinding::TxCfcGain); m_historyColor=QColor(175,238,238,128); }
        if(flavor=="LevelerGain") { setBindingId(MeterBinding::TxLevelerGain); m_historyColor=QColor(128,0,128,128); }
        if(flavor=="AlcGain") { setBindingId(MeterBinding::TxAlcGain); m_historyColor=QColor(255,250,205,128); }
    }
    if(flavor=="AlcGroup") { setBindingId(MeterBinding::TxAlcGroup); m_middle=0; m_middlePosition=.5; m_maximum=25; m_major={-30,-20,-10,0,5,10,15,20,25}; m_minor={}; m_historyColor=QColor(255,250,205,128); }
    // From Thetis MeterManager.cs:22846-23373 [v2.10.3.15] — each RX scale and recurrence.
    if(flavor.startsWith("Signal")) {
        setBindingId(flavor=="Signal" ? MeterBinding::SignalPeak : flavor=="SignalAvg" ? MeterBinding::SignalAvg : MeterBinding::SignalMaxBin);
        m_lowFill=QColor(95,158,160); m_minimum=-133; m_middle=-73; m_middlePosition=.5; m_maximum=-13; m_redThreshold=-73; m_release=.2; m_historyMs=4000; m_units="dBm";
        m_major={-133,-121,-109,-97,-85,-73,-53,-33,-13}; m_minor={};
    }
    if(flavor=="Agc" || flavor=="AgcGain") {
        setBindingId(flavor=="Agc" ? MeterBinding::AgcPeak : MeterBinding::AgcGain); m_secondary=flavor=="Agc" ? MeterBinding::AgcAvg : -1;
        m_minimum=flavor=="Agc" ? -125 : -50; m_middle=flavor=="Agc" ? 0 : 100; m_middlePosition=flavor=="Agc" ? .5 : .857; m_maximum=125; m_redThreshold=m_middle;
        m_lowFill=QColor(0,139,139); m_attack=.2; m_release=.05; m_historyMs=4000; m_major={}; for(double v=m_minimum;v<=125;v+=25) { m_major.append(v); } m_minor={}; m_historyColor=QColor(238,130,238,128);
    }
    if(flavor=="Adc" || flavor=="AdcMax") {
        setBindingId(flavor=="Adc" ? MeterBinding::AdcPeak : -1); m_secondary=flavor=="Adc" ? MeterBinding::AdcAvg : -1;
        m_minimum=flavor=="Adc" ? -120 : 0; m_middle=flavor=="Adc" ? -20 : 25000; m_middlePosition=.8333; m_maximum=flavor=="Adc" ? 0 : 32768; m_redThreshold=m_middle;
        m_units=flavor=="Adc" ? "dBFS" : ""; m_attack=.2; m_release=.05; m_historyMs=4000; m_marker=QColor(255,165,0); m_historyColor=QColor(100,149,237,128);
        m_major=flavor=="Adc" ? QList<double>{-120,-100,-80,-60,-40,-20,0} : QList<double>{0,5000,10000,15000,20000,25000,32768}; m_minor={};
    }
    // From Thetis MeterManager.cs:25185-25311 [v2.10.3.15] (AddPWRBar): PWR
    // (:25177) and Reverse PWR (:25181). Attack .8, decay .1, history 2000
    // shown, Yellow marker, Red/128 history and Line come from the mic row.
    if(flavor=="Pwr" || flavor=="ReversePwr") {
        setBindingId(flavor=="Pwr" ? MeterBinding::TxPower : MeterBinding::TxReversePower);
        // From Thetis MeterManager.cs:2299-2300,2360-2361 [v2.10.3.15] — reading name and unit.
        m_label=flavor=="Pwr" ? QStringLiteral("Power") : QStringLiteral("Reverse Power"); m_units=QStringLiteral("W");
        for(const auto& [value,position]:kPwrBarCalibration) { m_calibration.append(QPointF(value,position)); }
    }
    // From Thetis MeterManager.cs:25313-25375 [v2.10.3.15] (AddSWRBar)
    if(flavor=="Swr") {
        setBindingId(MeterBinding::TxSwr);
        // From Thetis MeterManager.cs:2304,2365 [v2.10.3.15] — reading name and unit.
        m_label=QStringLiteral("SWR"); m_units=QStringLiteral(":1");
        // From Thetis MeterManager.cs:25332 [v2.10.3.15]
        m_historyColor=QColor::fromRgba(BarPresetColours::kOrangeHistory);
        for(const auto& [value,position]:kSwrBarCalibration) { m_calibration.append(QPointF(value,position)); }
        m_minimum=kSwrBarCalibration.front().first; m_maximum=kSwrBarCalibration.back().first;
        m_redThreshold=kSwrBarCalibration[kSwrBarHighPointIndex].first;
        m_major=QList<double>(kSwrBarMajorTicks.begin(),kSwrBarMajorTicks.end()); m_minor=QList<double>(kSwrBarMinorTicks.begin(),kSwrBarMinorTicks.end());
    }
    if(flavor=="PbSnr") { m_lowFill=QColor(0,139,139); setBindingId(MeterBinding::PbSnr); m_minimum=0; m_middle=50; m_middlePosition=.8333; m_maximum=60; m_redThreshold=50; m_attack=.2; m_release=.05; m_historyMs=4000; m_showHistory=false; m_peakHold=true; m_style="Segments"; m_major={0,10,20,30,40,50,60}; m_minor={}; m_historyColor=QColor(238,130,238,128); }
    m_calMinimum=m_minimum; m_calMaximum=m_maximum; configureDynamics(); return true;
}
void BarPresetItem::applyNewItemDefaults() {
    MeterItem::applyNewItemDefaults();
    m_face=QStringLiteral("Container");
    for(const BarPresetThetisDefaults& d:kBarPresetThetisDefaults) {
        if(m_flavor!=QLatin1String(d.flavor)) { continue; }
        m_marker=QColor::fromRgba(d.markerColour); m_historyColor=QColor::fromRgba(d.historyColour);
        m_segLowColor=QColor::fromRgba(d.segLowColour); m_segHighColor=QColor::fromRgba(d.segHighColour);
        m_peakHoldColor=QColor::fromRgba(d.peakHoldColour); m_peakValueColor=QColor::fromRgba(d.peakValueColour);
        m_subColor=QColor::fromRgba(d.subColour); m_scaleLow=QColor::fromRgba(d.scaleLowColour); m_scaleHigh=QColor::fromRgba(d.scaleHighColour);
        m_background=QColor::fromRgba(d.backgroundColour);
        m_showHistory=d.showHistory; m_peakHold=d.peakHold; m_showMarker=d.showMarker; m_showSub=d.showSub; m_showTitle=d.showTitle;
        m_style=QString::fromLatin1(d.style);
    }
    if(m_flavor==QLatin1String("Custom")) {
        const CustomBarThetisDefaults& c=kCustomBarThetisDefaults;
        m_minimum=c.minimum; m_maximum=c.maximum; m_redThreshold=c.high; m_calMinimum=c.minimum; m_calMaximum=c.maximum;
        m_units=QString::fromLatin1(c.units); m_label=QString::fromLatin1(c.title);
    }
    configureDynamics();
}
// From Thetis MeterManager.cs:5313-5366 [v2.10.3.15]: OnEQChanged disables
// MeterType.EQ; OnLevelerChanged LEVELER and LEVELER_GAIN; OnCFCChanged CFC
// and CFC_GAIN; OnCompandChanged COMP.
TxStage BarPresetItem::txStage() const {
    if(m_flavor==QLatin1String("Eq")) { return TxStage::Eq; }
    if(m_flavor==QLatin1String("Leveler") || m_flavor==QLatin1String("LevelerGain")) { return TxStage::Leveler; }
    if(m_flavor==QLatin1String("Cfc") || m_flavor==QLatin1String("CfcGain")) { return TxStage::Cfc; }
    if(m_flavor==QLatin1String("Comp")) { return TxStage::Compander; }
    return TxStage::None;
}
// From Thetis MeterManager.cs:5313-5366 [v2.10.3.15]: each handler calls
// DisableMeterType(type, !newState).
bool txStageOff(TxStage stage, const TransmitModel& tx) {
    switch(stage) {
    case TxStage::Eq: return !tx.txEqEnabled();
    case TxStage::Leveler: return !tx.txLevelerOn();
    case TxStage::Cfc: return !tx.cfcEnabled();
    case TxStage::Compander: return !tx.cpdrOn();
    case TxStage::None: break;
    }
    return false;
}
void applyTxStageState(const QVector<MeterItem*>& items, const TransmitModel& tx) {
    for(MeterItem* item:items) {
        if(auto* bar=qobject_cast<BarPresetItem*>(item)) { bar->setStageDisabled(txStageOff(bar->txStage(),tx)); }
    }
}
bool BarPresetItem::isPowerFlavor() const { return m_flavor==QLatin1String("Pwr") || m_flavor==QLatin1String("ReversePwr"); }
double BarPresetItem::effectivePowerLimit() const {
    // From Thetis MeterManager.cs:7132-7139 [v2.10.3.15] — below 0.1 W the
    // limit recovers to the radio's rating.
    return m_powerLimitW>=kMinBarPowerLimitW ? m_powerLimitW : m_radioRatingW;
}
void BarPresetItem::updatePowerScale() {
    // Values in watts: the normalised table scaled by the limit, so the
    // high point stays at 100 % and the top at 120 %.
    const double scale=effectivePowerLimit()/100.0;
    m_minimum=kPwrBarCalibration.front().first*scale; m_maximum=kPwrBarCalibration.back().first*scale;
    m_redThreshold=kPwrBarCalibration[kPwrBarHighPointIndex].first*scale;
    m_calMinimum=m_minimum; m_calMaximum=m_maximum;
    m_major.clear(); for(double value:kPwrBarMajorTicks) { m_major.append(value*scale); }
    m_minor.clear(); for(double value:kPwrBarMinorTicks) { m_minor.append(value*scale); }
    m_scaleCache=QImage(); m_staticDirty=true;
}
void BarPresetItem::setPowerScale(int limitWatts, double topWatts) {
    MeterItem::setPowerScale(limitWatts,topWatts);
    if(limitWatts<=0 || m_radioRatingW==limitWatts) { return; }
    m_radioRatingW=limitWatts;
    if(isPowerFlavor() && m_powerLimitW<kMinBarPowerLimitW) { updatePowerScale(); }
}
QString BarPresetItem::typeIdForFlavor(const QString& flavor) {
    if(flavor=="Custom") { return "meter.customBar"; }
    if(flavor!="Mic" && flavor!="Alc" && !variants().contains(flavor)) { return {}; }
    QString name=flavor; name[0]=name[0].toLower(); return "meter."+name;
}
QString BarPresetItem::typeId() const { return typeIdForFlavor(m_flavor); }
QSet<int> BarPresetItem::readingBindings() const {
    QSet<int> result; if(bindingId()>=0) { result.insert(bindingId()); } if(m_secondary>=0) { result.insert(m_secondary); }
    // The provider-less ADC maximum bar keeps its reason channel, so the
    // meter veils it and its hover names the reason.
    if(adcMaxWithoutProvider(*this)) { result.insert(bindingId()); }
    return result;
}
void BarPresetItem::pushBindingValue(int binding, double value) {
    const bool available=bindingUnavailableReason(binding).isEmpty() && std::isfinite(value) && (hasMmioBinding() || (m_flavor=="Custom" ? (!isNoReadingBinding(binding) || !isNoMeterReading(value)) : !isNoMeterReading(value)));
    if(binding==bindingId()) { m_value=value; m_primary.push(value,available); }
    if(binding==m_secondary && !hasMmioBinding(1)) { m_average.push(value,available); }
}
void BarPresetItem::setSecondaryValue(int index, double value) {
    // Variable 2 is the average marker's reading.
    if(index==1) { m_average.push(value,std::isfinite(value)); }
}
void BarPresetItem::setBindingUnavailable(int binding, const QString& givenReason) {
    // A meter clearing availability cannot clear a reading no provider sends.
    const QString reason=(givenReason.isEmpty() && binding==bindingId() && adcMaxWithoutProvider(*this)) ? adcMaxUnavailableText() : givenReason;
    MeterItem::setBindingUnavailable(binding,reason);
    if(!reason.isEmpty()) { if(binding==bindingId()) { m_primary.push(0,false); } if(binding==m_secondary && !hasMmioBinding(1)) { m_average.push(0,false); } }
}
bool BarPresetItem::advanceMeter(qint64 time) { const bool primary=m_primary.advance(time); const bool average=m_average.advance(time); return primary || average; }
void BarPresetItem::resetForTxTransition(bool inTx) { Q_UNUSED(inTx); m_primary.reset(m_minimum); m_average.reset(m_minimum); }
void BarPresetItem::resetRxSource()
{
    if (hasMmioBinding()) { return; }
    if (bindingId() >= MeterBinding::SignalPeak && bindingId() <= MeterBinding::PbSnr) {
        m_primary.reset(m_minimum);
        m_value = kNoMeterReadingDbm;
    }
    if (m_secondary >= MeterBinding::SignalPeak && m_secondary <= MeterBinding::PbSnr && !hasMmioBinding(1)) {
        m_average.reset(m_minimum);
    }
}
double BarPresetItem::calibratedPosition(double value) const {
    // From Thetis MeterManager.cs:24351-24353,24673-24675 [v2.10.3.15]
    if(m_flavor!="Custom") {
        // From Thetis MeterManager.cs:41048-41055 [v2.10.3.15] — round before calibration.
        value=std::round(value*100)/100;
        if(m_aboveS9 && (bindingId()==MeterBinding::SignalPeak || bindingId()==MeterBinding::SignalAvg)) { value+=20; }
        // From Thetis MeterManager.cs:41053-41056 [v2.10.3.15] — NormaliseTo100W.
        else if(isPowerFlavor()) { value*=100.0/effectivePowerLimit(); }
        if(!m_calibration.isEmpty()) {
            // From Thetis MeterManager.cs:41075-41104 [v2.10.3.15] — interpolate
            // between the bracketing calibration points; outside the table the
            // end point holds.
            if(value<=m_calibration.front().x()) { return m_calibration.front().y(); }
            if(value>=m_calibration.back().x()) { return m_calibration.back().y(); }
            for(int i=1;i<m_calibration.size();++i) {
                const QPointF low=m_calibration[i-1], high=m_calibration[i];
                if(value<=high.x()) { return low.y()+(high.y()-low.y())*((value-low.x())/(high.x()-low.x())); }
            }
        }
        return std::clamp(value<=m_middle ? (value-m_calMinimum)/(m_middle-m_calMinimum)*m_middlePosition : m_middlePosition+(value-m_middle)/(m_calMaximum-m_middle)*(.99-m_middlePosition),0.0,.99);
    }
    return std::clamp((value-m_minimum)/(m_maximum-m_minimum),0.0,.99);
}
bool BarPresetItem::participatesIn(Layer layer) const { return layer==Layer::Background || layer==Layer::OverlayDynamic; }
void BarPresetItem::paint(QPainter& painter,int width,int height) { paintForLayer(painter,width,height,Layer::Background); paintForLayer(painter,width,height,Layer::OverlayDynamic); }
void BarPresetItem::paintForLayer(QPainter& p,int width,int height,Layer layer) {
    PresetGeometry g(pixelRect(width,height));
    const bool instrument=resolvedFace()==QLatin1String("Instrument");
    if(instrument) { g.baseline=g.top+12*g.scale; g.bottom=g.baseline+3*g.scale; }
    const auto pos=[&](double value) { return g.left+g.width*calibratedPosition(value); };
    p.save(); p.setClipRect(g.face); p.setRenderHint(QPainter::Antialiasing,false);
    QFont font=WorkspacePreview::readableFont(p.font(), p.device()); font.setPixelSize(WorkspacePreview::readableTextPixelSize(qMax(1,qRound(13*g.scale)))); p.setFont(font);
    // Workspace preview: the default backdrop takes the container's
    // background; a backdrop the user set is drawn as it is.
    const QColor backdrop=ItemColourLook::effective("BarPreset.backdropColor",m_background,this);
    if(layer==Layer::Background) {
        p.fillRect(g.face,backdrop); p.setPen(ItemColourLook::effective("BarPreset.titleColor",m_title,this));
        const double start=m_showValue?.32:0,end=m_showPeakValue?.68:1;
        // From Thetis MeterManager.cs:28312 [v2.10.3.15] — scaleItem.ShowType.
        if(m_showTitle) { drawObjectTextElided(p,QRectF(g.left+g.width*start,g.face.top()+2*g.scale,g.width*(end-start),22*g.scale),m_label,16*g.scale); }
    } else if(layer==Layer::OverlayDynamic) {
        if(instrument) {
            const QRectF track(g.left,g.top,g.width*.99,12*g.scale);
            const QColor low=ItemColourLook::effective("BarPreset.lowColor",m_scaleLow,this);
            p.save(); p.setRenderHint(QPainter::Antialiasing);
            InstrumentBarDrawing::track(p,track,ItemColourLook::effective("BarPreset.backdropColor",m_background,this).lighter(160),
                QRectF(g.left,g.top,qMax(0.0,pos(m_redThreshold)-g.left),track.height()),QColor(low.red(),low.green(),low.blue(),65));
            p.restore();
        }
        // From Thetis MeterManager.cs:37424-37674 [v2.10.3.15]
        // History precedes the secondary marker; PostDrawItem redraws primary last.
        if(m_showHistory && m_primary.hasReading()) { p.fillRect(QRectF(pos(m_primary.minHistory()),g.top,pos(m_primary.maxHistory())-pos(m_primary.minHistory()),g.baseline-g.top),ItemColourLook::effective("BarPreset.historyColor",m_historyColor,this)); }
        const auto marker=[&](double value,QColor color,int thickness) { InstrumentBarDrawing::marker(p,QPointF(pos(value),g.top),QPointF(pos(value),g.bottom),color,thickness); };
        // From Thetis MeterManager.cs:28288-28289 [v2.10.3.15] — the sub bar's
        // MarkerColour and ShowMarker.
        //igs.SubMarkerColour = bi.SubMarkerColour; [original inline comment from MeterManager.cs:28290]
        if(m_showSub && m_average.hasReading()) { marker(m_average.value(),ItemColourLook::effective("BarPreset.subColor",m_subColor,this),3); }
        if(m_primary.hasReading() && m_style!="Line") {
            // From Thetis MeterManager.cs:37458-37591 [v2.10.3.15]
            const double end=pos(m_primary.value());
            const double transition=pos(m_redThreshold);
            // From Thetis MeterManager.cs:28275-28276 [v2.10.3.15] — bi.Colour, bi.ColourHigh.
            // The unset low colour draws the flavour's fill, the unset high colour red:
            // both follow the workspace look as the low and high colours' defaults.
            const QColor low=m_segLowColor.isValid() ? ItemColourLook::effective("BarPreset.segLowColor",m_segLowColor,this) : m_flavor=="Custom" ? ItemColourLook::effective("BarPreset.barColor",m_marker,this) : ItemColourLook::effective("BarPreset.segLowColor",m_lowFill,this);
            const QColor highFill=ItemColourLook::effective("BarPreset.segHighColor",m_segHighColor.isValid() ? m_segHighColor : QColor(Qt::red),this);
            const auto fill=[&](double start,double stop) {
                const auto part=[&](double left,double right,const QColor& color) {
                    if(right<=left) { return; }
                    if(instrument) { InstrumentBarDrawing::fill(p,QRectF(left,g.top+4*g.scale,right-left,4*g.scale),color); }
                    else { p.fillRect(QRectF(left,g.top,right-left,g.baseline-g.top),color); }
                };
                if(start<transition) { part(start,qMin(stop,transition),low); }
                if(stop>transition) { part(qMax(start,transition),stop,highFill); }
            };
            if(m_style=="Solid") { fill(g.left,end); }
            else {
                int segmentBlockSize=int(g.width*.02);
                if(segmentBlockSize<7) { segmentBlockSize=7; } // minimum 7 pixels
                const int segmentGapSize=int(segmentBlockSize*.2);
                if(segmentBlockSize<2) { segmentBlockSize=2; } // minimum 2 pixels
                const int segmentStep=segmentBlockSize+segmentGapSize; // step, to include block + gap
                for(double x=g.left;x<end;x+=segmentStep) { fill(x,qMin(x+segmentBlockSize,end)); }
            }
        }
        // The static scale is cached separately from moving bars on both backends.
        const qreal dpr=p.device()->devicePixelRatioF();
        const QSize scaleSize(qRound(g.face.width()*dpr),qRound(g.face.height()*dpr));
        if(m_scaleCache.size()!=scaleSize || m_scaleCache.devicePixelRatio()!=dpr || m_scaleRect!=pixelRect(width,height) || m_scaleFont!=font) {
            m_scaleCache=QImage(scaleSize,QImage::Format_ARGB32_Premultiplied); m_scaleCache.setDevicePixelRatio(dpr); m_scaleCache.fill(Qt::transparent);
            m_scaleRect=pixelRect(width,height); m_scaleFont=font; QPainter scale(&m_scaleCache); scale.setFont(font); scale.translate(-g.face.topLeft());
            // From Thetis MeterManager.cs:33393-33871,33872-33958 [v2.10.3.15]
            // From Thetis MeterManager.cs:28310-28315 [v2.10.3.15] — scale LowColour/HighColour
            // and FontColourLow/FontColourHigh.
            const double high=m_redThreshold;
            const QColor scaleLow=ItemColourLook::effective("BarPreset.lowColor",m_scaleLow,this), scaleHigh=ItemColourLook::effective("BarPreset.highColor",m_scaleHigh,this);
            scale.setPen(QPen(scaleLow,2)); scale.drawLine(QPointF(g.left,g.baseline),QPointF(pos(high),g.baseline));
            scale.setPen(QPen(scaleHigh,2)); scale.drawLine(QPointF(pos(high),g.baseline),QPointF(g.left+g.width*.99,g.baseline));
            const QList<double> minor=m_flavor=="Custom" ? QList<double>{} : m_minor;
            const QList<double> major=m_flavor=="Custom" ? QList<double>{m_minimum,(m_minimum+m_maximum)/2,m_maximum} : m_major;
            for(double value:minor) { scale.setPen(QPen(value>high ? scaleHigh : scaleLow,2)); scale.drawLine(QPointF(pos(value),g.baseline+(instrument?3:0)*g.scale),QPointF(pos(value),g.baseline+(instrument?5:-6)*g.scale)); }
            // Range-label font: the operator's saved size, or the automatic
            // fit. The 11 px workspace floor is kept when it fits the label
            // box; on short bars the label shrinks to the box instead of
            // being clipped at the bottom.
            const auto tickFont=[&](bool instrumentFace) {
                QFont f=font;
                if(m_scaleFontPx>0) { f.setPixelSize(m_scaleFontPx); return f; }
                const int requested=qMax(1,qRound((instrumentFace?11.0:13.0)*g.scale));
                f.setPixelSize(WorkspacePreview::readableTextPixelSize(requested));
                const QFontMetricsF fm(f,scale.device());
                if(fm.height()>18*g.scale) { f.setPixelSize(qMax(4,requested)); }
                return f;
            };
            const auto drawTick=[&](const QRectF& box,const QString& label,int align,bool instrumentFace) {
                const QFont f=tickFont(instrumentFace);
                const QFontMetricsF fm(f,scale.device());
                QRectF r=box;
                r.setHeight(qMax(r.height(),fm.height()));
                r.moveBottom(box.bottom());
                scale.setFont(f);
                scale.drawText(r,align,label);
            };
            double previousLabelRight=g.left-4;
            for(double value:major) {
                scale.setPen(QPen(value>high ? scaleHigh : scaleLow,2)); scale.drawLine(QPointF(pos(value),g.baseline+(instrument?3:0)*g.scale),QPointF(pos(value),g.baseline+(instrument?7:-12)*g.scale));
                const double x=pos(value);
                const int index=major.indexOf(value);
                const double before=index==0?g.left:pos(major[index-1]);
                const double after=index+1==major.size()?g.left+g.width:pos(major[index+1]);
                const double labelWidth=qMin(44*g.scale,qMax(0.0,qMin(index==0?after-x:2*(x-before),index+1==major.size()?x-before:2*(after-x))*.48));
                QRectF text(x-labelWidth/2,g.baseline+(instrument?8:-32)*g.scale,labelWidth,18*g.scale);
                if(text.left()<g.left) { text.moveLeft(g.left); }
                if(text.right()>g.left+g.width) { text.moveRight(g.left+g.width); }
                // From Thetis MeterManager.cs:33528-33535 [v2.10.3.15] — power labels in
                // mW below 1 W, the top one with "+".
                const double milli=effectivePowerLimit()<=1.0 ? 1000.0 : 1.0;
                const QString label=isPowerFlavor() ? tidyPower(value*milli)+(index+1==major.size() ? QStringLiteral("+") : QString()) : QString::number(value,'g',4);
                if(instrument || m_flavor==QLatin1String("SignalAvg")) {
                    const QFont tick=tickFont(true);
                    const QFontMetricsF metrics(tick,scale.device());
                    const double textWidth=metrics.horizontalAdvance(label)+1;
                    // Keep complete endpoint captions and omit intermediate
                    // captions that collide at the current readable font size.
                    const QString lastLabel=isPowerFlavor() ? tidyPower(major.back()*milli)+QStringLiteral("+") : QString::number(major.back(),'g',4);
                    const double lastLeft=g.left+g.width-metrics.horizontalAdvance(lastLabel)-1;
                    text=QRectF(x-textWidth/2,text.top(),textWidth,text.height());
                    if(text.left()<g.left) { text.moveLeft(g.left); }
                    if(text.right()>g.left+g.width) { text.moveRight(g.left+g.width); }
                    if(text.width()>g.width || text.left()<previousLabelRight+4 || (index>0 && index+1<major.size() && text.right()>lastLeft-4)) { continue; }
                    drawTick(text,label,Qt::AlignCenter,true);
                    previousLabelRight=text.right();
                } else { drawTick(text,label,value==m_maximum ? Qt::AlignRight|Qt::AlignVCenter : Qt::AlignCenter,false); }
            }
        }
        p.drawImage(g.face.topLeft(),m_scaleCache);
        // From Thetis MeterManager.cs:28272-28274 [v2.10.3.15] — ShowMarker, PeakHold, PeakHoldMarkerColour.
        if(m_peakHold && m_primary.hasReading()) { marker(m_primary.maxHistory(),ItemColourLook::effective("BarPreset.peakHoldColor",m_peakHoldColor.isValid() ? m_peakHoldColor : QColor(Qt::red),this),3); }
        if(m_showMarker && m_primary.hasReading()) { marker(m_primary.value(),ItemColourLook::effective("BarPreset.barColor",m_marker,this),3); }
        p.setFont(font);
        const auto formatted=[&](double value) { if(m_flavor.startsWith("Signal")) { return CompositePresetItem::formatSignalReading(value,m_unitMode,m_aboveS9,m_showDecimal); } if(m_flavor=="PbSnr" && m_unitMode==MeterUnit::S) { return QStringLiteral("S%1").arg(value/6,0,'f',1); } return QString::number(value,'f',1)+(m_units.isEmpty()?QString():m_units.startsWith(QLatin1Char(':'))?m_units:QStringLiteral(" ")+m_units); };
        p.setPen(ItemColourLook::effective("BarPreset.barColor",m_marker,this));
        if(m_showValue) {
            const QRectF box(g.left,g.face.top()+2*g.scale,g.width*.32-2*g.scale,22*g.scale);
            const QString text=m_primary.hasReading()?formatted(m_primary.value()):QStringLiteral("--");
            if(instrument) { drawObjectTextElided(p,box,text,16*g.scale,Qt::AlignLeft|Qt::AlignVCenter); }
            else { drawObjectText(p,box,text,16*g.scale,Qt::AlignLeft|Qt::AlignVCenter); }
        }
        // From Thetis MeterManager.cs:28278 [v2.10.3.15] — PeakValueColour.
        p.setPen(ItemColourLook::effective("BarPreset.peakValueColor",m_peakValueColor.isValid() ? m_peakValueColor : QColor(Qt::red),this));
        if(m_showPeakValue) {
            const QRectF box(g.left+g.width*.68+2*g.scale,g.face.top()+2*g.scale,g.width*.32-2*g.scale,22*g.scale);
            const QString text=m_primary.hasReading()?formatted(m_primary.maxHistory()):QStringLiteral("--");
            if(instrument) { drawObjectTextElided(p,box,text,16*g.scale,Qt::AlignRight|Qt::AlignVCenter); }
            else { drawObjectText(p,box,text,16*g.scale,Qt::AlignRight|Qt::AlignVCenter); }
        }
    }
    p.restore();
}
QJsonObject BarPresetItem::configuration() const {
    QJsonObject c=m_unknown;
    c["face"]=m_face;
    c["kind"]="BarPreset"; c["flavor"]=m_flavor; c["label"]=m_label;
    c["x"]=x(); c["y"]=y(); c["w"]=itemWidth(); c["h"]=itemHeight();
    c["bindingId"]=bindingId(); c["secondaryBindingId"]=m_secondary;
    c["minValue"]=m_minimum; c["maxValue"]=m_maximum; c["redThreshold"]=m_redThreshold;
    c["barColor"]=m_marker.name(QColor::HexArgb); c["backdropColor"]=m_background.name(QColor::HexArgb);
    c["titleColor"]=m_title.name(QColor::HexArgb); c["historyColor"]=m_historyColor.name(QColor::HexArgb);
    c["showHistory"]=m_showHistory; c["peakHold"]=m_peakHold; c["showValue"]=m_showValue; c["showPeakValue"]=m_showPeakValue;
    c["style"]=m_style; c["units"]=m_units; c["updateIntervalMs"]=m_interval; c["historyMs"]=m_historyMs; c["ignoreHistoryMs"]=m_ignoreMs; c["rowHeight"]=m_rowHeight; c["attack"]=m_attack; c["decay"]=m_release; c["aboveS9Frequency"]=m_aboveS9;
    // An optional colour saves blank when it keeps today's colour.
    const auto optional=[](const QColor& color) { return color.isValid() ? color.name(QColor::HexArgb) : QString(); };
    c["lowColor"]=m_scaleLow.name(QColor::HexArgb); c["highColor"]=m_scaleHigh.name(QColor::HexArgb); c["subColor"]=m_subColor.name(QColor::HexArgb);
    c["peakHoldColor"]=optional(m_peakHoldColor); c["peakValueColor"]=optional(m_peakValueColor); c["segLowColor"]=optional(m_segLowColor); c["segHighColor"]=optional(m_segHighColor);
    c["showMarker"]=m_showMarker; c["showSub"]=m_showSub; c["showTitle"]=m_showTitle;
    // Only the power bars carry a power limit; other records stay as they were.
    if(isPowerFlavor()) { c["powerLimitW"]=m_powerLimitW; } else { c.remove(QStringLiteral("powerLimitW")); }
    // Range-label text size: absent means automatic (fit to the bar).
    if(m_scaleFontPx>0) { c["scaleFontPx"]=m_scaleFontPx; } else { c.remove(QStringLiteral("scaleFontPx")); }
    return c;
}
void BarPresetItem::setScaleLabelFontPixels(int pixels) {
    pixels=qBound(0,pixels,40);
    if(m_scaleFontPx==pixels) { return; }
    m_scaleFontPx=pixels; m_scaleCache={}; m_staticDirty=true;
}
bool BarPresetItem::setContainerFace(const QString& face) {
    const QString previous=resolvedFace();
    m_containerFace=face==QLatin1String("Instrument") ? QStringLiteral("Instrument") : QStringLiteral("Classic");
    if(previous==resolvedFace()) { return false; }
    m_scaleCache={}; m_staticDirty=true; return true;
}
bool BarPresetItem::applyConfiguration(const QJsonObject& c) {
    QJsonObject merged=configuration(); for(auto it=c.begin();it!=c.end();++it) { merged[it.key()]=it.value(); }
    // A presentation-only edit must not reconfigure/reset either recurrence.
    const QJsonValue face=merged.value("face");
    if(!face.isString() || (face.toString()!="Classic" && face.toString()!="Instrument" && face.toString()!="Container")) { return false; }
    QJsonObject current=configuration(), next=merged;
    current.remove("face"); next.remove("face");
    if(current==next) {
        if(m_face!=face.toString()) { m_face=face.toString(); m_scaleCache={}; m_staticDirty=true; }
        return true;
    }
    return deserialize(QString::fromUtf8(QJsonDocument(merged).toJson(QJsonDocument::Compact)));
}
QString BarPresetItem::serialize() const { return QString::fromUtf8(QJsonDocument(configuration()).toJson(QJsonDocument::Compact)); }
bool BarPresetItem::deserialize(const QString& data) {
    const QJsonDocument document=QJsonDocument::fromJson(data.toUtf8()); if(!document.isObject()) { return false; }
    const QJsonObject c=document.object(); if(c.value("kind")!="BarPreset") { return false; }
    const QString face=c.value("face").toString("Classic");
    if((c.contains("face") && !c["face"].isString()) || (face!="Classic" && face!="Instrument" && face!="Container")) { return false; }
    const QString flavor=c.value("flavor").toString(); if(flavor!="Mic" && flavor!="Alc" && flavor!="Custom" && !variants().contains(flavor)) { return false; }
    for(const QString& key:{QStringLiteral("x"),QStringLiteral("y"),QStringLiteral("w"),QStringLiteral("h"),QStringLiteral("minValue"),QStringLiteral("maxValue"),QStringLiteral("bindingId")}) { if(!c.value(key).isDouble() || !std::isfinite(c.value(key).toDouble())) { return false; } }
    if(c["maxValue"].toDouble()<=c["minValue"].toDouble()) { return false; }
    // Validate the full effective record before touching this live QObject.
    for(const QString& key:{QStringLiteral("bindingId"),QStringLiteral("secondaryBindingId"),QStringLiteral("updateIntervalMs"),QStringLiteral("historyMs"),QStringLiteral("ignoreHistoryMs"),QStringLiteral("rowHeight")}) {
        if(c.contains(key)) { const double v=c.value(key).toDouble(-1.5); if(!c.value(key).isDouble() || !std::isfinite(v) || v!=std::floor(v) || v<-1 || v>std::numeric_limits<int>::max()) { return false; } }
    }
    if(c["w"].toDouble()<=0 || c["h"].toDouble()<=0) { return false; }
    for(const QString& key:{QStringLiteral("x"),QStringLiteral("y"),QStringLiteral("w"),QStringLiteral("h")}) { if(qAbs(c[key].toDouble())>std::numeric_limits<float>::max()) { return false; } }
    for(const QString& key:{QStringLiteral("showHistory"),QStringLiteral("peakHold"),QStringLiteral("showValue"),QStringLiteral("showPeakValue"),QStringLiteral("showMarker"),QStringLiteral("showSub"),QStringLiteral("showTitle")}) { if(c.contains(key) && !c[key].isBool()) { return false; } }
    for(const QString& key:{QStringLiteral("label"),QStringLiteral("style"),QStringLiteral("units")}) { if(c.contains(key) && !c[key].isString()) { return false; } }
    for(const QString& key:{QStringLiteral("barColor"),QStringLiteral("backdropColor"),QStringLiteral("titleColor"),QStringLiteral("historyColor"),QStringLiteral("lowColor"),QStringLiteral("highColor"),QStringLiteral("subColor")}) { if(c.contains(key) && (!c[key].isString() || !QColor(c[key].toString()).isValid())) { return false; } }
    // Blank is valid for an optional colour: it keeps today's colour.
    for(const QString& key:{QStringLiteral("peakHoldColor"),QStringLiteral("peakValueColor"),QStringLiteral("segLowColor"),QStringLiteral("segHighColor")}) { if(c.contains(key) && (!c[key].isString() || (!c[key].toString().isEmpty() && !QColor(c[key].toString()).isValid()))) { return false; } }
    if(c.contains("powerLimitW")) {
        // 0 follows the radio's rating; otherwise the Setup range.
        const double limit=c["powerLimitW"].toDouble(-1);
        if(!c["powerLimitW"].isDouble() || !std::isfinite(limit) || (limit!=0.0 && (limit<kMinBarPowerLimitW || limit>kMaxBarPowerLimitW))) { return false; }
    }
    if(c.contains("redThreshold") && (!c["redThreshold"].isDouble() || !std::isfinite(c["redThreshold"].toDouble()))) { return false; }
    for(const QString& key:{QStringLiteral("attack"),QStringLiteral("decay")}) { if(c.contains(key) && (!c[key].isDouble() || !std::isfinite(c[key].toDouble()) || c[key].toDouble()<0 || c[key].toDouble()>1)) { return false; } }
    const QString style=c.value("style").toString("Line"); if(style!="Line" && style!="Solid" && style!="Segments") { return false; }
    const int interval=c.value("updateIntervalMs").toInt(100);
    if(interval<1 || c.value("historyMs").toInt(2000)<interval || c.value("ignoreHistoryMs").toInt(2000)<0 || c.value("rowHeight").toInt(72)<72) { return false; }
    if(c.contains("scaleFontPx")) {
        const double v=c["scaleFontPx"].toDouble(-1);
        if(!c["scaleFontPx"].isDouble() || v!=std::floor(v) || v<0 || v>40) { return false; }
    }
    if(flavor=="Mic") { configureAsMic(); } else if(flavor=="Alc") { configureAsAlc(); } else if(flavor=="Custom") { configureAsCustom(c["bindingId"].toInt(),c["minValue"].toDouble(),c["maxValue"].toDouble(),c["label"].toString()); } else { configureVariant(flavor); }
    m_face=face;
    m_unknown=c; setRect(c["x"].toDouble(),c["y"].toDouble(),c["w"].toDouble(),c["h"].toDouble());
    m_scaleFontPx=c.value("scaleFontPx").toInt(0);
    setBindingId(c["bindingId"].toInt()); m_secondary=c.value("secondaryBindingId").toInt(m_secondary);
    m_label=c.value("label").toString(m_label); m_minimum=c["minValue"].toDouble(); m_maximum=c["maxValue"].toDouble();
    m_redThreshold=c.value("redThreshold").toDouble(m_redThreshold);
    const auto color=[&](const char* key,QColor& value) { if(c.contains(key)) { QColor parsed(c.value(key).toString()); if(!parsed.isValid()) { return false; } value=parsed; } return true; };
    if(!color("barColor",m_marker)||!color("backdropColor",m_background)||!color("titleColor",m_title)||!color("historyColor",m_historyColor)) { return false; }
    if(!color("lowColor",m_scaleLow)||!color("highColor",m_scaleHigh)||!color("subColor",m_subColor)) { return false; }
    const std::pair<const char*,QColor*> optionals[]{{"peakHoldColor",&m_peakHoldColor},{"peakValueColor",&m_peakValueColor},{"segLowColor",&m_segLowColor},{"segHighColor",&m_segHighColor}};
    for(const auto& [key,value]:optionals) {
        if(c.contains(key)) { const QString text=c.value(key).toString(); *value=text.isEmpty() ? QColor() : QColor(text); }
    }
    m_showMarker=c.value("showMarker").toBool(m_showMarker); m_showSub=c.value("showSub").toBool(m_showSub); m_showTitle=c.value("showTitle").toBool(m_showTitle);
    m_showHistory=c.value("showHistory").toBool(m_showHistory); m_peakHold=c.value("peakHold").toBool(m_peakHold); m_showValue=c.value("showValue").toBool(m_showValue); m_showPeakValue=c.value("showPeakValue").toBool(m_showPeakValue);
    m_style=c.value("style").toString(m_style); if(m_style!="Line" && m_style!="Solid" && m_style!="Segments") { return false; }
    m_units=c.value("units").toString(m_units); m_interval=c.value("updateIntervalMs").toInt(m_interval); m_historyMs=c.value("historyMs").toInt(m_historyMs); m_ignoreMs=c.value("ignoreHistoryMs").toInt(m_ignoreMs); m_rowHeight=c.value("rowHeight").toInt(m_rowHeight);
    if(m_interval<1 || m_historyMs<m_interval || m_ignoreMs<0 || m_rowHeight<72) { return false; }
    if(isPowerFlavor()) { m_powerLimitW=c.value("powerLimitW").toDouble(0.0); }
    m_attack=c.value("attack").toDouble(m_attack); m_release=c.value("decay").toDouble(m_release); m_aboveS9=c.value("aboveS9Frequency").toBool(false);
    configureDynamics(); return true;
}
}
