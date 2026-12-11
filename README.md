# PS-Share – Mirror your phone screen to your PS4

PS-Share mirrors the screen of your **iPhone or Android phone** to a **(jailbroken) PS4** – on the same Wi-Fi, or through a relay server even **from a different network**.

| Part | Folder | What it does |
|---|---|---|
| **PS4 app** | `ps4/` | Homebrew `.pkg`. Receives the frames and shows them full screen. Animated interface, menu with themes and picture settings. |
| **iPhone app** | `ios/` | Captures the whole screen with ReplayKit and sends it to the PS4. |
| **Android app** | `android/` | Captures the whole screen with MediaProjection and sends it to the PS4. |
| **Relay server** | `relay/` | Optional: connects phone and PS4 across different networks using a code. |

```
Phone ──JPEG over TCP──▶ PS4 (homebrew) ──▶ TV
        (directly on Wi-Fi or through the relay server)
```

> **Requirements:** a jailbroken PS4 (e.g. GoldHEN), an iPhone with iOS 15+ or Android 8+. Only the **picture** is sent, no sound.
>
> The apps themselves are in German. Button and menu names are quoted below as they appear in the app, with the English meaning next to them.

---

## Credits

**PS-Share – made by [tec-ali](https://github.com/tec-ali)**

## 1. Download

Get the latest version from **[Releases](https://github.com/tec-ali/ps-share/releases)**:

| File | For |
|---|---|
| `PS-Share-PS4-….pkg` | PS4 with GoldHEN |
| `PS-Share-Android-….apk` | Android 8+ |
| `PS-Share-iPhone-….ipa` | iPhone with iOS 15+ (sideload) |

Every push is also built by GitHub Actions: **Actions → Build → latest green run → Artifacts** (ZIP files, unzip first).

## 2. PS4 app

1. Load GoldHEN, copy the `.pkg` to a USB stick (FAT32/exFAT) and install it via **Settings → Debug Settings → Game → Package Installer**. If an older PS-Share is installed, delete it first.
2. Start **PS-Share**. The TV shows the PS4's **IP address** and – if enabled – the **code for remote connection**.

**Menu: OPTIONS button** (also while mirroring)

| Setting (in the app) | Options |
|---|---|
| „Thema“ (theme) | Ozean (ocean), Sonnenuntergang (sunset), Wald (forest), Neon, Mitternacht (midnight), Hell (light) |
| „Bildmodus“ (picture mode) | Einpassen (fit, everything visible) · Ausfüllen (fill, no borders) · Strecken (stretch) |
| „Stream-Auflösung“ (stream resolution) | Automatisch (auto) · 540p · 720p · 1080p – sent to the phone |
| „Statistik anzeigen“ (show stats) | FPS, resolution and data rate in the top right |
| „Animationen“ (animations) | Animated background and transitions on/off |
| „Fernverbindung“ (remote connection) | On/off, relay server (on-screen keyboard), generate new code |

Controls: D-pad ↑↓ select, ←→ change, ✕ confirm, ◯ back. Settings are saved to `/data/psshare/settings.ini`.

## 3. Phone app

### iPhone
Install `PS-Share-iPhone-….ipa` with **AltStore**, **SideStore**, **Sideloadly** or **TrollStore** – or build it on a Mac with Xcode: `brew install xcodegen && cd ios && xcodegen && open PSShare.xcodeproj` (select your team for both targets).

### Android
Download `PS-Share-Android-….apk` to the phone and open it (allow “install from unknown sources”).

### Mirroring
1. Choose how to connect:
   - **„WLAN“** (Wi-Fi) – **„PS4 suchen“** (search PS4) finds the PS4 automatically.
   - **„Adresse“** (address) – type an IP or host name, optionally with port (`192.168.2.20`, `myhome.ddns.net:9988`). For other networks at home (repeater, guest Wi-Fi, second router) or with port forwarding.
   - **„Von überall“** (from anywhere) – enter the code from the TV + relay server (see below).
2. Picture settings: **„Auflösung“** (resolution: auto/540p/720p/1080p), **„Bilder pro Sekunde“** (frames per second, 15–60), **„Schärfe“** (sharpness/quality).
3. Tap **„Spiegeln starten“** (start mirroring) and allow screen recording.

The 🎨 icon sets the app **theme** (the same 6 themes as on the PS4) and turns animations on/off.

## 4. Remote connection (other Wi-Fi, mobile data)

Phone and PS4 on different networks? Then both meet on a small **relay server**. The PS4 registers there with its 6-digit code, the phone sends the same code, and the server forwards the picture. **No port has to be opened on the PS4.**

Set up the relay server once somewhere reachable from the internet (TCP port **9989**):

| Where | How |
|---|---|
| Linux server / VPS / Raspberry Pi | `python3 relay/relay.py` (Python 3.8+ only, no packages) or as a service: `relay/psshare-relay.service` |
| With Docker | `docker build -t psshare-relay relay && docker run -d -p 9989:9989 --restart=always psshare-relay` |
| At home (PC/Raspberry Pi) | as above + forward TCP 9989 to that device in your router; use a DynDNS name (e.g. `myhome.ddns.net`) |

Then:
1. **PS4:** OPTIONS → „Fernverbindung“ (remote connection) **„An“** (on) → enter the relay server under „Relay-Server“ (e.g. `myhome.ddns.net`). The code appears on the home screen and the status dot turns green.
2. **Phone:** „Von überall“ (from anywhere) → code + the same relay server → „Spiegeln starten“ (start mirroring).

Note: over the internet, picture quality depends on your upload speed – 540p/720p at 24 FPS works best. The connection is not encrypted; anyone who knows the code can send a picture to the PS4. „Neuen Code erzeugen“ (generate new code) invalidates old codes.

## Troubleshooting

- **“The data for the following application is corrupted”** – use version 2.0.1 or newer; delete the old app first, then install the new `.pkg`.
- **„Keine PS4 gefunden“ (no PS4 found)** – Is PS-Share running on the PS4? Same network (no guest Wi-Fi / client isolation)? Otherwise use „Adresse“ (address) with the IP shown on the TV.
- **Remote connection: dot stays red/yellow** – Is the relay server running? Is port 9989 reachable? Same address on PS4 and phone?
- **„Keine PS4 mit diesem Code“ (no PS4 with this code)** – code mistyped, or remote connection is off on the PS4.
- **Stuttering** – resolution 540p, 24 FPS, connect the PS4 with a LAN cable.
- **Test the PS4 without a phone** – from a PC: `pip install pillow && python3 tools/send_test.py <PS4-IP>`.

---

## For developers

```
ps4/src/main_ps4.cpp      video output, controller, network init, main loop
ps4/src/mirror_server.*   TCP server, relay client, JPEG decoder (platform independent)
ps4/src/ui.*              interface: home screen, menu, keyboard, themes
ps4/src/gfx.*             software graphics: shapes, alpha, scaling, TrueType text
ps4/src/settings.*        settings (INI)
ps4/test/main_linux.cpp   Linux build of the same code for tests, screenshots and benchmarks
ios/                      SwiftUI app + ReplayKit extension (XcodeGen)
android/                  Kotlin + Jetpack Compose, MediaProjection service
relay/relay.py            relay server (asyncio)
tools/                    test client, end-to-end tests, test-pattern sender
```

### Protocol v2 (TCP)
1. PS4 → phone: `PSMIRROR 2\n` (11 bytes), then at any time `RES <width> <height>\n` (requested resolution, `0 0` = phone decides).
2. Phone → PS4: `"PSMF"` + length (uint32 BE) + JPEG. Length 0 = keepalive. When the picture doesn't change, the phone resends the last frame every second; after 8 s of silence the PS4 disconnects.
3. Relay (port 9989): the PS4 sends `PSRELAY HOST <code>\n` → `OK`, `PING` every 20 s, `GO` when paired. The phone sends `PSRELAY JOIN <code>\n`; after that, bytes are passed through unchanged (error: `ERR NOHOST`).

### Build & test
```bash
cd ps4 && make test     # server + relay end-to-end (needs Pillow)
cd ps4 && make shots    # screenshots of all PS4 screens to build/shots/
cd ps4 && make linux && build/psshare-linux bench assets/fonts/Gontserrat-Regular.ttf   # render speed
export OO_PS4_TOOLCHAIN=/path/to/OpenOrbis/PS4Toolchain && cd ps4 && make            # .pkg
cd android && gradle assembleRelease                                                 # .apk (needs Android SDK)
```

To publish a release, bump the number in `VERSION` and push – the workflow builds everything and creates/updates the release `v<VERSION>` with the notes from `.github/release-notes.md`.

Font: Gontserrat (SIL Open Font License, `ps4/assets/fonts/OFL.txt`). JPEG/TrueType: stb (public domain).

---
Made by **tec-ali**
