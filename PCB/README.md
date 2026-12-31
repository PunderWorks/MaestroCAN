# MaestroCAN hardware

The electrical design is Stackup KDL in [`stackup/`](stackup/) (`board.kdl`, plus local parts in
`parts.kdl`), still empty. The KiCad project (`MaestroCAN.*`) will be laid out from it.
Manufacturer datasheets and Pololu's dimension drawings are in [`datasheets/`](datasheets/), with their source URLs in `datasheets/manifest.json`.

```sh
stackup check PCB/stackup/board.kdl --locked     # check the design
```

## Requirements

| Area | Requirement |
|---|---|
| Function | Puts a Pololu Maestro on a CAN bus. |
| Mounting | A small shield that plugs onto the Maestro's control header from above. It must clear the headers, plugs and USB connector of every supported model. |
| Maestro support | Fully assembled boards, unmodified. The Mini 12, 18 and 24 come first; the Micro 6 is supported too, with its own holes if it needs them. |
| Model selection | The firmware must know how many servo channels the fitted Maestro has: detected, set, or both. Method open. |
| Power | 5–16 V in, the same as the Maestro's VIN, on a WAGO lever terminal like the other boards. It can also power the servos through the control header, so builders don't need the Maestro's screw terminals. No power output. |
| Control | Everything the Maestro does over serial must work over CAN, on every channel. The firmware passes the serial commands through, as a specialized DroidCANBridge. |
| CAN | PunderWorks CAN standard: two 3-pin JST-XH connectors (`1 CAN_GND, 2 CANL, 3 CANH`) for daisy-chaining, and a TERM jumper for the 120 Ω termination. |
| MCU | Probably DroidCANBridge's setup: STM32C092FCP6 (TSSOP-20). Not final. |
| Programming | Open. DroidCANBridge uses a 6-pin FTDI header with DTR auto-reset and a boot button. |
| Assembly | Open. DroidCANBridge has SMD parts assembled by JLCPCB, and through-hole connectors soldered by hand. |

## The Maestro family

From Pololu's [Maestro User's Guide](https://www.pololu.com/docs/0J40) (sections 1.a, 1.b, 4.e and
5) and product pages, read 2026-12-30. Positions are from Pololu's
dimension drawings, seen from the top with the USB end up. They match Pololu's drill files.

| | Micro 6 | Mini 12 | Mini 18 | Mini 24 |
|---|---|---|---|---|
| Pololu item (assembled) | 1350 | 1352 | 1354 | 1356 |
| Board (in) | 0.85 × 1.20 | 1.10 × 1.42 | 1.10 × 1.80 | 1.10 × 2.30 |
| Mounting hole spacing (in) | 0.65 × 0.575 | 1.2 × 0.5 | 1.58 × 0.5 | 1.5 × 0.5 |
| Control header, in order | GND, VIN, RX, TX, RST | GND, VIN, RX, TX, RST, ERR, TXIN | same as 12 | same as 12 |
| GND pin, from the USB-end edge (in) | 0.440 | 0.420 | 0.420 | 0.420 |
| Header row, from the left edge (in) | 0.060 | 0.060 | 0.060 | 0.060 |
| Mounting holes, from the left and USB-end edges (in) | (0.100, 0.100), (0.750, 0.675) | (0.600, 0.120), (0.100, 1.320) | (0.600, 0.120), (0.100, 1.700) | (0.600, 0.120), (0.100, 1.620) |
| Nearest servo pin to the header row (in) | 0.130 to the side | 0.780 across | 0.780 across | 0.780 across |
| Free 5 V output current | about 20 mA | about 50 mA | about 50 mA | about 50 mA |

- **One 7-pin socket fits every model.** The header is on the same edge of all four, at 0.1 in pitch, with GND
  nearest the USB end. The Micro's five pins are the Minis' first five in the same order. ERR and
  TXIN of the socket are then empty.
- **On the Micro, the socket's end is close to the servo pins.** They start at 0.190 in from the edge,
  0.940 in from the USB end, level with the socket's ERR position. That leaves 0.13 in between pin centres:
  about 0.03 in between a standard socket body and a servo plug. So past 0.85 in from the USB end, the shield must
  not reach inward beyond the socket.
- **Heights above the Maestro's board:** USB connector 4.2 mm, header pins 8.5 mm, screw terminal 8.4 mm,
  VSRV=VIN jumper 9.0 mm. Fitted servo plugs stand taller, so the shield must not cover the servo pins.
- **Mounting holes** are 0.086 in, for #2 or M2 screws, two per board (tolerance ±0.005 in). The
  hole near the USB end is in the same place on all three Minis, so one standoff there can support the shield on any of
  them. The Micro's holes are elsewhere.
