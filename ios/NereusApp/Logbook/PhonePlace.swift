// NereusSDR for iOS: the grid square this phone is in, found only when the operator turned that on
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import CoreLocation
import NereusModels
import Observation

/// What finds the phone's place: the system's location service, or a test's stand-in.
@MainActor
protocol PhoneLocator: AnyObject {
    var permission: PhoneLocatorPermission { get }
    /// Asks the operator, once; iOS never asks twice.
    func ask() async -> PhoneLocatorPermission
    /// Where the phone is now, in degrees; nil when it cannot tell.
    func locate() async -> (latitude: Double, longitude: Double)?
}

/// The grid square of this phone (design sections 9.4 and 11). The place is
/// asked for only when Log from where this phone is, or Suggest parks and
/// summits nearby, is turned on, and once each time the entry sheet opens
/// after that. Only the grid is kept, in memory, and what a contact saves
/// is the grid.
@MainActor
@Observable
final class PhonePlace {
    static let refusedReason = "Location is off for NereusSDR. Turn it on in the \(LogbookText.here == "iPad" ? "iPad" : "iPhone")'s Settings."
    static let unknownReason = "This \(LogbookText.here) cannot tell where it is now."

    private(set) var grid: String?
    private(set) var isFinding = false
    private(set) var problem: String?
    @ObservationIgnored private var found: ContinuousClock.Instant?
    /// How long a place is good for, before it is read again for a contact.
    @ObservationIgnored var staysGood: Duration = .seconds(60)
    /// The longest a contact waits for that.
    @ObservationIgnored var longestWait: Duration = .seconds(3)
    @ObservationIgnored private let makeLocator: () -> any PhoneLocator
    @ObservationIgnored private lazy var locator = makeLocator()

    init(locator: @escaping @MainActor () -> any PhoneLocator = { SystemLocator() }) {
        makeLocator = locator
    }

    /// A setting that needs the place was turned on. Asks for permission
    /// when that was never done; false when the place may not be read.
    func turnOn() async -> Bool {
        var permission = locator.permission
        if permission == .notAsked {
            permission = await locator.ask()
        }
        guard permission == .allowed else {
            problem = Self.refusedReason
            return false
        }
        await find()
        return true
    }

    /// Reads the place again. It never asks for permission.
    func find(keepingOld: Bool = false) async {
        guard locator.permission == .allowed else {
            grid = nil
            problem = Self.refusedReason
            return
        }
        guard !isFinding else {
            return
        }
        isFinding = true
        let place = await locator.locate()
        isFinding = false
        let next = place.flatMap { Self.grid(latitude: $0.latitude, longitude: $0.longitude) }
        if next != nil {
            found = .now
        } else if keepingOld, grid != nil {
            return
        }
        grid = next
        problem = grid == nil ? Self.unknownReason : nil
    }

    /// Reads the place again when that was a while ago. A contact does not
    /// wait long for it: with no new place in that time the last one stays.
    func freshen() async {
        guard let found, grid != nil, found.duration(to: .now) >= staysGood else {
            return
        }
        final class Waiter {
            var going: CheckedContinuation<Void, Never>?
            func go() { going?.resume(); going = nil }
        }
        let waiter = Waiter(), wait = longestWait
        await withCheckedContinuation { continuation in
            waiter.going = continuation
            Task {
                await find(keepingOld: true)
                waiter.go()
            }
            Task {
                try? await Task.sleep(for: wait)
                waiter.go()
            }
        }
    }

    func forget() {
        grid = nil
        problem = nil
    }

    /// The grid square of six letters and digits a place is in.
    nonisolated static func grid(latitude: Double, longitude: Double) -> String? {
        guard (-90...90).contains(latitude), (-180...180).contains(longitude) else {
            return nil
        }
        // In steps of a small square: 5 minutes of longitude by 2.5 of latitude.
        let across = min(Int((longitude + 180) * 12), 18 * 240 - 1), up = min(Int((latitude + 90) * 24), 18 * 240 - 1)
        func letter(_ value: Int, _ first: UInt8) -> String { String(UnicodeScalar(first + UInt8(value))) }
        return letter(across / 240, 65) + letter(up / 240, 65) + "\(across / 24 % 10)\(up / 24 % 10)"
            + letter(across % 24, 97) + letter(up % 24, 97)
    }
}

enum PhoneLocatorPermission: Equatable {
    case notAsked, allowed, refused
}

/// iOS's own location service, asked for one place at a time.
@MainActor
final class SystemLocator: NSObject, PhoneLocator, CLLocationManagerDelegate {
    private let manager = CLLocationManager()
    private var asked: [CheckedContinuation<PhoneLocatorPermission, Never>] = []
    private var located: [CheckedContinuation<(latitude: Double, longitude: Double)?, Never>] = []

    override init() {
        super.init()
        manager.delegate = self
        // A small grid square is some kilometers across.
        manager.desiredAccuracy = kCLLocationAccuracyHundredMeters
    }

    var permission: PhoneLocatorPermission {
        switch manager.authorizationStatus {
        case .notDetermined: .notAsked
        case .authorizedAlways, .authorizedWhenInUse: .allowed
        default: .refused
        }
    }

    func ask() async -> PhoneLocatorPermission {
        guard permission == .notAsked else {
            return permission
        }
        return await withCheckedContinuation { waiter in
            asked.append(waiter)
            manager.requestWhenInUseAuthorization()
        }
    }

    func locate() async -> (latitude: Double, longitude: Double)? {
        await withCheckedContinuation { waiter in
            located.append(waiter)
            if located.count == 1 {
                manager.requestLocation()
            }
        }
    }

    private func finish(_ place: (latitude: Double, longitude: Double)?) {
        let waiters = located
        located = []
        waiters.forEach { $0.resume(returning: place) }
    }

    nonisolated func locationManagerDidChangeAuthorization(_ manager: CLLocationManager) {
        MainActor.assumeIsolated {
            guard permission != .notAsked else {
                return
            }
            let waiters = asked
            asked = []
            waiters.forEach { $0.resume(returning: permission) }
        }
    }

    nonisolated func locationManager(_ manager: CLLocationManager, didUpdateLocations locations: [CLLocation]) {
        let place = locations.last.map { (latitude: $0.coordinate.latitude, longitude: $0.coordinate.longitude) }
        MainActor.assumeIsolated { finish(place) }
    }

    nonisolated func locationManager(_ manager: CLLocationManager, didFailWithError error: any Error) {
        MainActor.assumeIsolated { finish(nil) }
    }
}
