import SwiftUI

struct ContentView: View {
    @AppStorage("appTheme") private var themeID = AppTheme.ocean.rawValue
    @AppStorage("appAnimations") private var animations = true

    @State private var mode = MirrorConfig.mode
    @State private var manualAddress = MirrorConfig.manualAddress
    @State private var relayAddress = MirrorConfig.relayAddress
    @State private var relayCode = MirrorConfig.relayCode
    @State private var resolution = MirrorConfig.resolution
    @State private var fps = MirrorConfig.frameRate
    @State private var quality = MirrorConfig.jpegQuality

    @State private var searching = false
    @State private var found: [String] = []
    @State private var selectedHost = MirrorConfig.lastFoundHost
    @State private var searchMessage: String?
    @State private var status: MirrorConfig.Status?
    @State private var showSettings = false
    @State private var appeared = false

    @StateObject private var broadcast = BroadcastController()
    private let statusTimer = Timer.publish(every: 1, on: .main, in: .common).autoconnect()

    private var theme: AppTheme { AppTheme(rawValue: themeID) ?? .ocean }
    private var isLive: Bool {
        guard let s = status, s.state == "live" else { return false }
        return Date().timeIntervalSince(s.updated) < 4
    }

    var body: some View {
        ZStack {
            AnimatedBackground(theme: theme, animated: animations)

            ScrollView(showsIndicators: false) {
                VStack(spacing: 20) {
                    header
                    statusBanner
                    modePicker
                    modeCard
                    pictureCard
                    BroadcastButton(theme: theme, live: isLive) { broadcast.start() }
                        .padding(.top, 4)
                    tips
                    Text("Made by tec-ali")
                        .font(.footnote.weight(.semibold))
                        .foregroundColor(theme.textDim)
                        .padding(.top, 8)
                }
                .padding(.horizontal, 20)
                .padding(.bottom, 40)
                .opacity(appeared ? 1 : 0)
                .offset(y: appeared ? 0 : 30)
            }

            // Unsichtbarer System-Knopf, wird vom eigenen Knopf ausgelöst
            BroadcastPickerHost(controller: broadcast)
                .frame(width: 1, height: 1)
                .opacity(0.01)
                .allowsHitTesting(false)
        }
        .preferredColorScheme(theme.colorScheme)
        .tint(theme.accent)
        .sheet(isPresented: $showSettings) {
            SettingsView(themeID: $themeID, animations: $animations)
        }
        .onReceive(statusTimer) { _ in refreshStatus() }
        .task {
            withAnimation(.spring(response: 0.7, dampingFraction: 0.8)) { appeared = true }
            refreshStatus()
            if mode == .auto && selectedHost == nil { await search() }
        }
    }

    // MARK: Kopf

    private var header: some View {
        HStack(alignment: .center, spacing: 16) {
            PulseLogo(theme: theme, active: animations)
                .padding(18)
            VStack(alignment: .leading, spacing: 4) {
                Text("PS-Share")
                    .font(.system(size: 34, weight: .heavy, design: .rounded))
                    .foregroundColor(theme.text)
                Text("Dein Handy auf der PS4")
                    .font(.subheadline)
                    .foregroundColor(theme.textDim)
            }
            Spacer()
            Button { showSettings = true } label: {
                Image(systemName: "paintpalette.fill")
                    .font(.title3)
                    .foregroundColor(theme.text)
                    .padding(12)
                    .background(.ultraThinMaterial, in: Circle())
            }
        }
        .padding(.top, 8)
    }

    @ViewBuilder private var statusBanner: some View {
        if let s = status, Date().timeIntervalSince(s.updated) < 8 || s.state == "error" {
            HStack(spacing: 12) {
                StatusDot(color: s.state == "live" ? .green : s.state == "error" ? .red : .orange)
                VStack(alignment: .leading, spacing: 2) {
                    Text(s.state == "live" ? "Live auf der PS4" : s.state == "error" ? "Fehler" : "Verbinde …")
                        .font(.subheadline.weight(.bold))
                        .foregroundColor(theme.text)
                    Text(s.detail).font(.caption).foregroundColor(theme.textDim).lineLimit(2)
                }
                Spacer()
                if s.state == "live" && s.fps > 0 {
                    Text("\(Int(s.fps.rounded())) FPS")
                        .font(.caption.monospacedDigit().weight(.bold))
                        .padding(.horizontal, 10).padding(.vertical, 6)
                        .background(Capsule().fill(theme.accent.opacity(0.25)))
                        .foregroundColor(theme.text)
                }
            }
            .padding(14)
            .background(.ultraThinMaterial, in: RoundedRectangle(cornerRadius: 18, style: .continuous))
            .transition(.move(edge: .top).combined(with: .opacity))
        }
    }

