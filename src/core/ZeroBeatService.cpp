// =================================================================
// src/core/ZeroBeatService.cpp  (NereusSDR)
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
//   2026-12-12 - #864. Keep frequency acquisition on raw input.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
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

#include "core/ZeroBeatService.h"

#include "core/AppSettings.h"
#include "core/ControlRanges.h"
#include "core/CwTypes.h"
#include "core/SliceOwnership.h"
#include "core/ZeroBeat.h"
#include "core/session/media/DaemonSpectrumSource.h"
#include "core/spectrum/FftEnginePool.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace NereusSDR {

// The model's receiver: its connection state and a DaemonSpectrumSource
// opened on the slice's stream for the length of one request.
class ZeroBeatService::ModelHost final : public ZeroBeatHost {
public:
    explicit ModelHost(RadioModel* model)
        : m_model(model)
        , m_source(std::make_unique<DaemonSpectrumSource>(
              nullptr, DaemonSpectrumSource::RadioInput::Raw))
    {
        m_source->setRadioModel(model);
        QObject::connect(m_source.get(), &DaemonSpectrumSource::frameAvailable, m_source.get(),
                         [this](NereusSDR::MediaSourceKey available) {
                             if (!m_active || !(available == key())) {
                                 return;
                             }
                             std::optional<DaemonSpectrumFrame> taken = m_source->takeLatest(key());
                             if (!taken) {
                                 return;
                             }
                             ZeroBeatFrame frame;
                             frame.binsLinear = taken->binsLinear;
                             frame.centreHz = taken->centreHz;
                             frame.sampleRateHz = taken->sampleRateHz;
                             // The callback may end the capture, which clears
                             // m_frame, so it runs from a copy.
                             const std::function<void(const ZeroBeatFrame&)> deliver = m_frame;
                             if (deliver) {
                                 deliver(frame);
                             }
                         });
    }

    ~ModelHost() override { endCapture(); }

    bool radioLive() const override { return m_model->isConnected(); }

    double streamSampleRateHz(int stream) const override
    {
        return stream >= 0 ? double(m_model->streamSampleRateHz(stream)) : 0.0;
    }

    bool beginCapture(int stream, int fftSize, int fps,
                      std::function<void(const ZeroBeatFrame&)> frame) override
    {
        endCapture();
        if (stream < 0 || !m_model->streamActive(stream)) {
            return false;
        }
        m_stream = stream;
        m_fftSize = fftSize;
        m_fps = fps;
        if (!m_source->activate(key(), config())) {
            m_stream = -1;
            return false;
        }
        m_active = true;
        m_frame = std::move(frame);
        // A moved DDC renews the source, so the frame's centre is the
        // stream's (as LevelCalibrationService's host does).
        m_centreConnection = QObject::connect(
            m_model, &RadioModel::streamCentreChanged, m_source.get(),
            [this](int changed, double, int) {
                if (m_active && changed == m_stream) {
                    m_source->update(key(), config());
                }
            });
        return true;
    }

    void endCapture() override
    {
        QObject::disconnect(m_centreConnection);
        if (m_active) {
            m_source->deactivate(key());
        }
        m_active = false;
        m_frame = nullptr;
        m_stream = -1;
    }

private:
    MediaSourceKey key() const { return {m_stream, FftTier::Wide}; }

    DaemonSpectrumSourceConfig config() const
    {
        DaemonSpectrumSourceConfig c;
        c.centreHz = m_model->streamCentreHz(m_stream);
        c.sampleRateHz = m_model->streamSampleRateHz(m_stream);
        c.fft.fftSize = m_fftSize;
        c.fft.fps = m_fps;
        c.maxPendingIqFloats = m_fftSize * 4;
        return c;
    }

    RadioModel* m_model = nullptr;
    std::unique_ptr<DaemonSpectrumSource> m_source;
    int m_stream = -1;
    int m_fftSize = ControlRanges::kDisplayFftSizeDefault;
    int m_fps = 1;
    bool m_active = false;
    std::function<void(const ZeroBeatFrame&)> m_frame;
    QMetaObject::Connection m_centreConnection;
};

ZeroBeatService::ZeroBeatService(RadioModel* model, QObject* parent)
    : QObject(parent)
    , m_model(model)
    , m_modelHost(std::make_unique<ModelHost>(model))
{
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this]() {
        if (!m_busy) {
            return;
        }
        // Partial measurements can follow a retune. Require a full average.
        finish(false, 0);  // if (flag == 0) return -1;  [console.cs:36234]
    });
}

ZeroBeatService::~ZeroBeatService()
{
    if (m_busy) {
        host()->endCapture();
    }
}

