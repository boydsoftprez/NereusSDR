// NereusSDR for iOS: what transmit puts over the waterfall: the keyed gauges, and the Core's refusals and stops
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-19: iPhone Roundtable ruler and listener reports. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-24: Roundtable plan Task 17, the gauges' foot told to the band,
// so the Roundtable sheet drops below them. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-17: PR 808 design calls, the keyed gauges know zoom sits left of
//   the time strip on a sideways phone. J.J. Boyd (KG4VCF), AI-assisted
//   via Claude Code.
// 2026-12-23: Station logbook plan Task 34, the gauges go beside the logging card on an iPad.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-28: the card says plainly that the phone is checking the radio
//   stopped, and a key refused until its slice is chosen has a button that
//   chooses it. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-28: the card stays whole above the tab bar and off PTT, with its
//   button beside the words where the height is short. J.J. Boyd (KG4VCF),
//   AI-assisted via Claude Code.

import Foundation
import NereusBand
import NereusLink
import NereusModels
import SwiftUI

/// The keyed view's gauges on the waterfall (spec section 5.1 item 7, D14):
/// Radio/Amp/Tuner/Custom tabs and three individually replaceable gauges
/// (JJ, 2026-10-03), defaulting to RF power, SWR and mic level on Radio.
/// Choices stay on this phone; the overlay is visible only for its own key.
/// Below them, or alone
/// while unkeyed, the band says what the Core said of this phone's
/// transmit: a refusal in red with the fix it offers, a stop in amber, the
/// Core's reason for a tap while another device holds transmit, and after
/// a lost link that the Core stops on its own.
struct KeyedOverlay: View {
    @ObservedObject var transmit: TransmitModel
    @ObservedObject var accessories: AccessoriesModel
    @ObservedObject var keyedMeters: KeyedMetersModel
    /// Take transmit, for a refusal that offers it.
    var take: TransmitTakeModel? = nil
    let meters: StationCatalog.Meters?
    let showsStrip: Bool
    /// The spectrum's share of the band, the pan's split.
    var spectrumShare: CGFloat = BandLayout.spectrumShare
    let sideways: Bool
    /// What the band column has out on the band (the column, and its open
    /// pill or menu), in the band's points: the gauges keep right of what
    /// reaches their height (R-IOS-58, spec DC8).
    var avoid: [CGRect] = []
    /// Where the PTT sits when the column moved it (``BandColumnLayout``):
    /// the gauges go above it when there is no room beside the column.
    var movedPtt: CGRect?
    /// The moved PTT is held where transmitting began (``PttLatch``): the
    /// gauges go beside it, narrowed to fit if they must.
    var heldPtt = false
    /// The phone's rounded edges sideways, which narrowed gauges keep inside.
    var leadingInset: CGFloat = 0
    var trailingInset: CGFloat = 0
    /// The tuning dial on the band (off with no tuning), whose knob or
    /// thumbwheel and zoom the gauges beside a held PTT keep clear of.
    var dialKind: DialKind = .off
    /// A phone held sideways with the recorder's strip: zoom sits left of it.
    var zoomBesideStrip = false
    /// The iPad's entry card on the band, or null: the gauges go right of it
    /// where it is in their place, narrowed to fit if they must.
    var card = CGRect.null
    /// Told where the keyed gauges end on the band while keyed, and nil
    /// once unkeyed: the Roundtable sheet drops below them (spec 11.3, U3).
    var gaugesFoot: ((CGFloat?) -> Void)?
    var reportObstacles: (([CGRect]) -> Void)? = nil

    static let gaugesWidth: CGFloat = 330
    /// The narrowest the gauges go beside a held PTT: four tabs of 44 points
    /// 4 apart, inside the panel's 8 point sides, so every target keeps 44
    /// points (the manager's ruling, 2026-10-25, for JJ's veto).
    nonisolated static let gaugesNarrowest: CGFloat = 4 * 44 + 3 * 4 + 2 * 8
    /// The reasons under the gauges, which scroll: their usual height, and
    /// the least they keep (about a line) when the gauges are cut to fit
    /// over a PTT. Only the reasons give way, so every tab and gauge keeps
    /// its 44 point target (the controller's ruling for JJ's veto).
    static func reasonsHeight(sideways: Bool) -> CGFloat { sideways ? 40 : 64 }
    static let reasonsLeast: CGFloat = 18

