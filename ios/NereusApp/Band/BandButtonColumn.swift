// NereusSDR for iOS: the desktop's button column at the band's top-left, on the iPad and the phone held sideways, and the menus it opens
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-22: Station logbook plan Tasks 32 and 34, a LOG row on a phone held sideways and on the iPad.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-23: Station logbook plan Task 34, the column's clearance read by the logging card's meters.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import NereusBand
import SwiftUI

/// What the band column has open beside it (R-IOS-58, spec DC7).
enum BandColumnMenu: Hashable {
    case band
    case antenna
    case display
    case vax
    case attenuator
}

/// The frames the band column puts on the band, in ``BandColumnLayout/space``:
/// the column itself and, while one is open, its pill or menu. `MainScreen`
/// reads them to keep the PTT and the keyed meters clear (spec DC8).
struct BandColumnFrameKey: PreferenceKey {
    static let defaultValue: [CGRect] = []

    static func reduce(value: inout [CGRect], nextValue: () -> [CGRect]) {
        value.append(contentsOf: nextValue())
    }
}

/// Where the column, its menus, the PTT and the keyed meters go.
@MainActor
enum BandColumnLayout {
    /// The band's coordinate space, which the column's frames are in.
    static let space = "bandColumnSpace"
    /// The desktop's 68 by 22 buttons drawn 80 by 30 for a finger, as the
    /// board draws them (spec section 12 item 10).
    // From src/gui/SpectrumOverlayPanel.cpp:250-251 (kBtnW 68, kBtnH 22), drawn larger for a finger
    static let buttonWidth: CGFloat = 80
    static let buttonHeight: CGFloat = 30
    // From src/gui/SpectrumOverlayPanel.cpp:254-255 (kPad 2, kGap 2)
    static let padding: CGFloat = 2
    static let gap: CGFloat = 2
    /// The column's place from the band's top-left, as the desktop puts its strip at (4, 4).
    static let origin: CGFloat = 4
    /// The column's width, its padding included.
    static let columnWidth = buttonWidth + 2 * padding
    /// The column's buttons: ◀, +RX, +TNF, BAND, ANT, Display, VAX and ATT.
    static let buttonCount = 8

    /// The column's height with `rows` buttons down it, its padding included.
    static func columnHeight(rows: Int) -> CGFloat {
        CGFloat(rows) * buttonHeight + CGFloat(max(rows - 1, 0)) * gap + 2 * padding
    }

    /// The column's width with `columns` columns of buttons side by side.
    static func columnWidth(columns: Int) -> CGFloat {
        CGFloat(columns) * buttonWidth + CGFloat(max(columns - 1, 0)) * gap + 2 * padding
    }

    /// How many columns the buttons take on a band `bandHeight` tall: one
    /// while all eight fit down the band, else two columns of four side by
    /// side, all in view (spec DC14, JJ 2026-10-24). `log` says the block
    /// has its LOG row too, a ninth.
    /// `wide` says a control of the pan's foot stands where LOG's row would
    /// come down to in one column (``logMeets``).
    static func columns(bandHeight: CGFloat, log: Bool = false, wide: Bool = false) -> Int {
        log && wide ? 2 : columnHeight(rows: buttonCount + (log ? 1 : 0)) <= menuMaxHeight(bandHeight: bandHeight) ? 1 : 2
    }

    /// The rows down the block: LOG's is as wide as the block, under the others.
    static func rows(columns: Int, log: Bool = false) -> Int {
        buttonCount / columns + (log ? 1 : 0)
    }

    /// LOG's row, the block's last.
    static func logFrame(bandHeight: CGFloat, leadingInset: CGFloat) -> CGRect {
        let block = frame(bandHeight: bandHeight, leadingInset: leadingInset, folded: false, log: true)
        return CGRect(x: block.minX + padding, y: block.maxY - padding - buttonHeight,
                      width: block.width - 2 * padding, height: buttonHeight)
    }

    /// Whether the block in one column would come down on `controls` with LOG
    /// (zoom at the foot of one of the iPad's stacked pans).
    static func logMeets(_ controls: [CGRect], bandHeight: CGFloat, leadingInset: CGFloat) -> Bool {
        let block = frame(bandHeight: bandHeight, leadingInset: leadingInset, folded: false, log: true)
            .insetBy(dx: -clearance, dy: -clearance)
        return columns(bandHeight: bandHeight, log: true) == 1 && controls.contains { $0.intersects(block) }
    }

    /// Whether LOG gives way to an open menu of the column: on a band where
    /// LOG makes the column two wide, the menu would stand further right and
    /// take PTT with it. Without LOG both are where they always were.
    static func logWaits(bandHeight: CGFloat, menuOpen: Bool, wide: Bool = false) -> Bool {
        menuOpen && columns(bandHeight: bandHeight, log: true, wide: wide) != columns(bandHeight: bandHeight)
    }

    /// The column's reported frames as they are without LOG, which PTT keeps
    /// to so that LOG never moves it. The block with LOG ends above PTT
    /// where LOG makes it wider (``LogButtonTests``).
    static func withoutLog(_ boxes: [CGRect], bandHeight: CGFloat) -> [CGRect] {
        let own = PttLatch.columnFrames(boxes)
        let width = columnWidth(columns: columns(bandHeight: bandHeight))
        return boxes.map { box in
            own.contains(box)
                ? CGRect(x: box.minX, y: box.minY, width: min(box.width, width), height: box.height) : box
        }
    }

    /// Where the column stands on the band, which the Roundtable card and tags keep off.
    static func frame(bandHeight: CGFloat, leadingInset: CGFloat, folded: Bool, log: Bool = false, wide: Bool = false) -> CGRect {
        let columns = folded ? 1 : columns(bandHeight: bandHeight, log: log, wide: wide)
        let rows = folded ? 1 : rows(columns: columns, log: log)
        return CGRect(x: leadingInset + origin, y: origin, width: columnWidth(columns: columns),
                      height: min(columnHeight(rows: rows), menuMaxHeight(bandHeight: bandHeight)))
    }

