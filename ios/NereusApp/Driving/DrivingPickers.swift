// NereusSDR for iOS: the Driving tab's four pages of large buttons: choose a band, a mode, a slice or the tuning step
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusBand
import NereusMirror
import NereusModels
import SwiftUI

/// "Band" (R-IOS-65): one button for each band the Core offers, in its
/// order, the slice in view's lit. What a tap does is ``DrivingModel/pickBand(_:)``.
struct DrivingBandPage: View {
    @ObservedObject var main: MainScreenModel
    @ObservedObject var model: DrivingModel
    private let linkUp: Bool

    init(main: MainScreenModel, model: DrivingModel, linkUp: Bool = true) {
        self.main = main
        self.model = model
        self.linkUp = linkUp
    }

    var body: some View {
        DrivingBandPicks(model: model, station: model.station, sheet: main.controls(for: main.toolbarPan).sheet,
                         linkUp: linkUp)
    }
}

private struct DrivingBandPicks: View {
    @ObservedObject var model: DrivingModel
    @ObservedObject var station: DrivingStation
    @ObservedObject var sheet: PanSheetModel
    let linkUp: Bool

    private var bands: (buttons: [PanSheetModel.BandButton], enabled: Bool) {
        switch sheet.bandGrid {
        case .buttons(let buttons, let enabled): (buttons, enabled)
        case .needsNewerCore: ([], false)
        }
    }

    var body: some View {
        let bands = bands
        let reason = !linkUp ? DrivingPickerLayout.noLinkText
            : station.inView?.ownerLine ?? (bands.enabled ? nil : sheet.bandUnavailableReason)
        DrivingWordPicks(title: "Band", model: model, reason: reason, picks: bands.buttons.map { button in
            DrivingWordPicks.Pick(id: button.id, words: DrivingRoadPage.bandText(button.label), lit: button.lit,
                                  identifier: "drivingBandPick.\(button.label)") { model.pickBand(button.id) }
        })
    }
}

/// "Mode" (R-IOS-65): one button for each mode the Core offers, in its
/// order, the slice in view's lit. What a tap does is ``DrivingModel/pickMode(_:)``.
struct DrivingModePage: View {
    @ObservedObject var main: MainScreenModel
    @ObservedObject var model: DrivingModel
    private let linkUp: Bool

    init(main: MainScreenModel, model: DrivingModel, linkUp: Bool = true) {
        self.main = main
        self.model = model
        self.linkUp = linkUp
    }

    var body: some View {
        DrivingModePicks(model: model, station: model.station, slices: model.station.slices, linkUp: linkUp)
    }
}

private struct DrivingModePicks: View {
    @ObservedObject var model: DrivingModel
    @ObservedObject var station: DrivingStation
    /// Its catalogue holds the modes.
    @ObservedObject var slices: BandSlicesModel
    let linkUp: Bool

    var body: some View {
        let entry = station.inView
        let modes = slices.catalog?.offeredModes ?? []
        // NORA V2, PACE V1 and MONDRIAN on a Core from before them, greyed.
        let missing = modes.isEmpty ? [] : slices.catalog?.missingVoiceModes ?? []
        let reason = !linkUp ? DrivingPickerLayout.noLinkText
            : entry == nil ? DrivingTuning.noSliceText
            : entry?.ownerLine ?? (modes.isEmpty ? CatalogFeed.needsNewerCoreText : nil)
        DrivingWordPicks(title: "Mode", model: model, reason: reason,
                         note: missing.isEmpty ? nil : "Update the Core to use the grayed modes.",
                         picks: (modes + missing).map { mode in
            DrivingWordPicks.Pick(id: mode.id, words: ModePicker.displayLabel(mode.label),
                                  spoken: ModePicker.spokenLabel(mode.label), lit: entry?.mode == mode.id,
                                  reason: missing.contains(mode) ? VoiceModeNames.needsCoreUpdate(modeId: mode.id) : nil,
                                  identifier: "drivingModePick.\(mode.label)") { model.pickMode(mode.id) }
        })
    }
}

/// "Step" (R-IOS-64): one button for each of the Core's tuning steps, the
/// slice in view's lit. What a tap does is ``DrivingModel/pickStep(_:)``.
struct DrivingStepPage: View {
    @ObservedObject var main: MainScreenModel
    @ObservedObject var model: DrivingModel
    private let linkUp: Bool

    init(main: MainScreenModel, model: DrivingModel, linkUp: Bool = true) {
        self.main = main
        self.model = model
        self.linkUp = linkUp
    }

    var body: some View {
        DrivingStepPicks(model: model, station: model.station, tuning: main.controls(for: main.toolbarPan).tuning,
                         slices: model.station.slices, linkUp: linkUp)
    }
}

