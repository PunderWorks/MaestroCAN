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
The firmware carries the Maestro's serial commands and updates itself over CAN, but hasn't run on a board. The web installer isn't written yet. Gerbers, drills, BOM and placement are in [`PCB/production/`](PCB/production/). The requirements, open questions and
design decisions are in [PCB/README.md](PCB/README.md).

## Repository layout

| Folder | Contents |
|---|---|
| [`PCB/`](PCB/) | Hardware: requirements, the Stackup design (the electrical source of truth), the KiCad board, datasheets and production files |
| [`src/`](src/), `test/` | Firmware and its tests: see [src/README.md](src/README.md) |
| `scripts/` | Circuit simulations, firmware build scripts and the changelog check |
| `ci/` | The pinned Stackup CLI and the PCB sync check that CI runs |
| `manifest.kdl` | Pins the Stackup parts library by commit |

## Working on the hardware

The circuit is written in [Stackup](https://github.com/stackup-eda/stackup) KDL. There are no KiCad
schematics. Check it with:

```sh
stackup check PCB/stackup/board.kdl --locked
```

See [AGENTS.md](AGENTS.md) for the full workflow.

## License

[MIT](LICENSE). MaestroCAN is not affiliated with or endorsed by Pololu.
