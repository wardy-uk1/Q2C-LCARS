// SPDX-License-Identifier: GPL-3.0-or-later

#include "klippy_state.h"
#include "lcars/lcars_format.h"
#include "print_lifecycle_state.h"

#include "../catch_amalgamated.hpp"

using namespace helix::lcars;

namespace {
constexpr int kReady = static_cast<int>(helix::KlippyState::READY);
constexpr int kStartup = static_cast<int>(helix::KlippyState::STARTUP);
constexpr int kShutdown = static_cast<int>(helix::KlippyState::SHUTDOWN);
constexpr int kKlippyError = static_cast<int>(helix::KlippyState::ERROR);
} // namespace

TEST_CASE("LCARS stardate is year, two-digit day, dot, two-digit month", "[lcars]") {
    REQUIRE(format_stardate(2026, 12, 2) == "202602.12");
    REQUIRE(format_stardate(2026, 11, 22) == "202622.11");
    REQUIRE(format_stardate(2027, 1, 31) == "202731.01");
}

TEST_CASE("LCARS header clock: stardate then 24-hour time", "[lcars]") {
    REQUIRE(format_stardate_line(2026, 12, 5, 15, 31) == "STARDATE 202605.12 · 15:31");
    REQUIRE(format_stardate_line(2027, 1, 31, 9, 5) == "STARDATE 202731.01 · 09:05");
    REQUIRE(format_stardate_line(2026, 6, 1, 0, 0) == "STARDATE 202601.06 · 00:00");
}

TEST_CASE("LCARS footer shows the most pressing Klipper message", "[lcars]") {
    // Klipper not running: its own reason, first line only.
    REQUIRE(klipper_message(kShutdown,
                            "Shutdown due to webhooks request\nOnce the underlying issue...",
                            "Filament runout", "Homing") == "Shutdown due to webhooks request");
    REQUIRE(klipper_message(kKlippyError, "", "", "Homing") == "Homing");
    // Running: a pause or error reason beats an M117 line.
    REQUIRE(klipper_message(kReady, "Shutdown due to webhooks request", "Filament runout",
                            "Homing") == "Filament runout");
    REQUIRE(klipper_message(kReady, "", "", "Homing") == "Homing");
    REQUIRE(klipper_message(kReady, "", nullptr, nullptr).empty());
}

TEST_CASE("LCARS temp callout shows current, target while heating, dashes when unavailable",
          "[lcars]") {
    REQUIRE(format_temp_callout(2150, 0, true) == "215°");
    REQUIRE(format_temp_callout(1804, 2150, true) == "180/215°");
    REQUIRE(format_temp_callout(2150, 2150, true) == "215°");
    REQUIRE(format_temp_callout(2148, 2150, true) == "215°");
    REQUIRE(format_temp_callout(2150, 0, false) == "---");
}

TEST_CASE("LCARS state derivation", "[lcars]") {
    REQUIRE(derive_state(false, kReady, PrintState::Idle, false) == LcarsState::Offline);
    REQUIRE(derive_state(true, kStartup, PrintState::Idle, false) == LcarsState::Offline);
    REQUIRE(derive_state(true, kReady, PrintState::Idle, false) == LcarsState::Ready);
    REQUIRE(derive_state(true, kReady, PrintState::Complete, false) == LcarsState::Ready);
    REQUIRE(derive_state(true, kReady, PrintState::Cancelled, false) == LcarsState::Ready);
    REQUIRE(derive_state(true, kReady, PrintState::Idle, true) == LcarsState::Heating);
    REQUIRE(derive_state(true, kReady, PrintState::Preparing, true) == LcarsState::Printing);
    REQUIRE(derive_state(true, kReady, PrintState::Printing, true) == LcarsState::Printing);
    REQUIRE(derive_state(true, kReady, PrintState::Paused, true) == LcarsState::Paused);
    REQUIRE(derive_state(true, kReady, PrintState::Error, false) == LcarsState::Error);
}

TEST_CASE("LCARS shows ERROR, not OFFLINE, for a Klipper shutdown or error", "[lcars]") {
    REQUIRE(derive_state(true, kShutdown, PrintState::Idle, false) == LcarsState::Error);
    REQUIRE(derive_state(true, kKlippyError, PrintState::Idle, false) == LcarsState::Error);
    // Disconnected still wins: nothing is known about Klipper then.
    REQUIRE(derive_state(false, kShutdown, PrintState::Idle, false) == LcarsState::Offline);
}

TEST_CASE("LCARS state labels", "[lcars]") {
    REQUIRE(std::string(state_label(LcarsState::Ready)) == "READY");
    REQUIRE(std::string(state_label(LcarsState::Heating)) == "HEATING");
    REQUIRE(std::string(state_label(LcarsState::Printing)) == "PRINTING");
    REQUIRE(std::string(state_label(LcarsState::Paused)) == "PAUSED");
    REQUIRE(std::string(state_label(LcarsState::Error)) == "ERROR");
    REQUIRE(std::string(state_label(LcarsState::Offline)) == "OFFLINE");
}
