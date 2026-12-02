# LCARS Home Screen Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A fixed LCARS Home panel for the QIDI Q2's 480x272 screen in 24th and 25th Century styles, switched live by an "LCARS System" setting (24th / 25th / Off).

**Architecture:** A new XML component `lcars_home` plus a `LcarsHomeController` that owns its display subjects (formatted temps, state, stardate, QIDI Box slots) and menu callbacks. `HomePanel` shows it in place of the tile carousel when the style is not Off. A `lcars_style` display setting drives the component variant, the matching colour theme and the art set.

**Tech Stack:** C++17, LVGL 9.5 + helix-xml, Catch2, spdlog, bats-free (no installer changes).

**Spec:** `docs/devel/plans/2026-12-02-lcars-home-design.md`

## Global Constraints

- Target screen 480x272 landscape (micro tier); touch targets ≥ 40 px tall.
- Setting values: `0` = 24th Century (default), `1` = 25th Century, `2` = Off. Key `/display/lcars_style`, subject `settings_lcars_style`.
- Stardate: year + two-digit day + `.` + two-digit month (2 Dec 2026 → `202602.12`).
- Menu blocks, top to bottom: `01 STATUS` (current), `02 MOTION`, `03 TEMPS`, `04 FILAMENT`, `05 CONFIG`. Main pill: `PRINT`.
- States shown: `READY`, `HEATING`, `PRINTING`, `PAUSED`, `ERROR`, `OFFLINE`.
- Off restores stock HelixScreen Home and the theme the owner had before LCARS.
- No Star Trek fonts, logos or screen captures; art is drawn in-repo as SVG.
- Code standards from `CLAUDE.md`: spdlog, `observe<>()`, `lv_obj_find_by_name`, SPDX headers, `kCamelCase` constants, temps read from `PrinterTemperatureState` subjects (decidegrees), QIDI Box via `AmsState`.
- User-visible strings go through the translation system (`docs/devel/TRANSLATION_SYSTEM.md`).
- Verification cadence per `CLAUDE.md`: `make t F='[lcars]'` after each task; one screenshot per style and one `make land-gate` at the finish.

## Review Focus

1. **No QIDI Box** (`ams_slot_count` = 0): right column hidden, drawing centred — test in Task 4.
2. **Printer disconnected / Klippy not ready**: state `OFFLINE`, every temp `---` — test in Task 3.
3. **More than 4 slots (chained boxes)**: show the box holding the active slot plus `+N` — test in Task 3.
4. **Switching style while another screen or overlay is open**: no crash; Home rebuilds on next show — test in Task 5.
5. **Off after a custom theme**: the owner's previous theme comes back, not the default — test in Task 2.

---

### Task 1: Stardate and display formatting

**Files:**
- Create: `include/lcars/lcars_format.h`, `src/ui/home/lcars_format.cpp`
- Test: `tests/unit/test_lcars_format.cpp`

**Interfaces:**
- Produces (namespace `helix::lcars`):
  - `std::string format_stardate(int year, int month, int day);`
  - `std::string format_temp_callout(int temp_deci, int target_deci, bool available);`
  - `enum class LcarsState { Ready, Heating, Printing, Paused, Error, Offline };`
  - `LcarsState derive_state(bool connected, bool klippy_ready, int print_state, bool any_heater_targeted);` (`print_state` is the existing print-state enum value)
  - `const char* state_label(LcarsState s);` (untranslated key; caller translates)

- [ ] **Step 1: Write the failing tests** (`[lcars]` tag)

```cpp
TEST_CASE("stardate is year, two-digit day, dot, two-digit month", "[lcars]") {
    REQUIRE(format_stardate(2026, 12, 2) == "202602.12");
    REQUIRE(format_stardate(2026, 11, 22) == "202622.11");
}
TEST_CASE("temp callout", "[lcars]") {
    REQUIRE(format_temp_callout(2150, 0, true) == "215°");
    REQUIRE(format_temp_callout(1804, 2150, true) == "180/215°");
    REQUIRE(format_temp_callout(2150, 2150, true) == "215°");   // at target: no slash
    REQUIRE(format_temp_callout(2150, 0, false) == "---");
}
TEST_CASE("state derivation", "[lcars]") {
    REQUIRE(derive_state(false, false, 0, false) == LcarsState::Offline);
    REQUIRE(derive_state(true, false, 0, false) == LcarsState::Offline);
    REQUIRE(derive_state(true, true, kIdle, false) == LcarsState::Ready);
    REQUIRE(derive_state(true, true, kIdle, true) == LcarsState::Heating);
    REQUIRE(derive_state(true, true, kPrinting, true) == LcarsState::Printing);
    REQUIRE(derive_state(true, true, kPaused, true) == LcarsState::Paused);
    REQUIRE(derive_state(true, true, kError, false) == LcarsState::Error);
}
```
(`kIdle` etc. are the existing print-state enum values; use the real names.)

