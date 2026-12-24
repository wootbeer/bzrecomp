// The About tab in the settings menu: the port's name and version, who made
// it (with a button to their GitHub) and the credits, as in README.md.
#include <string>
#include <vector>

#ifdef _WIN32
#include "SDL.h"
#else
#include "SDL2/SDL.h"
#endif

#include "recompui/config.h"
#include "elements/ui_button.h"
#include "elements/ui_container.h"
#include "elements/ui_label.h"
#include "elements/ui_scroll_container.h"

namespace bz {
    void add_about_tab(const std::string& program_name, const std::string& version);
}

namespace {
    const char* author_url = "https://github.com/wootbeer";

    const std::vector<std::string> credits = {
        "N64Recomp and N64ModernRuntime by Mr-Wiseguy and contributors, which this port is built with",
        "RT64 by Dario and contributors, the renderer",
        "RecompFrontend by the N64Recomp contributors, the launcher and input layer",
        "n64sym and rabbitizer, used by the function analysis tools",
        "The CRT filter is based on Timothy Lottes' CRT shader, and the LCD filter on LCD3x by Gigaherz",
        "SDL_GameControllerDB by its contributors, the controller list",
        "The Exo 2 font by the Exo 2 Project Authors (SIL Open Font License)",
    };
}

void bz::add_about_tab(const std::string& program_name, const std::string& version) {
    recompui::config::create_tab("About", "about",
        [program_name, version](recompui::ContextId context, recompui::Element* parent) {
            using namespace recompui;
            auto* body = context.create_element<ScrollContainer>(parent, ScrollDirection::Vertical);
            body->set_padding(32.0f);
            body->set_text_align(TextAlign::Left);

            auto* title = context.create_element<Label>(body, program_name, theme::Typography::Header2);
            title->set_margin_bottom(8.0f);
            auto* ver = context.create_element<Label>(body, "Version " + version, LabelStyle::Normal);
            ver->set_margin_bottom(24.0f);

            auto* by_row = context.create_element<Container>(body, FlexDirection::Row, JustifyContent::FlexStart);
            by_row->set_align_items(AlignItems::Center);
            by_row->set_gap(16.0f);
            by_row->set_margin_bottom(32.0f);
            context.create_element<Label>(by_row, "By wootbeer", theme::Typography::Header3);
            auto* github = context.create_element<Button>(by_row, "github.com/wootbeer", ButtonStyle::Secondary, ButtonSize::Medium);
            github->add_pressed_callback([]() { SDL_OpenURL(author_url); });

            auto* heading = context.create_element<Label>(body, "Credits", theme::Typography::Header3);
            heading->set_margin_bottom(12.0f);
            for (const std::string& line : credits) {
                auto* label = context.create_element<Label>(body, line, LabelStyle::Normal);
                label->set_margin_bottom(8.0f);
            }

            auto* note = context.create_element<Label>(body,
                "Battlezone: Rise of the Black Dogs (2000) is by Climax and Crave Entertainment. "
                "This is an unofficial fan port, not made or approved by them; you need your own copy of the game. "
                "The license notices for the code built into the port are in its licenses folder (on Android, inside the APK).",
                LabelStyle::Small);
            note->set_margin_top(24.0f);
        });
}