ZeroBeatHost* ZeroBeatService::host() const
{
    return m_testHost ? m_testHost : static_cast<ZeroBeatHost*>(m_modelHost.get());
}

void ZeroBeatService::setHostForTest(ZeroBeatHost* host)
{
    if (!m_busy) {
        m_testHost = host;
    }
}

int ZeroBeatService::captureFps(int fftSize, double sampleRateHz)
{
    if (fftSize <= 0 || !(sampleRateHz > 0.0)) {
        return 1;
    }
    const double windowsPerSecond = sampleRateHz / double(fftSize);
    // FFTEngine::setOutputFps's range (FFTEngine.cpp:333).
    return std::clamp(int(std::ceil(windowsPerSecond * kFramesPerWindow)), 1, 60);
}

int ZeroBeatService::captureFftSize(double sampleRateHz)
{
    for (int position = 0; position <= ControlRanges::kDisplayFftSizePositionMax; ++position) {
        const int size = ControlRanges::displayFftSizeAt(position);
        if (sampleRateHz / double(size) <= kTargetHzPerBin) {
            return size;
        }
    }
    return ControlRanges::displayFftSizeAt(ControlRanges::kDisplayFftSizePositionMax);
}

int ZeroBeatService::captureTimeoutMs(int fftSize, double sampleRateHz, int fps)
{
    // The new source's first window: fftSize samples at the stream's rate.
    const int fillMs = sampleRateHz > 0.0
        ? int(std::ceil(double(fftSize) * 1000.0 / sampleRateHz))
        : 0;
    // From Thetis console.cs:36231-36232 [v2.10.3.15]
    //[2.10.2.3]MW0LGE timeout version used, with 10 times frame rate to give some additional time
    //   SpecHPSDRDLL.SnapSpectrumTimeout(0, ss, 0, ptr, (uint)((1000 / (float)_display_fps) * 10), ref flag);
    const int snapMs = int((1000.0f / float(std::max(1, fps))) * 10.0f);
    // NereusSDR: the frames after the first, one frame period each.
    const int moreFramesMs = int(std::ceil(double(kAverageFrames - 1) * 1000.0 / double(std::max(1, fps))));
    return fillMs + moreFramesMs + snapMs;
}

QString ZeroBeatService::request(int sliceId)
{
    if (m_busy) {
        return QStringLiteral("A zero beat is already running.");
    }
    SliceModel* slice = sliceId < 0 ? m_model->activeSlice() : m_model->sliceById(sliceId);
    if (slice == nullptr) {
        return sliceId < 0 ? QStringLiteral("Open a slice before zero beat.")
                           : QStringLiteral("The slice to zero beat is not open.");
    }
    // From Thetis console.cs:36097 [v2.10.3.15]
    //   if (!PowerOn) return;
    if (!host()->radioLive()) {
        return QStringLiteral("The radio is not on, so zero beat did nothing.");
    }
    const int stream = slice->streamIndex();
    const double rateHz = host()->streamSampleRateHz(stream);
    if (stream < 0 || !(rateHz > 0.0)) {
        return QStringLiteral("The slice has no receiver stream, so zero beat did nothing.");
    }
    const int fftSize = captureFftSize(rateHz);
    const int fps = captureFps(fftSize, rateHz);

    m_slice = slice;
    m_sliceId = slice->sliceIndex();
    m_busy = true;
    m_powerSum.clear();
    m_frames = 0;
    const quint64 generation = ++m_generation;
    // The requesting device may lose control and get it back between
    // frames. Only the original period of control can use this average.
    const quint64 revision = m_model->sliceOwnership()->controlRevision(m_sliceId);
    m_receiverChanged = false;
    const auto invalidate = [this]() { m_receiverChanged = true; };
    m_watch = {
        connect(slice, &SliceModel::frequencyChanged, this, invalidate),
        connect(slice, &SliceModel::filterChanged, this, invalidate),
        connect(slice, &SliceModel::dspModeChanged, this, invalidate),
        connect(slice, &SliceModel::ritEnabledChanged, this, invalidate),
        connect(slice, &SliceModel::ritHzChanged, this, invalidate),
        connect(slice, &SliceModel::streamIndexChanged, this, invalidate)
    };
    if (!host()->beginCapture(stream, fftSize, fps,
                              [this, generation, revision](const ZeroBeatFrame& frame) {
                                  if (generation == m_generation) { onFrame(frame, revision); }
                              })) {
        for (const auto& watch : m_watch) { disconnect(watch); }
        m_watch.clear();
        m_busy = false;
        m_slice = nullptr;
        m_sliceId = -1;
        return QStringLiteral("The slice's spectrum could not be opened, so zero beat did nothing.");
    }
    // A host may deliver its frame inside beginCapture; then the request
    // has already finished.
    if (m_busy) {
        m_timeout.start(captureTimeoutMs(fftSize, rateHz, fps));
    }
    return {};
}

