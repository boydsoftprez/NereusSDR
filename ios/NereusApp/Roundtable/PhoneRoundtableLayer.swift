// NereusSDR for iOS: activity at the ruler and individual TX reports on the phone
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
// 2026-12-19: J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2027-01-01: VoiceOver says a pin's callsign was decoded by your radio.
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

import NereusBand
import SwiftUI

struct PhoneRoundtableLayer: View {
    @ObservedObject var model: RoundtableModel
    let geometry: BandGeometry
    let layout: BandLayout
    let entries: [BandSlicesModel.Entry]
    let active: Int?
    let keyed: Bool
    let txSlice: Int?
    let tuningStart: Int
    let leading: CGFloat
    let trailing: CGFloat
    let edge: RoundtablePanelEdge?
    let flags: [CGRect]
    let avoid: [CGRect]
    let viewFrequency: ((String) -> Void)?

    @State private var choices: [RoundtableTag] = []
    @State private var hold = PhoneReportHold<Reading>()

    // Only the gesture fixture stops the countdown. XCTest can spend longer
    // resolving a drag target than the full five seconds of the report.
    #if DEBUG
    private static let freezeLastTX = ProcessInfo.processInfo.arguments.contains(UITestBand.roundtableArgument)
        && ProcessInfo.processInfo.arguments.contains("-NereusFreezeLastTX")
    #endif

    private struct Reading: Equatable {
        let call: String
        let dbm: Double
        let measuredAt: Int64
    }

    private struct Sample: Equatable {
        var scope: String?
        var keyed = false
        var turn: String?
        var conflictingTurn = false
        var rows: [Reading] = []
    }

    /// A directory entry or another station's nearby turn is never a report of us.
    private var sample: Sample {
        guard model.available, model.firstRunAnswered, !model.hidden,
              model.linkState == .live else { return Sample() }
        let dials = entries.map { "\($0.id):\($0.slice.frequencyHz):\($0.modeLabel)" }.joined(separator: ",")
        let scope = "\(model.connectionGeneration)/\(active ?? -1)/\(dials)"
        var result = Sample(scope: scope, keyed: keyed)
        guard keyed, let txSlice, let id = model.sliceRooms[Int64(txSlice)] else { return result }
        // The displayed dial moves before the mirror acknowledges a drag.
        // The old room must not repopulate the freshly reset scope.
        if model.frequencyAvailable {
            guard let entry = entries.first(where: { $0.id == txSlice }),
                  let context = model.sliceContexts[Int64(txSlice)], context.id == id,
                  PhoneReportHold<Reading>.matchesDial(hz: entry.slice.frequencyHz,
                      family: RoundtableModel.family(ofMode: entry.modeLabel),
                      contextHz: context.hz, contextFamily: context.family) else {
                result.conflictingTurn = true
                return result
            }
        }
        guard let room = model.view(of: id),
              let turn = RoundtableTagLayout.liveTurn(hz: room.hz, family: room.family, view: room)
        else { return result }
        guard turn.kind == "talking", RoundtableFlagLine.turnIsYours(room, turn, open: true),
              !room.frequencyView || turn.hz == room.hz else {
            result.conflictingTurn = true
            return result
        }
        result.turn = "\(id)/\(turn.sourceRoom ?? "")/\(turn.id)/\(turn.start)"
        // Use the same turn-scoped reporters as the card. Its display age
        // clamps negative ages, so use the original mirror timestamp for rekeys.
        result.rows = RoundtableTagLayout.reporters(of: turn, in: room, historical: false).compactMap { member in
            guard !member.you, let reading = member.reading else { return nil }
            return Reading(call: RoundtableText.withNth(member.callsign, member.nth),
                           dbm: reading.dbm, measuredAt: reading.t)
        }
        return result
    }

