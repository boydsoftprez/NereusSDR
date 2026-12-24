// NereusSDR for iOS: the Tools tab's list, in the desktop's order from the Core's catalogue, each marked where it runs
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-10-25: Roundtable plan Task 18, Roundtable's row after FreeDV
// Reporter. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-26: CW transmit, CWX opens its page; a Core that lists it unbuilt
//             leaves it out (R-CW-50). J.J. Boyd (KG4VCF), AI-assisted via
//             Claude Code.
// 2026-11-16: Recording plan Task 17, Recordings after VAX Audio; a Core
//             that lists its tools without it is too old, and the row is
//             greyed with that reason. J.J. Boyd (KG4VCF), AI-assisted via
//             Claude Code.
// 2026-11-16: Recording plan Task 18, Voice Keyer before Recordings, greyed
//             with V9's reason from a Core that lists its tools without it.
//             J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: Station logbook plan Task 31, Logbook first: this phone keeps its own copy
//   of the log, so the row is there and opens whatever the Core is or lists.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import NereusModels

/// The tools the Tools tab lists (spec section 5.2 item 3, R-IOS-18, D41,
/// D42): the Core's own list from its catalogue (`tools`, link document
/// section 7.4), in the desktop's order, each marked Core or Both as the
/// catalogue says where it works. The catalogue changes while the tab is
/// open, and the list follows.
///
/// A tool the Core offers opens. One it does not offer is left out when
/// the desktop has not built it (D41) or the radio lacks its hardware
/// (PureSignal, Diversity: JJ's hardware-presence exception); a tool this
/// app has a page for that the Core does not offer for another reason (a
/// Core without its own TCI server, one whose computer has no VAX audio)
/// stays listed and greyed with that reason (Task 59).
///
/// Before a Core has listed its tools (no Core yet, or one too old to send a
/// catalogue) the list is the tools this app has pages for, in the same
/// order; those that work at the Core stay listed and greyed, with the
/// reason (no Core, a Core too old to list them, or one that has not
/// listed them). Connection and performance is this phone's own measurement, so it
/// is always listed and always opens.
enum StationToolList {
    /// The page a row opens.
    enum Page: Equatable, Sendable {
        case logbook
        case spotHub
        case freedvReporter
        case txEqualizer
        case pureSignal
        case diversity
        case cwx
        case catControl
        case tciServer
        case vaxAudio
        case performance
        case supportBundle
        case rotor
        case roundtable
        case recordings
        case voiceKeyer
    }

    /// One row of the list.
    struct Entry: Equatable, Identifiable, Sendable {
        /// The catalogue's id for the tool (`txEqualizer`).
        let id: String
        let title: String
        /// The line under the title: what the tool is, or why it cannot open.
        let detail: String
        let tag: SetupTag
        /// The page it opens; nil for a tool this app has no page for.
        let page: Page?
        /// Why it cannot open now, or nil when it opens.
        let reason: String?

        var enabled: Bool { reason == nil }
    }

    // MARK: Words

    /// As ``SpotsModel/notConnectedReason`` says it.
    static let notConnectedReason = "The Core is not connected."
    static let olderCoreReason = "This Core does not list its tools. Updating the Core may help."
    static let notListedReason = "The Core has not listed its tools."
    static let unknownToolReason = "This app does not have this tool. Updating this app may help."
    static let noTciServerReason = "This Core does not run its own TCI server. Updating the Core may help."
    static let noVaxReason = "This Core's computer has no VAX audio devices."
    static let noStationCatReason = "This Core cannot set up its CAT from this app. Updating the Core may help."
    static let notOfferedReason = "This Core does not offer this tool."
    /// The rotor's words, as the link document's rotor section says them.
    static let noRotorReason = "No rotor is set up on this Core."
    static let rotorOlderCoreReason = "This Core does not control a rotor. Updating the Core may help."
    static let rotorId = "rotor"
    /// Recordings (the recording design of 2026-11-15, section 6.4).
    static let recordingsId = "recordings"
    /// V9's words, as `RecordingsClient.updateReason` says them: a Core
    /// that lists its tools without Recordings is older than them.
    static let recordingsOlderCoreReason = "This Core needs an update for recordings."
    /// The voice keyer (the same design, section 6.6), listed just before Recordings.
    static let voiceKeyerId = "voiceKeyer"

