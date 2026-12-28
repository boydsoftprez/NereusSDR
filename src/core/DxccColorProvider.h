// SPDX-License-Identifier: GPL-3.0-or-later
//
// NereusSDR - DxccColorProvider: integrator that combines
// CtyDatParser + DxccWorkedStatus + AdifParser to resolve a spot
// (callsign + freqMhz + mode) to a 4-tier QColor (NewDxcc /
// NewBand / NewMode / Worked) plus an Unknown sentinel.
//
// Ported from AetherSDR src/core/DxccColorProvider.h [@0cd4559].
// AetherSDR is (C) its contributors and is licensed GPL-3.0-or-later
// (see https://github.com/ten9876/AetherSDR/blob/main/LICENSE).
//
// Modification history (NereusSDR):
//   2026-05-11  J.J. Boyd / KG4VCF  Phase 3J-2 Task C4. Initial port.
//                                    AetherSDR's "AetherSDR" namespace
//                                    becomes "NereusSDR". Public
//                                    surface (loadCtyDat,
//                                    importAdifFile, setAutoReload,
//                                    colorForSpot, statusForSpot,
//                                    isEnabled / setEnabled,
//                                    qsoCount, entityCount,
//                                    importStarted / importFinished
//                                    signals) and the four
//                                    configurable QColor members
//                                    (colorNewDxcc bright red,
//                                    colorNewBand orange,
//                                    colorNewMode gold, colorWorked
//                                    dim grey) follow upstream
//                                    byte-for-byte. CtyDatParser +
//                                    DxccWorkedStatus + AdifParser
//                                    composition (worker-thread
//                                    AdifParser, queued
//                                    finished/openFailed signals,
//                                    QFileSystemWatcher + 2-second
//                                    QTimer debounce for ADIF
//                                    auto-reload) preserved
//                                    verbatim. AI tooling: Anthropic
//                                    Claude Code.
//   2026-10-08  J.J. Boyd / KG4VCF  Rotor control plan Task 3c.
//                                    NereusSDR addition:
//                                    positionForCallsign, so the
//                                    Core's rotor turns to a call
//                                    from this one cty.dat table.
//                                    AI tooling: Anthropic Claude
//                                    Code.
//   2026-10-08  J.J. Boyd / KG4VCF  Rotor control plan Task 4a.
//                                    NereusSDR addition:
//                                    ensureCtyDatLoaded, the one
//                                    load per process of the Core's
//                                    :/cty.dat (now a NereusCore
//                                    resource) that the rotor, the
//                                    spot bearings and the window's
//                                    spot colouring share.
//                                    AI tooling: Anthropic Claude
//                                    Code.
//   2026-12-22  J.J. Boyd / KG4VCF  Station logbook: colors by what the
//                                    station log needs (setNeeds,
//                                    colorFor, modeGroupAt), with one
//                                    for a country not confirmed.
//                                    AI-assisted via Anthropic Claude
//                                    Code.
//   2026-12-23  J.J. Boyd / KG4VCF  The country table is the one the
//                                    logbook has, read without the window
//                                    waiting for it, and the countries of
//                                    logged contacts are worked out on
//                                    another thread. AI-assisted via
//                                    Anthropic Claude Code.
//   2026-12-28  J.J. Boyd / KG4VCF  table(): the country table, waited for
//                                    while it is being read. AI-assisted
//                                    via Anthropic Claude Code.

#pragma once

#include "core/NereusCoreExport.h"
#include "CtyDatParser.h"
#include "DxccWorkedStatus.h"
#include "core/logbook/SpotRanking.h"

#include <QObject>
#include <QColor>
#include <QString>
#include <QThread>
#include <QTimer>
#include <QFileSystemWatcher>

namespace NereusSDR {

struct QsoRecord;
class AdifParser;

// From AetherSDR src/core/DxccColorProvider.h:18-89 [@0cd4559]
//
// ---------------------------------------------------------------------------
// DxccColorProvider
//
// Owns the CtyDatParser + DxccWorkedStatus.  The single public entry point is
// colorForSpot() - call it from the GUI thread; it's lock-free read-only after
// importAdifFile() completes.
// ---------------------------------------------------------------------------
class NEREUS_CORE_EXPORT DxccColorProvider : public QObject {
    Q_OBJECT

public:
    explicit DxccColorProvider(QObject* parent = nullptr);
    ~DxccColorProvider() override;

