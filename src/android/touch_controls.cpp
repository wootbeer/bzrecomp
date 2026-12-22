// On-screen touch controls (Android), on top of descore's touch module (src/android/descore/touch),
// as in the owner's BattleTanx port, laid out for Battlezone's controls: twin sticks, like the
// gamepad defaults in src/main/main.cpp (set_default_controller_mapping).
//
//   - Left stick: moving and strafing, the C buttons (8 directions).
//   - Right stick: aiming and turning, the N64 stick. Up/down inverted by default, as on a gamepad
//     (the Touch Controls tab's Aim option).
//   - Z (fire) above the right stick, A and B between the sticks, L and R in the top corners, MENU
//     (the settings menu, Java sends Escape) and START at the top centre.
//
// Java (TouchControlsView) runs everything here on the UI thread: it forwards touches and the screen
// size, and draws the controls from descore_touch_get_shapes(). Their settings come from the Touch
// Controls tab (add_touch_options) and the game thread reads the buttons and stick
// (add_touch_input), both through atomics.
#include <jni.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

extern "C" {
#include "descore/touch/descore_touch.h"
}

#include "bz_android.h"
#include "librecomp/config.hpp"
#include "recompinput/input_state.h"
#include "ultramodern/ultramodern.hpp"

namespace {
    // Buttons, in descore's button order; a held button sends its own index as its one key.
    enum Button {
        BUTTON_A,
        BUTTON_B,
        BUTTON_Z,
        BUTTON_L,
        BUTTON_R,
        BUTTON_START,
        BUTTON_MENU, // a tap button: opens the settings menu (Java sends Escape)
        BUTTON_COUNT
    };

    // libultra's controller button bits, for the buttons up to BUTTON_START.
    constexpr uint16_t kN64Bits[] = {
        0x8000, // A_BUTTON
        0x4000, // B_BUTTON
        0x2000, // Z_TRIG
        0x0020, // L_TRIG
        0x0010, // R_TRIG
        0x1000, // START_BUTTON
    };
    constexpr uint16_t kCUp = 0x0008, kCDown = 0x0004, kCLeft = 0x0002, kCRight = 0x0001;

    const char* const kLabels[BUTTON_COUNT] = {
        "A", "B", "Z", "L", "R", "START", "MENU",
    };

    constexpr int kMoveStick = 0;
    constexpr int kAimStick = 1;

    std::atomic<uint32_t> held_buttons{ 0 };
    std::atomic<uint32_t> move_buttons{ 0 }; // C buttons from the left stick
    std::atomic<float> stick_x{ 0.0f };
    std::atomic<float> stick_y{ 0.0f };

    // Settings, from the Touch Controls tab; laid out again by Java when they change.
    std::atomic<double> setting_size{ 100.0 };
    std::atomic<double> setting_opacity{ 30.0 };
    std::atomic<bool> setting_invert_aim{ true };
    std::atomic<bool> settings_changed{ false };

    bool menu_tapped = false;

    // The descore Size step nearest to a size in percent.
    int scale_step_for(double percent) {
        int best = DESCORE_TOUCH_SCALE_DEFAULT_STEP;
        for (int i = 0; i < DESCORE_TOUCH_SCALE_NUM_STEPS; i++) {
            if (std::abs(kDescoreTouchScaleValues[i] * 100.0 - percent) <
                std::abs(kDescoreTouchScaleValues[best] * 100.0 - percent)) {
                best = i;
            }
        }
        return best;
    }

    void on_key(unsigned char key, int down) {
        if (key >= BUTTON_MENU) {
            return;
        }
        if (down) {
            held_buttons.fetch_or(kN64Bits[key]);
        }
        else {
            held_buttons.fetch_and(~(uint32_t)kN64Bits[key]);
        }
    }

    void on_tap(int button) {
        if (button == BUTTON_MENU) {
            menu_tapped = true;
        }
    }

    // descore's y grows downwards.
    void on_stick(int index, float x, float y) {
        if (index == kMoveStick) {
            const unsigned dirs = descore_touch_dpad_dirs(x, y);
            uint32_t bits = 0;
            if (dirs & DESCORE_DPAD_UP)    bits |= kCUp;
            if (dirs & DESCORE_DPAD_DOWN)  bits |= kCDown;
            if (dirs & DESCORE_DPAD_LEFT)  bits |= kCLeft;
            if (dirs & DESCORE_DPAD_RIGHT) bits |= kCRight;
            move_buttons.store(bits);
        }
        else {
            // The N64's y grows upwards; inverted aim (the default) takes a drag down as up.
            stick_x.store(x);
            stick_y.store(setting_invert_aim.load() ? y : -y);
        }
    }

