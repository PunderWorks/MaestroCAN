# Firmware

Firmware for the MaestroCAN shield (PlatformIO, C++). It joins the CAN bus with a node ID of its own and reports
itself. **It doesn't control the Maestro yet**: carrying the serial commands over CAN comes next, then updates over
CAN and the web installer. It has not run on a real board, because none have been made.

## Builds

One for each Maestro size. They differ in the node name, the default label and the channel count.

| Maestro | Build | Node name |
|---|---|---|
| Micro Maestro 6 | `pio run -e micro6` | `com.punderworks.maestrocan.micro6` |
| Mini Maestro 12 | `pio run -e mini12` | `com.punderworks.maestrocan.mini12` |
| Mini Maestro 18 | `pio run -e mini18` | `com.punderworks.maestrocan.mini18` |
| Mini Maestro 24 | `pio run -e mini24` | `com.punderworks.maestrocan.mini24` |

`pio run` builds all four, and `python3 scripts/firmware/check_images.py` then checks that each carries the right name.

The USB port prints a status line at 115200 baud every 10 seconds, and at once when you press a key.

## Layout

| Path | Contents |
|---|---|
| `main.cpp` | Wires the parts together |
| `core/` | The logic, with no hardware in it. All of it is unit-tested |
| `core/node_joiner.*` | Picks the node ID and moves off one that is in use |
| `core/node_id_log.*` | Saves the ID so that a power cut can't lose it |
| `core/settings.*` | The builder's label and fixed ID, written by the installer |
| `core/maestro_model.h` | The four Maestro sizes and their node names |
| `core/memory_map.h` | Where everything is in flash |
| `hw/` | Thin code for the CAN controller, clock, flash and watchdog |

## Tests

```sh
pio test -e native                             # needs no hardware
scripts/firmware/coverage.sh --fail-under 90   # the same with coverage, as CI runs it
```

How a board picks its ID, and why, is in [PCB/README.md](../PCB/README.md#firmware-plan). The rules for changes are in
[AGENTS.md](../AGENTS.md).