// Each frame of the capture: its power is added to the sum until
// kAverageFrames frames are in, then the mean is searched.
void ZeroBeatService::onFrame(const ZeroBeatFrame& frame, quint64 controlRevision)
{
    if (!m_busy) {
        return;
    }
    if (m_receiverChanged || !host()->radioLive() || m_slice.isNull()
        || m_model->sliceById(m_sliceId) != m_slice
        || m_model->sliceOwnership()->controlRevision(m_sliceId) != controlRevision) {
        finish(false, 0);  // the slice closed while waiting, changed or passed to another controller
        return;
    }
    if (frame.binsLinear.isEmpty() || !(frame.sampleRateHz > 0.0)) {
        return;  // not a usable frame: wait for the next, up to the timeout
    }
    // A moved DDC or a new rate or size: bins no longer line up with the
    // sum, so the average starts again from this frame.
    if (m_frames > 0
        && (frame.binsLinear.size() != m_powerSum.size() || frame.centreHz != m_frameCentreHz
            || frame.sampleRateHz != m_frameRateHz)) {
        m_powerSum.clear();
        m_frames = 0;
    }
    if (m_frames == 0) {
        m_powerSum = QVector<double>(frame.binsLinear.size(), 0.0);
        m_frameCentreHz = frame.centreHz;
        m_frameRateHz = frame.sampleRateHz;
    }
    for (int i = 0; i < frame.binsLinear.size(); ++i) {
        m_powerSum[i] += double(frame.binsLinear[i]);
    }
    ++m_frames;
    if (m_frames >= kAverageFrames) {
        searchAverage();
    }
}

// btnZeroBeat_Click after the snap, on the request's slice. The slice's
// mode, filter and origin are read here, when the last frame arrives, as
// Thetis reads them after its snap.
void ZeroBeatService::searchAverage()
{
    SliceModel* slice = m_slice.data();
    if (slice == nullptr || m_frames <= 0 || m_powerSum.isEmpty()) {
        finish(false, 0);
        return;
    }
    // The mean power of each bin over the frames so far.
    const int fftSize = int(m_powerSum.size());
    QVector<float> meanBins(fftSize);
    for (int i = 0; i < fftSize; ++i) {
        meanBins[i] = float(m_powerSum[i] / double(m_frames));
    }
    const double hzPerBucket = m_frameRateHz / double(fftSize);
    const int filterLowHz = slice->filterLow();
    const int filterHighHz = slice->filterHigh();
    const int zeroBucket = ZeroBeat::zeroBucket(fftSize, slice->demodulatedRxFrequency(),
                                                m_frameCentreHz, hzPerBucket);
    const std::optional<int> peakHz = ZeroBeat::findPeakHz(meanBins, hzPerBucket,
                                                           zeroBucket, filterLowHz, filterHighHz);
    // From Thetis console.cs:36099-36103 [v2.10.3.15]
    //   if (peak_hz == -1)
    if (!peakHz) {
        finish(false, 0);
        return; // find peak croaked - bail  [original inline comment from console.cs:36102]
    }
    const int deltaHz = ZeroBeat::deltaHz(slice->dspMode(), *peakHz, stationCwPitchHz(),
                                          filterLowHz, filterHighHz);

    // From Thetis console.cs:36174-36181 [v2.10.3.15]
    //   if (zero_beat_rit)
    //   {
    //       udRIT.Value += delta_hz;
    //       chkRIT.Checked = true;
    //   }
    //   else
    //   {
    //       VFOAFreq += delta_hz * 0.0000010;
    // VFOAFreq is MHz; SliceModel's frequency is Hz.
    const bool zeroBeatRit = AppSettings::instance()
                                 .value(QLatin1String(kZeroBeatRitKey), QStringLiteral("False"))
                                 .toString() == QStringLiteral("True");
    if (zeroBeatRit) {
        slice->setRitHz((slice->ritEnabled() ? slice->ritHz() : 0) + deltaHz);
        slice->setRitEnabled(true);
    } else {
        slice->setFrequency(slice->frequency() + double(deltaHz));
    }
    finish(true, deltaHz);
}

void ZeroBeatService::finish(bool found, int deltaHz)
{
    ++m_generation;
    for (const auto& watch : m_watch) { disconnect(watch); }
    m_watch.clear();
    m_timeout.stop();
    host()->endCapture();
    m_busy = false;
    m_powerSum.clear();
    m_frames = 0;
    const int sliceId = m_sliceId;
    m_slice = nullptr;
    m_sliceId = -1;
    emit finished(sliceId, found, deltaHz);
}

} // namespace NereusSDR
