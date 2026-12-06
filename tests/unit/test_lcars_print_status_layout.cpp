// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui_nav.h"

#include "../test_fixtures.h"
#include "ams_state.h"
#include "core/subject.h"
#include "display_settings_manager.h"
#include "lcars/lcars_format.h"
#include "lcars/lcars_home_controller.h"

#include <string>

#include "../catch_amalgamated.hpp"

using namespace helix;
using namespace helix::lcars;

TEST_CASE("LCARS overlays fill the screen where the nav bar is hidden", "[lcars]") {
    const int home = static_cast<int>(PanelId::Home);
    const int settings = static_cast<int>(PanelId::Settings);
    // LCARS Off: stock geometry everywhere.
    REQUIRE_FALSE(overlay_fills_screen(LcarsStyle::Off, home, "motion_panel"));
    REQUIRE_FALSE(overlay_fills_screen(LcarsStyle::Off, settings, "print_status_panel"));
    // LCARS Home has no nav bar, so any overlay over it covers the whole screen.
    REQUIRE(overlay_fills_screen(LcarsStyle::Century24, home, "motion_panel"));
    REQUIRE(overlay_fills_screen(LcarsStyle::Century25, home, nullptr));
    // LCARS Print Status brings its own elbow menu wherever it opens.
    REQUIRE(overlay_fills_screen(LcarsStyle::Century24, settings, "print_status_panel"));
    // Other overlays over a stock panel keep room for its nav bar.
    REQUIRE_FALSE(overlay_fills_screen(LcarsStyle::Century24, settings, "motion_panel"));
    // Tune or Temps opened from LCARS Print Status covers it whole, whatever
    // panel the print was started from; with LCARS Off it stays inset.
    REQUIRE(overlay_fills_screen(LcarsStyle::Century24, settings, "print_tune_panel", true));
    REQUIRE_FALSE(overlay_fills_screen(LcarsStyle::Off, settings, "print_tune_panel", true));
}

namespace {

/// A subject the print screen binds, made once for the whole run when the
/// controller that owns it is not running here (a registered subject must
/// outlive every widget bound to it).
lv_subject_t* int_subject(const char* name, int value) {
    lv_subject_t* subject = lv_xml_get_subject(nullptr, name);
    if (subject == nullptr) {
        auto* made = new helix::Subject(); // leaked on purpose: lives for the test run
        made->init_int(value);
        lv_xml_register_subject(nullptr, name, made->get());
        subject = made->get();
    }
    lv_subject_set_int(subject, value);
    return subject;
}

/// A string subject the print screen binds, made once for the run like int_subject().
lv_subject_t* string_subject(const char* name, const char* value) {
    lv_subject_t* subject = lv_xml_get_subject(nullptr, name);
    if (subject == nullptr) {
        auto* buf = new char[64]; // leaked with the subject on purpose
        auto* made = new helix::Subject();
        made->init_string(buf, nullptr, 64, value);
        lv_xml_register_subject(nullptr, name, made->get());
        subject = made->get();
    }
    lv_subject_set_string(subject, value);
    return subject;
}

struct LcarsPrintFixture : XMLTestFixture {
    LcarsHomeController controller{state()};
    lv_subject_t* primary_enabled = int_subject("print_control_primary_enabled", 1);
    lv_subject_t* stop_enabled = int_subject("print_control_stop_enabled", 1);

    LcarsPrintFixture() {
        DisplaySettingsManager::instance().init_subjects();
        AmsState::instance().init_subjects(true);
        controller.init_subjects();
        LcarsHomeController::register_callbacks();
        controller.attach();
        REQUIRE(register_component("components/lcars_print_status"));
    }
    ~LcarsPrintFixture() override {
        DisplaySettingsManager::instance().set_lcars_style(LcarsStyle::Century24);
        controller.detach();
        controller.deinit_subjects();
    }

