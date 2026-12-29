// =================================================================
// src/core/PaGainCalibrationStatus.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. See PaGainCalibrationStatus.h.
//
// Modification history (NereusSDR):
//   2026-12-25 - Written by J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
// =================================================================

#include "core/PaGainCalibrationStatus.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

#include <cmath>
#include <iterator>

namespace NereusSDR {

namespace {

// The wire names, in the enums' order.
constexpr const char* kStates[] = {"idle",       "awaitSteps", "stepsKeying", "awaitFull",
                                   "fullKeying", "askKeep",    "done"};
constexpr const char* kStatuses[] = {"pending",  "complete", "outsideTolerance", "headroomReached",
                                     "skipped",  "stopped",  "notReached"};
static_assert(std::size(kStates) == size_t(PaGainCalibrationRun::State::Done) + 1);
static_assert(std::size(kStatuses) == size_t(PaGainCalibrationRun::BandStatus::NotReached) + 1);

template<size_t N>
int indexOf(const char* const (&names)[N], const QString& name)
{
    for (size_t i = 0; i < N; ++i) {
        if (name == QLatin1String(names[i])) {
            return int(i);
        }
    }
    return -1;
}

std::optional<Band> calibrationBand(const QString& name)
{
    const Band band = bandFromName(name);
    if (bandKeyName(band) != name || PaGainCalibrationRun::bandFrequencyHz(band) <= 0.0) {
        return std::nullopt;
    }
    return band;
}

double rounded(double value)
{
    return std::round(value * 100.0) / 100.0;
}

} // namespace

PaGainCalibrationStatus PaGainCalibrationStatus::fromRun(const PaGainCalibrationRun& run)
{
    PaGainCalibrationStatus s;
    s.state = run.state();
    s.band = run.currentBand();
    s.targetWatts = run.targetWatts();
    s.readingCount = run.readingCount();
    s.forwardWatts = run.liveForwardWatts();
    s.swr = run.liveSwr();
    s.message = run.message();
    s.results = run.results();
    return s;
}

QString PaGainCalibrationStatus::toJson() const
{
    if (state == State::Idle) {
        return {};
    }
    QJsonArray rows;
    for (const BandResult& r : results) {
        QJsonObject row{{QStringLiteral("band"), bandKeyName(r.band)},
                        {QStringLiteral("status"), QLatin1String(kStatuses[int(r.status)])},
                        {QStringLiteral("gainBefore"), rounded(r.gainBefore)},
                        {QStringLiteral("gainAfter"), rounded(r.gainAfter)},
                        {QStringLiteral("watts"), rounded(r.fullDriveWatts)}};
        if (!r.stopReason.isEmpty()) {
            row.insert(QStringLiteral("reason"), r.stopReason);
        }
        rows.append(row);
    }
    const QJsonObject object{{QStringLiteral("state"), QLatin1String(kStates[int(state)])},
                             {QStringLiteral("band"), bandKeyName(band)},
                             {QStringLiteral("targetWatts"), targetWatts},
                             {QStringLiteral("readings"), readingCount},
                             {QStringLiteral("forwardWatts"), rounded(forwardWatts)},
                             {QStringLiteral("swr"), rounded(swr)},
                             {QStringLiteral("message"), message},
                             {QStringLiteral("results"), rows}};
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

std::optional<PaGainCalibrationStatus> PaGainCalibrationStatus::fromJson(const QString& json)
{
    if (json.isEmpty()) {
        return PaGainCalibrationStatus{};
    }
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8());
    if (!document.isObject()) {
        return std::nullopt;
    }
    const QJsonObject object = document.object();
    PaGainCalibrationStatus s;
    const int state = indexOf(kStates, object.value(QLatin1String("state")).toString());
    const auto band = calibrationBand(object.value(QLatin1String("band")).toString());
    if (state < 0 || !band) {
        return std::nullopt;
    }
    s.state = static_cast<State>(state);
    s.band = *band;
    s.targetWatts = object.value(QLatin1String("targetWatts")).toInt();
    s.readingCount = object.value(QLatin1String("readings")).toInt();
    s.forwardWatts = object.value(QLatin1String("forwardWatts")).toDouble();
    s.swr = object.value(QLatin1String("swr")).toDouble(1.0);
    s.message = object.value(QLatin1String("message")).toString();
    const QJsonArray rows = object.value(QLatin1String("results")).toArray();
    for (const QJsonValue& value : rows) {
        const QJsonObject row = value.toObject();
        const int status = indexOf(kStatuses, row.value(QLatin1String("status")).toString());
        const auto rowBand = calibrationBand(row.value(QLatin1String("band")).toString());
        if (status < 0 || !rowBand) {
            return std::nullopt;
        }
        BandResult r;
        r.band = *rowBand;
        r.status = static_cast<BandStatus>(status);
        r.gainBefore = float(row.value(QLatin1String("gainBefore")).toDouble());
        r.gainAfter = float(row.value(QLatin1String("gainAfter")).toDouble());
        r.fullDriveWatts = row.value(QLatin1String("watts")).toDouble();
        r.stopReason = row.value(QLatin1String("reason")).toString();
        s.results.append(r);
    }
    return s;
}

QString PaGainCalibrationStatus::bandsToText(const QVector<Band>& bands)
{
    QStringList names;
    for (const Band band : bands) {
        names.append(bandKeyName(band));
    }
    return names.join(QLatin1Char(','));
}

std::optional<QVector<Band>> PaGainCalibrationStatus::bandsFromText(const QString& text)
{
    QVector<Band> bands;
    for (const QString& name : text.split(QLatin1Char(','))) {
        const auto band = calibrationBand(name);
        if (!band || bands.contains(*band)) {
            return std::nullopt;
        }
        bands.append(*band);
    }
    return bands;
}

} // namespace NereusSDR