    /// The tools a radio without their hardware leaves out when the Core
    /// does not offer them (the hardware-presence exception).
    static let hardwareTools: Set<String> = ["pureSignal", "diversity"]
    /// The tools a Core lists unoffered while its desktop has not built
    /// them: left out, as a tool the desktop lacks (D41). CWX was such a
    /// tool before CW transmit.
    static let unbuiltTools: Set<String> = [cwxId]
    static let cwxId = "cwx"

    /// The station logbook, which this phone has a copy of.
    static let logbookId = "logbook"

    /// Why a tool this app has a page for cannot open when the Core does
    /// not offer it, or nil when it is left out instead.
    static func reasonWhenNotOffered(_ id: String) -> String? {
        if hardwareTools.contains(id) || unbuiltTools.contains(id) {
            return nil
        }
        switch id {
        case "tciServer": return noTciServerReason
        case "vaxAudio": return noVaxReason
        case rotorId: return noRotorReason
        default: return notOfferedReason
        }
    }

    /// The catalogue's ids for the tools this app has pages for.
    static let performanceId = "networkDiagnostics"
    static let catControlId = "catControl"

    /// One tool this app knows: its page, its title and its line.
    private struct Known {
        let id: String
        let title: String
        let detail: String
        let tag: SetupTag
        let page: Page
    }

    /// The tools this app has pages for, in the desktop's order, as a Core
    /// lists them (`where` station for Core, both for Both).
    private static let known: [Known] = [
        Known(id: logbookId, title: "Logbook", detail: "Your contacts, and any callsign on QRZ", tag: .both, page: .logbook),
        Known(id: "spotHub", title: "Spot Hub", detail: "DX cluster, RBN, WSJT-X, POTA and PSK Reporter spots",
              tag: .both, page: .spotHub),
        Known(id: "freedvReporter", title: "FreeDV Reporter", detail: "Stations on the air, as the Core hears them",
              tag: .core, page: .freedvReporter),
        Known(id: "txEqualizer", title: "TX Equalizer", detail: "Ten-band transmit equalizer and profiles",
              tag: .core, page: .txEqualizer),
        Known(id: "pureSignal", title: "PureSignal", detail: "On, off and status; calibration stays at the Core",
              tag: .core, page: .pureSignal),
        Known(id: "diversity", title: "Diversity", detail: "Two-receiver diversity and phasing",
              tag: .core, page: .diversity),
        Known(id: cwxId, title: "CWX", detail: "Send CW from text and the Core's eight memories",
              tag: .core, page: .cwx),
        Known(id: "catControl", title: "CAT Control",
              detail: "The Core's CAT channels for logging and digital-mode apps", tag: .core, page: .catControl),
        Known(id: "tciServer", title: "TCI Server", detail: "TCI apps connected to the Core",
              tag: .core, page: .tciServer),
        Known(id: "vaxAudio", title: "VAX Audio", detail: "Audio for digital-mode apps on the Core's computer",
              tag: .core, page: .vaxAudio),
        Known(id: voiceKeyerId, title: "Voice Keyer", detail: "Eight recorded messages to send on the air",
              tag: .core, page: .voiceKeyer),
        Known(id: recordingsId, title: "Recordings", detail: "Contacts and saved stretches kept on the Core",
              tag: .core, page: .recordings),
        Known(id: performanceId, title: "Connection and performance",
              detail: "Live routes, traffic, audio and Core history", tag: .both, page: .performance),
        Known(id: "supportBundle", title: "Support Bundle", detail: "This phone's log and the Core's bundle, to share",
              tag: .both, page: .supportBundle),
        Known(id: rotorId, title: "Rotor", detail: "Turn the antenna: heading, presets and nudges",
              tag: .core, page: .rotor),
    ]

