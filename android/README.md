# Android build

What's done and what's next is in [PLAN.md](PLAN.md). The app is SDL's `SDLActivity` hosting the game,
built by Android Studio from the repo-root `CMakeLists.txt` as `libmain.so`, the same way as
the owner's BattleTanx and PaxDino ports. Like the Windows and Linux releases, the APK carries
the compiled game code but no ROM: the build fails if a file in it is named or headed like an
N64 ROM.

## One-time setup

1. **Build the desktop version first, with the ROM in place** ([BUILDING.md](../BUILDING.md)).
   The Android build reuses two things from it:
   - the files generated from the ROM: `RecompiledFuncs/`, `RecompiledPatches/` and
     `rsp/aspMain.cpp`, in the checkout itself;
   - `file_to_c(.exe)`, a build tool that ends up in the desktop build folder (`build/`).

   If the Android build is in a separate checkout or worktree, copy `RecompiledFuncs/`,
   `RecompiledPatches/` and `rsp/` into it, and run `git submodule update --init --recursive`
   there.

2. **Android Studio, SDK Manager, SDK Tools** (tick "Show Package Details"):
   NDK **28.2.13676358** and CMake **3.31.6**. Gradle tries to install these itself when
   missing, but the SDK Manager is the reliable way.

3. **`android/local.properties`** (Android Studio creates it with `sdk.dir`; it isn't
   committed). Add the desktop build folder, with forward slashes:

       bz.hostToolsDir=C:/dev/bzrecomp/build/windows-release

   That's the folder of the `windows-release` preset; without a preset it's `build`.

## Build and run

Open the `android/` folder in Android Studio, let the Gradle sync finish, pick the device
(USB debugging on), press **Run**. The debug build compiles the game optimised (with debug
info), so the first build takes a while.

From a terminal instead (it needs Java 17 or newer; Android Studio's own is in
`C:\Program Files\Android\Android Studio\jbr`, set `JAVA_HOME` to it): `gradlew assembleDebug` in `android/` (the APK lands in
`app/build/outputs/apk/debug/`). `gradlew assembleRelease` makes a release APK, signed when
`android/keystore.properties` exists (see `keystore.properties.example`).

Requirements: Android 9 or newer (API 28), 64-bit ARM, Vulkan with descriptor indexing (RT64's game
shaders declare texture arrays of 8192). Older Mali GPUs such as the Mali-G52 lack it: the game then
says so once instead of showing a silent black screen.

GPU fixes from the owner's other ports are in the plume patches (`lib-patches/rt64/src/contrib/plume/`):
shaders without non-uniform indexing for Mali GPUs (0010), and skipping pipelines a driver failed to
make, which crashed the Galaxy S24 Ultra's Adreno driver at start (0008, 0009).

On first launch the app asks for the ROM (system file picker; .z64, .v64 or .n64). It's
validated like on desktop and copied into the app's private storage, which is excluded
from backups and device transfers. **Change ROM** on the launcher picks another one.

## Controls

A gamepad works as on PC (Settings > Controls). Without one, on-screen controls show while
the game runs, laid out like the gamepad defaults:

- **Left stick**: move and strafe (the C buttons).
- **Right stick**: aim and turn (the N64 stick). Up/down is inverted by default, as on a
  gamepad; Settings > Touch Controls > Aim changes it.
- **Z** above the right stick fires; **A** and **B** sit between the sticks; **L** and **R**
  in the top corners; **MENU** (the settings menu, as Back does) and **START** at the top.

They hide while a gamepad is in use; touching the screen brings them back. Settings > Touch
Controls also has their size and opacity.

## Logs

The game's output goes to logcat (tag `BZ`) and to `log.txt` in the app's storage. After a
crash the app offers to share the log at its next start; long-pressing the app icon gives
**Share log** at any time.

## Layout

- `app/src/main/java/org/libsdl/app/`: SDL's Java sources from SDL 2.32.10 (zlib license,
  `licenses/SDL2.txt`), with one addition: `SDLControllerManager.releaseAllAxes`. Must match the SDL version in `cmake/Android.cmake`.
- `app/src/main/java/io/github/wootbeer/bzrecomp/`: `RomPickerActivity` (the entry point),
  `BattlezoneActivity` (hosts the game), `TouchControlsView` (draws the touch controls), and
  the log sharing.
- `src/android/` (repo root): the native side: startup and logging, the ROM import and Change
  ROM, the file picker behind nfd, and the touch controls on the owner's descore touch module.
- `cmake/Android.cmake`, `cmake/CrossCompile.cmake`: the Android side of the native build.
- `lib-patches/`: the Android changes to RT64, plume, RecompFrontend and N64Recomp, from the
  owner's other ports.
- `tools/make_android_icons.py`: the launcher icon, drawn from `icons/app.png`.

## Vulkan validation (testing aid)

To have Khronos' Vulkan validation layer check what RT64 sends the GPU driver, add
`bz.vulkanValidation=true` to `android/local.properties` and press Run. The debug APK then
carries the layer (about 22 MB, downloaded once and checked against a fixed SHA-256). Then turn on
Android's GPU debug layers for the app (phone plugged in, `adb` from the SDK's `platform-tools`):

    adb shell settings put global enable_gpu_debug_layers 1
    adb shell settings put global gpu_debug_app io.github.wootbeer.bzrecomp
    adb shell settings put global gpu_debug_layers VK_LAYER_KHRONOS_validation

Restart the game; the layer's reports go to logcat (search for `Validation`). It slows the game
down. To turn it off again:

    adb shell settings delete global enable_gpu_debug_layers
    adb shell settings delete global gpu_debug_app
    adb shell settings delete global gpu_debug_layers

and remove the line from `local.properties`.
