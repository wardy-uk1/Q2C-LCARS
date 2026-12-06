// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui_obj_flags.h"

#include "../test_fixtures.h"
#include "ams_backend_mock.h"
#include "ams_state.h"
#include "display_settings_manager.h"
#include "lcars/lcars_box_screen.h"
#include "lcars/lcars_format.h"

#include <algorithm>
#include <string>

#include "../catch_amalgamated.hpp"

using namespace helix;
using namespace helix::lcars;

TEST_CASE("LCARS Box offers the backend's lists, and general ones where it has none", "[lcars]") {
    const SlotIdentityChoices general = box_choices_or_defaults({});
    REQUIRE_FALSE(general.materials.empty());
    CHECK(general.materials.front() == "PLA");
    CHECK(general.colors.size() >= 8);
    CHECK(general.brands == std::vector<std::string>{"Generic"});

    SlotIdentityChoices box;
    box.materials = {"PLA Rapido", "ABS Rapido"};
    box.colors = {0xFAFAFA, 0xFF362D};
    box.brands = {"QIDI", "eSUN"};
    const SlotIdentityChoices kept = box_choices_or_defaults(box);
    CHECK(kept.materials == box.materials);
    CHECK(kept.colors == box.colors);
    CHECK(kept.brands == box.brands);
}

TEST_CASE("LCARS Box names the slot and pages four at a time", "[lcars]") {
    CHECK(box_slot_title(0) == "SLOT 1");
    CHECK(box_slot_title(5) == "SLOT 6");
    CHECK(box_page_first(0) == 0);
    CHECK(box_page_first(3) == 0);
    CHECK(box_page_first(6) == 4);
    CHECK(box_next_page_slot(2, 4) == 2); // one box: nothing to page to
    CHECK(box_next_page_slot(2, 8) == 4); // first slot of the next box
    CHECK(box_next_page_slot(6, 8) == 0); // the last box wraps to the first
}

namespace {

struct BoxFixture : XMLTestFixture {
    BoxFixture() {
        DisplaySettingsManager::instance().init_subjects();
        DisplaySettingsManager::instance().set_lcars_style(LcarsStyle::Century24);
        auto mock = std::make_unique<AmsBackendMock>(4);
        REQUIRE(mock->start().success());
        AmsState::instance().set_backend(std::move(mock));
        AmsState::instance().init_subjects(true);
        AmsState::instance().sync_from_backend();
        get_lcars_box_screen().init_subjects();
        get_lcars_box_screen().register_callbacks();
        REQUIRE(register_component("components/lcars_box_choice_text"));
        REQUIRE(register_component("components/lcars_box_choice_color"));
        REQUIRE(register_component("lcars_box_overlay"));
    }
    ~BoxFixture() override {
        AmsState::instance().set_backend(nullptr);
        DisplaySettingsManager::instance().set_lcars_style(LcarsStyle::Off);
    }

