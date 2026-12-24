// NereusSDR for iOS: the short message after a contact is logged, with its Undo, and where it stands on the radio screen
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Combine
import SwiftUI

/// What was just logged, and what came of its Undo.
struct LogMessage: Equatable {
    enum Kind {
        /// Undo can be pressed.
        case logged
        case undone
        /// The Undo was refused. It stays until OK is pressed.
        case refused
    }

    /// The press that logged it, which Undo takes back whole.
    let group: UUID
    let contact: UUID
    let call: String
    /// The log it is in.
    let core: String?
    var kind = Kind.logged
    var text: String
    /// Undo was pressed and is not answered yet.
    var isUndoing = false
}

/// The message as a bar. It saves or takes back a contact and has no part in keying the radio.
struct LogMessageBar: View {
    let model: EntryModel
    let message: LogMessage
    /// In the form, the height of the room kept for it, which it keeps to.
    var room: CGFloat?
    @Environment(\.dynamicTypeSize) private var type

    nonisolated static let height: CGFloat = 48

    var body: some View {
        let refused = message.kind == .refused
        HStack(spacing: 8) {
            Text(verbatim: message.text)
                .logbookFont(room == nil ? 14 : 13, .semibold)
                .foregroundStyle(refused ? ConnectChrome.warn : WorkspacePalette.litGreenText)
                .lineLimit(3)
                .minimumScaleFactor(0.6)
                .multilineTextAlignment(.leading)
                .frame(maxWidth: .infinity, alignment: .leading)
                .accessibilityIdentifier(refused ? "entry.undoRefused" : message.kind == .undone ? "entry.undone" : "entry.logged")
            switch message.kind {
            case .logged:
                button("Undo", id: "entry.undo") { Task { await model.undo() } }
                    .disabled(message.isUndoing)
                    .accessibilityHint("Takes \(message.call) out of the log again")
            case .refused: button("OK", id: "entry.undoOK") { model.dismissMessage() }
            case .undone: EmptyView()
            }
        }
        .padding(.leading, 12)
        .padding(.trailing, message.kind == .undone ? 12 : 4)
        .frame(maxWidth: .infinity, minHeight: room ?? Self.height, maxHeight: type.isAccessibilitySize ? nil : room)
        .background(fill, in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius).strokeBorder(edge, lineWidth: 1))
        // The whole bar takes its touches: none reaches what is under it.
        .contentShape(Rectangle())
        .onTapGesture {}
        .accessibilityElement(children: .contain)
    }

    private var fill: Color { message.kind == .refused ? WorkspacePalette.amberBg : WorkspacePalette.rgb(0x1C3A2A) }
    private var edge: Color { message.kind == .refused ? WorkspacePalette.amberBorder : WorkspacePalette.rgb(0x3E7E5C) }

    private func button(_ title: String, id: String, _ action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(title)
                .logbookFont(15, .bold)
                .foregroundStyle(ChromeColours.textBright)
                .padding(.horizontal, 12)
                .frame(minWidth: 52, minHeight: 44)
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .fixedSize()
        .accessibilityIdentifier(id)
    }
}

/// Where the message goes on the band, a pure function of how the band
/// stands. Frames are the band's own points.
struct LogMessagePlace: Equatable {
    var band: CGSize
    /// What it never covers: PTT, VOICE, the flags with their frequencies,
    /// the button block, and the transmit meters while they are there.
    var never: [CGRect]
    /// Where the transmit meters come, while they are not there.
    var meters = CGRect.null
    /// What it keeps off where it can: LOG, the dial and zoom.
    var rather: [CGRect] = []
    /// A phone's rounded edges sideways.
    var leadingInset: CGFloat = 0
    var trailingInset: CGFloat = 0
    var height = LogMessageBar.height

    static let margin: CGFloat = 8
    static let widths: [CGFloat] = [440, 340, 270, 200, 160]

