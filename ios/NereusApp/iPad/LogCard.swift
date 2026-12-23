// NereusSDR for iOS: the iPad's entry card over the band, and where it goes: clear of PTT, the button column and the frequency
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Combine
import SwiftUI

/// Where the entry card goes on the band, a pure function of how the band
/// stands. Frames are the band's own points.
struct LogCardPlace: Equatable {
    var band: CGSize
    /// What the card never touches: PTT, and the button column with what it has open.
    var never: [CGRect]
    /// The flag with the frequency the contact is made on.
    var frequency = CGRect.null
    /// The other slices' flags, which it covers only where there is no other room.
    var flags: [CGRect] = []
    /// What it keeps off where it can: VOICE, the dial and zoom.
    var rather: [CGRect] = []
    /// Where the transmit meters come, which it leaves free where the whole card has other room.
    var meters = CGRect.null
    /// The top of the screen's keyboard; the band's foot without one.
    var keyboard: CGFloat = .infinity

    static let margin: CGFloat = 8
    /// The fields under each other, and on two lines.
    static let narrow = CGSize(width: 342, height: 452)
    static let wide = CGSize(width: 530, height: 306)
    private static let sizes = [narrow, wide]
    /// Lower than this it shows too little of the form, which scrolls between its top line and its foot.
    static let leastHeight: CGFloat = 200

    /// The card's frame. Whole, or most of it with the form scrolling, off
    /// everything it can keep off; else off less; else what there is. On a small iPad with the column beside the band and the
    /// keyboard up there may be no room beside the frequency: the card then
    /// covers as little of that flag as it can, and has the frequency on its
    /// own top line. It never covers PTT or the button column, and is null
    /// where only that is possible.
    var frame: CGRect {
        let flagged = never + [frequency] + flags
        let tiers: [(clear: [CGRect], share: CGFloat)] = [
            (flagged + rather + [meters], 1), (flagged + rather, 1), (flagged + rather, 0.8), (flagged, 1), (flagged, 0.7),
            (never + [frequency], 0.7), (flagged, 0), (never + [frequency], 0),
        ]
        for tier in tiers {
            let found = Self.sizes.flatMap { places(size: $0, clear: tier.clear, share: tier.share) }
            if let best = Self.best(found) {
                return best
            }
        }
        let found = Self.sizes.flatMap { places(size: $0, clear: never, share: 0) }
        func covered(_ place: CGRect) -> CGFloat {
            let part = place.intersection(frequency)
            return part.isNull ? 0 : part.width
        }
        let least = found.map(covered).min()
        return Self.best(found.filter { covered($0) == least }) ?? .null
    }

    /// The one that shows most of the form, then the nearest to the button column, then the highest.
    private static func best(_ places: [CGRect]) -> CGRect? {
        places.min { (-shown($0), $0.minX, $0.minY) < (-shown($1), $1.minX, $1.minY) }
    }

    /// How much of the form a card shows, of the whole.
    static func shown(_ place: CGRect) -> CGFloat {
        place.height / (sizes.first { $0.width == place.width }?.height ?? place.height)
    }

    /// Whether a card at `place` may stay there: it fits, and nothing it keeps off has come under it.
    func keeps(_ place: CGRect) -> Bool {
        !place.isNull && place.minX >= 0 && place.minY >= 0 && place.maxX <= band.width && place.maxY <= foot
            && !(never + [frequency] + flags).contains { $0.intersects(place) }
    }

    private var foot: CGFloat { min(band.height, keyboard) - Self.margin }

    private func places(size: CGSize, clear: [CGRect], share: CGFloat) -> [CGRect] {
        let clear = clear.filter { !$0.isNull && !$0.isEmpty }
        let lefts = [Self.margin, band.width - Self.margin - size.width]
            + clear.flatMap { [$0.maxX + Self.margin, $0.minX - Self.margin - size.width] }
        let tops = [Self.margin] + clear.map { $0.maxY + Self.margin }
        return lefts.filter { $0 >= Self.margin && $0 + size.width <= band.width - Self.margin }.flatMap { x in
            tops.compactMap { y in
                let under = clear.filter {
                    $0.minX < x + size.width + Self.margin && $0.maxX > x - Self.margin && $0.maxY > y - Self.margin + 0.5
                }
                let height = min(size.height, min(foot, under.map { $0.minY - Self.margin }.min() ?? foot) - y)
                return height >= max(Self.leastHeight, size.height * share)
                    ? CGRect(x: x, y: y, width: size.width, height: height) : nil
            }
        }
    }
}