    /// The keyed gauges' height with the reasons under them, which most stations have.
    static func usualHeight(sideways: Bool) -> CGFloat { (sideways ? 104 : 154) + 4 + reasonsHeight(sideways: sideways) }

    /// The gauges' top: under the spectrum, or higher where the band is low.
    private static func top(usual: CGFloat, height: CGFloat, bandSize: CGSize, sideways: Bool) -> CGFloat {
        let bottom = sideways ? bandSize.height : PttButton.frame(bandSize: bandSize, leadingInset: 0).minY - 8
        return min(usual, max(0, bottom - height))
    }

    /// Where the gauges come while keyed with nothing of the logbook open, for the entry card to leave them room.
    static func usualFrame(bandSize: CGSize, waterfallTop: CGFloat, sideways: Bool, avoid: [CGRect], movedPtt: CGRect?) -> CGRect {
        let height = usualHeight(sideways: sideways)
        let place = BandColumnLayout.keyedPlace(top: top(usual: waterfallTop + (sideways ? 14 : 8), height: height, bandSize: bandSize,
                                                         sideways: sideways),
                                                height: height, bandWidth: bandSize.width, needed: gaugesWidth, avoid: avoid, ptt: movedPtt)
        let region = bandSize.width - place.leading - place.trailing, width = min(gaugesWidth, max(0, region - 20))
        return CGRect(x: place.leading + (place.alignLeading ? 10 : (region - width) / 2), y: place.top, width: width, height: height)
    }

    @State private var editingSlot: Int?
    @State private var panelHeight: CGFloat = 0
    @State private var suppressTapUntil: TimeInterval = 0
    @Environment(\.dynamicTypeSize) private var textSize
    @Environment(\.uprightBandWidth) private var uprightWidth

    private var availability: KeyedMeterAvailability {
        KeyedMeterReadings.availability(transmit: transmit, accessories: accessories)
    }
    private var page: KeyedMeterPage { keyedMeters.settings.displayPage(availability: availability) }

