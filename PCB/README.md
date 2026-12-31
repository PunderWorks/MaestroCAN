# MaestroCAN hardware

The electrical design is Stackup KDL in [`stackup/`](stackup/) (`board.kdl`, plus local parts in
`parts.kdl`). Only the power section is designed so far. The KiCad project (`MaestroCAN.*`) will be laid out from it.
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

1. **Outline and support.** Extending outward from the header edge clears every model. Reaching inward near the
   USB end as well would let a standoff in the Minis' shared mounting hole take the load of the levers and cables. The Micro
   would need its own hole in the shield, or only the socket.
2. **Finding the model.** The guide documents no serial command that reports the model or channel
   count. Candidates, all to be tried on real boards:
   - *Mini or Micro:* on a Mini, TXIN is passed through to TX, so a pulse on TXIN should appear on TX.
     A Micro has no TXIN.
   - *12, 18 or 24:* ask for the position of channels 12 and 18, then read the error flags. A channel
     that doesn't exist may raise the serial protocol error, but the guide doesn't say so. Reading the
     flags also clears them, which would hide a real error.
   - *Setting:* a solder jumper, a small switch, or a value stored over CAN. Worth having as an
     override whichever detection works.
3. **CAN identity.** This board's node IDs, and any new message types, are assigned in PunderCAN.
   DroidCANBridge's bridges use 70–99.

## Power input

| Block | Parts | Notes |
|---|---|---|
| Input | J_PWR (WAGO 2601-1102), D_IN (SMBJ18CA) | 5–16 V. The TVS stands off 18 V and clamps at 29.2 V. |
| Reverse polarity | Q_REV (DMP4015SK3), D_REV (12 V zener), R_REV | High-side P-MOSFET, as on CAN Uppity CAN Spinner's lifter board. |
| Bulk | C_BULK (100 µF, 35 V) | Servo load steps and hot-plug ringing. |
| Maestro and servo feed | F_MAESTRO (Bourns MF-LSMF300/24X-2), J_MAESTRO (Samtec SSW-107-01-T-S) | Resettable fuse, then the VIN pin of the 7-pin socket. |
| 3.3 V | D_VSYS (SS14), V3V3 (TPS560430X3F, 600 mA buck) | Taken before the fuse, so CAN stays up when it trips. |
| 5 V reference | U_5V (TPS70950) | Only for the pull-up on the Maestro's RX. After the fuse, so it is off whenever the Maestro is. |

### Numbers

Voltages are at the WAGO terminal, with worst-case parts. The simulated rows are from
`scripts/spice/power_input.py`, which uses generic models.

| Check | Result | Limit (source) |
|---|---|---|
| Q_REV drop at 3 A, 5 V in | 38 mV simulated, 45 mV from 15 mΩ | |
| Q_REV gate at 5 V in | VGS −5 V | on: −2.5 V worst-case threshold, 15 mΩ at −4.5 V (DMP4015SK3 p. 2) |
| Maestro VIN, 5.0 V in, idle | 4.99 V | 5 V minimum (Pololu guide 1.b) |
| Maestro VIN, 5.0 V in, 3 A | 4.73–4.91 V | **below 5 V** |
| Maestro VIN, 5.4 V in, 3 A | 5.14–5.32 V | 5 V minimum |
| VSYS, 5.0 V in | 4.4 V from the SS14's 0.55 V maximum | 4.0 V worst-case start (TPS560430 p. 5) |
| Input reversed, −16 V, even straight after running | board stays above −0.01 V, VDS 18.5 V | 40 V (DMP4015SK3 p. 2) |
| Hot-plug at 16 V, 0.2–3 µH of leads | 20.3 V peak | 30 V (TPS709 p. 4) |
| 29.2 V surge | VGS 12.6 V; rails 29.2 V | 25 V; 30 V |
| Servo step to 5.2 A, 5 V in, 100 mΩ of leads | VSYS dips to 3.91 V | 3.65 V worst-case shutdown (TPS560430 p. 5) |
| Servo step to 8 A, 5 V in, 100 mΩ of leads | VSYS dips to 3.65 V | **may reset the board**; 4.65 V with 6 V in |

