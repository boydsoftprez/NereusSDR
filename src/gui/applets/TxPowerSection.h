#pragma once

// =================================================================
// src/gui/applets/TxPowerSection.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/console.cs - original licence from Thetis
//   source is included below.
//
// Extracted from src/gui/applets/TxApplet.h: the forward-power and SWR
// gauges, the RF Power slider row and the Tune Power slider row.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-10-25 - The row's parts (SectionParts), which a container copy
//                 hides and orders from its entry config. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-20 - A copy of this row in a container is told the outer
//                 margins the applet's column gives the row (outerMargins);
//                 the applet's own row is told none.
//                 Brian Sutton, AI-assisted via OpenCode.
//   2026-10-19 - Extracted from TxApplet.{h,cpp} as part of splitting the
//                 TX applet into per-concern section objects. Behaviour,
//                 appearance, object names and tooltips are unchanged.
//                 Brian Sutton, AI-assisted via OpenAI Codex.
// =================================================================

//=================================================================
// console.cs
//=================================================================
// Thetis is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2009  FlexRadio Systems
// Copyright (C) 2010-2020  Doug Wigley
// Credit is given to Sizenko Alexander of Style-7 (http://www.styleseven.com/) for the Digital-7 font.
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
// You may contact us via email at: sales@flex-radio.com.
// Paper mail may be sent to:
//    FlexRadio Systems
//    8900 Marybank Dr.
//    Austin, TX 78750
//    USA
//
//=================================================================
// Modifications to support the Behringer Midi controllers
// by Chris Codella, W2PA, May 2017.  Indicated by //-W2PA comment lines.
// Modifications for using the new database import function.  W2PA, 29 May 2017
// Support QSK, possible with Protocol-2 firmware v1.7 (Orion-MkI and Orion-MkII), and later.  W2PA, 5 April 2019
// Modfied heavily - Copyright (C) 2019-2026 Richard Samphire (MW0LGE)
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

// Migrated to VS2026 - 18/12/25 MW0LGE v2.10.3.12

// =================================================================
// Source attribution (AetherSDR — GPLv3):
//
//   Copyright (C) 2024-2026  Jeremy (KK7GWY) / AetherSDR contributors
//       — per https://github.com/ten9876/AetherSDR (GPLv3; see LICENSE
//       and About dialog for the live contributor list)
//
//   Layout pattern from AetherSDR `src/gui/TxApplet.{h,cpp}`.
//   AetherSDR is licensed under the GNU General Public License v3.
//   NereusSDR is also GPLv3. Attribution follows GPLv3 §5 requirements.

#include <QMargins>
#include <QString>
#include <QWidget>

#include "SectionParts.h"

#include "core/HpsdrModel.h"

class QLabel;
class QSlider;

namespace NereusSDR {

class BarInstrument;
class MainPowerMeter;

// The power rows of the TX applet, as their own object: the forward-power
// and SWR gauges, the RF Power slider row and the Tune Power slider row.
//
// Extracted from TxApplet; the object names, the tooltips, the styles, the
// per-SKU slider ranges and the row spacing are unchanged, so the panel
// looks the same and the tests that find these widgets by name still find
// them.
//
// The section owns its widgets, the smoothed forward-power reading and the
// SKU the sliders were last rescaled for. The applet keeps the wiring to
// the model and to the radio.
class TxPowerSection : public QWidget
{
    Q_OBJECT
public:
    // rowSpacing is the gap the applet's own column puts between rows, so the
    // rows inside this section keep the same gap they had there. meter is the
    // model's power meter, needed to scale the forward-power gauge the way
    // the applet scaled it when the row was built.
    TxPowerSection(QWidget* parent, int rowSpacing, const MainPowerMeter* meter,
                   const QMargins& outerMargins);

    BarInstrument* fwdPowerGauge() const { return m_fwdPowerGauge; }
    BarInstrument* swrGauge() const { return m_swrGauge; }
    QSlider* rfPowerSlider() const { return m_rfPowerSlider; }
    QLabel*  rfPowerLabel() const { return m_rfPowerValue; }
    QSlider* tunePowerSlider() const { return m_tunePwrSlider; }
    QLabel*  tunePowerLabel() const { return m_tunePwrValue; }

    // Per-SKU scale for the forward-power gauge. The meter is the model's
    // power meter, or null when the model is not up yet.
    void rescaleFwdGaugeForModel(HPSDRModel model, const MainPowerMeter* meter);