    // MARK: Verbindungsart

    private var modePicker: some View {
        SlidingPicker(items: MirrorConfig.Mode.allCases, selection: $mode, label: { $0.title }, theme: theme)
            .onChange(of: mode) { MirrorConfig.mode = $0 }
    }

    @ViewBuilder private var modeCard: some View {
        Group {
            switch mode {
            case .auto: autoCard
            case .manual: manualCard
            case .remote: remoteCard
            }
        }
        .transition(.asymmetric(insertion: .move(edge: .trailing).combined(with: .opacity),
                                removal: .opacity))
        .id(mode)
    }

    private var autoCard: some View {
        GlassCard(theme: theme) {
            CardTitle(text: "Im selben WLAN", symbol: "wifi", theme: theme)
            Button { Task { await search() } } label: {
                HStack {
                    Image(systemName: "magnifyingglass")
                    Text(searching ? "Suche läuft …" : "PS4 suchen").fontWeight(.semibold)
                    Spacer()
                    if searching { ProgressView() }
                }
                .padding(14)
                .background(RoundedRectangle(cornerRadius: 14).fill(theme.accent.opacity(0.18)))
            }
            .disabled(searching)

            ForEach(found, id: \.self) { ip in
                Button {
                    withAnimation(.spring()) { selectedHost = ip }
                    MirrorConfig.lastFoundHost = ip
                } label: {
                    HStack {
                        Image(systemName: "gamecontroller.fill").foregroundColor(theme.accent)
                        Text("PS4 · \(ip)").foregroundColor(theme.text)
                        Spacer()
                        if ip == selectedHost {
                            Image(systemName: "checkmark.circle.fill").foregroundColor(theme.accent)
                                .transition(.scale.combined(with: .opacity))
                        }
                    }
                    .padding(.vertical, 6)
                }
                .transition(.move(edge: .leading).combined(with: .opacity))
            }

            Text(searchMessage ?? "Starte zuerst „PS-Share“ auf der PS4. Die Suche findet sie automatisch.")
                .font(.footnote).foregroundColor(theme.textDim)
        }
    }

    private var manualCard: some View {
        GlassCard(theme: theme) {
            CardTitle(text: "Adresse eingeben", symbol: "network", theme: theme)
            TextField("z. B. 192.168.0.42 oder meinhaus.ddns.net:9988", text: $manualAddress)
                .textInputAutocapitalization(.never)
                .disableAutocorrection(true)
                .keyboardType(.URL)
                .padding(14)
                .background(RoundedRectangle(cornerRadius: 14).fill(theme.text.opacity(0.08)))
                .onChange(of: manualAddress) { MirrorConfig.manualAddress = $0 }
            Text("Für ein anderes Netz zu Hause (z. B. Repeater/Gast-WLAN) die IP vom Fernseher eintragen. Von unterwegs geht das nur mit Portweiterleitung (TCP 9988) im Router – einfacher ist „Von überall“.")
                .font(.footnote).foregroundColor(theme.textDim)
        }
    }

