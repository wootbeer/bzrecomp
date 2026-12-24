#pragma once

#include <cstdint>
#include <string>

#if defined(__ANDROID__)
namespace recomp::config { class Config; }

namespace bz::android {
    // Called first thing in main(): sends stdout/stderr to logcat (tag "BZ") and log.txt,
    // keeps the window landscape, and makes the app's private storage folder the working
    // directory, which is where the activity has copied assets/ and where relative paths such
    // as crash_log.txt land (src/android/android_startup.cpp).
    void startup();

    // If the launcher (RomPickerActivity) left a picked file, validates it as the ROM for
    // game_id and stores it where the game loads it from (recomp::select_rom), then deletes the
    // picked copy. Says what's wrong in a message box if it isn't the right ROM. Call after the
    // config path and games are registered, before recomp::start().
    void import_picked_rom(const std::u8string& game_id);

    // Returns at once while the app is in front; in the background, once it's back. Called where the
    // game reads the first controller, so the whole game waits.
    void wait_while_in_background();

    // The on-screen touch controls (src/android/touch_controls.cpp): ORs in the buttons they hold,
    // and replaces the stick while the aim stick is off centre.
    void add_touch_input(uint16_t* buttons, float* x, float* y);

    // Fills the Touch Controls tab: the on-screen controls' size, opacity and aim direction. Call on
    // the tab's Config before recompui::config::finalize().
    void add_touch_options(recomp::config::Config& touch);

    // Builds the launcher menu: recompui's default one plus Change ROM
    // (src/android/android_launcher.cpp). Call before recomp::start().
    void register_launcher();

    // The game quit (not crashed): removes the marker LogFiles.java reads at the next start as a
    // crash. Call once recomp::start() returns; the process ends straight after, often before
    // startup()'s own watch for the quit has looked.
    void quitting();
}
#endif
