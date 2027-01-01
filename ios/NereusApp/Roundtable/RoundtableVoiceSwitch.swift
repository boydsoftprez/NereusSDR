// NereusSDR for iOS: Roundtable's offer to switch your slice to the talker's digital voice mode
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
// 2026-12-31: New, by the desktop's rule (src/models/roundtable/VoiceSwitch.cpp).
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

import NereusModels
import SwiftUI

/// Whether a frequency's bar offers "Switch slice A to NORA V2" in Tune's
/// place, and why not when it cannot be pressed. It moves this slice's mode
/// and frequency only, and never keys or unkeys anything.
struct RoundtableVoiceSwitch: Equatable {
    /// What the rule reads (the desktop's VoiceSwitchInput).
    struct Input: Equatable {
        /// One other station is on the air now, on a live link.
        var otherTalking = false
        var talker = ""
        /// The talker's mode as the server names it.
        var voice: String?
        var family = ""
        var talkerHz: Int64 = 0
        var hasSlice = false
        var sliceName = ""
        /// The slice's `dspMode`.
        var sliceMode: Int?
        /// `radeReceivePolicy`: 0 hears the slice's own mode, 1 to 9 what the operator chose.
        var receivePolicy = 0
        var sliceHz: Int64 = 0
        var locked = false
        var listenOnly = false
        var transmitting = false
        var connected = true
        /// The `dspMode` values the Core offers.
        var offered: Set<Int> = []
    }

    /// Why nothing tunes or changes mode while the radio is on the air.
    static let onAirReason = "Not while you transmit"

    var shown = false
    var enabled = false
    var text = ""
    /// What pressing does, or why it cannot be pressed.
    var tip = ""
    /// The `dspMode` to set.
    var target: Int?
    var hz: Int64 = 0

    private static func isRade(_ mode: Int) -> Bool { (12...15).contains(mode) }

    /// Whether a slice in `mode` decodes `target`, wherever it is tuned.
    private static func hears(_ mode: Int?, policy: Int, target: Int) -> Bool {
        guard let mode else { return false }
        // RADE can listen for another version or sideband than it sends.
        if mode == target, !isRade(target) || policy <= 0 { return true }
        guard isRade(mode), isRade(target), (1...9).contains(policy) else { return false }
        // A receive choice counts versions, then sidebands, in threes: Auto first.
        let version = (policy - 1) / 3
        let sideband = (policy - 1) % 3
        return (version == 0 || version == (target >= 14 ? 2 : 1))
            && (sideband == 0 || sideband == (target.isMultiple(of: 2) ? 1 : 2))
    }

    static func offer(_ input: Input) -> RoundtableVoiceSwitch {
        var result = RoundtableVoiceSwitch()
        guard input.otherTalking, input.hasSlice, input.talkerHz > 0,
              let target = VoiceModeNames.modeId(wireName: input.voice, family: input.family),
              let mode = VoiceModeNames.display(modeId: target),
              !hears(input.sliceMode, policy: input.receivePolicy, target: target) else {
            return result
        }
        result.shown = true
        result.target = target
        result.hz = input.talkerHz
        result.text = "Switch slice \(input.sliceName) to \(mode)"
        if !input.connected {
            result.tip = "No radio connected"
        } else if input.transmitting {
            result.tip = onAirReason
        } else if input.listenOnly {
            result.tip = "You are only listening to slice \(input.sliceName)"
        } else if input.locked {
            result.tip = "Slice \(input.sliceName) is locked"
        } else if !input.offered.contains(target) {
            result.tip = VoiceModeNames.needsCoreUpdate(modeId: target) ?? "This Core does not offer \(mode)."
        } else {
            result.enabled = true
            let onAir = isRade(target) && !target.isMultiple(of: 2) ? mode + " LSB" : mode
            result.tip = "\(input.talker) is on \(onAir). "
                + (input.sliceHz == input.talkerHz ? "This keeps your frequency and changes the mode."
                    : "This tunes your slice there and changes the mode.")
        }
        return result
    }

    /// The offer for one frequency's card and this phone's active slice.
    @MainActor
    static func offer(_ card: RoundtableCardData, slices: BandSlicesModel, transmitting: Bool,
                      linkUp: Bool) -> RoundtableVoiceSwitch {
        let active = slices.active
        return offer(Input(
            otherTalking: card.kind == .talking && card.keyed.count == 1 && !card.frozen,
            talker: card.keyed.first ?? "", voice: card.voice, family: card.family,
            talkerHz: card.liveHz ?? card.hz, hasSlice: active != nil, sliceName: active?.slice.letter ?? "",
            sliceMode: active?.mode, receivePolicy: active?.radeReceivePolicy ?? 0,
            sliceHz: active.map { Int64($0.slice.frequencyHz.rounded()) } ?? 0,
            locked: active?.locked ?? false, listenOnly: active?.listening ?? false,
            transmitting: transmitting, connected: linkUp,
            offered: Set((slices.catalog?.offeredModes ?? []).map(\.id))))
    }
}

/// "Switch slice A to NORA V2", with its reason under it while it cannot be pressed.
struct RoundtableVoiceSwitchButton: View {
    let offer: RoundtableVoiceSwitch
    let action: () -> Void

    var body: some View {
        VStack(spacing: 0) {
            Button(action: action) {
                RoundtableFrequencyTuneButton.face(offer.text, enabled: offer.enabled)
            }
            .buttonStyle(.plain)
            .disabled(!offer.enabled)
            .accessibilityHint(offer.tip)
            .accessibilityIdentifier("roundtableViewSwitch")
            if !offer.enabled {
                Text(offer.tip)
                    .font(.system(size: 11))
                    .foregroundStyle(RoundtableColours.dim)
                    .fixedSize(horizontal: false, vertical: true)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(.bottom, 6)
                    .accessibilityIdentifier("roundtableViewSwitchReason")
            }
        }
    }
}
