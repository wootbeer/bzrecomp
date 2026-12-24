# Android port: plan

Started 2026-12-22, following the owner's BattleTanx (btgarecomp) and PaxDino Android ports,
so the decisions below were already made there.

## Decisions

- **Ship the compiled game code in the APK**, like the Windows and Linux releases. The player
  supplies their own ROM through a picker; the APK has no ROM or ROM data, and the build checks
  that (`CheckApkHasNoRom` in `app/build.gradle.kts`).
- **Official submodules, our changes as patches** in `lib-patches/`, applied at configure time
  by `cmake/ApplyLibPatches.cmake`. The Android patches are the ones from the other ports.
- **App shell**: SDL2's `SDLActivity` hosting `libmain.so`, with the owner's descore touch
  module for the on-screen controls, drawn by a Java overlay (`TouchControlsView`).
- **Toolchain**: AGP 9.3.2, Gradle 9.5.0, NDK 28.2.13676358, CMake 3.31.6, compileSdk and
  targetSdk 35, minSdk 28, arm64-v8a only, `c++_shared`.
- **Version**: the APK's versionName matches the PC release it goes with.

## Status

1. Done: patches (RT64, plume, RecompFrontend, N64Recomp), cross-compiling CMake
   (`cmake/CrossCompile.cmake`, `cmake/Android.cmake`), `libmain.so` with the game, the app
   (ROM picker, game activity, logs), twin-stick touch controls with a Touch Controls tab.
2. Done: runs on the owner's device (reported working 2026-12-24; device and details not
   recorded). Before 0.1.4, from PaxDino and not yet tried on a device: the game waits while the
   app is in the background, sticks are let go on focus loss, the controller list, Java crashes
   and Android's own exit reasons in the shared log.
3. Later, as in PaxDino: custom GPU drivers (Turnip through libadrenotools: RecompFrontend
   option buttons, `GpuDriverInstaller`), Android performance hints and the frame rate in the
   log, a loading screen.

## Testing notes

- First run: the ROM prompt, then the launcher. Change ROM with a wrong file says so and keeps
  the stored ROM.
- In a battle: both sticks at once, Z while aiming, MENU opens the settings, Back too.
- Leave the app and come back (home, then the app again; screen off and on): the picture
  must come back.
- A crash: the next start offers to share the log.
