#!/usr/bin/env python3
"""SPICE checks for the USB programming port: Q_NRST, R_NRST, Q_BOOT, Cnrst, R_BOOT, D_USB and
R_VBUS in board.kdl.

    python3 scripts/spice/usb_boot.py                 # exit 1 on any failure
    python3 scripts/spice/usb_boot.py --cnrst 0.1u    # show why Cnrst isn't the usual 100 nF
    python3 scripts/spice/usb_boot.py --fet           # show why Q_NRST is an NPN, not another BSS138

The BSS84 is a generic Level-1 model at its datasheet threshold corners, the MMBT3904 a generic fit. The computer changes RTS and
DTR one after the other, so each order and gap is tried; the gaps are assumed, up to 5 ms. The MCU reads
BOOT0 somewhere between NRST's low and high thresholds, so BOOT0 has to be right for that whole rise.
The buck is a constant-power load that starts at its worst-case threshold.
"""
import argparse
import sys

from ngspice_harness import NgSpice, report, value_at
from spice_lib import corners, nmos, npn, pmos, run_matrix

VDD = 3.3
VIH, VIL = 0.7 * VDD, 0.3 * VDD   # STM32C092.pdf (DS14720), I/O and NRST characteristics
RPU = ("25k", "55k")              # DS14720: NRST pull-up min, max
VTHP = ("0.9", "2.0")             # BSS84.pdf p. 2
VOH = 2.7                         # CH340.pdf 6.3: VCC - 0.6
BUCK_START, BUCK_STOP = 4.0, 3.65  # TPS560430.pdf p. 5, worst case
RESET, SWAP = 20e-3, 60e-3        # reset asserted; then swapped for BOOT0 (or released)
END = 260e-3


def edges(start, *changes):
    """PWL for an active-low line: (time, level) changes with 1 µs edges."""
    level, points = start, [f"0 {start}"]
    for t, new in changes:
        points += [f"{t:.6f} {level}", f"{t + 1e-6:.6f} {new}"]
        level = new
    return "PWL(" + " ".join(points) + ")"


def control(rts, dtr, vthp, rpu, cnrst, fet=False):
    """CH340X pins at `rts` and `dtr`, through Q_NRST and Q_BOOT."""
    q_nrst = "M1 nrst dtr rts rts NM W=1u L=1u\nD1 rts nrst DB" if fet else "Rb1 dtr b 100k\nQ1 nrst b rts QN"
    return f"""* USB auto-reset
{nmos("NM", 1.5, kp=0.056)}
{npn("QN")}
{pmos("PM", float(vthp), kp=1 / (10 * (5 - float(vthp))))}
.model DB D(IS=1e-12 N=1.0 RS=0.5 BV=50)
Vdd vdd 0 {VDD}
Vr r0 0 {rts}
Rr r0 rts 100
Vd d0 0 {dtr}
Rd d0 dtr 100
Rp vdd nrst {rpu}
Cn nrst 0 {cnrst} IC={VDD}
{q_nrst}
M2 boot dtr rts rts PM W=1u L=1u
D2 boot rts DB
Rb boot 0 10k
Cb boot 0 20p
.tran 20u {END} UIC
.end
"""