    /// Between the column and a menu beside it.
    static let menuGap: CGFloat = 2
    /// The space the PTT and the keyed meters keep from what is open.
    nonisolated static let clearance: CGFloat = 8
    /// The menus' widths: the band grid four across (as the board's
    /// `.dp-bandgrid`), the flag's antenna menu, the VAX channels, the step
    /// attenuator, and the pill (the board's `.dp-pill`, 340).
    static let bandMenuWidth: CGFloat = 236
    static let bandMenuPadding: CGFloat = 8
    static let antennaMenuWidth = FlagPopoverLayer.antennaMenuWidth
    static let vaxMenuWidth: CGFloat = 270
    static let attenuatorMenuWidth: CGFloat = 290
    static let pillWidth: CGFloat = 340

    /// How many panels the BAND menu's grid and band stack take: side by side
    /// on the phone held sideways and on any band short enough for two
    /// columns, with a hairline between them, and stacked otherwise.
    static func bandMenuPanels(columns: Int, leadingInset: CGFloat) -> Int {
        columns == 2 || leadingInset > 0 ? 2 : 1
    }

    /// The width of `menu`, the BAND menu's in `panels` panels.
    static func width(of menu: BandColumnMenu, panels: Int = 1) -> CGFloat {
        switch menu {
        case .band: panels == 2 ? 2 * bandMenuWidth + 1 : bandMenuWidth
        case .antenna: antennaMenuWidth
        case .display: pillWidth
        case .vax: vaxMenuWidth
        case .attenuator: attenuatorMenuWidth
        }
    }

    /// The tallest a menu or the pill may be: down to the band's foot, less
    /// the column's top margin, so it never runs past the band and scrolls
    /// instead (spec DC7, DC8).
    static func menuMaxHeight(bandHeight: CGFloat) -> CGFloat {
        max(60, bandHeight - 2 * origin)
    }

    /// Where the pan at `index` of `count` starts down a band `bandHeight`
    /// tall, as ``PanStack`` lays them: equal shares with a 1-point hairline
    /// between each two.
    static func panTop(index: Int, count: Int, bandHeight: CGFloat) -> CGFloat {
        guard count > 1, index > 0 else {
            return 0
        }
        let share = (bandHeight - CGFloat(count - 1)) / CGFloat(count)
        return CGFloat(index) * (share + 1)
    }

    /// The PTT's frame: at `home`, or just right of whatever of the column's
    /// frames reaches down to its row (the board's `shiftSideways`); then
    /// right of any full flag it would sit on, so it never covers a flag's
    /// words (`flags`, the band's ``BandSlicesModel/flagRects``). While
    /// `keyed` it keeps off the column alone and leaves the flags be, so the
    /// keyed meters above it keep their room (spec DC15, JJ 2026-10-25).
    /// Never past `maxX`, the band's right edge less its insets: with more
    /// flags than fit it stops there, on the last.
    static func pttFrame(home: CGRect, avoid: [CGRect], flags: [CGRect] = [], keyed: Bool = false,
                         maxX: CGFloat = .infinity) -> CGRect {
        var frame = home
        let reaching = avoid.filter { $0.maxY > home.minY && $0.minY < home.maxY }
        if let edge = reaching.map(\.maxX).max(), edge + clearance > home.minX {
            frame.origin.x = edge + clearance
        }
        guard !keyed else {
            return frame
        }
        let beside = frame.minX
        let inRow = flags.filter { $0.maxY > home.minY && $0.minY < home.maxY }
        // Each step moves right past one flag, so this ends.
        for _ in 0...inRow.count {
            guard let edge = inRow.filter({ $0.minX < frame.maxX + clearance && $0.maxX + clearance > frame.minX })
                .map(\.maxX).max() else {
                break
            }
            frame.origin.x = edge + clearance
        }
        frame.origin.x = max(beside, min(frame.minX, maxX - frame.width))
        return frame
    }

    /// The column's note from the foot of the band: clear of the zoom buttons.
    static let noteBottomInset = ZoomButtons.inset + ZoomButtons.buttonSize.height + clearance
    /// The column's note from the band's right edge.
    static let noteTrailingInset: CGFloat = 12
    /// The narrowest the note goes in a gap before it takes the widest one.
    static let noteMinWidth: CGFloat = 160

    /// Where the column's note goes (the board's `.dp-colnote`): at the
    /// band's lower right, above the zoom buttons, no wider than `maxWidth`,
    /// in the rightmost gap between what it keeps clear of (`avoid`: the
    /// column, its open menu or pill, the flags and the PTT) that is wide
    /// enough, else in the widest.
    static func notePlace(bandSize: CGSize, trailingInset: CGFloat, height: CGFloat, maxWidth: CGFloat,
                          avoid: [CGRect]) -> CGRect {
        let bottom = bandSize.height - noteBottomInset
        let top = bottom - height
        let right = bandSize.width - trailingInset - noteTrailingInset
        var gaps: [(start: CGFloat, end: CGFloat)] = []
        var cursor: CGFloat = 0
        for blocker in avoid.filter({ $0.minY < bottom && $0.maxY > top }).sorted(by: { $0.minX < $1.minX }) {
            if blocker.minX - clearance > cursor {
                gaps.append((cursor, min(blocker.minX - clearance, right)))
            }
            cursor = max(cursor, blocker.maxX + clearance)
        }
        if right > cursor {
            gaps.append((cursor, right))
        }
        gaps = gaps.filter { $0.end > $0.start }
        let gap = gaps.last { $0.end - $0.start >= noteMinWidth }
            ?? gaps.max { $0.end - $0.start < $1.end - $1.start }
            ?? (right - noteMinWidth, right)
        let width = min(maxWidth, gap.end - gap.start)
        return CGRect(x: gap.end - width, y: top, width: width, height: height)
    }

