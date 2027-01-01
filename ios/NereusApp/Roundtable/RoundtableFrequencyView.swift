// NereusSDR for iOS: Roundtable's view of one frequency, shared by the sheet, the iPad's applet and its popover
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
// 2026-11-03: Overlay redesign design D21 to D29.
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-04: Tune is off when it would write nothing, or when no mode reaches the family.
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-04: One inspector on iPhone and iPad: your own frequency greys Tune with its
// reason, and the panel takes your own frequency too (overlay design D22, D24, D36).
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-18: Your own frequency leaves Tune out, with its note, so the list and
// messages take the room. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-18: The first station row's bottom goes up to the phone's sheet, whose
// smallest height shows down to it. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-12-31: Digital voice: each station's mode, and a switch to the talker's mode in
// Tune's place. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2027-01-01: An unknown turn the Core's radio decoded says its callsign, its mode and
// where they come from. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

import NereusModels
import SwiftUI

/// The words and rules of a frequency view, apart from any view (overlay design D22).
enum RoundtableFrequencyText {
    /// "Viewing, not tuned · −11.4 kHz from slice A · LSB".
    static func sub(hz: Int64, family: String, sliceHz: Int64?, sliceLetter: String) -> String {
        var text = "Viewing, not tuned"
        if let sliceHz {
            let away = Double(hz - sliceHz) / 1000
            if abs(away) >= 0.05 {
                text += " \u{00B7} \(away > 0 ? "+" : "\u{2212}")\(String(format: "%.1f", abs(away))) kHz from slice \(sliceLetter)"
            }
        }
        return text + " \u{00B7} " + RoundtableText.modeLabel(family)
    }

    /// "on freq" at zero, else "+20 Hz" or "−40 Hz".
    static func offset(_ hz: Int64) -> String {
        hz == 0 ? "on freq" : "\(hz > 0 ? "+" : "\u{2212}")\(abs(hz)) Hz"
    }

    /// "179 mi 039°", in the station's units, with the bearing if it wants one.
    static func path(km: Int64?, bearing: Int64?, units: String, showBearing: Bool) -> String {
        var parts: [String] = []
        if km != nil {
            parts.append(RoundtableText.distance(km, units: units) + (units == "km" ? " km" : " mi"))
        }
        if showBearing, let bearing, (0..<360).contains(bearing) {
            parts.append(String(format: "%03d\u{00B0}", Int(bearing)))
        }
        return parts.joined(separator: " ")
    }

    static func head(_ card: RoundtableCardData) -> String {
        switch card.kind {
        case .quiet, .lastTalker: "Nobody talking"
        case .unknown: card.decoded?.callsign ?? "Unknown signal"
        case .talking, .you, .double, .lastDouble: RoundtableTagLayout.cardHead(card, narrow: false)
        }
    }

    /// The note under the head: the link's (D7) with "last known", else the card's own.
    static func link(_ card: RoundtableCardData) -> String? {
        guard let note = card.note else {
            return nil
        }
        return card.frozen ? note + " \u{00B7} last known" : note
    }

    /// D2: combined RF, and a signal with nobody named, have no path.
    static func showsPath(_ card: RoundtableCardData) -> Bool {
        card.kind != .double && card.kind != .lastDouble && card.kind != .unknown
    }

    /// D22, D23: Your pan first when someone is on the air, then the readings.
    /// It speaks only for now, so a frozen card has none (D7).
    static func rows(_ card: RoundtableCardData, panDbm: Double?, panPeak: Double?) -> [RoundtableCardData.Row] {
        let onAir = card.kind == .talking || card.kind == .you || card.kind == .double || card.kind == .unknown
        guard onAir, !card.frozen, let panDbm else {
            return card.rows
        }
        return [RoundtableCardData.Row(call: "pan", dbm: panDbm, age: 0, km: nil, bearing: nil, offsetHz: 0, you: true,
                                       old: false, peak: panPeak, label: "Your pan")] + card.rows
    }

