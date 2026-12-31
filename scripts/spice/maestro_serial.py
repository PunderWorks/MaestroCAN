#!/usr/bin/env python3
"""SPICE checks for the Maestro's signal pins: Q_MRX, Q_MTX, Q_RST, Q_TXIN and their resistors in board.kdl.

    python3 scripts/spice/maestro_serial.py             # exit 1 on any failure
    python3 scripts/spice/maestro_serial.py --direct    # show why the BSS138s are there

The BSS138 is a generic Level-1 model at its datasheet threshold corners, 6 Ω at VGS 4.5 V, with its body
diode and capacitances. Pololu publishes no electrical data for the Maestro's pins, so its side is assumed:
a 100 Ω TX driver, a 10-50 kΩ pull-up on RST and TXIN, 50-100 pF on each line, and clamp diodes to its
supply. An unpowered board is a rail held at 0 V, the worst case for back-feed.
"""
import argparse
import sys

from ngspice_harness import NgSpice, report, value_at
from spice_lib import corners, nmos, run_matrix

BIT = 5e-6                       # 200 kbit/s, the Maestro's fastest (Pololu 0J40, 5.a)
VTH = ("0.8", "1.5")             # BSS138.pdf, electrical characteristics: VGS(th) min, max
VIH, VIL = 0.7, 0.3              # STM32C092.pdf (DS14720): fraction of VDD
PIN_OFF_MAX = 4.0                # DS14720 Table 21: VDD + 4.0 V with VDD = 0
RX_HIGH, RX_LOW = 4.0, 0.8       # Pololu 0J40, 1.b: RX over 4 V. Low: TTL, assumed
V3 = ("3.2", "3.4")              # +3V3, wider than the buck's tolerance
V5 = ("4.2", "5.1")              # +5V_REF: a 5 V input at worst case, to +2 %
CLOAD = ("50p", "100p")


def fet(name, d, g, s):
    return f"""M{name} {d} {g} {s} {s} NM W=1u L=1u
Db{name} {s} {d} DBODY
Cgs{name} {g} {s} 21p
Cgd{name} {g} {d} 6p
Cds{name} {d} {s} 7p"""


def models(vth):
    kp = 1 / (6 * (4.5 - float(vth)))
    return f"""{nmos("NM", vth, kp=kp)}
.model DBODY D(IS=1e-12 N=1.0 RS=0.5 BV=50)
.model DCLAMP D(IS=1e-14 N=1.0 RS=20)
.model SWM SW(RON=30 ROFF=1G VT=0.5 VH=0.1)"""


# Alternating bits, starting high. Checked in the middle of a low and a high bit.
BITS = f"PULSE(0 1 {BIT} 20n 20n {BIT} {2 * BIT})"
MID_LOW, MID_HIGH = 7.5 * BIT, 8.5 * BIT


def to_maestro(v3, v5, vth, cload):
    """MCU's open-drain TX to the Maestro's RX."""
    return f"""* MCU to Maestro
{models(vth)}
V3 v3 0 {v3}
V5 v5 0 {v5}
Vb b 0 {BITS}
S1 mcu 0 b 0 SWM
Rs v3 mcu 4.7k
Cs mcu 0 15p
{fet("1", "mrx", "v3", "mcu")}
Rd v5 mrx 4.7k
Cd mrx 0 {cload}
.tran 20n {10 * BIT}
.end
"""


def from_maestro(v3, vm, vth, cload):
    """The Maestro's push-pull TX to the MCU's RX."""
    return f"""* Maestro to MCU
{models(vth)}
V3 v3 0 {v3}
Vm b 0 PULSE({vm} 0 {BIT} 20n 20n {BIT} {2 * BIT})
Rm b mtx 100
Cm mtx 0 {cload}
{fet("1", "mtx", "v3", "mcu")}
Rs v3 mcu 4.7k
Cs mcu 0 15p
.tran 20n {10 * BIT}
.end
"""