    // The live gauges: the forward power (smoothed unless an amplifier is
    // in use) and the SWR.
    void refreshPowerReadouts(const MainPowerMeter* meter, bool transmitting,
                           HPSDRModel hardwareModel);

    // Per-SKU slider ranges, steps and tooltips (Issue #175 Task 7).
    void rescalePowerSlidersForModel(HPSDRModel model);
    void updatePowerSliderLabels();

    // PA-gain "Use Max" watts for the transmit band. When > 0 the two
    // sliders work in watts (0..watts) and the labels read "nW", with the
    // range's top value shown at the right of each row. 0 keeps the relative
    // per-SKU drive scale.
    void setPaMaxWatts(int watts);
    int  paMaxWatts() const { return m_paMaxWatts; }
    int  sliderToPercent(int sliderValue) const;
    int  percentToSlider(int percent) const;
    /// The RF Power row's current setting in watts, exactly as the row shows
    /// it, including the slider's limit. 0 when the band is on the relative
    /// drive scale, where the row has no wattage to report.
    double rfPowerDisplayWatts() const;
    /// The row's setting as a 0..1 fraction of the slider's top value, after
    /// the limit. A wattage target can be derived from this with any band
    /// reference, so percent and dB rows work as well as watt rows.
    double rfPowerDriveFraction() const;
    /// The row's setting exactly as it reads, with unit: "5W", "50%", "-9 dB".
    QString rfPowerDisplayText() const;
    QLabel* rfPowerMaxLabel() const { return m_rfPowerMax; }
    QLabel* tunePowerMaxLabel() const { return m_tunePwrMax; }

    // Thetis PrettyTrackBar limits (Setup parity): right-drag inside each
    // trackbar sets its red limit bar. The values are percentages of the
    // slider's range, so they survive the Use Max watt rescale. RF and Tune
    // are independent, and each is stored per band by the model.
    void setPowerLimitsPercent(int rfPercent, int tunePercent);
    void setRfLimitPercent(int percent);
    void setTuneLimitPercent(int percent);
    // The two-tone test bypasses the PWR limit around its fixed drive source
    // (Thetis PWRSliderLimitEnabled). Hide the RF bar while it does.
    void setPowerLimitEnabled(bool enabled);

signals:
    /// A right-drag moved one trackbar's limit (already converted to a
    /// percentage of the slider's range).
    void rfPowerLimitChanged(int percent);
    void tunePowerLimitChanged(int percent);

public:

    // The smoothed forward-power reading, so the applet can carry it across
    // a model swap without a jump.
    double smoothedForwardPowerW() const { return m_fwdPowerSmoothedW; }
    void setSmoothedForwardPowerW(double watts) { m_fwdPowerSmoothedW = watts; }

    // The row's parts, which a container copy hides and orders
    // (SectionParts::apply).  The applet's own row never applies a config.
    SectionParts& parts() { return m_parts; }
    const SectionParts& parts() const { return m_parts; }

private:
    void buildUI(int rowSpacing, const MainPowerMeter* meter);
    // The limit callout text in this row's units: watts under Use Max,
    // otherwise the SKU's shown drive value (HL2 dB, others integer).
    QString limitText(int sliderValue, bool tune) const;
    // The margins this section gives itself.  The applet's own rows
    // give none, because the applet's column already has them; a copy
    // in a container has no column of its own, so it gives itself the
    // margins the column would have given it.
    QMargins m_outerMargins;
    SectionParts m_parts{this};

    BarInstrument* m_fwdPowerGauge = nullptr;
    BarInstrument* m_swrGauge = nullptr;
    QSlider* m_rfPowerSlider = nullptr;
    QLabel*  m_rfPowerValue = nullptr;
    QLabel*  m_rfPowerMax = nullptr;
    QSlider* m_tunePwrSlider = nullptr;
    QLabel*  m_tunePwrValue = nullptr;
    QLabel*  m_tunePwrMax = nullptr;

    // 0 = the per-SKU relative drive scale; >0 = PA "Use Max" watts.
    int m_paMaxWatts = 0;

    // True while a limit drag is showing "Lim 84W" in the reading cell, so a
    // drive update cannot overwrite the callout mid-drag.
    bool m_rfLimitLabelActive = false;
    bool m_tuneLimitLabelActive = false;

    double m_fwdPowerSmoothedW = 0.0;
    HPSDRModel m_powerSliderModel = HPSDRModel::FIRST;
};

} // namespace NereusSDR
