import SwiftUI

/// Farbthemen – dieselben wie auf der PS4.
enum AppTheme: String, CaseIterable, Identifiable {
    case ocean, sunset, forest, neon, midnight, light

    var id: String { rawValue }

    var name: String {
        switch self {
        case .ocean: return "Ozean"
        case .sunset: return "Sonnenuntergang"
        case .forest: return "Wald"
        case .neon: return "Neon"
        case .midnight: return "Mitternacht"
        case .light: return "Hell"
        }
    }

    var top: Color { Color(hex: hexes.0) }
    var bottom: Color { Color(hex: hexes.1) }
    var accent: Color { Color(hex: hexes.2) }
    var accent2: Color { Color(hex: hexes.3) }
    var isLight: Bool { self == .light }
    var text: Color { isLight ? Color(hex: 0x0F172A) : .white }
    var textDim: Color { isLight ? Color(hex: 0x4B5875) : Color.white.opacity(0.68) }
    var colorScheme: ColorScheme { isLight ? .light : .dark }

    private var hexes: (UInt32, UInt32, UInt32, UInt32) {
        switch self {
        case .ocean: return (0x0A1428, 0x10325E, 0x3FA9F5, 0x7B61FF)
        case .sunset: return (0x22091F, 0x6E2236, 0xFF8A4C, 0xFF4F8B)
        case .forest: return (0x07170F, 0x184530, 0x4CD98A, 0xB6F36B)
        case .neon: return (0x0B0220, 0x290A4D, 0xFF2ED1, 0x00F0FF)
        case .midnight: return (0x050507, 0x1B1B24, 0xE5E5EA, 0x8E8E93)
        case .light: return (0xF3F6FB, 0xD5E0F1, 0x2F6FEB, 0x8B5CF6)
        }
    }

    var gradient: LinearGradient {
        LinearGradient(colors: [accent, accent2], startPoint: .topLeading, endPoint: .bottomTrailing)
    }
}

extension Color {
    init(hex: UInt32) {
        self.init(red: Double((hex >> 16) & 0xFF) / 255,
                  green: Double((hex >> 8) & 0xFF) / 255,
                  blue: Double(hex & 0xFF) / 255)
    }
}