    /// D22: Tune is off while keyed, when already there, and when the radio's
    /// own connection or the slice itself will not take it. "Already there"
    /// counts the family: a Tune from an LSB view moves a USB slice's mode too.
    /// A FreeDV view writes no mode, so from any family on the same frequency it
    /// has nothing to do. `familyReachable` is false when getting to this family
    /// needs a mode the Core's catalog does not offer (or has not sent).
    static func canTune(hz: Int64, family: String, sliceHz: Int64?, sliceFamily: String?, keyed: Bool, tunable: Bool,
                        linkUp: Bool, familyReachable: Bool = true) -> Bool {
        let writesMode = family != sliceFamily && family != "fdvu" && family != "fdvl"
        return !keyed && tunable && linkUp && familyReachable && sliceHz != nil && (hz != sliceHz || writesMode)
    }
}

/// The bottom of a frequency view's first station row (or its "Nobody here"),
/// in the room's scroll (``RoundtableRoomView/contentSpace``): the phone's
/// sheet at its smallest height shows down to it.
struct RoundtableFirstStationKey: PreferenceKey {
    static let defaultValue: CGFloat? = nil

    static func reduce(value: inout CGFloat?, nextValue: () -> CGFloat?) {
        value = value ?? nextValue()
    }
}

/// One frequency: the head, how far it is from your slice, who is on it and
/// what each listener reads, then Tune. Your own frequency reads the same with
/// `viewing` false and has no Tune: the slice is already there, so the list and
/// messages take its room (overlay design D22, D28; overlay.js peekBody).
struct RoundtableFrequencyView: View {
    /// The room view's identity on your own frequency, whichever frequency that is.
    /// A view of another frequency takes that room's own id: it is another place.
    static let ownViewId = "roundtableOwnFrequency"

    let data: RoundtableCardData
    let viewing: Bool
    let canTune: Bool
    var sliceHz: Int64? = nil
    var sliceLetter = "A"
    var format: RoundtableSignalFormat = .dbm
    var units = "mi"
    var showBearing = true
    var panDbm: Double? = nil
    var panPeak: Double? = nil
    var reconnecting = false
    /// Draws Back to my slice at the top; off where a header holds it.
    var showsBack = true
    /// Sits between Back and the head: the applet's frequency line, live line and rail.
    var banner: AnyView? = nil
    /// Off where the Tune is pinned outside the scrolling head. Your own frequency has none.
    var showsTune = true
    /// Takes Tune's place while the talker is in a mode your slice does not hear.
    var voiceSwitch = RoundtableVoiceSwitch()
    var onSwitch: () -> Void = {}
    let onTune: () -> Void
    let onBack: () -> Void

    private static let subText = Color(red: 0x79 / 255, green: 0xA8 / 255, blue: 0xD2 / 255)
    private static let personText = Color(red: 0xC8 / 255, green: 0xC8 / 255, blue: 0xCE / 255)
    private var isDouble: Bool { data.kind == .double }

    private var glyph: RoundtableFlagLine.Glyph {
        switch data.kind {
        case .talking: .talking
        case .you: .you
        case .unknown: .unknown
        case .double: .doubled
        case .lastDouble, .lastTalker, .quiet: .quiet
        }
    }

    private var whoColour: Color {
        if data.frozen { return RoundtableCardView.lastText }
        switch data.kind {
        case .double: return RoundtableCardView.doubleText
        case .you: return RoundtableColours.you
        case .unknown: return RoundtableColours.unknown
        case .lastTalker, .lastDouble, .quiet: return RoundtableCardView.lastText
        case .talking: return RoundtableTagLayer.labelColour
        }
    }

