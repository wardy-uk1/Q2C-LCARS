// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui_nav.h"
#include "ui_obj_flags.h"

#include "../test_fixtures.h"
#include "ams_state.h"
#include "display_settings_manager.h"
#include "lcars/lcars_format.h"
#include "lcars/lcars_sidebar.h"

#include "../catch_amalgamated.hpp"

using namespace helix;
using namespace helix::lcars;

namespace {
constexpr int kHome = static_cast<int>(PanelId::Home);
constexpr int kPrintSelect = static_cast<int>(PanelId::PrintSelect);
constexpr int kFilament = static_cast<int>(PanelId::Filament);
constexpr int kSettings = static_cast<int>(PanelId::Settings);
} // namespace

TEST_CASE("LCARS sidebar lights the block of the screen you are on", "[lcars]") {
    REQUIRE(sidebar_block_for(kHome, "motion_panel") == 2);
    REQUIRE(sidebar_block_for(kHome, "temp_graph_overlay") == 3);
    REQUIRE(sidebar_block_for(kFilament, "") == 4);
    REQUIRE(sidebar_block_for(kHome, "lcars_box_overlay") == 5);
    REQUIRE(sidebar_block_for(kSettings, nullptr) == 6);
    // The top overlay wins over the panel underneath it.
    REQUIRE(sidebar_block_for(kSettings, "temp_graph_overlay") == 3);
    // Screens with no block of their own light none.
    REQUIRE(sidebar_block_for(kPrintSelect, "") == 0);
    REQUIRE(sidebar_block_for(kSettings, "wifi_settings_overlay") == 0);
}

TEST_CASE("LCARS sidebar shows beside every screen but Home and Print Status", "[lcars]") {
    // Home has its own menu: the sidebar only joins it under an overlay.
    REQUIRE_FALSE(sidebar_visible(LcarsStyle::Century24, false, kHome, "", false));
    REQUIRE(sidebar_visible(LcarsStyle::Century24, false, kHome, "motion_panel", false));
    REQUIRE(sidebar_visible(LcarsStyle::Century25, false, kFilament, nullptr, false));
    REQUIRE(sidebar_visible(LcarsStyle::Century24, false, kPrintSelect, "", false));
    // Print Status brings its own elbow menu.
    REQUIRE_FALSE(sidebar_visible(LcarsStyle::Century24, false, kHome, "print_tune_panel", true));
    // LCARS Off, or a portrait screen: the stock nav bar.
    REQUIRE_FALSE(sidebar_visible(LcarsStyle::Off, false, kFilament, "", false));
    REQUIRE_FALSE(sidebar_visible(LcarsStyle::Century24, true, kFilament, "", false));
}

namespace {

struct SidebarFixture : XMLTestFixture {
    SidebarFixture() {
        DisplaySettingsManager::instance().init_subjects();
        AmsState::instance().init_subjects(true);
        lv_subject_set_int(AmsState::instance().get_slot_count_subject(), 4);
        LcarsSidebar::instance().init_subjects();
        LcarsSidebar::register_callbacks();
        REQUIRE(register_component("components/lcars_sidebar"));
    }
    ~SidebarFixture() override {
        DisplaySettingsManager::instance().set_lcars_style(LcarsStyle::Off);
    }
};

lv_obj_t* find(lv_obj_t* root, const char* name) {
    lv_obj_t* o = lv_obj_find_by_name(root, name);
    INFO(name);
    REQUIRE(o != nullptr);
    return o;
}

} // namespace

TEST_CASE_METHOD(SidebarFixture, "LCARS sidebar: six named blocks down a 140px column", "[lcars]") {
    DisplaySettingsManager::instance().set_lcars_style(LcarsStyle::Century24);
    lv_obj_t* bar = create_component("lcars_sidebar");
    REQUIRE(bar != nullptr);
    lv_obj_set_height(bar, 272);
    lv_obj_update_layout(bar);

    int last_y = -1;
    // STATUS and CONFIG sit in the elbows; BOX shows with a filament box.
    for (const char* name : {"lcars_sb_status", "lcars_sb_motion", "lcars_sb_temps",
                             "lcars_sb_filament", "lcars_sb_box", "lcars_sb_config"}) {
        INFO(name);
        lv_area_t a;
        lv_obj_get_coords(find(bar, name), &a);
        CHECK(a.x1 >= 0);
        CHECK(a.x2 < 140);
        CHECK(a.y2 < 272);
        CHECK(a.y1 > last_y); // top to bottom, in menu order
        CHECK(lv_obj_get_height(find(bar, name)) >= 36);
        CHECK(helix::ui::obj_has_flags(find(bar, name), LV_OBJ_FLAG_CLICKABLE));
        last_y = a.y1;
    }

    // The block of the screen you are on is marked; the others are not.
    lv_subject_set_int(lv_xml_get_subject(nullptr, "lcars_sidebar_block"), 3);
    CHECK(lv_obj_get_style_border_width(find(bar, "lcars_sb_temps"), LV_PART_MAIN) > 0);
    CHECK(lv_obj_get_style_border_width(find(bar, "lcars_sb_motion"), LV_PART_MAIN) == 0);
    lv_subject_set_int(lv_xml_get_subject(nullptr, "lcars_sidebar_block"), 0);
    CHECK(lv_obj_get_style_border_width(find(bar, "lcars_sb_temps"), LV_PART_MAIN) == 0);

    // No filament box: no BOX block.
    lv_subject_set_int(AmsState::instance().get_slot_count_subject(), 0);
    CHECK(helix::ui::obj_has_flags(find(bar, "lcars_sb_box"), LV_OBJ_FLAG_HIDDEN));
    CHECK_FALSE(helix::ui::obj_has_flags(find(bar, "lcars_sb_config"), LV_OBJ_FLAG_HIDDEN));
    lv_obj_delete(bar);
}
