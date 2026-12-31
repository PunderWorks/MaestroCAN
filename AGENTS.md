# MaestroCAN — Agent Notes

## Design principles

MaestroCAN is a small shield that plugs onto an assembled Pololu Maestro servo controller from above and
puts it on a CAN bus: a specialized DroidCANBridge. It supports the Mini Maestro 12, 18 and 24 first, and the Micro
Maestro 6 too. Everything the Maestro does over serial must work over CAN.

Requirements, open questions and the decisions behind the design are recorded in
[PCB/README.md](PCB/README.md). Read it before changing the hardware, and add to it rather than
re-deciding something already settled there. Anything marked open there has not been decided: ask
rather than assume.

## Repository layout

- `PCB/` — hardware. `PCB/stackup/` holds the Stackup design. `PCB/datasheets/` holds
  the manufacturer datasheets (fetched with the `pcb-design` skill's `datasheet.py`), and the KiCad
  project (`MaestroCAN.*`) sits beside them.
- `ci/` — the Cargo-locked Stackup CLI (`ci/stackup/`), the PCB sync check (`check_pcb_sync.py`) and
  the KiCad installer for GitHub runners (`install_kicad.sh`). `.github/workflows/ci.yml` runs both
  checks. Add
  every new job to `CI Result`, the one required check.
- `scripts/spice/` — circuit simulations, run by CI. Rerun them after changing a value they copy from
  `board.kdl`.
- `src/`, `test/`, `boards/`, `platformio.ini` — firmware (PlatformIO, C++), one build for each Maestro
  size. [src/README.md](src/README.md) has the layout.
- `installer/` — the web installer (plain JavaScript, no build step). `js/` has the logic, tested by
  `node --test`; `e2e/` tests the page in Chromium. `js/settings.js` must match `src/core/settings.*`, byte
  for byte: both test the same golden record. `scripts/installer_manifest.py` packages a release for it.
- `scripts/firmware/` — build scripts, coverage, and the check that each image carries its Maestro's
  node name.
- `manifest.kdl` — pins the Stackup parts library by commit.

## Git workflow

**All changes go through pull requests — never push directly to `main`.** History is linear: rebase,
never merge. Land PRs with `gh pr merge --rebase`. The remote is `thePunderWoman`
(`PunderWorks/MaestroCAN`).

Because PRs land by rebase, `git branch -d` and `--merged` won't recognize a landed branch. Confirm
via `git log --oneline` or `gh pr view <branch> --json state`, then `git branch -D <branch>`.

## Hardware design (Stackup)

The electrical design is Stackup KDL — `PCB/stackup/board.kdl` and `PCB/stackup/parts.kdl` — not
KiCad schematics (there are none). Hardware work follows the `pcb-design` skill.

- **Jessica routes the board.** Never run an autorouter, and never add tracks or vias yourself.
- Check the design with `stackup check PCB/stackup/board.kdl --locked` (CLI 0.3.0; the Cargo-locked
  copy in `ci/stackup/` is the reference version).
- After any change to the KDL, sync `PCB/MaestroCAN.kicad_pcb` from it with the Stackup KiCad plugin
  (never edit footprint nets by hand) and commit the PCB with the KDL. Footprints record their
  `board.kdl` line, so even reordering lines needs a resync.
- The Stackup design is named `maestrocan`. Don't rename it: footprint UUIDs derive from the design
  name, so a rename makes the sync delete and re-place every part.
- Give every hand-soldered part `hand=#true` in `board.kdl`: the sync then sets its *Exclude from
  position files* and *Exclude from BOM* attributes. Don't set those attributes by hand.

## Firmware

The four node names in `src/core/maestro_model.h` are final: Amidala will look for them. Don't change them.
The flash layout is in `src/core/memory_map.h`. Boards in use will have a saved node ID and settings, so
don't move those pages or change their formats without handling the old ones.

**Test coverage**
- All new logic gets unit tests in `test/`, running on the native PlatformIO environment
  (`pio test -e native`) with no hardware. Do not add test dependencies that need Arduino or
  physical hardware.
- Keep hardware-touching code thin (`src/hw/`); put the real logic in plain, hardware-agnostic code
  (`src/core/`) that is compiled and covered natively.
- DroneCAN code comes from [PunderCAN](https://github.com/PunderWorks/PunderCAN), pinned to a release
  tag. New message types and node IDs go there, not here.
- Every bug fix gets a regression test that would have caught it.

**Build verification**
- Verify the real firmware build locally (`pio run`) before pushing. Fix a broken build before
  opening or merging a PR.
- `pio run` builds the application and CAN bootloader for all four sizes. Then run `python3 scripts/firmware/check_images.py`.

## Releases

Every release has an entry in `CHANGELOG.md`, and that entry is its release notes. CI's `changelog` job
runs `python3 scripts/changelog.py check` on every PR and fails if `src/version.h` names a version with
no dated entry, so a version bump brings its entry in the same PR. There is no "Unreleased" section.

Version 0.0.0 means nothing has been released, and needs no entry.

To cut a release:
1. Open a PR that bumps `FIRMWARE_MAJOR`/`MINOR`/`PATCH` in `src/version.h` and adds the entry, newest first, as
   `## [X.Y.Z](https://github.com/PunderWorks/MaestroCAN/releases/tag/vX.Y.Z) - YYYY-MM-DD`.
2. Once it lands and CI on `main` passes, publish the release:
   ```
   gh release create vX.Y.Z --target main --title vX.Y.Z --notes-file <(python3 scripts/changelog.py notes X.Y.Z --release)
   ```
   Publishing starts `installer.yml`. It builds all four sizes from the tag, attaches each one's `-full.bin` and
   `-app.bin`, and moves the web installer to them.