    var body: some View {
        let display = RoundtableTagLayout.display(model)
        let value = sample
        let visible = display == .live || display == .dimmed
        let tags = visible ? rulerTags : []
        let xs = tags.map { CGFloat(geometry.x(forHz: Double($0.hz))) }
        let scale = layout.frequencyScale
        let bounds = CGRect(x: leading, y: scale.minY, width: max(0, scale.width - leading - trailing),
                            height: scale.height + 9)
        let groups = PhoneRoundtableLayout.groups(xs: xs, bounds: bounds, avoiding: flags)
        let shifted = groups.filter { $0.pins.maxY > bounds.maxY }.map(\.pins)
        ZStack(alignment: .topLeading) {
            ruler(tags: tags, xs: xs, groups: groups, dimmed: display == .dimmed)
            if value.scope != nil, edge == nil {
                if keyed {
                    if let turn = value.turn, hold.liveTurn == turn { reports(seconds: nil, shiftedPins: shifted) }
                } else if let deadline = hold.deadline {
                    TimelineView(.periodic(from: .now, by: 0.25)) { _ in
                        let now = ProcessInfo.processInfo.systemUptime
                        #if DEBUG
                        let left = hold.secondsLeft(at: Self.freezeLastTX ? deadline - 1 : now)
                        #else
                        let left = hold.secondsLeft(at: now)
                        #endif
                        if left > 0 { reports(seconds: left, shiftedPins: shifted) }
                    }
                    .allowsHitTesting(false)
                    .task(id: deadline) {
                        #if DEBUG
                        if Self.freezeLastTX { return }
                        #endif
                        let wait = max(0, deadline - ProcessInfo.processInfo.systemUptime)
                        try? await Task.sleep(for: .seconds(wait))
                        if !Task.isCancelled && hold.deadline == deadline { hold.dismiss() }
                    }
                }
            }
        }
        .frame(width: layout.size.width, height: layout.size.height, alignment: .topLeading)
        .onChange(of: value, initial: true) { _, next in
            let now = model.reportTimeMs
            hold.update(keyed: next.keyed, scope: next.scope, turn: next.turn, rows: next.rows,
                        now: ProcessInfo.processInfo.systemUptime, conflictingTurn: next.conflictingTurn,
                        wallNowMs: now, measuredAt: \.measuredAt) { row in
                // Same strict age > staleReadingMs boundary as RoundtableTagLayout.cardData.
                Double(RoundtableText.staleReadingMs + 1 - max(0, now - row.measuredAt)) / 1000
            }
        }
        .task(id: hold.nextExpiry) {
            guard let expiry = hold.nextExpiry else { return }
            let wait = max(0, expiry - ProcessInfo.processInfo.systemUptime)
            try? await Task.sleep(for: .seconds(wait))
            if !Task.isCancelled { hold.expire(at: ProcessInfo.processInfo.systemUptime) }
        }
        .onChange(of: value.keyed ? txSlice : nil, initial: true) { _, slice in
            model.followReports(on: slice.map(Int64.init))
        }
        .onDisappear { model.followReports(on: nil) }
        .onChange(of: tuningStart) { _, _ in hold.dismiss() }
        .onChange(of: display) { _, _ in choices = [] }
        .confirmationDialog("Roundtable frequencies", isPresented: Binding(
            get: { !choices.isEmpty }, set: { if !$0 { choices = [] } }
        ), titleVisibility: .visible) {
            ForEach(choices, id: \.roomId) { tag in
                Button(label(tag)) { viewFrequency?(tag.roomId) }
            }
            Button("Cancel", role: .cancel) {}
        }
    }

    private func label(_ tag: RoundtableTag) -> String {
        let who = tag.glyph == .talking && !tag.keyed.isEmpty
            ? tag.keyed.joined(separator: " + ") : RoundtableTagLayout.foldWho(tag)
        return RoundtableTagLayout.frequencyText(tag.hz) + " · " + who
    }

    private func spokenLabel(_ tag: RoundtableTag) -> String {
        guard tag.decoded != nil else { return label(tag) }
        return label(tag) + ", " + RoundtableModel.Decoded.spokenNote
    }

    private var rulerTags: [RoundtableTag] {
        let mine = Set(entries.compactMap { model.sliceRooms[Int64($0.id)] })
        return RoundtableTagLayout.tags(rooms: model.frequencyRows, mine: mine,
                                        mentionCounts: model.mentionCounts, room: model.view(of:))
    }

