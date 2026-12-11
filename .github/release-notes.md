## PS-Share – Mirror your phone screen to your PS4
**Made by tec-ali**

### Downloads
| File | For |
|---|---|
| `PS-Share-PS4-….pkg` | PS4 with GoldHEN – install via the Package Installer |
| `PS-Share-Android-….apk` | Android 8+ – install directly |
| `PS-Share-iPhone-….ipa` | iPhone with iOS 15+ – install with AltStore, SideStore, Sideloadly or TrollStore |

### New in 2.0.3
- Credits: **Made by tec-ali** in the PS4 app (home screen and menu), the iPhone app and the Android app.
- README and release notes are now in English (the apps stay in German).

### New in 2.0.2
- **PS4:** Much smoother menu and animations. Drawing now happens in normal RAM instead of directly in video memory (which is very slow for the CPU to read), the background is computed far more efficiently, and a still image sits behind the menu.
- **PS4:** The menu highlight now always moves at the same speed, and no button press gets lost.

### New in 2.0.1
- **PS4:** Fixed “The data for the following application is corrupted” on launch. The package was missing the system modules `libc.prx` and `libSceFios2.prx`. Please delete the old PS-Share first, then install the new .pkg.

### New in 2.0.0
- **PS4:** new animated design, menu on the OPTIONS button with 6 themes, picture mode (fit/fill/stretch), stream resolution (auto/540p/720p/1080p), stats overlay
- **iPhone:** new design with themes and animations, settings for resolution, frames per second and quality
- **Android app** (new) with the same features
- **Remote connection:** connect from a different Wi-Fi or mobile data – with a code through your own relay server (`relay/relay.py`)

### Quick start
1. Start PS-Share on the PS4 – the IP address and code are shown on the TV.
2. Open the app on your phone, „WLAN“ (Wi-Fi) → „PS4 suchen“ (search PS4), or „Adresse“ (address) / „Von überall“ (from anywhere).
3. Tap „Spiegeln starten“ (start mirroring).

Full guide and relay server setup: see the README.

Note: only the picture is sent, no sound. The apps are in German.