    lv_obj_t* build(LcarsStyle style) {
        DisplaySettingsManager::instance().set_lcars_style(style);
        helix::ui::UpdateQueue::instance().drain();
        lv_obj_t* root = create_component("lcars_print_status");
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

TEST_CASE_METHOD(LcarsPrintFixture, "LCARS Print Status fits 480x272 with tappable controls",
                 "[lcars]") {
    for (LcarsStyle style : {LcarsStyle::Century24, LcarsStyle::Century25}) {
        INFO("style " << static_cast<int>(style));
        lv_obj_t* root = build(style);
        for (const char* n : {"lcars_ps_menu", "lcars_ps_header", "lcars_ps_body",
                              "lcars_ps_footer", "lcars_ps_primary_btn", "lcars_ps_stop_btn"}) {
            INFO(n);
            require_inside_screen(find(root, n));
        }
        REQUIRE(lv_obj_find_by_name(root, "lcars_ps_menu_print") != nullptr);
        // The last readout (BED) still sits inside the body, so all six show.
        lv_area_t body;
        lv_area_t bed;
        lv_obj_get_coords(find(root, "lcars_ps_body"), &body);
        lv_obj_get_coords(find(root, "lcars_ps_bed"), &bed);
        REQUIRE(bed.y2 <= body.y2);
        REQUIRE(bed.x1 > (body.x1 + body.x2) / 2); // a later column, not stacked
        for (const char* n : {"lcars_ps_menu_home", "lcars_ps_menu_temps", "lcars_ps_menu_tune",
                              "lcars_ps_primary_btn", "lcars_ps_stop_btn"}) {
            INFO(n);
            REQUIRE(lv_obj_get_height(find(root, n)) >= 40);
        }
        lv_obj_delete(root);
    }
}

TEST_CASE_METHOD(LcarsPrintFixture, "LCARS Print Status pills follow the controls' enabled state",
                 "[lcars]") {
    lv_obj_t* root = build(LcarsStyle::Century24);
    lv_subject_set_int(stop_enabled, 0);
    lv_subject_set_int(primary_enabled, 1);
    REQUIRE(lv_obj_has_state(find(root, "lcars_ps_stop_btn"), LV_STATE_DISABLED));
    REQUIRE_FALSE(lv_obj_has_state(find(root, "lcars_ps_primary_btn"), LV_STATE_DISABLED));
    lv_subject_set_int(stop_enabled, 1);
    lv_subject_set_int(primary_enabled, 0);
    REQUIRE_FALSE(lv_obj_has_state(find(root, "lcars_ps_stop_btn"), LV_STATE_DISABLED));
    REQUIRE(lv_obj_has_state(find(root, "lcars_ps_primary_btn"), LV_STATE_DISABLED));
    // A disabled pill also looks it: dimmed, while the enabled one stays solid.
    REQUIRE(lv_obj_get_style_bg_opa(find(root, "lcars_ps_primary_btn"), LV_PART_MAIN) < 128);
    REQUIRE(lv_obj_get_style_bg_opa(find(root, "lcars_ps_stop_btn"), LV_PART_MAIN) == LV_OPA_COVER);
    lv_obj_delete(root);
}

TEST_CASE_METHOD(LcarsPrintFixture, "LCARS Print Status keeps its shape with empty job text",
                 "[lcars]") {
    for (const char* name :
         {"print_layer_text", "print_remaining", "print_elapsed", "print_display_filename"}) {
        if (lv_subject_t* s = lv_xml_get_subject(nullptr, name)) {
            lv_subject_set_string(s, "");
        }
    }
    lv_obj_t* root = build(LcarsStyle::Century25);
    for (const char* n : {"lcars_ps_header", "lcars_ps_body", "lcars_ps_footer"}) {
        INFO(n);
        require_inside_screen(find(root, n));
    }
    lv_obj_delete(root);
}

TEST_CASE_METHOD(LcarsPrintFixture, "Print Status shows LCARS by style and the stock body when Off",
                 "[lcars]") {
    REQUIRE(register_component("print_status_panel"));
    DisplaySettingsManager::instance().set_lcars_style(LcarsStyle::Century24);
    lv_obj_t* panel = create_component("print_status_panel");
    REQUIRE(panel != nullptr);
    auto hidden = [&](const char* n) {
        return lv_obj_has_flag(find(panel, n), LV_OBJ_FLAG_HIDDEN);
    };

    REQUIRE_FALSE(hidden("lcars_print_status"));
    REQUIRE(hidden("overlay_content"));
    REQUIRE(hidden("overlay_header"));

    DisplaySettingsManager::instance().set_lcars_style(LcarsStyle::Off);
    REQUIRE(hidden("lcars_print_status"));
    REQUIRE_FALSE(hidden("overlay_content"));
    REQUIRE_FALSE(hidden("overlay_header"));
    lv_obj_delete(panel);
}

TEST_CASE_METHOD(LcarsPrintFixture,
                 "LCARS Print Status reads layer and speed from the print screen itself",
                 "[lcars]") {
    // The print screen's own subjects, which exist whatever the Home layout holds.
    string_subject("print_layer_text", "12 / 240");
    lv_subject_t* speed = int_subject("speed_factor", 110);
    lv_obj_t* root = build(LcarsStyle::Century24);
    REQUIRE(std::string(lv_label_get_text(find(root, "lcars_ps_layer"))) == "12 / 240");
    REQUIRE(std::string(lv_label_get_text(find(root, "lcars_ps_speed"))) == "110%");
    lv_subject_set_int(speed, 100);
    REQUIRE(std::string(lv_label_get_text(find(root, "lcars_ps_speed"))) == "100%");
    lv_obj_delete(root);
}