    private var isLive: Bool {
        data.kind == .talking || data.kind == .you || data.kind == .double || data.kind == .unknown
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            if viewing && showsBack {
                RoundtableBackButton(action: onBack)
            }
            if let banner {
                banner
            }
            VStack(alignment: .leading, spacing: 5) {
                head
                if heard != nil {
                    Text(RoundtableModel.Decoded.note)
                        .font(.system(size: 10, weight: .medium))
                        .foregroundStyle(RoundtableColours.dim)
                        .lineLimit(1)
                        .minimumScaleFactor(0.8)
                        .accessibilityIdentifier("roundtableDecodedNote")
                }
                if viewing {
                    Text(RoundtableFrequencyText.sub(hz: data.hz, family: data.family, sliceHz: sliceHz,
                                                     sliceLetter: sliceLetter))
                        .font(.system(size: 10, weight: .medium))
                        .foregroundStyle(Self.subText)
                        .lineLimit(1)
                        .truncationMode(.tail)
                        .accessibilityIdentifier("roundtableViewSub")
                }
                if let link = RoundtableFrequencyText.link(data) {
                    Text(link)
                        .font(.system(size: 10, weight: .medium))
                        .foregroundStyle(reconnecting ? RoundtableColours.unknown : RoundtableColours.dim)
                        .lineLimit(1)
                }
                caption("On frequency \u{00B7} \(data.onFrequency.count)", trailing: "Tuned", colour: RoundtableColours.dim)
                people
                readings
                if showsTune && voiceSwitch.shown {
                    RoundtableVoiceSwitchButton(offer: voiceSwitch, action: onSwitch)
                } else if showsTune && viewing {
                    tuneButton
                }
            }
            .padding(.horizontal, 10)
            .padding(.vertical, 7)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .accessibilityElement(children: .contain)
        .accessibilityIdentifier("roundtableFrequencyView")
    }

    /// Who the head names as decoded: on the air only, as an ended turn's head says nobody is talking.
    private var heard: RoundtableModel.Decoded? { data.kind == .unknown ? data.decoded : nil }

    private var head: some View {
        HStack(spacing: 5) {
            RoundtableGlyphView(glyph: glyph, size: RoundtableTagLayout.glyphSize)
                .saturation(data.frozen || data.kind == .lastDouble ? 0.15 : 1)
            if let heard {
                RoundtableDecodedName(decoded: heard, font: .system(size: 12, weight: .bold),
                                      modeFont: .system(size: 11, weight: .semibold),
                                      colour: data.frozen ? RoundtableCardView.lastText : RoundtableTagLayer.labelColour,
                                      modeColour: RoundtableColours.voice(data))
                    .layoutPriority(1)
            } else {
                Text(RoundtableFrequencyText.head(data))
                    .font(.system(size: 12, weight: .bold))
                    .foregroundStyle(whoColour)
                    .lineLimit(1)
                    .truncationMode(.tail)
            }
            if heard == nil, let voice = data.voiceText, data.kind != .lastTalker {
                // The callsign gives way, never the mode.
                Text(voice)
                    .font(.system(size: 11, weight: .semibold))
                    .foregroundStyle(RoundtableColours.voice(data))
                    .lineLimit(1)
                    .fixedSize()
                    .accessibilityIdentifier("roundtableViewVoice")
            }
            // A dropped link has no live clock (D7).
            if isLive && !data.frozen, let clock = RoundtableTagLayout.cardClockText(data) {
                Text(clock)
                    .font(.system(size: 10, weight: .semibold, design: .monospaced))
                    .foregroundStyle(RoundtableColours.dim)
                    .fixedSize()
                    .accessibilityIdentifier("roundtableViewClock")
            }
            Spacer(minLength: 0)
            Text(RoundtableTagLayout.cardFrequency(data.hz))
                .font(.system(size: 9.5, weight: .semibold, design: .monospaced))
                .foregroundStyle(RoundtableColours.accentText)
                .fixedSize()
        }
        .accessibilityElement(children: .combine)
        .accessibilityIdentifier("roundtableViewHead")
    }

    private func caption(_ text: String, trailing: String, colour: Color, bold: Bool = false) -> some View {
        HStack(spacing: 6) {
            Text(text)
                .font(.system(size: 9.5, weight: bold ? .semibold : .medium))
                .foregroundStyle(colour)
                .lineLimit(1)
            Spacer(minLength: 0)
            Text(trailing)
                .font(.system(size: 9.5, weight: .medium))
                .foregroundStyle(RoundtableColours.dim)
                .fixedSize()
        }
        .padding(.top, 4)
        .overlay(alignment: .top) {
            Rectangle().fill(RoundtableTagLayer.listRule).frame(height: 1)
        }
    }

