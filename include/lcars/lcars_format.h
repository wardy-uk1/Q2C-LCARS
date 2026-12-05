// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

/// Pure formatting for the LCARS Home screen: stardate, temperature callouts and
/// the one-word printer state. No LVGL, so every rule here is testable on its own.

#include "print_lifecycle_state.h"

#include <string>

namespace helix::lcars {

/// The LCARS System setting (`/display/lcars_style`): which look Home and the
/// colour theme take. Off is stock HelixScreen.
enum class LcarsStyle { Century24 = 0, Century25 = 1, Off = 2 };

/// The printer's state as the LCARS footer names it.
enum class LcarsState { Ready, Heating, Printing, Paused, Error, Offline };

/// Year, two-digit day, dot, two-digit month: 2 Dec 2026 is "202602.12".
std::string format_stardate(int year, int month, int day);

/// "215°" at or without a target, "180/215°" while heating towards one, "---"
/// when the reading is unavailable. Temperatures are decidegrees Celsius.
std::string format_temp_callout(int temp_deci, int target_deci, bool available);

/// @param klippy_state a KlippyState value (klippy_state.h); SHUTDOWN and ERROR
///        read as Error, STARTUP as Offline
/// @param lifecycle the print lifecycle; Preparing counts as Printing
LcarsState derive_state(bool connected, int klippy_state, PrintState lifecycle,
                        bool any_heater_targeted);

/// Whether an overlay opened now takes the whole screen width instead of leaving
/// room for the nav bar: true while LCARS is on over Home (which has no nav bar),
/// for the print status overlay, which brings its own LCARS elbow menu, and for
/// anything opened over it (Tune, Temps), wherever the print was started from.
/// @param active_panel a PanelId value; @param overlay_name the overlay's widget name
/// @param over_print_status the print status overlay sits below this one
bool overlay_fills_screen(LcarsStyle style, int active_panel, const char* overlay_name,
                          bool over_print_status = false);

/// The footer word for @p s: "READY", "HEATING", ... (a translation key).
const char* state_label(LcarsState s);

} // namespace helix::lcars
