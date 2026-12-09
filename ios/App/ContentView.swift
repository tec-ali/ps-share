import SwiftUI

struct ContentView: View {
    @State private var host: String = MirrorConfig.ps4Host ?? ""
    @State private var quality: MirrorConfig.Quality = MirrorConfig.quality
    @State private var searching = false
    @State private var found: [String] = []
    @State private var searchMessage: String?

    var body: some View {
        NavigationView {
            Form {
                Section(header: Text("1. PlayStation 4 finden"),
                        footer: Text("Starte zuerst die App „PS-Share“ auf der PS4. Ihre Adresse steht auf dem Fernseher.")) {
                    Button(action: { Task { await search() } }) {
                        HStack {
                            Label(searching ? "Suche läuft …" : "PS4 im WLAN suchen", systemImage: "magnifyingglass")
                            if searching {
                                Spacer()
                                ProgressView()
                            }
                        }
                    }
                    .disabled(searching)

                    ForEach(found, id: \.self) { ip in
                        Button(action: { select(ip) }) {
                            HStack {
                                Label("PS4 – \(ip)", systemImage: "gamecontroller.fill")
                                Spacer()
                                if ip == host {
                                    Image(systemName: "checkmark").foregroundColor(.accentColor)
                                }
                            }
                        }
                    }

                    if let message = searchMessage {
                        Text(message).font(.footnote).foregroundColor(.secondary)
                    }

                    HStack {
                        Text("IP-Adresse")
                        TextField("z. B. 192.168.0.42", text: $host)
                            .keyboardType(.decimalPad)
                            .multilineTextAlignment(.trailing)
                            .onChange(of: host) { value in MirrorConfig.ps4Host = value }
                    }
                }

                Section(header: Text("2. Bildqualität"), footer: Text(quality.detail)) {
                    Picker("Qualität", selection: $quality) {
                        ForEach(MirrorConfig.Quality.allCases) { q in
                            Text(q.title).tag(q)
                        }
                    }
                    .pickerStyle(.segmented)
                    .onChange(of: quality) { value in MirrorConfig.quality = value }
                }

                Section(header: Text("3. Spiegeln"),
                        footer: Text("Tippe auf den runden Knopf und dann auf „Übertragung starten“. Beenden kannst du über den roten Balken oben oder das Kontrollzentrum.")) {
                    HStack(spacing: 16) {
                        BroadcastPicker()
                            .frame(width: 64, height: 64)
                            .background(Circle().fill(Color.accentColor.opacity(0.15)))
                        VStack(alignment: .leading, spacing: 4) {
                            Text("Spiegeln starten").font(.headline)
                            Text(host.isEmpty ? "PS4 wird beim Start automatisch gesucht"
                                              : "Ziel: \(host)")
                                .font(.footnote)
                                .foregroundColor(.secondary)
                        }
                    }
                    .padding(.vertical, 6)
                }

                Section(header: Text("Tipps")) {
                    tip("wifi", "iPhone und PS4 müssen im selben Netzwerk sein. Am besten die PS4 per LAN-Kabel anschließen.")
                    tip("lock.open", "Beim ersten Start fragt iOS nach Zugriff auf das lokale Netzwerk – bitte erlauben.")
                    tip("speaker.wave.2", "Es wird nur das Bild übertragen, kein Ton.")
                    tip("rotate.right", "Querformat-Apps und Videos füllen den Fernseher am besten aus.")
                }
            }
            .navigationTitle("PS-Share")
        }
        .navigationViewStyle(.stack)
        .task {
            // Beim ersten Start automatisch suchen (löst auch die Netzwerk-Erlaubnis aus).
            if host.isEmpty { await search() }
        }
    }

    private func tip(_ icon: String, _ text: String) -> some View {
        Label(text, systemImage: icon).font(.footnote)
    }

    private func select(_ ip: String) {
        host = ip
        MirrorConfig.ps4Host = ip
    }

    @MainActor
    private func search() async {
        searching = true
        searchMessage = nil
        let result = await PS4Finder.findPS4s()
        found = result
        searching = false
        if result.isEmpty {
            searchMessage = "Keine PS4 gefunden. Läuft PS-Share auf der PS4? Sonst die IP vom Fernseher eintragen."
        } else if result.count == 1 || host.isEmpty || !result.contains(host) {
            select(result[0])
        }
    }
}
