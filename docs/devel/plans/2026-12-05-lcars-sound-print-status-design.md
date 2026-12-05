# LCARS sound board, chirps and Print Status: Design

Status: draft for approval. Delete in the change that ships the work.

## Intent

Bring the useful parts of the unmerged `lcars-skin` branch (21 Nov) onto `main`'s
LCARS System so they ship through the one-line installer:

1. **Pico USB sound board**: the Q2C has no sound card. A Raspberry Pi Pico (the
   user has a Pico 2, MAX98357A amp and 4 ohm speaker) running `q2c_lcars_sound`
   shows up as USB serial "Q2C-LCARS Sound"; HelixScreen sends it tones.
2. **LCARS chirps**: one sound theme per style.
3. **LCARS Print Status**: an LCARS print screen while LCARS is on.

## Decisions (user's)

- Port both sound and Print Status.
- Print Status gets the **LCARS elbow menu**; the navigation bar is hidden there too.
- **Chirps follow LCARS System**: 24th/25th Century switches to that style's sound
  set; Off restores the sound theme the owner had before.

## Approach

One sensible way: port the old branch's work onto `main`'s existing pieces
(`settings_lcars_style`, `LcarsThemeSync`, `lcars_home`). Rewriting would discard
working firmware and a finished screen; keeping the old branch's own setting
(`settings_lcars_system`, Appearance) would duplicate and fight `main`'s.

## What moves

- `pico/` (firmware source, prebuilt `.uf2` for Pico and Pico 2), `docs/lcars/`
  wiring diagram and install guide, `SerialToneSoundBackend` and its one hook in
  `SoundManager` (preferred when the device is present; nothing changes without it).
- `assets/config/sounds/lcars_24th_century.json`, `lcars_25th_century.json`.
- `LcarsThemeSync` also applies the sound theme, with the same
  "only on a real style change" rule and a remembered previous sound theme.
- `ui_xml/components/lcars_print_status.xml`, rebuilt on `main`'s look: the
  LCARS Home elbows/colours, with an elbow menu of 01 PRINT (current), HOME,
  TEMPS, TUNE; Pause/Resume and Stop pills bound to the existing
  `print_control_*` subjects and callbacks (their confirmations included).
  `print_status_panel.xml` shows it in place of the stock body when
  `settings_lcars_style ne 2`; the stock body stays built.

## Not moving

- The old branch's sidebar frame around every screen, its own LCARS setting and
  themes (`main` has these), its in-app-update switch-off (`main` handles
  updates differently), and `lcars-pi-build.yml` (replaced by `lcars-release.yml`).

## Builder's calls (Claude's)

- The nav bar hides on Print Status the same way as on Home (an XML condition),
  keyed on the print status screen being shown.
- Without a Pico plugged in, sound behaves exactly as today.
- Old `lcars-skin` branch is kept until this lands, then the user decides.

## Done when

- `[lcars]` tests cover the sound-theme sync (incl. Off restoring) and the Print
  Status layout at 480x272 in both styles; the backend's device lookup is tested.
- Screenshots of LCARS Print Status in both styles on the mock printer.
- Quality gates and CI green; one whole-branch review.
