# LCARS Home (Q2C-LCARS)

Q2C-LCARS replaces HelixScreen's tile-grid Home with a fixed LCARS display drawn for the
QIDI Q2's 480x272 screen. One setting, **LCARS System**, picks the look:

| Value | Name | What it does |
|-------|------|--------------|
| 0 | 24th Century (default) | LCARS Home and Print Status, `lcars-24th` colour theme and chirps, thick bars and elbows |
| 1 | 25th Century | LCARS Home and Print Status, `lcars-25th` colour theme and chirps, thin bars |
| 2 | Off | Stock HelixScreen Home and Print Status, and the theme and sounds the owner had before LCARS |

Every other screen keeps its HelixScreen layout and takes the LCARS colours from the theme.

## Key files

| File | Role |
|------|------|
| `ui_xml/lcars_home.xml` | The layout: elbow menu, header with stardate, printer drawing with callouts, filament slots, footer with state and PRINT |
| `ui_xml/home_panel.xml` | Shows `lcars_home` or the tile grid (`home_grid_wrap`) by `settings_lcars_style` |
| `ui_xml/app_layout.xml` | Hides the nav bar while LCARS is on; `lcars_sidebar_gap` keeps 142px free beside every panel but Home |
| `ui_xml/components/lcars_sidebar.xml`, `src/ui/home/lcars_sidebar.cpp` | The LCARS sidebar beside every screen opened from LCARS Home (top layer), current block outlined |
| `ui_xml/components/lcars_print_status.xml` | LCARS Print Status: elbow menu (HOME, TEMPS, TUNE), file and percent, readouts, PAUSE/RESUME and STOP pills bound to the stock controls |
| `ui_xml/print_status_panel.xml` | Shows `lcars_print_status` or the stock header and body by `settings_lcars_style` |
| `src/ui/overlay_geometry.cpp` | Sizes overlays by `overlay_fit`: beside the sidebar, or full screen for Print Status and what opens over it |
| `assets/config/sounds/lcars_24th_century.json`, `lcars_25th_century.json` | The chirp sets `LcarsThemeSync` switches to with the style |
| `ui_xml/settings_display_overlay.xml` | The "LCARS System" dropdown row |
| `include/lcars/lcars_format.h` | `LcarsStyle`, `LcarsState`, stardate and temperature formatting |
| `include/lcars/lcars_home_controller.h` | Owns every `lcars_*` subject and the menu/PRINT callbacks |
| `include/lcars/lcars_theme_sync.h` | Applies the matching colour theme and sound set when the style changes |
| `assets/config/themes/defaults/lcars-24th.json`, `lcars-25th.json` | The two palettes |
| `include/serial_tone_sound_backend.h` | The Pico USB sound board's backend; `SoundManager` prefers it when "Q2C-LCARS Sound" is plugged in |
| `pico/` | The sound board's firmware (source and prebuilt `.uf2`), parts and wiring: `pico/README.md` |
| `docs/lcars/INSTALL-Q2C.md` | Owner's install, removal and sound guide |
| `assets/images/lcars/<style>/*.svg` | Original art; the `.bin` beside each is what ships (registered in `src/application/asset_manager.cpp`) |

## How it fits together

`HomePanel::init_subjects()` creates the `LcarsHomeController` and registers its subjects
before `home_panel.xml` is built, because `lcars_home` binds them. `HomePanel::setup()`
attaches it (temperatures, connection, print state, chamber sensor, QIDI Box slots, printer
name, a one-minute clock) and starts `LcarsThemeSync`. Everything visual is XML: colours
are theme tokens, so the theme decides each style's palette, and bar thickness switches by
`bind_style_if_eq` on `settings_lcars_style`.

Print Status keeps every stock subject and callback: the LCARS body only rebinds them, so
Pause/Resume and Stop keep their confirmations. Print Status, and what opens over it
(Tune, Temps), fill the screen; the E-stop stays on the top layer over the bottom-left
elbow.

## The sidebar beside other screens

