#!/usr/bin/env python3
"""SPICE checks for the power input: Q_REV, D_IN, D_REV, F_MAESTRO, D_VSYS and C_BULK in board.kdl.

    python3 scripts/spice/power_input.py             # exit 1 on any failure
    python3 scripts/spice/power_input.py --no-bulk   # show hot-plug and load steps without C_BULK

The models are generic: a Level-1 MOSFET fitted to the DMP4015SK3's worst case (threshold 2.5 V, 15 mΩ
at VGS -4.5 V) with its body diode, a TVS and zener at their datasheet corners, and an SS14 fitted to its
0.55 V maximum at 1 A. The fuse is a fixed resistance: its trip isn't simulated.
"""
import argparse
import sys

from ngspice_harness import NgSpice, report
from spice_lib import corners, pmos, run_matrix

VTH, KP = 2.5, 33                 # DMP4015SK3.pdf p. 2: |VGS(th)| max; KP gives 15 mΩ at VGS -4.5 V
VDS_MAX, VGS_MAX = 40, 25         # DMP4015SK3.pdf p. 2, absolute maximums
RAIL_MAX = 30                     # lowest recommended maximum past Q_REV: TPS709.pdf p. 4
BUCK_START, BUCK_STOP = 4.0, 3.65  # TPS560430.pdf p. 5, UVLO worst case
MAESTRO_MIN = 5.0                 # Pololu 0J40, 1.b
FUSE = ("0.045", "0.15")          # MF-LSMF.pdf p. 1: Rmin, R1max
OWN_LOAD = 0.12                   # this board's supply current at VSYS, A, rounded up

HOLD, TRIP = 1.85, 3.7            # MF-LSMF.pdf p. 1, at 23 °C


def netlist(source, load="Rl m 0 1k", rfuse="0.045", wire_l="1n", wire_r="1m", bulk=True, ic=0, stop="10m",
            step="10u"):
    cbulk = f"Cb p cb 80u IC={ic}\nRcb cb 0 0.34" if bulk else ""
    return f"""* MaestroCAN power input
{pmos("PM", VTH, kp=KP)}
.model DBODY D(IS=1e-9 N=1.0 RS=0.01 BV=45)
.model DTVS D(IS=1e-14 N=1.0 RS=0.35 BV=22.1 IBV=1m)
.model DZEN D(IS=1e-14 N=1.0 RS=10 BV=12.7 IBV=5m)
.model DSCH D(IS=2e-6 N=1.05 RS=0.19 BV=40)
{source}
Lw s w {wire_l}
Rw w in {wire_r}
Dt1 mid in DTVS
Dt2 mid 0 DTVS
M1 in gate p p PM W=1u L=1u
Dbody in p DBODY
Dz gate p DZEN
Rg gate 0 100k
{cbulk}
Rf p m {rfuse}
Cm m 0 10u IC={ic}
{load}
Ds p v DSCH
Cv v 0 1.5u IC={max(ic - 0.3, 0)}
Bown v 0 I = V(v) > 3.65 ? {OWN_LOAD} : 0
.tran {step} {stop} UIC
.end
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--no-bulk", action="store_true")
    bulk = not parser.parse_args().no_bulk
    sim = NgSpice()
    nodes = ["in", "gate", "p", "m", "v"]
    vds = lambda tr: max(abs(a - b) for a, b in zip(tr["in"], tr["p"]))
    vgs = lambda tr: max(abs(a - b) for a, b in zip(tr["gate"], tr["p"]))
    rows = []

    # Connected backwards, from dead and straight after running (C_BULK still charged).
    def reverse(tr, c):
        low = min(tr["p"])
        return low > -0.3 and vds(tr) < VDS_MAX, f"board sees {low:.2f} V, VDS {vds(tr):.1f} V of {VDS_MAX}"
    rows += run_matrix(sim, "reversed", lambda vin, ic: netlist(f"Vin s 0 PWL(0 0 1m 0 1.1m {vin})", ic=ic, bulk=bulk),
                       corners(vin=("-5", "-16"), ic=(0, 16)), nodes, reverse)

    # Steady state. The Maestro only has to stay at 5 V where the README says it will.
    def running(tr, c):
        m, v, i = tr["m"][-1], tr["v"][-1], float(c["amps"])
        ok = v > BUCK_START and (m >= MAESTRO_MIN or float(c["vin"]) < 5.4)
        return ok, f"Maestro {m:.2f} V, VSYS {v:.2f} V, Q_REV drops {(tr['in'][-1] - tr['p'][-1]) * 1e3:.0f} mV"
    rows += run_matrix(sim, "running",
                       lambda vin, amps, rfuse: netlist(f"Vin s 0 PWL(0 0 1m {vin})", f"Il m 0 PWL(0 0 3m 0 4m {amps})",
                                                        rfuse, bulk=bulk),
                       corners(vin=("5", "5.4", "6", "16"), amps=("0.05", str(HOLD)), rfuse=FUSE), nodes, running)

    # Plugged in live: a hard 1 µs edge through the supply leads' inductance.
    def hotplug(tr, c):
        top = max(tr["p"])
        return top < RAIL_MAX and vgs(tr) < VGS_MAX, f"peak {top:.1f} V of {RAIL_MAX}, VGS {vgs(tr):.1f} V of {VGS_MAX}"
    rows += run_matrix(sim, "hot-plug", lambda wire: netlist("Vin s 0 PWL(0 0 1u 16)", wire_l=wire, wire_r="20m", bulk=bulk,
                                                             stop="1m", step="0.1u"),
                       corners(wire=("0.2u", "1u", "3u")), nodes, hotplug)

    # A surge that the TVS clamps to its 29.2 V maximum.
    rows += run_matrix(sim, "surge", lambda vin: netlist(f"Vin s 0 PWL(0 16 1m 16 1.01m {vin} 2m {vin} 2.1m 16)", ic=16, bulk=bulk),
                       corners(vin=("29.2",)), nodes, hotplug)

    # Servos starting, through short and long supply leads: this board must keep running through the sag, up to the
    # fuse's trip current. 8 A is what a stalled group can pull until the fuse trips (2.5 s at most): on 5 V the
    # board may reset, a known limit in PCB/README.md, so that case is shown but doesn't fail.
    def step(tr, c):
        low = min(b for a, b in zip(tr.time, tr["v"]) if a > 2e-3)
        known = c["vin"] == "5" and c["amps"] == "8"
        note = " (known limit: may reset)" if known and low <= BUCK_STOP else ""
        return low > BUCK_STOP or known, f"VSYS dips to {low:.2f} V, limit {BUCK_STOP} V{note}"
    rows += run_matrix(sim, "servo step",
                       lambda vin, amps, lead: netlist(f"Vin s 0 {vin}", f"Il m 0 PWL(0 0 2m 0 2.01m {amps})", "0.15", "1u", lead,
                                                 bulk, ic=float(vin), stop="30m"),
                       corners(vin=("5", "6"), amps=(str(HOLD), str(TRIP), "8"), lead=("1m", "30m", "100m")), nodes, step)
    return report(rows)


if __name__ == "__main__":
    sys.exit(main())
