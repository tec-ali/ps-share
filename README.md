# PS-Share – iPhone-Bildschirm auf die PS4 spiegeln

PS-Share besteht aus zwei Apps:

| Teil | Was es macht |
|---|---|
| **PS4-App** (`ps4/`, Homebrew-`.pkg`) | Startet einen kleinen Server (Port 9988), empfängt die Bilder und zeigt sie im Vollbild auf dem Fernseher an. |
| **iPhone-App** (`ios/`) | Nimmt mit ReplayKit den kompletten iPhone-Bildschirm auf (auch andere Apps), verkleinert ihn, komprimiert ihn als JPEG und schickt ihn per WLAN an die PS4. |

```
iPhone (ReplayKit) ──JPEG über TCP/WLAN──▶ PS4 (Homebrew) ──▶ Fernseher
```

> **Voraussetzungen:** Eine **gejailbreakte PS4** (z. B. GoldHEN), um die Homebrew-`.pkg` zu installieren, und ein iPhone mit iOS 15 oder neuer. Es wird **nur das Bild** übertragen, kein Ton.

---

## 1. Fertige Dateien herunterladen

Bei jedem Push baut GitHub Actions automatisch beide Apps:

1. Im Repository auf **Actions → Build → letzter Lauf** gehen.
2. Unten unter *Artifacts* herunterladen:
   - `PS-Share-PS4-pkg` → enthält `IV0000-PSSH00001_00-PSSHAREMIRROR000.pkg`
   - `PS-Share-iPhone-ipa` → enthält `PS-Share.ipa`

## 2. PS4-App installieren

1. PS4 jailbreaken (GoldHEN laden).
2. Die `.pkg` auf einen USB-Stick (FAT32/exFAT) kopieren, Stick an die PS4 → **Einstellungen → Debug-Einstellungen → Game → Package Installer** → PS-Share installieren.
   (Alternativ per *Remote Package Installer* / FTP.)
3. **PS-Share** auf der PS4 starten. Auf dem Fernseher erscheint die Adresse der PS4, z. B. `192.168.0.42:9988`.

## 3. iPhone-App installieren

**Variante A – ohne Mac (Sideloading):**
`PS-Share.ipa` mit **AltStore**, **SideStore** oder **Sideloadly** und deiner Apple-ID installieren.
Die App-Erweiterung (für die Bildschirmaufnahme) ist in der `.ipa` enthalten.

**Variante B – mit Mac und Xcode:**
```bash
brew install xcodegen
cd ios && xcodegen
open PSShare.xcodeproj
```
Bei beiden Targets (*PSShare* und *PSShareBroadcast*) unter *Signing & Capabilities* dein Team wählen.
Falls Xcode meckert, dass die Bundle-ID oder App Group schon vergeben ist: `com.psshare.mirror` und `group.com.psshare.mirror` in `ios/project.yml` und `ios/Shared/MirrorConfig.swift` durch eigene Namen ersetzen. Dann auf dem iPhone starten.

## 4. Spiegeln

1. iPhone und PS4 ins **selbe Netzwerk** (PS4 am besten per LAN-Kabel).
2. PS-Share auf der PS4 öffnen.
3. PS-Share auf dem iPhone öffnen → **„PS4 im WLAN suchen“** (oder die IP vom Fernseher eintippen). Die Frage nach Zugriff auf das lokale Netzwerk **erlauben**.
4. Qualität wählen und auf den runden Knopf → **„Übertragung starten“** tippen.
5. Fertig – alles, was du auf dem iPhone machst, erscheint auf dem Fernseher.
   Beenden: roter Balken/Statusleiste oben auf dem iPhone oder Kontrollzentrum.

Tipp: Das Spiegeln lässt sich auch direkt im **Kontrollzentrum** starten: *Bildschirmaufnahme* lange drücken → **PS-Share** → *Übertragung starten*. Ist keine IP gespeichert, sucht die Erweiterung die PS4 selbst.

| Qualität | Auflösung | Hinweis |
|---|---|---|
| Schnell | 960×540, 30 fps | geringste Verzögerung |
| Ausgewogen | 1280×720, 30 fps | empfohlen |
| Scharf | 1920×1080, 24 fps | braucht gutes WLAN |

## Fehlersuche

- **„Keine PS4 gefunden“** – Läuft PS-Share auf der PS4? Stehen beide im selben Netz (kein Gast-WLAN, keine „Client-Isolation“ im Router)? Notfalls die IP vom Fernseher manuell eintragen.
- **Ruckelt / hängt hinterher** – Qualität „Schnell“ wählen, PS4 per Kabel verbinden, iPhone näher an den Router.
- **Bild ohne Ton** – So gewollt: ReplayKit-Ton wird nicht übertragen.
- **PS4-App ohne iPhone testen** – vom PC: `pip install pillow && python3 tools/send_test.py <PS4-IP>` zeigt ein bewegtes Testbild.

---

## Für Entwickler

### Aufbau

```
ps4/
  src/main_ps4.cpp        Videoausgabe (sceVideoOut), IP-Anzeige, Hauptschleife
  src/mirror_server.*     TCP-Server + JPEG-Decoder-Thread (plattformunabhängig)
  src/renderer.*          bilineares Skalieren (4 Threads), Statusbildschirm, 8x8-Schrift
  test/main_linux.cpp     Linux-Version desselben Codes für automatische Tests
  third_party/            stb_image (JPEG), font8x8 – beide Public Domain
ios/
  App/                    SwiftUI-App: PS4 suchen, Qualität, Start-Knopf
  Broadcast/              ReplayKit-Erweiterung: Aufnahme → JPEG → TCP
  Shared/                 Einstellungen (App Group) und PS4-Suche
tools/
  test_end_to_end.py      automatischer Test (läuft in CI)
  send_test.py            Testbild vom PC an die PS4 senden
```

### Protokoll (TCP-Port 9988)

1. PS4 → iPhone direkt nach dem Verbinden: `PSMIRROR 1\n` (dient auch zur Suche im Netz).
2. iPhone → PS4, beliebig oft: `"PSMF"` + Länge (uint32, Big Endian) + JPEG-Daten. Länge 0 = Keepalive.
3. Kommen 8 s lang keine Daten, trennt die PS4. Das iPhone sendet bei stehendem Bild jede Sekunde das letzte Bild erneut.
4. Ein neues Gerät übernimmt die Anzeige, sobald es sein erstes Paket schickt; reine Such-Verbindungen stören nicht.

Die PS4 zeigt immer das **neueste** Bild an und verwirft ältere, das iPhone schickt erst dann ein neues Bild, wenn das vorige vom Netz übernommen wurde – so bleibt die Verzögerung klein.

### Selbst bauen

```bash
# Tests (Linux/macOS, braucht Pillow)
cd ps4 && make test

# PS4-Paket (braucht die OpenOrbis PS4 Toolchain, clang und ld.lld)
export OO_PS4_TOOLCHAIN=/pfad/zu/OpenOrbis/PS4Toolchain
cd ps4 && make
```