    /// Where the keyed meters go.
    struct KeyedPlace: Equatable {
        let top: CGFloat
        /// The meters' region starts this far in from the band's left.
        let leading: CGFloat
        /// The meters sit at the region's left edge (above the PTT) rather than centred in it.
        let alignLeading: Bool
        /// The region ends this far in from the band's right: beside a PTT
        /// held in their rows (``PttLatch``).
        var trailing: CGFloat = 0
        /// The height the meters are cut to, above a PTT with less room over
        /// it than their height; nil at their own height.
        var shortened: CGFloat?
    }

    /// The keyed meters' place: as today while nothing of the column's
    /// reaches their height; centred right of it while they fit there;
    /// above the moved PTT, at its left, when they don't (the board's meters
    /// "beside it or above it"), moved left as far as they must to keep
    /// `needed`, never onto what is left of the PTT in their rows. With the
    /// PTT `held` at a moved spot (``PttLatch``) in their rows: beside it,
    /// right or else left, at full width while they fit there; else on the
    /// wider side, narrowed to fit down to `narrowest` (the manager's
    /// ruling, 2026-10-25, for JJ's veto), inside `leadingInset` and
    /// `trailingInset` and clear of the band's own `bandControls` (zoom, the
    /// knob or the thumbwheel) in their rows; else above it (the PR 653
    /// re-review, Minors 1 and 4).
    ///
    /// Above a `held` PTT they never overlap it: with less room over it
    /// than their `height` they are cut to fit that room, down to
    /// `minHeight`, the shortest that keeps every button and tab in them a
    /// 44 point target; only where even that does not fit do they start at
    /// the band's top at `minHeight`, under the PTT, which draws on top and
    /// stays tappable (the controller's ruling for JJ's veto, the PR 653
    /// re-review d, Minor 1). Above a PTT that is not held they keep their
    /// own `height` and their top as before that ruling, which leaves the
    /// keyed meters unchanged everywhere else (the manager's ruling; the
    /// PR 653 re-review e, Minor N2). Moved left, either way, they keep
    /// clear of `bandControls` in their rows (re-review d, Minor A), but
    /// never past the floor (the leading inset, or the box before the PTT):
    /// where the floor leaves too little room before a control, they keep
    /// their full width from the floor and reach over that control's left
    /// part, drawn over it.
    static func keyedPlace(top: CGFloat, height: CGFloat, bandWidth: CGFloat, needed: CGFloat,
                           avoid: [CGRect], ptt: CGRect?, held: Bool = false, narrowest: CGFloat = .infinity,
                           leadingInset: CGFloat = 0, trailingInset: CGFloat = 0,
                           bandControls: [CGRect] = [], minHeight: CGFloat? = nil) -> KeyedPlace {
        let inRows = { (rect: CGRect) in rect.minY < top + height && rect.maxY > top }
        let reaching = avoid.filter(inRows)
        guard let edge = reaching.map(\.maxX).max() else {
            return KeyedPlace(top: top, leading: 0, alignLeading: false)
        }
        // Above the PTT, at its left: moved left as far as the meters must
        // to keep their full width (inside the insets when `held`, as
        // beside a held PTT, and clear of the band's controls in their
        // rows), but never onto what is left of the PTT in their rows.
        func above(_ ptt: CGRect, held: Bool) -> KeyedPlace {
            // The room over the PTT. Over a held one: their own height, else
            // cut to fit, never below `minHeight`. Over one not held: their
            // own height, as before the cut (re-review e, Minor N2).
            let room = ptt.minY - 6
            let shortest = held ? min(height, minHeight ?? height) : height
            let shown = room >= height ? height : max(shortest, room)
            let aboveTop = max(0, room - shown)
            let before = reaching.filter { $0 != ptt && $0.midX < ptt.midX }.map(\.maxX).max()
            let floor = max(0, held ? leadingInset - 10 : 0, before.map { $0 + clearance - 10 } ?? 0)
            // Where the gauges must end: inside the band (and its inset), short of a control right of the PTT.
            let controls = bandControls.filter { $0.minY < aboveTop + shown && $0.maxY > aboveTop && $0.midX > ptt.midX }
            let end = min(bandWidth - (held ? trailingInset : 0) - 10,
                          controls.map { $0.minX - clearance }.min() ?? .infinity)
            let leading = max(floor, min(ptt.minX - 10, end - needed - 10))
            return KeyedPlace(top: aboveTop, leading: leading, alignLeading: true,
                              shortened: shown < height ? shown : nil)
        }
        if held, let ptt, reaching.contains(ptt) {
            let others = reaching.filter { $0 != ptt } + bandControls.filter(inRows)
            // Where the meters' gauges may start and end on each side of the PTT.
            let before = others.filter { $0.midX < ptt.midX }.map(\.maxX).max() ?? 0
            let after = others.filter { $0.midX > ptt.midX }.map(\.minX).min() ?? .infinity
            let left = (start: max(leadingInset, before + clearance), end: ptt.minX - clearance)
            let right = (start: ptt.maxX + clearance, end: min(bandWidth - trailingInset, after - clearance))
            func place(_ side: (start: CGFloat, end: CGFloat)) -> KeyedPlace {
                KeyedPlace(top: top, leading: side.start - 10, alignLeading: false,
                           trailing: bandWidth - side.end - 10)
            }
            if let full = [right, left].first(where: { $0.end - $0.start >= needed }) {
                return place(full)
            }
            let wider = right.end - right.start >= left.end - left.start ? right : left
            if wider.end - wider.start >= narrowest {
                return place(wider)
            }
            // Neither side keeps 44 point targets: above it.
            return above(ptt, held: true)
        }
        // The meters' own 10 point side margins sit inside the region.
        let leading = edge + clearance - 10
        if bandWidth - leading >= needed + 20 {
            return KeyedPlace(top: top, leading: leading, alignLeading: false)
        }
        if let ptt {
            return above(ptt, held: false)
        }
        return KeyedPlace(top: top, leading: leading, alignLeading: false)
    }
}

