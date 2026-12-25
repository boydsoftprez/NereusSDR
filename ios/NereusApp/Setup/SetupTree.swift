// NereusSDR for iOS: the Setup tab's tree: Devices first, then the desktop's categories in order, each marked
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-10-24: General's Filters page after Options, listed greyed with a
//   reason on a Core that does not describe it. J.J. Boyd (KG4VCF),
//   AI-assisted via Claude Code.
// 2026-11-06: General's Band Stack page after Options (band stack plan Task
//   18). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Recording settings near the foot, before About this app
//   (recording plan Task 17). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: The Digital Spectrum Recorder's page before Recording settings
//   (recording plan Task 28). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: Station logbook plan Task 32, the Logbook page.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import NereusBand
import NereusMirror

/// The Setup tab's tree (R-IOS-18, D16, spec section 5.2 items 6 and 7):
/// Devices first, then the desktop's categories in its order and with its
/// names, each marked Core, This phone or Both as the spec's table marks
/// it. A category shows only the pages that exist (D41): the app's own
/// pages, and the pages the Core describes, each in the desktop's place
/// for it, so a page the Core adds appears by itself. A category with
/// neither is left out. The Keyboard page, Skins, Collapsible Display and
/// the desktop's Remote Access page are never on the phone (spec section
/// 5.2 item 7).
enum SetupTree {
    /// One of the app's own pages.
    enum Page: String, Hashable, Sendable, CaseIterable {
        case devices
        case navigation
        case batteryAndSessions
        /// General, Band Stack: the Core's band stack options, its defaults and clearing it.
        case bandStack
        case audioOnThisPhone
        case displayOnThisPhone
        case pttButtons
        /// CAT & Network, Rotor: the Core's rotor, set up as the desktop's Rotor page does.
        case rotor
        case dataUse
        case coreLogs
        /// The Digital Spectrum Recorder: on or off, its disk and size, erase.
        case dsrSettings
        /// Recording settings: the Core's Record button, files and where they are kept.
        case recordingSettings
        /// Logbook settings: this phone's own, and the services the Core runs.
        case logbook
        case about
    }

    /// Where a page's row leads.
    enum Destination: Hashable, Sendable {
        case native(Page)
        /// A page the Core describes: its category's ID and its own.
        case described(category: String, page: String)
    }

    /// One page's row in its category: its name there and its mark.
    struct PageEntry: Equatable, Sendable {
        let destination: Destination
        let title: String
        let tag: SetupTag
        /// Why this page cannot open on this Core: listed greyed with the
        /// reason, never left out (the 3D View page on an older Core).
        var unavailableReason: String? = nil

        init(page: Page, title: String, tag: SetupTag) {
            destination = .native(page)
            self.title = title
            self.tag = tag
        }

        init(category: String, page: SetupDescription.Page) {
            destination = .described(category: category, page: page.id)
            title = page.title
            tag = SetupTag(page.whereOwned)
        }

        init(category: String, pageId: String, title: String, tag: SetupTag) {
            destination = .described(category: category, page: pageId)
            self.title = title
            self.tag = tag
        }

        /// The app's own page this row opens, if it is one.
        var page: Page? {
            if case .native(let page) = destination { return page }
            return nil
        }
    }

    /// One category of the tree.
    struct Category: Identifiable, Equatable, Sendable {
        /// The desktop's name for it, also its id.
        let title: String
        let tag: SetupTag
        /// The line under its name.
        let summary: String
        let pages: [PageEntry]
        /// A category that is a page of its own opens it at once (Devices,
        /// and About this app, whose page lists the app's own).
        let opensPage: Page?
        /// Why part of this category from the Core cannot be shown.
        var notice: String? = nil

        var id: String { title }
    }

    /// Where the Setup tab's stack has got to.
    enum Route: Hashable, Sendable {
        case category(String)
        case page(Page)
        case described(category: String, page: String)
        /// The CFC band editor a described row opens.
        case cfcBands(category: String, control: String)
    }

    /// One category of the desktop's tree: its Core ID, name, mark, the
    /// desktop's page names in order, and the app's own pages among them.
    struct Skeleton: Sendable {
        let coreId: String?
        let title: String
        let tag: SetupTag
        let pageOrder: [String]
        let native: [PageEntry]
        let opensPage: Page?
    }

