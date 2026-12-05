// SPDX-License-Identifier: GPL-3.0-or-later

#include "lcars/lcars_format.h"

#include "ui_nav.h"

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

bool overlay_fills_screen(LcarsStyle style, int active_panel, const char* overlay_name,
                          bool over_print_status) {
    if (style == LcarsStyle::Off) {
        return false;
    }
    if (active_panel == static_cast<int>(PanelId::Home) || over_print_status) {
        return true;
    }
    return overlay_name != nullptr && std::string(overlay_name) == "print_status_panel";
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

} // namespace helix::lcars
