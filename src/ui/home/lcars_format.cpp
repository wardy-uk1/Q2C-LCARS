// SPDX-License-Identifier: GPL-3.0-or-later

#include "lcars/lcars_format.h"

#include "ui_nav.h"

#include "display_numbering.h"
#include "klippy_state.h"

#include <cmath>
#include <cstdio>

namespace helix::lcars {

std::string format_stardate(int year, int month, int day) {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%d%02d.%02d", year, day, month);
    return buf;
}

std::string format_temp_callout(int temp_deci, int target_deci, bool available) {
    if (!available) {
        return "---";
    }
    const long temp = std::lround(temp_deci / 10.0);
    const long target = std::lround(target_deci / 10.0);
    char buf[24];
    if (target > 0 && target != temp) {
        std::snprintf(buf, sizeof(buf), "%ld/%ld\xC2\xB0", temp, target);
    } else {
        std::snprintf(buf, sizeof(buf), "%ld\xC2\xB0", temp);
    }
    return buf;
}

LcarsState derive_state(bool connected, int klippy_state, PrintState lifecycle,
                        bool any_heater_targeted) {
    if (!connected) {
        return LcarsState::Offline;
    }
    switch (static_cast<KlippyState>(klippy_state)) {
    case KlippyState::READY:
        break;
    case KlippyState::SHUTDOWN:
    case KlippyState::ERROR:
        return LcarsState::Error;
    default:
        return LcarsState::Offline;
    }
    switch (lifecycle) {
    case PrintState::Preparing:
    case PrintState::Printing:
        return LcarsState::Printing;
    case PrintState::Paused:
        return LcarsState::Paused;
    case PrintState::Error:
        return LcarsState::Error;
    default:
        return any_heater_targeted ? LcarsState::Heating : LcarsState::Ready;
    }
}

OverlayFit overlay_fit(LcarsStyle style, int active_panel, const char* overlay_name,
                       bool over_print_status) {
    (void)active_panel;
    if (style == LcarsStyle::Off) {
        return OverlayFit::Stock;
    }
    const bool is_print_status =
        overlay_name != nullptr && std::string(overlay_name) == "print_status_panel";
    if (is_print_status || over_print_status) {
        return OverlayFit::FullScreen;
    }
    return OverlayFit::BesideSidebar;
}

int sidebar_block_for(int active_panel, const char* top_overlay) {
    const std::string top = top_overlay ? top_overlay : "";
    if (top == "motion_panel") {
        return 2;
    }
    if (top == "temp_graph_overlay") {
        return 3;
    }
    if (top == "lcars_box_overlay") {
        return 5;
    }
    if (!top.empty()) {
        return 0;
    }
    if (active_panel == static_cast<int>(PanelId::Filament)) {
        return 4;
    }
    if (active_panel == static_cast<int>(PanelId::Settings)) {
        return 6;
    }
    return 0;
}

bool sidebar_visible(LcarsStyle style, bool portrait, int active_panel, const char* top_overlay,
                     bool print_status_open) {
    if (style == LcarsStyle::Off || portrait || print_status_open) {
        return false;
    }
    const bool overlay_open = top_overlay != nullptr && top_overlay[0] != '\0';
    return active_panel != static_cast<int>(PanelId::Home) || overlay_open;
}

std::string box_slot_title(int slot) {
    return "SLOT " + std::to_string(ui::lane_number(slot));
}

int box_page_first(int slot) {
    return slot < 0 ? 0 : (slot / kBoxSlotsPerPage) * kBoxSlotsPerPage;
}

int box_next_page_slot(int slot, int slot_count) {
    if (slot_count <= kBoxSlotsPerPage) {
        return slot;
    }
    const int next = box_page_first(slot) + kBoxSlotsPerPage;
    return next < slot_count ? next : 0;
}

const char* state_label(LcarsState s) {
    switch (s) {
    case LcarsState::Ready:
        return "READY";
    case LcarsState::Heating:
        return "HEATING";
    case LcarsState::Printing:
        return "PRINTING";
    case LcarsState::Paused:
        return "PAUSED";
    case LcarsState::Error:
        return "ERROR";
    case LcarsState::Offline:
        return "OFFLINE";
    }
    return "OFFLINE";
}

std::string format_stardate_line(int year, int month, int day, int hour, int minute) {
    char clock[8];
    std::snprintf(clock, sizeof(clock), "%02d:%02d", hour, minute);
    return "STARDATE " + format_stardate(year, month, day) + " \u00b7 " + clock;
}

std::string klipper_message(int klippy_state, const std::string& klippy_message,
                            const char* print_message, const char* display_message) {
    const auto state = static_cast<KlippyState>(klippy_state);
    if (state != KlippyState::READY && !klippy_message.empty()) {
        return klippy_message.substr(0, klippy_message.find('\n'));
    }
    if (print_message != nullptr && print_message[0] != '\0') {
        return print_message;
    }
    if (display_message != nullptr && display_message[0] != '\0') {
        return display_message;
    }
    return "";
}

} // namespace helix::lcars
