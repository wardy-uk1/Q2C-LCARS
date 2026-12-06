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

/// The header clock: "STARDATE 202605.12 · 15:31" (24-hour time).
std::string format_stardate_line(int year, int month, int day, int hour, int minute);

/// The footer's message line: Klipper's own reason while it is not running
/// (first line only), else a print's pause or error reason, else the M117
/// display message, else empty. Null strings count as empty.
/// @param klippy_state a KlippyState value (klippy_state.h)
std::string klipper_message(int klippy_state, const std::string& klippy_message,
                            const char* print_message, const char* display_message);

/// "215°" at or without a target, "180/215°" while heating towards one, "---"
/// when the reading is unavailable. Temperatures are decidegrees Celsius.
std::string format_temp_callout(int temp_deci, int target_deci, bool available);

/// @param klippy_state a KlippyState value (klippy_state.h); SHUTDOWN and ERROR
///        read as Error, STARTUP as Offline
/// @param lifecycle the print lifecycle; Preparing counts as Printing
LcarsState derive_state(bool connected, int klippy_state, PrintState lifecycle,
                        bool any_heater_targeted);

/// Width of the LCARS sidebar column, gap included: what it leaves the
/// screens beside it is the screen width minus this.
inline constexpr int kSidebarWidth = 142;

/// How an overlay opened now is sized.
enum class OverlayFit {
    Stock,         ///< LCARS Off: beside the stock nav bar
    FullScreen,    ///< LCARS Print Status, and what opens over it (Tune, Temps)
    BesideSidebar, ///< everything else: right of the LCARS sidebar
};

/// @param active_panel a PanelId value; @param overlay_name the overlay's widget name
/// @param over_print_status the print status overlay sits below this one
OverlayFit overlay_fit(LcarsStyle style, int active_panel, const char* overlay_name,
                       bool over_print_status = false);

/// The LCARS menu block of the screen showing (2 MOTION, 3 TEMPS, 4 FILAMENT,
/// 5 BOX, 6 CONFIG), or 0 for a screen with none. The top overlay wins over the panel.
/// @param active_panel a PanelId value; @param top_overlay its widget name, or ""
int sidebar_block_for(int active_panel, const char* top_overlay);

/// Whether the LCARS sidebar shows: LCARS on, landscape, and anywhere but plain
/// Home (which has its own menu) and Print Status (which brings its own).
bool sidebar_visible(LcarsStyle style, bool portrait, int active_panel, const char* top_overlay,
                     bool print_status_open);

/// Slots the LCARS Box screen shows at once: one QIDI Box.
inline constexpr int kBoxSlotsPerPage = 4;

/// "SLOT 3" for storage index 2 (lane numbering as everywhere else).
std::string box_slot_title(int slot);

/// The first slot of the page (box) that holds @p slot.
int box_page_first(int slot);

/// The slot NEXT BOX selects: the next box's first slot, wrapping to the
/// first box; @p slot itself when there is only one box.
int box_next_page_slot(int slot, int slot_count);

/// The footer word for @p s: "READY", "HEATING", ... (a translation key).
const char* state_label(LcarsState s);

} // namespace helix::lcars
