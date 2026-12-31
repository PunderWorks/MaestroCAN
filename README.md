# MaestroCAN

<p align="center">
  <img src="PCB/assets/MaestroCAN-v1-front.png" alt="MaestroCAN V1.0, front (render): USB-C and two JST-XH CAN connectors along the left side, the STM32 and CAN transceiver in the middle, and the power supply at the upper right" width="49%">
  <img src="PCB/assets/MaestroCAN-v1-rear.png" alt="MaestroCAN V1.0, back (render): the seven-pin socket for the Maestro with its pins labelled, the PunderWorks logo, the board name and a QR code linking to this repository" width="49%">
</p>

A small shield that puts a [Pololu Maestro](https://www.pololu.com/category/102/maestro-usb-servo-controllers)
servo controller on a CAN bus. It plugs onto the pins of an assembled Maestro from above, and carries the
Maestro's serial commands over CAN.

- **Maestros:** Mini Maestro 12, 18 and 24, and the Micro Maestro 6
- **Power:** from the Maestro, through its control header. Connect one 5–16 V supply to the Maestro's servo power
  input and fit its VSRV=VIN jumper (on a Micro Maestro, solder a wire)
- **Mounting:** the socket on the Maestro's header, and two M3 holes
- **CAN:** two 3-pin JST-XH connectors (1 GND, 2 CANL, 3 CANH, the PunderWorks CAN standard) for
  daisy-chaining, and a TERM jumper for the 120 Ω termination resistor
- **Firmware:** one build for each Maestro size (Micro 6, Mini 12, 18 and 24). Install the one that matches yours
- **Several Maestros:** each board picks its own node ID on the bus and keeps it. Name each one with a label, and
  sequences find it by that name

Status: the V1.0 board is designed and ready to order (35.4 x 42.1 mm, four layers). No boards made yet.
The firmware and its web installer are written, but haven't run on a board, and nothing has been released. Gerbers, drills, BOM and placement are in [`PCB/production/`](PCB/production/). The requirements, open questions and
design decisions are in [PCB/README.md](PCB/README.md).

## Installing the firmware

Open the [web installer](https://punderworks.github.io/MaestroCAN/) in Chrome or Edge on a desktop computer:

1. Plug a USB-C cable into the MaestroCAN, not into the Maestro's own USB port. USB powers the MaestroCAN.
2. Click **Connect** and pick the port. There is no button to hold.
3. Choose which Maestro it is on, give it a label if you like, and install.

A label is the board's name in Amidala. Leave it empty and the board makes one, such as `maestro24-7F3A`. The node
ID is automatic, and you can fix one (100–119) if you need to. To change either later, connect and save the settings.

The page has no firmware to install until the first release.

## Repository layout

| Folder | Contents |
|---|---|
| [`PCB/`](PCB/) | Hardware: requirements, the Stackup design (the electrical source of truth), the KiCad board, datasheets and production files |
| [`src/`](src/), `test/` | Firmware and its tests: see [src/README.md](src/README.md) |
| [`installer/`](installer/) | The web installer: the page, and its tests against a simulated board |
| `scripts/` | Circuit simulations, firmware build and packaging scripts, and the changelog check |
| `ci/` | The pinned Stackup CLI and the PCB sync check that CI runs |
| `manifest.kdl` | Pins the Stackup parts library by commit |

## Working on the hardware

The circuit is written in [Stackup](https://github.com/stackup-eda/stackup) KDL. There are no KiCad
schematics. Check it with:

```sh
stackup check PCB/stackup/board.kdl --locked
```

See [AGENTS.md](AGENTS.md) for the full workflow.

## Working on the web installer

[`installer/`](installer/) talks to the STM32's ROM bootloader (ST AN3155) at 57600 8E1 with Web Serial. The USB
port's RTS and DTR lines work the reset and boot pins ("USB programming port" in [PCB/README.md](PCB/README.md)).
It writes the merged bootloader and application, then the settings page, and never writes option bytes. An
interrupted install still leaves the board reachable over USB: `installer/js/installer.js` explains how.

```sh
cd installer && node --test           # against a simulated STM32 bootloader
cd installer && npm ci && npx playwright install chromium && npx playwright test   # the page in Chromium
python3 -m http.server -d installer   # try the page locally (Web Serial works on localhost)
```

`.github/workflows/installer.yml` publishes the page to GitHub Pages with the latest release's firmware beside it.
To flash by hand, use a release's `maestrocan-<size>-<version>-full.bin` at `0x08000000` with STM32CubeProgrammer.

## License

[MIT](LICENSE). MaestroCAN is not affiliated with or endorsed by Pololu.