    void set_button(Button button, float x, float y, float w, float h) {
        const unsigned char key = (unsigned char)button;
        if (button == BUTTON_MENU) {
            descore_touch_set_button(button, x, y, w, h, nullptr, 0, false);
        }
        else {
            descore_touch_set_button(button, x, y, w, h, &key, 1, false);
        }
    }

    void layout(int width, int height) {
        const float w = (float)width;
        const float h = (float)height;
        const float scale = descore_touch_scale_value(descore_touch_scale_step());
        const float c = std::min(std::max(h * 0.12f * scale, descore_touch_min_cell_px()), h * 0.18f);
        const float m = h * 0.04f;
        const float gap = c * 0.12f;

        descore_touch_set_screen_size(width, height);

        // The sticks in the bottom corners.
        const float r = c * 1.25f;
        const float stick_cy = h - m - r * 1.15f;
        const float move_cx = m + r * 1.15f;
        const float aim_cx = w - m - r * 1.15f;
        descore_touch_set_stick(kMoveStick, move_cx, stick_cy, r, on_stick);
        descore_touch_set_stick(kAimStick, aim_cx, stick_cy, r, on_stick);
        descore_touch_set_stick_style(kMoveStick, DESCORE_TOUCH_STICK_ANALOG);
        descore_touch_set_stick_style(kAimStick, DESCORE_TOUCH_STICK_ANALOG);

        // Z (fire) above the aim stick, clear of where a touch grabs it (1.3 radii).
        const float z_w = c * 1.4f;
        const float z_y = std::max(stick_cy - r * 1.3f - gap - c, m + c * 0.7f + gap);
        set_button(BUTTON_Z, aim_cx - z_w * 0.5f, z_y, z_w, c);

        // A next to the aim stick, B beside it, both clear of its grab circle.
        const float a_x = aim_cx - r * 1.3f - gap - c;
        set_button(BUTTON_A, a_x, h - m - c, c, c);
        set_button(BUTTON_B, a_x - gap - c, h - m - c, c, c);

        set_button(BUTTON_L, m, m, c * 1.6f, c * 0.7f);
        set_button(BUTTON_R, w - m - c * 1.6f, m, c * 1.6f, c * 0.7f);

        set_button(BUTTON_MENU, w * 0.5f - c * 1.4f - gap * 0.5f, m, c * 1.4f, c * 0.6f);
        set_button(BUTTON_START, w * 0.5f + gap * 0.5f, m, c * 1.4f, c * 0.6f);
    }

    bool initialized = false;

    template <typename T>
    void on_change(recomp::config::Config& config, const char* id, void (*apply)(T)) {
        config.add_option_change_callback(id, [apply](recomp::config::ConfigValueVariant value,
                recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
            apply(std::get<T>(value));
        });
    }
}

void bz::android::add_touch_options(recomp::config::Config& touch) {
    touch.add_number_option(
        "touch_size",
        "Size",
        "The size of the on-screen controls."
        "<br/><br/>"
        "They show while you play and hide while a gamepad is in use; touch the screen to bring "
        "them back.",
        90, 180, 5, 0, true, 100
    );
    on_change<double>(touch, "touch_size", [](double v) {
        setting_size.store(v);
        settings_changed.store(true);
    });

    touch.add_number_option(
        "touch_opacity",
        "Opacity",
        "How solid the on-screen controls are drawn.",
        30, 100, 5, 0, true, 30
    );
    on_change<double>(touch, "touch_opacity", [](double v) {
        setting_opacity.store(v);
        settings_changed.store(true);
    });

    touch.add_enum_option(
        "touch_aim",
        "Aim",
        "Which way the right stick aims up and down. <b>Inverted</b> (like a plane, and like the "
        "gamepad's default): drag down to aim up. <b>Normal</b>: drag up to aim up.",
        std::vector<recomp::config::ConfigOptionEnumOption>{
            { 0, "Inverted", "Inverted" },
            { 1, "Normal", "Normal" },
        },
        0
    );
    on_change<uint32_t>(touch, "touch_aim", [](uint32_t v) {
        setting_invert_aim.store(v == 0);
    });
}

void bz::android::add_touch_input(uint16_t* buttons, float* x, float* y) {
    *buttons |= (uint16_t)(held_buttons.load() | move_buttons.load());
    const float tx = stick_x.load();
    const float ty = stick_y.load();
    if ((tx != 0.0f) || (ty != 0.0f)) {
        *x = tx;
        *y = ty;
    }
}