    @ViewBuilder
    private var people: some View {
        if data.onFrequency.isEmpty {
            note("Nobody here")
                .background(firstStationMark)
        } else {
            VStack(alignment: .leading, spacing: 2) {
                ForEach(Array(data.onFrequency.enumerated()), id: \.offset) { index, person in
                    HStack(spacing: 5) {
                        RoundtableGlyphView(glyph: person.keyed ? (isDouble ? .doubled : .talking) : .quiet,
                                            size: RoundtableTagLayout.glyphSize)
                            .saturation(data.frozen ? 0.15 : 1)
                            .frame(width: 11)
                        if let voice = data.voiceText(of: person) {
                            // The mode stands right after the call, which gives way to it.
                            Text(person.you ? "You" : person.name)
                                .font(.system(size: 11, weight: .semibold))
                                .foregroundStyle(person.keyed && !data.frozen ? RoundtableColours.text : Self.personText)
                                .lineLimit(1)
                                .truncationMode(.tail)
                            Text(voice)
                                .font(.system(size: 10, weight: .semibold))
                                .foregroundStyle(data.frozen ? RoundtableColours.dim : RoundtableColours.voice)
                                .lineLimit(1)
                                .fixedSize()
                                .accessibilityIdentifier("roundtableViewPersonVoice")
                            Spacer(minLength: 0)
                        } else {
                            // A call that does not fit is cut, never overlapped.
                            Text(person.you ? "You" : person.name)
                                .font(.system(size: 11, weight: .semibold))
                                .foregroundStyle(person.keyed && !data.frozen ? RoundtableColours.text : Self.personText)
                                .lineLimit(1)
                                .fixedSize()
                                .frame(minWidth: 0, maxWidth: .infinity, alignment: .leading)
                                .clipped()
                        }
                        if person.keyed {
                            Text("keyed")
                                .font(.system(size: 10, weight: .medium))
                                .foregroundStyle(data.frozen ? RoundtableColours.dim
                                                 : isDouble ? RoundtableCardView.doubleText : RoundtableColours.talking)
                                .fixedSize()
                        }
                        Text(RoundtableFrequencyText.offset(person.offsetHz))
                            .font(.system(size: 10, weight: .medium, design: .monospaced))
                            .foregroundStyle(RoundtableColours.dim)
                            .frame(minWidth: 46, alignment: .trailing)
                            .fixedSize()
                    }
                    .frame(height: 14)
                    .background { if index == 0 { firstStationMark } }
                    .accessibilityElement(children: .combine)
                    .accessibilityIdentifier("roundtableViewPerson")
                }
            }
        }
    }

    private var firstStationMark: some View {
        GeometryReader { proxy in
            Color.clear.preference(key: RoundtableFirstStationKey.self,
                                   value: proxy.frame(in: .named(RoundtableRoomView.contentSpace)).maxY)
        }
    }

    @ViewBuilder
    private var readings: some View {
        let live = isDouble && !data.frozen
        caption(RoundtableTagLayout.cardCaption(data, narrow: false),
                trailing: RoundtableTagLayout.cardFormatTitle(format),
                colour: live ? RoundtableCardView.doubleText : RoundtableColours.dim, bold: live)
        let rows = RoundtableFrequencyText.rows(data, panDbm: panDbm, panPeak: panPeak)
        if rows.isEmpty {
            note(data.note?.hasPrefix("Double ended") == true ? "Waiting for readings" : "No readings")
        } else {
            let showsPath = RoundtableFrequencyText.showsPath(data)
            VStack(spacing: RoundtableCardPlan.gap) {
                ForEach(Array(rows.enumerated()), id: \.offset) { _, row in
                    RoundtableCardRow(row: row, kind: data.kind, frozen: data.frozen, format: format,
                                      narrow: false, tight: false,
                                      path: showsPath && row.label == nil
                                          ? RoundtableFrequencyText.path(km: row.km, bearing: row.bearing, units: units,
                                                                         showBearing: showBearing)
                                          : nil)
                        .accessibilityElement(children: .combine)
                        .accessibilityIdentifier("roundtableViewRow")
                }
            }
        }
    }

    private func note(_ text: String) -> some View {
        Text(text)
            .font(.system(size: 10, weight: .medium))
            .foregroundStyle(RoundtableColours.dim)
            .lineLimit(1)
    }

    private var tuneButton: some View {
        RoundtableFrequencyTuneButton(sliceLetter: sliceLetter, canTune: canTune, action: onTune)
    }
}

/// "Tune slice A here", in the view of another frequency or pinned under it.
struct RoundtableFrequencyTuneButton: View {
    let sliceLetter: String
    let canTune: Bool
    let action: () -> Void

