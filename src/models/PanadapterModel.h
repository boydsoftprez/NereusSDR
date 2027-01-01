#pragma once

// =================================================================
// src/models/PanadapterModel.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/console.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22 - Transverters (VHF0-VHF13): setCenterOnBand, for a pan that
//                 shows a transverter. J.J. Boyd (KG4VCF), AI-assisted via
//                 Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): resetBandToDefaults, for a
//                 removed one. J.J. Boyd (KG4VCF),
//                 AI-assisted via Claude Code.
//   2026-10-12 - Pure unset-band baseline for the Setup band preview.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//                 Structural pattern follows AetherSDR (ten9876/AetherSDR,
//                 GPLv3).
//   2026-09-28 - Parity ruling C12: setFollowsBandGrid and
//                 applyStationGridSetting, so a remote window's pan takes
//                 the Core's per-band dB max and min. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-10 - Display pill plan Task 9: dss3DFloorDepthStored, so a
//                 second pan on the band follows a 3D Floor edit. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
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

#include "core/NereusCoreExport.h"
#include "Band.h"

#include <QHash>
#include <QObject>

#include <limits>
#include <optional>

namespace NereusSDR {

// Per-band grid scale storage. Added in Phase 3G-8 (commit 2).
// dbStep is NOT per-band — Thetis keeps it as a single global value
// (verified console.cs:14242-14436).
// clarityFloor added in Phase 3G-9c: Clarity adaptive tuning stores the
// smoothed noise floor per band so band-switch can snap instantly.
struct BandGridSettings {
    int   dbMax;
    int   dbMin;
    float clarityFloor   = std::numeric_limits<float>::quiet_NaN();
    // NereusSDR-original — no Thetis equivalent.
    // Last-seen noise-floor estimate for this band, persisted across sessions.
    // NaN until at least one 2s settle window has been observed on this band.
    float bandNFEstimate = std::numeric_limits<float>::quiet_NaN();
    // NereusSDR-original: no Thetis equivalent (3D Stacked-Trace Spectrum
    // Plan Task 14; upstream AetherSDR groups 3D settings in a JSON object,
    // not per band). 3D Floor depth (0-24 dB) is anchored to the measured
    // noise floor, which is strongly a per-band property, so it is stored
    // here alongside the grid ceiling/floor rather than per panadapter like
    // the other five 3D controls (SpectrumWidget). Default 6 matches
    // SpectrumWidget's m_dssFloorDepth ship default: a real usable value,
    // not a "no data yet" sentinel, so unlike clarityFloor/bandNFEstimate
    // it does not use NaN.
    int   dss3DFloorDepth = 6;
};

// Represents a single panadapter display.
// In NereusSDR, panadapters are entirely client-side — the radio sends
// raw I/Q, and the client computes FFT data for display. This model
// holds display state (center frequency, bandwidth, dBm range, per-band
// grid slots, current band).
class NEREUS_CORE_EXPORT PanadapterModel : public QObject {
    Q_OBJECT

    Q_PROPERTY(double centerFrequency READ centerFrequency WRITE setCenterFrequency NOTIFY centerFrequencyChanged)
    Q_PROPERTY(double bandwidth       READ bandwidth       WRITE setBandwidth       NOTIFY bandwidthChanged)
    Q_PROPERTY(int    dBmFloor        READ dBmFloor        WRITE setdBmFloor        NOTIFY levelChanged)
    Q_PROPERTY(int    dBmCeiling      READ dBmCeiling      WRITE setdBmCeiling      NOTIFY levelChanged)

public:
    explicit PanadapterModel(QObject* parent = nullptr);
    ~PanadapterModel() override;

    double centerFrequency() const { return m_centerFrequency; }
    // Setting the center frequency auto-derives the band via
    // bandFromFrequency() and calls setBand() on boundary crossing.
    // Direct setBand() is also callable when that's the wrong choice
    // (e.g. XVTR mode, or band button click that shouldn't auto-switch
    // on every subsequent VFO tweak).
    void setCenterFrequency(double freq);
    // The same for a pan showing a transverter, whose band the frequency
    // alone does not say. Without one the band is the frequency's.
    void setCenterOnBand(double freq, std::optional<Band> transverterBand);

    double bandwidth() const { return m_bandwidth; }
    void setBandwidth(double bw);

    int dBmFloor() const { return m_dBmFloor; }
    void setdBmFloor(int floor);

    int dBmCeiling() const { return m_dBmCeiling; }
    void setdBmCeiling(int ceiling);

    int fftSize() const { return m_fftSize; }
    void setFftSize(int size);

    int averageCount() const { return m_averageCount; }
    void setAverageCount(int count);

    // ---- Per-band grid (Phase 3G-8 commit 2) ----

    // Currently-active band. Changing the band updates dBmFloor/dBmCeiling
    // to the stored slot for the new band and emits levelChanged()
    // automatically so existing SpectrumWidget wiring reacts.
    Band band() const { return m_band; }
    void setBand(Band b);

