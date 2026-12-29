// =================================================================
// src/core/RadioIdentityCheck.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original: no Thetis or AetherSDR upstream.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Tells a different radio from no answer
//                 (differentRadioAnswered). Idea by Joe Torrey (WD5Y). J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - Implemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code. Joe
//                 Torrey (WD5Y) found that a radio typed in with the model
//                 on Auto was saved as a Hermes Lite.
// =================================================================

#pragma once

#include "core/NereusCoreExport.h"
#include "core/RadioDiscovery.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>

namespace NereusSDR {

// Asks the radio at a saved address what it is, before connecting to it.
//
// A radio typed in by address with the model on Auto, and saved without an
// answer from it, has no known board, protocol, receiver count or ADC
// count. This sends one probe to the address and takes them from the reply.
// Records saved that way before 2026.12.3 say Hermes Lite, a guess, and are
// asked the same way.
//
// Exactly one of answered() or failed() is emitted, once, after start().
class NEREUS_CORE_EXPORT RadioIdentityCheck : public QObject {
    Q_OBJECT
public:
    // True when nothing in `saved` came from the radio or from the operator:
    // the model is on Auto, no reply was ever saved (every reply carries a
    // firmware number), and the board is unknown or the old guess.
    static bool needsAnswer(const RadioInfo& saved);

    // True when `reported` is the radio `saved` describes: the same MAC, or
    // the same address for an entry saved without one.
    static bool isAnswerFor(const RadioInfo& saved, const RadioInfo& reported);

    // `reported`, with the entry's own name, key, address, port and model
    // choice, so the entry and its per-radio settings stay the same entry.
    static RadioInfo withAnswer(const RadioInfo& saved, const RadioInfo& reported);

    // Writes what `reported` says into every saved entry that needs it and
    // describes that radio. Returns true when an entry changed; the caller
    // saves the file. Not for use while connected.
    static bool completeSavedRadios(const RadioInfo& reported);

    RadioIdentityCheck(RadioDiscovery* discovery, const RadioInfo& saved, QObject* parent = nullptr);

    void start();

    // Inside failed(): another radio answered at the address, as opposed to
    // nothing answering.
    bool differentRadioAnswered() const { return m_differentRadio; }
    // What failed() says then.
    static QString differentRadioReason(const RadioInfo& saved, const RadioInfo& reported);

signals:
    void answered(const NereusSDR::RadioInfo& info);
    // `reason` is one plain sentence or two for the operator.
    void failed(const QString& reason);

private:
    void onRadio(const NereusSDR::RadioInfo& reported);
    void onNoAnswer();
    void onBackstop();
    void finish();

    QPointer<RadioDiscovery> m_discovery;
    RadioInfo m_saved;
    QTimer m_backstop;
    bool m_done{false};
    bool m_differentRadio{false};
};

} // namespace NereusSDR
