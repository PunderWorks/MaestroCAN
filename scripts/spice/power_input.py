#!/usr/bin/env python3
"""SPICE checks for the power input from the Maestro's VIN pin: F_VIN, D_VSYS and D_TVS in board.kdl.

    python3 scripts/spice/power_input.py            # exit 1 on any failure
    python3 scripts/spice/power_input.py --no-tvs   # show why D_TVS is there

The models are generic: an MBR0540 fitted to its 0.51 V maximum at 0.5 A, and a TVS at its datasheet
corners. The fuse is a fixed resistance: its trip isn't simulated. What the Maestro has on its own VIN isn't
published, so it is left out: that is the worst case for ringing. The capacitors after D_VSYS are taken at
2-5 µF, for what ceramics lose under voltage.
"""
import argparse
import sys

from ngspice_harness import NgSpice, report
from spice_lib import corners, run_matrix

RAIL_MAX = 30                      # TPS709.pdf, recommended maximum: the lowest of the parts on VSYS
VR_MAX = 40                        # MBR0540.pdf: reverse voltage
BUCK_START, BUCK_STOP = 4.0, 3.65  # TPS560430.pdf p. 5, UVLO worst case
FUSE = ("0.3", "1.4")              # MF-NSMF.pdf, MF-NSMF035/30X: Rmin, R1max
OWN_LOAD = 0.12                    # this board's supply current at VSYS, A, rounded up


def netlist(source, rfuse="0.3", wire_l="1n", wire_r="1m", cap="2u", ic=0, stop="10m", step="10u", tvs=True):
    clamp = "Dt 0 v DTVS" if tvs else ""
    return f"""* MaestroCAN power input
.model DTVS D(IS=1e-14 N=1.0 RS=1.01 BV=22.3 IBV=1m)
.model DSCH D(IS=2e-6 N=1.05 RS=0.37 BV=40)
{source}
Lw s w {wire_l}
Rw w m {wire_r}
Rf m p {rfuse}
Ds p v DSCH
{clamp}
Cv v 0 {cap} IC={ic}
Rv v 0 100k
Bown v 0 I = V(v) > 3.65 ? {OWN_LOAD} : 0
.tran {step} {stop} UIC
.end
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--no-tvs", action="store_true", help="leave D_TVS out")
    tvs = not parser.parse_args().no_tvs
    sim = NgSpice()
    nodes = ["m", "p", "v"]
    rows = []

    def running(tr, c):
        v = tr["v"][-1]
        return v > BUCK_START, f"VSYS {v:.2f} V, needs {BUCK_START} V to start"
    rows += run_matrix(sim, "running", lambda vin, rfuse: netlist(f"Vin s 0 PWL(0 0 1m {vin})", rfuse),
                       corners(vin=("5", "6", "16"), rfuse=FUSE), nodes, running)

    # Servos pulling the shared supply down, for long enough that the capacitors don't help.
    def sag(tr, c):
        low = min(v for t, v in zip(tr.time, tr["v"]) if t > 1e-3)
        return low > BUCK_STOP, f"VSYS {low:.2f} V, worst-case shutdown at {BUCK_STOP} V"
    rows += run_matrix(sim, "servo sag", lambda to: netlist(f"Vin s 0 PWL(0 5 2m 5 2.1m {to})", FUSE[1], ic=4.5),
                       corners(to=("4.5", "4.3")), nodes, sag)

    # Connected backwards, from dead and with VSYS still charged.
    def reverse(tr, c):
        low, vr = min(tr["v"]), max(b - a for a, b in zip(tr["p"], tr["v"]))
        return low > -0.3 and vr < VR_MAX, f"VSYS {low:.2f} V, D_VSYS holds off {vr:.1f} V of {VR_MAX}"
    rows += run_matrix(sim, "reversed", lambda vin, ic: netlist(f"Vin s 0 {vin}", ic=ic),
                       corners(vin=("-5", "-16"), ic=(0, 15.7)), nodes, reverse)

    # Plugged in live, through the supply leads' inductance.
    def peak(tr, c):
        top = max(tr["v"])
        return top < RAIL_MAX, f"VSYS peaks at {top:.1f} V of {RAIL_MAX}"
    rows += run_matrix(sim, "hot-plug",
                       lambda wire, cap, rfuse: netlist("Vin s 0 PWL(0 0 1u 16)", rfuse, wire, "20m", cap,
                                                        stop="200u", step="0.1u", tvs=tvs),
                       corners(wire=("0.2u", "1u", "3u"), cap=("2u", "5u"), rfuse=FUSE), nodes, peak)

    # A 40 V, 1 ms spike on the servo supply, through 1 ohm: a rough stand-in for a load dump.
    rows += run_matrix(sim, "40 V spike",
                       lambda rfuse: netlist("Vin s 0 PWL(0 16 1m 16 1.01m 40 2m 40 2.1m 16)", rfuse, wire_r="1",
                                             ic=15.7, tvs=tvs),
                       corners(rfuse=FUSE), nodes, peak)
    return report(rows)


if __name__ == "__main__":
    sys.exit(main())