With LCARS on, every screen opened from LCARS Home keeps the full LCARS menu on its left:
panels sit right of `lcars_sidebar_gap` in `app_layout.xml`, overlays are sized by
`overlay_fit` to the screen width less `kSidebarWidth` (142). The menu itself is
`lcars_sidebar` on the top layer, at its back (under the E-stop and pop-ups), because an
overlay's backdrop is a snapshot of the screen: the Home menu behind it could not be
tapped. `LcarsSidebar` shows it (`sidebar_visible`) anywhere but plain Home and Print
Status, and outlines the block of the screen you are on (`sidebar_block_for`, from
`active_panel` and `nav_top_overlay`, the top overlay's name NavigationManager
publishes). A block jumps straight to its screen: overlays close first, so screens
never stack.

The menu reads 01 STATUS (top elbow), 02 MOTION, 03 TEMPS, 04 FILAMENT, 05 BOX (only
with a filament box, `ams_slot_count` above 0) and 06 CONFIG (bottom elbow).

## The BOX screen

`lcars_box_overlay.xml` (`LcarsBoxScreen`, `include/lcars/lcars_box_screen.h`) opens from
05 BOX beside the sidebar: the four slots of one box (NEXT BOX pages through more), the
chosen slot's MATERIAL, COLOUR and BRAND, and LOAD / UNLOAD. Tapping a field swaps the
view for a chooser filled from `AmsBackend::identity_choices()`, the values the box's
firmware keeps (the QIDI Box: its filament list's names, colordict and vendor_list), or
general lists where a backend has none (`box_choices_or_defaults`). A pick saves at once
through `AmsState::commit_slot_edit`. LOAD and UNLOAD go through `execute_filament_load`
and `execute_filament_unload` (nozzle preheat included) and are disabled while a job holds
the machine.

The stardate follows Replicator Ops: year, two-digit day, dot, two-digit month
(2 Dec 2026 is `202602.12`).

## First run and system screens

- **Readable buttons.** Both LCARS themes set `"button_text": "pole"`, so text on a pastel
  block is plain black (or white) rather than a tint just past the contrast threshold,
  which washes out on the Q2's panel.
- **Setup, connection step.** The step scrolls (`wizard_connection_root`), so Test Connection is
  reachable at 480x272, and picking a discovered printer runs the test itself.
- **Printer shutdown.** `klipper_recovery_dialog.xml` becomes a red alert (red frame, red
  header band, "RED ALERT") while LCARS is on; its borders are bound styles because an
  inline style would outrank them.
- **HelixPrint plugin.** `HelixPluginInstaller::should_prompt_install` never offers it by
  itself while LCARS is on; it stays in Settings. It installs into the printer's own
  Moonraker, which QIDI's software also relies on.

## Home header, body and footer

- **Header:** `<PRINTER NAME> - STATUS` on the left (`header_text`), and on the right
  `STARDATE 202605.12 · 15:31` (`format_stardate_line`), refreshed each minute.
- **Body:** the printer chassis sits on the body's centre line. The drawing is 180x150
  with the chassis at x 56..176 and leader lines running left to the NOZ/BED/CHM
  readouts at x 2; the QIDI Box slots take the 102px on the right.
- **Footer:** after the state light and text, Klipper's latest message
  (`klipper_message`): its own reason while it is not running, else a print's pause
  or error reason, else the M117 display message.
- **UPDATE pill:** while `update_status` is UpdateAvailable (2) a pill reading
  `UPDATE <version>` takes the message line's place; tapping it opens the stock update
  dialog (`show_update_notification`), whose Install button does the rest. Releases are
  `v1.3.N`, N being the commit count on main (`scripts/lcars_release_version.py`),
  published by `lcars-release.yml` on every push to main.

## Changing the art

Edit the SVG, then render and convert:

```bash
rsvg-convert assets/images/lcars/24th/elbow_top.svg -o /tmp/elbow_top.png
python3 scripts/LVGLImage.py --ofmt BIN --cf ARGB8888 -o assets/images/lcars/24th /tmp/elbow_top.png
```

Elbows are 140x48 and the drawing 180x150 (chassis at x 56..176); the XML positions assume those sizes.

## Tests

`make t F='[lcars]'`: formatting, the setting and theme sync, the controller's subjects,
the 480x272 layouts, Home's and Print Status's LCARS/stock switching, the chirp sets, and the
Pico sound backend.
