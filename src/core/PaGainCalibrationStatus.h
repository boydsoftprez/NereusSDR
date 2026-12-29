// =================================================================
// src/core/PaGainCalibrationStatus.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original.
//
// What a window shows of a PA gain calibration, whichever Core runs it: the
// radio's own window reads it from the run, a remote window from the Core's
// `paGainCalibration` property (docs/architecture/2026-09-23-station-link-v1.md).
//
// Modification history (NereusSDR):
//   2026-12-25 - Written by J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
// =================================================================

#pragma once

#include "core/NereusCoreExport.h"
#include "core/PaGainCalibrationRun.h"
#include "models/Band.h"

#include <QString>
#include <QVector>

#include <optional>

namespace NereusSDR {

struct NEREUS_CORE_EXPORT PaGainCalibrationStatus {
    using State = PaGainCalibrationRun::State;
    using BandStatus = PaGainCalibrationRun::BandStatus;
    using BandResult = PaGainCalibrationRun::BandResult;

    State state = State::Idle;
    Band band = Band::Band20m;
    int targetWatts = 0;
    int readingCount = 0;
    double forwardWatts = 0.0;
    double swr = 1.0;
    QString message;
    QVector<BandResult> results;

    bool isActive() const { return state != State::Idle && state != State::Done; }

    static PaGainCalibrationStatus fromRun(const PaGainCalibrationRun& run);

    // The property's text. Empty before the first run. fromJson gives
    // nothing for text it cannot read.
    QString toJson() const;
    static std::optional<PaGainCalibrationStatus> fromJson(const QString& json);

    // The bands of the start command, "160m,80m". Nothing for a list with a
    // band the calibration does not have, a band twice, or no band.
    static QString bandsToText(const QVector<Band>& bands);
    static std::optional<QVector<Band>> bandsFromText(const QString& text);
};

} // namespace NereusSDR
