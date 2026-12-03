// SPDX-License-Identifier: GPL-3.0-or-later

#include "lcars/lcars_format.h"

#include "printer_state.h"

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

LcarsState derive_state(bool connected, bool klippy_ready, int print_state,
                        bool any_heater_targeted) {
    if (!connected || !klippy_ready) {
        return LcarsState::Offline;
    }
    switch (static_cast<PrintJobState>(print_state)) {
    case PrintJobState::PRINTING:
        return LcarsState::Printing;
    case PrintJobState::PAUSED:
        return LcarsState::Paused;
    case PrintJobState::ERROR:
        return LcarsState::Error;
    default:
        return any_heater_targeted ? LcarsState::Heating : LcarsState::Ready;
    }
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