- [ ] **Step 2: Run** `make t F='[lcars]'` — Expected: FAIL (undefined symbols).
- [ ] **Step 3: Implement** the five declarations above. Rounding: `lround(deci / 10.0)`; "at target" means rounded values equal.
- [ ] **Step 4: Run** `make t F='[lcars]'` — Expected: PASS. Break one assertion's value by hand, see red, restore.
- [ ] **Step 5: Commit** `feat(lcars): stardate, temp callout and state formatting`

---

### Task 2: LCARS System setting and theme sync

**Files:**
- Modify: `src/system/display_settings_manager.cpp` (table at `kDisplaySettings`), `include/display_settings_manager.h`
- Create: `assets/config/themes/defaults/lcars-24th.json`, `assets/config/themes/defaults/lcars-25th.json`, `include/lcars/lcars_theme_sync.h`, `src/ui/theme/lcars_theme_sync.cpp`
- Test: `tests/unit/test_display_settings_manager.cpp`, `tests/unit/test_lcars_theme_sync.cpp`

**Interfaces:**
- Produces:
  - `enum class LcarsStyle { Century24 = 0, Century25 = 1, Off = 2 };` in `include/lcars/lcars_format.h`
  - `DisplaySettingsManager::get_lcars_style() const -> LcarsStyle`, `set_lcars_style(LcarsStyle)`; XML subject `settings_lcars_style`
  - `std::string helix::lcars::theme_for_style(LcarsStyle s, const std::string& saved_theme);` returns `"lcars-24th"`, `"lcars-25th"`, or `saved_theme` for Off
  - `void helix::lcars::LcarsThemeSync::attach();` observes `settings_lcars_style`, stores the non-LCARS theme under `/display/lcars_prev_theme` the first time LCARS turns on, and applies the result live with `theme_manager_apply_theme`.