    lv_obj_t* build() {
        lv_obj_t* root = create_component("lcars_box_overlay");
        REQUIRE(root != nullptr);
        lv_obj_set_size(root, 480 - kSidebarWidth, 272); // beside the sidebar on the Q2
        get_lcars_box_screen().set_root_for_test(root);
        get_lcars_box_screen().refresh();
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

int subject_int(const char* name) {
    lv_subject_t* s = lv_xml_get_subject(nullptr, name);
    REQUIRE(s != nullptr);
    return lv_subject_get_int(s);
}

std::string subject_str(const char* name) {
    lv_subject_t* s = lv_xml_get_subject(nullptr, name);
    REQUIRE(s != nullptr);
    return lv_subject_get_string(s);
}

void require_tappable_inside(lv_obj_t* root, const char* name) {
    INFO(name);
    lv_obj_t* o = find(root, name);
    lv_area_t a;
    lv_area_t r;
    lv_obj_get_coords(o, &a);
    lv_obj_get_coords(root, &r);
    REQUIRE(a.x1 >= r.x1);
    REQUIRE(a.x2 <= r.x2);
    REQUIRE(a.y1 >= r.y1);
    REQUIRE(a.y2 <= r.y2);
    REQUIRE(lv_obj_get_height(o) >= 40);
    REQUIRE(helix::ui::obj_has_flags(o, LV_OBJ_FLAG_CLICKABLE));
}

SlotIdentityChoices offered() {
    return box_choices_or_defaults(AmsState::instance().get_backend()->identity_choices());
}

} // namespace

TEST_CASE_METHOD(BoxFixture, "LCARS Box fits beside the sidebar with tappable controls",
                 "[lcars]") {
    lv_obj_t* root = build();
    for (const char* n : {"lcars_box_slot_0", "lcars_box_slot_1", "lcars_box_slot_2",
                          "lcars_box_slot_3", "lcars_box_material_btn", "lcars_box_color_btn",
                          "lcars_box_brand_btn", "lcars_box_load_btn", "lcars_box_unload_btn"}) {
        require_tappable_inside(root, n);
    }
    // Nothing scrolls on the edit view.
    CHECK(lv_obj_get_scroll_bottom(find(root, "lcars_box_detail")) <= 0);
    CHECK(helix::ui::obj_has_flags(find(root, "lcars_box_chooser"), LV_OBJ_FLAG_HIDDEN));
    lv_obj_delete(root);
}

TEST_CASE_METHOD(BoxFixture, "LCARS Box: picking a material saves it to the slot", "[lcars]") {
    lv_obj_t* root = build();
    auto& box = get_lcars_box_screen();
    box.select_slot(1);
    CHECK(subject_str("lcars_box_title") == "SLOT 2");
    CHECK(subject_int("lcars_box_slot_1_selected") == 1);
    CHECK(subject_int("lcars_box_slot_0_selected") == 0);

    box.open_chooser(BoxField::Material);
    CHECK(subject_int("lcars_box_mode") == static_cast<int>(BoxField::Material));
    lv_obj_update_layout(root);
    CHECK(helix::ui::obj_has_flags(find(root, "lcars_box_detail"), LV_OBJ_FLAG_HIDDEN));
    CHECK_FALSE(helix::ui::obj_has_flags(find(root, "lcars_box_chooser"), LV_OBJ_FLAG_HIDDEN));

    const SlotIdentityChoices choices = offered();
    lv_obj_t* list = find(root, "lcars_box_choices");
    REQUIRE(lv_obj_get_child_count(list) == choices.materials.size());
    const auto petg = std::find(choices.materials.begin(), choices.materials.end(), "PETG");
    REQUIRE(petg != choices.materials.end());

    box.pick(static_cast<int>(petg - choices.materials.begin()));
    CHECK(AmsState::instance().get_backend()->get_slot_info(1).material == "PETG");
    CHECK(subject_int("lcars_box_mode") == static_cast<int>(BoxField::None));
    CHECK(subject_str("lcars_box_material") == "PETG");
    lv_obj_delete(root);
}

TEST_CASE_METHOD(BoxFixture, "LCARS Box: picking a colour or brand saves it to the slot",
                 "[lcars]") {
    lv_obj_t* root = build();
    auto& box = get_lcars_box_screen();
    box.select_slot(2);
    const SlotIdentityChoices choices = offered();

    box.open_chooser(BoxField::Colour);
    REQUIRE(lv_obj_get_child_count(find(root, "lcars_box_choices")) == choices.colors.size());
    box.pick(1);
    CHECK(AmsState::instance().get_backend()->get_slot_info(2).color_rgb == choices.colors[1]);
    CHECK(subject_int("lcars_box_color") == static_cast<int>(choices.colors[1]));

    box.open_chooser(BoxField::Brand);
    REQUIRE(lv_obj_get_child_count(find(root, "lcars_box_choices")) == choices.brands.size());
    box.pick(0);
    CHECK(AmsState::instance().get_backend()->get_slot_info(2).brand == choices.brands[0]);
    CHECK(subject_str("lcars_box_brand") == choices.brands[0]);

    // BACK leaves the slot as it was.
    box.open_chooser(BoxField::Material);
    box.close_chooser();
    CHECK(subject_int("lcars_box_mode") == static_cast<int>(BoxField::None));
    CHECK(AmsState::instance().get_backend()->get_slot_info(2).brand == choices.brands[0]);
    lv_obj_delete(root);
}
