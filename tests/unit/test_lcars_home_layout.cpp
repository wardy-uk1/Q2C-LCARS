// SPDX-License-Identifier: GPL-3.0-or-later

#include "../test_fixtures.h"
#include "ams_state.h"
#include "display_settings_manager.h"
#include "lcars/lcars_format.h"
#include "lcars/lcars_home_controller.h"
#include "system/update_checker.h"

#include <cstdlib>
#include <string>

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

TEST_CASE_METHOD(LcarsLayoutFixture, "LCARS Home shows an UPDATE pill only when an update is ready",
                 "[lcars]") {
    UpdateChecker::instance().init();
    lv_subject_t* status = UpdateChecker::instance().status_subject();
    lv_subject_set_string(UpdateChecker::instance().new_version_subject(), "1.3.57");
    lv_subject_set_int(status, static_cast<int>(UpdateChecker::Status::UpToDate));
    lv_obj_t* root = build(LcarsStyle::Century24, 4);
    REQUIRE(lv_obj_has_flag(find(root, "lcars_update_btn"), LV_OBJ_FLAG_HIDDEN));
    REQUIRE_FALSE(lv_obj_has_flag(find(root, "lcars_message"), LV_OBJ_FLAG_HIDDEN));

    lv_subject_set_int(status, static_cast<int>(UpdateChecker::Status::UpdateAvailable));
    lv_obj_update_layout(root);
    lv_obj_t* pill = find(root, "lcars_update_btn");
    REQUIRE_FALSE(lv_obj_has_flag(pill, LV_OBJ_FLAG_HIDDEN));
    REQUIRE(lv_obj_has_flag(find(root, "lcars_message"),
                            LV_OBJ_FLAG_HIDDEN)); // the pill takes its place
    REQUIRE(std::string(lv_label_get_text(find(root, "lcars_update_version"))) == "1.3.57");
    // A real button, inside the footer and clear of PRINT.
    REQUIRE(lv_obj_get_height(pill) >= 40);
    lv_area_t p;
    lv_area_t footer;
    lv_area_t print;
    lv_obj_get_coords(pill, &p);
    lv_obj_get_coords(find(root, "lcars_footer"), &footer);
    lv_obj_get_coords(find(root, "lcars_print_btn"), &print);
    REQUIRE(p.x1 >= footer.x1);
    REQUIRE(p.x2 < print.x1);
    REQUIRE(p.y2 <= footer.y2);

    lv_subject_set_int(status, static_cast<int>(UpdateChecker::Status::Idle));
    lv_obj_delete(root);
}

TEST_CASE_METHOD(LcarsLayoutFixture,
                 "LCARS Home centres the printer and fits header and footer text", "[lcars]") {
    lv_obj_t* root = build(LcarsStyle::Century24, 4);
    lv_area_t body;
    lv_area_t drawing;
    lv_obj_get_coords(find(root, "lcars_body"), &body);
    lv_obj_get_coords(find(root, "lcars_drawing"), &drawing);
    // The chassis spans x 56..176 of the 180-wide drawing: its middle is 116.
    const int chassis_mid = drawing.x1 + 116;
    const int body_mid = (body.x1 + body.x2) / 2;
    CHECK(std::abs(chassis_mid - body_mid) <= 3);

    // Filament slots sit right of the printer, inside the body.
    lv_area_t box;
    lv_obj_get_coords(find(root, "lcars_box"), &box);
    CHECK(box.x1 > drawing.x2);
    CHECK(box.x2 <= body.x2);

    // Header: title left, stardate and time right, no overlap, inside the header.
    lv_area_t header;
    lv_area_t title;
    lv_area_t clock;
    lv_obj_get_coords(find(root, "lcars_header"), &header);
    lv_obj_get_coords(find(root, "lcars_header_text"), &title);
    lv_obj_get_coords(find(root, "lcars_stardate"), &clock);
    CHECK(clock.x1 > title.x2);
    CHECK(clock.x2 <= header.x2);

    // Footer: the Klipper message line sits between the state text and PRINT.
    lv_area_t msg;
    lv_area_t print;
    lv_obj_get_coords(find(root, "lcars_message"), &msg);
    lv_obj_get_coords(find(root, "lcars_print_btn"), &print);
    CHECK(msg.x2 < print.x1);
    CHECK(msg.x2 - msg.x1 >= 60);
    lv_obj_delete(root);
}
