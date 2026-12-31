# SPICE checks

ngspice through KiCad's bundled `libngspice`. `ngspice_harness.py` and `spice_lib.py` are copied from
the `pcb-design` skill so these run without it. Each script exits 1 if a check fails, and CI runs them all.

| Script | Checks |
|---|---|
| `ngspice_harness.py --selftest` | The simulator works |
| `power_input.py` | Power input: reversed supply, voltage drops, hot-plug, surge, and servo load steps |

The component values in each script are copies. Change them together with `PCB/stackup/board.kdl`.
Results are in [PCB/README.md](../../PCB/README.md#power-input); what each one leaves out is in the
script's header.
