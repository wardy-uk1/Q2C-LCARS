// SPDX-License-Identifier: GPL-3.0-or-later

#include "../lvgl_test_fixture.h"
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
