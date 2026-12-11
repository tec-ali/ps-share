# PS-Share – Handy-Bildschirm auf die PS4 spiegeln

PS-Share spiegelt den Bildschirm deines **iPhones oder Android-Handys** auf eine **(gejailbreakte) PS4** – im selben WLAN oder über einen Relay-Server sogar **aus einem anderen Netz**.

| Teil | Ordner | Was es macht |
|---|---|---|
| **PS4-App** | `ps4/` | Homebrew-`.pkg`. Empfängt die Bilder und zeigt sie im Vollbild. Animierte Oberfläche, Menü mit Themen und Bild-Einstellungen. |
| **iPhone-App** | `ios/` | Nimmt per ReplayKit den ganzen Bildschirm auf und schickt ihn an die PS4. |
| **Android-App** | `android/` | Nimmt per MediaProjection den ganzen Bildschirm auf und schickt ihn an die PS4. |
| **Relay-Server** | `relay/` | Optional: verbindet Handy und PS4 über verschiedene Netze per Code. |

```
Handy ──JPEG über TCP──▶ PS4 (Homebrew) ──▶ Fernseher
        (direkt im WLAN oder über den Relay-Server)
```

> **Voraussetzungen:** PS4 mit Jailbreak (z. B. GoldHEN), iPhone mit iOS 15+ oder Android 8+. Es wird **nur das Bild** übertragen, kein Ton.

---

## Credits

