// NereusSDR for iOS: the slices the Driving page works on: the one in view, and every one this phone controls
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Combine
import Foundation

/// What the Driving page looks at: the pan the toolbar acts on, that pan's
/// active slice (the slice in view), and the slices this phone controls on
/// every open pan. It follows the main screen's models and keeps nothing of
/// its own.
@MainActor
final class DrivingStation: ObservableObject {
    let main: MainScreenModel
    /// The slice in view: the active slice of ``pan``, one this phone only
    /// listens to included; nil when there is none.
    @Published private(set) var inView: BandSlicesModel.Entry?
    /// Every open pan's slices this phone controls, in letter order, each once.
    @Published private(set) var controlled: [BandSlicesModel.Entry] = []

    /// Sent after each look at the models, once everything here is stored
    /// (`@Published` sends before it stores).
    let looked = PassthroughSubject<Void, Never>()
    /// Runs before ``show(_:)`` moves the phone to another receiver's band:
    /// the main screen then remembers the view its band has, for the way back.
    var beforeJump: (() -> Void)?

    private var watches: Set<AnyCancellable> = []
    private var sliceWatches: Set<AnyCancellable> = []
    private var watched: [ObjectIdentifier] = []
    private var refreshQueued = false

    init(main: MainScreenModel) {
        self.main = main
        main.$toolbarPan.sink { [weak self] _ in self?.queueRefresh() }.store(in: &watches)
        main.panStack.$open.sink { [weak self] _ in self?.queueRefresh() }.store(in: &watches)
        refresh()
    }

    /// The pan the toolbar acts on.
    var pan: PanBand { main.panStack.band(for: main.toolbarPan) }

    /// ``pan``'s slices.
    var slices: BandSlicesModel { pan.slices }

    /// Makes a slice this phone controls active on its own pan, and that
    /// pan the one the toolbar acts on. Transmit does not move.
    func show(_ sliceId: Int) {
        let stack = main.panStack
        for pan in stack.open {
            let slices = stack.band(for: pan).slices
            guard let entry = slices.entries.first(where: { $0.id == sliceId }), !entry.listening else {
                continue
            }
            if !slices.isHere(entry) {
                beforeJump?()
            }
            stack.lastTouched = pan
            slices.activate(sliceId)
            refresh()
            return
        }
    }

    /// Looks at the models now.
    func refresh() {
        let open = main.panStack.open.map { main.panStack.band(for: $0).slices }
        watch(open)
        let active = slices.active
        if active != inView {
            inView = active
        }
        var seen = Set<Int>()
        let own = open.flatMap(\.entries)
            .filter { !$0.listening && seen.insert($0.id).inserted }
            .sorted { $0.id < $1.id }
        if own != controlled {
            controlled = own
        }
        looked.send()
    }

    private func watch(_ open: [BandSlicesModel]) {
        let ids = open.map { ObjectIdentifier($0) }
        guard ids != watched else {
            return
        }
        watched = ids
        sliceWatches = []
        for slices in open {
            slices.$entries.dropFirst().sink { [weak self] _ in self?.queueRefresh() }.store(in: &sliceWatches)
            slices.$activeSliceId.dropFirst().sink { [weak self] _ in self?.queueRefresh() }.store(in: &sliceWatches)
        }
    }

    /// The models publish before they store, so the look waits for the main
    /// actor's next turn.
    private func queueRefresh() {
        guard !refreshQueued else {
            return
        }
        refreshQueued = true
        Task { @MainActor [weak self] in
            self?.refreshQueued = false
            self?.refresh()
        }
    }
}
