// SPDX-License-Identifier: GPL-3.0-or-later

#include "lcars/lcars_home_controller.h"

#include "ui_nav.h"
#include "ui_overlay_temp_graph.h"
#include "ui_update_notify_modal.h"

#include "ams_backend.h"
#include "ams_state.h"
#include "core/observer_factory.h"
#include "display_numbering.h"
#include "lcars/lcars_box_screen.h"
#include "printer_state.h"
#include "src/ui/panel_widgets/motion_widget.h"
#include "state/subject_macros.h"

#include <spdlog/spdlog.h>

#include <cctype>
#include <ctime>
#include <helix-xml/src/xml/lv_xml.h>

namespace helix::lcars {

namespace {
constexpr int kKlippyReady = 0; // KlippyState::READY
constexpr int kConnected = 2;   // ConnectionState::CONNECTED
constexpr size_t kMaterialChars = 6;
constexpr uint32_t kClockPeriodMs = 60 * 1000;
} // namespace

int first_visible_slot(int slot_count, int current_slot) {
    if (current_slot < 0 || current_slot >= slot_count) {
        return 0;
    }
    return (current_slot / kVisibleSlots) * kVisibleSlots;
}

std::string box_more_text(int slot_count) {
    if (slot_count <= kVisibleSlots) {
        return "";
    }
    return "+" + std::to_string(slot_count - kVisibleSlots);
}

bool slot_is_empty(const SlotInfo& slot) {
    return slot.status == SlotStatus::EMPTY;
}

std::string slot_label(int slot_index, const SlotInfo& slot) {
    std::string material;
    if (slot_is_empty(slot)) {
        material = "----";
    } else if (slot.material.empty()) {
        material = "???";
    } else {
        material = slot.material.substr(0, kMaterialChars);
    }
    return std::to_string(ui::lane_number(slot_index)) + " " + material;
}

std::string header_text(const std::string& printer_name) {
    std::string name = printer_name.empty() ? "PRINTER" : printer_name;
    for (char& ch : name) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return name + " - STATUS";
}

LcarsHomeController::LcarsHomeController(PrinterState& printer) : printer_(printer) {}

LcarsHomeController::~LcarsHomeController() {
    detach();
    deinit_subjects();
}

void LcarsHomeController::init_subjects() {
    if (initialized_) {
        return;
    }
    INIT_SUBJECT_STRING(lcars_header_text, "", subjects_, true);
    INIT_SUBJECT_STRING(lcars_noz_text, "---", subjects_, true);
    INIT_SUBJECT_STRING(lcars_bed_text, "---", subjects_, true);
    INIT_SUBJECT_STRING(lcars_chm_text, "---", subjects_, true);
    INIT_SUBJECT_STRING(lcars_state_text, "OFFLINE", subjects_, true);
    INIT_SUBJECT_STRING(lcars_stardate_text, "", subjects_, true);
    INIT_SUBJECT_STRING(lcars_message_text, "", subjects_, true);
    INIT_SUBJECT_STRING(lcars_box_more_text, "", subjects_, true);
    INIT_SUBJECT_INT(lcars_state, static_cast<int>(LcarsState::Offline), subjects_, true);
    INIT_SUBJECT_INT(lcars_has_box, 0, subjects_, true);
    INIT_SUBJECT_INT(lcars_has_chamber, 0, subjects_, true);
    INIT_SUBJECT_STRING(lcars_slot_0_text, "", subjects_, true);
    INIT_SUBJECT_STRING(lcars_slot_1_text, "", subjects_, true);
    INIT_SUBJECT_STRING(lcars_slot_2_text, "", subjects_, true);
    INIT_SUBJECT_STRING(lcars_slot_3_text, "", subjects_, true);
    INIT_SUBJECT_INT(lcars_slot_0_color, 0x404040, subjects_, true);
    INIT_SUBJECT_INT(lcars_slot_1_color, 0x404040, subjects_, true);
    INIT_SUBJECT_INT(lcars_slot_2_color, 0x404040, subjects_, true);
    INIT_SUBJECT_INT(lcars_slot_3_color, 0x404040, subjects_, true);
    INIT_SUBJECT_INT(lcars_slot_0_empty, 1, subjects_, true);
    INIT_SUBJECT_INT(lcars_slot_1_empty, 1, subjects_, true);
    INIT_SUBJECT_INT(lcars_slot_2_empty, 1, subjects_, true);
    INIT_SUBJECT_INT(lcars_slot_3_empty, 1, subjects_, true);
    INIT_SUBJECT_INT(lcars_slot_0_active, 0, subjects_, true);
    INIT_SUBJECT_INT(lcars_slot_1_active, 0, subjects_, true);
    INIT_SUBJECT_INT(lcars_slot_2_active, 0, subjects_, true);
    INIT_SUBJECT_INT(lcars_slot_3_active, 0, subjects_, true);
    initialized_ = true;
}

void LcarsHomeController::deinit_subjects() {
    if (!initialized_) {
        return;
    }
    detach();
    subjects_.deinit_all();
    initialized_ = false;
}

void LcarsHomeController::attach() {
    init_subjects();
    auto& temps = printer_.temperature_state();
    auto& net = printer_.network_state();
    const SubjectLifetime printer_life = printer_.get_subjects_lifetime();
    auto refresh = [](LcarsHomeController* self, int) { self->refresh_temps_and_state(); };

    size_t i = 0;
    for (lv_subject_t* s :
         {temps.get_active_extruder_temp_subject(), temps.get_active_extruder_target_subject(),
          temps.get_bed_temp_subject(), temps.get_bed_target_subject(),
          temps.get_chamber_temp_subject(), temps.get_chamber_target_subject(),
          net.get_printer_connection_state_subject(), net.get_klippy_state_subject(),
          printer_.print_state().get_print_lifecycle_subject(),
          printer_.capabilities_state().subject(Capability::HasChamberSensor)}) {
        observers_[i++] = ui::observe<int>(s, this, refresh, printer_life, ui::Dispatch::Immediate);
    }

    auto& ams = AmsState::instance();
    const SubjectLifetime ams_life = ams.get_subjects_lifetime();
    auto slots = [](LcarsHomeController* self, int) { self->refresh_slots(); };
    for (lv_subject_t* s : {ams.get_slot_count_subject(), ams.get_current_slot_subject(),
                            ams.get_slots_version_subject()}) {
        observers_[i++] = ui::observe<int>(s, this, slots, ams_life, ui::Dispatch::Immediate);
    }

    auto message = [](LcarsHomeController* self, const char*) { self->refresh_message(); };
    for (lv_subject_t* s : {printer_.print_state().get_display_message_subject(),
                            printer_.print_state().get_print_message_subject()}) {
        observers_[i++] =
            ui::observe<const char*>(s, this, message, printer_life, ui::Dispatch::Immediate);
    }
    observers_[i++] = ui::observe<int>(
        net.get_klippy_state_message_seq_subject(), this,
        [](LcarsHomeController* self, int) { self->refresh_message(); }, printer_life,
        ui::Dispatch::Immediate);

    observers_[i++] = ui::observe<const char*>(
        printer_.get_active_printer_name_subject(), this,
        [](LcarsHomeController* self, const char*) { self->refresh_header(); }, printer_life,
        ui::Dispatch::Immediate);

    refresh_temps_and_state();
    refresh_slots();
    refresh_header();
    refresh_message();
    refresh_date_from_clock();
    clock_timer_.reset(lv_timer_create(
        [](lv_timer_t* t) {
            static_cast<LcarsHomeController*>(lv_timer_get_user_data(t))->refresh_date_from_clock();
        },
        kClockPeriodMs, this));
}

void LcarsHomeController::detach() {
    for (auto& o : observers_) {
        o.reset();
    }
    clock_timer_.reset();
}

void LcarsHomeController::set_date_time(int year, int month, int day, int hour, int minute) {
    init_subjects();
    lv_subject_set_string(&lcars_stardate_text_,
                          format_stardate_line(year, month, day, hour, minute).c_str());
}

void LcarsHomeController::refresh_message() {
    auto& net = printer_.network_state();
    auto& print = printer_.print_state();
    const std::string text = klipper_message(
        lv_subject_get_int(net.get_klippy_state_subject()), net.get_klippy_state_message(),
        lv_subject_get_string(print.get_print_message_subject()),
        lv_subject_get_string(print.get_display_message_subject()));
    lv_subject_set_string(&lcars_message_text_, text.c_str());
}

void LcarsHomeController::refresh_date_from_clock() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    set_date_time(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday, local.tm_hour,
                  local.tm_min);
}