extern "C" {

// Screen size; lays the controls out again with the current settings.
JNIEXPORT void JNICALL Java_io_github_wootbeer_bzrecomp_TouchControlsView_nativeLayout(
    JNIEnv*, jclass, jint width, jint height, jfloat density) {
    if (!initialized) {
        descore_touch_init(BUTTON_COUNT, on_key, on_tap);
        initialized = true;
    }
    settings_changed.store(false);
    descore_touch_set_display_density(density);
    descore_touch_set_scale_step(scale_step_for(setting_size.load()));
    descore_touch_set_opacity((float)(setting_opacity.load() / 100.0));
    layout(width, height);
}

// One pointer of a touch event. Bit 0: taken by the controls; bit 1: MENU was tapped.
JNIEXPORT jint JNICALL Java_io_github_wootbeer_bzrecomp_TouchControlsView_nativeTouch(
    JNIEnv*, jclass, jint action, jint pointer_id, jfloat x, jfloat y) {
    menu_tapped = false;
    const bool taken = initialized && descore_touch_handle(action, pointer_id, x, y);
    return (taken ? 1 : 0) | (menu_tapped ? 2 : 0);
}

JNIEXPORT jboolean JNICALL Java_io_github_wootbeer_bzrecomp_TouchControlsView_nativeHitTest(
    JNIEnv*, jclass, jfloat x, jfloat y) {
    return initialized && descore_touch_hit_test(x, y);
}

// Hides the controls (releasing whatever they held) while a gamepad is in use.
JNIEXPORT void JNICALL Java_io_github_wootbeer_bzrecomp_TouchControlsView_nativeSetGamepadConnected(
    JNIEnv*, jclass, jboolean connected) {
    descore_touch_set_gamepad_connected(connected);
}

// Shapes to draw, 7 floats each (kind, button, x, y, w, h, alpha); returns how many.
JNIEXPORT jint JNICALL Java_io_github_wootbeer_bzrecomp_TouchControlsView_nativeGetShapes(
    JNIEnv* env, jclass, jfloatArray out) {
    if (!initialized) {
        return 0;
    }
    DescoreTouchShape shapes[DESCORE_TOUCH_MAX_BUTTONS + 16];
    const jsize capacity = env->GetArrayLength(out) / 7;
    const int count = descore_touch_get_shapes(shapes, std::min<int>(capacity, (int)(sizeof(shapes) / sizeof(shapes[0]))));
    jfloat* values = env->GetFloatArrayElements(out, nullptr);
    for (int i = 0; i < count; i++) {
        jfloat* v = values + i * 7;
        v[0] = (jfloat)shapes[i].kind;
        v[1] = (jfloat)shapes[i].button;
        v[2] = shapes[i].x;
        v[3] = shapes[i].y;
        v[4] = shapes[i].w;
        v[5] = shapes[i].h;
        v[6] = shapes[i].alpha;
    }
    env->ReleaseFloatArrayElements(out, values, 0);
    return count;
}

JNIEXPORT jstring JNICALL Java_io_github_wootbeer_bzrecomp_TouchControlsView_nativeButtonLabel(
    JNIEnv* env, jclass, jint button) {
    return env->NewStringUTF((button >= 0 && button < BUTTON_COUNT) ? kLabels[button] : "");
}

// The window lost focus (the notification shade, a dialog, another app): the releases of touches
// held now go to that window, so let go of whatever the controls hold. descore lets go of
// everything when a gamepad takes over; that, and back.
JNIEXPORT void JNICALL Java_io_github_wootbeer_bzrecomp_TouchControlsView_nativeReleaseAll(
    JNIEnv*, jclass) {
    if (initialized && !descore_touch_gamepad_connected()) {
        descore_touch_set_gamepad_connected(true);
        descore_touch_set_gamepad_connected(false);
    }
}

// Bit 0: the controls are for now -- the game takes input (not on the launcher, nor while the
// settings menu has it). Bit 1: the settings changed, lay out again. Bit 2: the game has started.
JNIEXPORT jint JNICALL Java_io_github_wootbeer_bzrecomp_TouchControlsView_nativePoll(
    JNIEnv*, jclass) {
    const bool started = ultramodern::is_game_started();
    const bool active = started && !recompinput::game_input_disabled();
    return (active ? 1 : 0) | (settings_changed.load() ? 2 : 0) | (started ? 4 : 0);
}

}