    private func ruler(tags: [RoundtableTag], xs: [CGFloat], groups: [PhoneRoundtableLayout.Group],
                       dimmed: Bool) -> some View {
        return ForEach(groups, id: \.indices) { group in
            let frame = group.frame
            if !RoundtablePanelEdge.hides(frame, under: edge) {
                let members = group.indices.map { tags[$0] }
                Button {
                    if members.count == 1 { viewFrequency?(members[0].roomId) }
                    else { choices = members }
                } label: {
                    ZStack(alignment: .topLeading) {
                        ForEach(group.indices, id: \.self) { index in
                            let tag = tags[index]
                            let doubled = tag.glyph == .doubled
                            let width: CGFloat = doubled ? 18 : 10
                            let x = min(max(0, xs[index] - frame.minX - width / 2), max(0, frame.width - width))
                            HStack(spacing: 0) {
                                Image(systemName: "triangle.fill")
                                if doubled { Image(systemName: "triangle.fill") }
                            }
                            .font(.system(size: 9, weight: .bold))
                            .foregroundStyle(pinColour(tag))
                            .frame(width: width, height: 10)
                            .shadow(color: .black, radius: 1)
                            .offset(x: x, y: group.pins.minY - frame.minY)
                        }
                    }
                    .frame(width: frame.width, height: frame.height, alignment: .topLeading)
                    .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                .opacity(dimmed ? RoundtableColours.dimmedOpacity : 1)
                .accessibilityIdentifier("roundtableTag." + members[0].roomId)
                .accessibilityLabel(members.map(spokenLabel).joined(separator: ", "))
                .accessibilityHint("Inspect without tuning")
                .offset(x: frame.minX, y: frame.minY)
            }
        }
    }

    private func pinColour(_ tag: RoundtableTag) -> Color {
        if keyed, let txSlice, model.sliceRooms[Int64(txSlice)] == tag.roomId { return RoundtableColours.doubled }
        switch tag.glyph {
        case .you: return RoundtableColours.doubled
        case .doubled, .unknown: return RoundtableColours.unknown
        default: return RoundtableColours.colour(tag.glyph)
        }
    }

    @ViewBuilder private func reports(seconds: Int?, shiftedPins: [CGRect]) -> some View {
        let waterfall = layout.waterfall
        let bounds = CGRect(x: leading + 5, y: waterfall.minY + 10,
                            width: max(0, waterfall.width - leading - trailing - 10),
                            height: max(0, waterfall.height - 15))
        let readings = hold.rows
        let count = readings.count
        if let panel = PhoneRoundtableLayout.panel(in: bounds, avoiding: avoid + flags + shiftedPins, count: count) {
            let narrow = panel.frame.width < 165
            let format: RoundtableSignalFormat = narrow && model.signalFormat == .both ? .sUnits : model.signalFormat
            let extra = max(0, count - panel.capacity)
            let caption = seconds.map { "LAST TX · \($0)s" } ?? "HEARD BY \(count)"
            VStack(spacing: 0) {
                HStack(spacing: 3) {
                    Text(caption).foregroundStyle(seconds == nil ? RoundtableColours.you : RoundtableColours.unknown)
                    Spacer(minLength: 1)
                    if extra > 0 { Text(narrow ? "+\(extra)" : "+\(extra) more") }
                    Text(RoundtableTagLayout.cardFormatTitle(format)).foregroundStyle(RoundtableColours.dim)
                }
                .font(.system(size: 11, weight: .bold))
                .frame(height: PhoneRoundtableLayout.Panel.header)
                if count == 0 {
                    Text("Waiting for reports").font(.system(size: 12))
                        .frame(height: PhoneRoundtableLayout.Panel.row)
                } else {
                    LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 12), count: panel.columns),
                              spacing: 0) {
                        ForEach(Array(readings.prefix(panel.capacity).enumerated()), id: \.offset) { _, row in
                            reportRow(row, format: format, frozen: seconds != nil)
                        }
                    }
                }
            }
            .lineLimit(1)
            .minimumScaleFactor(0.75)
            .foregroundStyle(RoundtableColours.bright)
            .padding(.horizontal, 7)
            .frame(width: panel.frame.width, height: panel.frame.height)
            .background(ChromeColours.notice, in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
            .allowsHitTesting(false)
            .accessibilityElement(children: .contain)
            .accessibilityIdentifier(seconds == nil ? "roundtableReports" : "roundtableLastTX")
            .offset(x: panel.frame.minX, y: panel.frame.minY)
        }
    }

    private func reportRow(_ row: Reading, format: RoundtableSignalFormat, frozen: Bool) -> some View {
        HStack(spacing: 4) {
            Text(row.call).frame(maxWidth: 82, alignment: .leading)
            RoundtableMeterBar(fraction: RoundtableTagLayout.meterFraction(row.dbm), peak: nil,
                               style: frozen ? .ended : .talking)
                .frame(minWidth: 16)
            Text(RoundtableTagLayout.cardSignal(row.dbm, format: format, narrow: false))
                .monospacedDigit().layoutPriority(1)
        }
        .font(.system(size: 12, weight: .semibold))
        .frame(height: PhoneRoundtableLayout.Panel.row)
    }
}
