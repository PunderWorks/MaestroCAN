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
| Mounting | A small shield that plugs onto the Maestro's control header from above. It must clear the headers, plugs and USB connector of every supported model. |
| Maestro support | Fully assembled boards, unmodified. The Mini 12, 18 and 24 come first; the Micro 6 is supported too, with its own holes if it needs them. |
| Model selection | The firmware must know how many servo channels the fitted Maestro has: detected, set, or both. Method open. |
| Power | 5–16 V in, the same as the Maestro's VIN, on a WAGO lever terminal like the other boards. It can also power the servos, so builders don't need the Maestro's screw terminals. |
| Control | Everything the Maestro does over serial must work over CAN, on every channel. The firmware passes the serial commands through, as a specialized DroidCANBridge. |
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

- **One 7-pin socket may fit every model.** With the USB end pointing the same way, all four have the
  header along the same edge, with GND nearest the USB end. The Micro's five pins are the
  Minis' first five in the same order. Scaled from the guide's pictures, GND is about 0.41 to 0.42 in from the
  USB-end edge on all of them. That is good enough to plan with, not to lay out from: measure real boards.
- **The Micro's servo pins are close to the header.** They run across the board just past its control
  header, starting roughly 0.2 in from the header's edge, so a shield that reaches inward would hit
  them. On the Minis the servo pins are along the opposite edge.
- **Mounting holes** are 0.086 in, for #2 or M2 screws, two per board. The spacing differs on every model.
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
2. **How servo current gets from the WAGO to the servos.** Through the control header it all passes one
   VIN pin, one GND pin and the VSRV=VIN jumper. Pins of this kind are typically rated about 3 A (to be confirmed
   from datasheets), a few small servos' worth. More than that needs another path, such as a WAGO output wired to
   the Maestro's servo power input. Either way the input voltage reaches the servos directly, so it has to
   suit them, and it must not sag below the Maestro's 5 V.
3. **Outline and support.** Extending outward from the header edge, away from the servo pins, clears every
   model. But the shield then hangs off one header while levers and cables pull on it, so it needs its
   own mounting holes or a standoff.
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

- **Minis first, Micro supported (2026-12-30).** The Minis are the main target. A separate set of holes for
  the Micro is fine if it needs one. The pictures suggest the same socket may take it, leaving ERR and
  TXIN empty; measuring real boards decides.
- **On top, not underneath (2026-12-30).** This replaces the first plan. Assembled Maestros have their pins
  pointing up, and requiring the partial kits would shut out most builders.
- **The WAGO can power the servos (2026-12-30).** Builders should be able to skip the Maestro's screw
  terminals. How much current, and by which path, is open question 2.
- **Serial pass-through over CAN (2026-12-30).** The board is a specialized DroidCANBridge: Maestro serial
  bytes travel over CAN both ways, so every serial command works without the firmware knowing it.
  Amidala already supports a Maestro behind a bridge. Settings that the Maestro only takes over USB stay on USB.
- **All seven control pins connected (2026-12-30).** RX and TX carry the commands. RST lets the firmware
  restart the Maestro, ERR reports errors without polling, and TXIN helps tell a Mini from a Micro.
