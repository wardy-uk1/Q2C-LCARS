// SPDX-License-Identifier: GPL-3.0-or-later

#include "../test_fixtures.h"
#include "display_settings_manager.h"
#include "lcars/lcars_format.h"
#include "theme_manager.h"

#include "../catch_amalgamated.hpp"

using namespace helix;
using namespace helix::lcars;

namespace {

struct RecoveryAlertFixture : XMLTestFixture {
    RecoveryAlertFixture() {
        DisplaySettingsManager::instance().init_subjects();
        REQUIRE(register_component("klipper_recovery_dialog"));
    }
    ~RecoveryAlertFixture() override {
        DisplaySettingsManager::instance().set_lcars_style(LcarsStyle::Off);
    }

    lv_obj_t* build(LcarsStyle style) {
        DisplaySettingsManager::instance().set_lcars_style(style);
        lv_obj_t* card = create_component("klipper_recovery_dialog");
        REQUIRE(card != nullptr);
        lv_obj_update_layout(card);
        return card;
    }
};

lv_obj_t* find(lv_obj_t* root, const char* name) {
    lv_obj_t* o = lv_obj_find_by_name(root, name);
    INFO(name);
    REQUIRE(o != nullptr);
    return o;
}

} // namespace

TEST_CASE_METHOD(RecoveryAlertFixture, "Printer shutdown is an LCARS red alert while LCARS is on",
                 "[lcars]") {
    const lv_color_t danger = theme_manager_get_color("danger");

    lv_obj_t* card = build(LcarsStyle::Century24);
    lv_obj_t* header = find(card, "recovery_header");
    CHECK(lv_color_eq(lv_obj_get_style_border_color(card, LV_PART_MAIN), danger));
    CHECK(lv_obj_get_style_bg_opa(header, LV_PART_MAIN) == LV_OPA_COVER);
    CHECK(lv_color_eq(lv_obj_get_style_bg_color(header, LV_PART_MAIN), danger));
    CHECK_FALSE(lv_obj_has_flag(find(card, "recovery_red_alert"), LV_OBJ_FLAG_HIDDEN));
    lv_obj_delete(card);

    // LCARS Off: the stock warning dialog, no red band.
    card = build(LcarsStyle::Off);
    header = find(card, "recovery_header");
    CHECK_FALSE(lv_color_eq(lv_obj_get_style_border_color(card, LV_PART_MAIN), danger));
    CHECK(lv_obj_get_style_bg_opa(header, LV_PART_MAIN) < LV_OPA_COVER);
    CHECK(lv_obj_has_flag(find(card, "recovery_red_alert"), LV_OBJ_FLAG_HIDDEN));
    lv_obj_delete(card);
}
