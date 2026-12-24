// NereusSDR for iOS: the flag shown beside a DXCC country, from the table every device reads
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation

/// The table `resources/dxcc-flags.csv`, read once: a DXCC country's number,
/// its main prefix as ``LogPlace/prefix`` has it, and the code its flag is
/// made from. A country without a flag of its own has none, and neither has
/// one that is not in the table.
public struct CountryFlags: Sendable {
    /// The file in the app's bundle; no flags where there is none.
    public static let bundled: CountryFlags = {
        guard let url = Bundle.main.url(forResource: "dxcc-flags", withExtension: "csv"), let data = try? Data(contentsOf: url) else {
            return CountryFlags(text: "")
        }
        return CountryFlags(text: String(decoding: data, as: UTF8.self))
    }()

    public struct Row: Equatable, Sendable {
        public let number: Int
        public let prefix: String
        /// `FR`, or `GB-SCT` for a part of a country with its own flag; empty for no flag.
        public let code: String
    }

    public let rows: [Row]
    private let byPrefix: [String: String]
    private let byNumber: [Int: String]

    public init(text: String) {
        var rows: [Row] = []
        for line in text.split(whereSeparator: \.isNewline) where !line.hasPrefix("#") {
            // The name, last, is for the reader of the file.
            let values = line.split(separator: ",", maxSplits: 3, omittingEmptySubsequences: false).map(String.init)
            if values.count == 4, let number = Int(values[0]) {
                rows.append(Row(number: number, prefix: values[1], code: values[2]))
            }
        }
        self.rows = rows
        byPrefix = Dictionary(rows.map { ($0.prefix, Self.flag(code: $0.code)) }) { first, _ in first }
        byNumber = Dictionary(rows.map { ($0.number, Self.flag(code: $0.code)) }) { first, _ in first }
    }

    /// The flag of the country with this main prefix, or "".
    public func flag(prefix: String) -> String { byPrefix[prefix] ?? "" }

    /// The flag of the country with this DXCC number, or "".
    public func flag(number: Int) -> String { byNumber[number] ?? "" }

    /// The system's flag characters for a code, or "" when it is not one.
    static func flag(code: String) -> String {
        let letters = code.unicodeScalars.filter { $0 != "-" }
        guard letters.count >= 2, letters.allSatisfy({ ("A"..."Z").contains($0) }) else {
            return ""
        }
        var out = String.UnicodeScalarView()
        func add(_ value: UInt32) { Unicode.Scalar(value).map { out.append($0) } }
        if letters.count == 2 {
            letters.forEach { add(0x1F1E6 + $0.value - 65) }
        } else {
            // A black flag, the code in tag letters, and the end tag.
            add(0x1F3F4)
            letters.forEach { add(0xE0061 + $0.value - 65) }
            add(0xE007F)
        }
        return String(out)
    }
}
