// SPDX-License-Identifier: GPL-3.0-or-later
// Modification history (NereusSDR):
//   2026-12-31 - The mode walk takes the digital voice modes from the pickers'
//                table, with NORA V2, PACE V1 and MONDRIAN. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-26 - transmitPressTurnsOff, endCalibration and transmitActionOf. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - The peak filter's type, width and gain keys say why on an
//                older Core. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
//   2026-12-23 - The band, mode, noise, AGC, squelch, audio, CTUN and 100 kHz
//                actions. Simo (IU3QEZ), AI-assisted via Anthropic Claude Code.
//   2026-12-23 - Break-in, QSK, CW speed, APF, RIT, XIT, filter and CW mode
//                actions. Simo (IU3QEZ), AI-assisted via Anthropic Claude Code.
//   2026-11-05 - J.J. Boyd (KG4VCF), hot keys plan Task 3.
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-05 - J.J. Boyd (KG4VCF), hot keys plan Task 4: the transmit keys.
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-05 - J.J. Boyd (KG4VCF), hot keys plan Task 5: CW messages and keys.
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-06 - J.J. Boyd (KG4VCF), hot keys plan Task 8: setupUnavailableReason, for the Keyboard page.
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-06 - J.J. Boyd (KG4VCF), first-look fixes: confirmed TUNE, remote keys
//                forgotten with their activity, a local stop's keys, a take not
//                granted, the remote on-air reason. AI-assisted via Anthropic Claude Code.
//   2026-11-06 - J.J. Boyd (KG4VCF), hot keys plan Task 12: the state feed's source.
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-07 - J.J. Boyd (KG4VCF), hot keys: VOX on or off (vox.toggle).
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-16 - J.J. Boyd (KG4VCF), recording plan Task 13: voice messages
//                through RecordingsAccess, and F1 to F8 (msg.N) by the transmit
//                slice's mode. AI-assisted implementation via Anthropic Claude Code.
//   2026-12-07 - Simo (IU3QEZ), zero beat step 4: tune.zerobeat presses the
//                container's 0 Beat button. AI-assisted via Anthropic Claude Code.
// =================================================================
// The step actions' sizes, which filter edge a width step keeps, and the
// break-in and QSK switching are ported from Thetis; the rest is
// NereusSDR-original. Ported from Thetis sources:
//   Project Files/Source/Console/Midi2CatCommands.cs
//   Project Files/Source/Console/console.cs
// original licences from Thetis sources are included below.
// =================================================================