    private var remoteCard: some View {
        GlassCard(theme: theme) {
            CardTitle(text: "Von überall verbinden", symbol: "globe.europe.africa.fill", theme: theme)
            VStack(alignment: .leading, spacing: 6) {
                Text("Code vom Fernseher").font(.caption).foregroundColor(theme.textDim)
                TextField("000 000", text: $relayCode)
                    .keyboardType(.numberPad)
                    .font(.system(size: 34, weight: .bold, design: .rounded).monospacedDigit())
                    .multilineTextAlignment(.center)
                    .padding(12)
                    .background(RoundedRectangle(cornerRadius: 14).fill(theme.text.opacity(0.08)))
                    .onChange(of: relayCode) { MirrorConfig.relayCode = $0 }
            }
            VStack(alignment: .leading, spacing: 6) {
                Text("Relay-Server").font(.caption).foregroundColor(theme.textDim)
                TextField("z. B. relay.meinserver.de", text: $relayAddress)
                    .textInputAutocapitalization(.never)
                    .disableAutocorrection(true)
                    .keyboardType(.URL)
                    .padding(14)
                    .background(RoundedRectangle(cornerRadius: 14).fill(theme.text.opacity(0.08)))
                    .onChange(of: relayAddress) { MirrorConfig.relayAddress = $0 }
            }
            Text("Funktioniert auch mit mobilen Daten oder einem fremden WLAN. Auf der PS4 im Menü „Fernverbindung“ einschalten und denselben Relay-Server eintragen.")
                .font(.footnote).foregroundColor(theme.textDim)
        }
    }

    // MARK: Bild

    private var pictureCard: some View {
        GlassCard(theme: theme) {
            CardTitle(text: "Bild", symbol: "tv", theme: theme)
            Text("Auflösung").font(.caption).foregroundColor(theme.textDim)
            SlidingPicker(items: MirrorConfig.Resolution.allCases, selection: $resolution, label: { $0.title }, theme: theme)
                .onChange(of: resolution) { MirrorConfig.resolution = $0 }
            Text(resolution.detail).font(.footnote).foregroundColor(theme.textDim)

            Text("Bilder pro Sekunde").font(.caption).foregroundColor(theme.textDim)
            SlidingPicker(items: MirrorConfig.frameRates.map { FPSItem(value: $0) },
                          selection: Binding(get: { FPSItem(value: fps) }, set: { fps = $0.value }),
                          label: { "\($0.value)" }, theme: theme)
                .onChange(of: fps) { MirrorConfig.frameRate = $0 }

            HStack {
                Text("Schärfe").font(.caption).foregroundColor(theme.textDim)
                Spacer()
                Text("\(Int(quality * 100)) %").font(.caption.monospacedDigit()).foregroundColor(theme.text)
            }
            Slider(value: $quality, in: 0.3...0.9, step: 0.05)
                .onChange(of: quality) { MirrorConfig.jpegQuality = $0 }
        }
    }

    private var tips: some View {
        VStack(alignment: .leading, spacing: 10) {
            tip("bolt.horizontal.fill", "PS4 am besten per LAN-Kabel anschließen – das macht das Bild flüssiger.")
            tip("speaker.slash.fill", "Es wird nur das Bild übertragen, kein Ton.")
            tip("rotate.right", "Querformat füllt den Fernseher am besten. Auf der PS4 gibt es im Menü (OPTIONS) noch „Ausfüllen“.")
        }
        .padding(.horizontal, 4)
    }

    private func tip(_ icon: String, _ text: String) -> some View {
        HStack(alignment: .top, spacing: 10) {
            Image(systemName: icon).foregroundColor(theme.accent).frame(width: 22)
            Text(text).font(.footnote).foregroundColor(theme.textDim)
        }
    }

    // MARK: Logik

    private func refreshStatus() {
        let s = MirrorConfig.readStatus()
        withAnimation(.spring(response: 0.5, dampingFraction: 0.8)) { status = s }
    }

    @MainActor
    private func search() async {
        withAnimation { searching = true; searchMessage = nil }
        let result = await PS4Finder.findPS4s()
        withAnimation(.spring()) {
            found = result
            searching = false
            if result.isEmpty {
                searchMessage = "Keine PS4 gefunden. Läuft PS-Share auf der PS4 und seid ihr im selben Netz? Sonst „Adresse“ oder „Von überall“ nutzen."
            } else if selectedHost == nil || !result.contains(selectedHost!) {
                selectedHost = result[0]
                MirrorConfig.lastFoundHost = result[0]
            }
        }
        if !result.isEmpty { UINotificationFeedbackGenerator().notificationOccurred(.success) }
    }
}

private struct FPSItem: Hashable, Identifiable {
    let value: Int
    var id: Int { value }
}
