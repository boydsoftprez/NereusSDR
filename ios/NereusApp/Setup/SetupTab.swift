// NereusSDR for iOS: the Setup tab: Devices first, then the desktop's categories, each marked, and their pages
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusMirror
import SwiftUI
import UIKit

/// The Setup tab (R-IOS-18, D16; spec section 5.2 items 6 to 8, picture
/// 05): the tree ``SetupTree`` lays out, each category with the line of its
/// pages and its mark, then the note on where settings live, then a test
/// build's name. A category opens its list of pages, the app's own and the
/// ones the Core describes (``DescribedPage``); Devices and About this app
/// open their page at once.
struct SetupTab: View {
    @ObservedObject var app: AppModel
    @ObservedObject var main: MainScreenModel
    @ObservedObject var flow: ConnectionFlow
    @ObservedObject var router: SetupRouter
    /// The pages the Core describes, and their controls' owners.
    @ObservedObject var pages: SetupDescribedPages
    @ObservedObject var controls: SetupControlDispatcher
    /// The band, for whether the Core offers the 3D view.
    @ObservedObject var band: BandModel
    /// The panels for the closed controls a generic row cannot draw.
    var specialized: SetupSpecializedPanels
    @StateObject private var devices: DevicesModel
    @StateObject private var timeOut: TransmitTimeOutModel
    /// A test build's name, shown small at the foot of the list.
    var buildTag: String?
    /// A regular-width iPad window takes the split (``SetupSplitView``).
    @Environment(\.horizontalSizeClass) private var widthClass

    /// `devices` stands in for the Devices page's own model (the tests'
    /// pictures); `specialized` for the app's closed-control panels.
    init(app: AppModel, flow: ConnectionFlow, router: SetupRouter, buildTag: String? = BuildTag.current,
         devices: DevicesModel? = nil, specialized: SetupSpecializedPanels? = nil) {
        self.app = app
        main = app.main
        self.flow = flow
        self.router = router
        pages = app.setupPages
        controls = app.setupControls
        band = app.main.band
        self.specialized = specialized ?? .live(app)
        self.buildTag = buildTag
        let transmit = app.main.transmit
        _devices = StateObject(wrappedValue: devices ?? DevicesModel(mirror: app.mirror, commands: app.commands,
                                                          catalogFeed: app.main.catalogFeed,
                                                          thisDeviceId: { [weak transmit] in transmit?.thisDeviceId }))
        _timeOut = StateObject(wrappedValue: TransmitTimeOutModel(settings: app.settings))
    }

    /// The note under the tree, naming the Core.
    static func note(coreName: String?) -> String {
        let core = coreName.map { "the Core, \($0)" } ?? "the Core"
        return "Core settings are shared by every device paired with \(core). Settings marked This phone stay on this phone."
    }

    var body: some View {
        GeometryReader { proxy in
            if SetupSplit.applies(horizontal: widthClass, size: proxy.size) {
                // A full-width iPad: the list on the left, the open page beside it.
                SetupSplitView(router: router, tree: tree) { route in
                    destination(route)
                } footer: {
                    VStack(alignment: .leading, spacing: 10) {
                        Text(Self.note(coreName: main.coreName))
                            .accessibilityIdentifier("setupNote")
                        if let buildTag {
                            Text(BuildTag.label(for: buildTag))
                                .accessibilityIdentifier("SetupBuildTag")
                        }
                    }
                }
            } else {
                oneList
            }
        }
        // Another page opening closes an open pad, sending nothing.
        .onChange(of: router.path) { _, _ in router.pads.close() }
        // The place kept from last time, once the Core's pages say it exists.
        .onChange(of: router.pendingRestore, initial: true) { _, _ in restorePlace() }
        .onChange(of: pages.isCurrent) { _, _ in restorePlace() }
        .onChange(of: pages.categories) { _, _ in restorePlace() }
        // A number row's typed value: its pad at the foot of the tab.
        .valuePads(router.pads)
    }

    private func restorePlace() {
        router.applyRestore(tree: tree, known: pages.isCurrent)
    }

    /// An iPhone, or an iPad window shared narrowly: one list, and each page
    /// slides in over it.
    private var oneList: some View {
        NavigationStack(path: $router.path) {
            SetupPageContainer {
                SetupPanelSection {
                    ForEach(tree) { category in
                        NavigationLink(value: category.opensPage.map(SetupTree.Route.page)
                                       ?? SetupTree.Route.category(category.id)) {
                            SetupRow(title: category.title, detail: category.summary, tag: category.tag)
                        }
                        .buttonStyle(SetupLinkStyle())
                        .accessibilityIdentifier(category.title)
                    }
                } footer: {
                    Text(Self.note(coreName: main.coreName))
                        .accessibilityIdentifier("setupNote")
                }
                if let buildTag {
                    // A test build's name, small at the foot, outside the panels.
                    Text(BuildTag.label(for: buildTag))
                        .font(.footnote)
                        .foregroundStyle(WorkspacePalette.textTertiary)
                        .padding(.horizontal, 6)
                        .accessibilityIdentifier("SetupBuildTag")
                }
            }
            .navigationTitle("Setup")
            .navigationDestination(for: SetupTree.Route.self) { route in
                destination(route)
            }
        }
    }

