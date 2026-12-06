// SPDX-License-Identifier: GPL-3.0-or-later

#include "../test_fixtures.h"
#include "ams_state.h"
#include "display_settings_manager.h"
#include "lcars/lcars_format.h"
#include "lcars/lcars_home_controller.h"

#include "../catch_amalgamated.hpp"

using namespace helix;
using namespace helix::lcars;

namespace {

struct LcarsLayoutFixture : XMLTestFixture {
    LcarsHomeController controller{state()};

    LcarsLayoutFixture() {
        lv_obj_set_size(test_screen(), 480, 272);
        DisplaySettingsManager::instance().init_subjects();
        AmsState::instance().init_subjects(true);
        controller.init_subjects();
        LcarsHomeController::register_callbacks();
        controller.attach();
        REQUIRE(register_component("lcars_home"));
    }
    ~LcarsLayoutFixture() override {
        controller.detach();
        controller.deinit_subjects();
        lv_subject_set_int(AmsState::instance().get_slot_count_subject(), 0);
    }

    lv_obj_t* build(LcarsStyle style, int slots) {
        DisplaySettingsManager::instance().set_lcars_style(style);
        lv_subject_set_int(AmsState::instance().get_slot_count_subject(), slots);
        helix::ui::UpdateQueue::instance().drain();
        lv_obj_t* root = create_component("lcars_home");
        REQUIRE(root != nullptr);
        lv_obj_set_size(root, 480, 272); // the Q2's screen; the test display is larger
        lv_obj_update_layout(root);
        return root;
    }
};

lv_obj_t* find(lv_obj_t* root, const char* name) {
    lv_obj_t* o = lv_obj_find_by_name(root, name);
    INFO(name);
    REQUIRE(o != nullptr);
    return o;
}

void require_inside_screen(lv_obj_t* o) {
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    REQUIRE(a.x1 >= 0);
    REQUIRE(a.y1 >= 0);
    REQUIRE(a.x2 <= 479);
    REQUIRE(a.y2 <= 271);
}

} // namespace

TEST_CASE_METHOD(LcarsLayoutFixture, "LCARS Home fits 480x272 with tappable controls", "[lcars]") {
    for (LcarsStyle style : {LcarsStyle::Century24, LcarsStyle::Century25}) {
        INFO("style " << static_cast<int>(style));
        lv_obj_t* root = build(style, 4);
        for (const char* n : {"lcars_menu", "lcars_header", "lcars_drawing", "lcars_box",
                              "lcars_footer", "lcars_print_btn"}) {
            INFO(n);
            require_inside_screen(find(root, n));
        }
        // STATUS names the current screen inside the top elbow and is not a button.
        REQUIRE(lv_obj_find_by_name(root, "lcars_menu_status") != nullptr);
        for (const char* n : {"lcars_menu_motion", "lcars_menu_temps", "lcars_menu_filament",
                              "lcars_menu_box", "lcars_menu_config", "lcars_print_btn"}) {
            INFO(n);
            REQUIRE(lv_obj_get_height(find(root, n)) >= 40);
            require_inside_screen(find(root, n));
        }
        lv_obj_delete(root);
    }
}

TEST_CASE_METHOD(LcarsLayoutFixture, "LCARS Home hides the box column with no QIDI Box",
                 "[lcars]") {
    lv_obj_t* root = build(LcarsStyle::Century24, 0);
    REQUIRE(lv_obj_has_flag(find(root, "lcars_box"), LV_OBJ_FLAG_HIDDEN));

    lv_subject_set_int(AmsState::instance().get_slot_count_subject(), 4);
    helix::ui::UpdateQueue::instance().drain();
    lv_obj_update_layout(root);
    REQUIRE_FALSE(lv_obj_has_flag(find(root, "lcars_box"), LV_OBJ_FLAG_HIDDEN));
    lv_obj_delete(root);
}
