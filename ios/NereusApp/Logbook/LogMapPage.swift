// NereusSDR for iOS: Logbook, Map: where the contacts are, drawn from the outlines the app bundles, with no signal needed
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusModels
import SwiftUI

/// The land and the borders of the states, as one shape each.
enum LogMapOutlines {
    static let land = path("land", closed: true)
    static let states = path("states", closed: true)

    /// Longitude to the right and latitude down from the middle of the map, in degrees.
    private static func path(_ name: String, closed: Bool) -> Path {
        guard let url = Bundle.main.url(forResource: name, withExtension: "json"), let data = try? Data(contentsOf: url) else {
            return Path()
        }
        var out = Path()
        for ring in LogMapGeometry.outlines(data) {
            out.addLines(ring.map { CGPoint(x: $0.longitude, y: -$0.latitude) })
            if closed {
                out.closeSubpath()
            }
        }
        return out
    }
}

/// Which part of the world shows: points a degree, and the place in the middle.
struct LogMapView: Equatable {
    static let mostZoom = 60.0

    var zoom = 1.0
    var middle = LogMapGeometry.Point(latitude: 20, longitude: -30)

    /// The whole world is as wide as the map, and never narrower.
    func scale(_ size: CGSize) -> Double { max(size.width / 360, size.height / 180) * zoom }

    func point(_ place: LogMapGeometry.Point, _ size: CGSize) -> CGPoint {
        let scale = scale(size)
        return CGPoint(x: size.width / 2 + (place.longitude - middle.longitude) * scale,
                       y: size.height / 2 - (place.latitude - middle.latitude) * scale)
    }

    /// Moved by a drag of so many points, and kept over the world.
    func moved(_ by: CGSize, in size: CGSize) -> LogMapView {
        let scale = scale(size)
        return over(LogMapGeometry.Point(latitude: middle.latitude + by.height / scale, longitude: middle.longitude - by.width / scale), size)
    }

    func over(_ place: LogMapGeometry.Point, _ size: CGSize) -> LogMapView {
        let scale = scale(size), up = max(0, 90 - size.height / scale / 2), across = max(0, 180 - size.width / scale / 2)
        var out = self
        out.middle = LogMapGeometry.Point(latitude: min(up, max(-up, place.latitude)),
                                          longitude: min(across, max(-across, place.longitude)))
        return out
    }

    func zoomed(_ by: Double, in size: CGSize) -> LogMapView {
        var out = self
        out.zoom = min(Self.mostZoom, max(1, zoom * by))
        return out.over(middle, size)
    }

    /// The place drawn nearest to a tap, within a finger's width.
    func hit(_ at: CGPoint, _ places: [LogMapGeometry.Place], _ size: CGSize) -> LogMapGeometry.Place? {
        func apart(_ place: LogMapGeometry.Place) -> Double {
            let dot = point(place.point, size)
            return hypot(dot.x - at.x, dot.y - at.y)
        }
        // The last is drawn on top.
        return places.reversed().min { apart($0) < apart($1) }.flatMap { apart($0) <= 22 ? $0 : nil }
    }
}

struct LogMapPage: View {
    let study: LogStudyModel
    let open: (ToolsTab.Page) -> Void
    @State private var view = LogMapView()
    @State private var from: LogMapView?
    @State private var own: LogMapGeometry.Point?
    /// Where the chosen dot is kept while its contact is shown beside the map; nil keeps it here, with a card on the map.
    private let beside: Binding<LogMapGeometry.Point?>?
    @State private var isPlaced = false
    /// How far the fingers were apart at the last step of a pinch.
    @State private var pinched = 1.0

    private var places: LogMapGeometry.Places { study.places }

    /// At the start: a contact to show, and the zoom.
    init(study: LogStudyModel, open: @escaping (ToolsTab.Page) -> Void, chosen: LogMapGeometry.Point? = nil, zoom: Double = 1.6,
         beside: Binding<LogMapGeometry.Point?>? = nil) {
        self.study = study
        self.open = open
        self.beside = beside
        _own = State(initialValue: chosen)
        _view = State(initialValue: LogMapView(zoom: zoom))
    }