/// Where the PTT was when this phone's transmitting began, held for the
/// whole key (spec DC15 as amended after the PR 653 review: the manager's
/// ruling, 2026-10-25, for JJ's veto): the tap that unkeys lands where
/// the tap that keyed did, whatever the flags or the column do meanwhile.
/// Receiving it follows the PTT's usual place; keyed it keeps its place
/// across the band and follows its home up or down as the band changes
/// height (a rotation, Stage Manager, a row coming or going: the PR 653
/// re-review, Minor 2), while that spot still stands on the band. Once it
/// would not (past the band's right edge, left of the PTT's home, or on the
/// band column grown from one column to two: re-review d, Minor B) the
/// PTT takes its keyed place (DC15's, beside the column, over any flag)
/// and holds that.
struct PttLatch: Equatable {
    /// Where the PTT is held, on its home's row when it was last laid out.
    let frame: CGRect

    /// What the latch hangs on, for a view's `onChange`.
    struct Inputs: Equatable {
        let keyed: Bool
        let home: CGRect
        let maxX: CGFloat
        /// The PTT's place while receiving (``BandColumnLayout/pttFrame(home:avoid:flags:keyed:maxX:)``).
        let receive: CGRect
        /// Its place keyed with nothing held: the same call with `keyed` (DC15's place).
        let keyedRule: CGRect
        /// The band column's own frames (not its open menus), which the held
        /// place must not cross: on a band that turns the column from one
        /// column into two while keyed (the PR 653 re-review d, Minor B).
        var column: [CGRect] = []
    }

    /// The held place for this layout: its x, on `home`'s row; nil when
    /// that is no longer on the band (past `maxX`, or left of `home`) or
    /// would cross the band column (`column`).
    func place(home: CGRect, maxX: CGFloat, column: [CGRect] = []) -> CGRect? {
        let held = CGRect(x: frame.minX, y: home.minY, width: frame.width, height: frame.height)
        guard held.maxX <= maxX, held.minX >= home.minX, !column.contains(where: { $0.intersects(held) }) else {
            return nil
        }
        return held
    }

    /// Where the PTT is drawn.
    static func shown(_ latch: PttLatch?, _ inputs: Inputs) -> CGRect {
        guard inputs.keyed else {
            return inputs.receive
        }
        return latch?.place(home: inputs.home, maxX: inputs.maxX, column: inputs.column) ?? inputs.keyedRule
    }

    /// The band column's own frames among `boxes` (``BandColumnFrameKey``:
    /// each pan's column and its open menu or pill): those at the band's
    /// left, since a menu always opens right of its column.
    static func columnFrames(_ boxes: [CGRect]) -> [CGRect] {
        guard let left = boxes.map(\.minX).min() else {
            return []
        }
        return boxes.filter { $0.minX < left + 0.5 }
    }

    /// The latch after a layout: receiving, the place the PTT is drawn at;
    /// keyed, what it held while that stays on the band, else the keyed place.
    static func next(_ latch: PttLatch?, _ inputs: Inputs) -> PttLatch {
        PttLatch(frame: shown(latch, inputs))
    }
}

/// The PTT's ``PttLatch``, shared by the views that place the PTT, the keyed
/// meters and the column's note. A reference the screen holds without
/// watching, so a flag's move redraws only the views that follow it.
@MainActor
final class PttLatchHold: ObservableObject {
    @Published private(set) var latch: PttLatch?

    func update(_ inputs: PttLatch.Inputs) {
        let next = PttLatch.next(latch, inputs)
        if next != latch {
            latch = next
        }
    }
}

/// The desktop's button column (SpectrumOverlayPanel's strip) at the band's
/// top-left inside the safe area, on the iPad and the phone held sideways
/// (R-IOS-58, spec DC7, DC8, 6.2): ◀, +RX, +TNF, BAND, ANT, Display, VAX
/// and ATT, each 30 points tall at every text size, the open one in the
/// glass. ◀ folds it to one button and back. BAND, ANT, VAX and ATT open
/// the menus the phone already has beside the column, Display the pill; one
/// is open at a time and a tap anywhere else on the band closes it. A
/// button that cannot act stays, greyed, with its reason beside it.
///
/// On a band too short for all eight down it (the phone sideways) the
/// buttons stand in two columns of four side by side, read down the first
/// and then the second, all in view (spec DC14). What the column did, and
/// what the last Add a pan or Close this pan did, shows for a moment at the
/// band's lower right, clear of the column, its menus, the flags and the
/// PTT (the board's `.dp-colnote`).
///
/// The view fills the band; only the column, the open menu and the layer
/// that closes it take touches.
struct BandButtonColumn: View {
    let pan: PanIdentity
    @Binding var open: BandColumnMenu?
    @Binding var folded: Bool
    let main: MainScreenModel
    @ObservedObject var sheet: PanSheetModel
    @ObservedObject var slices: BandSlicesModel
    /// The pans, for the status line on the pan last touched's band.
    @ObservedObject var stack: PanStackModel
    /// This pan's flags' menus (ANT, VAX), its pill's model and its band.
    let controls: PanControls
    /// The pill's open tab, kept while it closes and opens.
    @Binding var displayTab: DisplayPillTab
    /// The phone's rounded edges sideways; 0 on the iPad.
    var leadingInset: CGFloat = 0
    var trailingInset: CGFloat = 0
    let openSetup: () -> Void
    let onSetupDefaults: (DisplayPillTab, PanIdentity) -> Void
    let onOpenPage: (String) -> Void
    let onOpen: (PanIdentity) -> Void
    /// Where the PTT is held while keyed (``PttLatch``), for the note to keep clear of.
    var pttHold: PttLatchHold?
    /// Whether an RX or TX panel is open over the band, which hides the buttons
    /// from VoiceOver. An open menu is closed by the panel.
    var underPanel = false
    /// LOG's action, where the block has its row; nil without it.
    var openLog: (() -> Void)?
    @Environment(\.logIsWide) private var logIsWide
    @Environment(\.iPadLayout) private var iPadLayout