    /// The spec's table (section 5.2 item 6), in the desktop's order.
    static let skeleton: [Skeleton] = [
        Skeleton(coreId: nil, title: "Devices", tag: .core, pageOrder: ["Devices"],
                 native: [PageEntry(page: .devices, title: "Devices", tag: .core)], opensPage: .devices),
        Skeleton(coreId: "general", title: "General", tag: .both,
                 pageOrder: ["Startup & Preferences", "UI Scale & Theme", "Navigation", "Battery and sessions",
                             "Options", "Band Stack", "Filters"],
                 native: [PageEntry(page: .navigation, title: "Navigation", tag: .thisPhone),
                          PageEntry(page: .batteryAndSessions, title: "Battery and sessions", tag: .thisPhone),
                          PageEntry(page: .bandStack, title: "Band Stack", tag: .core)],
                 opensPage: nil),
        Skeleton(coreId: "hardware", title: "Hardware", tag: .core, pageOrder: ["Hardware Config", "DDC Routing"],
                 native: [], opensPage: nil),
        Skeleton(coreId: "pa", title: "PA", tag: .core, pageOrder: ["PA Gain", "Watt Meter", "PA Values"],
                 native: [], opensPage: nil),
        // Outputs and Microphone from Audio 25; a Core before it sends TX Input.
        Skeleton(coreId: "audio", title: "Audio", tag: .both,
                 pageOrder: ["On this phone", "Outputs", "Microphone", "Devices", "TX Input", "VAX", "TCI", "Advanced",
                             "TX Profile"],
                 native: [PageEntry(page: .audioOnThisPhone, title: "On this phone", tag: .thisPhone)],
                 opensPage: nil),
        Skeleton(coreId: "dsp", title: "DSP", tag: .core,
                 pageOrder: ["AGC/ALC", "NR/ANF", "NB/SNB", "CW", "AM/SAM", "FM", "CFC", "TNF", "Filter Presets",
                             "Options"],
                 native: [], opensPage: nil),
        Skeleton(coreId: "display", title: "Display", tag: .both,
                 pageOrder: ["On this phone", "Spectrum Defaults", "Spectrum Peaks", "Waterfall Defaults",
                             "Grid & Scales", "Multimeter", "TX Display", "3D View"],
                 native: [PageEntry(page: .displayOnThisPhone, title: "On this phone", tag: .both)],
                 opensPage: nil),
        Skeleton(coreId: "transmit", title: "Transmit", tag: .both,
                 pageOrder: ["Power", "TX Profiles", "Speech Processor", "DEXP/VOX", "PTT buttons"],
                 native: [PageEntry(page: .pttButtons, title: "PTT buttons", tag: .thisPhone)], opensPage: nil),
        Skeleton(coreId: "appearance", title: "Appearance", tag: .thisPhone,
                 pageOrder: ["Colors & Theme", "Meter Styles", "Gradients"], native: [], opensPage: nil),
        Skeleton(coreId: "catNetwork", title: "CAT & Network", tag: .both,
                 pageOrder: ["Serial Ports", "TCI Server", "Peripherals", "4O3A", "RF-Kit", "Rotor", "TCP/IP CAT",
                             "MIDI Control", "Data use"],
                 // Rotor sits after RF-Kit, as the desktop registers it (SetupDialog's CAT & Network).
                 native: [PageEntry(page: .rotor, title: "Rotor", tag: .core),
                          PageEntry(page: .dataUse, title: "Data use", tag: .thisPhone)], opensPage: nil),
        Skeleton(coreId: "test", title: "Test", tag: .core, pageOrder: ["Two-Tone IMD"], native: [], opensPage: nil),
        Skeleton(coreId: "diagnostics", title: "Diagnostics", tag: .both,
                 pageOrder: ["Radio Status", "Connection Quality", "Settings Validation", "Logs", "Export / Import"],
                 native: [PageEntry(page: .coreLogs, title: "Logs", tag: .core)], opensPage: nil),
        // The recording design of 2026-11-15, sections 3 and 6.7: the recorder's own page.
        Skeleton(coreId: nil, title: dsrSettingsTitle, tag: .core, pageOrder: [dsrSettingsTitle],
                 native: [PageEntry(page: .dsrSettings, title: dsrSettingsTitle, tag: .core)],
                 opensPage: .dsrSettings),
        // The logbook design of 2026-12-22, section 9.4: its own page near the foot.
        Skeleton(coreId: nil, title: logbookTitle, tag: .both, pageOrder: [logbookTitle],
                 native: [PageEntry(page: .logbook, title: logbookTitle, tag: .both)], opensPage: .logbook),
        // The recording design of 2026-11-15, section 6.5: its own page near the foot.
        Skeleton(coreId: nil, title: recordingSettingsTitle, tag: .core, pageOrder: [recordingSettingsTitle],
                 native: [PageEntry(page: .recordingSettings, title: recordingSettingsTitle, tag: .core)],
                 opensPage: .recordingSettings),
        Skeleton(coreId: nil, title: "About this app", tag: .thisPhone, pageOrder: ["About this app"],
                 native: [PageEntry(page: .about, title: "About this app", tag: .thisPhone)], opensPage: .about),
    ]

