# Firmware

Firmware for the MaestroCAN shield (PlatformIO, C++). It joins the CAN bus with a node ID of its own, passes
serial bytes between a host such as Amidala and the Maestro, and takes updates over CAN. The
[web installer](../README.md#installing-the-firmware) puts it on a board over USB. It has not run on a real board, because none have been made.

## Builds

Two images for each Maestro size: the application, and the CAN bootloader that installs updates (`boot-micro6` and so
on). The sizes differ in the node name and the default label.

| Maestro | Build | Node name |
|---|---|---|
| Micro Maestro 6 | `pio run -e micro6` | `com.punderworks.maestrocan.micro6` |
| Mini Maestro 12 | `pio run -e mini12` | `com.punderworks.maestrocan.mini12` |
| Mini Maestro 18 | `pio run -e mini18` | `com.punderworks.maestrocan.mini18` |
| Mini Maestro 24 | `pio run -e mini24` | `com.punderworks.maestrocan.mini24` |

`pio run` builds all eight, and `python3 scripts/firmware/check_images.py` then checks that each carries the right name.
A board needs both the first time. This makes one image of them, to write at `0x08000000` over USB:

```sh
python3 scripts/firmware/merge_image.py .pio/build/boot-mini12/firmware.bin .pio/build/mini12/firmware.bin -o full.bin
```

After that, updates over CAN take the application's `firmware.bin` alone. A board refuses an image for another size.

## The Maestro

- **Every serial command works.** The board passes bytes through both ways without reading them.
- **Baud rate:** 9600 until a host asks for another, up to the Maestro's 200,000. The Maestro's factory setting detects
  the rate, and needs 0xAA as the first byte it gets. The Pololu protocol, which Amidala uses, starts every command with it.
  To send compact commands, send 0xAA once first or set a fixed rate in the Maestro Control Center.
- **Errors:** the board reports a health warning while the Maestro's red LED is on (not on a Micro, which has no ERR
  pin) or while the Maestro is off. The Maestro's own "get errors" command says what is wrong and clears it.
- **Restarting it:** the text command `MAESTRO:RESTART` over CAN restarts the Maestro. That stops its script and sends its servos to
  their startup positions, so the board never does it by itself. Amidala has no button for it yet.

The USB port prints a status line at 115200 baud every 10 seconds, and at once when you press a key.

## Layout

| Path | Contents |
|---|---|
| `main.cpp` | The application: wires the parts together |
| `bootloader/main.cpp` | The CAN bootloader |
| `core/` | The logic, with no hardware in it. All of it is unit-tested |
| `core/node_joiner.*` | Picks the node ID and moves off one that is in use |
| `core/node_id_log.*` | Saves the ID so that a power cut can't lose it |
| `core/uart_config.*`, `core/uart_pump.*` | The Maestro's baud rate, and its bytes |
| `core/maestro_lines.*` | RST, ERR, and noticing that the Maestro is off |
| `core/app_flash_sink.*`, `core/boot_plan.*` | Writing an update, and what the bootloader does at reset |
| `core/settings.*` | The builder's label and fixed ID, written by the installer |
| `core/maestro_model.h` | The four Maestro sizes and their node names |
| `core/memory_map.h` | Where everything is in flash |
| `hw/` | Thin code for the CAN controller, clock, flash, watchdog and the Maestro's pins |

## Tests

```sh
pio test -e native                             # needs no hardware
scripts/firmware/coverage.sh --fail-under 90   # the same with coverage, as CI runs it
```

How a board picks its ID, and why, is in [PCB/README.md](../PCB/README.md#firmware-plan). The rules for changes are in
[AGENTS.md](../AGENTS.md).
