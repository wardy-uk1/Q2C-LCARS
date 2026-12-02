# LCARS Home Screen: Design

Status: draft for approval. Delete this file in the change that ships the work.

## Intent

Q2C-LCARS turns the QIDI Q2 / Q2C touchscreen into a Star Trek LCARS display. The
first visible piece is the **Home screen**: what you see when you walk up to an idle
printer. It has to read instantly as LCARS, show the printer's state at a glance, and
get you to a print in one tap. It ships to other Q2/Q2C owners through the one-line
installer (`feat/lcars-installer`), so it must work on a stock printer with no setup.

Two styles, switched by a setting named **LCARS System**:

- **24th Century**: TNG/Voyager. Thick orange/peach/lilac bars, big rounded elbows, chunky
  numbered blocks. The default on a fresh install.
- **25th Century**: Picard. Same layout; thinner bars, deep blues and greys, smaller type.

## Goals

- A fixed LCARS Home panel at 480x272 (the Q2's screen, HelixScreen's "micro" tier), in
  both styles, switchable live from Settings.
- Every other screen keeps its current layout but takes LCARS colours from a matching
  colour theme, so the whole UI feels consistent until each screen is rebuilt.
- Live data: printer state, nozzle/bed/chamber temperatures, QIDI Box slots.

## Non-goals (this milestone)

- Rebuilding Motion, Files, Settings or any other screen in LCARS shape.
- LCARS chirps/sounds (planned with the USB speaker; separate work).
- The Print Status screen (the screen shown while printing).
- Layouts for other screen sizes beyond "doesn't break" (see Constraints).

## Anti-goals

- Anything that makes the printer harder to use than stock HelixScreen: no hidden
  controls, no text too small to read at arm's length, no taps on targets under ~40 px.
- Using real Star Trek artwork, logos, fonts or screen captures. Everything is drawn
  fresh in the LCARS *style* (shapes, colour blocks), so the repo stays shareable.
- Breaking upstream mergeability more than needed: new files over edits to shared ones.

## The screen (both styles share this layout)

```
╭───────────╮ QIDI Q2C ▸ OPS STATUS   202602.12
│ ██ 01 ████╰═══════════════════════════════════
│ STATUS    │                 ┃ QIDI BOX
│ ██ 02 ███ │  [printer       ┃ ▌1 PLA   ████
│ MOTION    │   line drawing  ┃ ▌2 PETG  ████
│ ██ 03 ███ │   NOZ 215°      ┃ ▌3 PLA   ████
│ TEMPS     │   BED  60°      ┃ ▌4 ----  ░░░░
│ ██ 04 ███ │   CHM  32°]     ┃
│ FILAMENT  │                 ┃
│ ██ 05 ███ ╭═══════════════════════════════════
│ CONFIG    │ ● READY          (   PRINT   )
╰───────────╯
```

- **Left elbow menu** (user's choice): numbered blocks STATUS (current, highlighted),
  MOTION, TEMPS, FILAMENT, CONFIG (Settings). Each opens the existing HelixScreen panel.
- **Header bar**: printer name, screen title, and a **stardate** in the Replicator Ops
  format: year + two-digit day, dot, two-digit month (2 Dec 2026 → `202602.12`).
- **Centre** (user's choice): an original LCARS-style line drawing of the Q2 with
  nozzle, bed and chamber temperatures as labelled callouts (current / target when heating).
- **Right**: QIDI Box slots as coloured pills (filament colour + material). Empty slot
  shows dimmed. The active slot is marked.
- **Bottom bar**: printer state (READY / HEATING / PAUSED / ERROR / OFFLINE) as an LCARS
  status light, and one big **PRINT** pill that opens the file list (user's choice).

## Approaches considered

1. **New LCARS Home screen with images for curves (chosen).** A new XML component plus a
   small C++ panel class feeding it subjects. Bars, pills and blocks are rounded
   rectangles in XML; only the elbow corners and the printer drawing are pre-rendered
   images, one set per style. The LCARS System setting switches the image set and the
   colour theme together. Fits HelixScreen's XML → Subjects → C++ pattern; XML loads at
   runtime so layout tweaks need no rebuild; least code to maintain.
2. **Everything drawn in code.** A custom LVGL widget draws elbows, bars and the printer
   outline. Exact geometry at any size, but much more C++, and every look tweak is a
   rebuild. Rejected for cost.
3. **Colour theme only.** Recolours the existing tile grid; cannot produce elbows or the
   sidebar. Rejected for Home; kept as the way other screens get LCARS colours.

## Decisions (user's)

- Fixed LCARS panel, not the rearrangeable tile grid.
- Centre: printer line drawing with temperatures.
- Left side menu: Status, Motion, Temps, Filament, Settings.
- Main button: PRINT, opens files.
- Header: stardate (Replicator Ops format).
- Other screens: LCARS colours for now.
- Default style: 24th Century.
- Build approach 1.

## Builder's calls (made by Claude; flagged for the user to check)

- **Navbar on Home.** HelixScreen's own navigation bar is hidden while LCARS Home is
  shown; the elbow menu replaces it. Other screens keep the navbar (LCARS-coloured), whose
  Home button returns here.
- **Where LCARS Home lives.** It replaces the Home panel's content when an LCARS style is
  active, rather than adding a new panel slot. A third LCARS System option, **Off**,
  restores stock HelixScreen Home and theme, so owners can always get back.
- **Setting.** Stored by `SettingsManager` as `lcars_style` (`24th` / `25th` / `off`,
  default `24th`); a row in Settings → Display named "LCARS System". Switching is live.
- **Themes.** Two new theme files, `lcars-24th.json` and `lcars-25th.json`, chosen
  automatically by the setting; the owner's previous theme is restored on Off.
- **Missing hardware.** No QIDI Box → the right column is hidden and the drawing centres.
  More than one box → show the box with the active slot, plus "+N". No chamber sensor →
  CHM line hidden. Printer disconnected → state OFFLINE, temps show "---".
- **Other screen sizes.** The installer targets the Q2, but HelixScreen detects size at
  runtime. At larger sizes the same layout scales by flex percentages; portrait layouts
  fall back to stock Home. Only 480x272 is designed and screenshot-checked.
- **Text.** Labels are uppercase in a condensed sans already bundled with HelixScreen
  (no Star Trek fonts). Minimum body text is the micro tier's `font_body`.
- **Art.** Elbows and the printer drawing are drawn as SVG in-repo by us, converted to
  LVGL images with the existing `regen_images` pipeline; one colourway per style.

## Constraints

- 480x272, landscape. Touch targets ≥ 40 px tall.
- HelixScreen code standards (`CLAUDE.md`): spdlog, observer factory, no `lv_obj_get_child`
  lookups, temperatures read through existing printer state subjects, QIDI Box through
  `AmsState`.
- No changes to printer control behaviour: every button opens an existing panel.

## Left to the builder

- Exact bar thicknesses, radii and colour hex values within each style.
- Subject names, file names and class structure.
- How the elbow images are sliced to stretch with different heights.

## Done when

- On a 480x272 mock (`--test`), Home shows the LCARS layout in both styles; switching
  LCARS System live swaps style without restart; Off restores stock Home.
- Every menu block and PRINT opens the right panel; temperatures and QIDI Box slots
  track the mock printer.
- One screenshot per style is attached to the pull request.
- Tested on the user's Q2C after install.
