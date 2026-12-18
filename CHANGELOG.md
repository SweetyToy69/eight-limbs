# Changelog

Each version's APKs are on the repository's **Releases** page.

## 1.3 (2026-12-18)

WebView version (`EightLimbs-WebView-v1.3.apk`), plus the Unity code.

- **Rock music everywhere:** the web game, the WebView app and the Unity version now play the same rock track as the Unreal game. It replaces their old pi-and-drum music. In the web game the track is rendered once, the first time a fight starts, and keeps its place when you pause.
- The music speeds up slightly each round, as in Unreal.
- The WebView app and Unity version also get the Lead Kick / Rear Kick buttons from 1.1.
- The WebView app's version is 1.3 (version code 13).
- No Unity APK in this release: it couldn't be built without a Unity license on the build machine. The code is updated and compiles, and the Unity build settings say version 1.3 (version code 13).
- The Unreal version is unchanged; use `EightLimbs-Unreal-v1.2-arm64.apk`.

## 1.2 (2026-12-18)

Unreal version (`EightLimbs-Unreal-v1.2-arm64.apk`).

- **Rock music:** a new original rock track plays during fights. It's a 150 BPM loop with a palm-muted guitar riff, an open-chord chorus with a lead melody, bass and drums, made by the asset script like the other sounds. It replaces the Thai-style pi-and-drum music.
- The music speeds up slightly each round. The old music rose much more, which would have pushed the guitars out of tune.
- The app's version is now 1.2 (version code 3), so it installs over 1.0 and 1.1.

## 1.1 (2026-12-18)

Unreal version (`EightLimbs-Unreal-v1.1-arm64.apk`). The kick and button changes are also in the Unity and web code, but those APKs were not rebuilt.

- **Two kicks:** **Lead Kick** (fast, front leg) and **Rear Kick** (slow, heavy roundhouse with the back leg), replacing the single kick. Keys: H lead, K rear. The CPU uses both.
- **Human head:** the mannequin head is replaced by a sculpted human head. It has a jaw and chin, cheekbones, a nose, lips, smile lines, eye sockets with lids, and eyes with iris and pupil.
- **Skin:** varied skin tone, stubble, eyebrows, lips, a lash line and pores.
- The Android SDK, NDK and Java locations are no longer stored in the project. Set them in the editor or through environment variables (see the README).
- `android-webview/sync-game.ps1` now copies the web game from this repository by default.
- The app still reported version 1.0 inside Android.

## 1.0 (2026-12-17)

First release: Unreal, Unity and WebView APKs.

- Three-round Muay Thai fight against a CPU opponent, with three difficulty levels.
- Jab and cross, kick, teep, knee, elbow and block, on a touch joystick and buttons.
- Unreal version: Epic's Manny body with walk and knockout animations, plus procedural strike poses. Gloves, mongkhon headband, prajioud armbands, shorts and ankle wraps.
- Crowd, sound and hit effects.