def half_powered(v3, vm, direct=False):
    """All lines with one side off. +5V_REF follows neither: it is off with the Maestro on USB only."""
    q1 = "Rx1 mrx mcutx 1" if direct else fet("1", "mrx", "v3", "mcutx")
    q2 = "Rx2 mtx mcurx 1" if direct else fet("2", "mtx", "v3", "mcurx")
    return f"""* One board on, the other off
{models("0.8")}
V3 v3 0 PWL(0 0 10u {v3})
Vm vm 0 PWL(0 0 10u {vm})
R1 v3 mcutx 4.7k
R2 v3 mcurx 4.7k
{q1}
{q2}
Rrx vm mrx 47k
Drx mrx vm DCLAMP
Rtx vm mtx 100
Rt err vm 100
Re1 err sense 56k
Re2 sense 0 100k
Rrst vm rst 10k
Drst rst vm DCLAMP
Rg g 0 100k
{fet("3", "rst", "g", "0")}
.tran 0.2u 200u UIC
.end
"""


def switch_low(vth, pull):
    """RST or TXIN pulled low from a 3.2 V GPIO against the Maestro's pull-up."""
    return f"""* RST and TXIN
{models(vth)}
Vg g 0 PWL(0 0 10u 0 10.1u 3.1)
Rg g 0 100k
Vm vm 0 5.25
Rp vm rst {pull}
Cl rst 0 100p
{fet("1", "rst", "g", "0")}
.tran 50n 50u
.end
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--direct", action="store_true")
    direct = parser.parse_args().direct
    sim = NgSpice()
    rows = []

    def maestro_reads(tr, c):
        lo, hi = value_at(tr.time, tr["mrx"], MID_LOW), value_at(tr.time, tr["mrx"], MID_HIGH)
        return lo < RX_LOW and hi > RX_HIGH, f"Maestro RX low {lo:.2f} V of {RX_LOW}, high {hi:.2f} V of {RX_HIGH}"
    rows += run_matrix(sim, "to Maestro", to_maestro, corners(v3=V3, v5=V5, vth=VTH, cload=CLOAD), ["mrx", "mcu"],
                       maestro_reads)

    def mcu_reads(tr, c):
        v3 = float(c["v3"])
        lo, hi = value_at(tr.time, tr["mcu"], MID_LOW), value_at(tr.time, tr["mcu"], MID_HIGH)
        return lo < VIL * v3 and hi > VIH * v3, f"MCU RX low {lo:.2f} V of {VIL * v3:.2f}, high {hi:.2f} V of {VIH * v3:.2f}"
    rows += run_matrix(sim, "from Maestro", from_maestro, corners(v3=V3, vm=("4.5", "5.25"), vth=VTH, cload=CLOAD),
                       ["mtx", "mcu"], mcu_reads)

    # Maestro on its own USB, this board off: no MCU pin over its unpowered limit, and RST stays high.
    def mcu_off(tr, c):
        pins = {n: max(tr[n]) for n in ("mcutx", "mcurx", "sense")}
        rst = tr["rst"][-1]
        worst = max(pins, key=pins.get)
        return pins[worst] < PIN_OFF_MAX and rst > 4, f"highest pin {worst} {pins[worst]:.2f} V of {PIN_OFF_MAX}, RST {rst:.2f} V"
    rows += run_matrix(sim, "MCU off, Maestro on", lambda vm: half_powered(0, vm, direct), corners(vm=("5.25",)),
                       ["mcutx", "mcurx", "sense", "rst"], mcu_off)

    # This board on, the Maestro off (its fuse tripped): how much the pull-ups feed into it.
    def maestro_off(tr, c):
        ma = sum((float(c["v3"]) - tr[n][-1]) / 4.7 for n in ("mcutx", "mcurx"))
        return ma < 2, f"{ma:.2f} mA into the unpowered Maestro, MCU RX sits at {tr['mcurx'][-1]:.2f} V"
    rows += run_matrix(sim, "MCU on, Maestro off", lambda v3: half_powered(v3, 0, direct), corners(v3=("3.4",)),
                       ["mcutx", "mcurx"], maestro_off)

    def pulled(tr, c):
        return tr["rst"][-1] < RX_LOW, f"line at {tr['rst'][-1] * 1e3:.0f} mV"
    rows += run_matrix(sim, "RST/TXIN low", switch_low, corners(vth=VTH, pull=("10k", "50k")), ["rst"], pulled)
    return report(rows)


if __name__ == "__main__":
    sys.exit(main())
