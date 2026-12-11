import CoreGraphics
import Foundation

/// Gemeinsame Einstellungen von App und Broadcast-Erweiterung (über App Group).
/// Ist die App Group nicht verfügbar (manche Sideloading-Tools), sucht die
/// Erweiterung die PS4 im WLAN selbst.
enum MirrorConfig {
    static let appGroup = "group.com.psshare.mirror"
    static let port: UInt16 = 9988
    static let relayPort: UInt16 = 9989
    static let helloPrefix = Data("PSMIRROR ".utf8)
    static let helloLength = 11

    static var defaults: UserDefaults {
        UserDefaults(suiteName: appGroup) ?? .standard
    }

    // MARK: Verbindung

    enum Mode: String, CaseIterable, Identifiable {
        case auto, manual, remote
        var id: String { rawValue }
        var title: String {
            switch self {
            case .auto: return "WLAN"
            case .manual: return "Adresse"
            case .remote: return "Von überall"
            }
        }
        var symbol: String {
            switch self {
            case .auto: return "wifi"
            case .manual: return "network"
            case .remote: return "globe.europe.africa.fill"
            }
        }
    }

    static var mode: Mode {
        get { Mode(rawValue: defaults.string(forKey: "mode") ?? "") ?? .auto }
        set { defaults.set(newValue.rawValue, forKey: "mode") }
    }

    /// Zuletzt gefundene PS4 im WLAN.
    static var lastFoundHost: String? {
        get { nonEmpty(defaults.string(forKey: "ps4Host")) }
        set { defaults.set(newValue, forKey: "ps4Host") }
    }

    /// Manuell eingegebene Adresse: IP oder Name, optional mit ":Port"
    /// (z. B. für Portweiterleitung im Router oder ein anderes Netz).
    static var manualAddress: String {
        get { defaults.string(forKey: "manualAddress") ?? "" }
        set { defaults.set(newValue, forKey: "manualAddress") }
    }

    static var relayAddress: String {
        get { defaults.string(forKey: "relayAddress") ?? "" }
        set { defaults.set(newValue, forKey: "relayAddress") }
    }

    static var relayCode: String {
        get { defaults.string(forKey: "relayCode") ?? "" }
        set { defaults.set(newValue.filter { $0.isLetter || $0.isNumber }, forKey: "relayCode") }
    }

    // MARK: Bild

    enum Resolution: String, CaseIterable, Identifiable {
        case auto, p540, p720, p1080
        var id: String { rawValue }
        var title: String {
            switch self {
            case .auto: return "Auto"
            case .p540: return "540p"
            case .p720: return "720p"
            case .p1080: return "1080p"
            }
        }
        var detail: String {
            switch self {
            case .auto: return "Die PS4 entscheidet (Standard 720p)"
            case .p540: return "960×540 – am flüssigsten"
            case .p720: return "1280×720 – HD"
            case .p1080: return "1920×1080 – Full HD, braucht starkes WLAN"
            }
        }
        var size: CGSize? {
            switch self {
            case .auto: return nil
            case .p540: return CGSize(width: 960, height: 540)
            case .p720: return CGSize(width: 1280, height: 720)
            case .p1080: return CGSize(width: 1920, height: 1080)
            }
        }
    }

    static var resolution: Resolution {
        get { Resolution(rawValue: defaults.string(forKey: "resolution") ?? "") ?? .auto }
        set { defaults.set(newValue.rawValue, forKey: "resolution") }
    }

    static let frameRates = [15, 24, 30, 60]
    static var frameRate: Int {
        get { let v = defaults.integer(forKey: "fps"); return frameRates.contains(v) ? v : 30 }
        set { defaults.set(newValue, forKey: "fps") }
    }

    /// JPEG-Qualität 0.3 … 0.9
    static var jpegQuality: Double {
        get { let v = defaults.double(forKey: "jpegQuality"); return v == 0 ? 0.6 : min(0.9, max(0.3, v)) }
        set { defaults.set(newValue, forKey: "jpegQuality") }
    }

    // MARK: Status (Erweiterung -> App)

    struct Status {
        var state: String      // "connecting", "live", "error", "idle"
        var detail: String
        var fps: Double
        var updated: Date
    }

    static func publishStatus(_ state: String, detail: String, fps: Double = 0) {
        defaults.set(["state": state, "detail": detail, "fps": fps, "updated": Date().timeIntervalSince1970],
                     forKey: "status")
    }

    static func readStatus() -> Status? {
        guard let d = defaults.dictionary(forKey: "status"),
              let state = d["state"] as? String,
              let updated = d["updated"] as? Double else { return nil }
        return Status(state: state, detail: d["detail"] as? String ?? "", fps: d["fps"] as? Double ?? 0,
                      updated: Date(timeIntervalSince1970: updated))
    }

    // MARK: Hilfen

    /// "host", "host:port" -> (host, port)
    static func split(_ address: String, defaultPort: UInt16) -> (host: String, port: UInt16)? {
        let trimmed = address.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !trimmed.isEmpty else { return nil }
        if let colon = trimmed.lastIndex(of: ":"), trimmed.filter({ $0 == ":" }).count == 1 {
            let host = String(trimmed[..<colon])
            let port = UInt16(trimmed[trimmed.index(after: colon)...]) ?? defaultPort
            return host.isEmpty ? nil : (host, port)
        }
        return (trimmed, defaultPort)
    }

    private static func nonEmpty(_ s: String?) -> String? {
        guard let v = s?.trimmingCharacters(in: .whitespacesAndNewlines), !v.isEmpty else { return nil }
        return v
    }
}