**PS-Share – made by [tec-ali](https://github.com/tec-ali)**

## 1. Dateien herunterladen

GitHub Actions baut bei jedem Push alles automatisch: **Actions → Build → letzter grüner Lauf → Artifacts**

| Artifact | Inhalt |
|---|---|
| `PS-Share-PS4-pkg` | `IV0000-PSSH00001_00-PSSHAREMIRROR000.pkg` |
| `PS-Share-iPhone-ipa` | `PS-Share.ipa` (zum Sideloaden) |
| `PS-Share-Android-apk` | `PS-Share-Android.apk` (direkt installierbar) |

Die Artifacts sind ZIP-Dateien – zuerst entpacken.

## 2. PS4-App

1. GoldHEN laden, `.pkg` per USB-Stick über **Einstellungen → Debug-Einstellungen → Game → Package Installer** installieren.
2. **PS-Share** starten. Auf dem Fernseher steht die **IP-Adresse** der PS4 und – falls eingeschaltet – der **Code für die Fernverbindung**.

**Menü: OPTIONS-Taste** (auch während des Spiegelns)

| Einstellung | Möglichkeiten |
|---|---|
| Thema | Ozean, Sonnenuntergang, Wald, Neon, Mitternacht, Hell |
| Bildmodus | Einpassen (alles sichtbar) · Ausfüllen (ohne Rand) · Strecken |
| Stream-Auflösung | Automatisch · 540p · 720p · 1080p – wird ans Handy geschickt |
| Statistik anzeigen | FPS, Auflösung und Datenrate oben rechts |
| Animationen | Bewegter Hintergrund und Übergänge an/aus |
| Fernverbindung | An/Aus, Relay-Server (Bildschirmtastatur), neuen Code erzeugen |

Steuerung: Steuerkreuz ↑↓ wählen, ←→ ändern, ✕ bestätigen, ◯ zurück. Die Einstellungen werden in `/data/psshare/settings.ini` gespeichert.

## 3. Handy-App

### iPhone
`PS-Share.ipa` mit **AltStore**, **SideStore** oder **Sideloadly** installieren – oder mit Mac/Xcode: `brew install xcodegen && cd ios && xcodegen && open PSShare.xcodeproj` (bei beiden Targets dein Team wählen).

### Android
`PS-Share-Android.apk` aufs Handy laden und öffnen („Installation aus unbekannten Quellen“ erlauben).

### Spiegeln
1. Verbindungsart wählen:
   - **WLAN** – „PS4 suchen“ findet die PS4 automatisch.
   - **Adresse** – IP oder Name eintippen, optional mit Port (`192.168.2.20`, `meinhaus.ddns.net:9988`). Für andere Netze zu Hause (Repeater, Gast-WLAN, zweiter Router) oder mit Portweiterleitung.
   - **Von überall** – Code vom Fernseher + Relay-Server eintragen (siehe unten).
2. Bild einstellen: **Auflösung** (Auto/540p/720p/1080p), **Bilder pro Sekunde** (15–60), **Schärfe**.
3. **„Spiegeln starten“** tippen und die Bildschirmaufnahme erlauben.

Über das 🎨-Symbol stellst du das **Thema** der App ein (dieselben 6 Themen wie auf der PS4) und schaltest Animationen an/aus.

## 4. Fernverbindung (anderes WLAN, mobile Daten)

Handy und PS4 sind in verschiedenen Netzen? Dann treffen sich beide auf einem kleinen **Relay-Server**. Die PS4 meldet sich dort mit ihrem 6-stelligen Code an, das Handy nennt denselben Code – der Server leitet das Bild weiter. **Kein Port muss an der PS4 geöffnet werden.**

Den Relay-Server stellst du einmal irgendwo auf, wo er aus dem Internet erreichbar ist (TCP-Port **9989**):

| Wo | Wie |
|---|---|
| Linux-Server / VPS / Raspberry Pi | `python3 relay/relay.py` (nur Python 3.8+, keine Pakete) oder als Dienst: `relay/psshare-relay.service` |
| Mit Docker | `docker build -t psshare-relay relay && docker run -d -p 9989:9989 --restart=always psshare-relay` |
| Zu Hause (PC/Raspberry Pi) | wie oben + im Router Portweiterleitung TCP 9989 auf dieses Gerät; mit DynDNS-Namen (z. B. `meinhaus.ddns.net`) |

Dann:
1. **PS4:** OPTIONS → Fernverbindung **An** → Relay-Server eintragen (z. B. `meinhaus.ddns.net`). Der Code erscheint auf dem Startbildschirm, die Statusanzeige wird grün.
2. **Handy:** „Von überall“ → Code + denselben Relay-Server → Spiegeln starten.

Hinweis: Über das Internet hängt die Bildqualität von der Upload-Geschwindigkeit ab – dort am besten 540p/720p mit 24 FPS wählen. Die Verbindung ist nicht verschlüsselt; wer den Code kennt, kann ein Bild an die PS4 senden. Mit „Neuen Code erzeugen“ machst du alte Codes ungültig.

## Fehlersuche

- **„Keine PS4 gefunden“** – Läuft PS-Share auf der PS4? Selbes Netz (kein Gast-WLAN/Client-Isolation)? Sonst „Adresse“ mit der IP vom Fernseher.
- **Fernverbindung: Punkt bleibt rot/gelb** – Relay-Server läuft? Port 9989 erreichbar? Adresse auf PS4 und Handy gleich?
- **„Keine PS4 mit diesem Code“** – Code vertippt oder Fernverbindung auf der PS4 aus.
- **Ruckelt** – Auflösung 540p, 24 FPS, PS4 per LAN-Kabel.
- **PS4 ohne Handy testen** – vom PC: `pip install pillow && python3 tools/send_test.py <PS4-IP>`.

---

## Für Entwickler

```
ps4/src/main_ps4.cpp      Videoausgabe, Controller, Netzwerk-Init, Hauptschleife
ps4/src/mirror_server.*   TCP-Server, Relay-Client, JPEG-Decoder (plattformunabhängig)
ps4/src/ui.*              Oberfläche: Startbildschirm, Menü, Tastatur, Themen
ps4/src/gfx.*             Software-Grafik: Formen, Alpha, Skalierung, TrueType-Text
ps4/src/settings.*        Einstellungen (INI)
ps4/test/main_linux.cpp   Linux-Version desselben Codes für Tests und Screenshots
ios/                      SwiftUI-App + ReplayKit-Erweiterung (XcodeGen)
android/                  Kotlin + Jetpack Compose, MediaProjection-Dienst
relay/relay.py            Relay-Server (asyncio)
tools/                    Test-Client, End-to-End-Tests, Testbild-Sender
```

### Protokoll v2 (TCP)
1. PS4 → Handy: `PSMIRROR 2\n` (11 Bytes), dann jederzeit `RES <breite> <höhe>\n` (Wunsch-Auflösung, `0 0` = Handy entscheidet).
2. Handy → PS4: `"PSMF"` + Länge (uint32 BE) + JPEG. Länge 0 = Keepalive. Bei stehendem Bild schickt das Handy jede Sekunde das letzte Bild erneut; nach 8 s Stille trennt die PS4.
3. Relay (Port 9989): PS4 sendet `PSRELAY HOST <code>\n` → `OK`, `PING` alle 20 s, `GO` bei Kopplung. Handy sendet `PSRELAY JOIN <code>\n`; danach werden die Bytes unverändert durchgereicht (Fehler: `ERR NOHOST`).

### Bauen & testen
```bash
cd ps4 && make test     # Server + Relay End-to-End (braucht Pillow)
cd ps4 && make shots    # Screenshots aller PS4-Bildschirme nach build/shots/
export OO_PS4_TOOLCHAIN=/pfad/zu/OpenOrbis/PS4Toolchain && cd ps4 && make   # .pkg
cd android && gradle assembleRelease                                        # .apk (Android SDK nötig)
```

Schrift: Gontserrat (SIL Open Font License, `ps4/assets/fonts/OFL.txt`). JPEG/TrueType: stb (Public Domain).

---
Made by **tec-ali**
