# Installing Q2C-LCARS on a QIDI Q2 or Q2C

Q2C-LCARS is HelixScreen with an LCARS (Star Trek) look. It replaces QIDI's own screen
program; Klipper, Moonraker and your printer config are not touched.

## Read this first

- **QIDI's apps:** while it runs, QIDI's screen program is off. QIDI Studio box sync, the
  QIDI cloud app and Box filament edits from QIDI's apps stop working. You can still print
  from Fluidd, Mainsail or any slicer that talks to Moonraker. Uninstalling brings them back.
- **QIDI firmware updates** put the stock screen back. Reinstall afterwards.

## Install

The easy way, from a Windows, Mac or Linux computer on the same network (Python 3 and
OpenSSH needed): download `setup_q2c_lcars.py` from the
[latest release](https://github.com/wardy-uk1/Q2C-LCARS/releases) and run

```bash
python3 setup_q2c_lcars.py
```

It asks for the printer's address and logs in as `qidi` (firmware 01.01.02 and later), or
`mks` on older firmware.

Or, on the printer over SSH:

```bash
curl -sSL https://github.com/wardy-uk1/Q2C-LCARS/releases/latest/download/install.sh | sh
```

## First start

The LCARS Home screen comes up in the 24th Century style. Change it under
**Settings › Display › LCARS System**: 24th Century, 25th Century, or Off for stock
HelixScreen.

## Removing it

```bash
curl -sSL https://github.com/wardy-uk1/Q2C-LCARS/releases/latest/download/install.sh | sh -s -- --uninstall
```

This removes Q2C-LCARS and brings QIDI's screen program back.

## If the screen stays on QIDI's interface

Wait a few minutes; a first start can be slow. Then collect the log:

```bash
journalctl -u helixscreen -n 100
```

## Sound

The Q2C has no speaker. See [the sound board guide](../../pico/README.md) for the Pico
speaker add-on: once it is plugged in, LCARS chirps play automatically.