    var body: some View {
        GeometryReader { proxy in
            let layout = BandLayout(size: proxy.size, scale: 1, showsStrip: showsStrip, spectrumShare: spectrumShare)
            let usualTop = layout.waterfall.minY + (sideways ? 14 : 8)
            let height = panelHeight > 0 ? panelHeight : sideways ? 104 : 154
            let bottom = sideways ? proxy.size.height : PttButton.frame(bandSize: proxy.size, leadingInset: 0).minY - 8
            let keyed = transmit.ptt.transmitting
            // Alone, the notice card ends above the tab bar sideways, and above PTT upright.
            let cardFoot = sideways ? proxy.size.height - 6 : bottom
            let keyedTop = keyed
                ? Self.top(usual: usualTop, height: height, bandSize: proxy.size, sideways: sideways)
                : min(usualTop, max(0, cardFoot - height))
            let usual = Self.usualFrame(bandSize: proxy.size, waterfallTop: layout.waterfall.minY, sideways: sideways, avoid: avoid,
                                        movedPtt: movedPtt)
            let controls = DialLayer.controlFrames(kind: dialKind, waterfall: layout.waterfall, sideways: sideways,
                                                   trailingInset: trailingInset, uprightWidth: uprightWidth,
                                                   besideStrip: zoomBesideStrip)
            let moved = transmit.ptt.transmitting
                ? LogCardPlace.metersMoved(usual, by: card, width: proxy.size.width, controls: controls) : nil
            // What the reasons can give up for the gauges to fit over a PTT.
            let reasonsFull = transmit.ptt.transmitting && !reasons.isEmpty ? Self.reasonsHeight(sideways: sideways) : 0
            let beside = BandColumnLayout.keyedPlace(top: keyedTop, height: height, bandWidth: proxy.size.width,
                                                    needed: moved != nil ? Self.gaugesNarrowest : Self.gaugesWidth,
                                                    avoid: avoid + (moved != nil ? [card] : []), ptt: movedPtt,
                                                    held: heldPtt, narrowest: Self.gaugesNarrowest,
                                                    leadingInset: leadingInset, trailingInset: trailingInset,
                                                    bandControls: controls,
                                                    minHeight: height - max(0, reasonsFull - Self.reasonsLeast))
            // Beside the card they start at it, and end short of the recorder's strip, the dial and zoom.
            let place = moved.flatMap { moved in
                beside.alignLeading || heldPtt && movedPtt != nil ? nil
                    : BandColumnLayout.KeyedPlace(top: beside.top, leading: beside.leading, alignLeading: true,
                                                  trailing: proxy.size.width - moved.maxX - 10)
            } ?? beside
            // How much shorter the panel is drawn than its own height. The
            // height measured below is put back to the panel's own, so the
            // cut never feeds the place it came from.
            let cut = place.shortened.map { height - $0 } ?? 0
            let top = place.top
            // The report panel uses the same placement as the gauges and latched PTT.
            let region = proxy.size.width - place.leading - place.trailing
            let width = min(Self.gaugesWidth, max(0, region - 20))
            let frame = CGRect(x: place.leading + (place.alignLeading ? 10 : (region - width) / 2),
                               y: top, width: width, height: height - cut)
            let occupied = avoid + (transmit.ptt.transmitting ? [frame] : [])
            let notice = TxNoticeCard(transmit: transmit, take: take)
            // A card with a button keeps it inside the phone's rounded edge.
            let trailing = !keyed && notice.offersButton ? max(place.trailing, trailingInset) : place.trailing
            VStack(spacing: 8) {
                if transmit.ptt.transmitting {
                    gauges(reasonsHeight: reasonsFull - cut)
                        .frame(maxWidth: Self.gaugesWidth)
                        .overlay(alignment: .top) {
                            if let slot = editingSlot {
                                chooser(slot: slot, maximumHeight: max(44, min(320, bottom - top)))
                            }
                        }
                        .transition(.opacity)
                }
                notice
                    .frame(maxWidth: sideways ? 546 : .infinity)
            }
            .onGeometryChange(for: CGFloat.self) { $0.size.height } action: { panelHeight = $0 + cut }
            // The room under the usual top, which the card arranges itself for.
            .frame(height: keyed ? nil : max(0, cardFoot - usualTop), alignment: .top)
            .padding(.horizontal, 10)
            .frame(maxWidth: .infinity, alignment: place.alignLeading ? .leading : .center)
            .padding(.leading, place.leading)
            .padding(.trailing, trailing)
            .offset(y: top)
            .onChange(of: occupied, initial: true) { _, frames in reportObstacles?(frames) }
            .onChange(of: transmit.ptt.transmitting ? top + height : -1, initial: true) { _, foot in
                gaugesFoot?(foot < 0 ? nil : foot)
            }
        }
        .onChange(of: transmit.ptt.transmitting) { _, keyed in if !keyed { editingSlot = nil } }
        .onChange(of: keyedMeters.settings.page) { _, _ in editingSlot = nil }
        .onChange(of: availability) { _, _ in editingSlot = nil }
    }

