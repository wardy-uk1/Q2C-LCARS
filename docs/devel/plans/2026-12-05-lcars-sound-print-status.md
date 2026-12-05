# LCARS Sound Board, Chirps and Print Status Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Port the Pico USB sound board, the LCARS sound themes and an LCARS Print Status screen from the old `lcars-skin` branch onto `main`'s LCARS System.

**Architecture:** The sound backend and Pico firmware come over as they are (`git show <commit>:<path>`), hooked into `SoundManager`. `LcarsThemeSync` learns to apply a sound theme alongside the colour theme. A new `lcars_print_status` XML component, in `lcars_home`'s look, replaces the stock print body while `settings_lcars_style ne 2`.

**Tech Stack:** C++17, LVGL 9.5 + helix-xml, Catch2, Pico SDK (prebuilt `.uf2` only; not built here).

**Spec:** `docs/devel/plans/2026-12-05-lcars-sound-print-status-design.md`

## Global Constraints

- Source commits on `origin/lcars-skin`: `5d56365990` (sound board), `f2d999d08b` (sound themes, old print status).
- Sound themes: `lcars_24th_century` (style 0) and `lcars_25th_century` (style 1); Off (2) restores the remembered previous sound theme, else `default`.
- No Pico connected → sound selection exactly as today.
- Print Status menu: `01 PRINT` (non-tappable label in the elbow), `HOME`, `TEMPS`, `TUNE`; pills `PAUSE`/`RESUME` (bound to `print_control_primary_label`) and `STOP`, using `on_print_control_primary` / `on_print_control_stop` and their `print_control_*_enabled` subjects.
- 480x272; tappable controls ≥ 40 px tall; colours are theme tokens; the stock print body stays built.
- `CLAUDE.md` code standards; `make t F='[lcars]'` per task; one review and CI at the finish.

## Review Focus

1. Pico unplugged after start: writes fail quietly, no crash or log flood (Task 1 test).
2. Owner changed their sound theme while LCARS is on, then reboots: kept (Task 2 test).
3. Print Status opened while LCARS is Off: stock body shows, LCARS body hidden (Task 3 test).
4. A print with no layer data or no remaining-time estimate: labels show the existing placeholders, layout holds (Task 3 test).
5. Stop/Pause disabled states: pills follow `print_control_*_enabled` (Task 3 test).

---

### Task 1: Pico USB sound board

**Files:**
- Create (from `5d56365990`): `include/serial_tone_sound_backend.h`, `src/system/serial_tone_sound_backend.cpp`, `pico/**`, `docs/lcars/INSTALL-Q2C.md`, `docs/lcars/wiring.svg`, `docs/lcars/wiring.png`
- Modify: `src/system/sound_manager.cpp` (the backend-selection hook from `5d56365990`), `firmware/helixscreen-esp32/components/helixapp/app_srcs_excluded.txt` (Linux-only backend)
- Test: `tests/unit/test_serial_tone_sound_backend.cpp`

**Interfaces:**
- Produces: `SerialToneSoundBackend::find_device(const char* env_override, const std::string& by_id_dir) -> std::string`

- [ ] **Step 1: Failing tests** (`[lcars][sound]`): env override wins when set; a temp `by_id_dir` holding a symlink named `usb-Raspberry_Pi_Q2C-LCARS_Sound_E66138-if00` → that path; a dir with only other devices → `""`; a missing dir → `""`; `initialize("/nonexistent")` → false; after `initialize` on a pipe whose read end is closed, `set_tone(440,1,0.5)` and `silence()` do not crash.
- [ ] **Step 2: Run** `make t F='[sound]'` — FAIL (no such header).
- [ ] **Step 3: Port** the files from `5d56365990` as they are; add the INSTALL guide to `docs/devel/LCARS.md`'s key files table.
- [ ] **Step 4: Run** — PASS; hand-break the name match, see red, restore.
- [ ] **Step 5: Commit** `feat(sound): Pico USB sound board for the Q2C`

### Task 2: LCARS chirps follow LCARS System