    static let dsrSettingsTitle = "Digital Spectrum Recorder"
    static let dsrSettingsSummary = "Rewind the pan · Disk and size"
    static let logbookTitle = "Logbook"
    static let logbookSummary = "The LOG button \u{00B7} QRZ and Wavelog"
    static let recordingSettingsTitle = "Recording settings"
    static let recordingSettingsSummary = "The Record button, file type and names"

    /// Pages the phone never shows, whatever a description says.
    static let leftOff: Set<String> = ["keyboard", "skins", "collapsible display", "remote access"]

    /// The tree with only the app's own pages, as before any Core describes its own.
    static var categories: [Category] {
        categories(described: [:], order: [], unreadable: [:])
    }

    /// The Display description version whose pages are the desktop's eight,
    /// each holding this phone's rows too (spec section 7.1).
    static let displayPagesVersion = 29
    /// Display's pages at that version, in the desktop's order.
    static let displayV29PageOrder = ["Spectrum", "Levels", "Waterfall", "View", "Peaks & Markers", "FFT & Engine",
                                      "Transmit Display", "Multimeter"]

    /// The Display category's 3D View page (Display V12) and its title.
    static let stackPageId = "display.threeD"
    static let stackPageTitle = "3D View"

    /// Display's pages with the 3D View page as this Core allows it: a
    /// Core that describes Display but does not offer the 3D view (below
    /// description 12, or without its gate) lists the page greyed with the
    /// reason (JJ's 3D View board, recommendation 7).
    private static func withStackPage(_ pages: [PageEntry], description: SetupDescription?,
                                      stackOffered: Bool) -> [PageEntry] {
        guard let description, description.category.id == "display" else {
            return pages
        }
        let described = description.pages.contains { $0.id == stackPageId }
        if described && stackOffered {
            return pages
        }
        var greyed = PageEntry(category: "display", pageId: stackPageId, title: stackPageTitle, tag: .thisPhone)
        greyed.unavailableReason = StackedTraceHold.coreOlderText
        if let index = pages.firstIndex(where: { $0.destination == greyed.destination }) {
            var kept = pages
            kept[index] = greyed
            return kept
        }
        return pages + [greyed]
    }

    /// General's Filters page (General V30) and its title.
    static let filtersPageId = "general.filters"
    static let filtersPageTitle = "Filters"
    static let filtersCoreOlderText = "This Core does not offer the Filters page. Updating the Core may help."

    /// General's pages with the Filters page: a Core that describes General
    /// but not the Filters page (below description 30) lists it greyed
    /// with the reason, never left out.
    private static func withFiltersPage(_ pages: [PageEntry], description: SetupDescription?) -> [PageEntry] {
        guard let description, description.category.id == "general",
              !description.pages.contains(where: { $0.id == filtersPageId }) else {
            return pages
        }
        var greyed = PageEntry(category: "general", pageId: filtersPageId, title: filtersPageTitle, tag: .core)
        greyed.unavailableReason = filtersCoreOlderText
        return pages + [greyed]
    }

    /// The tree: the app's own pages and the Core's described ones, each in
    /// its place. A category the desktop does not have (a newer Core's)
    /// follows Diagnostics with the Core's name and mark.
    static func categories(described: [String: SetupDescription], order: [String],
                           unreadable: [String: String], stackOffered: Bool = false, showPaValues: Bool = true) -> [Category] {
        var result: [Category] = []
        for skeleton in skeleton {
            // A newer Core's own categories follow Diagnostics, before the app's own pages at the foot.
            if skeleton.title == dsrSettingsTitle {
                result.append(contentsOf: extraCategories(described: described, order: order, unreadable: unreadable))
            }
            let description = skeleton.coreId.flatMap { described[$0] }
            let pages = withFiltersPage(withStackPage(merged(skeleton, description: description),
                                                      description: description, stackOffered: stackOffered),
                                        description: description)
                .filter { showPaValues || $0.destination != .described(category: "pa", page: "pa.values") }
            let notice = skeleton.coreId.flatMap { unreadable[$0] }
            guard !pages.isEmpty || notice != nil else {
                continue
            }
            result.append(Category(title: skeleton.title, tag: skeleton.tag,
                                   summary: summary(pages, notice: notice, opensPage: skeleton.opensPage),
                                   pages: pages, opensPage: skeleton.opensPage, notice: notice))
        }
        return result
    }