def power(vbus, lead, cable="0.2u", runs=True):
    """A USB port through its cable, D_USB and the buck's input. The buck draws 0.42 W once it starts."""
    return f"""* Start from USB
.model DSCH D(IS=2e-6 N=1.05 RS=0.19 BV=40)
.model SWL SW(RON=1 ROFF=1G VT={(BUCK_START + BUCK_STOP) / 2} VH={(BUCK_START - BUCK_STOP) / 2})
Vb s 0 PWL(0 0 100u {vbus})
Lc s a {cable}
Rc a vbus {lead}
Cv vbus 0 0.7u
Rv vbus 0 4.7k
Iu vbus 0 12m
D1 vbus vsys DSCH
Cs vsys 0 1.5u
Von one 0 1
Son one on vsys 0 SWL
Ron on 0 1k
Cd on 0 1u
Bl vsys 0 I = V(on) > 0.5 ? {0.42 if runs else 0}/max(V(vsys), 3) : 100u
.tran 5u 20m UIC
.end
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cnrst", default=None, help="one value instead of 2.2 µF -30/+20 %%")
    parser.add_argument("--fet", action="store_true")
    args = parser.parse_args()
    one = args.cnrst
    caps = (one,) if one else ("1.5u", "2.6u")
    sim = NgSpice()
    parts = dict(vthp=VTHP, rpu=RPU, cnrst=caps)
    nodes = ["nrst", "boot"]
    rows = []

    def rise(tr):
        """(lowest NRST in reset, times NRST passes VIL and VIH afterwards)"""
        low = min(v for t, v in zip(tr.time, tr["nrst"]) if RESET < t <= SWAP)
        after = [(t, v) for t, v in zip(tr.time, tr["nrst"]) if t > SWAP]
        return low, next((t for t, v in after if v > VIL), None), next((t for t, v in after if v > VIH), None)

    # RTS only, then DTR only. gap > 0: RTS released first; gap < 0: DTR asserted first.
    def boot_net(gap, **c):
        g = float(gap) * 1e-3
        return control(edges(VOH, (RESET, 0), (SWAP + max(-g, 0), VOH)), edges(VOH, (SWAP + max(g, 0), 0)), fet=args.fet, **c)

    def boots(want):
        def check(tr, c):
            low, t1, t2 = rise(tr)
            if low > VIL or t1 is None or t2 is None:
                return False, f"NRST low {low:.2f} V, or never released"
            levels = [v for t, v in zip(tr.time, tr["boot"]) if t1 - 50e-6 <= t <= t2]
            ok = min(levels) > VIH if want else max(levels) < VIL
            seen = min(levels) if want else max(levels)
            return ok, f"BOOT0 {seen:.2f} V while NRST rises, {(t1 - SWAP) * 1e3:.0f}-{(t2 - SWAP) * 1e3:.0f} ms after"
        return check
    rows += run_matrix(sim, "bootloader", boot_net, corners(gap=("-5", "0", "5"), **parts), nodes, boots(True))

    # RTS only, then neither: a plain restart after flashing.
    rows += run_matrix(sim, "restart", lambda **c: control(edges(VOH, (RESET, 0), (SWAP, VOH)), str(VOH), **c),
                       corners(**parts), nodes, boots(False))

    # Both asserted and held, as a serial console does, or the CH340X unpowered: the MCU must run its app.
    def runs(tr, c):
        n, b = value_at(tr.time, tr["nrst"], END * 0.95), value_at(tr.time, tr["boot"], END * 0.95)
        return n > VIH and b < VIL, f"NRST {n:.2f} V, BOOT0 {b:.2f} V"
    rows += run_matrix(sim, "console open, or USB unplugged", lambda **c: control("0", "0", **c), corners(**parts), nodes, runs)

    # Weak ports: 4.4 V is the least a USB port may supply; the lead is the cable and connector.
    def starts(tr, c):
        t_on = next((t for t, v in zip(tr.time, tr["on"]) if v > 0.5), None)
        if t_on is None:
            return False, f"never starts: VSYS {tr['vsys'][-1]:.2f} V of {BUCK_START}"
        low = min(v for t, v in zip(tr.time, tr["vsys"]) if t > t_on + 2e-4)
        return low > BUCK_STOP, f"VSYS {low:.2f} V running, needs {BUCK_STOP} V"

    def reaches(tr, c):
        v = tr["vsys"][-1]
        return v > BUCK_START, f"VSYS reaches {v:.2f} V, needs {BUCK_START} V"
    rows += run_matrix(sim, "before start, from USB", lambda **c: power(runs=False, **c),
                       corners(vbus=("4.4", "4.75"), lead=("0.1", "0.5")), ["vsys"], reaches)
    rows += run_matrix(sim, "start from USB", power, corners(vbus=("4.4", "4.75", "5.25"), lead=("0.1", "0.5")),
                       ["vsys", "on"], starts)
    return report(rows)


if __name__ == "__main__":
    sys.exit(main())