// --- From Midi2CatCommands.cs ---
/*  Midi2Cat

Description: A subsystem that facilitates mapping Windows MIDI devices to CAT commands.
 
Copyright (C) 2016 Andrew Mansfield, M0YGG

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

The author can be reached by email at:  midi2cat@cametrix.com

Modifications to support the Behringer Midi controllers
by Chris Codella, W2PA, April 2017.  Indicated by //-W2PA comment lines.
// Modfied - Copyright (C) 2019-2026 Richard Samphire (MW0LGE)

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

// --- From console.cs ---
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
// ApacheLabs G2E support added throughout Thetis in various files, all changes marked  //N1GP G2E added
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
//
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Final modifictions by MW0LGE Richard Samphire - 19th April 2026
// Nothing further added by him after this date, and his repo is now in archive https://github.com/ramdor/Thetis
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Migrated to VS2026 - 18/12/25 MW0LGE v2.10.3.12

//   2026-12-23 - Transverters (VHF0-VHF13): Next and Previous band go on through
//                the transverters. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// no-port-check: NereusSDR-original.
#include "gui/hotkeys/MainWindowHotKeyTargets.h"

#include "gui/hotkeys/HotKeyDispatcher.h"
#include "core/ControlRanges.h"
#include "core/CwSoftPaddle.h"
#include "core/CwxSender.h"
#include "core/LogCategories.h"
#include "core/MoxController.h"
#include "core/PaGainCalibrationStatus.h"
#include "core/UnbuiltFeatureList.h"
#include "core/accessories/TransverterFacade.h"
#include "core/WdspTypes.h"
#include "core/hotkeys/HotKeyActionList.h"
#include "core/safety/TxRefusal.h"
#include "core/session/IStationLink.h"
#include "core/session/StationCapabilities.h"
#include "core/session/RemoteTransmitClient.h"
#include "core/session/StationClient.h"
#include "gui/DesktopStationController.h"
#include "gui/MainWindow.h"
#include "gui/PanFloatingWindow.h"
#include "gui/PanadapterStack.h"
#include "gui/RadeModeHints.h"
#include "gui/SpectrumWidget.h"
#include "gui/containers/ContainerButtonDispatcher.h"
#include "gui/containers/ContainerWidget.h"
#include "gui/multidevice/TakeTransmitDialog.h"
#include "gui/applets/TxApplet.h"
#include "gui/recordings/VoiceButton.h"
#include "gui/widgets/StatusToast.h"
#include "gui/widgets/VfoWidget.h"
#include "models/Band.h"
#include "models/BandDefaults.h"
#include "models/BandGrid.h"
#include "models/CwKeyerController.h"
#include "models/FilterPresetStore.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"
#include "models/TransverterTable.h"
#include "models/recordings/RecordingsAccess.h"

#include <QApplication>
#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QPair>
#include <QPointer>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <optional>
#include <utility>

namespace NereusSDR {

namespace {

// One press, as the container's AF buttons step (ContainerButtonDispatcher's
// kAfStep). From Thetis console.cs:51556-51557 [v2.10.3.15].
constexpr int kVolumeStep = 5;

// From AetherSDR src/gui/SpectrumWidget.cpp:2168-2169 [@1e0718ad], as the pan
// overlay's zoom buttons use them: emitZoom(1.0 / 1.5) in, emitZoom(1.5) out.
constexpr double kZoomOutFactor = 1.5;
constexpr double kZoomInFactor = 1.0 / 1.5;

// A filter matches a preset within this many Hz per edge, as the RX applet's
// buttons light (RxApplet::updateFilterButtons).
constexpr int kPresetMatchHz = 50;

// RIT and XIT move this much a step, as Thetis's MIDI wheel does.
// From Thetis Midi2CatCommands.cs:338, 345 [v2.10.3.15]:
//   freq = freq + 10;  //-W2PA Changed to operate in all modes.
constexpr int kRitStepHz = 10;

constexpr double kBigStepHz = 100'000.0;

// From Thetis Midi2CatCommands.cs:548 [v2.10.3.15] (FilterBandwidth):
//   FilterBW = FilterBW + 50;
constexpr int kFilterWidthStepHz = 50;
// From Thetis Midi2CatCommands.cs:4312-4319 [v2.10.3.15] (FilterHigh, FilterLow):
// 20 Hz in the narrow modes, 50 in the others.
constexpr int kFilterEdgeNarrowStepHz = 20;
constexpr int kFilterEdgeStepHz = 50;
// The width slider's least width. From Thetis console.cs:35363 [v2.10.3.15]:
//   new_bw = Math.Max(new_bw, 10); //10 step minimum
constexpr int kLeastFilterWidthHz = 10;

int filterEdgeStepHz(DSPMode mode)
{
    const bool narrow = mode == DSPMode::CWL || mode == DSPMode::CWU || mode == DSPMode::DIGL
        || mode == DSPMode::DIGU;
    return narrow ? kFilterEdgeNarrowStepHz : kFilterEdgeStepHz;
}

// One width step, keeping what Thetis's width slider keeps: the inner edge on
// LSB and USB, the centre in the other modes, where AM, SAM, FM and DSB move
// each side by the step. From Thetis console.cs:35391-35418 [v2.10.3.15].
void stepFilterWidth(SliceModel* slice, int direction)
{
    const int low = slice->filterLow();
    const int high = slice->filterHigh();
    const DSPMode mode = slice->dspMode();
    if (mode == DSPMode::LSB) {
        slice->setFilter(std::min(low - direction * kFilterWidthStepHz, high - kLeastFilterWidthHz), high);
        return;
    }
    if (mode == DSPMode::USB) {
        slice->setFilter(low, std::max(high + direction * kFilterWidthStepHz, low + kLeastFilterWidthHz));
        return;
    }
    const bool twoSided = mode == DSPMode::AM || mode == DSPMode::SAM || mode == DSPMode::FM
        || mode == DSPMode::DSB;
    const int change = direction * (twoSided ? 2 : 1) * kFilterWidthStepHz;
    const int width = std::max(high - low + change, kLeastFilterWidthHz);
    const int newLow = (low + high) / 2 - width / 2;
    slice->setFilter(newLow, newLow + width);
}

// One mode or band action's target.
std::optional<DSPMode> modeOf(const QString& id)
{
    static const QHash<QString, DSPMode> kModes = {
        {QStringLiteral("mode.lsb"), DSPMode::LSB},
        {QStringLiteral("mode.usb"), DSPMode::USB},
        {QStringLiteral("mode.am"), DSPMode::AM},
        {QStringLiteral("mode.sam"), DSPMode::SAM},
        {QStringLiteral("mode.dsb"), DSPMode::DSB},
        {QStringLiteral("mode.fm"), DSPMode::FM},
        {QStringLiteral("mode.digu"), DSPMode::DIGU},
        {QStringLiteral("mode.digl"), DSPMode::DIGL},
        {QStringLiteral("mode.drm"), DSPMode::DRM},
        {QStringLiteral("mode.cwl"), DSPMode::CWL},
        {QStringLiteral("mode.cwu"), DSPMode::CWU},
    };
    const auto found = kModes.constFind(id);
    return found != kModes.constEnd() ? std::optional<DSPMode>(*found) : std::nullopt;
}

std::optional<Band> bandOf(const QString& id)
{
    static const QHash<QString, Band> kBands = {
        {QStringLiteral("band.160m"), Band::Band160m},
        {QStringLiteral("band.80m"), Band::Band80m},
        {QStringLiteral("band.60m"), Band::Band60m},
        {QStringLiteral("band.40m"), Band::Band40m},
        {QStringLiteral("band.30m"), Band::Band30m},
        {QStringLiteral("band.20m"), Band::Band20m},
        {QStringLiteral("band.17m"), Band::Band17m},
        {QStringLiteral("band.15m"), Band::Band15m},
        {QStringLiteral("band.12m"), Band::Band12m},
        {QStringLiteral("band.10m"), Band::Band10m},
        {QStringLiteral("band.6m"), Band::Band6m},
        {QStringLiteral("band.2m"), Band::Band2m},
    };
    const auto found = kBands.constFind(id);
    return found != kBands.constEnd() ? std::optional<Band>(*found) : std::nullopt;
}

// Which squelch the slice's mode uses, as Thetis's one control follows the mode.
enum class SquelchKind { Voice, Am, Fm };
SquelchKind squelchKindOf(DSPMode mode)
{
    switch (mode) {
    case DSPMode::FM:
        return SquelchKind::Fm;
    case DSPMode::AM:
    case DSPMode::SAM:
    case DSPMode::DSB:
        return SquelchKind::Am;
    default:
        return SquelchKind::Voice;
    }
}

void toggleSquelch(SliceModel* slice)
{
    switch (squelchKindOf(slice->dspMode())) {
    case SquelchKind::Fm:
        slice->setFmsqEnabled(!slice->fmsqEnabled());
        break;
    case SquelchKind::Am:
        slice->setAmsqEnabled(!slice->amsqEnabled());
        break;
    case SquelchKind::Voice:
        slice->setSsqlEnabled(!slice->ssqlEnabled());
        break;
    }
}

void stepSquelch(SliceModel* slice, int direction)
{
    using namespace ControlRanges;
    // The dB ranges cross in as many steps as the SSB slider has units.
    constexpr double kSteps = kSsqlThreshMax - kSsqlThreshMin;
    switch (squelchKindOf(slice->dspMode())) {
    case SquelchKind::Fm:
        slice->setFmsqThresh(std::clamp(
            slice->fmsqThresh() + direction * (kFmsqThreshMaxDb - kFmsqThreshMinDb) / kSteps,
            double(kFmsqThreshMinDb), double(kFmsqThreshMaxDb)));
        break;
    case SquelchKind::Am:
        slice->setAmsqThresh(std::clamp(
            slice->amsqThresh() + direction * (kAmsqThreshMaxDb - kAmsqThreshMinDb) / kSteps,
            double(kAmsqThreshMinDb), double(kAmsqThreshMaxDb)));
        break;
    case SquelchKind::Voice:
        slice->setSsqlThresh(std::clamp(slice->ssqlThresh() + direction * kSsqlThreshStep,
                                        double(kSsqlThreshMin), double(kSsqlThreshMax)));
        break;
    }
}

// The new slice actions of one step. False when `id` is none of them.
bool runSliceStep(const QString& id, SliceModel* slice)
{
    using namespace ControlRanges;
    const int up = id.endsWith(QLatin1String(".down")) ? -1 : 1;
    if (id == QLatin1String("rit.up") || id == QLatin1String("rit.down")) {
        slice->setRitHz(slice->ritHz() + up * kRitStepHz);
    } else if (id == QLatin1String("rit.clear")) {
        slice->setRitHz(0);
    } else if (id == QLatin1String("xit.up") || id == QLatin1String("xit.down")) {
        slice->setXitHz(slice->xitHz() + up * kRitStepHz);
    } else if (id == QLatin1String("xit.clear")) {
        slice->setXitHz(0);
    } else if (id == QLatin1String("apf.toggle")) {
        slice->setApfEnabled(!slice->apfEnabled());
    } else if (id == QLatin1String("apf.type.next")) {
        slice->setApfType((slice->apfType() + 1) % static_cast<int>(kApfTypeNames.size()));
    } else if (id.startsWith(QLatin1String("apf.tune."))) {
        slice->setApfTuneHz(slice->apfTuneHz() + up * kApfTuneStepHz);
    } else if (id.startsWith(QLatin1String("apf.width."))) {
        slice->setApfBandwidthHz(slice->apfBandwidthHz() + up * kApfBandwidthStepHz);
    } else if (id.startsWith(QLatin1String("apf.gain."))) {
        slice->setApfGain(slice->apfGain() + up * kApfGainStep);
    } else if (id == QLatin1String("filter.wider")) {
        stepFilterWidth(slice, 1);
    } else if (id == QLatin1String("filter.narrower")) {
        stepFilterWidth(slice, -1);
    } else if (id.startsWith(QLatin1String("filter.shift."))) {
        const int step = up * filterEdgeStepHz(slice->dspMode());
        slice->shiftFilter(slice->filterLow() + step, slice->filterHigh() + step);
    } else if (id.startsWith(QLatin1String("filter.high."))) {
        const int high = slice->filterHigh() + up * filterEdgeStepHz(slice->dspMode());
        slice->setFilter(slice->filterLow(), std::max(high, slice->filterLow() + kLeastFilterWidthHz));
    } else if (id.startsWith(QLatin1String("filter.low."))) {
        const int low = slice->filterLow() + up * filterEdgeStepHz(slice->dspMode());
        slice->setFilter(std::min(low, slice->filterHigh() - kLeastFilterWidthHz), slice->filterHigh());
    } else if (const std::optional<DSPMode> mode = modeOf(id)) {
        slice->setDspMode(*mode);
    } else if (id == QLatin1String("squelch.toggle")) {
        toggleSquelch(slice);
    } else if (id == QLatin1String("squelch.up") || id == QLatin1String("squelch.down")) {
        stepSquelch(slice, up);
    } else if (id.startsWith(QLatin1String("agc.threshold."))) {
        slice->setAgcThreshold(std::clamp(slice->agcThreshold() + up * kAgcThresholdStepDb,
                                          kAgcThresholdMinDb, kAgcThresholdMaxDb));
    } else {
        return false;
    }
    return true;
}

// The RX applet's mode list and order (RxApplet.cpp, m_modeCombo).
constexpr std::array kAnalogModeWalk = {
    DSPMode::USB, DSPMode::LSB, DSPMode::CWU, DSPMode::CWL, DSPMode::AM,
    DSPMode::SAM, DSPMode::FM, DSPMode::DSB, DSPMode::DIGU, DSPMode::DIGL,
    DSPMode::DRM,
};
constexpr auto kModeWalk = [] {
    std::array<DSPMode, kAnalogModeWalk.size() + std::size(kDigitalVoiceChoices)> walk{};
    std::size_t at = 0;
    for (const DSPMode mode : kAnalogModeWalk) { walk[at++] = mode; }
    for (const DigitalVoiceChoice& choice : kDigitalVoiceChoices) { walk[at++] = choice.mode; }
    return walk;
}();

const QString& bandStackNotReadyReason()
{
    static const QString kReason = QStringLiteral("Band stacking is not ready.");
    return kReason;
}

// A Core below remoteCwVersion 3 has no verb for them.
const QString& remotePaddleReason()
{
    static const QString kReason = QStringLiteral("Dot and dash need a newer Core.");
    return kReason;
}

// The MainWindow slot behind a band stack action; null for any other action.
const char* bandStackSlotName(const QString& id)
{
    if (id == QLatin1String("bandstack.next")) {
        return "bandStackNext";
    }
    if (id == QLatin1String("bandstack.previous")) {
        return "bandStackPrevious";
    }
    if (id == QLatin1String("bandstack.add")) {
        return "bandStackAdd";
    }
    if (id == QLatin1String("bandstack.panel")) {
        return "bandStackPanel";
    }
    return nullptr;
}

bool hasBandStackSlot(const QObject* window, const char* slot)
{
    const QByteArray signature = QByteArray(slot) + QByteArrayLiteral("()");
    return window != nullptr && window->metaObject()->indexOfSlot(signature.constData()) != -1;
}

std::optional<OtherButtonItem::ButtonId> containerButtonFor(const QString& id)
{
    using Id = OtherButtonItem::ButtonId;
    if (id == QLatin1String("slice.lock")) {
        return Id::LockA;
    }
    if (id == QLatin1String("nr.toggle")) {
        return Id::Nr;
    }
    if (id == QLatin1String("nb.toggle")) {
        return Id::Nb;
    }
    if (id == QLatin1String("anf.toggle")) {
        return Id::Anf;
    }
    if (id == QLatin1String("rit.toggle")) {
        return Id::Rit;
    }
    if (id == QLatin1String("xit.toggle")) {
        return Id::Xit;
    }
    if (id == QLatin1String("tune.zerobeat")) {
        return Id::ZeroBeat;
    }
    if (id == QLatin1String("nr1.toggle")) {
        return Id::Nr1;
    }
    if (id == QLatin1String("nr2.toggle")) {
        return Id::Nr2;
    }
    if (id == QLatin1String("nr3.toggle")) {
        return Id::Nr3;
    }
    if (id == QLatin1String("nr4.toggle")) {
        return Id::Nr4;
    }
    if (id == QLatin1String("nb1.toggle")) {
        return Id::Nb1;
    }
    if (id == QLatin1String("nb2.toggle")) {
        return Id::Nb2;
    }
    if (id == QLatin1String("snb.toggle")) {
        return Id::Snb;
    }
    if (id == QLatin1String("agc.auto")) {
        return Id::AgcAuto;
    }
    if (id == QLatin1String("agc.fixed")) {
        return Id::AgcFixed;
    }
    if (id == QLatin1String("agc.long")) {
        return Id::AgcLong;
    }
    if (id == QLatin1String("agc.slow")) {
        return Id::AgcSlow;
    }
    if (id == QLatin1String("agc.medium")) {
        return Id::AgcMedium;
    }
    if (id == QLatin1String("agc.fast")) {
        return Id::AgcFast;
    }
    if (id == QLatin1String("binaural.toggle")) {
        return Id::Bin;
    }
    if (id == QLatin1String("balance.right")) {
        return Id::BalP5;
    }
    if (id == QLatin1String("balance.left")) {
        return Id::BalM5;
    }
    if (id == QLatin1String("ctun.toggle")) {
        return Id::Ctun;
    }
    return std::nullopt;
}

std::optional<OtherButtonItem::ButtonId> transmitButtonFor(const QString& id)
{
    using Id = OtherButtonItem::ButtonId;
    if (id == QLatin1String("tx.mox")) {
        return Id::Mox;
    }
    if (id == QLatin1String("tx.tune")) {
        return Id::Tun;
    }
    if (id == QLatin1String("tx.twotone")) {
        return Id::TwoTon;
    }
    // The container's VOX button, which is the TX applet's: the same setting,
    // lit from it and refused with the button's own reason.
    if (id == QLatin1String("vox.toggle")) {
        return Id::Vox;
    }
    return std::nullopt;
}

QList<QPair<int, int>> filterPresetsFor(RadioModel* model, DSPMode mode)
{
    QList<QPair<int, int>> presets;
    if (FilterPresetStore* const store = model->filterPresetStore()) {
        for (const FilterPreset& preset : store->presetsForMode(mode)) {
            presets.append({preset.low, preset.high});
        }
        return presets;
    }
    // The RX applet's fallback when there is no store.
    return SliceModel::presetsForMode(mode);
}

// The closest preset within the match, so two presets close together can't trap
// the walk on the first. -1 when the filter is off every preset.
int matchingPreset(const QList<QPair<int, int>>& presets, int low, int high)
{
    int best = -1;
    int bestDistance = 0;
    for (int i = 0; i < presets.size(); ++i) {
        const int lowDistance = std::abs(low - presets[i].first);
        const int highDistance = std::abs(high - presets[i].second);
        if (lowDistance > kPresetMatchHz || highDistance > kPresetMatchHz) {
            continue;
        }
        const int distance = lowDistance + highDistance;
        if (best < 0 || distance < bestDistance) {
            best = i;
            bestDistance = distance;
        }
    }
    return best;
}

// One step around a list of `size`, wrapping. Off the list (`from` is -1), next
// goes to the first and previous to the last.
int steppedIndex(int from, int direction, int size)
{
    if (from < 0) {
        return direction > 0 ? 0 : size - 1;
    }
    return (from + direction + size) % size;
}

} // namespace

MainWindowHotKeyTargets::MainWindowHotKeyTargets(MainWindow* window)
    : m_window(window)
{
    m_clock.start();
}

MainWindowHotKeyTargets::~MainWindowHotKeyTargets()
{
    for (const QMetaObject::Connection& connection : std::as_const(m_voiceConnections)) {
        QObject::disconnect(connection);
    }
}

SliceModel* MainWindowHotKeyTargets::windowSlice() const
{
    return m_window->windowRxSlice(true);
}

SliceModel* MainWindowHotKeyTargets::sliceByLetter(QChar letter) const
{
    RadioModel* const model = m_window->m_radioModel;
    if (model == nullptr) {
        return nullptr;
    }
    const QChar wanted = letter.toUpper();
    for (SliceModel* const slice : model->slices()) {
        if (slice == nullptr || slice->sliceLetter() != wanted) {
            continue;
        }
        // Another device's slice this window neither controls nor listens to is
        // not open here, whatever a pinned key says.
        const int id = slice->sliceIndex();
        return m_window->windowControlsSlice(id) || m_window->windowListensTo(id) ? slice : nullptr;
    }
    return nullptr;
}

QChar MainWindowHotKeyTargets::letterOf(const SliceModel* slice) const
{
    return slice != nullptr ? slice->sliceLetter() : QChar();
}

QString MainWindowHotKeyTargets::sliceRefusal(const SliceModel* slice) const
{
    return slice != nullptr ? m_window->sliceChangeRefusal(slice->sliceIndex()) : QString();
}

bool MainWindowHotKeyTargets::listened(const SliceModel* slice) const
{
    return slice != nullptr && m_window->windowListensTo(slice->sliceIndex());
}

bool MainWindowHotKeyTargets::tuneTo(SliceModel* slice, double hz)
{
    if (m_window->m_shuttingDown) {
        return false;
    }
    // Nothing to say with no flag: the slice is on its way in or out.
    VfoWidget* const flag = flagOf(slice);
    return flag != nullptr && flag->tuneFromDrag(hz);
}

void MainWindowHotKeyTargets::runSliceAction(const QString& id, SliceModel* slice, int steps)
{
    if (slice == nullptr || m_window->m_shuttingDown) {
        return;
    }
    if (containerButtonFor(id).has_value()) {
        clickContainerButton(id, slice);
    } else if (id == QLatin1String("step.larger")) {
        slice->changeTuneStepUp();
    } else if (id == QLatin1String("step.smaller")) {
        slice->changeTuneStepDown();
    } else if (id == QLatin1String("tune.goto")) {
        beginFrequencyEdit(slice);
    } else if (id == QLatin1String("volume.up")) {
        changeVolume(slice, kVolumeStep * steps);
    } else if (id == QLatin1String("volume.down")) {
        changeVolume(slice, -kVolumeStep * steps);
    } else if (id == QLatin1String("mute")) {
        toggleMute(slice);
    } else if (id == QLatin1String("filter.next")) {
        walkFilter(slice, 1);
    } else if (id == QLatin1String("filter.previous")) {
        walkFilter(slice, -1);
    } else if (id == QLatin1String("mode.next")) {
        walkMode(slice, 1);
    } else if (id == QLatin1String("mode.previous")) {
        walkMode(slice, -1);
    } else if (id == QLatin1String("band.next")) {
        walkBand(slice, 1);
    } else if (id == QLatin1String("band.previous")) {
        walkBand(slice, -1);
    } else if (const std::optional<Band> band = bandOf(id)) {
        if (RadioModel* const model = m_window->m_radioModel) {
            model->onBandButtonClicked(slice, *band);
        }
    } else if (id == QLatin1String("tune.up100k") || id == QLatin1String("tune.down100k")) {
        // From Thetis CatCmdDb.cs MoveVFOAUp100Khz, MoveVFOADown100Khz [v2.10.3.15].
        tuneTo(slice, slice->frequency() + (id == QLatin1String("tune.up100k") ? kBigStepHz : -kBigStepHz));
    } else if (!runSliceStep(id, slice)) {
        qCWarning(lcHotKeys) << "No slice action for:" << id;
    }
}

void MainWindowHotKeyTargets::runWindowAction(const QString& id)
{
    if (m_window->m_shuttingDown) {
        return;
    }
    if (HotKeyActionList::isCwSetting(id)) {
        runCwSetting(id);
    } else if (id == QLatin1String("slice.next")) {
        selectNextSlice();
    } else if (id == QLatin1String("zoom.in") || id == QLatin1String("zoom.out")) {
        if (SpectrumWidget* const spectrum = zoomTarget(QApplication::activeWindow())) {
            spectrum->zoomBy(id == QLatin1String("zoom.in") ? kZoomInFactor : kZoomOutFactor);
        }
    } else if (!runBandStack(m_window, id)) {
        qCWarning(lcHotKeys) << "No window action for:" << id;
    }
}

void MainWindowHotKeyTargets::runCwSetting(const QString& id)
{
    RadioModel* const model = m_window->m_radioModel;
    if (model == nullptr) {
        return;
    }
    TransmitModel& tx = model->transmitModel();
    if (id.startsWith(QLatin1String("cw.speed."))) {
        // The setter keeps 1 to 60 WPM.
        tx.setCwKeyerSpeed(tx.cwKeyerSpeed() + (id.endsWith(QLatin1String(".down")) ? -1 : 1));
        return;
    }
    const int off = static_cast<int>(CwBreakInMode::Off);
    const int semi = static_cast<int>(CwBreakInMode::Semi);
    const int qsk = static_cast<int>(CwBreakInMode::Qsk);
    // From Thetis Midi2CatCommands.cs:2821-2865 [v2.10.3.15] over ZZCB and ZZQK:
    // break-in turns Semi and QSK off, and Off to Semi; QSK goes to Semi, and
    // anything else to QSK.
    const int wanted = id == QLatin1String("cw.qsk") ? (tx.cwBreakInMode() == qsk ? semi : qsk)
                                                     : (tx.cwBreakInMode() == off ? semi : off);
    // Only the Core knows what its radio can do; it falls back on its own.
    const CwKeyerController* const keyer = model->ownsLocalDsp() ? model->cwKeyerController() : nullptr;
    const QString refusal = keyer == nullptr || wanted == off ? QString()
        : wanted == qsk ? keyer->qskUnavailableReason() : keyer->semiUnavailableReason();
    if (!refusal.isEmpty()) {
        toast(refusal);
        return;
    }
    tx.setCwBreakInMode(wanted);
}

QString MainWindowHotKeyTargets::unavailableReason(const QString& id) const
{
    // The band grid's own reason for its 2 m button.
    if (id == QLatin1String("band.2m")) {
        const IStationLink* const link = m_window->m_radioModel != nullptr
            ? m_window->m_radioModel->stationLink() : nullptr;
        return link != nullptr ? link->band2mUnavailableReason() : QString();
    }
    // An older Core has the peak filter's switch and tune, not its shape.
    if (id == QLatin1String("apf.type.next") || id.startsWith(QLatin1String("apf.width."))
        || id.startsWith(QLatin1String("apf.gain."))) {
        return m_window->m_radioModel != nullptr
            ? m_window->m_radioModel->apfShapeUnavailableReason() : QString();
    }
    // The CW settings' own gate in a remote window (PhoneCwApplet's).
    if (HotKeyActionList::isCwSetting(id)) {
        return m_window->transmitSettingsReason(kTransmitSettingsCwVersion);
    }
    // Stop with nothing to stop does nothing, so Escape says nothing either.
    if (id == QLatin1String("voice.stop")) {
        return {};
    }
    // msg.N in CW is a CW message, which the voice keyer has no say in.
    if (id.startsWith(QLatin1String("voice."))
        || (id.startsWith(QLatin1String("msg.")) && !transmitSliceInCw())) {
        return voiceReason();
    }
    // Only in CW: in a voice mode these keys do nothing and say nothing.
    if (transmitSliceInCw() && remotePaddleMissing(id)) {
        return remotePaddleReason();
    }
    return bandStackReason(m_window, id);
}

QString MainWindowHotKeyTargets::setupUnavailableReason(const QString& id) const
{
    if (remotePaddleMissing(id)) {
        return remotePaddleReason();
    }
    // A message key serves CW too, whatever the voice keyer can do.
    if (id.startsWith(QLatin1String("msg."))) {
        return {};
    }
    if (id.startsWith(QLatin1String("voice."))) {
        return voiceReason();
    }
    return unavailableReason(id);
}

void MainWindowHotKeyTargets::setRecordingsForTest(RecordingsAccess* access)
{
    m_recordingsForTest = access;
}

RecordingsAccess* MainWindowHotKeyTargets::recordings() const
{
    if (m_recordingsForTest) {
        return m_recordingsForTest.data();
    }
    RadioModel* const model = m_window->m_radioModel;
    return model != nullptr ? model->recordings() : nullptr;
}

QString MainWindowHotKeyTargets::voiceReason() const
{
    const RecordingsAccess* const access = recordings();
    return access != nullptr ? access->unavailableReason(RecordingsAccess::kVoiceKeyerVersion)
                             : RecordingsAccess::notConnectedReason();
}

bool MainWindowHotKeyTargets::remotePaddleMissing(const QString& id) const
{
    return (id == QLatin1String("cw.dot") || id == QLatin1String("cw.dash"))
        && m_window->m_radioModel != nullptr && !m_window->m_radioModel->ownsLocalDsp()
        && (m_window->m_stationClient == nullptr || !m_window->m_stationClient->remoteCwPaddleAvailable());
}

bool MainWindowHotKeyTargets::moxOn() const
{
    RadioModel* const model = m_window->m_radioModel;
    if (model == nullptr || !m_window->m_containerButtons) {
        return false;
    }
    // What the button lights, read as its next press would: for a moment after
    // a remote window's release the Core's value is still the old key, and a
    // press then is a new key (RadioModel::moxPressAsksOn).
    const bool lit = m_window->m_containerButtons
                         ->stateOf(OtherButtonItem::ButtonId::Mox, ContainerWidget::kFirstRxSource).on;
    return !model->moxPressAsksOn(!lit);
}

bool MainWindowHotKeyTargets::radioConnected() const
{
    return m_window->m_radioModel != nullptr && m_window->m_radioModel->isConnected();
}

bool MainWindowHotKeyTargets::radioTransmitting() const
{
    return m_window->m_radioModel != nullptr && m_window->m_radioModel->isTransmitting();
}

bool MainWindowHotKeyTargets::transmitOn(const QString& id) const
{
    if (id == QLatin1String("tx.hold")) {
        return m_window->m_hotKeyDispatcher && m_window->m_hotKeyDispatcher->transmitHoldOn();
    }
    if (HotKeyActionList::isCwSetting(id)) {
        if (m_window->m_radioModel == nullptr) {
            return false;
        }
        const int mode = m_window->m_radioModel->transmitModel().cwBreakInMode();
        return id == QLatin1String("cw.qsk") ? mode == static_cast<int>(CwBreakInMode::Qsk)
                                             : mode != static_cast<int>(CwBreakInMode::Off);
    }
    if (!m_window->m_containerButtons) {
        return false;
    }
    // What the window's own buttons light.
    const std::optional<OtherButtonItem::ButtonId> button = transmitButtonFor(id);
    return button && m_window->m_containerButtons->stateOf(*button, ContainerWidget::kFirstRxSource).on;
}

bool MainWindowHotKeyTargets::muted(const SliceModel* slice) const
{
    // As toggleMute: on a listened slice, mute is this device's own.
    const int id = slice->sliceIndex();
    return m_window->windowListensTo(id) ? m_window->listenVolumeFor(id).second : slice->muted();
}

bool MainWindowHotKeyTargets::transmitting() const
{
    // Another device's key is not this window's, as on a hosting window: the
    // hold goes on to keyHold, which says why it does nothing.
    if (!otherDeviceOnAirReason().isEmpty()) {
        return false;
    }
    return moxOn() || tuneOrTwoToneAsked();
}

// What a press has to wait for: a TUNE asked for counts from the moment it goes.
bool MainWindowHotKeyTargets::tuneOrTwoToneAsked() const
{
    RadioModel* const model = m_window->m_radioModel;
    if (model == nullptr || !m_window->m_containerButtons) {
        return false;
    }
    using Id = OtherButtonItem::ButtonId;
    const ContainerButtonDispatcher& buttons = *m_window->m_containerButtons;
    const int source = ContainerWidget::kFirstRxSource;
    return !model->tunePressAsksOn(!buttons.stateOf(Id::Tun, source).on)
        || buttons.stateOf(Id::TwoTon, source).on;
}

// What a release may leave the key to. A TUNE only asked for can still be
// refused, and no unkey follows a refusal: the release must go. If the Core takes
// that TUNE after all, the Core ending the key is the safe way round.
bool MainWindowHotKeyTargets::tuneOrTwoToneOn() const
{
    RadioModel* const model = m_window->m_radioModel;
    if (model == nullptr || !m_window->m_containerButtons) {
        return false;
    }
    using Id = OtherButtonItem::ButtonId;
    const ContainerButtonDispatcher& buttons = *m_window->m_containerButtons;
    const int source = ContainerWidget::kFirstRxSource;
    // Lit, and not a TUNE this window has already let go of (tunePressAsksOn).
    const bool tuneOn = buttons.stateOf(Id::Tun, source).on && !model->tunePressAsksOn(false);
    return tuneOn || buttons.stateOf(Id::TwoTon, source).on;
}

// A remote window's copy of what a hosting window's controller refuses a hold
// with. Empty on a window that owns its radio, and with nobody else on the air.
QString MainWindowHotKeyTargets::otherDeviceOnAirReason() const
{
    RadioModel* const model = m_window->m_radioModel;
    const StationClient* const client = m_window->m_stationClient;
    if (model == nullptr || model->ownsLocalDsp() || client == nullptr) {
        return {};
    }
    const QString holder = client->otherHolderReason();
    return !holder.isEmpty() && (moxOn() || tuneOrTwoToneAsked()) ? holder : QString();
}

bool MainWindowHotKeyTargets::keyHold(bool down)
{
    RadioModel* const model = m_window->m_radioModel;
    if (model == nullptr) {
        return false;
    }
    if (!down) {
        const bool throughHost = std::exchange(m_holdThroughHost, false);
        if (throughHost && m_window->desktopHosting()) {
            keyHoldThroughHost(false);
        } else {
            model->setHoldToTalk(false);
        }
        return false;
    }
    if (m_window->m_shuttingDown || !m_window->m_containerButtons) {
        return false;
    }
    // Refused here, with the press never sent to the Core.
    if (const QString onAir = otherDeviceOnAirReason(); !onAir.isEmpty()) {
        toast(onAir);
        return false;
    }
    if (!m_window->transmitControlsPermitted()) {
        toast(m_window->remoteTransmitReason());
        return false;
    }
    // The MOX button's refusals, but for those the controller makes itself with
    // moxRejected's toast: receive only and TX inhibit, on a window that keys
    // its own controller.
    const ContainerButtonDispatcher::State mox = m_window->m_containerButtons->stateOf(
        OtherButtonItem::ButtonId::Mox, ContainerWidget::kFirstRxSource);
    const bool controllerRefuses = model->ownsLocalDsp() && !model->transmitLinkDown()
        && model->transmitButtonsLocked();
    if (!mox.available && !controllerRefuses) {
        toast(mox.reason);
        return false;
    }
    if (m_window->desktopHosting()) {
        m_holdThroughHost = keyHoldThroughHost(true);
        return m_holdThroughHost;
    }
    model->setHoldToTalk(true);
    if (model->ownsLocalDsp()) {
        return model->moxController() != nullptr && model->moxController()->isMox();
    }
    IStationLink* const link = model->stationLink();
    RemoteTransmitClient* const remote = link != nullptr ? link->remoteTransmit() : nullptr;
    return remote != nullptr && remote->screenKeyDown();
}

bool MainWindowHotKeyTargets::keyHoldThroughHost(bool down)
{
    // As MainWindow::requestDesktopKey, but another device holding transmit is
    // a toast and not the take question: a hold is over too soon to answer it.
    using RequestState = DesktopStationController::RequestState;
    const QPointer<MainWindow> window(m_window);
    if (m_window->m_desktopTakeDialog) {
        m_window->m_desktopTakeDialog->close();
    }
    if (!window || !m_window->desktopHosting()) {
        return false;
    }
    const QPointer<DesktopStationController> controller(m_window->m_desktopStationController);
    m_hostTakeNotGranted = false;
    const DesktopStationController::RequestResult result = controller->requestMox(down);
    if (!window || !controller || controller != m_window->m_desktopStationController) {
        return false;
    }
    bool keyed = false;
    if (result.state == RequestState::Ask) {
        const QString name = result.question && !result.question->holderName.isEmpty()
            ? result.question->holderName
            : QStringLiteral("Another device");
        toast(TxRefusals::otherDeviceHolds(name).text);
    } else if (result.state == RequestState::Refused) {
        m_window->handleDesktopTakeResult(result);
        if (!window) {
            return false;
        }
    } else if (result.state == RequestState::Pending) {
        // Transmit is held already and it did not key: the controller refused,
        // and moxRejected has said why. A take still running keys when it ends.
        const MoxController* const mox = m_window->m_radioModel->moxController();
        keyed = !m_hostTakeNotGranted && (!m_window->desktopOwnsTransmit() || (mox != nullptr && mox->isMox()));
    }
    if (m_window->m_txApplet) {
        m_window->m_txApplet->syncDesktopKeyState();
    }
    m_window->refreshContainerControls();
    return keyed;
}

void MainWindowHotKeyTargets::runTransmitAction(const QString& id)
{
    if (m_window->m_shuttingDown || !m_window->m_containerButtons) {
        return;
    }
    const std::optional<OtherButtonItem::ButtonId> button = transmitButtonFor(id);
    if (!button.has_value()) {
        qCWarning(lcHotKeys) << "No transmit action for:" << id;
        return;
    }
    // The transmit buttons take no slice; the source is any valid one.
    const QString reason = m_window->m_containerButtons->click(*button, ContainerWidget::kFirstRxSource);
    if (!reason.isEmpty()) {
        toast(reason);
    }
}

// Read as the button's own next press would be (ContainerButtonDispatcher::click).
bool MainWindowHotKeyTargets::transmitPressTurnsOff(const QString& id) const
{
    if (id == QLatin1String("tx.mox")) {
        return moxOn();
    }
    if (id == QLatin1String("tx.tune")) {
        return m_window->m_radioModel != nullptr && m_window->m_containerButtons
            && !m_window->m_radioModel->tunePressAsksOn(!transmitOn(id));
    }
    // Two-tone, VOX and the break-in settings. A message has no "on".
    return transmitOn(id);
}

QString MainWindowHotKeyTargets::transmitActionOf(OtherButtonItem::ButtonId button)
{
    for (const auto* const id : {"tx.mox", "tx.tune", "tx.twotone"}) {
        if (transmitButtonFor(QString::fromLatin1(id)) == button) {
            return QString::fromLatin1(id);
        }
    }
    return {};
}

bool MainWindowHotKeyTargets::endCalibration()
{
    RadioModel* const model = m_window->m_radioModel;
    if (model == nullptr || m_window->m_shuttingDown) {
        return false;
    }
    if (model->ownsLocalDsp()) {
        // Whoever started it, as the radio's own PTT and the page's Stop.
        return model->moxController() != nullptr && model->moxController()->interceptKey();
    }
    // The Core lets only the device that started a run stop it. Its Stop and
    // not a key: should the run be over by then, a key would transmit.
    if (!model->paGainCalibrationMine()
        || model->paGainCalibrationStatus().state == PaGainCalibrationStatus::State::AskKeep) {
        return false;
    }
    model->requestPaGainCalibrationStop();
    toast(MoxController::stoppedCalibrationText());
    return true;
}

bool MainWindowHotKeyTargets::transmitSliceInCw() const
{
    RadioModel* const model = m_window->m_radioModel;
    if (model == nullptr) {
        return false;
    }
    const SliceModel* slice = model->txBoundSlice();
    // A remote window has no transmit slice until the Core marks one for a
    // holder. It goes by its active slice then, as its TX applet does.
    if (slice == nullptr && !model->ownsLocalDsp()) {
        slice = model->activeSlice();
    }
    return slice != nullptr && (slice->dspMode() == DSPMode::CWL || slice->dspMode() == DSPMode::CWU);
}

RemoteTransmitClient* MainWindowHotKeyTargets::remoteCwClient() const
{
    return m_window->m_stationClient != nullptr ? m_window->m_stationClient->remoteTransmit() : nullptr;
}

QString MainWindowHotKeyTargets::remoteCwRefusal() const
{
    // The reasons the CWX applet's Send and Key are disabled with
    // (MainWindow's remote transmit controls), in the same order.
    const StationClient* const client = m_window->m_stationClient;
    if (client == nullptr || !client->remoteCwAvailable()) {
        return MainWindow::cwxRemoteSendReason();
    }
    if (!m_window->transmitControlsPermitted()) {
        return m_window->remoteTransmitReason();
    }
    if (client->knowsTransmitHolder() && !client->holdsTransmitHere()) {
        const QString holder = client->otherHolderReason();
        return holder.isEmpty() ? TxRefusals::notHolder().text : holder;
    }
    return {};
}

void MainWindowHotKeyTargets::runCwMessage(const QString& id)
{
    RadioModel* const model = m_window->m_radioModel;
    if (model == nullptr || m_window->m_shuttingDown) {
        return;
    }
    const bool local = model->ownsLocalDsp();
    if (id == QLatin1String("cw.stop")) {
        if (local) {
            // As a remote stop: a key still held comes back only with a fresh press.
            model->cwSoftPaddle()->releaseKeys();
            if (CwxSender* const sender = model->cwxSender()) {
                sender->stop();
            }
            return;
        }
        RemoteTransmitClient* const remote = remoteCwClient();
        if (remote == nullptr || remote->stopCw() == 0) {
            toast(MainWindow::cwxRemoteSendReason());
        }
        return;
    }

    bool isNumber = false;
    const int number = id.startsWith(QLatin1String("cw.msg")) ? id.mid(6).toInt(&isNumber) : 0;
    if (!isNumber) {
        qCWarning(lcHotKeys) << "No CW message for:" << id;
        return;
    }
    if (local) {
        CwxSender* const sender = model->cwxSender();
        if (sender == nullptr) {
            return;
        }
        // Emitted before sendMemory returns: only this press's refusal is ours
        // to say. The applet hears the sender too.
        const QMetaObject::Connection said = QObject::connect(
            sender, &CwxSender::refused, m_window, [this](const QString& words) { toast(words); });
        sender->sendMemory(number);
        QObject::disconnect(said);
        return;
    }
    const QString refusal = remoteCwRefusal();
    if (!refusal.isEmpty()) {
        toast(refusal);
        return;
    }
    RemoteTransmitClient* const remote = remoteCwClient();
    if (remote == nullptr || remote->sendCwMemory(number) == 0) {
        toast(MainWindow::cwxRemoteSendReason());
    }
}

void MainWindowHotKeyTargets::runVoiceMessage(const QString& id)
{
    if (m_window->m_radioModel == nullptr || m_window->m_shuttingDown) {
        return;
    }
    if (id == QLatin1String("voice.stop")) {
        stopVoiceMessage();
        return;
    }
    bool isNumber = false;
    int number = 0;
    if (id.startsWith(QLatin1String("msg."))) {
        number = id.mid(4).toInt(&isNumber);
        // Design V8: in CW the key is CW message N, on the CW path.
        if (isNumber && transmitSliceInCw()) {
            runCwMessage(QStringLiteral("cw.msg%1").arg(number));
            return;
        }
    } else if (id.startsWith(QLatin1String("voice.msg"))) {
        number = id.mid(9).toInt(&isNumber);
    }
    if (!isNumber || number < 1 || number > RecordingsAccess::kVoiceKeyerSlots) {
        qCWarning(lcHotKeys) << "No voice message for:" << id;
        return;
    }
    RecordingsAccess* const access = recordings();
    const QString reason = voiceReason();
    if (access == nullptr || !reason.isEmpty()) {
        toast(reason);
        return;
    }
    // As the voice keyer panel's sends: the window's transmit gate first. The
    // Core refuses the rest (an empty message, another device holding transmit).
    if (!m_window->transmitControlsPermitted()) {
        toast(m_window->remoteTransmitReason());
        return;
    }
    watchVoiceAnswers(access);
    m_voiceAwaitingAnswer = true;
    access->sendVoice(number);
}

void MainWindowHotKeyTargets::stopVoiceMessage()
{
    RecordingsAccess* const access = recordings();
    if (access == nullptr || !voiceReason().isEmpty()) {
        return;
    }
    // Nothing going out: Escape keeps quiet. Another device's message is not
    // this window's to stop (ruling 8.5), and the Core says so with the
    // holder's words.
    if (!VoiceKeyerSnapshot::from(access->document()).sending.has_value()) {
        return;
    }
    watchVoiceAnswers(access);
    m_voiceAwaitingAnswer = true;
    access->stopVoice();
}

void MainWindowHotKeyTargets::watchVoiceAnswers(RecordingsAccess* access)
{
    if (m_voiceAccess == access) {
        return;
    }
    for (const QMetaObject::Connection& connection : std::as_const(m_voiceConnections)) {
        QObject::disconnect(connection);
    }
    m_voiceAccess = access;
    m_voiceAwaitingAnswer = false;
    m_voiceSending = VoiceKeyerSnapshot::from(access->document()).sending.has_value();
    m_voiceConnections = {
        QObject::connect(access, &RecordingsAccess::refused, m_window,
                         [this](const QString& words) {
                             if (!m_voiceAwaitingAnswer) {
                                 return;
                             }
                             m_voiceAwaitingAnswer = false;
                             toast(words);
                         }),
        QObject::connect(access, &RecordingsAccess::documentChanged, m_window,
                         [this, access]() {
                             // What was asked has happened: a later refusal is
                             // another control's answer.
                             const bool sending =
                                 VoiceKeyerSnapshot::from(access->document()).sending.has_value();
                             if (sending != m_voiceSending) {
                                 m_voiceSending = sending;
                                 m_voiceAwaitingAnswer = false;
                             }
                         }),
    };
}

void MainWindowHotKeyTargets::setCwKeyDown(const QString& id, bool down)
{
    RadioModel* const model = m_window->m_radioModel;
    if (model == nullptr) {
        return;
    }
    const bool isDot = id == QLatin1String("cw.dot");
    const bool isDash = id == QLatin1String("cw.dash");
    if (!isDot && !isDash && id != QLatin1String("cw.straight")) {
        qCWarning(lcHotKeys) << "No CW key for:" << id;
        return;
    }
    if (!down) {
        // Whatever has changed since the press, letting go always works.
        if (isDot) {
            model->cwSoftPaddle()->setDot(false);
            setRemotePaddleKey(true, false);
        } else if (isDash) {
            model->cwSoftPaddle()->setDash(false);
            setRemotePaddleKey(false, false);
        } else {
            setStraightKeyDown(false);
        }
        return;
    }
    // A press in a voice mode does nothing and says nothing, and stays that way
    // if the mode changes under the held key: the dispatcher sends no second press.
    if (m_window->m_shuttingDown || !transmitSliceInCw()) {
        return;
    }
    if (!isDot && !isDash) {
        setStraightKeyDown(true);
        return;
    }
    // Below remoteCwVersion 3 the press is refused before this (unavailableReason).
    if (!model->ownsLocalDsp()) {
        setRemotePaddleKey(isDot, true);
        return;
    }
    const QString holder = model->cwxHolderRefusal(QByteArray());
    if (!holder.isEmpty()) {
        toast(holder);
    } else if (isDot) {
        model->cwSoftPaddle()->setDot(true);
    } else {
        model->cwSoftPaddle()->setDash(true);
    }
}

// R-HK-13: the Core is told the state of both keys on each change. Letting go
// always goes out, as the straight key's does; a key it never heard of goes
// nowhere. The Core's own refusal arrives as cwRefused, which the window toasts.
void MainWindowHotKeyTargets::setRemotePaddleKey(bool isDot, bool down)
{
    bool& key = isDot ? m_remoteDot : m_remoteDash;
    if (!down) {
        if (!std::exchange(key, false)) {
            return;
        }
        if (RemoteTransmitClient* const remote = remoteCwClient()) {
            remote->setCwPaddle(m_remoteDot, m_remoteDash);
        }
        return;
    }
    const QString refusal = remoteCwRefusal();
    if (!refusal.isEmpty()) {
        toast(refusal);
        return;
    }
    key = true;
    RemoteTransmitClient* const remote = remoteCwClient();
    if (remote == nullptr || remote->setCwPaddle(m_remoteDot, m_remoteDash) == 0) {
        key = false;
        toast(remotePaddleReason());
    }
}

// The session or the activity is gone, so what this window reported is too. Lifting
// one key later must not tell the Core the other is down. With the session still
// there the Core hears both up, so its record agrees and the next press is a press.
void MainWindowHotKeyTargets::onRemoteCwEnded()
{
    const bool anyDown = std::exchange(m_remoteDot, false);
    const bool dashDown = std::exchange(m_remoteDash, false);
    if (anyDown || dashDown) {
        if (RemoteTransmitClient* const remote = remoteCwClient()) {
            remote->setCwPaddle(false, false);
        }
    }
}

bool MainWindowHotKeyTargets::onHostKeyTakeNotGranted(bool superseded)
{
    // Superseded, this says nothing of the request now being made, a hold's own among them.
    if (!superseded) {
        m_hostTakeNotGranted = true;
    }
    return std::exchange(m_holdThroughHost, false);
}

void MainWindowHotKeyTargets::setStraightKeyDown(bool down)
{
    RadioModel* const model = m_window->m_radioModel;
    const bool local = model->ownsLocalDsp();
    if (!down) {
        if (!std::exchange(m_straightDown, false)) {
            return;
        }
        if (local) {
            if (CwxSender* const sender = model->cwxSender()) {
                sender->setHandKey(false);
            }
        } else if (RemoteTransmitClient* const remote = remoteCwClient()) {
            remote->setCwKey(false);
        }
        return;
    }
    if (local) {
        const QString holder = model->cwxHolderRefusal(QByteArray());
        if (!holder.isEmpty()) {
            toast(holder);
            return;
        }
        // setHandKey has no gate of its own: the serial reader asks first, on
        // its thread, and so does this key. Blocked until a fresh press, as the
        // dispatcher sends no second press for a key still down.
        const CwKeyerController* const keyer = model->cwKeyerController();
        if (keyer == nullptr || !keyer->keyerAllowed()) {
            if (keyer != nullptr && model->moxController() != nullptr) {
                model->moxController()->reportCwRefusal(keyer->refusal());
            }
            return;
        }
        CwxSender* const sender = model->cwxSender();
        m_straightDown = sender != nullptr && sender->setHandKey(true);
        return;
    }
    const QString refusal = remoteCwRefusal();
    if (!refusal.isEmpty()) {
        toast(refusal);
        return;
    }
    RemoteTransmitClient* const remote = remoteCwClient();
    if (remote == nullptr || remote->setCwKey(true) == 0) {
        toast(MainWindow::cwxRemoteSendReason());
        return;
    }
    m_straightDown = true;
}

void MainWindowHotKeyTargets::toast(const QString& text)
{
    m_window->showContainerButtonReason(text);
}

qint64 MainWindowHotKeyTargets::nowMs() const
{
    return m_clock.elapsed();
}

SpectrumWidget* MainWindowHotKeyTargets::zoomTarget(const QWidget* activeWindow) const
{
    if (const auto* const floating = qobject_cast<const PanFloatingWindow*>(activeWindow)) {
        if (m_window->m_panStack != nullptr) {
            if (SpectrumWidget* const spectrum = m_window->m_panStack->spectrum(floating->panId())) {
                return spectrum;
            }
        }
    }
    return m_window->activeSpectrumWidget();
}

QString MainWindowHotKeyTargets::bandStackReason(const QObject* window, const QString& id)
{
    const char* const slot = bandStackSlotName(id);
    return slot != nullptr && !hasBandStackSlot(window, slot) ? bandStackNotReadyReason() : QString();
}

bool MainWindowHotKeyTargets::runBandStack(QObject* window, const QString& id)
{
    const char* const slot = bandStackSlotName(id);
    if (slot == nullptr || !hasBandStackSlot(window, slot)) {
        return false;
    }
    return QMetaObject::invokeMethod(window, slot, Qt::DirectConnection);
}

VfoWidget* MainWindowHotKeyTargets::flagOf(const SliceModel* slice) const
{
    return slice != nullptr ? m_window->m_vfoWidgetsBySlice.value(slice->sliceIndex(), nullptr) : nullptr;
}

void MainWindowHotKeyTargets::clickContainerButton(const QString& id, SliceModel* slice)
{
    if (!m_window->m_containerButtons) {
        return;
    }
    const int rxSource = slice->sliceIndex() + ContainerWidget::kFirstRxSource;
    const QString reason = m_window->m_containerButtons->click(*containerButtonFor(id), rxSource);
    if (!reason.isEmpty()) {
        toast(reason);
    }
}

void MainWindowHotKeyTargets::changeVolume(SliceModel* slice, int delta)
{
    const int id = slice->sliceIndex();
    if (m_window->windowListensTo(id)) {
        const std::pair<int, bool> volume = m_window->listenVolumeFor(id);
        setListenVolume(id, volume.first + delta, volume.second);
        return;
    }
    slice->setAfGain(std::clamp(slice->afGain() + delta, ControlRanges::kAfGainMin, ControlRanges::kAfGainMax));
}

void MainWindowHotKeyTargets::toggleMute(SliceModel* slice)
{
    const int id = slice->sliceIndex();
    if (m_window->windowListensTo(id)) {
        const std::pair<int, bool> volume = m_window->listenVolumeFor(id);
        setListenVolume(id, volume.first, !volume.second);
        return;
    }
    slice->setMuted(!slice->muted());
}

void MainWindowHotKeyTargets::setListenVolume(int sliceId, int level, bool muted)
{
    m_window->setFlagListenVolume(sliceId, level, muted);
    // A hosting window's flag follows listenLevelChanged. A remote window's has
    // no such echo, and its own slider paints itself, so a key must paint it.
    if (!m_window->desktopHosting()) {
        if (VfoWidget* const flag = m_window->m_vfoWidgetsBySlice.value(sliceId, nullptr)) {
            const std::pair<int, bool> volume = m_window->listenVolumeFor(sliceId);
            flag->setListenVolume(volume.first, volume.second);
        }
    }
    if (m_window->m_hotKeyStateFeed) {
        m_window->m_hotKeyStateFeed->refresh();
    }
}

void MainWindowHotKeyTargets::beginFrequencyEdit(const SliceModel* slice)
{
    VfoWidget* const flag = flagOf(slice);
    if (flag == nullptr) {
        return;
    }
    if (flag->isCollapsed()) {
        flag->setCollapsed(false);
    }
    flag->beginFrequencyEdit();
}

void MainWindowHotKeyTargets::walkFilter(SliceModel* slice, int direction)
{
    RadioModel* const model = m_window->m_radioModel;
    // The RX applet offers a disabled RADE2 mode no presets.
    if (model == nullptr || (isRade2DspMode(slice->dspMode()) && !model->radeV2Enabled())) {
        return;
    }
    const QList<QPair<int, int>> presets = filterPresetsFor(model, slice->dspMode());
    if (presets.isEmpty()) {
        return;
    }
    const int from = matchingPreset(presets, slice->filterLow(), slice->filterHigh());
    const QPair<int, int>& preset = presets[steppedIndex(from, direction, static_cast<int>(presets.size()))];
    slice->setFilter(preset.first, preset.second);
}

void MainWindowHotKeyTargets::walkMode(SliceModel* slice, int direction)
{
    RadioModel* const model = m_window->m_radioModel;
    if (model == nullptr) {
        return;
    }
    const int count = static_cast<int>(kModeWalk.size());
    const auto found = std::find(kModeWalk.begin(), kModeWalk.end(), slice->dspMode());
    int at = found != kModeWalk.end() ? static_cast<int>(found - kModeWalk.begin()) : -1;
    for (int tried = 0; tried < count; ++tried) {
        at = steppedIndex(at, direction, count);
        if (model->coreOffersMode(kModeWalk[at])) {
            slice->setDspMode(kModeWalk[at]);
            return;
        }
    }
}

void MainWindowHotKeyTargets::walkBand(SliceModel* slice, int direction)
{
    RadioModel* const model = m_window->m_radioModel;
    if (model == nullptr) {
        return;
    }
    IStationLink* const link = model->stationLink();
    const bool has2m = link == nullptr || link->band2mUnavailableReason().isEmpty();

    QList<Band> bands;
    for (const BandGridEntry& entry : kBandGrid) {
        if (entry.band != Band::Band2m || has2m) {
            bands.append(entry.band);
        }
    }
    // Then the transverters whose buttons work, as the band flyout shows them.
    if (UnbuiltFeatures::isBuilt(UnbuiltFeature::Transverters)
        && model->transverterFacade()->unavailableReason().isEmpty()) {
        for (int slot = 0; slot < kTransverterCount; ++slot) {
            const Transverter& transverter = model->transverterTable().slot(slot);
            if (transverter.used && transverter.enabled) {
                bands.append(bandForTransverterSlot(slot));
            }
        }
    }
    // The band the grid lights for this slice. GEN, XVTR and SWL have no row.
    const Band current = slice->transverterSlot() >= 0
        ? slice->band() : BandDefaults::bandGridBandFromFrequency(slice->frequency());
    const int from = static_cast<int>(bands.indexOf(current));
    m_window->pressBand(slice, bands[steppedIndex(from, direction, static_cast<int>(bands.size()))], Qt::NoModifier);
}

void MainWindowHotKeyTargets::selectNextSlice()
{
    const QVector<SliceModel*> tabs = m_window->windowSliceTabs();
    if (tabs.size() < 2) {
        return;
    }
    const int from = static_cast<int>(tabs.indexOf(windowSlice()));
    const int to = (from + 1) % static_cast<int>(tabs.size());
    m_window->selectSliceForWindow(tabs[to]->sliceIndex());
}

} // namespace NereusSDR