    /// The list, from the Core's `tools` when it has sent them (nil when
    /// it has not), with `connected` saying the Core is connected now,
    /// `olderCore` that the connected Core sends no catalogue at all, and
    /// `stationCat` that it lets this app set up its CAT
    /// (`stationCatVersion` 1). A Core that offers CAT Control without it
    /// keeps the row greyed with its reason.
    static func entries(tools: [StationCatalog.Tool]?, connected: Bool, olderCore: Bool,
                        stationCat: Bool = false) -> [Entry] {
        guard let tools else {
            let reason = olderCore ? olderCoreReason : connected ? notListedReason : notConnectedReason
            return known.map { tool in
                entry(tool, tag: tool.tag, reason: tool.tag == .core ? reason : nil)
            }
        }
        var entries: [Entry] = []
        for tool in tools {
            let tag: SetupTag = tool.where == "both" ? .both : .core
            guard let page = known.first(where: { $0.id == tool.id }) else {
                // Not built on the desktop, or not by this app: listed only once the Core offers it.
                if tool.offered {
                    entries.append(Entry(id: tool.id, title: tool.label, detail: unknownToolReason, tag: tag,
                                         page: nil, reason: unknownToolReason))
                }
                continue
            }
            // This phone measures its connection itself, so that page opens whatever the Core says.
            if tool.offered || tool.id == performanceId || tool.id == logbookId {
                let reason = tag == .core && !connected ? notConnectedReason
                    : tool.id == catControlId && !stationCat ? noStationCatReason : nil
                entries.append(entry(page, tag: tag, reason: reason))
            } else if let reason = reasonWhenNotOffered(tool.id) {
                entries.append(entry(page, tag: tag, reason: !connected ? notConnectedReason : reason))
            }
        }
        // The log is read from this phone's copy, so its row stays, first as
        // the Core lists it, also from a Core older than the logbook.
        if !entries.contains(where: { $0.id == logbookId }), let logbook = known.first(where: { $0.id == logbookId }) {
            entries.insert(entry(logbook, tag: logbook.tag, reason: nil), at: 0)
        }
        // This phone measures its connection itself, so its page stays
        // listed even from a Core that leaves it out.
        if !entries.contains(where: { $0.id == performanceId }), let performance = known.first(where: {
            $0.id == performanceId
        }) {
            entries.append(entry(performance, tag: performance.tag, reason: nil))
        }
        // A Core that lists its tools but not Recordings is older than them:
        // the row stays, greyed with V9's reason, after VAX Audio as the
        // Core lists it.
        if !entries.contains(where: { $0.id == recordingsId }),
           let recordings = known.first(where: { $0.id == recordingsId }) {
            let row = entry(recordings, tag: recordings.tag,
                            reason: connected ? recordingsOlderCoreReason : notConnectedReason)
            let after = entries.firstIndex { $0.id == "vaxAudio" }
            entries.insert(row, at: after.map { $0 + 1 } ?? entries.count)
        }
        // The same for the voice keyer, which the Core lists just before Recordings.
        if !entries.contains(where: { $0.id == voiceKeyerId }),
           let voiceKeyer = known.first(where: { $0.id == voiceKeyerId }) {
            let row = entry(voiceKeyer, tag: voiceKeyer.tag,
                            reason: connected ? recordingsOlderCoreReason : notConnectedReason)
            let at = entries.firstIndex { $0.id == recordingsId }
            entries.insert(row, at: at ?? entries.count)
        }
        // A Core that lists its tools but not the rotor is older than the
        // rotor; the row stays, greyed with that reason, last as the desktop
        // lists it.
        if !entries.contains(where: { $0.id == rotorId }), let rotor = known.first(where: { $0.id == rotorId }) {
            entries.append(entry(rotor, tag: rotor.tag, reason: connected ? rotorOlderCoreReason : notConnectedReason))
        }
        return entries
    }

    // MARK: Roundtable

    static let roundtableId = "roundtable"
    static let roundtableTitle = "Roundtable"
    static let roundtableDetail = "Who hears whom on every frequency, and messages"

    /// The list with Roundtable's row after FreeDV Reporter (spec 11.3),
    /// greyed with `reason` while the Core's Roundtable can't be reached.
    /// Roundtable's page reads the Core's link, not its tool catalogue, so
    /// the row is added here whatever the catalogue lists.
    static func withRoundtable(_ entries: [Entry], reason: String?) -> [Entry] {
        var next = entries.filter { $0.id != roundtableId }
        let row = Entry(id: roundtableId, title: roundtableTitle, detail: reason ?? roundtableDetail, tag: .core,
                        page: .roundtable, reason: reason)
        let after = next.firstIndex { $0.id == "freedvReporter" } ?? next.firstIndex { $0.id == "spotHub" }
        next.insert(row, at: after.map { $0 + 1 } ?? 0)
        return next
    }

    private static func entry(_ tool: Known, tag: SetupTag, reason: String?) -> Entry {
        // A Core tool shows its reason on its line; the rest keep their line.
        Entry(id: tool.id, title: tool.title, detail: reason ?? tool.detail, tag: tag, page: tool.page,
              reason: reason)
    }
}
