# Changelog

Each version's APKs are on the repository's **Releases** page.

## 1.5 (2026-12-19)

Unreal version (`EightLimbs-Unreal-v1.5-arm64.apk`). The web, WebView and Unity versions keep their fighters.

- **New player fighter:** a sculpted 3D model made with Meshy from the four-view reference picture: spiky hair, a rope mongkhon headband and prajioud armbands, hand wraps, ankle wraps and navy shorts with Thai lettering. It is `unreal/Art/Warrior.fbx`, imported as `/Game/Fighter/SKM_Warrior`.
- **New rival:** one sculpted opponent for all three levels (Lek, Kraisorn and Iron Shin Phet keep their names and fighting styles): a shaved head, a beard and a scar, a blue rope headband and armbands, black hand wraps, white ankle wraps and blue shorts with gold มวยไทย lettering. Meshy made the model from a generated picture. It came without a skeleton, so `unreal/Art/tools/rig_rival.py` fits the mannequin's bones to it and weights the mesh; its output is `unreal/Art/Rival.glb`.
- **How the models move:** both models follow the mannequin's animation bone by bone each frame. Each bone's rotation is turned to match the model's own rest pose, so the guard, strikes, blocks and knockouts work as before.
- **Thai language:** an **English | ไทย** setting on the home screen, next to Sound and How to fight. It changes every text in the game: menus, help, fight buttons, banners, results and the opponents' names. The choice is saved. Thai letters use Noto Sans Thai (`Content/Fonts`, SIL Open Font License), and long Thai lines wrap between letters. The translations are in `unreal/Scripts/thai_table.py`, which writes `Source/EightLimbs/ELText.cpp`.
- The How to fight panel now stays on screen on 16:9 screens, and its last line no longer spills below it.
- `Scripts/setup_assets.py` imports both models (`make_warrior`, `make_rival`).
- Version 1.5 (version code 15) for the Unreal app. It installs over every earlier version.

## 1.4 (2026-12-18)

Unreal (`EightLimbs-Unreal-v1.4-arm64.apk`) and WebView (`EightLimbs-WebView-v1.4.apk`) versions.

- **New logo:** a gold figure "8" whose top loop is a braided mongkhon (the Muay Thai headband) with its tail, on a deep red badge. An "EIGHT LIMBS" wordmark sits beside it, with "MUAY THAI" in English and Thai underneath. The source is `logo/icon.svg`; the PNGs in `logo/` are rendered from it.
- **App icons:** both Android apps use the new logo.
  - Unreal: round icons at every screen density, in `unreal/Build/Android/res`.
  - WebView: an adaptive icon, plus a one-colour version for Android's themed icons.
  - Unity: the build settings use it too (`Assets/Art/Icon.png`). No Unity APK was built.
- **Menus:** the logo appears beside the title in the Unreal and web menus, and is the web game's browser tab icon.
- The README shows the logo.
- Version 1.4 (version code 14) for the Unreal and WebView apps, and in the Unity build settings. It installs over every earlier version.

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
