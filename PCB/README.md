# MaestroCAN hardware

The electrical design is Stackup KDL in [`stackup/`](stackup/) (`board.kdl`, plus local parts in
`parts.kdl`), still empty. The KiCad project (`MaestroCAN.*`) will be laid out from it.
Manufacturer datasheets go in `datasheets/`, with their source URLs in `datasheets/manifest.json`.

```sh
stackup check PCB/stackup/board.kdl --locked     # check the design
```

## Requirements

| Area | Requirement |
|---|---|
| Function | Puts a Pololu Maestro on a CAN bus. |
| Mounting | A small shield that sits underneath the Maestro. |
| Maestro support | As many models as possible. |
| Model selection | The firmware must know how many servo channels the fitted Maestro has: detected, set, or both. Method open. |
| Power | 5–16 V in, the same as the Maestro's VIN, on a WAGO lever terminal like the other boards. |
| CAN | PunderWorks CAN standard: two 3-pin JST-XH connectors (`1 CAN_GND, 2 CANL, 3 CANH`) for daisy-chaining, and a TERM jumper for the 120 Ω termination. |
| MCU | Probably DroidCANBridge's setup: STM32C092FCP6 (TSSOP-20). Not final. |
| Programming | Open. DroidCANBridge uses a 6-pin FTDI header with DTR auto-reset and a boot button. |
| Assembly | Open. DroidCANBridge has SMD parts assembled by JLCPCB, and through-hole connectors soldered by hand. |

## The Maestro family

From Pololu's [Maestro User's Guide](https://www.pololu.com/docs/0J40) (sections 1.a, 1.b, 4.e and
5) and product pages, read 2026-12-30.

| | Micro 6 | Mini 12 | Mini 18 | Mini 24 |
|---|---|---|---|---|
| Pololu item (assembled) | 1350 | 1352 | 1354 | 1356 |
| Board (in) | 0.85 × 1.20 | 1.10 × 1.42 | 1.10 × 1.80 | 1.10 × 2.30 |
| Mounting hole spacing (in) | 0.65 × 0.575 | 1.2 × 0.5 | 1.58 × 0.5 | 1.5 × 0.5 |
| Control header, in order | GND, VIN, RX, TX, RST | GND, VIN, RX, TX, RST, ERR, TXIN | same as 12 | same as 12 |
| Free 5 V output current | about 20 mA | about 50 mA | about 50 mA | about 50 mA |

- **The three Minis share one control header**, in the same order and, in the guide's pictures, at the
  same distance from the USB end. One footprint should fit all three. Measure real boards before
  relying on that: the guide gives no dimensions for the header.
- **The Micro is different.** Its 5-pin header runs along another edge, and it has no ERR or TXIN.
  Supporting it needs a second set of holes.
- **Mounting holes** are 0.086 in, for #2 or M2 screws, two per board. The spacing differs on every model.
- **RX wants more than 4 V.** It is 0–5 V TTL. The guide says 3.3 V may work but should be boosted above
  4 V, and that RX must not go above 5 V. TX is 0–5 V, too high for a 3.3 V pin that isn't 5 V tolerant.
- **RST** is pulled up inside the Maestro; low holds it off. **ERR** goes high with the red LED and is
  only weakly pulled low.
- **Serial** is 8N1, up to 200 kbit/s fixed or 115.2 kbit/s with baud detection. The factory
  setting is UART with baud detection, which needs a 0xAA byte first.

## Open questions

1. **Power input circuit.** DroidCANBridge's can't be copied: its AP2112K regulator is rated for 6.0 V
   (6.5 V absolute maximum), and this input reaches 16 V. A series Schottky diode for reverse protection
   is also a problem if it feeds the Maestro, because a 5 V supply would then arrive below the Maestro's
   5 V minimum. The Maestro's own 5 V output has too little spare current to count on.
2. **Servo power.** The Maestro's servo rail has its own terminals. If a builder fits the Maestro's
   VSRV=VIN jumper, servo current could flow through this board. Decide whether that is supported (and
   size the WAGO, copper and header for it) or forbidden.
3. **Mating with the Maestro.** The board goes underneath, but assembled Maestros have their pins pointing
   up. Decide which versions are supported (the partial kits, sold without soldered headers, or assembled ones)
   and how they connect.
4. **Finding the model.** The guide documents no serial command that reports the model or channel
   count. Candidates, all to be tried on real boards:
   - *Mini or Micro:* on a Mini, TXIN is passed through to TX, so a pulse on TXIN should appear on TX.
     A Micro has no TXIN.
   - *12, 18 or 24:* ask for the position of channels 12 and 18, then read the error flags. A channel
     that doesn't exist may raise the serial protocol error, but the guide doesn't say so. Reading the
     flags also clears them, which would hide a real error.
   - *Setting:* a solder jumper, a small switch, or a value stored over CAN. Worth having as an
     override whichever detection works.
5. **Which control pins to connect** beyond GND, VIN, RX and TX: RST lets the firmware restart the
   Maestro, ERR reports errors without polling, and TXIN is only needed for detection.
6. **What the firmware does.** Either pass Maestro serial bytes through, as DroidCANBridge does with its
   Pololu Maestro profile and Amidala already supports, or speak servo commands over CAN. New message
   types and this board's node IDs would be added in PunderCAN.

## Starting points from the other boards

Not decisions yet. These are already worked out, so consider them first.

- **CAN:** DroidCANBridge's TCAN334GDR transceiver, and its resettable fuse between CAN_GND and board GND
  (its 30 V rating also covers a 16 V input).
- **CAN clock:** DroidCANBridge V1.1's 20 MHz crystal. The chip's internal oscillator can drift too far
  for CAN in a warm dome.
- **Serial levels:** DroidCANBridge's open-drain TX with a pull-up to 5 V, and its BSS138 on RX. Here the
  pull-up needs a 5 V rail that stays at or below 5 V, not the raw input.

## Decisions

None yet. Record each one here with its reasoning.