    // Load cty.dat from Qt resource (call once at startup).
    bool loadCtyDat(const QString& resourcePath = ":/cty.dat");

    // NereusSDR addition (rotor control plan Task 4a): loads the Core's
    // bundled :/cty.dat unless a table is already loaded, so every caller
    // (the Core's start, the window's start) shares one parsed copy. True
    // when a table is loaded.
    bool ensureCtyDatLoaded();
    // The same without waiting for it, for a program that starts. Colors follow
    // when it is there. A country or position that is asked for sooner waits.
    void loadCtyDatSoon();

    // Asynchronously parse an ADIF file; emits importFinished() when done.
    void importAdifFile(const QString& path);

    // Enable/disable auto-reload when the ADIF file changes on disk.
    // Pass the same path as importAdifFile(); call with on=false to stop watching.
    void setAutoReload(bool on, const QString& path = {});

    // Synchronous query - safe to call from GUI thread after importFinished().
    QColor colorForSpot(const QString& callsign,
                        double freqMhz,
                        const QString& mode) const;

    DxccStatus statusForSpot(const QString& callsign,
                             double freqMhz,
                             const QString& mode) const;

    bool isEnabled()    const { return m_enabled; }
    void setEnabled(bool on);
    // Contacts of the station log. The countries of a whole log take a while to
    // work out, so resolveLocal() may be used on any thread.
    static void resolveLocal(QVector<QsoRecord>& records, DxccWorkedStatus& into);
    void appendLocalContacts(const DxccWorkedStatus& worked);
    static constexpr auto kLocalColorsKey = "SpotsLocalDxccColors";

    // NereusSDR addition: what the station log says of the spots there are, by
    // SpotRanking::keyOf(). colorForSpot() goes by this first, so a label says
    // the same as the logbook window, also after a contact was corrected or
    // deleted. For a spot that is not in it, the contacts read so far decide.
    void setNeeds(const QHash<QString, SpotNeed>& needs);
    QColor colorFor(SpotNeed need) const;
    // CW, PHONE or DATA, as the band plan has it.
    static QString modeGroupAt(double mhz);

    // NereusSDR addition (rotor control plan Task 3c): a callsign's
    // position from the loaded cty.dat (CtyDatParser::positionForCallsign);
    // std::nullopt when it resolves to nothing or no table is loaded, and for
    // a station at sea or in the air (ContactFields::isAtSeaOrInTheAir).
    std::optional<GeoPosition> positionForCallsign(const QString& callsign) const;

    int  qsoCount()    const { return m_workedStatus.totalQsos(); }
    int  entityCount() const { return m_workedStatus.entityCount(); }

    // Configurable colors (loaded/saved via AppSettings externally)
    QColor colorNewDxcc{0xFF, 0x30, 0x30};   // bright red
    QColor colorNewBand{0xFF, 0x8C, 0x00};   // orange
    QColor colorNewMode{0xFF, 0xD7, 0x00};   // gold
    QColor colorNotConfirmed{0xC9, 0xB4, 0x5A}; // NereusSDR addition: dull gold
    QColor colorWorked {0x60, 0x60, 0x60};   // dim grey

signals:
    // Emitted just before async parsing begins (used to show "Updating..." in UI).
    void importStarted();
    void colorsChanged();
    void importFinished(int qsoCount, int entityCount);

private slots:
    void onParseFinished(QVector<QsoRecord> records);
    void onParseFailed(const QString& path);

private:
    // Band/mode helpers (same logic as AdifParser, but for live spot data)
    QString prefixOf(const QString& callsign) const;
    const CtyDatParser& table() const;
    static QString freqToBand(double mhz);
    static QString normaliseMode(const QString& mode);

    CtyDatParser    m_ctyParser;
    bool m_ctySoon{false};
    DxccWorkedStatus m_workedStatus;
    bool             m_enabled{false};
    QHash<QString, SpotNeed> m_needs;

    // Worker thread for async ADIF parsing
    QThread     m_parseThread;
    AdifParser* m_parser{nullptr};

    // Auto-reload on file change (2-second debounce)
    QFileSystemWatcher m_fileWatcher;
    QTimer             m_debounceTimer;
    QString            m_watchedPath;
};

} // namespace NereusSDR