void LcarsHomeController::refresh_temps_and_state() {
    auto& temps = printer_.temperature_state();
    auto& net = printer_.network_state();
    const bool connected =
        lv_subject_get_int(net.get_printer_connection_state_subject()) == kConnected;
    const int klippy = lv_subject_get_int(net.get_klippy_state_subject());
    const bool online = connected && klippy == kKlippyReady;
    const bool has_chamber =
        lv_subject_get_int(printer_.capabilities_state().subject(Capability::HasChamberSensor)) !=
        0;

    const int noz_t = lv_subject_get_int(temps.get_active_extruder_target_subject());
    const int bed_t = lv_subject_get_int(temps.get_bed_target_subject());
    const int chm_t = lv_subject_get_int(temps.get_chamber_target_subject());

    lv_subject_set_string(
        &lcars_noz_text_,
        format_temp_callout(lv_subject_get_int(temps.get_active_extruder_temp_subject()), noz_t,
                            online)
            .c_str());
    lv_subject_set_string(
        &lcars_bed_text_,
        format_temp_callout(lv_subject_get_int(temps.get_bed_temp_subject()), bed_t, online)
            .c_str());
    lv_subject_set_string(&lcars_chm_text_,
                          format_temp_callout(lv_subject_get_int(temps.get_chamber_temp_subject()),
                                              chm_t, online && has_chamber)
                              .c_str());
    lv_subject_set_int(&lcars_has_chamber_, has_chamber ? 1 : 0);

    const LcarsState st =
        derive_state(connected, klippy, printer_.print_state().get_print_lifecycle(),
                     noz_t > 0 || bed_t > 0 || chm_t > 0);
    lv_subject_set_int(&lcars_state_, static_cast<int>(st));
    lv_subject_set_string(&lcars_state_text_, state_label(st));
}