private struct DrivingStepPicks: View {
    @ObservedObject var model: DrivingModel
    @ObservedObject var station: DrivingStation
    let tuning: BandTuningModel
    /// Its catalogue holds the steps.
    @ObservedObject var slices: BandSlicesModel
    let linkUp: Bool

    var body: some View {
        let entry = station.inView
        let reason = !linkUp ? DrivingPickerLayout.noLinkText
            : entry == nil ? DrivingTuning.noSliceText
            : entry?.ownerLine ?? (tuning.stepsAvailable ? nil : ConnectionFlow.needsNewerCoreText)
        DrivingWordPicks(title: "Step", model: model, reason: reason, picks: tuning.steps.map { step in
            DrivingWordPicks.Pick(id: Int(step.hz), words: step.label, lit: entry?.stepHz == step.hz,
                                  identifier: "drivingStepPick.\(Int(step.hz))") { model.pickStep(step.hz) }
        })
    }
}

/// A page of buttons with a word or two on each, all in one size of text.
private struct DrivingWordPicks: View {
    struct Pick: Identifiable {
        let id: Int
        let words: String
        /// What VoiceOver says for them, where it is not the words themselves.
        var spoken: String?
        let lit: Bool
        /// Why this one alone cannot act; nil when it can.
        var reason: String?
        let identifier: String
        let act: @MainActor () -> Void
    }

    let title: String
    let model: DrivingModel
    /// Why none of them can act now; nil when they can.
    let reason: String?
    /// Words under the buttons while the others can act: why some cannot.
    var note: String?
    let picks: [Pick]

    var body: some View {
        DrivingPickerPage(title: title, model: model, note: reason ?? note, count: picks.count,
                          lit: picks.firstIndex(where: \.lit), sizes: DrivingPickerLayout.words) { index, size, measures in
            let pick = picks[index]
            let points = DrivingPickerLayout.points(min(measures.large ? 50 : 30, size.height * 0.6), weight: .bold,
                                                    fitting: picks.map(\.words), in: size.width - 16)
            Button(action: pick.act) {
                Text(pick.words)
                    .font(.system(size: points, weight: .bold).monospacedDigit())
                    .lineLimit(1)
                    .minimumScaleFactor(0.6)
                    .padding(.horizontal, 6)
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
                    .contentShape(Rectangle())
            }
            .buttonStyle(WorkspaceButtonStyle(pick.lit ? .glass : .raised, radius: WorkspacePalette.panelRadius))
            .disabled(reason != nil || pick.reason != nil)
            .accessibilityLabel(pick.spoken ?? pick.words)
            .accessibilityAddTraits(pick.lit ? .isSelected : [])
            .accessibilityHint(reason ?? pick.reason ?? "")
            .accessibilityIdentifier(pick.identifier)
        }
    }
}

/// "Switch slice" (R-IOS-65): every slice this phone controls, on every open
/// pan, the one in view lit, and "New slice" after them. What a tap does is
/// ``DrivingModel/pickSlice(_:)`` and ``DrivingModel/addSlice()``.
struct DrivingSlicePage: View {
    @ObservedObject var main: MainScreenModel
    @ObservedObject var model: DrivingModel
    private let linkUp: Bool

    init(main: MainScreenModel, model: DrivingModel, linkUp: Bool = true) {
        self.main = main
        self.model = model
        self.linkUp = linkUp
    }

    var body: some View {
        DrivingSlicePicks(model: model, station: model.station, sheet: main.controls(for: main.toolbarPan).sheet,
                          radio: main.radioName, linkUp: linkUp)
    }
}

private struct DrivingSlicePicks: View {
    @ObservedObject var model: DrivingModel
    @ObservedObject var station: DrivingStation
    @ObservedObject var sheet: PanSheetModel
    let radio: String?
    let linkUp: Bool

    var body: some View {
        let entries = station.controlled
        DrivingPickerPage(title: "Switch slice", model: model, note: model.note, closeNote: { model.dismissNote() },
                          count: entries.count + 1, lit: entries.firstIndex { $0.id == station.inView?.id },
                          sizes: DrivingPickerLayout.slices) { index, size, measures in
            if index < entries.count {
                slice(entries[index], all: entries, size: size, look: DrivingPickerLayout.SliceTile(measures))
            } else {
                newSlice(measures)
            }
        }
    }

