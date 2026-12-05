# LCARS Home (Q2C-LCARS)

Q2C-LCARS replaces HelixScreen's tile-grid Home with a fixed LCARS display drawn for the
QIDI Q2's 480x272 screen. One setting, **LCARS System**, picks the look:

| Value | Name | What it does |
|-------|------|--------------|
| 0 | 24th Century (default) | LCARS Home, `lcars-24th` colour theme, thick bars and elbows |
| 1 | 25th Century | LCARS Home, `lcars-25th` colour theme, thin bars |
| 2 | Off | Stock HelixScreen Home and the theme the owner had before LCARS |

Every other screen keeps its HelixScreen layout and takes the LCARS colours from the theme.

## Key files

| File | Role |
|------|------|
| `ui_xml/lcars_home.xml` | The layout: elbow menu, header with stardate, printer drawing with callouts, filament slots, footer with state and PRINT |
| `ui_xml/home_panel.xml` | Shows `lcars_home` or the tile grid (`home_grid_wrap`) by `settings_lcars_style` |
| `ui_xml/app_layout.xml` | Hides the nav bar on Home while LCARS is on |
| `ui_xml/settings_display_overlay.xml` | The "LCARS System" dropdown row |
| `include/lcars/lcars_format.h` | `LcarsStyle`, `LcarsState`, stardate and temperature formatting |
| `include/lcars/lcars_home_controller.h` | Owns every `lcars_*` subject and the menu/PRINT callbacks |
| `include/lcars/lcars_theme_sync.h` | Applies the matching colour theme when the style changes |
| `assets/config/themes/defaults/lcars-24th.json`, `lcars-25th.json` | The two palettes |
| `assets/images/lcars/<style>/*.svg` | Original art; the `.bin` beside each is what ships (registered in `src/application/asset_manager.cpp`) |

## How it fits together

`HomePanel::init_subjects()` creates the `LcarsHomeController` and registers its subjects
before `home_panel.xml` is built, because `lcars_home` binds them. `HomePanel::setup()`
attaches it (temperatures, connection, print state, chamber sensor, QIDI Box slots, printer
name, a one-minute clock) and starts `LcarsThemeSync`. Everything visual is XML: colours
are theme tokens, so the theme decides each style's palette, and bar thickness switches by
`bind_style_if_eq` on `settings_lcars_style`.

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

## Changing the art

Edit the SVG, then render and convert:

```bash
rsvg-convert assets/images/lcars/24th/elbow_top.svg -o /tmp/elbow_top.png
python3 scripts/LVGLImage.py --ofmt BIN --cf ARGB8888 -o assets/images/lcars/24th /tmp/elbow_top.png
```

Elbows are 140x48 and the drawing 180x150; the XML positions assume those sizes.

## Tests

`make t F='[lcars]'`: formatting, the setting and theme sync, the controller's subjects,
the 480x272 layout, and Home's LCARS/grid switching.