void LcarsHomeController::refresh_slots() {
    auto& ams = AmsState::instance();
    const int count = lv_subject_get_int(ams.get_slot_count_subject());
    const int current = lv_subject_get_int(ams.get_current_slot_subject());
    lv_subject_set_int(&lcars_has_box_, count > 0 ? 1 : 0);
    lv_subject_set_string(&lcars_box_more_text_, box_more_text(count).c_str());

    std::array<lv_subject_t*, kVisibleSlots> texts{&lcars_slot_0_text_, &lcars_slot_1_text_,
                                                   &lcars_slot_2_text_, &lcars_slot_3_text_};
    std::array<lv_subject_t*, kVisibleSlots> colors{&lcars_slot_0_color_, &lcars_slot_1_color_,
                                                    &lcars_slot_2_color_, &lcars_slot_3_color_};
    std::array<lv_subject_t*, kVisibleSlots> empties{&lcars_slot_0_empty_, &lcars_slot_1_empty_,
                                                     &lcars_slot_2_empty_, &lcars_slot_3_empty_};
    std::array<lv_subject_t*, kVisibleSlots> actives{&lcars_slot_0_active_, &lcars_slot_1_active_,
                                                     &lcars_slot_2_active_, &lcars_slot_3_active_};

    AmsBackend* backend = ams.get_backend();
    const int first = first_visible_slot(count, current);
    for (int v = 0; v < kVisibleSlots; ++v) {
        const int slot = first + v;
        SlotInfo info;
        info.status = SlotStatus::EMPTY;
        if (backend && slot < count) {
            info = backend->get_slot_info(slot);
        }
        const bool empty = slot >= count || slot_is_empty(info);
        lv_subject_set_string(texts[v], slot < count ? slot_label(slot, info).c_str() : "");
        lv_subject_set_int(colors[v], empty ? 0x404040 : static_cast<int>(info.color_rgb));
        lv_subject_set_int(empties[v], empty ? 1 : 0);
        lv_subject_set_int(actives[v], slot == current ? 1 : 0);
    }
}

void LcarsHomeController::refresh_header() {
    const char* name = lv_subject_get_string(printer_.get_active_printer_name_subject());
    lv_subject_set_string(&lcars_header_text_, header_text(name ? name : "").c_str());
}

void LcarsHomeController::register_callbacks() {
    lv_xml_register_event_cb(nullptr, "lcars_open_motion_cb",
                             [](lv_event_t*) { open_motion_controls(lv_screen_active()); });
    lv_xml_register_event_cb(nullptr, "lcars_open_temps_cb", [](lv_event_t*) {
        get_global_temp_graph_overlay().open(TempGraphOverlay::Mode::Nozzle, lv_screen_active());
    });
    lv_xml_register_event_cb(nullptr, "lcars_open_box_cb", [](lv_event_t*) { open_lcars_box(); });
    lv_xml_register_event_cb(nullptr, "lcars_open_filament_cb",
                             [](lv_event_t*) { nav::request_panel(PanelId::Filament); });
    lv_xml_register_event_cb(nullptr, "lcars_open_settings_cb",
                             [](lv_event_t*) { nav::request_panel(PanelId::Settings); });
    lv_xml_register_event_cb(nullptr, "lcars_open_print_cb",
                             [](lv_event_t*) { nav::request_panel(PanelId::PrintSelect); });
    // UPDATE pill: the stock update dialog (version, notes, Install); nothing
    // installs without its button.
    lv_xml_register_event_cb(nullptr, "lcars_update_cb",
                             [](lv_event_t*) { helix::ui::show_update_notification(); });
    lv_xml_register_event_cb(nullptr, "lcars_ps_home_cb",
                             [](lv_event_t*) { nav::request_panel(PanelId::Home); });
}

} // namespace helix::lcars
