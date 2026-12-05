// SPDX-License-Identifier: GPL-3.0-or-later

#include "../lvgl_test_fixture.h"
#include "audio_settings_manager.h"
#include "config.h"
#include "display_settings_manager.h"
#include "lcars/lcars_format.h"
#include "lcars/lcars_theme_sync.h"
#include "theme_loader.h"
#include "theme_manager.h"

#include "../catch_amalgamated.hpp"

using namespace helix;
using helix::lcars::LcarsStyle;
using helix::lcars::theme_for_style;

TEST_CASE("LCARS theme for each style", "[lcars]") {
    REQUIRE(theme_for_style(LcarsStyle::Century24, "nord") == "lcars-24th");
    REQUIRE(theme_for_style(LcarsStyle::Century25, "nord") == "lcars-25th");
    REQUIRE(theme_for_style(LcarsStyle::Off, "nord") == "nord");
    REQUIRE(theme_for_style(LcarsStyle::Off, "") == "helixscreen");
    // A saved LCARS theme is never a theme to go back to.
    REQUIRE(theme_for_style(LcarsStyle::Off, "lcars-25th") == "helixscreen");
}

TEST_CASE("LCARS previous theme is only remembered from a non-LCARS theme", "[lcars]") {
    REQUIRE(helix::lcars::theme_to_remember("nord", "") == "nord");
    REQUIRE(helix::lcars::theme_to_remember("lcars-24th", "nord") == "nord");
    REQUIRE(helix::lcars::theme_to_remember("dracula", "nord") == "dracula");
}

TEST_CASE_METHOD(LVGLTestFixture, "LCARS System setting defaults to 24th Century and round-trips",
                 "[lcars][display_settings]") {
    const settings::PersistedSetting* row = nullptr;
    for (const auto& r : DisplaySettingsManager::persisted_table()) {
        if (std::string(r.json_path) == "/display/lcars_style") {
            row = &r;
        }
    }
    REQUIRE(row != nullptr);
    REQUIRE(std::string(row->xml_name) == "settings_lcars_style");
    REQUIRE(row->def == 0);
    REQUIRE(row->min == 0);
    REQUIRE(row->max == 2);

    auto& dsm = DisplaySettingsManager::instance();
    Config::get_instance()->set<int>("/display/lcars_style", 0);
    dsm.deinit_subjects();
    dsm.init_subjects();

    REQUIRE(dsm.get_lcars_style() == LcarsStyle::Century24);
    REQUIRE(lv_subject_get_int(dsm.subject_lcars_style()) == 0);

    dsm.set_lcars_style(LcarsStyle::Century25);
    REQUIRE(dsm.get_lcars_style() == LcarsStyle::Century25);
    REQUIRE(Config::get_instance()->get<int>("/display/lcars_style", -1) == 1);

    dsm.set_lcars_style(LcarsStyle::Off);
    REQUIRE(dsm.get_lcars_style() == LcarsStyle::Off);
    REQUIRE(lv_subject_get_int(dsm.subject_lcars_style()) == 2);

    dsm.set_lcars_style(LcarsStyle::Century24);
}

namespace {
/// What an owner's theme pick does: save it and make it the active theme.
void pick_theme(const std::string& name) {
    DisplaySettingsManager::instance().set_theme_name(name);
    theme_manager_preview(helix::load_theme_from_file(name));
}
} // namespace

TEST_CASE_METHOD(LVGLTestFixture, "LCARS theme sync only acts on a real style change", "[lcars]") {
    auto& dsm = DisplaySettingsManager::instance();
    auto* config = Config::get_instance();
    dsm.init_subjects();
    config->set<std::string>("/display/lcars_prev_theme", "");
    config->set<int>("/display/lcars_applied_style", -1);
    pick_theme("nord");
    auto& sync = helix::lcars::LcarsThemeSync::instance();

    sync.apply_style(LcarsStyle::Century24);
    REQUIRE(dsm.get_theme_name() == "lcars-24th");

    sync.apply_style(LcarsStyle::Off);
    REQUIRE(dsm.get_theme_name() == "nord");

    // The owner picks another theme with LCARS Off; the next boot re-applies Off.
    pick_theme("dracula");
    sync.apply_style(LcarsStyle::Off);
    REQUIRE(dsm.get_theme_name() == "dracula");

    // Turning LCARS on remembers that pick for the way back.
    sync.apply_style(LcarsStyle::Century25);
    REQUIRE(dsm.get_theme_name() == "lcars-25th");

    // A theme picked while LCARS is on survives the next boot too.
    pick_theme("gruvbox");
    sync.apply_style(LcarsStyle::Century25);
    REQUIRE(dsm.get_theme_name() == "gruvbox");

    sync.apply_style(LcarsStyle::Off);
    REQUIRE(dsm.get_theme_name() == "dracula");

    pick_theme("helixscreen");
    config->set<int>("/display/lcars_applied_style", -1);
}