    private var chosen: LogMapGeometry.Point? {
        get { beside.map(\.wrappedValue) ?? own }
        nonmutating set {
            if let beside {
                beside.wrappedValue = newValue
            } else {
                own = newValue
            }
        }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            ForEach(Self.notes(places), id: \.self) { LogbookChrome.Reason(text: $0).padding(.horizontal, beside == nil ? 0 : 12) }
            GeometryReader { area in
                map(area.size)
                    .overlay(alignment: .topTrailing) { zoomButtons(area.size) }
                    .overlay(alignment: .bottom) { foot(area.size) }
                    .onAppear { place(area.size) }
                    .onChange(of: study.home) { place(area.size) }
                    .onChange(of: area.size) { _, size in fit(size) }
            }
            .clipShape(RoundedRectangle(cornerRadius: beside == nil ? WorkspacePalette.panelRadius : 0))
        }
        .task(id: study.readKey) { await study.read() }
    }

    /// The first look is at the contact that was asked for, or at home.
    private func place(_ size: CGSize) {
        guard !isPlaced, let middle = chosen ?? study.home else {
            return
        }
        isPlaced = true
        view = view.over(middle, size)
    }

    /// The contact beside the map took some of its room: its dot stays in sight.
    private func fit(_ size: CGSize) {
        view = view.over(view.middle, size)
        if beside != nil, let shown {
            let at = view.point(shown.point, size)
            if !CGRect(origin: .zero, size: size).insetBy(dx: 30, dy: 30).contains(at) {
                view = view.over(shown.point, size)
            }
        }
    }

    static func notes(_ places: LogMapGeometry.Places) -> [String] {
        guard places.contacts > 0 else {
            return ["No contacts to show."]
        }
        var out: [String] = []
        if places.atCountry > 0 {
            out.append(places.atCountry == 1 ? "1 contact has no grid square. It is drawn hollow, at its country."
                : "\(places.atCountry) contacts have no grid square. They are drawn hollow, at their country.")
        }
        if places.nowhere > 0 {
            out.append(places.nowhere == 1 ? "1 contact has no place to show." : "\(places.nowhere) contacts have no place to show.")
        }
        return out
    }

    // MARK: The map

    private func map(_ size: CGSize) -> some View {
        Canvas { context, size in draw(&context, size) }
            .background(WorkspacePalette.rgb(0x0B141C))
            .contentShape(Rectangle())
            .gesture(drag(size).simultaneously(with: pinch(size)))
            .accessibilityElement()
            .accessibilityLabel("Map of \(LogbookText.contacts(places.contacts))")
            .accessibilityValue(shown.map { LogbookText.contacts($0.contacts.count) + " at the chosen dot" } ?? "")
            .accessibilityAdjustableAction { direction in step(direction == .increment ? 1 : -1, size) }
            .accessibilityIdentifier("logMap")
    }

    private func draw(_ context: inout GraphicsContext, _ size: CGSize) {
        let scale = view.scale(size), origin = view.point(LogMapGeometry.Point(latitude: 0, longitude: 0), size)
        let place = CGAffineTransform(a: scale, b: 0, c: 0, d: scale, tx: origin.x, ty: origin.y)
        context.fill(LogMapOutlines.land.applying(place), with: .color(WorkspacePalette.rgb(0x26323A)))
        if scale > 2.5 {
            context.stroke(LogMapOutlines.states.applying(place), with: .color(WorkspacePalette.rgb(0x3D4C56)), lineWidth: 0.7)
        }
        let shown = shown
        if let shown, let home = study.home {
            for piece in LogMapGeometry.path(from: home, to: shown.point) {
                var way = Path()
                way.addLines(piece.map { view.point($0, size) })
                context.stroke(way, with: .color(.white.opacity(0.7)), lineWidth: 1.2)
            }
        }
        func dot(_ at: CGPoint, _ radius: Double) -> Path {
            Path(ellipseIn: CGRect(x: at.x - radius, y: at.y - radius, width: 2 * radius, height: 2 * radius))
        }
        let seen = CGRect(origin: .zero, size: size).insetBy(dx: -6, dy: -6)
        for one in places.all {
            let at = view.point(one.point, size)
            guard seen.contains(at) else {
                continue
            }
            let color = LogbookChrome.BandPill.color(one.band)
            if one.isCountry {
                context.stroke(dot(at, 3.4), with: .color(color), lineWidth: 1.5)
            } else {
                context.fill(dot(at, 3.2), with: .color(color))
            }
        }
        if let shown {
            context.stroke(dot(view.point(shown.point, size), 8), with: .color(.white), lineWidth: 2)
        }
        if let home = study.home {
            context.fill(dot(view.point(home, size), 4), with: .color(.white))
        }
    }

    private func drag(_ size: CGSize) -> some Gesture {
        DragGesture(minimumDistance: 0)
            .onChanged { drag in
                let start = from ?? view
                from = start
                if hypot(drag.translation.width, drag.translation.height) > 8 {
                    var next = start
                    next.zoom = view.zoom
                    view = next.moved(drag.translation, in: size)
                }
            }
            .onEnded { drag in
                from = nil
                if hypot(drag.translation.width, drag.translation.height) <= 8 {
                    chosen = view.hit(drag.location, places.all, size)?.point
                }
            }
    }

    private func pinch(_ size: CGSize) -> some Gesture {
        MagnifyGesture()
            .onChanged { pinch in
                view = view.zoomed(pinch.magnification / pinched, in: size)
                pinched = pinch.magnification
            }
            .onEnded { _ in pinched = 1 }
    }

    // MARK: Over it

    private var shown: LogMapGeometry.Place? { places.all.first { $0.point == chosen } }

    private func zoomButtons(_ size: CGSize) -> some View {
        VStack(spacing: 7) {
            button("plus", "Zoom in", enabled: view.zoom < LogMapView.mostZoom, id: "logMap.in") { zoom(1.6, size) }
            button("minus", "Zoom out", enabled: view.zoom > 1, id: "logMap.out") { zoom(1 / 1.6, size) }
            if beside != nil {
                Button {
                    chosen = nil
                    view = LogMapView().over(study.home ?? LogMapView().middle, size)
                } label: {
                    Text("Reset")
                        .font(.system(size: 12, weight: .semibold))
                        .frame(width: 44, height: 44)
                }
                .buttonStyle(WorkspaceButtonStyle(.raised))
                .accessibilityLabel("Show the whole map")
                .accessibilityIdentifier("logMap.reset")
            }
        }
        .padding(10)
    }

    /// The buttons keep the chosen dot in the middle, so they need no drag.
    private func zoom(_ by: Double, _ size: CGSize) {
        var next = view
        if let shown {
            next.middle = shown.point
        }
        view = next.zoomed(by, in: size)
    }

    private func button(_ image: String, _ name: String, enabled: Bool, id: String, _ action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Image(systemName: image)
                .font(.system(size: 17, weight: .semibold))
                .frame(width: 44, height: 44)
        }
        .buttonStyle(WorkspaceButtonStyle(.raised))
        .disabled(!enabled)
        .accessibilityLabel(name)
        .accessibilityIdentifier(id)
    }

    /// Goes to the dot with the next newest contact, for who cannot tap one.
    private func step(_ by: Int, _ size: CGSize) {
        let all = Array(places.all.reversed())
        guard !all.isEmpty else {
            return
        }
        let at = all.firstIndex { $0.point == chosen }
        let next = all[at.map { ($0 + by + all.count) % all.count } ?? (by > 0 ? 0 : all.count - 1)]
        chosen = next.point
        view = view.over(next.point, size)
    }

    /// The chosen contact between the two buttons, or above them where that is too narrow for it.
    private func foot(_ size: CGSize) -> some View {
        let previous = button("chevron.left", "Newer place", enabled: !places.all.isEmpty, id: "logMap.previous") { step(-1, size) }
        let next = button("chevron.right", "Older place", enabled: !places.all.isEmpty, id: "logMap.next") { step(1, size) }
        return VStack(spacing: 8) {
            if beside == nil, let shown, size.width < 560 {
                card(shown)
                HStack {
                    previous
                    Spacer()
                    next
                }
            } else {
                HStack(spacing: 8) {
                    previous
                    Group {
                        if beside == nil, let shown {
                            card(shown)
                        } else if chosen == nil {
                            Text("Tap a dot to see the contact")
                                .logbookFont(13)
                                .foregroundStyle(ChromeColours.text)
                                .multilineTextAlignment(.center)
                        } else {
                            Color.clear.frame(height: 1)
                        }
                    }
                    .frame(maxWidth: beside == nil ? 460 : .infinity)
                    next
                }
            }
        }
        .frame(maxWidth: .infinity)
        .padding(10)
        // Larger, it would cover the dot it is about; the contact's own page has the full size.
        .dynamicTypeSize(...DynamicTypeSize.xxxLarge)
    }

    private func card(_ shown: LogMapGeometry.Place) -> some View {
        NewestHere(study: study, place: shown, open: open)
    }
}

/// The newest contact of a dot, read from the log when the dot is chosen.
private struct NewestHere: View {
    let study: LogStudyModel
    let place: LogMapGeometry.Place
    let open: (ToolsTab.Page) -> Void
    @State private var newest: LogContact?

    private var wanted: UUID? { place.contacts.first?.uid }

    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            if place.contacts.count > 1 {
                Text("\(place.contacts.count) contacts here, the newest:")
                    .logbookFont(12)
                    .foregroundStyle(ChromeColours.textDim)
                    .padding([.horizontal, .top], 10)
            }
            if let newest, newest.uid == wanted {
                ContactRow(contact: newest) { open(.logbookStation(call: newest.call, contact: newest.uid)) }
            }
        }
        .background(WorkspacePalette.rgb(0x141417), in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius).strokeBorder(ConnectChrome.rowBorder, lineWidth: 1))
        .task(id: "\(wanted?.uuidString ?? "")|\(study.logbook.client.revision)") {
            if let wanted {
                newest = try? await study.logbook.client.copy?.contact(wanted)
            }
        }
    }
}
