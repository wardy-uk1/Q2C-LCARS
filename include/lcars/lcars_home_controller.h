// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

/// Feeds the LCARS Home screen (ui_xml/lcars_home.xml): formatted temperatures,
/// printer state, stardate, header, QIDI Box slots, and the menu/PRINT callbacks.

#include "ams_types.h"
#include "core/observer_guard.h"
#include "core/subject.h"
#include "core/timer_guard.h"
#include "lcars/lcars_format.h"
#include "subject_managed_panel.h"

#include <array>
#include <string>

namespace helix {
class PrinterState;
}

namespace helix::lcars {

/// Slots shown at once: one QIDI Box.
inline constexpr int kVisibleSlots = 4;

/// Start index (a multiple of kVisibleSlots) of the box holding @p current_slot,
/// or 0 when no slot is active or the slot is out of range.
int first_visible_slot(int slot_count, int current_slot);

/// "+N" for the slots beyond the first box, "" when everything fits.
std::string box_more_text(int slot_count);

/// "1 PLA", "4 ----" when empty, "2 ???" with no material; material cut to 6 chars.
std::string slot_label(int slot_index, const SlotInfo& slot);

bool slot_is_empty(const SlotInfo& slot);

/// Printer name uppercased + " - OPS STATUS"; "PRINTER" when unnamed.
std::string header_text(const std::string& printer_name);

class LcarsHomeController {
  public:
    explicit LcarsHomeController(PrinterState& printer);
    ~LcarsHomeController();
    LcarsHomeController(const LcarsHomeController&) = delete;
    LcarsHomeController& operator=(const LcarsHomeController&) = delete;

    /// Register every lcars_* subject in the XML scope. Idempotent.
    void init_subjects();
    void deinit_subjects();

    /// Start observing printer, AMS and clock; refreshes every subject now.
    void attach();
    void detach();

    /// Set the stardate and time shown (attach() also refreshes them from the
    /// clock each minute).
    void set_date_time(int year, int month, int day, int hour, int minute);

    /// Register lcars_open_*_cb with the XML engine. Idempotent.
    static void register_callbacks();

  private:
    void refresh_temps_and_state();
    void refresh_slots();
    void refresh_header();
    void refresh_message();
    void refresh_date_from_clock();

    PrinterState& printer_;
    bool initialized_ = false;
    SubjectManager subjects_;

    helix::Subject lcars_header_text_{};
    char lcars_header_text_buf_[64] = {};
    helix::Subject lcars_noz_text_{};
    char lcars_noz_text_buf_[16] = {};
    helix::Subject lcars_bed_text_{};
    char lcars_bed_text_buf_[16] = {};
    helix::Subject lcars_chm_text_{};
    char lcars_chm_text_buf_[16] = {};
    helix::Subject lcars_state_text_{};
    char lcars_state_text_buf_[24] = {};
    helix::Subject lcars_stardate_text_{};
    char lcars_stardate_text_buf_[40] = {}; // "STARDATE 202605.12 · 15:31"
    helix::Subject lcars_message_text_{};
    char lcars_message_text_buf_[128] = {};
    helix::Subject lcars_box_more_text_{};
    char lcars_box_more_text_buf_[8] = {};
    helix::Subject lcars_state_{};
    helix::Subject lcars_has_box_{};
    helix::Subject lcars_has_chamber_{};

    helix::Subject lcars_slot_0_text_{};
    char lcars_slot_0_text_buf_[16] = {};
    helix::Subject lcars_slot_1_text_{};
    char lcars_slot_1_text_buf_[16] = {};
    helix::Subject lcars_slot_2_text_{};
    char lcars_slot_2_text_buf_[16] = {};
    helix::Subject lcars_slot_3_text_{};
    char lcars_slot_3_text_buf_[16] = {};
    helix::Subject lcars_slot_0_color_{};
    helix::Subject lcars_slot_1_color_{};
    helix::Subject lcars_slot_2_color_{};
    helix::Subject lcars_slot_3_color_{};
    helix::Subject lcars_slot_0_empty_{};
    helix::Subject lcars_slot_1_empty_{};
    helix::Subject lcars_slot_2_empty_{};
    helix::Subject lcars_slot_3_empty_{};
    helix::Subject lcars_slot_0_active_{};
    helix::Subject lcars_slot_1_active_{};
    helix::Subject lcars_slot_2_active_{};
    helix::Subject lcars_slot_3_active_{};

    std::array<ObserverGuard, 17> observers_{};
    ui::LvglTimerGuard clock_timer_{};
};

} // namespace helix::lcars