- **RX wants more than 4 V.** It is 0–5 V TTL. The guide says 3.3 V may work but should be boosted above
  4 V, and that RX must not go above 5 V. TX is 0–5 V, too high for a 3.3 V pin that isn't 5 V tolerant.
- **Servo power** goes to the rail through a 2-pin 0.1 in header on every Mini, and also a screw terminal on
  the 18 and 24. The VSRV=VIN jumper is a 2-pin header that joins the rail to VIN, in a different
  place on each Mini. The Micro has no such jumper: the guide has you solder a wire. A straining servo draws
  about 1 A.
- **USB** is how the Maestro is configured, so its connector has to stay reachable.
- **RST** is pulled up inside the Maestro; low holds it off. **ERR** goes high with the red LED and is
  only weakly pulled low.
- **Serial** is 8N1, up to 200 kbit/s fixed or 115.2 kbit/s with baud detection. The factory
  setting is UART with baud detection, which needs a 0xAA byte first.

## Open questions

1. **Power input circuit.** DroidCANBridge's can't be copied: its AP2112K regulator is rated for 6.0 V
   (6.5 V absolute maximum), and this input reaches 16 V. A series Schottky diode for reverse protection
   is also a problem if it feeds the Maestro, because a 5 V supply would then arrive below the Maestro's
   5 V minimum. The Maestro's own 5 V output has too little spare current to count on.
2. **Servo current limit.** All of it passes one VIN pin, one GND pin and the Maestro's VSRV=VIN jumper.
   Pins of this kind are typically rated about 3 A. Confirm it from the chosen socket's datasheet, then decide
   whether the board needs a fuse to enforce it. The input voltage reaches the servos directly,
   so it has to suit them, and it must not sag below the Maestro's 5 V.
3. **Outline and support.** Extending outward from the header edge clears every model. Reaching inward near the
   USB end as well would let a standoff in the Minis' shared mounting hole take the load of the levers and cables. The Micro
   would need its own hole in the shield, or only the socket.
4. **Finding the model.** The guide documents no serial command that reports the model or channel
   count. Candidates, all to be tried on real boards:
   - *Mini or Micro:* on a Mini, TXIN is passed through to TX, so a pulse on TXIN should appear on TX.
     A Micro has no TXIN.
   - *12, 18 or 24:* ask for the position of channels 12 and 18, then read the error flags. A channel
     that doesn't exist may raise the serial protocol error, but the guide doesn't say so. Reading the
     flags also clears them, which would hide a real error.
   - *Setting:* a solder jumper, a small switch, or a value stored over CAN. Worth having as an
     override whichever detection works.
5. **CAN identity.** This board's node IDs, and any new message types, are assigned in PunderCAN.
   DroidCANBridge's bridges use 70–99.

## Starting points from the other boards

Not decisions yet. These are already worked out, so consider them first.

- **CAN:** DroidCANBridge's TCAN334GDR transceiver, and its resettable fuse between CAN_GND and board GND
  (its 30 V rating also covers a 16 V input).
- **CAN clock:** DroidCANBridge V1.1's 20 MHz crystal. The chip's internal oscillator can drift too far
  for CAN in a warm dome.
- **Serial levels:** DroidCANBridge's open-drain TX with a pull-up to 5 V, and its BSS138 on RX. Here the
  pull-up needs a 5 V rail that stays at or below 5 V, not the raw input.

## Decisions

- **Minis first, Micro supported (2026-12-30).** One 7-pin socket takes all four, so the separate set of holes
  first planned for the Micro isn't needed.
- **On top, not underneath (2026-12-30).** This replaces the first plan. Assembled Maestros have their pins
  pointing up, and requiring the partial kits would shut out most builders.
- **The WAGO can power the servos, through the control header only (2026-12-30).** With the Maestro's
  VSRV=VIN jumper fitted, builders can skip its screw terminals. There is no second WAGO: DroidCANBridge's
  output is for passing power to another board, and wiring one back to the Maestro's servo input was rejected. Bigger
  servo loads are powered at the Maestro, with the jumper removed.
- **Serial pass-through over CAN (2026-12-30).** The board is a specialized DroidCANBridge: Maestro serial
  bytes travel over CAN both ways, so every serial command works without the firmware knowing it.
  Amidala already supports a Maestro behind a bridge. Settings that the Maestro only takes over USB stay on USB.
- **All seven control pins connected (2026-12-30).** RX and TX carry the commands. RST lets the firmware
  restart the Maestro, ERR reports errors without polling, and TXIN helps tell a Mini from a Micro.
