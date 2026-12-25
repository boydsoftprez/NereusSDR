// NereusSDR for iOS: where the logbook's map shows a contact, the way to it, and the outlines of land
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation

/// The geometry of the logbook's map, by the desktop's rules: a contact is in
/// the middle of its grid square, or at its country when it has none.
public enum LogMapGeometry {
    /// In degrees, north and east positive.
    public struct Point: Hashable, Sendable {
        public var latitude: Double
        public var longitude: Double

        public init(latitude: Double, longitude: Double) {
            self.latitude = latitude
            self.longitude = longitude
        }
    }

    public struct Square: Equatable, Sendable {
        public var west: Double
        public var south: Double
        public var width: Double
        public var height: Double

        public var middle: Point { Point(latitude: south + height / 2, longitude: west + width / 2) }
    }

    /// What the map keeps of a contact: enough to draw it and to find it in the log.
    public struct Mark: Equatable, Identifiable, Sendable {
        public let uid: UUID
        public let call: String
        public let band: String
        public let madeAt: Date

        public var id: UUID { uid }

        public init(_ contact: LogContact) {
            uid = contact.uid
            call = contact.call
            band = contact.band
            madeAt = contact.madeAt ?? .distantPast
        }
    }

    /// The contacts of one place, for one dot.
    public struct Place: Equatable, Identifiable, Sendable {
        public let point: Point
        /// They have no grid square, so they are shown at their country.
        public let isCountry: Bool
        /// Newest first.
        public internal(set) var contacts: [Mark]

        public var id: Point { point }
        /// The band of the newest, which colors the dot.
        public var band: String { contacts.first?.band ?? "" }
    }

    public struct Places: Equatable, Sendable {
        /// The one with the newest contact last, so that it is drawn on top.
        public internal(set) var all: [Place] = []
        public internal(set) var contacts = 0
        /// Contacts shown at their country.
        public internal(set) var atCountry = 0
        /// Contacts with neither a grid square nor a country.
        public var nowhere: Int { placeless.values.reduce(0, +) }
        /// Those by band.
        var placeless: [String: Int] = [:]

        public init() {}

        /// Only what was made on one band.
        public func on(_ band: String) -> Places {
            var out = Places()
            out.placeless = placeless.filter { $0.key == band }
            out.all = all.compactMap { place in
                var place = place
                place.contacts.removeAll { $0.band != band }
                return place.contacts.isEmpty ? nil : place
            }
            out.sort()
            out.atCountry = out.all.reduce(0) { $0 + ($1.isCountry ? $1.contacts.count : 0) }
            out.contacts = out.all.reduce(out.nowhere) { $0 + $1.contacts.count }
            return out
        }

        mutating func sort() {
            all.sort {
                let (a, b) = ($0.contacts.first?.madeAt ?? .distantPast, $1.contacts.first?.madeAt ?? .distantPast)
                return a == b ? ($0.point.longitude, $0.point.latitude) < ($1.point.longitude, $1.point.latitude) : a < b
            }
        }
    }

    /// The area of a grid square of 2, 4 or 6 letters and digits; nil when it is not one.
    public static func square(_ grid: String) -> Square? {
        let name = Array(grid.trimmingCharacters(in: .whitespacesAndNewlines).uppercased().utf8)
        guard [2, 4, 6].contains(name.count) else {
            return nil
        }
        // Each pair divides the area before it: fields, squares, small squares.
        let parts = [(18, "A"), (10, "0"), (24, "A")].map { (count: $0.0, first: Int($0.1.utf8.first ?? 0)) }
        var out = Square(west: -180, south: -90, width: 360, height: 180)
        for pair in 0..<(name.count / 2) {
            let across = Int(name[2 * pair]) - parts[pair].first, up = Int(name[2 * pair + 1]) - parts[pair].first
            guard (0..<parts[pair].count).contains(across), (0..<parts[pair].count).contains(up) else {
                return nil
            }
            out.width /= Double(parts[pair].count)
            out.height /= Double(parts[pair].count)
            out.west += Double(across) * out.width
            out.south += Double(up) * out.height
        }
        return out
    }

    /// Where a contact is, and whether that is only its country; nil when the log does not say.
    public static func place(of contact: LogContact, countries: CallsignCountry = .bundled) -> (point: Point, isCountry: Bool)? {
        if let square = square(String(LogText.grid(contact.record["GRIDSQUARE"]).prefix(6))) {
            return (square.middle, false)
        }
        return countries.position(of: contact.place.prefix).map { ($0, true) }
    }