    private func gauges(reasonsHeight: CGFloat) -> some View {
        VStack(spacing: 4) {
            HStack(spacing: 4) {
                ForEach(availability.visiblePages) { target in
                    Button {
                        guard ProcessInfo.processInfo.systemUptime >= suppressTapUntil else { return }
                        editingSlot = nil
                        keyedMeters.choose(target, availability: availability)
                    } label: {
                        Text(target.rawValue)
                            .font(.system(size: textSize.isAccessibilitySize ? 15 : 12, weight: .semibold))
                            .frame(maxWidth: .infinity, minHeight: 44)
                            .background(target == page ? ChromeColours.gaugeNormal.opacity(0.24) : ChromeColours.bar,
                                        in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                            .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius).strokeBorder(
                                target == page ? ChromeColours.gaugeNormal : ChromeColours.panelEdge, lineWidth: 1))
                    }
                    .buttonStyle(.plain)
                    .foregroundStyle(ChromeColours.text)
                    .disabled(!availability.status(for: target).isAvailable)
                    .accessibilityAddTraits(target == page ? [.isSelected] : [])
                    .accessibilityHint(availability.status(for: target).reason ?? "Show \(target.rawValue) meters")
                    .accessibilityIdentifier("keyedTab-\(target.rawValue)")
                }
            }
            if sideways {
                HStack(spacing: 8) { ForEach(0..<3) { slot in gauge(slot) } }
            } else {
                HStack(spacing: 10) { gauge(0); gauge(1) }
                gauge(2)
            }
            if !reasons.isEmpty {
                ScrollView {
                    VStack(alignment: .leading, spacing: 3) {
                        ForEach(reasons, id: \.self) { reason in
                            Text(reason)
                                .font(.system(size: textSize.isAccessibilitySize ? 14 : 11))
                                .foregroundStyle(ChromeColours.caption)
                                .fixedSize(horizontal: false, vertical: true)
                                .frame(maxWidth: .infinity, alignment: .leading)
                        }
                    }
                }
                .frame(height: reasonsHeight)
                .accessibilityIdentifier("keyedMeterReasons")
            }
        }
        .padding(.horizontal, 8)
        .padding(.vertical, 6)
        .background(ChromeColours.notice, in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius).strokeBorder(ChromeColours.panelEdge, lineWidth: 1))
        .simultaneousGesture(DragGesture(minimumDistance: 30).onChanged { drag in
            if abs(drag.translation.width) >= 30, abs(drag.translation.width) > abs(drag.translation.height) {
                suppressTapUntil = ProcessInfo.processInfo.systemUptime + 0.3
            }
        }.onEnded { drag in
            guard abs(drag.translation.width) >= 40,
                  abs(drag.translation.width) > abs(drag.translation.height) else { return }
            suppressTapUntil = ProcessInfo.processInfo.systemUptime + 0.3
            editingSlot = nil
            keyedMeters.swipe(direction: drag.translation.width < 0 ? 1 : -1, availability: availability)
        }, including: editingSlot == nil ? .all : .none)
        .accessibilityElement(children: .contain)
        .accessibilityIdentifier("keyedGauges")
    }

    private func gauge(_ slot: Int) -> some View {
        let meter = keyedMeters.settings.meters(on: page)[slot]
        return KeyedMeterGauge(sample: sample(meter), slot: slot) {
            guard ProcessInfo.processInfo.systemUptime >= suppressTapUntil else { return }
            editingSlot = slot
        }
    }
    private func sample(_ meter: KeyedMeter) -> KeyedMeterSample {
        KeyedMeterReadings.sample(meter, transmit: transmit, accessories: accessories, meters: meters)
    }
    private var reasons: [String] {
        var notes = availability.visiblePages.compactMap { availability.status(for: $0).reason }
        for meter in keyedMeters.settings.meters(on: page) {
            if let reason = sample(meter).reason, !notes.contains(reason) { notes.append(reason) }
        }
        return notes
    }

    private func chooser(slot: Int, maximumHeight: CGFloat) -> some View {
        VStack(spacing: 6) {
            HStack(spacing: 6) {
                Text("Replace \(sample(keyedMeters.settings.meters(on: page)[slot]).name)")
                    .font(.system(size: textSize.isAccessibilitySize ? 15 : 12, weight: .bold))
                    .lineLimit(2)
                Spacer(minLength: 0)
                Button { editingSlot = nil } label: {
                    Text("Done")
                        .font(.system(size: 14, weight: .semibold))
                        .frame(minWidth: 44, minHeight: 44)
                        .contentShape(Rectangle())
                }
                    .buttonStyle(.plain)
                    .accessibilityIdentifier("keyedMeterDone")
            }
            ScrollView {
                VStack(alignment: .leading, spacing: 6) {
                    if let reason = availability.stagesReason {
                        Text(reason)
                            .font(.system(size: textSize.isAccessibilitySize ? 14 : 11))
                            .foregroundStyle(ChromeColours.caption)
                            .fixedSize(horizontal: false, vertical: true)
                    }
                    LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible())], spacing: 4) {
                        ForEach(availability.pickerMeters) { meter in
                            let selected = keyedMeters.settings.meters(on: page)[slot] == meter
                            Button {
                                keyedMeters.replace(slot: slot, with: meter, on: page, availability: availability)
                                editingSlot = nil
                            } label: {
                                Text(sample(meter).name)
                                    .font(.system(size: textSize.isAccessibilitySize ? 14 : 11, weight: .semibold))
                                    .frame(maxWidth: .infinity, minHeight: 44, alignment: .leading)
                                    .padding(.horizontal, 6)
                                    .background(selected ? ChromeColours.gaugeNormal.opacity(0.24) : ChromeColours.bar,
                                                in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                            }
                            .buttonStyle(.plain)
                            .disabled(!availability.status(for: meter).isAvailable)
                            .accessibilityAddTraits(selected ? [.isSelected] : [])
                            .accessibilityHint(availability.status(for: meter).reason ?? "Replace only this slot")
                            .accessibilityIdentifier("keyedMeterChoice-\(meter.id)")
                        }
                    }
                }
            }
            .frame(maxHeight: .infinity)
        }
        .padding(10)
        .frame(height: maximumHeight)
        .foregroundStyle(ChromeColours.text)
        .background(ChromeColours.notice, in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius).strokeBorder(ChromeColours.panelEdge, lineWidth: 1))
        .accessibilityElement(children: .contain)
        .accessibilityLabel("Choose overlay meter")
        .accessibilityIdentifier("keyedMeterChooser")
    }

}

