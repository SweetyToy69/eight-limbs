<p align="center"><img src="logo/logo-dark.png" alt="Eight Limbs: Muay Thai" width="640"></p>

# Eight Limbs: 3D Muay Thai for Android

A Muay Thai fighting game: three rounds against a CPU opponent with jab, cross, kick, teep, knee, elbow and block, on a touch joystick and buttons. It was built four times, each version more realistic than the last.

| Folder | Version | Open with |
|---|---|---|
| [`unreal/`](unreal) | **Main version.** Unreal Engine 5.9, with sculpted fighter models (made with Meshy) driven by Epic's Manny skeleton, real walk and knockout animations, and procedural poses for punch, elbow, block and the other strikes. | Double-click `unreal/EightLimbs.uproject` (needs UE 5.9 with Android support) |
| [`unity/`](unity) | Unity 6 port; the fighters are built from code. | Unity Hub → Add → `unity/` |
| [`web/`](web) | The original Three.js browser game, in a single file. | Open `web/index.html` in a browser |
| [`android-webview/`](android-webview) | Android app that wraps the web game. | Android Studio → Open → `android-webview/` |
| [`logo/`](logo) | The game's logo: `icon.svg` is the source; the PNGs are rendered from it. | Any image viewer |

Ready-to-install APKs are attached to this repository's **Releases** rather than stored in the code. What changed in each version is in [CHANGELOG.md](CHANGELOG.md).

## Building the Unreal APK

Everything is in C++ (`unreal/Source/EightLimbs`); there are no Blueprints.

1. Build the editor module once, or open the project and let Unreal compile it.
2. `unreal/Scripts/setup_assets.py` regenerates the materials (`/Game/EL`), sounds (`/Game/Audio`), the fighter models (`/Game/Fighter`, from `unreal/Art`) and the arena map. Run it only if those are missing:
   `UnrealEditor-Cmd.exe unreal/EightLimbs.uproject -run=pythonscript -script=unreal/Scripts/setup_assets.py -AllowCommandletRendering`
3. Package with `RunUAT BuildCookRun -platform=Android -cookflavor=ETC2 -clientconfig=Shipping -build -cook -stage -pak -package -archive`. It needs Android SDK platform 36, NDK r27c and JDK 17. Set their locations in the editor (Project Settings → Platforms → Android SDK) or with the `ANDROID_HOME`, `NDKROOT` and `JAVA_HOME` environment variables; they are not stored in the repo.

Notes:

- `Config/DefaultDeviceProfiles.ini` turns off `r.Vulkan.UseChunkedPSOCache`. With it on, UE 5.9 crashes at startup on Android.
- `-game -autotest=<folder>` runs a scripted fight on Windows and saves a screenshot of every move.

## Licences

- The Manny mannequin, its materials and its animations (`unreal/Content/Characters`) are Epic Games content under the Unreal Engine EULA. Keep this repository private.
- The fonts are Anton and Barlow, under the SIL Open Font License (see `OFL-*.txt`).
