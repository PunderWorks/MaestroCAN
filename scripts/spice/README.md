# SPICE checks

ngspice through KiCad's bundled `libngspice`. `ngspice_harness.py` and `spice_lib.py` are copied from
the `pcb-design` skill so these run without it. Each script exits 1 if a check fails, and CI runs them all.

| Script | Checks |
|---|---|
| `ngspice_harness.py --selftest` | The simulator works |
| `power_input.py` | Power from the Maestro's VIN pin: voltage drops, servo sag, reversed supply, hot-plug and a surge |
| `maestro_serial.py` | The Maestro's signal pins: serial levels at 200 kbit/s, RST and TXIN, and one board powered without the other |
| `usb_boot.py` | The USB port: automatic reset into the bootloader, consoles, and starting from a weak USB port |

The component values in each script are copies. Change them together with `PCB/stackup/board.kdl`.
Results are in [PCB/README.md](../../PCB/README.md), under each section; what each one leaves out is in the
script's header.