    /// The Core's words for the column's last refused request, shown for a moment.
    @State private var shownNote: String?
    @State private var noteGeneration = 0
    /// The pans' status line while it shows.
    @State private var shownStatus: String?
    /// The note's height as drawn, for its place.
    @State private var noteHeight: CGFloat = 30

    /// How long a note stays: the board's 3.2 s (its `say`). A shot test
    /// may hold it longer to draw it.
    static var noteDuration: Duration = .milliseconds(3200)
    /// The note's widest: the board's 360 sideways, 420 on the iPad.
    static let noteMaxWidthSideways: CGFloat = 360
    static let noteMaxWidth: CGFloat = 420
    /// The desktop's ◀ and ▶.
    // From src/gui/SpectrumOverlayPanel.cpp:815-816 ("◀" expanded, "▶" folded)
    static let foldText = "\u{25C0}"
    static let unfoldText = "\u{25B6}"

    init(pan: PanIdentity, open: Binding<BandColumnMenu?>, folded: Binding<Bool>, main: MainScreenModel,
         displayTab: Binding<DisplayPillTab>, leadingInset: CGFloat = 0, trailingInset: CGFloat = 0,
         openSetup: @escaping () -> Void,
         onSetupDefaults: @escaping (DisplayPillTab, PanIdentity) -> Void,
         onOpenPage: @escaping (String) -> Void, onOpen: @escaping (PanIdentity) -> Void,
         pttHold: PttLatchHold? = nil, underPanel: Bool = false, openLog: (() -> Void)? = nil) {
        self.pan = pan
        _open = open
        _folded = folded
        self.main = main
        let controls = main.controls(for: pan)
        self.controls = controls
        sheet = controls.sheet
        slices = controls.band.slices
        stack = main.panStack
        _displayTab = displayTab
        self.leadingInset = leadingInset
        self.trailingInset = trailingInset
        self.openSetup = openSetup
        self.onSetupDefaults = onSetupDefaults
        self.onOpenPage = onOpenPage
        self.onOpen = onOpen
        self.pttHold = pttHold
        self.underPanel = underPanel
        self.openLog = openLog
    }

    var body: some View {
        GeometryReader { proxy in
            let x = leadingInset + BandColumnLayout.origin
            let y = BandColumnLayout.origin
            let maxHeight = BandColumnLayout.menuMaxHeight(bandHeight: proxy.size.height)
            let columns = folded ? 1 : BandColumnLayout.columns(bandHeight: proxy.size.height, log: openLog != nil, wide: logIsWide)
            let columnWidth = BandColumnLayout.columnWidth(columns: columns)
            ZStack(alignment: .topLeading) {
                if open != nil {
                    Color.black.opacity(0.001)
                        .contentShape(Rectangle())
                        .onTapGesture { open = nil }
                        .accessibilityLabel("Close the menu")
                        .accessibilityAddTraits(.isButton)
                        .accessibilityIdentifier("bandColumnClose")
                }
                // Two columns of four fit every band the phone draws; on a
                // band too short even for those they scroll, the open
                // button kept in view.
                ViewThatFits(in: .vertical) {
                    column(columns: columns)
                    ScrollViewReader { reader in
                        ScrollView(.vertical, showsIndicators: false) { column(columns: columns) }
                            .frame(width: columnWidth)
                            .onAppear { reveal(open, reader) }
                            .onChange(of: open) { _, menu in reveal(menu, reader) }
                    }
                }
                .frame(maxHeight: maxHeight, alignment: .top)
                .reportsBandColumnFrame()
                .padding(.leading, x)
                .padding(.top, y)
                // Where the column scrolls instead, it cuts off what is beside it.
                if !folded, BandColumnLayout.columnHeight(
                    rows: BandColumnLayout.rows(columns: columns, log: openLog != nil)) <= maxHeight {
                    reason(rxReason, row: 1, columns: columns)
                        .padding(.leading, x)
                        .padding(.top, y)
                    reason(tnfReason, row: 2, columns: columns)
                        .padding(.leading, x)
                        .padding(.top, y)
                }
                if let open, !folded {
                    menu(open, columns: columns)
                        .frame(maxHeight: maxHeight, alignment: .top)
                        .padding(.leading, x + columnWidth + BandColumnLayout.menuGap)
                        .padding(.top, y)
                        .transition(.opacity)
                }
                note(bandSize: proxy.size, x: x, y: y, columnWidth: columnWidth, columns: columns,
                     maxHeight: maxHeight)
                if open == .attenuator {
                    ColumnPadLayer(modes: main.modes)
                }
            }
            .frame(width: proxy.size.width, height: proxy.size.height, alignment: .topLeading)
        }
        .onChange(of: folded) { _, isFolded in
            if isFolded {
                open = nil
            }
        }
        .onChange(of: sheet.note) { _, note in
            show(note)
        }
        // The pans' status line, on the pan last touched, while it is new.
        .task(id: StatusShown(serial: stack.statusSerial, here: stack.lastTouched == pan)) {
            await showStatus()
        }
    }

    /// What the status line's showing follows.
    private struct StatusShown: Equatable {
        let serial: Int
        let here: Bool
    }

    // MARK: The note