    /// Categories the Core describes that the desktop's tree above lacks.
    private static func extraCategories(described: [String: SetupDescription], order: [String],
                                        unreadable: [String: String]) -> [Category] {
        let known = Set(skeleton.compactMap(\.coreId))
        return order.filter { !known.contains($0) }.compactMap { id in
            let description = described[id]
            let pages = (description?.pages ?? []).filter { !leftOff.contains($0.title.lowercased()) }
                .map { PageEntry(category: id, page: $0) }
            let notice = unreadable[id]
            guard !pages.isEmpty || notice != nil else { return nil }
            let tag = description.map { SetupTag($0.category.whereOwned) } ?? .core
            return Category(title: description?.category.title ?? id, tag: tag,
                            summary: summary(pages, notice: notice, opensPage: nil), pages: pages, opensPage: nil,
                            notice: notice)
        }
    }

    /// The app's own pages and the described ones in the desktop's order.
    /// A described page the desktop's list lacks follows the page before it.
    private static func merged(_ skeleton: Skeleton, description: SetupDescription?) -> [PageEntry] {
        // A Core at Display description 29 describes the desktop's eight
        // pages, and the phone's own rows sit on them (spec section 7.1):
        // "On this phone" is listed only for an older Core.
        let displayV29 = skeleton.coreId == "display" && (description?.version ?? 0) >= displayPagesVersion
        let pageOrder = displayV29 ? displayV29PageOrder : skeleton.pageOrder
        func rank(_ title: String) -> Double? {
            pageOrder.firstIndex { $0.caseInsensitiveCompare(title) == .orderedSame }.map(Double.init)
        }
        var ranked: [(rank: Double, sequence: Int, entry: PageEntry)] = []
        let native = displayV29 ? skeleton.native.filter { $0.page != .displayOnThisPhone } : skeleton.native
        for (index, entry) in native.enumerated() {
            ranked.append((rank(entry.title) ?? Double(skeleton.pageOrder.count), index, entry))
        }
        var previous = -1.0
        var step = 0
        let described = (description?.pages ?? []).filter { page in
            !leftOff.contains(page.title.lowercased())
                && !native.contains { $0.title.caseInsensitiveCompare(page.title) == .orderedSame }
        }
        for page in described {
            let entry = PageEntry(category: skeleton.coreId ?? "", page: page)
            if let known = rank(page.title) {
                previous = known
                step = 0
                ranked.append((known, 100 + ranked.count, entry))
            } else {
                step += 1
                ranked.append((previous + Double(step) / 1000, 100 + ranked.count, entry))
            }
        }
        return ranked.sorted { ($0.rank, $0.sequence) < ($1.rank, $1.sequence) }.map(\.entry)
    }

    private static func summary(_ pages: [PageEntry], notice: String?, opensPage: Page?) -> String {
        if opensPage == .devices {
            return "Paired phones and computers \u{00B7} Add a device"
        }
        if opensPage == .about {
            return "Build · Credits · Licenses"
        }
        if opensPage == .logbook {
            return logbookSummary
        }
        if opensPage == .recordingSettings {
            return recordingSettingsSummary
        }
        if opensPage == .dsrSettings {
            return dsrSettingsSummary
        }
        if pages.isEmpty, let notice {
            return notice
        }
        return pages.map(\.title).joined(separator: " \u{00B7} ")
    }

    /// The category a page sits in.
    static func category(of page: Page) -> Category? {
        categories.first { $0.pages.contains { $0.page == page } }
    }

    /// The route that shows the Core-described page `pageId`, through the
    /// category its id begins with (`dsp` for `dsp.agcAlc`).
    static func route(toDescribed pageId: String) -> [Route]? {
        guard let dot = pageId.firstIndex(of: "."), dot != pageId.startIndex else { return nil }
        let coreId = String(pageId[..<dot])
        guard let skeleton = skeleton.first(where: { $0.coreId == coreId }) else { return nil }
        return [.category(skeleton.title), .described(category: coreId, page: pageId)]
    }

    /// The route that shows `page`, through its category.
    static func route(to page: Page) -> [Route] {
        guard let category = category(of: page) else {
            return []
        }
        if category.opensPage == page {
            return [.page(page)]
        }
        return [.category(category.id), .page(page)]
    }
}

extension SetupTag {
    /// A described page's mark from where the Core says its settings live.
    init(_ owner: SetupDescription.Owner) {
        switch owner {
        case .station:
            self = .core
        case .phone:
            self = .thisPhone
        case .mixed:
            self = .both
        }
    }
}