    private func slice(_ entry: BandSlicesModel.Entry, all: [BandSlicesModel.Entry], size: CGSize,
                       look: DrivingPickerLayout.SliceTile) -> some View {
        let lit = entry.id == station.inView?.id
        let band = station.slices.catalog?.bands?.first { $0.id == entry.band }
            .map { DrivingRoadPage.bandText($0.label) } ?? "--"
        let points = DrivingPickerLayout.points(look.frequency, weight: .heavy, fitting: all.map(\.slice.frequencyText),
                                                in: size.width - 2 * look.side - look.badge - look.gap)
        return Button {
            model.pickSlice(entry.id)
        } label: {
            HStack(spacing: look.gap) {
                DrivingSliceBadge(slice: entry.slice, size: look.badge, points: look.badge * 0.67)
                    .clipShape(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                VStack(alignment: .leading, spacing: DrivingPickerLayout.SliceTile.lineGap) {
                    Text(entry.slice.frequencyText)
                        .font(.system(size: points, weight: .heavy).monospacedDigit())
                        .tracking(points * -0.03)
                        .fixedSize()
                        .frame(height: points)
                    HStack(spacing: 14) {
                        Text(band)
                        Text(entry.modeLabel)
                            .foregroundStyle(ChromeColours.textDim)
                    }
                    .font(.system(size: look.words, weight: .semibold))
                    .frame(height: look.wordsHeight)
                }
                .foregroundStyle(ChromeColours.textBright)
                .lineLimit(1)
                Spacer(minLength: 0)
            }
            .padding(.horizontal, look.side)
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            .contentShape(Rectangle())
        }
        .buttonStyle(WorkspaceButtonStyle(lit ? .glass : .raised, radius: WorkspacePalette.panelRadius))
        .disabled(!linkUp)
        .accessibilityLabel("Slice \(entry.slice.letter), \(entry.slice.frequencyText), "
            + (band == "--" ? "" : band + ", ") + entry.modeLabel)
        .accessibilityAddTraits(lit ? .isSelected : [])
        .accessibilityIdentifier("drivingSlicePick.\(entry.slice.letter)")
    }

    private func newSlice(_ measures: DrivingRoadLayout.Measures) -> some View {
        let reason = !linkUp ? DrivingPickerLayout.noLinkText
            : sheet.addSliceOnPanReason(radio: radio) ?? (model.addingSlice ? "Adding a slice" : nil)
        return Button {
            model.addSlice()
        } label: {
            VStack(spacing: 4) {
                Text("+ New slice")
                    .font(.system(size: measures.large ? 40 : 28, weight: .bold))
                    .lineLimit(1)
                Text(reason ?? "On another band")
                    .font(.system(size: measures.large ? 24 : 18, weight: .semibold))
                    .foregroundStyle(ChromeColours.textDim)
                    .multilineTextAlignment(.center)
                    .lineLimit(2)
            }
            .minimumScaleFactor(0.6)
            .padding(.horizontal, 10)
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            .contentShape(Rectangle())
        }
        .buttonStyle(WorkspaceButtonStyle(.raised, radius: WorkspacePalette.panelRadius))
        .disabled(reason != nil)
        .accessibilityLabel("New slice")
        .accessibilityHint(reason ?? "On another band")
        .accessibilityIdentifier("drivingNewSlice")
    }
}

// MARK: The page

/// A title, Close, and large buttons that fill the page. More than fit
/// scroll, and the page opens with the lit one on the screen.
private struct DrivingPickerPage<Tile: View>: View {
    let title: String
    let model: DrivingModel
    /// Words under the buttons: why they are grayed, or what the Core refused.
    let note: String?
    var closeNote: (() -> Void)?
    let count: Int
    let lit: Int?
    let sizes: DrivingPickerLayout
    @ViewBuilder let tile: (_ index: Int, _ size: CGSize, _ measures: DrivingRoadLayout.Measures) -> Tile

    var body: some View {
        GeometryReader { proxy in
            let measures = DrivingRoadLayout.Measures(proxy.size)
            VStack(spacing: measures.gap) {
                header
                GeometryReader { room in
                    grid(measures, sizes.tile(count: count, room: room.size, measures: measures))
                }
                if let note {
                    DrivingNoteCard(text: note, close: closeNote)
                }
            }
            .padding(measures.margins)
        }
    }

    /// A button's own name to scroll to, unlike any row's.
    private static func place(_ index: Int) -> String {
        "pick \(index)"
    }

    private var header: some View {
        HStack {
            Text(title)
                .font(.system(size: 22, weight: .bold))
                .foregroundStyle(ChromeColours.textBright)
                .accessibilityAddTraits(.isHeader)
            Spacer(minLength: 10)
            Button {
                model.close()
            } label: {
                Text("Close")
                    .font(.system(size: 15, weight: .bold))
                    .padding(.horizontal, 16)
                    .frame(height: DrivingTopRow.height)
                    .contentShape(Rectangle())
            }
            .buttonStyle(WorkspaceButtonStyle(.raised))
            .accessibilityIdentifier("drivingPageClose")
        }
        .frame(height: DrivingTopRow.height)
    }