    /// The status line and the column's refusal at the band's lower right.
    @ViewBuilder
    private func note(bandSize: CGSize, x: CGFloat, y: CGFloat, columnWidth: CGFloat, columns: Int,
                      maxHeight: CGFloat) -> some View {
        if shownStatus != nil || shownNote != nil {
            let place = notePlace(bandSize: bandSize, x: x, y: y, columnWidth: columnWidth, columns: columns,
                                  maxHeight: maxHeight)
            VStack(alignment: .trailing, spacing: 4) {
                if let shownStatus {
                    // What the last Add a pan or Close this pan did (spec section 6.3).
                    noteText(shownStatus, colour: ChromeColours.text)
                        .accessibilityIdentifier("bandColumnPanStatus")
                }
                if let shownNote {
                    noteText(shownNote, colour: ChromeColours.refusalText)
                        .accessibilityIdentifier("bandColumnNote")
                }
            }
            .frame(width: place.width, alignment: .trailing)
            .onGeometryChange(for: CGFloat.self) { $0.size.height } action: { noteHeight = $0 }
            .offset(x: place.minX, y: place.minY)
            .allowsHitTesting(false)
            .transition(.opacity)
        }
    }

    private func noteText(_ text: String, colour: Color) -> some View {
        Text(text)
            .font(.system(size: 12))
            .foregroundStyle(colour)
            .lineSpacing(2)
            .fixedSize(horizontal: false, vertical: true)
            .padding(.horizontal, 10)
            .padding(.vertical, 6)
            .workspacePanel()
    }

    /// The note's place, clear of the column, its open menu or pill, the
    /// flags and where the PTT goes.
    private func notePlace(bandSize: CGSize, x: CGFloat, y: CGFloat, columnWidth: CGFloat, columns: Int,
                           maxHeight: CGFloat) -> CGRect {
        let rows = folded ? 1 : BandColumnLayout.rows(columns: columns, log: openLog != nil)
        let column = CGRect(x: x, y: y, width: columnWidth,
                            height: min(BandColumnLayout.columnHeight(rows: rows), maxHeight))
        var avoid = [column]
        if let open, !folded {
            // The menu's full height: what it draws is never taller.
            avoid.append(CGRect(x: column.maxX + BandColumnLayout.menuGap, y: y,
                                width: BandColumnLayout.width(of: open, panels: bandMenuPanels(columns: columns)),
                                height: maxHeight))
        }
        let flags = slices.flagRects
        let home = PttButton.frame(bandSize: bandSize, leadingInset: leadingInset)
        let keyed = main.transmit.ptt.transmitting
        let maxX = bandSize.width - trailingInset - PttButton.inset
        // Keyed, the PTT stays where it was when transmitting began (PttLatch).
        // LOG does not move it.
        let around = BandColumnLayout.withoutLog(avoid, bandHeight: bandSize.height)
        let ptt = PttLatch.shown(pttHold?.latch, PttLatch.Inputs(
            keyed: keyed, home: home, maxX: maxX,
            receive: BandColumnLayout.pttFrame(home: home, avoid: around, flags: flags, maxX: maxX),
            keyedRule: BandColumnLayout.pttFrame(home: home, avoid: around, flags: flags, keyed: true, maxX: maxX),
            column: PttLatch.columnFrames(around)))
        return BandColumnLayout.notePlace(bandSize: bandSize, trailingInset: trailingInset, height: noteHeight,
                                          maxWidth: leadingInset > 0 ? Self.noteMaxWidthSideways
                                              : Self.noteMaxWidth,
                                          avoid: avoid + flags + slices.heardLineRects + [ptt])
    }

    private func show(_ note: String?) {
        noteGeneration &+= 1
        let generation = noteGeneration
        shownNote = note
        guard note != nil else {
            return
        }
        Task { @MainActor in
            try? await Task.sleep(for: Self.noteDuration)
            if generation == noteGeneration {
                shownNote = nil
            }
        }
    }

    /// Shows the pans' status line for what is left of its moment, on the
    /// pan last touched: a pan's band drawn just after (Pan 1's alone
    /// again after Close this pan) still shows it.
    private func showStatus() async {
        guard stack.lastTouched == pan, let status = stack.status, let since = stack.statusSince else {
            shownStatus = nil
            return
        }
        let left = Self.noteDuration - (ContinuousClock.now - since)
        guard left > .zero else {
            shownStatus = nil
            return
        }
        shownStatus = status
        try? await Task.sleep(for: left)
        if !Task.isCancelled {
            shownStatus = nil
        }
    }

    // MARK: The column

    /// The buttons in their order: down one column, or down the first of
    /// two and then the second (spec DC14).
    @ViewBuilder
    private func column(columns: Int) -> some View {
        Group {
            if folded {
                foldButton
            } else if columns > 1 {
                VStack(alignment: .leading, spacing: BandColumnLayout.gap) {
                HStack(alignment: .top, spacing: BandColumnLayout.gap) {
                    VStack(alignment: .leading, spacing: BandColumnLayout.gap) {
                        foldButton
                        rxButton
                        tnfButton
                        // From src/gui/SpectrumOverlayPanel.cpp:500-535 ("BAND", "ANT", "Display", "VAX", "ATT"), in its order
                        menuButton("BAND", .band, id: "band")
                    }
                    VStack(alignment: .leading, spacing: BandColumnLayout.gap) {
                        menuButton("ANT", .antenna, id: "antenna")
                        menuButton("Display", .display, id: "display")
                        menuButton("VAX", .vax, id: "vax")
                        menuButton("ATT", .attenuator, id: "attenuator")
                    }
                }
                logRow(columns: columns)
                }
            } else {
                VStack(alignment: .leading, spacing: BandColumnLayout.gap) {
                    foldButton
                    rxButton
                    tnfButton
                    // From src/gui/SpectrumOverlayPanel.cpp:500-535 ("BAND", "ANT", "Display", "VAX", "ATT"), in its order
                    menuButton("BAND", .band, id: "band")
                    menuButton("ANT", .antenna, id: "antenna")
                    menuButton("Display", .display, id: "display")
                    menuButton("VAX", .vax, id: "vax")
                    menuButton("ATT", .attenuator, id: "attenuator")
                    logRow(columns: columns)
                }
            }
        }
        .padding(BandColumnLayout.padding)
        .accessibilityElement(children: .contain)
        .accessibilityLabel(pan.title)
        .accessibilityIdentifier("bandColumn")
        .hiddenUnderPanel(underPanel)
    }