/// One card on the band for the Core's word on this phone's transmit, the
/// newest that applies: a refusal, that the phone is checking the radio
/// stopped, the reason a tap sent nothing, a stop, or the lost link. A tap on it clears a refusal or a stop. A refusal
/// or reason that offers taking transmit (`takeTransmit`) carries Take
/// transmit, as one that offers the amplifier's operate carries Operate
/// amp. A key refused until its slice is chosen carries Transmit on slice A.
/// A button stands under the words, or beside them in less height than that takes.
struct TxNoticeCard: View {
    @ObservedObject var transmit: TransmitModel
    /// Take transmit, for a refusal that offers it.
    var take: TransmitTakeModel? = nil
    /// The slice in view, on a page that has its own (``TransmitOnSliceButton``).
    var sliceInView: (() -> BandSlicesModel.Entry?)? = nil

    /// What the card says.
    enum Content: Equatable {
        case refusal(TxRefusalInfo)
        /// The Core has not said that the radio stopped.
        case checking(String)
        case held(String)
        case stop(TransmitStopNotice)
        case linkLost
    }

    static func content(ptt: PttController.Snapshot, heldNote: String?) -> Content? {
        if case .refused(let refusal) = ptt.state {
            return .refusal(refusal)
        }
        // Why the transmission ended comes before the check that it did,
        // which PTT itself shows meanwhile.
        if case .checkingOff(let reason) = ptt.state, ptt.stop == nil {
            return .checking(reason)
        }
        if let heldNote, !heldNote.isEmpty {
            return .held(heldNote)
        }
        if let stop = ptt.stop {
            return .stop(stop)
        }
        if ptt.state == .linkLost {
            return .linkLost
        }
        return nil
    }

    var body: some View {
        if let content = Self.content(ptt: transmit.ptt, heldNote: transmit.heldNote) {
            card(content)
                .onTapGesture {
                    transmit.dismissNotice()
                }
                .accessibilityIdentifier("txNotice")
        }
    }

    /// Whether the card has a button.
    var offersButton: Bool {
        Self.content(ptt: transmit.ptt, heldNote: transmit.heldNote).map(hasButton) ?? false
    }

    private func hasButton(_ content: Content) -> Bool {
        offersAmp(content) || take != nil && (Self.offersTake(content, permission: transmit.permission) || Self.takeOver(content))
    }

    private func offersAmp(_ content: Content) -> Bool {
        if case .refusal(let refusal) = content {
            return refusal.fix == TxRefusalInfo.operateAmp && transmit.amp != nil
        }
        return false
    }

    /// Where the card's button stands: under the words, beside them, or under
    /// them with less space around both, for a card too narrow for beside.
    private enum Arrangement {
        case under, beside, close
    }

    @ViewBuilder
    private func card(_ content: Content) -> some View {
        if hasButton(content) {
            ViewThatFits(in: .vertical) {
                arranged(content, .under)
                arranged(content, .beside)
                arranged(content, .close)
                // Where none fits the last is taken: the lowest on a wide card.
                arranged(content, .beside)
            }
        } else {
            arranged(content, .under)
        }
    }

