import CoreGraphics
import Foundation

/// Gemeinsame Einstellungen von App und Broadcast-Erweiterung.
/// Werden ueber eine App Group geteilt. Ist die App Group nicht verfuegbar
/// (z. B. bei manchen Sideloading-Tools), sucht die Erweiterung die PS4 selbst.
enum MirrorConfig {
    static let appGroup = "group.com.psshare.mirror"
    static let port: UInt16 = 9988
    static let hello = Data("PSMIRROR 1\n".utf8)

    static var defaults: UserDefaults {
        UserDefaults(suiteName: appGroup) ?? .standard
    }

    /// Manuell eingetragene oder zuletzt gefundene PS4-Adresse.
    static var ps4Host: String? {
        get {
            let value = defaults.string(forKey: "ps4Host")?.trimmingCharacters(in: .whitespacesAndNewlines)
            return (value?.isEmpty ?? true) ? nil : value
        }
        set { defaults.set(newValue, forKey: "ps4Host") }
    }

    static var quality: Quality {
        get { Quality(rawValue: defaults.string(forKey: "quality") ?? "") ?? .medium }
        set { defaults.set(newValue.rawValue, forKey: "quality") }
    }

    enum Quality: String, CaseIterable, Identifiable {
        case low, medium, high

        var id: String { rawValue }

        var title: String {
            switch self {
            case .low: return "Schnell"
            case .medium: return "Ausgewogen"
            case .high: return "Scharf"
            }
        }

        /// Das Bild wird so verkleinert, dass es in diese Box passt.
        var maxSize: CGSize {
            switch self {
            case .low: return CGSize(width: 960, height: 540)
            case .medium: return CGSize(width: 1280, height: 720)
            case .high: return CGSize(width: 1920, height: 1080)
            }
        }

        var jpegQuality: CGFloat {
            switch self {
            case .low: return 0.5
            case .medium: return 0.6
            case .high: return 0.7
            }
        }

        var framesPerSecond: Double {
            switch self {
            case .low: return 30
            case .medium: return 30
            case .high: return 24
            }
        }

        var detail: String {
            switch self {
            case .low: return "960×540 – geringste Verzögerung, auch bei schwachem WLAN"
            case .medium: return "1280×720 – empfohlen"
            case .high: return "1920×1080 – beste Schärfe, braucht gutes WLAN"
            }
        }
    }
}