    private static let tuneFill = Color(red: 0x2F / 255, green: 0x5F / 255, blue: 0x92 / 255)
    private static let tuneEdge = Color(red: 0x5E / 255, green: 0x8D / 255, blue: 0xB8 / 255)

    var body: some View {
        Button(action: action) {
            Self.face("Tune slice \(sliceLetter) here", enabled: canTune)
        }
        .buttonStyle(.plain)
        .disabled(!canTune)
        .accessibilityIdentifier("roundtableViewTune")
    }

    /// The one blue button at the foot of a frequency's view, whatever it says.
    static func face(_ text: String, enabled: Bool) -> some View {
        Text(text)
            .font(.system(size: 11, weight: .semibold))
            .foregroundStyle(Color.white)
            .lineLimit(1)
            .frame(maxWidth: .infinity, minHeight: 28)
            .background(tuneFill, in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
            .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius).strokeBorder(tuneEdge, lineWidth: 1))
            .frame(minHeight: 44)
            .contentShape(Rectangle())
            .opacity(enabled ? 1 : 0.45)
    }
}

/// Tune pinned above the composer, so a half-height sheet always reaches it while
/// the view scrolls behind. Only a view of another frequency has one: on your
/// own, the bar takes no height and the room has it. The switch to the talker's
/// digital voice mode takes Tune's place on either while it applies.
struct RoundtableFrequencyTuneBar: View {
    @ObservedObject var roundtable: RoundtableModel
    @ObservedObject var slices: BandSlicesModel
    let contextId: String
    /// The radio is on the air, whoever keyed it.
    let keyed: Bool
    let linkUp: Bool
    /// Off on your own frequency, which has only the switch.
    var showsTune = true
    let onTune: (Int64, String) -> Void
    let onSwitch: (RoundtableVoiceSwitch) -> Void

    var body: some View {
        let data = roundtable.cardData(context: contextId)
        let active = slices.active
        let offer = RoundtableVoiceSwitch.offer(data, slices: slices, transmitting: keyed, linkUp: linkUp)
        VStack(spacing: 0) {
            if showsTune || offer.shown {
                Group {
                    if offer.shown {
                        RoundtableVoiceSwitchButton(offer: offer) { onSwitch(offer) }
                    } else {
                        RoundtableFrequencyTuneButton(
                            sliceLetter: active?.slice.letter ?? "A",
                            canTune: RoundtableFrequencyHost.canTune(data, active: active, keyed: keyed,
                                                                     tunable: active.map(slices.isTunable) ?? false, linkUp: linkUp,
                                                                     modes: slices.catalog?.offeredModes ?? []),
                            action: { onTune(data.hz, data.family) })
                    }
                }
                .padding(.horizontal, 10)
                .background(RoundtableColours.ground)
                .overlay(alignment: .top) {
                    Rectangle().fill(RoundtableTagLayer.listRule).frame(height: 1)
                }
                // A container, so the room's own identifier does not replace the button's.
                .accessibilityElement(children: .contain)
            }
        }
    }
}

/// "‹ Back to my slice": a bar over a column's room, or a chip in a sheet's header.
struct RoundtableBackButton: View {
    var chip = false
    let action: () -> Void

    private static let fill = Color(red: 0x1E / 255, green: 0x3D / 255, blue: 0x5F / 255)
    private static let edge = Color(red: 0x5E / 255, green: 0x8D / 255, blue: 0xB8 / 255)
    private static let text = Color(red: 0xDC / 255, green: 0xDC / 255, blue: 0xE1 / 255)

    var body: some View {
        Button(action: action) {
            Group {
                if chip {
                    Text("\u{2039} Back to my slice")
                        .font(.system(size: 12, weight: .semibold))
                        .foregroundStyle(Self.text)
                        .padding(.horizontal, 10)
                        .frame(height: 30)
                        .background(Self.fill, in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                        .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius).strokeBorder(Self.edge, lineWidth: 1))
                        .frame(minHeight: 44)
                } else {
                    Text("\u{2039} Back to my slice")
                        .font(.system(size: 12, weight: .semibold))
                        .foregroundStyle(Self.text)
                        .padding(.horizontal, 10)
                        .frame(maxWidth: .infinity, minHeight: 44, alignment: .leading)
                        .background(Self.fill)
                }
            }
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityIdentifier("roundtableBackToSlice")
    }
}

