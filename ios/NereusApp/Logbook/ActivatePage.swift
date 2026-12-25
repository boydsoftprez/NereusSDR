// NereusSDR for iOS: Logbook, Activate: a park or a summit from Start to the file for POTA or SOTA, with no signal needed
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusModels
import SwiftUI

/// Counts toward 10 contacts from a park or 4 different callsigns from a
/// summit, then finishes with the share sheet (design section 9.1).
struct ActivatePage: View {
    let study: LogStudyModel
    @Bindable var model: ActivationModel
    let open: (ToolsTab.Page) -> Void
    var logContact: (() -> Void)?
    /// Under the count; on an iPad they are beside it.
    var listsContacts = true
    @State private var spot: SpotModel?
    @FocusState private var typing: Bool
    @Environment(\.dynamicTypeSize) private var type

    static let offlineText = "Spotting needs a signal. Logging does not."

    init(study: LogStudyModel, open: @escaping (ToolsTab.Page) -> Void, logContact: (() -> Void)? = nil,
         listsContacts: Bool = true) {
        self.study = study
        model = study.activations
        self.open = open
        self.logContact = logContact
        self.listsContacts = listsContacts
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            LogbookChrome.Side {
                program("Park (POTA)", .pota)
                program("Summit (SOTA)", .sota)
            }
            if let activation = model.latest(model.program), activation.end == nil {
                TimelineView(.periodic(from: .now, by: 30)) { time in
                    running(activation, at: time.date)
                }
            } else {
                starting
            }
            if let problem = model.problem {
                Text(verbatim: problem)
                    .logbookFont(14)
                    .foregroundStyle(ConnectChrome.warn)
                    .fixedSize(horizontal: false, vertical: true)
                    .accessibilityIdentifier("activate.problem")
            }
        }
        .task(id: model.readKey) { await model.read() }
        .task { await study.look() }
        .sheet(item: $model.shared, onDismiss: model.removeShared) { shared in
            ActivationShare(shared: shared)
        }
        .sheet(item: $spot) { SpotSheet(model: $0, spots: study.spots) }
    }

    private func program(_ title: String, _ program: LogActivation.Program) -> some View {
        let chosen = model.program == program, runs = model.running.contains { $0.program == program }
        return Button {
            typing = false
            model.typed = ""
            model.program = program
        } label: {
            Text(title + (runs ? " \u{00B7} on" : ""))
                .logbookFont(14, .semibold)
                .frame(maxWidth: .infinity, minHeight: 44)
        }
        .buttonStyle(WorkspaceButtonStyle(chosen ? .glass : .raised))
        .accessibilityAddTraits(chosen ? .isSelected : [])
        .accessibilityIdentifier("activate.\(program.rawValue)")
    }

    // MARK: Before

    private var isPark: Bool { model.program == .pota }

    @ViewBuilder
    private var starting: some View {
        VStack(alignment: .leading, spacing: 4) {
            LogbookChrome.Heading(text: isPark ? "Park" : "Summit")
            LogbookChrome.Side {
                TextField(isPark ? "US-0001" : "W4C/EM-001", text: $model.typed)
                    .logbookFont(16, .regular, .monospaced)
                    .foregroundStyle(ChromeColours.text)
                    .textInputAutocapitalization(.characters)
                    .autocorrectionDisabled()
                    .submitLabel(.done)
                    .focused($typing)
                    .padding(.horizontal, 12)
                    .frame(minHeight: 44)
                    .workspaceInset()
                    .accessibilityLabel(isPark ? "Park" : "Summit")
                    .accessibilityIdentifier("activate.reference")
                TextField("Grid", text: $model.grid)
                    .logbookFont(16, .regular, .monospaced)
                    .foregroundStyle(ChromeColours.text)
                    .textInputAutocapitalization(.characters)
                    .autocorrectionDisabled()
                    .submitLabel(.done)
                    .focused($typing)
                    .padding(.horizontal, 8)
                    .frame(maxWidth: type.isAccessibilitySize ? .infinity : 84, minHeight: 44)
                    .workspaceInset()
                    .accessibilityLabel("Your grid square there")
                    .accessibilityHint("Such as EM85aa. You can leave it empty.")
                    .accessibilityIdentifier("activate.grid")
                Button {
                    typing = false
                    Task { await model.start() }
                } label: {
                    Text("Start")
                        .logbookFont(15, .semibold)
                        .padding(.horizontal, 18)
                        .frame(minHeight: 44)
                }
                .buttonStyle(WorkspaceButtonStyle(.litGreen))
                .disabled(model.startReason != nil || !model.canStart)
                .accessibilityIdentifier("activate.start")
            }
            LogbookChrome.Reason(text: model.startReason ?? ((isPark ? "Enter a park such as US-0001. Put a comma between two parks."
                : "Enter a summit such as W4C/EM-001.") + " Your grid square there goes in each contact. You can leave it empty."))
        }
        nearby
        Text("Works with no signal. \(isPark ? "Ten contacts" : "Four different callsigns") make it count.")
            .logbookFont(14)
            .foregroundStyle(ChromeColours.textDim)
            .fixedSize(horizontal: false, vertical: true)
        if let shown = model.shown[model.program], let end = shown.activation.end {
            finished(shown, end)
        }
    }

    private var nearby: some View {
        VStack(alignment: .leading, spacing: 4) {
            LogbookChrome.Heading(text: "Near you")
            let near = study.nearby.settings.logSuggestNearby ? study.nearby.near[model.program] ?? [] : []
            if !near.isEmpty {
                SpotHubPage.Card {
                    VStack(spacing: 0) {
                        ForEach(near) { one in
                            if one != near.first {
                                SpotHubPage.Line()
                            }
                            row(one)
                        }
                    }
                }
            }
            if let reason = study.nearby.reason(model.program) {
                LogbookChrome.Reason(text: reason)
                    .accessibilityIdentifier("activate.nearby.reason")
            }
        }
    }

    private func row(_ one: NearbyPlaces.Near) -> some View {
        Button {
            typing = false
            model.typed = one.reference
        } label: {
            VStack(alignment: .leading, spacing: 2) {
                Text(verbatim: one.reference)
                    .logbookFont(16, .bold, .monospaced)
                    .foregroundStyle(ChromeColours.textBright)
                Text(verbatim: [one.name, one.distanceText].filter { !$0.isEmpty }.joined(separator: " \u{00B7} "))
                    .logbookFont(13)
                    .foregroundStyle(ChromeColours.textDim)
                    .multilineTextAlignment(.leading)
            }
            .frame(maxWidth: .infinity, minHeight: 44, alignment: .leading)
            .padding(.horizontal, 12)
            .padding(.vertical, 6)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityHint("Fills in the \(isPark ? "park" : "summit")")
        .accessibilityIdentifier("activate.near.\(one.reference)")
    }

    private func finished(_ shown: ActivationModel.Shown, _ end: Date) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            LogbookChrome.Heading(text: "Last one")
            Text(verbatim: "\(shown.activation.reference) finished on \(LogActivations.day(end)), with \(LogbookText.contacts(shown.progress.contacts)).")
                .logbookFont(14)
                .foregroundStyle(ChromeColours.text)
                .fixedSize(horizontal: false, vertical: true)
                .accessibilityIdentifier("activate.finished")
            LogbookChrome.Wide(title: "Share the file again", reason: shown.contacts.isEmpty ? LogActivations.nothingText : nil,
                               identifier: "activate.share") { Task { await model.share(model.program) } }
        }
    }

    // MARK: On the air

    @ViewBuilder
    private func running(_ activation: LogActivation, at time: Date) -> some View {
        let shown = model.shown[activation.program].flatMap { $0.activation.id == activation.id ? $0 : nil }
        let progress = shown?.progress ?? LogActivations.Progress(needed: activation.program.needed)
        VStack(alignment: .leading, spacing: 12) {
            SpotHubPage.Card {
                VStack(alignment: .leading, spacing: 12) {
                    LogbookChrome.Side(spacing: 16) {
                        Ring(count: progress.on(time).counted, needed: progress.needed)
                        summary(activation, progress, time)
                    }
                    ForEach(ActivationModel.words(progress, activation, now: time), id: \.self) { words in
                        Text(verbatim: words)
                            .logbookFont(13)
                            .foregroundStyle(ChromeColours.textDim)
                            .fixedSize(horizontal: false, vertical: true)
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(16)
            }
            if let logContact {
                LogbookChrome.Wide(title: "Log a contact", look: .litGreen, identifier: "activate.log", action: logContact)
            }
            LogbookChrome.Side(alignment: .top) {
                LogbookChrome.Wide(title: "Spot myself", reason: study.logbook.noSignal ? Self.offlineText : nil,
                                   identifier: "activate.spot") { spot = study.spotMyself(activation, shown?.contacts.first) }
                LogbookChrome.Wide(title: "Finish", identifier: "activate.finish") {
                    Task { await model.finish(activation.program) }
                }
            }
            if listsContacts, let contacts = shown?.contacts, !contacts.isEmpty {
                ContactCard(contacts: contacts) { open(.logbookStation(call: $0.call, contact: $0.uid)) }
            }
        }
    }

    private func summary(_ activation: LogActivation, _ progress: LogActivations.Progress, _ time: Date) -> some View {
        let left = progress.needed - progress.on(time).counted, minutes = Int(time.timeIntervalSince(activation.start) / 60)
        return VStack(alignment: .leading, spacing: 4) {
            Text(verbatim: activation.reference.replacingOccurrences(of: ",", with: ", "))
                .logbookFont(20, .bold, .monospaced)
                .foregroundStyle(ChromeColours.textBright)
                .accessibilityIdentifier("activate.at")
            Text(left > 0 ? "\(left) more to go" : "Activated")
                .logbookFont(15, .semibold)
                .foregroundStyle(left > 0 ? WorkspacePalette.amberText : WorkspacePalette.litGreenText)
                .accessibilityIdentifier("activate.left")
            Text(verbatim: (minutes < 1 ? "Just started" : "\(minutes) min on the air")
                + (activation.grid.isEmpty ? "" : " \u{00B7} \(activation.grid)"))
                .logbookFont(14)
                .foregroundStyle(ChromeColours.textDim)
        }
        .fixedSize(horizontal: false, vertical: true)
    }

    private struct Ring: View {
        let count: Int
        let needed: Int

        var body: some View {
            let done = count >= needed
            ZStack {
                Circle().stroke(WorkspacePalette.rgb(0x1F1F23), lineWidth: 10)
                Circle().trim(from: 0, to: min(1, Double(count) / Double(needed)))
                    .stroke(WorkspacePalette.rgb(done ? 0x4CAF6A : 0xD8A55F), style: StrokeStyle(lineWidth: 10, lineCap: .round))
                    .rotationEffect(.degrees(-90))
                    .opacity(count > 0 ? 1 : 0)
                VStack(spacing: 0) {
                    Text("\(count)")
                        .font(.system(size: 34, weight: .bold))
                        .foregroundStyle(ChromeColours.textBright)
                    Text("of \(needed)")
                        .font(.system(size: 13))
                        .foregroundStyle(ChromeColours.textDim)
                }
                .minimumScaleFactor(0.5)
                .lineLimit(1)
                .padding(14)
            }
            .padding(5)
            .frame(width: 114, height: 114)
            .accessibilityElement(children: .ignore)
            .accessibilityLabel("\(count) of \(needed)")
            .accessibilityIdentifier("activate.count")
        }
    }
}

/// The system's share sheet with the files, and what to know about them over it.
private struct ActivationShare: View {
    let shared: ActivationModel.Shared

    var body: some View {
        VStack(spacing: 0) {
            if let note = shared.note {
                LogbookChrome.Notice(title: nil, text: note, identifier: "activate.share.note")
                    .padding([.horizontal, .top], 16)
            }
            ShareSheet(urls: shared.urls)
        }
        .background(ConnectChrome.sheetFill.ignoresSafeArea())
        .environment(\.colorScheme, .dark)
        .presentationDetents([.medium, .large])
    }
}