    private func arranged(_ content: Content, _ arrangement: Arrangement) -> some View {
        HStack(alignment: .top, spacing: 10) {
            Circle()
                .fill(dot(content))
                .frame(width: 10, height: 10)
                .shadow(color: Self.takeOver(content) ? ChromeColours.noticeWarn.opacity(0.6) : .clear, radius: 3)
                .padding(.top, 4)
            if arrangement == .beside {
                words(content)
                    .frame(maxWidth: .infinity, alignment: .leading)
                VStack(alignment: .leading, spacing: 8) { buttons(content) }
            } else {
                VStack(alignment: .leading, spacing: arrangement == .close ? 6 : 8) {
                    words(content, large: arrangement == .under)
                    buttons(content)
                }
                Spacer(minLength: 0)
            }
        }
        // Its own height, however little it is offered: nothing in it is squeezed.
        .fixedSize(horizontal: false, vertical: true)
        .padding(.vertical, arrangement == .close ? 6 : 10)
        .padding(.horizontal, 12)
        .background(ChromeColours.notice, in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius).strokeBorder(ChromeColours.panelEdge, lineWidth: 1))
        .contentShape(Rectangle())
    }

    /// What the card says. Why the slice could not be chosen stands in place
    /// of the words that asked for it; `large` lets it follow the text size.
    @ViewBuilder
    private func words(_ content: Content, large: Bool = false) -> some View {
        if let take, Self.takeOver(content) {
            TransmitOnSliceWords(take: take, asking: text(content), large: large)
        } else {
            text(content)
                .font(.system(size: 13))
                .lineSpacing(2)
                .fixedSize(horizontal: false, vertical: true)
        }
    }

    @ViewBuilder
    private func buttons(_ content: Content) -> some View {
        if case .refusal(let refusal) = content, offersAmp(content) {
            Button {
                transmit.applyFix(refusal.fix)
            } label: {
                Text("Operate amp")
                    .font(.system(size: 13, weight: .bold))
                    .foregroundStyle(.white)
                    .padding(.horizontal, 12)
                    .frame(height: 32)
                    .background(ChromeColours.operateOn, in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                    .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius)
                        .strokeBorder(ChromeColours.operateOnBorder, lineWidth: 1))
            }
            .buttonStyle(.plain)
            .accessibilityIdentifier("txFix")
        }
        if let take, Self.offersTake(content, permission: transmit.permission) {
            TakeTransmitButton(take: take, identifier: "txTakeTransmitFix") {
                transmit.dismissNotice()
            }
        }
        if let take, Self.takeOver(content) {
            TransmitOnSliceButton(take: take, sliceInView: sliceInView) { [weak transmit] in
                guard let transmit, BandSlicesModel.refusedForTransmitChoice(transmit.ptt) else {
                    return
                }
                transmit.dismissNotice()
            }
        }
    }

    /// Whether the card offers Take transmit: a refusal whose fix is
    /// `takeTransmit`, or the reason a tap sent nothing while the Core's
    /// reason this phone may not transmit offers it.
    static func offersTake(_ content: Content, permission: TxRefusalInfo?) -> Bool {
        switch content {
        case .refusal(let refusal):
            return refusal.fix == TxRefusalInfo.takeTransmit
        case .held:
            return permission?.fix == TxRefusalInfo.takeTransmit
        case .checking, .stop, .linkLost:
            return false
        }
    }

    /// The Core's first-key refusal after a take (`chooseTransmitSlice`):
    /// the board's take-over notice, amber dot and plain words (R-IOS-42).
    static func takeOver(_ content: Content) -> Bool {
        if case .refusal(let refusal) = content {
            return refusal.code == BandSlicesModel.chooseTransmitSliceCode
        }
        return false
    }

    private func dot(_ content: Content) -> Color {
        if Self.takeOver(content) {
            return ChromeColours.noticeWarn
        }
        switch content {
        case .refusal, .held:
            return ChromeColours.gaugeRed
        case .checking, .stop:
            return ChromeColours.noticeWarn
        case .linkLost:
            return ChromeColours.noticeInfo
        }
    }

    private func text(_ content: Content) -> Text {
        switch content {
        case .refusal(let refusal) where Self.takeOver(content):
            return Text(refusal.reason).foregroundColor(ChromeColours.text)
        case .refusal(let refusal):
            return Text(refusal.reason).foregroundColor(ChromeColours.refusalText)
        case .checking(let words):
            return Text(words).foregroundColor(ChromeColours.text)
        case .held(let words):
            return Text(words).foregroundColor(ChromeColours.refusalText)
        case .stop(let stop):
            return Self.firstSentenceBold(stop.text)
        case .linkLost:
            return Text(PttController.linkLostText).foregroundColor(ChromeColours.text)
        }
    }

    /// The Core's sentence as sent, its first sentence in bold, as the
    /// board sets the band's notices.
    static func firstSentenceBold(_ text: String) -> Text {
        var styled = AttributedString(text)
        styled.foregroundColor = ChromeColours.text
        let first = text.range(of: ". ").map { String(text[..<$0.lowerBound]) + "." } ?? text
        if let range = styled.range(of: first) {
            styled[range].font = .system(size: 13, weight: .bold)
            styled[range].foregroundColor = ChromeColours.textBright
        }
        return Text(styled)
    }
}