**Files:**
- Create (from `f2d999d08b`): `assets/config/sounds/lcars_24th_century.json`, `lcars_25th_century.json`
- Modify: `include/lcars/lcars_theme_sync.h`, `src/ui/theme/lcars_theme_sync.cpp`
- Test: `tests/unit/test_lcars_theme_sync.cpp`

**Interfaces:**
- Produces: `std::string helix::lcars::sound_for_style(LcarsStyle s, const std::string& saved)` → `"lcars_24th_century"`, `"lcars_25th_century"`, or for Off `saved` unless empty or an LCARS sound (`"default"` then). `apply_style()` also sets the sound theme (remembered under `/display/lcars_prev_sound`) via `AudioSettingsManager::set_sound_theme` + `SoundManager::set_theme`, under the existing applied-style early return.

- [ ] **Step 1: Failing tests**: `sound_for_style` table; extend "only acts on a real style change" with sound: start `retro` → 24th gives `lcars_24th_century` → Off gives `retro` → owner picks `minimal` → re-apply Off keeps `minimal`.
- [ ] **Step 2: Run** `make t F='[lcars]'` — FAIL.
- [ ] **Step 3: Implement** in `lcars_theme_sync.cpp` beside the colour logic.
- [ ] **Step 4: Run** — PASS; hand-break, red, restore.
- [ ] **Step 5: Commit** `feat(lcars): chirps follow LCARS System`

### Task 3: LCARS Print Status

**Files:**
- Create: `ui_xml/components/lcars_print_status.xml`
- Modify: `ui_xml/print_status_panel.xml` (wrap the stock body in `ps_stock_wrap`, hidden when `settings_lcars_style ne 2`; add `lcars_print_status` hidden when `eq 2`), `ui_xml/app_layout.xml` (nav bar also hidden while the print status overlay is shown with LCARS on, if it does not already cover the bar — measure with `ctl geom` first), `src/ui/home/lcars_home_controller.cpp` (callbacks `lcars_ps_home_cb` → `nav::request_panel(PanelId::Home)`; TEMPS reuses `lcars_open_temps_cb`)
- Test: `tests/unit/test_lcars_print_status_layout.cpp`

**Interfaces:**
- Consumes: the registered elbow art (`lcars_<style>_elbow_top|bottom`), existing print subjects (`print_display_filename`, `print_progress_text`, `print_elapsed`, `print_remaining`, `print_status_layer_text`, `print_status_speed_text`, `ps_chip_nozzle_text`, `ps_chip_bed_text`, `print_control_*`).

- [ ] **Step 1: Failing tests** (480x272, both styles): named children `lcars_ps_menu`, `lcars_ps_header`, `lcars_ps_body`, `lcars_ps_footer`, `lcars_ps_primary_btn`, `lcars_ps_stop_btn` inside the screen; tappable blocks and pills ≥ 40 px; with style Off `lcars_print_status` hidden and `ps_stock_wrap` shown; `print_control_stop_enabled = 0` → stop pill gets `LV_STATE_DISABLED`; empty `print_status_layer_text` and `print_remaining` keep every child inside 480x272.
- [ ] **Step 2: Run** `make t F='[lcars]'` — FAIL.
- [ ] **Step 3: Write** the component in `lcars_home.xml`'s look (header: filename + progress %, body: progress bar, elapsed/remaining, layer, speed, nozzle/bed; footer: state light, PAUSE/RESUME and STOP pills).
- [ ] **Step 4: Run** — PASS; hand-break the Off rule, red, restore. Screenshot both styles mid-print (`HELIX_MOCK_AUTO_PRINT=1 --sim-speed 6`).
- [ ] **Step 5: Commit** `feat(lcars): LCARS Print Status`

### Task 4: Finish

- [ ] Translations for new strings in every locale (no new CJK glyphs); `scripts/quality-checks.sh` green; `docs/devel/LCARS.md` updated; delete both 2026-12-05 plan files.
- [ ] One whole-branch review; fix Critical/Important with tests; push; PR into `main`; watch CI to green.