    /// Display's strip: the router keeps its choice across Display's pages,
    /// and the radio's pans are the fewer of its slices and receivers.
    private var displayStrip: DisplayStripContext {
        DisplayStripContext(scope: $router.displayScope,
                            panLimit: PanLimits.panCount(capabilities: app.mirror.capabilities),
                            isPhone: UIDevice.current.userInterfaceIdiom == .phone)
    }

    /// The tree now: the app's own pages and the ones the Core describes.
    private var tree: [SetupTree.Category] {
        SetupTree.categories(described: pages.categories, order: pages.order, unreadable: pages.unreadable,
                             stackOffered: band.stackOffered, showPaValues: app.paValues.showPage)
    }

    @ViewBuilder
    private func destination(_ route: SetupTree.Route) -> some View {
        switch route {
        case .category(let id):
            if let category = tree.first(where: { $0.id == id }) {
                SetupPageContainer {
                    SetupPanelSection {
                        ForEach(category.pages, id: \.destination) { entry in
                            if let reason = entry.unavailableReason {
                                // Listed greyed with its reason, never left out.
                                SetupRow(title: entry.title, detail: reason, tag: entry.tag, unavailable: true)
                                    .accessibilityIdentifier(entry.title)
                            } else {
                                NavigationLink(value: Self.route(entry.destination)) {
                                    SetupRow(title: entry.title, detail: nil, tag: entry.tag)
                                }
                                .buttonStyle(SetupLinkStyle())
                                .accessibilityIdentifier(entry.title)
                            }
                        }
                    } footer: {
                        if let notice = category.notice {
                            Text(notice)
                                .accessibilityIdentifier("setupCategoryNotice")
                        }
                    }
                }
                .setupPageTitle(category.title)
                .toolbar {
                    ToolbarItem(placement: .topBarTrailing) {
                        SetupTagBadge(tag: category.tag)
                    }
                }
            }
        case .page(let page):
            self.page(page)
        case .described(let category, let page):
            DescribedPage(pages: pages, dispatcher: controls, category: category, pageId: page,
                          specialized: specialized,
                          levelCal: page == LevelCalSection.pageId ? app.levelCal : nil, main: main,
                          displayStrip: category == "display" ? displayStrip : nil)
        case .cfcBands(let category, let control):
            CfcBandsEditor(pages: pages, dispatcher: controls, category: category, controlId: control)
        }
    }

    private static func route(_ destination: SetupTree.Destination) -> SetupTree.Route {
        switch destination {
        case .native(let page):
            return .page(page)
        case .described(let category, let page):
            return .described(category: category, page: page)
        }
    }

    @ViewBuilder
    private func page(_ page: SetupTree.Page) -> some View {
        switch page {
        case .devices:
            DevicesPage(model: devices, main: main, flow: flow)
        case .navigation:
            NavigationPage(settings: app.phoneSettings)
        case .batteryAndSessions:
            BatteryAndSessionsPage(settings: app.phoneSettings, sleepTimer: app.longSession.sleepTimer)
        case .bandStack:
            BandStackSetupPage(model: main.controls(for: .first).bandStack)
        case .audioOnThisPhone:
            AudioOnThisPhonePage(settings: app.phoneSettings, audio: app.audio, quality: app.audioQuality)
        case .displayOnThisPhone:
            DisplayOnThisPhonePage(main: main)
        case .pttButtons:
            PttButtonsPage(timeOut: timeOut)
        case .rotor:
            RotorSetupPage(model: main.rotor)
        case .dataUse:
            DataUsePage(settings: app.phoneSettings, meter: app.longSession.meter)
        case .coreLogs:
            CoreLogsPage(log: app.coreLog)
        case .dsrSettings:
            DsrSetupPage(model: app.dsrSettings, openRecordings: { app.phoneNavigation?.openRecordings() },
                         openRecordingSettings: { app.phoneNavigation?.openPage(.recordingSettings) })
        case .recordingSettings:
            RecordingSettingsPage(model: app.recordingSettings,
                                  openRecordings: { app.phoneNavigation?.openRecordings() },
                                  phone: app.phoneSettings)
        case .logbook:
            LogbookSettingsPage(model: app.logbookSettings, settings: app.phoneSettings)
                .setupPageTitle(LogbookSettingsPage.title, wraps: true)
                .toolbarColorScheme(.dark, for: .navigationBar)
        case .about:
            AboutAppPage(buildTag: buildTag)
        }
    }
}