TEST_CASE_METHOD(LVGLTestFixture, "LCARS themes put solid black or white text on coloured buttons",
                 "[lcars]") {
    const helix::ThemeData saved_theme = theme_manager_get_active_theme();
    const bool saved_dark = theme_manager_is_dark_mode();
    const auto is_pole = [](lv_color_t c) {
        const uint32_t rgb = lv_color_to_u32(c) & 0xFFFFFF;
        return rgb == 0x000000 || rgb == 0xFFFFFF;
    };

    for (const char* name : {"lcars-24th", "lcars-25th"}) {
        INFO(name);
        helix::ThemeData theme = helix::load_theme_from_file(name);
        REQUIRE(theme.properties.button_text == "pole");
        theme_manager_apply_theme(theme, true);
        // The theme's own text on its own primary block: too faint as a tint,
        // so LCARS gives it the plain black (or white) of a real LCARS panel.
        const lv_color_t text = theme_manager_get_color("text");
        const lv_color_t fill = theme_manager_get_color("primary");
        CHECK(is_pole(theme_manager_get_contrast_adjusted_text(text, fill)));
        // Text that already reads well is left in the theme's colour.
        const lv_color_t bg = theme_manager_get_color("screen_bg");
        CHECK(lv_color_eq(theme_manager_get_contrast_adjusted_text(text, bg), text));
    }
    // Other themes keep the tinted text: the same 24th Century colours as "tint".
    helix::ThemeData tinted = helix::load_theme_from_file("lcars-24th");
    tinted.properties.button_text = "tint";
    theme_manager_apply_theme(tinted, true);
    CHECK_FALSE(is_pole(theme_manager_get_contrast_adjusted_text(
        theme_manager_get_color("text"), theme_manager_get_color("primary"))));
    theme_manager_apply_theme(saved_theme, saved_dark);
}

TEST_CASE("LCARS sound set for each style", "[lcars]") {
    using helix::lcars::sound_for_style;
    REQUIRE(sound_for_style(LcarsStyle::Century24, "retro") == "lcars_24th_century");
    REQUIRE(sound_for_style(LcarsStyle::Century25, "retro") == "lcars_25th_century");
    REQUIRE(sound_for_style(LcarsStyle::Off, "retro") == "retro");
    REQUIRE(sound_for_style(LcarsStyle::Off, "") == "default");
    REQUIRE(sound_for_style(LcarsStyle::Off, "lcars_25th_century") == "default");
}

TEST_CASE_METHOD(LVGLTestFixture, "LCARS chirps follow the style and give back the owner's sounds",
                 "[lcars]") {
    auto& dsm = DisplaySettingsManager::instance();
    auto& audio = AudioSettingsManager::instance();
    auto* config = Config::get_instance();
    dsm.init_subjects();
    config->set<std::string>("/display/lcars_prev_theme", "");
    config->set<std::string>("/display/lcars_prev_sound", "");
    config->set<int>("/display/lcars_applied_style", -1);
    config->set<int>("/display/lcars_applied_sound_style", -1);
    audio.set_sound_theme("retro");
    auto& sync = helix::lcars::LcarsThemeSync::instance();

    sync.apply_style(LcarsStyle::Century24);
    REQUIRE(audio.get_sound_theme() == "lcars_24th_century");

    sync.apply_style(LcarsStyle::Century25);
    REQUIRE(audio.get_sound_theme() == "lcars_25th_century");

    sync.apply_style(LcarsStyle::Off);
    REQUIRE(audio.get_sound_theme() == "retro");

    // The owner picks other sounds with LCARS Off; the next boot re-applies Off.
    audio.set_sound_theme("minimal");
    sync.apply_style(LcarsStyle::Off);
    REQUIRE(audio.get_sound_theme() == "minimal");

    audio.set_sound_theme("default");
    pick_theme("helixscreen");
    config->set<int>("/display/lcars_applied_style", -1);
}

TEST_CASE_METHOD(LVGLTestFixture, "LCARS chirps arrive on a printer already running LCARS",
                 "[lcars]") {
    // An upgrade from a build without chirps: the colours are already applied
    // for 24th Century, the sounds never were.
    auto& audio = AudioSettingsManager::instance();
    auto* config = Config::get_instance();
    DisplaySettingsManager::instance().init_subjects();
    config->set<std::string>("/display/lcars_prev_sound", "");
    config->set<int>("/display/lcars_applied_style", static_cast<int>(LcarsStyle::Century24));
    config->set<int>("/display/lcars_applied_sound_style", -1);
    audio.set_sound_theme("default");

    helix::lcars::LcarsThemeSync::instance().apply_style(LcarsStyle::Century24);
    REQUIRE(audio.get_sound_theme() == "lcars_24th_century");

    // A second boot leaves an owner's own pick alone.
    audio.set_sound_theme("retro");
    helix::lcars::LcarsThemeSync::instance().apply_style(LcarsStyle::Century24);
    REQUIRE(audio.get_sound_theme() == "retro");

    audio.set_sound_theme("default");
    config->set<int>("/display/lcars_applied_style", -1);
    config->set<int>("/display/lcars_applied_sound_style", -1);
}