    private var rxReason: String? { sheet.addSliceOnPanReason(radio: main.radioName) }

    private var tnfReason: String? { sheet.canAddNotch ? nil : sheet.notchUnavailableReason }

    /// LOG, as wide as the block, where a phone held sideways has it (design section 9.2).
    @ViewBuilder
    private func logRow(columns: Int) -> some View {
        if let openLog {
            Button(action: openLog) {
                LogCount { tally in
                    HStack(spacing: 4) {
                        Text("LOG")
                            .font(.system(size: 13, weight: .heavy))
                        if let tally {
                            Text(iPadLayout.isIPad ? "\(tally.counted)/\(tally.needed)" : "\(tally.counted) of \(tally.needed)")
                                .font(.system(size: 12, weight: .semibold))
                                .monospacedDigit()
                                .minimumScaleFactor(0.6)
                        }
                    }
                    .lineLimit(1)
                }
                    .frame(width: BandColumnLayout.columnWidth(columns: columns) - 2 * BandColumnLayout.padding,
                           height: BandColumnLayout.buttonHeight)
            }
            .buttonStyle(WorkspaceButtonStyle(.glass))
            .accessibilityLabel("Log a contact")
            .modifier(LogCountSpoken())
            .accessibilityIdentifier("bandColumn.log")
        }
    }

    private var foldButton: some View {
        columnButton(folded ? Self.unfoldText : Self.foldText, id: "fold", lit: false) {
            folded.toggle()
        }
        .accessibilityLabel(folded ? "Show the buttons" : "Fold the buttons away")
    }

    private var rxButton: some View {
        // From src/gui/SpectrumOverlayPanel.cpp:474 ("+RX")
        columnButton("+RX", id: "rx", lit: false, disabled: rxReason != nil) {
            sheet.addSlice(on: pan)
        }
        .accessibilityLabel("Add a slice on this pan")
        .accessibilityHint(rxReason ?? "")
    }

    private var tnfButton: some View {
        // From src/gui/SpectrumOverlayPanel.cpp:489 ("+TNF")
        columnButton("+TNF", id: "tnf", lit: false, disabled: tnfReason != nil) {
            sheet.addNotch()
        }
        .accessibilityLabel("Add a notch in the active slice's passband")
        .accessibilityHint(tnfReason ?? "")
    }

    /// Scrolls the open menu's button into view, where the column scrolls.
    private func reveal(_ menu: BandColumnMenu?, _ reader: ScrollViewProxy) {
        guard let menu else {
            return
        }
        reader.scrollTo(Self.buttonId(menu))
    }

    static func buttonId(_ menu: BandColumnMenu) -> String {
        switch menu {
        case .band: "band"
        case .antenna: "antenna"
        case .display: "display"
        case .vax: "vax"
        case .attenuator: "attenuator"
        }
    }

    private func menuButton(_ label: String, _ menu: BandColumnMenu, id: String) -> some View {
        columnButton(label, id: id, lit: open == menu) {
            open = open == menu ? nil : menu
        }
        .accessibilityValue(open == menu ? "Open" : "")
        .id(id)
    }

