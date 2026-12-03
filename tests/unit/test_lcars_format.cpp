// SPDX-License-Identifier: GPL-3.0-or-later

#include "lcars/lcars_format.h"
#include "printer_state.h"

#include "../catch_amalgamated.hpp"

using namespace helix::lcars;
using helix::PrintJobState;

namespace {
constexpr int kStandby = static_cast<int>(PrintJobState::STANDBY);
constexpr int kPrinting = static_cast<int>(PrintJobState::PRINTING);
constexpr int kPaused = static_cast<int>(PrintJobState::PAUSED);
constexpr int kComplete = static_cast<int>(PrintJobState::COMPLETE);
constexpr int kError = static_cast<int>(PrintJobState::ERROR);
} // namespace

TEST_CASE("LCARS stardate is year, two-digit day, dot, two-digit month", "[lcars]") {
    REQUIRE(format_stardate(2026, 12, 2) == "202602.12");
    REQUIRE(format_stardate(2026, 11, 22) == "202622.11");
    REQUIRE(format_stardate(2027, 1, 31) == "202731.01");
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
    REQUIRE(derive_state(false, false, kStandby, false) == LcarsState::Offline);
    REQUIRE(derive_state(true, false, kStandby, false) == LcarsState::Offline);
    REQUIRE(derive_state(true, true, kStandby, false) == LcarsState::Ready);
    REQUIRE(derive_state(true, true, kComplete, false) == LcarsState::Ready);
    REQUIRE(derive_state(true, true, kStandby, true) == LcarsState::Heating);
    REQUIRE(derive_state(true, true, kPrinting, true) == LcarsState::Printing);
    REQUIRE(derive_state(true, true, kPaused, true) == LcarsState::Paused);
    REQUIRE(derive_state(true, true, kError, false) == LcarsState::Error);
}

TEST_CASE("LCARS state labels", "[lcars]") {
    REQUIRE(std::string(state_label(LcarsState::Ready)) == "READY");
    REQUIRE(std::string(state_label(LcarsState::Heating)) == "HEATING");
    REQUIRE(std::string(state_label(LcarsState::Printing)) == "PRINTING");
    REQUIRE(std::string(state_label(LcarsState::Paused)) == "PAUSED");
    REQUIRE(std::string(state_label(LcarsState::Error)) == "ERROR");
    REQUIRE(std::string(state_label(LcarsState::Offline)) == "OFFLINE");
}
