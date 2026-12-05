# Q2C-LCARS own updates — design and plan

## Design (approved 2026-12-05)

**Why:** the in-app updater already reads wardy-uk1/Q2C-LCARS releases, but never offers
one: the app reports `1.2.0-beta.1` (upstream's number) while fork releases are
`v0.1.0-beta.x`, and every release is a prerelease that the default Stable channel
(`/releases/latest`) skips. Updating means re-running the setup script.

**Chosen (plan A):** every merge to main publishes a normal (not prerelease) release
`v1.3.N`, N = commit count on main, built with that version stamped in. The printer
offers it in Settings → Updates and with an LCARS "UPDATE" pill on Home; the owner taps
Install (stock `update_notify_modal` → download → the release's own `install.sh`).
Nothing installs without a tap; the stock updater already refuses during a print.

Rejected: B (keep betas, switch printers to the Beta channel: one more setting that must
be right on every printer); C (own manifest file: new code for no gain).

**Goals:** one-tap updates on the owner's Q2C; other Q2 owners get the same.
**Non-goals:** automatic silent installs; changing the stock download/install path.
**Anti-goals:** offering an older or wrong-platform build; interrupting a print.

## Global constraints

- Version: `1.3.<git rev-list --count HEAD>` on main; a shallow clone is an error.
- Releases are not prereleases; tag `v<version>`; assets `helixscreen-pi.zip`,
  `install.sh`, `uninstall.sh`, `setup_q2c_lcars.py`.
- `VERSION.txt` in the tree is `1.3.0` (local builds); CI overwrites it before building.
- en-GB spelling; all locales for new strings, no new CJK glyphs.

## Review focus

1. Two merges in quick succession: both publish, numbers increase, no clobbered tag.
2. A re-run of the workflow for a SHA already released: skips, no duplicate.
3. Old `v0.1.0-beta.x` releases are never offered over `1.3.N`.
4. The Home pill is hidden unless an update is available, and never overlaps PRINT.
5. Update offered while printing: stock refusal message, nothing installed.

## Task 1: Release numbering and publishing

Files: create `scripts/lcars_release_version.py`, `tests/python/test_lcars_release_version.py`;
modify `.github/workflows/lcars-release.yml`, `VERSION.txt`, `tests/unit/test_update_checker.cpp`,
`README.md`.

- `release_version(commit_count: int) -> str` → `"1.3.<n>"`; `n < 1` raises `ValueError`.
- `main(argv)`: refuses a shallow repo (`git rev-parse --is-shallow-repository` == true →
  exit 1, message names fetch-depth); prints the version; `--write PATH` writes it plus
  newline.
- Python tests: `release_version(57) == "1.3.57"`; 0 raises; shallow refused; `--write` writes.
- C++ (`[update_checker]`): `compare_channel_version("1.2.0-beta.1", "1.3.57") == Newer`;
  `("1.3.57", "1.3.58") == Newer`; `("1.3.58", "0.1.0-beta.2") == Older`.
- Workflow: trigger `push: branches: [main]` + `workflow_dispatch`; checkout
  `fetch-depth: 0`; step computes and writes the version; publish only on push to main,
  skipping when tag exists; `gh release create v$ver --target $GITHUB_SHA --generate-notes`.
- README: "Updates" section.

## Task 2: LCARS Home UPDATE pill

Files: modify `ui_xml/lcars_home.xml`, `src/ui/home/lcars_home_controller.cpp`,
`tests/unit/test_lcars_home_layout.cpp`, translations, `docs/devel/LCARS.md`.

- Footer: the decorative bar hides when `update_status == 2`; `lcars_update_btn`
  (flex_grow 1, h40, radius 20, `#info`) shows only then, text "UPDATE " +
  `update_new_version`, clicked → `lcars_update_cb` → `helix::ui::show_update_notification()`.
- Tests (`[lcars]`): status 0 → pill hidden, bar shown; status 2 → pill shown, ≥40 px tall,
  inside the footer, left of `lcars_print_btn`, bar hidden.

## Finish

Translations, quality checks, LCARS.md, delete this plan, one fresh review, PR, CI green.
The first real in-app update must be tried on the owner's Q2C.
