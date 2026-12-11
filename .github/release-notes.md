## PS-Share – Handy-Bildschirm auf die PS4 spiegeln
**Made by tec-ali**

### Downloads
| Datei | Für |
|---|---|
| `PS-Share-PS4-….pkg` | PS4 mit GoldHEN – über den Package Installer installieren |
| `PS-Share-Android-….apk` | Android 8+ – direkt installieren |
| `PS-Share-iPhone-….ipa` | iPhone mit iOS 15+ – mit AltStore, SideStore oder Sideloadly installieren |

### Neu in 2.0.3
- Credits: **Made by tec-ali** in der PS4-App (Startbildschirm und Menü), der iPhone-App und der Android-App.

### Neu in 2.0.2
- **PS4:** Menü und Animationen deutlich flüssiger. Gezeichnet wird jetzt im normalen Arbeitsspeicher statt direkt im (für die CPU sehr langsamen) Grafikspeicher, der Hintergrund wird viel sparsamer berechnet, und hinter dem Menü steht ein Standbild.
- **PS4:** Die Menü-Markierung bewegt sich jetzt immer gleich schnell, und kein Tastendruck geht mehr verloren.

### Neu in 2.0.1
- **PS4:** Behoben: „The data for the following application is corrupted“ beim Starten. Im Paket fehlten die Systemmodule `libc.prx` und `libSceFios2.prx`. Bitte die alte PS-Share-Version zuerst löschen und dann die neue .pkg installieren.

### Neu in 2.0.0
- **PS4:** neues animiertes Design, Menü über die OPTIONS-Taste mit 6 Themen, Bildmodus (Einpassen/Ausfüllen/Strecken), Stream-Auflösung (Auto/540p/720p/1080p), Statistik-Anzeige
- **iPhone:** neues Design mit Themen und Animationen, Einstellungen für Auflösung, Bilder pro Sekunde und Schärfe
- **Android-App** (neu) mit denselben Funktionen
- **Fernverbindung:** Verbinden auch aus einem anderen WLAN oder mit mobilen Daten – per Code über einen eigenen Relay-Server (`relay/relay.py`)

### Kurzanleitung
1. PS-Share auf der PS4 starten – IP-Adresse und Code stehen auf dem Fernseher.
2. App auf dem Handy öffnen, „WLAN“ → „PS4 suchen“ (oder „Adresse“ / „Von überall“).
3. „Spiegeln starten“ tippen.

Ausführliche Anleitung und Einrichtung des Relay-Servers: siehe README.

Hinweis: Es wird nur das Bild übertragen, kein Ton.
