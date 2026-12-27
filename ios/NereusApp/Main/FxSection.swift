// NereusSDR for iOS: FX: the button beside the noise reductions, the line under it, and the sheet with the plugin's controls
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusMirror
import NereusModels
import SwiftUI

/// The FX button, one more in a grid of noise buttons.
struct FxButton: View {
    @ObservedObject var fx: FxModel
    let surface: FxModel.Surface

    var body: some View {
        PanelButton(label: fx.buttonLabel, lit: fx.lit, style: .dsp, disabled: fx.reason != nil || fx.slice == nil,
                    warning: fx.reason == nil && fx.warning) {
            fx.tap(from: surface)
        }
        .accessibilityHint(fx.reason ?? fx.statusText ?? fx.pluginName)
        .accessibilityIdentifier("fxButton")
    }
}

/// Under the noise buttons: the slice's plugin, which opens its sheet, and
/// why FX is not simply on or off.
struct FxLine: View {
    @ObservedObject var fx: FxModel
    let surface: FxModel.Surface

    var body: some View {
        VStack(alignment: .leading, spacing: 4) {
            if let reason = fx.reason {
                ModesChrome.note("FX: \(reason)")
            } else if fx.slice != nil {
                Button {
                    fx.openSheet(from: surface)
                } label: {
                    HStack(spacing: 6) {
                        Text("FX")
                            .foregroundStyle(ChromeColours.textDim)
                        Text(fx.pluginName)
                            .foregroundStyle(ChromeColours.text)
                            .lineLimit(1)
                        Spacer(minLength: 4)
                        Image(systemName: "slider.horizontal.3")
                            .foregroundStyle(ChromeColours.icon)
                    }
                    .font(.system(size: 12))
                    .padding(.horizontal, 8)
                    .frame(maxWidth: .infinity, minHeight: 44)
                    .background(ChromeColours.inset, in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                    .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius)
                        .strokeBorder(ChromeColours.insetBorder, lineWidth: 1))
                    .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                .accessibilityLabel("FX plugin, \(fx.pluginName)")
                .accessibilityHint("Opens its controls")
                .accessibilityIdentifier("fxLine")
                if let status = fx.statusText {
                    ModesChrome.note(status)
                }
            }
            if let note = fx.note, fx.sheet == nil {
                ModesChrome.note(note)
            }
        }
        .sheet(isPresented: Binding(get: { fx.sheet == surface }, set: { shown in
            if !shown, fx.sheet == surface {
                fx.sheet = nil
            }
        })) {
            FxSheet(fx: fx)
                .workspacePresentationRoot()
        }
    }
}

/// The slice's plugin: on and off, its controls, and the Core's plugins to
/// choose from. The plugin's own window opens only on the Core's computer.
struct FxSheet: View {
    @ObservedObject var fx: FxModel

    @ScaledMetric(relativeTo: .caption2) private var small: CGFloat = 11
    @ScaledMetric(relativeTo: .caption) private var text: CGFloat = 13
    @ScaledMetric(relativeTo: .headline) private var heading: CGFloat = 15

    var body: some View {
        VStack(spacing: 0) {
            header
            ScrollView {
                VStack(alignment: .leading, spacing: 14) {
                    if let note = fx.note {
                        words(note, colour: ChromeColours.buttonOnAmberText)
                            .accessibilityIdentifier("fxNote")
                    }
                    group("Plugin") { plugin }
                    if let slice = fx.slice, !slice.controls.isEmpty {
                        group("Controls") { controls(slice) }
                    }
                    group("Plugins on the Core") { chooser }
                }
                .padding(.horizontal, 14)
                .padding(.top, 10)
                .padding(.bottom, 40)
            }
        }
        .background(ChromeColours.sheet.ignoresSafeArea())
        .presentationDetents([.medium, .large])
        .presentationDragIndicator(.visible)
        // Without this the name of the sheet takes the place of its buttons' own.
        .accessibilityElement(children: .contain)
        .accessibilityIdentifier("fxSheet")
    }