    private func grid(_ measures: DrivingRoadLayout.Measures, _ size: CGSize) -> some View {
        let columns = sizes.columns(count, measures)
        let gap = measures.buttonGap
        return ScrollViewReader { reader in
            ScrollView {
                VStack(spacing: gap) {
                    ForEach(0..<DrivingPickerLayout.rows(count, columns), id: \.self) { row in
                        HStack(spacing: gap) {
                            ForEach(row * columns..<min((row + 1) * columns, count), id: \.self) { index in
                                tile(index, size, measures)
                                    .frame(width: size.width, height: size.height)
                                    .id(Self.place(index))
                            }
                        }
                        .frame(maxWidth: .infinity, alignment: .leading)
                    }
                }
            }
            .scrollBounceBehavior(.basedOnSize)
            .onAppear {
                if let lit {
                    reader.scrollTo(Self.place(lit), anchor: .center)
                }
            }
        }
    }
}

/// How large the buttons of a page are.
struct DrivingPickerLayout {
    let columnsUpright: Int
    /// Sideways, and for the slices on every iPad.
    let columnsWide: Int
    let wideOnEveryIPad: Bool
    /// The lowest and the highest a button may be.
    let least: @Sendable (DrivingRoadLayout.Measures) -> CGFloat
    let most: @Sendable (DrivingRoadLayout.Measures) -> CGFloat

    static let noLinkText = "No link"

    /// Bands, modes and steps.
    static let words = DrivingPickerLayout(
        columnsUpright: 3, columnsWide: 4, wideOnEveryIPad: false,
        least: { $0.sideways && !$0.large ? DrivingRoadLayout.smallestButtonSideways : DrivingRoadLayout.smallestButton },
        most: { _ in .infinity })
    static let slices = DrivingPickerLayout(
        columnsUpright: 1, columnsWide: 2, wideOnEveryIPad: true,
        least: { SliceTile($0).height }, most: { $0.large ? 330 : 210 })

    /// Past sixteen buttons a phone on its side takes one column more, so that all of them stay in reach without scrolling.
    func columns(_ count: Int, _ measures: DrivingRoadLayout.Measures) -> Int {
        if columnsWide == 4, count > 16, measures.sideways, !measures.large {
            return columnsWide + 1
        }
        return measures.sideways || (wideOnEveryIPad && measures.large) ? columnsWide : columnsUpright
    }

    static func rows(_ count: Int, _ columns: Int) -> Int {
        (count + columns - 1) / columns
    }

    /// One button's size: all of them fill `room`, between the lowest and the highest.
    func tile(count: Int, room: CGSize, measures: DrivingRoadLayout.Measures) -> CGSize {
        let columns = columns(count, measures)
        let rows = max(Self.rows(count, columns), 1)
        let gap = measures.buttonGap
        func each(_ whole: CGFloat, _ parts: Int) -> CGFloat {
            max(((whole - gap * CGFloat(parts - 1)) / CGFloat(parts)).rounded(.down), 0)
        }
        return CGSize(width: each(room.width, columns),
                      height: max(least(measures), min(most(measures), each(room.height, rows))))
    }

    /// `points`, or fewer where the widest of `texts` would not fit `width`.
    static func points(_ points: CGFloat, weight: UIFont.Weight, fitting texts: [String], in width: CGFloat) -> CGFloat {
        var size = points.rounded(.down)
        while size > 8 {
            let font = UIFont.monospacedDigitSystemFont(ofSize: size, weight: weight)
            guard texts.contains(where: { ($0 as NSString).size(withAttributes: [.font: font]).width > width }) else {
                break
            }
            size -= 1
        }
        return size
    }

    /// What stands on a slice's button, and how large.
    struct SliceTile {
        static let lineGap: CGFloat = 6

        let badge: CGFloat
        let frequency: CGFloat
        /// The band and the mode.
        let words: CGFloat
        let side: CGFloat
        let gap: CGFloat
        private let edge: CGFloat

        init(_ measures: DrivingRoadLayout.Measures) {
            if measures.large {
                (badge, frequency, words, side, gap, edge) = (76, 64, 30, 18, 18, 14)
            } else if measures.sideways {
                (badge, frequency, words, side, gap, edge) = (56, 44, 22, 14, 14, 4)
            } else if measures.narrow {
                (badge, frequency, words, side, gap, edge) = (54, 44, 21, 11, 11, 8)
            } else {
                (badge, frequency, words, side, gap, edge) = (62, 54, 25, 14, 14, 8)
            }
        }

        var wordsHeight: CGFloat { (words * 1.2).rounded(.up) }

        /// The lowest button they fit on.
        var height: CGFloat { max(badge, frequency + Self.lineGap + wordsHeight) + 2 * edge }
    }
}