    /// One of the column's buttons: raised, or in the glass while its menu
    /// is open; 30 points tall at every text size.
    private func columnButton(_ label: String, id: String, lit: Bool, disabled: Bool = false,
                              action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(label)
                .font(.system(size: 12, weight: .bold))
                .lineLimit(1)
                .minimumScaleFactor(0.8)
                .frame(width: BandColumnLayout.buttonWidth, height: BandColumnLayout.buttonHeight)
        }
        .buttonStyle(WorkspaceButtonStyle(lit ? .glass : .raised))
        .disabled(disabled)
        .accessibilityAddTraits(lit ? .isSelected : [])
        .accessibilityIdentifier("bandColumn.\(id)")
    }

    /// Why the button `row` places down is greyed, beside the whole column
    /// (past the second column when there are two) and centred on the button.
    /// Drawn beside the column and not in it: VoiceOver's group of the
    /// buttons is as wide as all that is drawn in it, hidden or not.
    @ViewBuilder
    private func reason(_ reason: String?, row: Int, columns: Int) -> some View {
        if let reason {
            Text(reason)
                .font(.system(size: 11))
                .foregroundStyle(ChromeColours.textDim)
                .lineLimit(2)
                .minimumScaleFactor(0.8)
                .padding(.horizontal, 8)
                .padding(.vertical, 3)
                .workspacePanel(radius: WorkspacePalette.chipRadius)
                .frame(width: Self.reasonWidth, height: BandColumnLayout.buttonHeight, alignment: .leading)
                .offset(x: BandColumnLayout.columnWidth(columns: columns) - BandColumnLayout.padding + 6,
                        y: BandColumnLayout.padding
                            + CGFloat(row) * (BandColumnLayout.buttonHeight + BandColumnLayout.gap))
                .allowsHitTesting(false)
                .accessibilityHidden(true)
        }
    }

    /// The widest a greyed button's reason beside it runs.
    static let reasonWidth: CGFloat = 220

    // MARK: The menus

    /// The open menu, as wide as its kind, its frame on ``BandColumnFrameKey``.
    /// The caller caps its height at the band's; inside that it scrolls.
    @ViewBuilder
    private func menu(_ menu: BandColumnMenu, columns: Int) -> some View {
        let panels = bandMenuPanels(columns: columns)
        let width = BandColumnLayout.width(of: menu, panels: panels)
        switch menu {
        case .display:
            displayPill
                .frame(width: width)
                .reportsBandColumnFrame()
                .accessibilityElement(children: .contain)
                .accessibilityIdentifier("bandColumnMenu.display")
        case .band:
            bandMenu(panels: panels)
                .frame(width: width)
                .reportsBandColumnFrame()
                .onDisappear {
                    controls.bandStack.endViewing()
                }
        case .antenna:
            ColumnMenuShell(identifier: "bandColumnMenu.antenna", padding: 6) {
                if let entry = slices.active, let modes = controls.flagControls.modes {
                    FlagAntennaMenu(controls: controls.flagControls, modes: modes, entry: entry, large: false) {
                        open = nil
                    }
                } else {
                    SheetNote(PanSheetModel.noSliceReason).padding(6)
                }
            }
            .frame(width: width)
            .reportsBandColumnFrame()
        case .vax:
            ColumnMenuShell(identifier: "bandColumnMenu.vax", padding: 0) {
                if let entry = slices.active {
                    FlagVaxSection(controls: controls.flagControls, entry: entry)
                } else {
                    ModesChrome.section("VAX") {
                        ModesChrome.note(PanSheetModel.noSliceReason)
                    }
                }
            }
            .frame(width: width)
            .reportsBandColumnFrame()
        case .attenuator:
            ColumnMenuShell(identifier: "bandColumnMenu.attenuator", padding: 0) {
                // From src/gui/SpectrumOverlayPanel.cpp:4752 ("Step attenuator")
                ModesChrome.section("Step attenuator") {
                    FrontEndAttenuatorWays(model: main.modes)
                    FrontEndStepAttenuator(model: main.modes)
                }
            }
            .frame(width: width)
            .reportsBandColumnFrame()
        }
    }

    private func bandMenuPanels(columns: Int) -> Int {
        BandColumnLayout.bandMenuPanels(columns: columns, leadingInset: leadingInset)
    }

    /// The BAND menu: the grid and the band stack, side by side in two panels,
    /// each scrolling on its own, and stacked in one. It stays open on a press
    /// the stack takes, and closes on one it does not.
    @ViewBuilder
    private func bandMenu(panels: Int) -> some View {
        let stack = controls.bandStack
        let blockWidth = BandColumnLayout.bandMenuWidth - 2 * BandColumnLayout.bandMenuPadding
        if panels == 2 {
            ColumnMenuShell(identifier: "bandColumnMenu.band", padding: 0, scrolls: false) {
                HStack(alignment: .top, spacing: 0) {
                    ColumnMenuPane {
                        BandSelectGrid(model: sheet, stack: stack) { open = nil }
                    }
                    Rectangle().fill(ChromeColours.sheetBorder).frame(width: 1)
                    ColumnMenuPane {
                        BandStackBlock(model: stack, width: blockWidth)
                    }
                }
            }
        } else {
            ColumnMenuShell(identifier: "bandColumnMenu.band", padding: BandColumnLayout.bandMenuPadding) {
                VStack(alignment: .leading, spacing: 9) {
                    BandSelectGrid(model: sheet, stack: stack) { open = nil }
                    BandMenuTapNote(model: stack)
                    BandStackBlock(model: stack, width: blockWidth)
                }
            }
        }
    }

    /// The pill from a Core that describes the version 29 Display pages,
    /// today's sheet with its note from an older one, as the toolbar's
    /// Display opens it (spec section 9).
    @ViewBuilder
    private var displayPill: some View {
        if let source = main.displayPillSource {
            DisplayDropSheet(pages: source.pages, source: source, main: main, tab: $displayTab,
                             device: DisplayDropSheet.deviceWord, openSetup: openSetup,
                             onSetupDefaults: onSetupDefaults, onOpenPage: onOpenPage, onOpen: onOpen, pan: pan)
        } else {
            DisplaySheet(model: controls.display, core: main.coreDisplay, bandStack: controls.bandStack,
                         settings: main.phoneSettings, openSetup: openSetup)
        }
    }
}

/// One side of the BAND menu in two panels, scrolling only when the band is
/// too short for it.
private struct ColumnMenuPane<Content: View>: View {
    @ViewBuilder let content: () -> Content

    var body: some View {
        ViewThatFits(in: .vertical) {
            inner
            ScrollView { inner }
        }
        .frame(width: BandColumnLayout.bandMenuWidth)
    }

    private var inner: some View {
        VStack(alignment: .leading, spacing: 9) {
            content()
        }
        .padding(BandColumnLayout.bandMenuPadding)
        .frame(maxWidth: .infinity, alignment: .leading)
    }
}

/// The note under the BAND menu's grid where the stack takes a press.
private struct BandMenuTapNote: View {
    @ObservedObject var model: BandStackModel

    var body: some View {
        if model.availability == .ready {
            SheetNote("Tap the lit band for the next entry.")
        }
    }
}

/// A menu beside the column: the workspace panel, scrolling only when the
/// band is too short for it. With `scrolls` off its content scrolls for itself.
private struct ColumnMenuShell<Content: View>: View {
    let identifier: String
    let padding: CGFloat
    var scrolls = true
    @ViewBuilder let content: () -> Content

    var body: some View {
        Group {
            if scrolls {
                ViewThatFits(in: .vertical) {
                    inner
                    ScrollView { inner }
                }
            } else {
                inner
            }
        }
        .clipShape(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius, style: .continuous))
        .workspacePanel()
        .shadow(color: .black.opacity(0.55), radius: 14, y: 10)
        .contentShape(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .accessibilityElement(children: .contain)
        .accessibilityIdentifier(identifier)
    }

    private var inner: some View {
        VStack(alignment: .leading, spacing: 0) {
            content()
        }
        .padding(padding)
        .frame(maxWidth: .infinity, alignment: .leading)
    }
}

/// The ATT menu's number pad, over the band.
private struct ColumnPadLayer: View {
    @ObservedObject var modes: ModesTabModel

    var body: some View {
        ValuePadLayer(pad: modes.pad)
    }
}

private extension View {
    /// Puts this view's frame in the band's space on ``BandColumnFrameKey``.
    func reportsBandColumnFrame() -> some View {
        background {
            GeometryReader { proxy in
                Color.clear.preference(key: BandColumnFrameKey.self,
                                       value: [proxy.frame(in: .named(BandColumnLayout.space))])
            }
        }
    }
}