extension EnvironmentValues {
    /// The iPad's Log panel and card put the callsign in typing as they open; pictures leave the keyboard down.
    @Entry var logOpensKeyboard = true
}

/// The card on the band (logbook design section 9.3): the entry form with
/// no scrim, so the band beside it is tuned as ever. It opens where
/// ``LogCardPlace`` says and stays there as the radio is tuned until a flag
/// it keeps off comes under it; while this iPad transmits it never moves.
struct LogCardLayer: View {
    struct Pan {
        let slices: BandSlicesModel
        /// Where the pan starts down the band.
        let top: CGFloat
    }

    let app: AppModel
    let pans: [Pan]
    let band: CGSize
    let ptt: CGRect
    let boxes: [CGRect]
    let rather: [CGRect]
    let meters: CGRect
    let keyed: Bool
    let linkUp: Bool
    var holdObserver: ((PttHold.Action) -> Void)?
    let close: () -> Void

    @Environment(\.keyboardTop) private var keyboardTop
    @Environment(\.logOpensKeyboard) private var opensKeyboard
    /// The band's top on the screen, where the keyboard's top is measured.
    @State private var bandTop: CGFloat = 0
    @State private var tick = 0
    @State private var held = CGRect.null
    @State private var heldFor: CGSize?

    var body: some View {
        let _ = tick
        let standing = standing
        // What the room is changes with the keyboard and the band's size alone.
        let room = CGSize(width: band.width, height: min(band.height, standing.keyboard))
        let stays = heldFor == room && (keyed || standing.keeps(held))
        let place = stays ? held : standing.frame
        ZStack(alignment: .topLeading) {
            Color.clear
                .allowsHitTesting(false)
                .onGeometryChange(for: CGFloat.self) { $0.frame(in: .global).minY } action: { bandTop = $0 }
            if !place.isNull {
                EntrySheet(model: app.logEntry, transmit: app.main.transmit, slices: app.main.slices, settings: app.phoneSettings,
                           linkUp: linkUp, holdObserver: holdObserver, opensKeyboard: opensKeyboard, place: .card, close: close)
                    .background(ConnectChrome.sheetFill)
                    .clipShape(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
                    .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius)
                        .strokeBorder(ChromeColours.panelEdge, lineWidth: 1))
                    // The whole card takes its touches: none reaches the band under it.
                    .contentShape(Rectangle())
                    .shadow(color: .black.opacity(0.55), radius: 12, y: 6)
                    .frame(width: place.width, height: place.height)
                    .accessibilityElement(children: .contain)
                    .accessibilityLabel("New contact")
                    .accessibilityIdentifier("logCard")
                    .offset(x: place.minX, y: place.minY)
            }
        }
        .onChange(of: place, initial: true) { held = place; heldFor = room }
        .onChange(of: room) { heldFor = room }
        .onReceive(changes) { tick &+= 1 }
    }

    private var changes: AnyPublisher<Void, Never> {
        Publishers.MergeMany(pans.map { pan in
            pan.slices.flagPlaces.dropFirst().map { _ in }.eraseToAnyPublisher()
        }).receive(on: RunLoop.main).eraseToAnyPublisher()
    }

    private var standing: LogCardPlace {
        let never = boxes + [ptt]
        var own = CGRect.null, flags: [CGRect] = []
        let logged = Self.logged(app.main.slices)
        for pan in pans {
            for flag in pan.slices.flagPlaces.value {
                let here = flag.rect.offsetBy(dx: 0, dy: pan.top)
                if flag.id == logged {
                    own = here
                } else {
                    flags.append(here)
                }
            }
        }
        return LogCardPlace(band: band, never: never, frequency: own, flags: flags, rather: rather, meters: meters, keyboard: keyboardTop - bandTop)
    }

    /// The slice a contact is logged on: the one that transmits, else the active one.
    static func logged(_ slices: BandSlicesModel) -> Int? {
        (slices.entries.first { $0.slice.txSlice } ?? slices.active)?.id
    }
}
