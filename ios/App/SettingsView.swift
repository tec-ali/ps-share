import SwiftUI

struct SettingsView: View {
    @Binding var themeID: String
    @Binding var animations: Bool
    @Environment(\.dismiss) private var dismiss

    private var theme: AppTheme { AppTheme(rawValue: themeID) ?? .ocean }
    private let columns = [GridItem(.flexible(), spacing: 14), GridItem(.flexible(), spacing: 14)]

    var body: some View {
        NavigationView {
            ZStack {
                AnimatedBackground(theme: theme, animated: animations)
                ScrollView {
                    VStack(alignment: .leading, spacing: 22) {
                        Text("Thema").font(.headline).foregroundColor(theme.text)
                        LazyVGrid(columns: columns, spacing: 14) {
                            ForEach(AppTheme.allCases) { t in
                                ThemeSwatch(theme: t, selected: t.rawValue == themeID)
                                    .onTapGesture {
                                        withAnimation(.easeInOut(duration: 0.5)) { themeID = t.rawValue }
                                        UISelectionFeedbackGenerator().selectionChanged()
                                    }
                            }
                        }

                        GlassCard(theme: theme) {
                            Toggle(isOn: $animations) {
                                Label("Animationen", systemImage: "wand.and.stars")
                                    .foregroundColor(theme.text)
                            }
                            Text("Bewegter Hintergrund und Effekte. Aus spart etwas Akku.")
                                .font(.footnote).foregroundColor(theme.textDim)
                        }

                        GlassCard(theme: theme) {
                            CardTitle(text: "Über", symbol: "info.circle", theme: theme)
                            Text("PS-Share spiegelt deinen Bildschirm auf eine PS4 mit der PS-Share-Homebrew-App. Das Thema der PS4 stellst du dort im Menü (OPTIONS-Taste) ein.")
                                .font(.footnote).foregroundColor(theme.textDim)
                            Text("Made by tec-ali")
                                .font(.footnote.weight(.semibold)).foregroundColor(theme.text)
                        }
                    }
                    .padding(20)
                }
            }
            .navigationTitle("Aussehen")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .confirmationAction) {
                    Button(action: { dismiss() }) { Text("Fertig").bold() }
                }
            }
        }
        .preferredColorScheme(theme.colorScheme)
        .tint(theme.accent)
    }
}

private struct ThemeSwatch: View {
    let theme: AppTheme
    let selected: Bool

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            ZStack(alignment: .bottomTrailing) {
                RoundedRectangle(cornerRadius: 16, style: .continuous)
                    .fill(LinearGradient(colors: [theme.top, theme.bottom], startPoint: .top, endPoint: .bottom))
                    .frame(height: 86)
                HStack(spacing: -8) {
                    Circle().fill(theme.accent).frame(width: 26, height: 26)
                    Circle().fill(theme.accent2).frame(width: 26, height: 26)
                }
                .padding(10)
            }
            Text(theme.name).font(.subheadline.weight(.semibold))
        }
        .padding(10)
        .background(.ultraThinMaterial, in: RoundedRectangle(cornerRadius: 20, style: .continuous))
        .overlay(RoundedRectangle(cornerRadius: 20, style: .continuous)
            .stroke(selected ? theme.accent : Color.clear, lineWidth: 3))
        .scaleEffect(selected ? 1.03 : 1)
        .animation(.spring(response: 0.35, dampingFraction: 0.7), value: selected)
    }
}
