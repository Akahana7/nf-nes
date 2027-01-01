<!-- SPDX-License-Identifier: MPL-2.0 -->
<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/logo-dark.svg">
    <img src="docs/assets/logo-light.svg" alt="NBTFoundry" height="44">
  </picture>
</p>

<h1 align="center">NES for NBT Manager</h1>

> **Warning: installing or modifying this software can brick your head unit. Recovery may require professional service or replacement, at your expense. Provided AS IS; use at your own risk, subject to applicable law.** [Read the risk and liability disclaimer](DISCLAIMER.md).

An application for the iDrive screen on the [NBT App SDK](https://github.com/NBTFoundry/sdk),
installed and launched through [NBT Manager](https://github.com/NBTFoundry/manager).

**Supported head units:** BMW NBT Evo (iDrive 6).

Not affiliated with or endorsed by BMW AG. BMW, iDrive and NBT are trademarks
of BMW AG.

## Build

Coding agents: [AGENTS.md](AGENTS.md).

Needs the NBT App SDK next to this repository (`../sdk`, or `NBT_SDK_DIR`),
gcc, Python 3, and the X11, EGL and GLESv2 development files; Xvfb for the
tests.

```sh
make -j"$(nproc)" host test test-asan check-static-init   # host binary and tests
./build/nbt-nes-host                                    # on the desktop (X11); Escape closes it
```

The tests start the desktop build as NBT Manager does: a health check without
a window, then a launch under Xvfb. The package test needs NBT Manager's
checkout (`../manager`, or `NBT_MGR_DIR`) with `nbt-verify` built
(`make -C ../manager host`); it is skipped without.

Head unit, with the NBT toolchain (`make -C ../sdk toolchain` once):

```sh
make -j"$(nproc)" module                              # build/nbt-nes.so
make vm-test                                          # in the SDK's VM
make APP_KEY=/path/to/apps-signing-key.pem package    # build/nes-<version>.nbt
```

`release/package.args` describes the package: the id, the capabilities and
the settings. `release/sdk.ref` is the SDK commit CI and releases build
against. `make notice` writes `legal/NOTICE.txt`; `make test` fails when it
lags.

## Your own key

Without NBTFoundry's apps key, sign with a key of your own and add it to your
car once (an NBT Manager with developer keys):

```sh
openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:3072 -out ~/.nbt/nes-key.pem  # keep it private
openssl pkey -in ~/.nbt/nes-key.pem -pubout -out release/developer-public.pem
make APP_KEY=~/.nbt/nes-key.pem package
```

- **On the car:** copy `release/developer-public.pem` to the phone; in the
  NBT Manager app, Car › Manage › Developer keys › Pick a key file, then
  confirm the same fingerprint on the car. Packages signed with that key then
  install from the phone.
- **Releases from CI:** the private key, base64, as `APPS_SIGNING_KEY` in the
  `release` environment, and `public-key: release/developer-public.pem` under
  `with:` in `.github/workflows/release.yml`.

## The form

An application reaches the head unit in one of three forms. `FORM` in the
`Makefile` names it; `vm-test` and `package` follow it.

| `FORM` | For | Builds | Package |
| --- | --- | --- | --- |
| `module` | code that is not GPL or LGPL: NBT Manager's `nbt-runner` loads it into its own process | `make module`, `build/nbt-nes.so` | bridge 1.7, `runner` |
| `guest` | GPL or LGPL code, even one file: `nbt-runner` starts it as its child process | `make guest`, `build/nbt-nes.guest` | bridge 1.11, `runner` |
| `native` | a program that needs the car's own libraries, other processes or sockets, without the runner: NBT Manager starts it itself | `make native native-check`, `build/nbt-nes-native` | bridge 1.5, no `runner` |

This application builds as a `guest`: its core, FCEUmm, is GPL-2.0-or-later,
so a module is refused at the link.

For another form than `module`: set `FORM` in the `Makefile` and the last two
lines of `.github/workflows/release.yml`; for `native`, also move
`release/native.args`'s lines into `release/package.args`. `APP_LICENSE` in
the `Makefile` names the licence of every linked object: the link refuses GPL
or LGPL code in a module.

## Controls

Bindings are chosen for the pad plugged in, by its family; there is nothing to
set. Each face button is where the NES pad has it, so a game plays as on the
original: the bottom button is B, the right one A. The top and left buttons
are the turbo A and turbo B positions, bound to A and B themselves: the
Turbo A and Turbo B settings (off, 10, 15, 20 or 30 presses per second,
independently) rapid-fire A and B while held, from every source — pad,
controller, keyboard and the car's pedals alike. FCEUmm's own turbo
buttons (X/Y) stay unused: the core's `fceumm_turbo_enable` defaults to
None, so they never fired. The knob and the triggers hold nothing in a
game, since the NES pad has no shoulders.

| NES | Xbox | DualShock 4 / DualSense | iDrive controller | Desktop |
| --- | --- | --- | --- | --- |
| D-pad | D-pad or left stick | D-pad or left stick | Tilt | Arrows |
| B (bottom) | A | Cross | BACK, tap | Z |
| A (right) | B | Circle | Push | X |
| B, turbo position (left) | X | Square | Favourite key 1 | A |
| A, turbo position (top) | Y | Triangle | Favourite key 2 | S |
| Select | View | Share / Create | MEDIA or Favourite key 3 | Right Shift |
| Start | Menu | Options | OPTION or Favourite key 4 | Return |
| Pause menu | Xbox button, or View + Menu | PS button, or Share / Create + Options | MENU, or BACK held | Escape |
| Quit | from the menu | from the menu | BACK, long hold | from the menu |

In the menus the D-pad, left stick, knob or tilts move, the bottom button
(push) chooses and the right button (BACK) goes back; LB and RB (L1, R1) jump
ten games. The menus name the buttons of the pad in use, and a notice says
when a pad is plugged in or removed: the iDrive controller then plays. Which
pads are supported is up to NBT Manager (`NBTFoundry/manager:
docs/gamepad-bridge.md`).

### The car as a controller

While the car stands still the car itself plays: the steering wheel
is the D-pad left/right past a threshold angle (10 degrees by default;
the Steer angle setting changes it: 1, 3, 5, 10, 30 or 60 degrees either
way), the turn-signal lever is D-pad up/down while held (left down, right
up), manual-mode shifts also pulse up/down (a shift down pulses up, a
shift up pulses down), the accelerator is A past the Accel setting's
threshold (the pedal position reads 0..26 on the car, not percent;
1, 2, 3, 5, 8 or 12, default 3) and the brake is B, past thresholds
measured on the car. The accelerator signal stops updating with the
engine off (measured), so the accelerator needs the engine on. The gate is
standstill alone — the car must be at speed 0, in any gear. That is the
safety, and it fits how the app is used: only in Kl.R or Kl.15 with the
engine off, so the engine is off whenever it runs. The gear value is
only read for its changes, so the gate does not depend on which value
means P. In P the paddles do not move `driving.gear` (measured on the
car), which is why up/down sit on the turn-signal lever; the shift
pulses remain for manual mode at a standstill in D.
Start/Select stay on the iDrive controller (MEDIA/OPTION): no vehicle signal
serves them. The car never drives the menus. The Input setting chooses
between the car and a USB pad: `auto` (the default) plays the pad while
one is connected and the car otherwise, `car` only the car, `pad` only
the pad. The iDrive controller and the desktop keyboard always work.

Shifting into drive (`driving.gear` 4 or more; P is 3, R 2, N 1) shows a
warning over the game — "WARNING: IN DRIVE / Play only in a safe place" —
which stays through N and R and clears only back in P. While it shows,
vehicle input is blocked, however often the selector moves between D and
P. It shows in every Input mode and once the car moves and the standstill
gate closes: it is about the car, not about input.

## Releases

`.github/workflows/ci.yml` runs the host tests, the same under ASan/UBSan and
the head-unit builds on every push and pull request. A `vX.Y.Z` tag runs
`.github/workflows/release.yml`: NBT Manager's application release workflow
builds the payload, signs it with the apps key after a maintainer approves
the run (the `release` environment, secret `APPS_SIGNING_KEY`) and publishes
`nes-X.Y.Z.nbt`, sequence `X*1000000 + Y*1000 + Z`. Before the tag, write
`release/notes/X.Y.Z.md`: what the release changes for a car owner (headings
`### New`, `### Improved`, `### Fixed`, `### Changed`, `### Good to know`). The
build fails without it, and it tops the release's page.

## License

Copyright (c) 2026 Fabien Poussin. Original code, tests, build scripts and
documentation are licensed under **MPL-2.0**; see [LICENSE](LICENSE).

The NES emulator is FCEUmm (`third_party/fceumm`), **GPL-2.0-or-later**; its
NTSC filter (`src/ntsc/nes_ntsc.c`) is **LGPL-2.1-or-later** and its
libretro-common files are **MIT**. No game, ROM image or BIOS is included or
distributed: the user supplies their own games, and the FDS BIOS
(`disksys.rom`) if they play FDS games.

Original NBTFoundry logos and artwork are MPL-2.0; copyright permission for
artwork does not grant trademark rights or imply endorsement by BMW AG.

See [legal/README.md](legal/README.md) for third-party license notices.

### Application artwork

Keep the app's artwork and its license in its own repository, for example
`release/icon.svg`, `release/icon.png`, and `release/ICON-LICENSE.md`. Export a
non-interlaced 256 x 256, 8-bit RGBA PNG, at most 128 KiB. Add these arguments to
the package description (with a Manager packaging workflow that supports icons):

```text
--icon
release/icon.png
--name
My app
```

The signed `.nbt` stores these as `nbt/icon.png` and `nbt/name.txt`. They follow
normal asset installation, updates and rollback. Old packages without artwork
still install and show a letter fallback. The website catalog references the
repository path with `iconSource`; it copies the release tag's PNG directly.