    /// As high as it can stand, then the widest, then nearest the middle. Null where there is no room.
    var frame: CGRect {
        for clear in [never + [meters] + rather, never + rather, never + [meters], never] {
            let clear = clear.filter { !$0.isNull && !$0.isEmpty }
            // The largest text wants a taller bar, and makes do with the usual one.
            for height in Set([height, LogMessageBar.height]).sorted(by: >) {
                for width in Self.widths where width <= right - left || width == Self.widths.last {
                    if let best = best(CGSize(width: min(width, right - left), height: height), clear) {
                        return best
                    }
                }
            }
        }
        return .null
    }

    private var left: CGFloat { leadingInset + Self.margin }
    private var right: CGFloat { band.width - trailingInset - Self.margin }

    private func best(_ size: CGSize, _ clear: [CGRect]) -> CGRect? {
        let width = size.width
        let middle = (band.width - width) / 2
        let lefts = [middle, left, right - width]
            + clear.flatMap { [$0.maxX + Self.margin, $0.minX - Self.margin - width] }
        let tops = [Self.margin] + clear.map { $0.maxY + Self.margin }
        return lefts.flatMap { x in tops.map { CGRect(x: x, y: $0, width: width, height: size.height) } }
            .filter { fits($0, clear) }
            .min { ($0.minY, abs($0.minX - middle)) < ($1.minY, abs($1.minX - middle)) }
    }

    /// Whether the message may stay at `place`: nothing it never covers has come under it.
    func keeps(_ place: CGRect) -> Bool { !place.isNull && place.height <= height && fits(place, never.filter { !$0.isNull }) }

    private func fits(_ place: CGRect, _ clear: [CGRect]) -> Bool {
        place.minX >= left - 0.5 && place.maxX <= right + 0.5 && place.minY >= Self.margin - 0.5
            && place.maxY <= band.height - Self.margin + 0.5 && !clear.contains { $0.intersects(place) }
    }
}

/// The message on the radio screen, once the form it was logged in is gone.
/// It stays where it opened while the radio is tuned, until a flag comes there.
struct LogMessageLayer: View {
    let model: EntryModel
    let pans: [LogCardLayer.Pan]
    let band: CGSize
    /// PTT, VOICE and the button block.
    let never: [CGRect]
    /// The transmit meters, or while receiving where they would come.
    let meters: CGRect
    let keyed: Bool
    let rather: [CGRect]
    var leadingInset: CGFloat = 0
    var trailingInset: CGFloat = 0
    @ScaledMetric(relativeTo: .body) private var height = LogMessageBar.height
    @State private var held = CGRect.null
    /// The flags, on the band.
    @State private var flags: [CGRect] = []

    var body: some View {
        if let message = model.message {
            let standing = LogMessagePlace(
                band: band, never: never + flags + (keyed ? [meters] : []), meters: keyed ? .null : meters, rather: rather, leadingInset: leadingInset, trailingInset: trailingInset, height: max(LogMessageBar.height, height.rounded()))
            let place = standing.keeps(held) ? held : standing.frame
            ZStack(alignment: .topLeading) {
                Color.clear.allowsHitTesting(false)
                if !place.isNull {
                    LogMessageBar(model: model, message: message)
                        .frame(width: place.width, height: place.height)
                        .shadow(color: .black.opacity(0.5), radius: 8, y: 4)
                        .accessibilityIdentifier("logMessage")
                        .offset(x: place.minX, y: place.minY)
                }
            }
            .onChange(of: place, initial: true) {
                held = place
                model.messageIsOutOfSight = keyed && place.isNull
            }
            .onDisappear {
                held = .null
                model.messageIsOutOfSight = false
            }
            .onReceive(changes) { _ in readFlags() }
            .onAppear(perform: readFlags)
        }
    }

    private func readFlags() {
        let now = pans.flatMap { pan in pan.slices.flagPlaces.value.map { $0.rect.offsetBy(dx: 0, dy: pan.top) } }
        if now != flags {
            flags = now
        }
    }

    /// Each pan's flags, the present ones first: drawn again before a change
    /// arrived, this view listens anew and must not miss it.
    private var changes: AnyPublisher<Void, Never> {
        Publishers.MergeMany(pans.map { pan in
            pan.slices.flagPlaces.map { _ in }.eraseToAnyPublisher()
        }).receive(on: RunLoop.main).eraseToAnyPublisher()
    }
}