- [ ] **Step 1: Write failing tests**: default style is `Century24`; set/get round-trips and persists; out-of-range clamps to `[0,2]`. `theme_for_style(Century25, "nord") == "lcars-25th"`; `theme_for_style(Off, "nord") == "nord"`; `theme_for_style(Off, "") == "helixscreen"`.
- [ ] **Step 2: Run** `make t F='[lcars],[display_settings]'` — FAIL.
- [ ] **Step 3: Implement.** Row: `{"settings_lcars_style", "/display/lcars_style", Scope::Global, true, 0, 0, 2, "lcars_style"}` (match the table's field order). Themes follow `THEME_CONTRIBUTOR_GUIDE.md`; dark palette only, `border_radius_size` large for 24th, small for 25th.
  - 24th palette: `screen_bg #000000`, `card_bg #000000`, `primary #FF9966`, `secondary #CC99CC`, `tertiary #9999FF`, `info #99CCFF`, `warning #FFCC66`, `danger #CC6666`, `text #FF9966`.
  - 25th palette: `screen_bg #05070D`, `card_bg #0B1220`, `primary #5B8FD9`, `secondary #8FA8C8`, `tertiary #C9A25E`, `info #6FB7E6`, `warning #E0B050`, `danger #D0574E`, `text #D6E2F0`.
- [ ] **Step 4: Run** tags — PASS; hand-break one, see red, restore.
- [ ] **Step 5: Commit** `feat(lcars): LCARS System setting and matching colour themes`

---

### Task 3: LcarsHomeController (subjects, slots, callbacks)

**Files:**
- Create: `include/lcars/lcars_home_controller.h`, `src/ui/home/lcars_home_controller.cpp`
- Test: `tests/unit/test_lcars_home_controller.cpp`

**Interfaces:**
- Consumes: Task 1 formatters; `PrinterTemperatureState` subjects (`get_active_extruder_temp_subject`, `..._target_subject`, `get_bed_temp_subject`, `get_bed_target_subject`, `get_chamber_temp_subject`, `get_chamber_target_subject`); `printer_has_chamber_sensor`; connection/klippy subjects (as `NavigationManager::is_printer_connected` reads them); `AmsState` slot count, current slot, `get_slot_color_subject(i)`, slot material via the backend's `get_slot_info(i)`.
- Produces (XML subjects, all registered by `init_subjects()`):
  - strings `lcars_header_text` (printer name uppercased + ` ▸ OPS STATUS`), `lcars_noz_text`, `lcars_bed_text`, `lcars_chm_text`, `lcars_state_text`, `lcars_stardate_text`, `lcars_box_more_text` (`""` or `"+N"`)
  - ints `lcars_state` (LcarsState), `lcars_has_box` (0/1), `lcars_has_chamber` (0/1)
  - per visible slot `i` in 0..3: string `lcars_slot_<i>_text` (`"1 PLA"`, `"4 ----"` when empty), int `lcars_slot_<i>_color` (RGB), int `lcars_slot_<i>_empty`, int `lcars_slot_<i>_active`
  - event callbacks: `lcars_open_motion_cb`, `lcars_open_temps_cb`, `lcars_open_filament_cb`, `lcars_open_settings_cb`, `lcars_open_print_cb`
- Pure helper (tested): `int helix::lcars::first_visible_slot(int slot_count, int current_slot);` returns the start index (multiple of 4) of the box holding `current_slot`, or 0 when none is active.

- [ ] **Step 1: Write failing tests**: with a mock printer, nozzle 215.0°C → `lcars_noz_text == "215°"`; disconnect → all three `"---"` and `lcars_state_text` is the OFFLINE label; `ams_slot_count = 0` → `lcars_has_box == 0`; 8 slots, current 5 → `first_visible_slot(8,5) == 4` and `lcars_box_more_text == "+4"`; `first_visible_slot(4,-1) == 0`; no chamber sensor → `lcars_has_chamber == 0`. `lcars_header_text` for printer name "Qidi Q2" == `"QIDI Q2 ▸ OPS STATUS"`. Stardate from an injected clock date of 2026-12-02 → `"202602.12"` (use the codebase's simulated clock).
- [ ] **Step 2: Run** `make t F='[lcars]'` — FAIL.
- [ ] **Step 3: Implement.** Observers via `observe<int>()`; all LVGL writes on the main thread; stardate refreshes on the existing minute tick the clock widget uses. Callbacks: motion → `open_motion_controls(parent_screen)`; temps → `get_global_temp_graph_overlay().open(TempGraphOverlay::Mode::Nozzle, parent_screen)`; filament → `NavigationManager::instance().set_active(PanelId::Filament)`; settings → `set_active(PanelId::Settings)`; print → `set_active(PanelId::PrintSelect)`.
- [ ] **Step 4: Run** tags — PASS; hand-break, red, restore.
- [ ] **Step 5: Commit** `feat(lcars): home controller with temps, state, stardate and QIDI Box slots`

---

### Task 4: Art and the `lcars_home` XML component

**Files:**
- Create: `assets/images/lcars/24th/{elbow_top,elbow_bottom,printer_q2}.svg`, `assets/images/lcars/25th/{same}.svg`, `ui_xml/lcars_home.xml`
- Modify: the image list `scripts/regen_images.sh` reads (see `docs/devel/PRE_RENDERED_IMAGES.md`); translation YAML for the labels
- Test: `tests/unit/test_lcars_home_controller.cpp` (layout cases), screenshots

**Interfaces:**
- Consumes: every Task 3 subject and callback; `settings_lcars_style`.
- Produces: component `lcars_home` (root name `lcars_home`), children named `lcars_menu`, `lcars_header`, `lcars_drawing`, `lcars_box`, `lcars_footer`, `lcars_print_btn`.

- [ ] **Step 1: Draw the SVGs.** Elbow: quarter-round outer radius 36 px (24th) / 20 px (25th), bar thickness 28 px / 14 px, sized to stretch vertically by slicing (straight run is a separate flat rectangle in XML). Printer drawing: front view of an enclosed cube printer with door, toolhead and bed, ~180x150 px, single stroke colour per style; three callout leader lines ending where the NOZ/BED/CHM labels sit. Original geometry only.
- [ ] **Step 2: Run** `make regen-images` — Expected: `.bin` files for all six images, no errors.
- [ ] **Step 3: Write the failing layout tests**: create `lcars_home` at 480x272 in the UI test harness; `lcars_box` hidden when `lcars_has_box == 0` and `lcars_drawing` horizontally centred then; every child of `lcars_menu` and `lcars_print_btn` has height ≥ 40; nothing overflows 480x272 (`lv_obj_get_coords` within screen) in both styles.
- [ ] **Step 4: Run** `make t F='[lcars]'` — FAIL.
- [ ] **Step 5: Write `ui_xml/lcars_home.xml`** to the design sketch: left column 104 px wide (menu blocks with two-digit numbers), header bar 28 px with `lcars_header_text` and `lcars_stardate_text` right-aligned, centre drawing with callouts bound to the temp texts (CHM hidden by `lcars_has_chamber`), right column 132 px for four slot pills plus `+N`, footer bar with state light (colour per `lcars_state`) and `PRINT` pill. Style variants via `<bind_style_if cond="settings_lcars_style eq 1">`; art source chosen by the same condition. Uppercase translated labels.
- [ ] **Step 6: Run** tags — PASS; hand-break the hidden-box rule, red, restore.
- [ ] **Step 7: Commit** `feat(lcars): LCARS Home layout and original art for both styles`

---

### Task 5: Wire into HomePanel, navbar and Settings

**Files:**
- Modify: `include/ui_panel_home.h`, `src/ui/home/ui_panel_home.cpp`, the Display settings XML (find the row list holding `settings_time_format`), translation YAML
- Test: `tests/unit/test_lcars_home_controller.cpp` (integration cases), `scripts/screenshot-recipes.sh`

**Interfaces:**
- Consumes: Tasks 2–4.
- Produces: `HomePanel::apply_lcars_style(LcarsStyle)`; screenshot tokens `lcars-home-24th`, `lcars-home-25th`.

- [ ] **Step 1: Write failing tests**: style 24th → `lcars_home` exists and `carousel_host` hidden; set Off → `lcars_home` deleted and `carousel_host` shown; switch 24th→25th while Settings is the active panel → no crash, and on returning Home the 25th variant is showing; navbar hidden while Home is active with LCARS on, shown on any other panel and with Off.
- [ ] **Step 2: Run** `make t F='[lcars]'` — FAIL.
- [ ] **Step 3: Implement.** `HomePanel::setup` and `repopulate` call `apply_lcars_style(current)`; observe `settings_lcars_style` with `observe<int>()` and rebuild on change (deferred via `ui_queue_update` if Home is not active). Hide the navbar through the existing mechanism behind `settings_keep_navbar_visible`, restoring it in `on_deactivating`. Add a dropdown row "LCARS System" (`24th Century\n25th Century\nOff`) bound to `settings_lcars_style` in Display settings. Start `LcarsThemeSync::attach()` at app init after settings load.
- [ ] **Step 4: Run** tags — PASS; hand-break navbar restore, red, restore.
- [ ] **Step 5: Add screenshot recipes** for both tokens (`ctl set_value settings_lcars_style N`, `ctl navigate home`) and capture both with `-s micro` (480x272) with `--test`. Check by eye: no clipping, readable text.
- [ ] **Step 6: Commit** `feat(lcars): show LCARS Home by style, hide navbar, add LCARS System setting`

---

### Task 6: Finish

- [ ] **Step 1:** Update `README.md` Q2C-LCARS status line; add `docs/devel/LCARS.md` (overview, key files table, adding a style) and index it in `docs/devel/CLAUDE.md`; delete both `2026-12-02-lcars-home*` plan files.
- [ ] **Step 2:** One review of the whole branch; `make land-gate` once.
- [ ] **Step 3:** Open a pull request into `main` with both screenshots; tag a beta (`v0.1.0-beta.1`) after merge so `lcars-release.yml` builds an installable package for on-printer testing.