    /// The log by place.
    public static func places(of contacts: [LogContact], countries: CallsignCountry = .bundled) -> Places {
        var gathering = Gathering(countries: countries)
        contacts.forEach { gathering.add($0) }
        return gathering.places
    }

    /// Puts one contact after another at its place, so that no more than one has to be at hand.
    public struct Gathering: Sendable {
        private let countries: CallsignCountry
        private var out = Places()
        private var found: [Point: Place] = [:]

        public init(countries: CallsignCountry = .bundled) {
            self.countries = countries
        }

        public mutating func add(_ contact: LogContact) {
            guard contact.deletedAt == nil else {
                return
            }
            out.contacts += 1
            guard let place = place(of: contact, countries: countries) else {
                out.placeless[contact.band, default: 0] += 1
                return
            }
            out.atCountry += place.isCountry ? 1 : 0
            found[place.point, default: Place(point: place.point, isCountry: place.isCountry, contacts: [])].contacts
                .append(Mark(contact))
        }

        public var places: Places {
            var out = out
            out.all = found.values.map { place in
                var place = place
                place.contacts.sort { $0.madeAt > $1.madeAt }
                return place
            }
            out.sort()
            return out
        }
    }

    /// The shortest way from one place to another, in two pieces where it
    /// crosses the edge of the map.
    public static func path(from a: Point, to b: Point, steps: Int = 60) -> [[Point]] {
        let from = Vector(a), to = Vector(b), steps = max(1, steps)
        let whole = from.angle(to: to)
        // At a right angle to `from`, toward `to`. Any will do for the far side.
        var side = to + from * -from.dot(to)
        if side.length < 1e-9 {
            side = abs(from.z) < 0.9 ? Vector(x: -from.y, y: from.x, z: 0) : Vector(x: 0, y: -from.z, z: from.y)
        }
        side = side * (1 / side.length)
        var out = [[a]], last = a
        for step in 1...steps {
            let part = whole * Double(step) / Double(steps)
            let next = step == steps ? b : (from * cos(part) + side * sin(part)).point
            let jump = next.longitude - last.longitude
            if abs(jump) > 180 {
                let edge = last.longitude < 0 ? -180.0 : 180.0, step = 360 - abs(jump)
                let share = step > 0 ? abs(edge - last.longitude) / step : 0
                let latitude = last.latitude + (next.latitude - last.latitude) * share
                out[out.count - 1].append(Point(latitude: latitude, longitude: edge))
                out.append([Point(latitude: latitude, longitude: -edge)])
            }
            out[out.count - 1].append(next)
            last = next
        }
        return out
    }

    /// Kilometers over the ground.
    public static func distance(from a: Point, to b: Point) -> Double { Vector(a).angle(to: Vector(b)) * 6371.0 }

    /// The outlines of `resources/maps`: a list of rings, each of longitudes
    /// with latitudes. Empty when the file cannot be read.
    public static func outlines(_ data: Data) -> [[Point]] {
        ((try? JSONDecoder().decode([[[Double]]].self, from: data)) ?? []).compactMap { ring in
            let points = ring.compactMap { $0.count == 2 ? Point(latitude: $0[1], longitude: $0[0]) : nil }
            return points.isEmpty ? nil : points
        }
    }

    private struct Vector {
        var x: Double
        var y: Double
        var z: Double

        init(x: Double, y: Double, z: Double) {
            (self.x, self.y, self.z) = (x, y, z)
        }

        init(_ at: Point) {
            let latitude = at.latitude * .pi / 180, longitude = at.longitude * .pi / 180
            self.init(x: cos(latitude) * cos(longitude), y: cos(latitude) * sin(longitude), z: sin(latitude))
        }

        var point: Point { Point(latitude: atan2(z, hypot(x, y)) * 180 / .pi, longitude: atan2(y, x) * 180 / .pi) }
        var length: Double { dot(self).squareRoot() }

        func dot(_ other: Vector) -> Double { x * other.x + y * other.y + z * other.z }

        func angle(to other: Vector) -> Double {
            let across = Vector(x: y * other.z - z * other.y, y: z * other.x - x * other.z, z: x * other.y - y * other.x)
            return atan2(across.length, dot(other))
        }

        static func + (a: Vector, b: Vector) -> Vector { Vector(x: a.x + b.x, y: a.y + b.y, z: a.z + b.z) }
        static func * (a: Vector, by: Double) -> Vector { Vector(x: a.x * by, y: a.y * by, z: a.z * by) }
    }
}