/// The 3 point rail under the applet's live line (overlay.css .rci-rail).
struct RoundtableFrequencyRail: View {
    let data: RoundtableCardData

    var body: some View {
        Group {
            if data.kind == .double && !data.frozen {
                RoundtableStripes(on: RoundtableCardView.doubleText, off: RoundtableCardView.doubleOff,
                                  onWidth: 5, offWidth: 4)
            } else {
                Rectangle().fill(RoundtableCardView.colour(data))
            }
        }
        .frame(height: RoundtableCardPlan.rail)
        .accessibilityHidden(true)
    }
}

/// A frequency's view fed from the model: its card about once a second as ever,
/// Your pan about five times a second, and only while it is open (D23).
struct RoundtableFrequencyHost: View {
    @ObservedObject var roundtable: RoundtableModel
    @ObservedObject var slices: BandSlicesModel
    let contextId: String
    let viewing: Bool
    /// The radio is on the air, whoever keyed it.
    let keyed: Bool
    let linkUp: Bool
    /// This client's pan at a frequency and family.
    var panLevel: ((Int64, String) -> Double?)? = nil
    var showsBack = true
    /// The applet's lines above the head, which read the same card.
    var banner: ((RoundtableCardData) -> AnyView)? = nil
    /// Off where the caller pins a RoundtableFrequencyTuneBar instead.
    var showsTune = true
    let onTune: (Int64, String) -> Void
    var onSwitch: (RoundtableVoiceSwitch) -> Void = { _ in }
    let onBack: () -> Void

    /// Whether Tune can act on this card from this slice.
    @MainActor
    static func canTune(_ data: RoundtableCardData, active: BandSlicesModel.Entry?, keyed: Bool, tunable: Bool,
                        linkUp: Bool, modes: [StationCatalog.Mode]) -> Bool {
        RoundtableFrequencyText.canTune(hz: data.hz, family: data.family,
                                        sliceHz: active.map { Int64($0.slice.frequencyHz.rounded()) },
                                        sliceFamily: active.flatMap { RoundtableModel.family(ofMode: $0.modeLabel) },
                                        keyed: keyed, tunable: tunable, linkUp: linkUp,
                                        familyReachable: active.map {
                                            BandSlicesModel.familyReachable(family: data.family, sliceMode: $0.modeLabel, modes: modes)
                                        } ?? false)
    }

    /// D23: about five times a second.
    static let panPeriodSeconds = 0.2

    /// Your pan's peak hold is on the card's rule: it restarts for each frequency.
    private func panPeak(_ dbm: Double, hz: Int64, now: Int64) -> Double {
        roundtable.peaks.update(sourceRoom: "yourPan", ref: "pan", turn: hz, dbm: dbm, now: now)
    }

    var body: some View {
        TimelineView(.periodic(from: .now, by: Self.panPeriodSeconds)) { context in
            let data = roundtable.cardData(context: contextId)
            let active = slices.active
            let sliceHz = active.map { Int64($0.slice.frequencyHz.rounded()) }
            let offer = showsTune ? RoundtableVoiceSwitch.offer(data, slices: slices, transmitting: keyed, linkUp: linkUp)
                : RoundtableVoiceSwitch()
            let dbm = keyed || data.frozen ? nil : panLevel?(data.hz, data.family)
            RoundtableFrequencyView(
                data: data, viewing: viewing,
                canTune: Self.canTune(data, active: active, keyed: keyed,
                                      tunable: active.map(slices.isTunable) ?? false, linkUp: linkUp,
                                      modes: slices.catalog?.offeredModes ?? []),
                sliceHz: sliceHz, sliceLetter: active?.slice.letter ?? "A", format: roundtable.signalFormat,
                units: roundtable.distanceUnits, showBearing: roundtable.showBearing,
                panDbm: dbm,
                panPeak: dbm.map { panPeak($0, hz: data.hz, now: Int64(context.date.timeIntervalSince1970 * 1000)) },
                reconnecting: roundtable.linkState == .reconnecting, showsBack: showsBack,
                banner: banner?(data), showsTune: showsTune, voiceSwitch: offer, onSwitch: { onSwitch(offer) }, onTune: { onTune(data.hz, data.family) }, onBack: onBack)
        }
    }
}