    private var header: some View {
        HStack(spacing: 8) {
            Text(fx.sliceLetter.map { "FX on slice \($0)" } ?? "FX")
                .font(.system(size: heading, weight: .bold))
                .foregroundStyle(ChromeColours.textBright)
                .accessibilityAddTraits(.isHeader)
            Spacer(minLength: 4)
            // The sheet covers PTT: while this device transmits, Stop is here.
            if let transmit = fx.transmit {
                TxPill(transmit: transmit)
                    .fixedSize()
            }
            Button {
                fx.sheet = nil
            } label: {
                Text("Done")
                    .font(.system(size: text, weight: .bold))
                    .foregroundStyle(ChromeColours.toolbarOpenText)
                    .frame(minWidth: 64, minHeight: 44)
                    .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .accessibilityIdentifier("fxDone")
        }
        .padding(.leading, 16)
        .padding(.trailing, 8)
        .padding(.top, 8)
        .overlay(alignment: .bottom) {
            Rectangle().fill(ChromeColours.sheetBorder).frame(height: 1)
        }
    }

    @ViewBuilder private var plugin: some View {
        VStack(alignment: .leading, spacing: 2) {
            Text(fx.pluginName)
                .font(.system(size: text, weight: .bold))
                .foregroundStyle(ChromeColours.text)
            if let vendor = fx.slice?.vendor, !vendor.isEmpty {
                words(vendor)
            }
        }
        if let status = fx.statusText {
            words(status, colour: fx.warning ? ChromeColours.buttonOnAmberText : ChromeColours.caption)
        }
        if let slice = fx.slice, !slice.pluginId.isEmpty {
            HStack(spacing: 6) {
                PanelButton(label: slice.on ? "On" : "Off", lit: slice.on, style: .dsp, disabled: !fx.canToggle) {
                    fx.setOn(!slice.on)
                }
                .accessibilityLabel("FX")
                .accessibilityValue(slice.on ? "On" : "Off")
                .accessibilityIdentifier("fxOn")
                PanelButton(label: "Remove", lit: false, style: .blue) {
                    fx.remove()
                }
                .accessibilityIdentifier("fxRemove")
            }
            .environment(\.panelButtonHeight, 44)
        }
    }

    @ViewBuilder private func controls(_ slice: RxPlugins.Slice) -> some View {
        ForEach(slice.controls) { control in
            if control.isSwitch {
                Toggle(isOn: Binding(get: { fx.value(control) >= 0.5 }, set: { fx.set(control, to: $0 ? 1 : 0) })) {
                    Text(control.label)
                        .font(.system(size: text))
                        .foregroundStyle(ChromeColours.text)
                }
                .tint(ChromeColours.accent)
                .frame(minHeight: 44)
                .accessibilityIdentifier("fxControl\(control.id)")
            } else {
                VStack(alignment: .leading, spacing: 0) {
                    Text(control.label)
                        .font(.system(size: text))
                        .foregroundStyle(ChromeColours.text)
                        .accessibilityHidden(true)
                    PanelSliderRow(label: nil, value: fx.value(control),
                                   range: StationCatalog.Range(min: 0, max: 1, step: 1 / Double(FxModel.places(control))),
                                   accessibility: control.label, format: { fx.text(control, at: $0) }) {
                        fx.set(control, to: $0)
                    }
                    .environment(\.panelSliderHeight, 44)
                    .accessibilityIdentifier("fxControl\(control.id)")
                }
            }
        }
        if slice.controlCount > slice.controls.count {
            words("\(slice.controlCount - slice.controls.count) more controls are in the plugin's own window, on the computer running the Core.")
        }
        words("Delay: \(slice.delayMs.formatted(.number.precision(.fractionLength(1)))) ms")
    }

    @ViewBuilder private var chooser: some View {
        if fx.olderAppConnected {
            words("A phone or computer with an older version of NereusSDR is connected. It may lose its connection while a plugin starts.")
        }
        ForEach(fx.plugins) { plugin in
            let chosen = plugin.id == fx.slice?.pluginId
            Button {
                fx.choose(plugin)
            } label: {
                HStack(spacing: 8) {
                    VStack(alignment: .leading, spacing: 1) {
                        Text(plugin.name)
                            .font(.system(size: text))
                            .foregroundStyle(ChromeColours.text)
                        if !plugin.vendor.isEmpty {
                            Text(plugin.vendor)
                                .font(.system(size: small))
                                .foregroundStyle(ChromeColours.caption)
                        }
                    }
                    Spacer(minLength: 4)
                    if chosen {
                        Image(systemName: "checkmark").foregroundStyle(ChromeColours.accent)
                    }
                }
                .frame(maxWidth: .infinity, minHeight: 44)
                .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .accessibilityAddTraits(chosen ? .isSelected : [])
            .accessibilityIdentifier("fxPlugin-\(plugin.name)")
        }
        if fx.plugins.isEmpty, !fx.scanning {
            words("The Core found no plugins. Install them on the computer running the Core.")
        }
        if !fx.failures.isEmpty {
            words(fx.failures.count == 1 ? "The Core could not read 1 plugin."
                : "The Core could not read \(fx.failures.count) plugins.")
        }
        PanelButton(label: fx.scanning ? "Looking\u{2026}" : "Rescan", lit: false, style: .blue, disabled: fx.scanning) {
            fx.scan(force: true)
        }
        .environment(\.panelButtonHeight, 44)
        .accessibilityIdentifier("fxRescan")
    }

    private func group(_ title: String, @ViewBuilder content: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 8) {
            Text(title)
                .font(.system(size: text * 0.92, weight: .bold))
                .foregroundStyle(WorkspacePalette.titleText)
                .accessibilityAddTraits(.isHeader)
            content()
        }
        .padding(10)
        .frame(maxWidth: .infinity, alignment: .leading)
        .background(ChromeColours.panel, in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius).strokeBorder(ChromeColours.sheetBorder, lineWidth: 1))
    }

    private func words(_ text: String, colour: Color = ChromeColours.caption) -> some View {
        Text(text)
            .font(.system(size: small))
            .foregroundStyle(colour)
            .fixedSize(horizontal: false, vertical: true)
    }
}
