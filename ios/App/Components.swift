import ReplayKit
import SwiftUI

/// Bewegter Hintergrund mit weichen, treibenden Lichtflecken.
struct AnimatedBackground: View {
    let theme: AppTheme
    var animated: Bool = true

    var body: some View {
        TimelineView(.animation(minimumInterval: 1.0 / 30, paused: !animated)) { context in
            let t = animated ? context.date.timeIntervalSinceReferenceDate : 0
            Canvas { ctx, size in
                ctx.fill(Path(CGRect(origin: .zero, size: size)),
                         with: .linearGradient(Gradient(colors: [theme.top, theme.bottom]),
                                               startPoint: .zero, endPoint: CGPoint(x: 0, y: size.height)))
                ctx.addFilter(.blur(radius: 70))
                let blobs: [(CGFloat, CGFloat, CGFloat, Double, Color)] = [
                    (0.15, 0.18, 0.55, 0.0, theme.accent),
                    (0.85, 0.55, 0.65, 2.1, theme.accent2),
                    (0.35, 0.90, 0.50, 4.2, theme.accent),
                ]
                for (x, y, r, phase, color) in blobs {
                    let cx = size.width * (x + 0.10 * CGFloat(sin(t * 0.25 + phase)))
                    let cy = size.height * (y + 0.06 * CGFloat(cos(t * 0.21 + phase)))
                    let radius = size.width * r * 0.5
                    ctx.fill(Path(ellipseIn: CGRect(x: cx - radius, y: cy - radius, width: radius * 2, height: radius * 2)),
                             with: .color(color.opacity(theme.isLight ? 0.25 : 0.35)))
                }
            }
        }
        .ignoresSafeArea()
    }
}

/// Logo mit pulsierenden Ringen.
struct PulseLogo: View {
    let theme: AppTheme
    var active: Bool = true
    @State private var pulse = false

    var body: some View {
        ZStack {
            ForEach(0..<3) { i in
                Circle()
                    .stroke(theme.accent.opacity(0.6), lineWidth: 2)
                    .scaleEffect(pulse ? 2.1 : 1)
                    .opacity(pulse ? 0 : 0.8)
                    .animation(.easeOut(duration: 2.4).repeatForever(autoreverses: false).delay(Double(i) * 0.8),
                               value: pulse)
            }
            Circle()
                .fill(theme.gradient)
                .shadow(color: theme.accent.opacity(0.6), radius: 20)
            Image(systemName: "iphone.radiowaves.left.and.right")
                .font(.system(size: 36, weight: .semibold))
                .foregroundColor(.white)
        }
        .frame(width: 92, height: 92)
        .onAppear { if active { pulse = true } }
    }
}

/// Karte mit Glas-Effekt.
struct GlassCard<Content: View>: View {
    let theme: AppTheme
    let content: Content

    init(theme: AppTheme, @ViewBuilder content: () -> Content) {
        self.theme = theme
        self.content = content()
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 14) { content }
            .padding(18)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(.ultraThinMaterial, in: RoundedRectangle(cornerRadius: 24, style: .continuous))
            .overlay(RoundedRectangle(cornerRadius: 24, style: .continuous)
                .stroke(theme.accent.opacity(0.25), lineWidth: 1))
    }
}

struct CardTitle: View {
    let text: String
    let symbol: String
    let theme: AppTheme

    var body: some View {
        Label(text.uppercased(), systemImage: symbol)
            .font(.caption.weight(.bold))
            .foregroundColor(theme.accent)
    }
}

/// Segmentauswahl mit gleitender Markierung.
struct SlidingPicker<T: Hashable & Identifiable>: View {
    let items: [T]
    @Binding var selection: T
    let label: (T) -> String
    let theme: AppTheme
    @Namespace private var ns

    var body: some View {
        HStack(spacing: 4) {
            ForEach(items) { item in
                let selected = item == selection
                Text(label(item))
                    .font(.subheadline.weight(selected ? .semibold : .regular))
                    .foregroundColor(selected ? .white : theme.textDim)
                    .padding(.vertical, 9)
                    .frame(maxWidth: .infinity)
                    .background {
                        if selected {
                            Capsule().fill(theme.gradient).matchedGeometryEffect(id: "sel", in: ns)
                        }
                    }
                    .contentShape(Capsule())
                    .onTapGesture {
                        withAnimation(.spring(response: 0.35, dampingFraction: 0.8)) { selection = item }
                        UISelectionFeedbackGenerator().selectionChanged()
                    }
            }
        }
        .padding(4)
        .background(Capsule().fill(theme.text.opacity(0.08)))
    }
}

/// Unsichtbarer System-Knopf für die Bildschirmübertragung. Ein eigener,
/// schöner Knopf löst ihn aus.
final class BroadcastController: ObservableObject {
    let picker: RPSystemBroadcastPickerView = {
        let picker = RPSystemBroadcastPickerView(frame: CGRect(x: 0, y: 0, width: 50, height: 50))
        picker.preferredExtension = (Bundle.main.bundleIdentifier ?? "com.psshare.mirror") + ".Broadcast"
        picker.showsMicrophoneButton = false
        return picker
    }()

    func start() {
        for view in picker.subviews {
            if let button = view as? UIButton {
                button.sendActions(for: .allTouchEvents)
                return
            }
        }
    }
}

struct BroadcastPickerHost: UIViewRepresentable {
    let controller: BroadcastController
    func makeUIView(context: Context) -> RPSystemBroadcastPickerView { controller.picker }
    func updateUIView(_ uiView: RPSystemBroadcastPickerView, context: Context) {}
}

/// Großer, leuchtender Start-Knopf.
struct BroadcastButton: View {
    let theme: AppTheme
    let live: Bool
    let action: () -> Void
    @State private var glow = false

    var body: some View {
        Button(action: {
            UIImpactFeedbackGenerator(style: .medium).impactOccurred()
            action()
        }) {
            HStack(spacing: 12) {
                Image(systemName: live ? "stop.circle.fill" : "play.tv.fill")
                    .font(.title2.weight(.semibold))
                Text(live ? "Spiegeln beenden" : "Spiegeln starten")
                    .font(.title3.weight(.bold))
            }
            .foregroundColor(.white)
            .frame(maxWidth: .infinity)
            .padding(.vertical, 20)
            .background(
                Capsule().fill(live ? LinearGradient(colors: [.red, .pink], startPoint: .leading, endPoint: .trailing)
                                    : theme.gradient)
            )
            .shadow(color: (live ? Color.red : theme.accent).opacity(glow ? 0.7 : 0.3), radius: glow ? 24 : 10)
            .scaleEffect(glow ? 1.015 : 1)
        }
        .buttonStyle(PressableStyle())
        .onAppear {
            withAnimation(.easeInOut(duration: 1.6).repeatForever(autoreverses: true)) { glow = true }
        }
    }
}

struct PressableStyle: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .scaleEffect(configuration.isPressed ? 0.96 : 1)
            .animation(.spring(response: 0.25, dampingFraction: 0.6), value: configuration.isPressed)
    }
}

/// Blinkender Statuspunkt.
struct StatusDot: View {
    let color: Color
    @State private var on = false

    var body: some View {
        Circle()
            .fill(color)
            .frame(width: 10, height: 10)
            .overlay(Circle().stroke(color.opacity(0.5), lineWidth: 6).scaleEffect(on ? 2 : 1).opacity(on ? 0 : 1))
            .onAppear {
                withAnimation(.easeOut(duration: 1.2).repeatForever(autoreverses: false)) { on = true }
            }
    }
}