/// The inspector as a floating panel over the pan when an iPad's column is not
/// showing (overlay.css .scr--ipad .rc-psheet), on your own frequency as well (D24).
/// The band beneath it still tunes and leaves it open (D27), so it is not a modal
/// popover. A viewed frequency's messages are read only until you tune here.
struct RoundtableFrequencyPopover: View {
    @ObservedObject var roundtable: RoundtableModel
    @ObservedObject var slices: BandSlicesModel
    @ObservedObject var transmit: TransmitModel
    let stationCallsign: String
    let linkUp: Bool
    var panLevel: ((Int64, String) -> Double?)? = nil
    /// The first-run note was shown on this device.
    @Binding var firstRunNoteSeen: Bool
    /// Opens the first-run question's form sheet.
    let askFirstRun: () -> Void
    let onTune: (Int64, String) -> Void
    let onSwitch: (RoundtableVoiceSwitch) -> Void
    /// Back to your own frequency, in place.
    let onBack: () -> Void
    let onClose: () -> Void

    static let width: CGFloat = 370

    private var viewing: Bool { roundtable.isViewing }
    private var keyed: Bool { transmit.ptt.transmitting }

    var body: some View {
        VStack(spacing: 0) {
            RoundtableInspectorBar(roundtable: roundtable, viewing: viewing, closeId: "roundtableViewClose",
                                   onBack: onBack, onClose: onClose)
            if roundtable.askingFirstRun {
                RoundtableFirstRunPrompt(ask: askFirstRun)
                Spacer(minLength: 0)
            } else if let reason = roundtable.coreReason {
                Text(reason)
                    .font(.system(size: 13, weight: .bold))
                    .foregroundStyle(RoundtableColours.bright)
                    .padding(12)
                    .frame(maxWidth: .infinity, alignment: .leading)
                Spacer(minLength: 0)
            } else {
                if !firstRunNoteSeen {
                    RoundtableFirstRunNote(hidden: roundtable.hidden) { firstRunNoteSeen = true }
                }
                if let room = roundtable.room {
                    RoundtableRoomView(roundtable: roundtable, room: room, full: true, keyed: keyed,
                                       keyedSince: nil, keyedForSeconds: 0, tunedHere: roundtable.tunedToShownRoom,
                                       stationCallsign: stationCallsign, ownDbm: nil,
                                       sliceLetter: slices.active?.slice.letter ?? "A",
                                       frequencyHead: AnyView(
                                        RoundtableFrequencyHost(roundtable: roundtable, slices: slices, contextId: room.id,
                                                                viewing: viewing, keyed: transmit.onAirAnywhere,
                                                                linkUp: linkUp, panLevel: panLevel, showsBack: false,
                                                                showsTune: false, onTune: { _, _ in }, onBack: onBack)),
                                       // Your own frequency has no Tune: with no switch the room takes its height.
                                       frequencyFoot: AnyView(
                                        RoundtableFrequencyTuneBar(roundtable: roundtable, slices: slices, contextId: room.id,
                                                                   keyed: transmit.onAirAnywhere, linkUp: linkUp, showsTune: viewing,
                                                                   onTune: onTune, onSwitch: onSwitch)),
                                       showsEarlier: !viewing, viewing: viewing)
                        // As the sheet: your own frequency's id changes with every tune step.
                        .id(viewing ? room.id : RoundtableFrequencyView.ownViewId)
                    if !viewing {
                        // Your own frequency keeps its message box. PTT stays on the band beside the panel.
                        RoundtableComposer(roundtable: roundtable) { EmptyView() }
                    }
                }
            }
        }
        .frame(width: Self.width)
        .frame(maxHeight: .infinity, alignment: .top)
        .background(RoundtableColours.ground)
        .clipShape(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius).strokeBorder(RoundtableTagLayer.listBorder, lineWidth: 1))
        .shadow(color: .black.opacity(0.5), radius: 12, y: 2)
        .accessibilityElement(children: .contain)
        .accessibilityIdentifier("roundtableFrequencyPopover")
    }
}
