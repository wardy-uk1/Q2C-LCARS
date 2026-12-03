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
struct HomeWiringFixture : XMLTestFixture {
    LcarsHomeController controller{state()};
    HomeWiringFixture() {
        DisplaySettingsManager::instance().init_subjects();
        AmsState::instance().init_subjects(true);
        controller.init_subjects();
        LcarsHomeController::register_callbacks();
        REQUIRE(register_component("lcars_home"));
        REQUIRE(register_component("home_panel"));
    }
    ~HomeWiringFixture() override {
        DisplaySettingsManager::instance().set_lcars_style(LcarsStyle::Century24);
        controller.deinit_subjects();
    }
    static bool hidden(lv_obj_t* root, const char* name) {
        lv_obj_t* o = lv_obj_find_by_name(root, name);
        INFO(name);
        REQUIRE(o != nullptr);
        return lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN);
    }
};
} // namespace

TEST_CASE_METHOD(HomeWiringFixture, "Home shows LCARS by style and the tile grid when Off",
                 "[lcars]") {
    DisplaySettingsManager::instance().set_lcars_style(LcarsStyle::Century24);
    lv_obj_t* home = create_component("home_panel");
    REQUIRE(home != nullptr);

    REQUIRE_FALSE(hidden(home, "lcars_home"));
    REQUIRE(hidden(home, "home_grid_wrap"));

    DisplaySettingsManager::instance().set_lcars_style(LcarsStyle::Off);
    REQUIRE(hidden(home, "lcars_home"));
    REQUIRE_FALSE(hidden(home, "home_grid_wrap"));

    DisplaySettingsManager::instance().set_lcars_style(LcarsStyle::Century25);
    REQUIRE_FALSE(hidden(home, "lcars_home"));
    REQUIRE(hidden(home, "home_grid_wrap"));
    REQUIRE(hidden(home, "lcars_elbow_top_24"));
    REQUIRE_FALSE(hidden(home, "lcars_elbow_top_25"));
}
