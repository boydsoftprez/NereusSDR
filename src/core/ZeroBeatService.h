// =================================================================
// src/core/ZeroBeatService.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis [v2.10.3.15]:
//   Project Files/Source/Console/console.cs
//     btnZeroBeat_Click (36095-36182): the power check, the bail-out on a
//       failed search, and the dial or RIT move (36097-36102, 36174-36181)
//     FindPeakFreqInPassband (36184-36258): the spectrum snap timeout
//       (36231-36234)
//     zero_beat_rit / ZeroBeatRIT (12165-12170)
//
// Original licence from the Thetis source file is included below,
// verbatim, with // --- From [filename] --- marker per
// CLAUDE.md "Byte-for-byte headers and multi-file attribution".
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-07 - Reimplemented in C++20/Qt6 for NereusSDR by Simo
//                (IU3QEZ), with AI-assisted transformation via Anthropic
//                Claude Code. The Core's zero beat: it captures one
//                spectrum frame of a slice's stream, finds the peak with
//                ZeroBeat::findPeakHz and moves the slice by
//                ZeroBeat::deltaHz. Differences from Thetis:
//                - Any slice, not RX1/VFO A only.
//                - Thetis snaps the display analyzer, which is already
//                  running. The Core has no single display analyzer per
//                  stream (each window asks for its own FFT size), so the
//                  service opens its own source for one frame, as
//                  LevelCalibrationService does. Its FFT size is the
//                  smallest display size with bins of at most
//                  kTargetHzPerBin (a NereusSDR choice; Thetis's FFT size
//                  slider starts at 131072 points, setup.designer.cs:35169,
//                  1.46 Hz at 192 kHz). The timeout is Thetis's ten frame
//                  periods plus the time the new source needs to fill
//                  its first window.
//                - The request returns at once and the result arrives as
//                  finished(); Thetis blocks the UI thread in the snap.
//   2026-12-08 - Averaged frames, by Simo (IU3QEZ), with AI-assisted
//                transformation via Anthropic Claude Code. Thetis searches
//                one snapped frame of its display FFT, 131072 points by
//                default (setup.designer.cs:35169, setup.cs:16189): 683 ms
//                at 192 kHz, 2.73 s at 48 kHz. One frame of this service's
//                341 ms window let a noise bin beat a weak carrier on the
//                bench, so the service averages the power of
//                kAverageFrames frames, a new one every half window
//                (captureFps), and searches the mean (a NereusSDR choice,
//                not in Thetis). A frame with another centre, rate or size
//                restarts the average. The timeout covers every frame;
//                when it expires after at least one, the frames so far
//                are searched.
//   2026-12-12 - JJ Boyd with OpenAI Codex. Discard a measurement when
//                control of its slice changes before the final frame.
// =================================================================

// --- From console.cs ---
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

#pragma once

#include "core/NereusCoreExport.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QVector>

#include <functional>
#include <memory>

namespace NereusSDR {

class RadioModel;
class SliceModel;

// One spectrum frame: |X|^2 per bin, FFT-shifted, so bin
// binsLinear.size() / 2 is at centreHz.
struct ZeroBeatFrame {
    QVector<float> binsLinear;
    double centreHz{0.0};
    double sampleRateHz{0.0};
};

// What zero beat needs from the radio: its power state and a capture of a
// stream's spectrum. ZeroBeatService uses the RadioModel's own; tests give
// it a fake.
class NEREUS_CORE_EXPORT ZeroBeatHost {
public:
    virtual ~ZeroBeatHost() = default;