F_MAESTRO's hold current falls with temperature (MF-LSMF p. 3): 3.0 A at 23 °C, 2.25 A at 50 °C, 2.15 A
at 60 °C. It trips at 5.2 A at 23 °C, and within 15 s at 8 A, so servo peaks pass.

### Limits for builders

- **Servos through the shield: about 3 A continuous** at room temperature, about 2.2 A in a hot dome. Short peaks can
  go higher. Bigger loads are powered at the Maestro, with its VSRV=VIN jumper removed.
- **Use 5.4 V or more when the shield feeds servos.** At exactly 5 V the fuse and wiring pull the Maestro
  under its minimum.
- **The input voltage goes straight to the servos.** Don't use a supply above their rating.
- **Fuse the supply lead.** F_MAESTRO can interrupt at most 40 A, and a large battery can exceed that into a
  short. The WAGO is rated 10 A.

### Not verified

- The current rating of the Maestro's own pins and VSRV=VIN jumper. Pololu doesn't publish it.
- What the Maestro's VIN survives above 16 V. In a surge it can see the TVS's 29.2 V clamp
  voltage.
- C_BULK's datasheet: Panasonic's site timed out. Its ratings are from the lifter board's part.

### Bench checklist

1. Current-limited 5 V, no Maestro: +3V3 = 3.25–3.35 V, +5V_REF about 4.9 V, idle current noted.
2. Reverse the input at 16 V: no current, nothing past Q_REV powered.
3. 16 V hot-plugged: scope VIN_PROT, peak under 30 V.
4. Load MAESTRO_VIN at 3 A for 30 minutes: no trip. Then 4.7 A for as long as it holds. Measure the temperature of
   the socket, the Maestro's VIN pin and its VSRV=VIN jumper.
5. Load it at 8 A: the fuse trips within 15 s, +3V3 stays up, and it recovers once the load is removed.
6. With a Maestro and servos on 5 V and 6 V: neither board resets when all the servos start together.

## Starting points from the other boards

Not decisions yet. These are already worked out, so consider them first.

- **CAN:** DroidCANBridge's TCAN334GDR transceiver, and its resettable fuse between CAN_GND and board GND
  (its 30 V rating also covers a 16 V input).
- **CAN clock:** DroidCANBridge V1.1's 20 MHz crystal. The chip's internal oscillator can drift too far
  for CAN in a warm dome.
- **Serial levels:** DroidCANBridge's open-drain TX with a pull-up to 5 V, and its BSS138 on RX. Here the
  pull-up goes to +5V_REF, not the raw input.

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
- **Resettable fuse on the Maestro feed: 3 A hold (2026-12-30).** MF-LSMF300/24X-2, chosen over the 1.85 A
  MF-LSMF185/33X-2 so that servo spikes don't trip it. Its lower resistance also loses less voltage. Accepted
  risk: it trips at 5.2 A, so a steady 4.7–5.2 A would run the socket slightly over its rating, and the ratings of the
  Maestro's own pins and jumper aren't known. The bench checklist measures both. It is rated 24 V, enough for a 16 V supply; only a
  surge arriving while it is tripped could exceed that. Both parts share a land pattern, so changing back is a BOM
  change. In stock at Mouser, DigiKey, LCSC and JLCPCB.
- **MOSFET, not a diode, for reverse polarity (2026-12-30).** A Schottky would drop up to 0.55 V and starve the Maestro on
  a 5 V supply. The parts are the lifter board's.
- **Buck for 3.3 V (2026-12-30).** From 16 V a linear regulator would turn about 13 V × 0.1 A into over a watt of
  heat. TPS560430X3F is in the Stackup library and in stock at all four distributors, though thin at Mouser (328) and
  DigiKey (146). AP63203WU-7 was the first choice, and was out of stock everywhere.
