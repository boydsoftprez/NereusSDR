// no-port-check: NereusSDR-original.
// =================================================================
// src/core/voice/MondrianModelChoice.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original. MONDRIAN has a full and a small model. The Core times
// the full receiver once on this computer and uses it when it needs half a
// core or less (docs/architecture/2026-12-30-digital-voice-modes-design.md,
// 4.1).
//
// Modification history (NereusSDR):
//   2026-12-31  J.J. Boyd (KG4VCF)  Created (R-DV-17). AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/NereusCoreExport.h"

#include <QObject>
#include <QString>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class QThread;

namespace NereusSDR {

class AppSettings;
class VoiceCodec;

// One for a Core, so that it measures once. Every call on the object's own
// thread, which may be the main one: the measurement has its own.
class NEREUS_CORE_EXPORT MondrianModelChoice : public QObject {
    Q_OBJECT

public:
    enum class Model { Full, Lite };

    // What the choice works with; a test gives its own.
    struct Sources {
        // Empty when the file is missing.
        std::function<QString()> fullPath;
        std::function<QString()> litePath;
        // On the measuring thread. Null when the model cannot be used.
        std::function<std::unique_ptr<VoiceCodec>(const QString& path)> open;
        // The processor time the calling thread has used, in seconds; nothing
        // when the computer does not tell.
        std::function<std::optional<double>()> threadSeconds;
    };
    static Sources realSources();

    // `settings` is the Core's own and outlives this object.
    explicit MondrianModelChoice(AppSettings& settings, QObject* parent = nullptr);
    MondrianModelChoice(AppSettings& settings, Sources sources, QObject* parent = nullptr);
    // A measurement is given up; waits for the piece it is working on. The
    // requests still waiting are never answered.
    ~MondrianModelChoice() override;

    // `ready` gets the model to use, on this thread: at once when it is known,
    // otherwise after the measurement, a few seconds later. Returns at once.
    //
    // With only one model file the answer is that one, and with neither it is
    // Full, whose path is then empty. When the time cannot be measured the
    // answer is Full, and when the full model does not open it is Lite, both
    // only until the program ends.
    void request(std::function<void(Model)> ready);

    // The answer, when no measurement is needed for it.
    std::optional<Model> known() const;

    // `shareOfCore`: processor time for each second of speech.
    static Model decide(double shareOfCore);

private:
    struct Timing {
        bool opened{false};
        std::optional<double> shareOfCore;
    };
    static Timing measure(const Sources& sources, const QString& path,
                          const std::atomic<bool>& stop);

    void start(const QString& path);
    void finish(const Timing& timing);

    AppSettings& m_settings;
    const Sources m_sources;
    std::optional<Model> m_answer;
    std::vector<std::function<void(Model)>> m_waiting;
    std::unique_ptr<QThread> m_thread;
    std::atomic<bool> m_stop{false};
};

}  // namespace NereusSDR
