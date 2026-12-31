# MaestroCAN

A small shield that puts a [Pololu Maestro](https://www.pololu.com/category/102/maestro-usb-servo-controllers)
servo controller on a CAN bus. It mounts underneath the Maestro and connects to its power and serial
pins.

- **Maestros:** as many of the family as possible: Mini Maestro 12, 18 and 24, and the Micro Maestro 6
  if its different pinout can be made to fit
- **Power:** 5–16 V in on a WAGO lever terminal, the same range as the Maestro's own VIN
- **CAN:** two 3-pin JST-XH connectors (1 GND, 2 CANL, 3 CANH, the PunderWorks CAN standard) for
  daisy-chaining, and a TERM jumper for the 120 Ω termination resistor
- **Model selection:** the firmware needs to know how many servo channels are fitted, by detecting the
  Maestro, by a setting, or both

Status: requirements stage. No circuit, board or firmware yet. The requirements, open questions and
design decisions are in [PCB/README.md](PCB/README.md).

## Repository layout

| Folder | Contents |
|---|---|
| [`PCB/`](PCB/) | Hardware: requirements, and the Stackup design (the electrical source of truth). The KiCad board, datasheets and production files will join it |
| [`src/`](src/) | Firmware (not started yet) |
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