    // Per-band grid slot accessors. dbMax/dbMin are persisted to
    // AppSettings on every write. Reading an unset band returns the
    // Thetis uniform default (-40 / -140) that was installed at
    // construction time.
    //
    // An edit writes the key of the end that changed, once, whatever the
    // number of pan models (the others take the value into their slot);
    // the first edit of a band with nothing stored also writes its other
    // end as drawn (storePerBandDb in the .cpp says why). An edit of both
    // ends is one call to setPerBandDbRange, so no listener and no station
    // write sees a half-made pair; it refuses dbMax <= dbMin.
    BandGridSettings perBandGrid(Band b) const;
    // A separate Setup band preview uses the same unset-band baseline
    // without copying a stored band's endpoints or writing settings.
    BandGridSettings unsetBandGridDefault() const { return {m_unsetDbMax, m_unsetDbMin}; }
    void setPerBandDbMax(Band b, int dbMax);
    void setPerBandDbMin(Band b, int dbMin);
    void setPerBandDbRange(Band b, int dbMax, int dbMin);

    // Clarity per-band floor memory (Phase 3G-9c). NaN = no data yet.
    float clarityFloor(Band b) const;
    void setClarityFloor(Band b, float floor);

    // NereusSDR-original — no Thetis equivalent.
    // Per-band noise-floor estimate (Task 2.10). NaN until the settle
    // detector has observed a stable floor on this band. Read by the
    // band-change handler (MainWindow) to prime ClarityController's EWMA
    // so the waterfall snaps to the remembered state rather than cold-starting.
    float bandNFEstimate(Band b) const;
    void setBandNFEstimate(Band b, float nf);

    // NereusSDR-original: no Thetis equivalent (3D Stacked-Trace Spectrum
    // Plan Task 14). Per-band 3D Floor depth (0-24 dB), keyed exactly like
    // the grid slot above (Display3DFloorDepth_<bandKeyName>, no pan
    // index). Reading an unset band returns the ship default (6). Writes
    // persist immediately and independently of dbMax/dbMin/clarityFloor;
    // touching only the grid range for a band must never write this key.
    int  dss3DFloorDepthForBand(Band b) const;
    void setDss3DFloorDepthForBand(Band b, int depth);

    // Forgets what is stored for band `b` (its range, noise floor and 3D
    // floor), in the settings and in every pan. Nothing for a band that
    // shows another's range (2 m).
    static void resetBandToDefaults(Band b);

    // Grid step (single global value, matches Thetis). Persisted under
    // the "DisplayGridStep" key.
    int gridStep() const { return m_gridStep; }
    void setGridStep(int step);

    // Parity ruling C12: whether a band crossing pushes this pan's per-band
    // dB max and min into dBmCeiling/dBmFloor (true, the default). A remote
    // window's pan sets false: the Core's pan applies its own per-band
    // values on the crossing and they reach the window through the pan's
    // mirrored range, so the Core's values win.
    void setFollowsBandGrid(bool follows) { m_followsBandGrid = follows; }
    bool followsBandGrid() const { return m_followsBandGrid; }

    // Parity ruling C12: a per-band dB max or min setting changed under
    // this pan (a remote window's edit arriving at the Core, or the Core's
    // value arriving at a remote window). Re-reads that band's pair; an
    // empty key (a whole settings snapshot) re-reads every band. When the
    // band is this pan's and it follows the band grid, the new range
    // applies at once. Any other key is ignored.
    void applyStationGridSetting(const QString& key);

    // Display pill plan Task 9: the pair a band shows while it has no
    // stored DisplayGridMax_<band> / DisplayGridMin_<band>. It is this
    // model's alone and is never written: perBandGrid(), dBmFloor() and
    // dBmCeiling() report it, and a key appears only with an edit
    // (setPerBandDbMax / setPerBandDbMin). The class default is the Thetis
    // pair (-40 / -140); a window gives its pans the range they showed
    // before they had a band store (PanModels). An upside-down pair is
    // refused.
    void setUnsetBandGridDefault(int dbMax, int dbMin);

signals:
    void centerFrequencyChanged(double freq);
    void bandwidthChanged(double bw);
    void levelChanged();
    void fftSizeChanged(int size);
    void bandChanged(NereusSDR::Band band);
    void gridStepChanged(int step);
    // Display pill plan Task 9: the stored 3D Floor depth of a band's slot
    // changed (through this model or, the store being shared, another).
    // A pan showing that band takes it (PanModels).
    void dss3DFloorDepthStored(NereusSDR::Band band, int depth);

private:
    // Reads m_perBandGrid[b] and pushes it into dBmFloor/dBmCeiling.
    // Called by setBand(); does NOT emit bandChanged itself.
    void applyBandGrid(Band b);

    // The one route for a band's dB Max and dB Min (slotBand is already
    // gridSlot()'s): storePerBandDb writes the keys and gives the pair to
    // every model; takePerBandDb is a model taking it, with no write.
    void storePerBandDb(Band slotBand, int dbMax, int dbMin);
    void takePerBandDb(Band slotBand, int dbMax, int dbMin);

    // AppSettings persistence helpers.
    void loadPerBandGridFromSettings();
    void saveBandGridToSettings(Band b) const;

    double m_centerFrequency{14225000.0};
    double m_bandwidth{200000.0};  // 200 kHz default
    int m_dBmFloor{-140};          // Matches Thetis default (was -130).
    int m_dBmCeiling{-40};         // Matches Thetis default (was -40).
    int m_fftSize{4096};
    int m_averageCount{3};

    Band m_band{Band::Band20m};    // Matches default center freq 14.225 MHz.
    QHash<Band, BandGridSettings> m_perBandGrid;
    int m_gridStep{10};            // NereusSDR divergence from Thetis 2.
    bool m_followsBandGrid{true};  // Parity ruling C12.
    int m_unsetDbMax{-40};         // setUnsetBandGridDefault()
    int m_unsetDbMin{-140};
};

} // namespace NereusSDR
