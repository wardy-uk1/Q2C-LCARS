// SPDX-License-Identifier: GPL-3.0-or-later

#include "../test_fixtures.h"
#include "ams_state.h"
#include "ams_types.h"
#include "lcars/lcars_format.h"
#include "lcars/lcars_home_controller.h"
#include "printer_state.h"

#include <string>

#include "../catch_amalgamated.hpp"

using namespace helix;
using namespace helix::lcars;

TEST_CASE("LCARS box window holds the active slot", "[lcars]") {
    REQUIRE(first_visible_slot(4, -1) == 0);
    REQUIRE(first_visible_slot(4, 3) == 0);
    REQUIRE(first_visible_slot(8, 5) == 4);
    REQUIRE(first_visible_slot(16, 15) == 12);
    REQUIRE(first_visible_slot(0, -1) == 0);
}

TEST_CASE("LCARS box more-slots badge", "[lcars]") {
    REQUIRE(box_more_text(4) == "");
    REQUIRE(box_more_text(0) == "");
    REQUIRE(box_more_text(8) == "+4");
    REQUIRE(box_more_text(16) == "+12");
}

TEST_CASE("LCARS slot label", "[lcars]") {
    SlotInfo pla;
    pla.status = SlotStatus::AVAILABLE;
    pla.material = "PLA";
    REQUIRE(slot_label(0, pla) == "1 PLA");

    SlotInfo empty;
    empty.status = SlotStatus::EMPTY;
    empty.material = "PETG";
    REQUIRE(slot_label(3, empty) == "4 ----");
    REQUIRE(slot_is_empty(empty));

    SlotInfo unnamed;
    unnamed.status = SlotStatus::LOADED;
    REQUIRE(slot_label(1, unnamed) == "2 ???");
    REQUIRE_FALSE(slot_is_empty(unnamed));

    SlotInfo long_name;
    long_name.status = SlotStatus::AVAILABLE;
    long_name.material = "PLA-CF-Matte";
    REQUIRE(slot_label(2, long_name) == "3 PLA-CF");
}

TEST_CASE("LCARS header text", "[lcars]") {
    REQUIRE(header_text("Qidi Q2") == "QIDI Q2 - STATUS");
    REQUIRE(header_text("") == "PRINTER - STATUS");
}

namespace {
std::string subject_text(const char* name) {
    lv_subject_t* s = lv_xml_get_subject(nullptr, name);
    REQUIRE(s != nullptr);
    return lv_subject_get_string(s);
}
int subject_int(const char* name) {
    lv_subject_t* s = lv_xml_get_subject(nullptr, name);
    REQUIRE(s != nullptr);
    return lv_subject_get_int(s);
}
void set_online(PrinterState& ps, bool online) {
    lv_subject_set_int(ps.network_state().get_printer_connection_state_subject(), online ? 2 : 0);
    lv_subject_set_int(ps.network_state().get_klippy_state_subject(), online ? 0 : 1);
}
} // namespace

TEST_CASE_METHOD(XMLTestFixture, "LCARS controller formats live temperatures", "[lcars]") {
    LcarsHomeController c(state());
    c.init_subjects();
    c.attach();
    set_online(state(), true);

    lv_subject_set_int(state().temperature_state().get_active_extruder_temp_subject(), 2150);
    lv_subject_set_int(state().temperature_state().get_active_extruder_target_subject(), 0);
    lv_subject_set_int(state().temperature_state().get_bed_temp_subject(), 552);
    lv_subject_set_int(state().temperature_state().get_bed_target_subject(), 600);
    helix::ui::UpdateQueue::instance().drain();

    REQUIRE(subject_text("lcars_noz_text") == "215°");
    REQUIRE(subject_text("lcars_bed_text") == "55/60°");
    REQUIRE(subject_int("lcars_state") == static_cast<int>(LcarsState::Heating));
    REQUIRE(subject_text("lcars_state_text") == "HEATING");

    c.detach();
    c.deinit_subjects();
}

TEST_CASE_METHOD(XMLTestFixture, "LCARS controller shows OFFLINE and dashes when disconnected",
                 "[lcars]") {
    LcarsHomeController c(state());
    c.init_subjects();
    c.attach();
    lv_subject_set_int(state().temperature_state().get_bed_temp_subject(), 552);
    set_online(state(), false);
    helix::ui::UpdateQueue::instance().drain();

    REQUIRE(subject_text("lcars_noz_text") == "---");
    REQUIRE(subject_text("lcars_bed_text") == "---");
    REQUIRE(subject_text("lcars_chm_text") == "---");
    REQUIRE(subject_int("lcars_state") == static_cast<int>(LcarsState::Offline));
    REQUIRE(subject_text("lcars_state_text") == "OFFLINE");

    c.detach();
    c.deinit_subjects();
}

TEST_CASE_METHOD(XMLTestFixture, "LCARS controller box and chamber visibility", "[lcars]") {
    AmsState::instance().init_subjects(true);
    LcarsHomeController c(state());
    c.init_subjects();
    c.attach();

    lv_subject_set_int(AmsState::instance().get_slot_count_subject(), 0);
    helix::ui::UpdateQueue::instance().drain();
    REQUIRE(subject_int("lcars_has_box") == 0);

    lv_subject_set_int(AmsState::instance().get_slot_count_subject(), 4);
    helix::ui::UpdateQueue::instance().drain();
    REQUIRE(subject_int("lcars_has_box") == 1);

    REQUIRE(subject_int("lcars_has_chamber") ==
            lv_subject_get_int(lv_xml_get_subject(nullptr, "printer_has_chamber_sensor")));

    c.detach();
    c.deinit_subjects();
    lv_subject_set_int(AmsState::instance().get_slot_count_subject(), 0);
}

TEST_CASE_METHOD(XMLTestFixture, "LCARS controller stardate and header", "[lcars]") {
    LcarsHomeController c(state());
    c.init_subjects();
    c.set_date_time(2026, 12, 2, 9, 5);
    REQUIRE(subject_text("lcars_stardate_text") == "STARDATE 202602.12 · 09:05");

    lv_subject_set_string(state().get_active_printer_name_subject(), "Qidi Q2");
    c.attach();
    helix::ui::UpdateQueue::instance().drain();
    REQUIRE(subject_text("lcars_header_text") == "QIDI Q2 - STATUS");

    // The footer carries Klipper's latest message line (M117 here).
    lv_subject_set_string(state().print_state().get_display_message_subject(), "Homing");
    helix::ui::UpdateQueue::instance().drain();
    REQUIRE(subject_text("lcars_message_text") == "Homing");
    lv_subject_set_string(state().print_state().get_display_message_subject(), "");
    helix::ui::UpdateQueue::instance().drain();
    REQUIRE(subject_text("lcars_message_text").empty());

    c.detach();
    c.deinit_subjects();
}
