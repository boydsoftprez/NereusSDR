// no-port-check: NereusSDR-original.
// =================================================================
// src/models/DigitalVoiceHeard.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original (R-DV-18, R-DV-19). The digital voice mode heard on a
// slice: how SliceModel::digitalVoiceHeard says it, what choosing it does,
// and, on the Core, the listener that writes it.
//
// =================================================================
// Modification history (NereusSDR):
//   2027-01-01  J.J. Boyd (KG4VCF)  Created. AI-assisted implementation via
//                 Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/NereusCoreExport.h"
#include "core/WdspTypes.h"
#include "core/voice/VoiceModeDetector.h"

#include <QObject>
#include <QPointer>
#include <QString>

#include <map>
#include <memory>
#include <optional>

class QTimer;

namespace NereusSDR {

class RadioModel;
class RxDspWorker;
class SliceModel;

// SliceModel::digitalVoiceHeard, read: "NORA V2|on" or "NORA V2|ended".
struct HeardVoice {
    QString name;       // empty: nothing to show
    bool ended{false};  // dimmed; the value empties 30 seconds after the end
};
NEREUS_CORE_EXPORT HeardVoice parseHeardVoice(const QString& value);

// What a click on a heard mode does.
struct HeardVoiceTarget {
    std::optional<DSPMode> mode;  // on the slice's sideband; none for an unknown name
    QString reason;               // why it cannot be chosen; empty when it can
    bool canChoose() const { return mode.has_value() && reason.isEmpty(); }
};
// For the window and the Core alike. To choose it, set the mode as the mode
// list does.
NEREUS_CORE_EXPORT HeardVoiceTarget heardVoiceTarget(const QString& name, const RadioModel* radio,
                                                     const SliceModel* slice);

// Gives each slice in USB, LSB or a digital voice mode a detector while the
// receiver runs and the setting is on, and writes what it hears on the slice.
// Main thread.
class NEREUS_CORE_EXPORT DigitalVoiceListener : public QObject {
    Q_OBJECT
public:
    static constexpr int kEndedMs = 30000;

    explicit DigitalVoiceListener(RadioModel* radio);
    ~DigitalVoiceListener() override;

    // Once for each slice, when it is in the model's list.
    void follow(SliceModel* slice);
    // The receive worker, or none. Detectors exist only with one.
    void setWorker(RxDspWorker* worker);
    // The slices, their modes or the setting changed.
    void refresh();

#ifdef NEREUS_BUILD_TESTS
    VoiceModeDetector* detectorForTest(int sliceId) const;
    void setEndedMsForTest(int ms) { m_endedMs = ms; }
#endif

private:
    struct Ear {
        QPointer<SliceModel> slice;
        std::unique_ptr<VoiceModeDetector> detector;
        std::unique_ptr<QTimer> forget;
        bool upper{true};
        HeardVoiceMode heard{HeardVoiceMode::None};
    };

    bool listensTo(const SliceModel* slice) const;
    void attach(int sliceId, const Ear& ear);
    void remove(int sliceId);
    void startOver(const SliceModel* slice);
    void onHeard(int sliceId, HeardVoiceMode mode);
    void refreshVersionHint(int sliceId);
    void onTransmittingChanged();

    RadioModel* const m_radio;
    QPointer<RxDspWorker> m_worker;
    std::map<int, Ear> m_ears;
    int m_endedMs{kEndedMs};
};

}  // namespace NereusSDR
