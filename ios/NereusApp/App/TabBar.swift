// NereusSDR for iOS: the tab bar as the board draws it: NereusSDR's flat bar with its own glyphs
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import SwiftUI

/// The tab bar (spec section 5.1 item 2, section 5.2, board `.tabbar`):
/// a flat bar the colour of the toolbar across the bottom, the six tabs in
/// equal columns, each its glyph over its name, the chosen one in the
/// accent. Sideways it takes iOS's compact form, each glyph beside its
/// name, the six in a centred row. On an iPad each glyph sits over its
/// name, the six in a centred row either way up.
struct TabBar: View {
    @Binding var selection: AppTab
    let sideways: Bool
    /// An iPad either way up (spec section 5.6): each glyph over its name,
    /// the six a fixed width apart in the middle of the bar.
    var iPad = false
    /// The logbook, whose questions put an amber dot on Tools (station
    /// logbook design, section 9.5). Read here, so that a question draws the bar again and no screen.
    var logbook: LogbookModel?

    static let accessibilityIdentifier = "Sections"
    /// Each tab's width on an iPad: six fit the narrowest iPad upright (744 points).
    static let iPadItemWidth: CGFloat = 116

    var body: some View {
        Group {
            if iPad {
                HStack(alignment: .top, spacing: 0) {
                    ForEach(AppTab.allCases) { tab in
                        item(tab)
                            .frame(width: Self.iPadItemWidth)
                    }
                }
                .padding(.top, 9)
                .frame(maxWidth: .infinity)
            } else if sideways {
                HStack(alignment: .center, spacing: 34) {
                    ForEach(AppTab.allCases) { tab in
                        item(tab)
                    }
                }
                .padding(.top, 5)
                .frame(maxWidth: .infinity, alignment: .top)
            } else {
                HStack(alignment: .top, spacing: 0) {
                    ForEach(AppTab.allCases) { tab in
                        item(tab)
                            .frame(maxWidth: .infinity)
                    }
                }
                .padding(.top, 7)
            }
        }
        .padding(.bottom, sideways && !iPad ? 4 : 6)
        .background(ChromeColours.bar.ignoresSafeArea(edges: [.bottom, .horizontal]))
        .overlay(alignment: .top) {
            Rectangle().fill(ChromeColours.barBorder).frame(height: 1).ignoresSafeArea(edges: .horizontal)
        }
        .accessibilityElement(children: .contain)
        .accessibilityLabel("Sections")
        .accessibilityIdentifier(Self.accessibilityIdentifier)
    }

    private func item(_ tab: AppTab) -> some View {
        let chosen = tab == selection
        return Button {
            selection = tab
        } label: {
            Group {
                if iPad {
                    VStack(spacing: 4) {
                        glyph(tab).frame(width: 32, height: 26)
                        Text(tab.title).font(.system(size: 13, weight: .semibold))
                    }
                } else if sideways {
                    HStack(spacing: 6) {
                        glyph(tab).frame(width: 27, height: 21)
                        Text(tab.title).font(.system(size: 12, weight: .semibold))
                    }
                    .frame(height: 26)
                } else {
                    VStack(spacing: 3) {
                        glyph(tab).frame(width: 32, height: 26)
                        Text(tab.title).font(.system(size: 10, weight: .semibold))
                    }
                }
            }
            // The chosen tab in the glass border's lighter step, so it reads on
            // the bar (docs/architecture/2026-10-20-phone-workspace-look-design.md,
            // section 9 and section 13 item 5).
            .foregroundStyle(chosen ? WorkspacePalette.tabChosen : ChromeColours.textFaint)
            .lineLimit(1)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityLabel(tab.title)
        .accessibilityValue(waiting(tab).map { "\($0) waiting" } ?? "")
        .accessibilityAddTraits(chosen ? [.isSelected, .isButton] : .isButton)
        .accessibilityIdentifier("tab." + tab.rawValue)
    }

    /// The questions behind a tab, in words; nil without any.
    private func waiting(_ tab: AppTab) -> String? {
        tab == .tools ? LogbookModel.questionsText(logbook?.questions ?? 0) : nil
    }

    private func glyph(_ tab: AppTab) -> some View {
        TabGlyph(tab: tab)
            .overlay(alignment: .topTrailing) {
                if waiting(tab) != nil {
                    Circle()
                        .fill(WorkspacePalette.amberText)
                        .frame(width: 10, height: 10)
                        .padding(2)
                        .background(ChromeColours.bar, in: Circle())
                        .offset(x: 5, y: -3)
                }
            }
    }
}