    // Thetis PowerOn.
    virtual bool radioLive() const = 0;
    // The sample rate of `stream` in Hz, 0 when the stream has none.
    virtual double streamSampleRateHz(int stream) const = 0;
    // Opens a capture of `stream`'s spectrum at `fftSize` points and `fps`
    // frames per second. `frame` is called on the owner's thread with each
    // frame until endCapture(). False when the capture cannot start.
    virtual bool beginCapture(int stream, int fftSize, int fps,
                              std::function<void(const ZeroBeatFrame&)> frame) = 0;
    // Closes the capture. Safe when none is open.
    virtual void endCapture() = 0;
};

class NEREUS_CORE_EXPORT ZeroBeatService : public QObject {
    Q_OBJECT
public:
    // Thetis's zero_beat_rit (console.cs:12165), Setup "Zero Beat -  RIT":
    // "True" moves RIT and turns it on, "False" (the default) moves the dial.
    static constexpr const char* kZeroBeatRitKey = "ZeroBeatRIT";
    // NereusSDR choice: the capture's widest bin. The peak is found to the
    // nearest bin, so this is the zero beat's resolution.
    static constexpr double kTargetHzPerBin = 3.0;
    // NereusSDR choice: frames whose power is averaged before the peak
    // search. A noise bin's level varies from frame to frame and a steady
    // carrier's does not, so the mean keeps the carrier above the noise
    // peaks that win single frames.
    static constexpr int kAverageFrames = 4;
    // NereusSDR choice: frames per window length. 2 starts a frame every
    // half window, so frames share half their samples and the four cover
    // 2.5 windows (0.85 s at a 341 ms window). Bench: eight frames (1.5 s)
    // and five (1.02 s) found the carrier as well but felt slow; four keep
    // most of the gain (the strongest of 170 noise bins about 4.4 dB above
    // the mean noise, against 3.3 dB with eight and 7.1 dB with one).
    static constexpr int kFramesPerWindow = 2;

    explicit ZeroBeatService(RadioModel* model, QObject* parent = nullptr);
    ~ZeroBeatService() override;

    // btnZeroBeat_Click on `sliceId` (-1: the active slice). Empty when the
    // capture started; finished() follows. Otherwise the reason nothing
    // was done, and no finished().
    QString request(int sliceId);
    bool busy() const { return m_busy; }

    // The smallest display FFT size (4096 to 262144) whose bins are at most
    // kTargetHzPerBin wide at `sampleRateHz`; 262144 when none is.
    static int captureFftSize(double sampleRateHz);
    // How long to wait for kAverageFrames frames: the time to fill
    // `fftSize` samples at `sampleRateHz`, kAverageFrames - 1 frame
    // periods at `fps`, plus Thetis's ten frame periods at `fps`.
    static int captureTimeoutMs(int fftSize, double sampleRateHz, int fps);
    // The capture's frame rate: kFramesPerWindow frames per `fftSize`
    // window at `sampleRateHz`, rounded up, within FFTEngine's 1 to 60.
    static int captureFps(int fftSize, double sampleRateHz);

    // Tests: capture through `host` in place of the model's receiver
    // (nullptr puts the model's back). Ignored while a request is open.
    void setHostForTest(ZeroBeatHost* host);

signals:
    // A request ended. `found`: a peak was found in the passband and the
    // slice was moved by `deltaHz` (the dial, or RIT with ZeroBeatRIT on;
    // a locked slice's dial does not move, as Thetis's VFO A lock).
    // Not found (no frame in time, or no peak in the frame): nothing moved.
    void finished(int sliceId, bool found, int deltaHz);

private:
    class ModelHost;

    ZeroBeatHost* host() const;
    void onFrame(const ZeroBeatFrame& frame, quint64 controlRevision);
    // Searches the mean of the frames so far and moves the slice.
    void searchAverage();
    void finish(bool found, int deltaHz);

    RadioModel* m_model = nullptr;
    std::unique_ptr<ModelHost> m_modelHost;
    ZeroBeatHost* m_testHost = nullptr;
    QPointer<SliceModel> m_slice;
    int m_sliceId = -1;
    QVector<QMetaObject::Connection> m_watch;
    bool m_receiverChanged = false;
    quint64 m_generation = 0;
    bool m_busy = false;
    QTimer m_timeout;
    // The frames so far: the sum of their bins, their count, and the
    // centre and rate they share.
    QVector<double> m_powerSum;
    int m_frames = 0;
    double m_frameCentreHz = 0.0;
    double m_frameRateHz = 0.0;
};

} // namespace NereusSDR
