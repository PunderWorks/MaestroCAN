# MaestroCAN hardware

The electrical design is Stackup KDL in [`stackup/`](stackup/) (`board.kdl`, plus local parts in
`parts.kdl`). The KiCad project (`MaestroCAN.*`) is synced from it. The board is routed. The files to order it are
under [Fab files](#fab-files).
Manufacturer datasheets and Pololu's dimension drawings are in [`datasheets/`](datasheets/), with their source URLs in `datasheets/manifest.json`.

```sh
stackup check PCB/stackup/board.kdl --locked     # check the design
```

## Requirements

| Area | Requirement |
|---|---|
| Function | Puts a Pololu Maestro on a CAN bus. |
| Mounting | A small shield that plugs onto the Maestro's control header from above, with two M3 holes for support. As small as practical, using the free space over the Maestro. It must clear the headers, plugs and USB connector of every supported model. |
| Maestro support | Fully assembled boards, unmodified. The Mini 12, 18 and 24 come first; the Micro 6 is supported too, with its own holes if it needs them. |
| Model selection | One firmware build for each Maestro size. The builder installs the one that matches. |
| Power | 5–16 V from the Maestro's VIN pin, through the control header. No power connector. Servos are powered at the Maestro. |
| Control | Everything the Maestro does over serial must work over CAN, on every channel. The firmware passes the serial commands through, as a specialized DroidCANBridge. |
| CAN | PunderWorks CAN standard: two 3-pin JST-XH connectors (`1 CAN_GND, 2 CANL, 3 CANH`) for daisy-chaining, and a TERM jumper for the 120 Ω termination. |
| MCU | STM32C092FBP6 (TSSOP-20, 128 KB flash): DroidCANBridge's chip with half the flash. |
| Programming | USB-C, through a CH340X to the ROM serial bootloader, with automatic reset and no buttons. |
| Assembly | SMD parts assembled by PCBWay, all on one side. Through-hole connectors are soldered by hand, as on DroidCANBridge. |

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
  hole near the USB end is in the same place on all three Minis. The Micro's holes are elsewhere. The shield uses neither.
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

None for the hardware. The model and CAN identity questions are settled under [Firmware plan](#firmware-plan).

## Size and mounting

| | |
|---|---|
| Outline | 42 mm tall. It sticks out 17 mm past the Maestro's header edge, so 45 mm wide with a Mini and 39 mm with a Micro. |
| Layers | Four: signal, GND, +3V3, signal. GND also fills the outer layers. |
| Finish | Green solder mask, like the Maestro. Connector labels, logo and QR code are on the bottom, as Pololu does. |
| Over the Maestro | Up to 0.72 in from the header edge and 0.85 in from the USB end. That clears every servo pin on all four models. |
| Mounting | Two M3 holes (H1, H2) in the outer corners, top and bottom, past the Maestro's edge. The socket holds the other side. |
| Parts | All machine-placed parts on top. Only the hand-soldered socket is on the back. |

The parts would fit in 14.5 mm. The rest is room for tracks.

In the KiCad file, the Maestro's top-left corner, seen from above with its USB end up, is at (100, 100) mm.
Copper is kept 3.2 mm away from the centre of each M3 hole, clear of screw heads and standoffs.

- **M3 standoff length** is the Maestro's own standoff height + 1.6 mm (its board) + about 11 mm (header and socket). With 5 mm
  under the Maestro that is about 17.6 mm. Measure it on the first board: 11 mm is from Pololu's drawings and a standard socket.
- The shield covers the Maestro's USB-end mounting hole, so screw the Maestro down first.

## Power from the Maestro

There is no power connector on this board. The builder's supply goes to the Maestro's servo power input, the VSRV=VIN
jumper passes it to VIN, and this board takes it from the VIN pin of the control header. A Micro has no jumper, so it needs a soldered
wire. A separate supply on the Maestro's VIN also works.

| Block | Parts | Notes |
|---|---|---|
| Fuse | F_VIN (Bourns MF-NSMF035/30X-2) | Resettable, 0.35 A hold. A fault here can't pull servo current through the header. |
| Diode | D_VSYS (MBR0540) | Keeps USB power off the Maestro, and blocks a reversed supply. |
| Surge clamp | D_TVS (SMF18A) | Stands off 18 V, clamps at 29.2 V. After the diode, so a reversed supply can't conduct through it. |
| 3.3 V | V3V3 (TPS560430X3F, 600 mA buck) | |
| 5 V reference | U_5V (TPS70950) | Only for the pull-up on the Maestro's RX. |

### Numbers

Voltages are at the header's VIN pin, with worst-case parts. The rows are from `scripts/spice/power_input.py`, which uses
generic models and 0.12 A for this board, more than it is expected to draw.

| Check | Result | Limit (source) |
|---|---|---|
| VSYS, 5.0 V in | 4.49 V | 4.0 V worst-case start (TPS560430 p. 5) |
| VSYS while servos pull 5 V down to 4.3 V | 3.79 V | 3.65 V worst-case shutdown (TPS560430 p. 5) |
| Reversed, −16 V, even straight after running | VSYS stays above −0.01 V; D_VSYS holds off 31.7 V | 40 V (MBR0540) |
| Hot-plug at 16 V, 0.2–3 µH of leads | 21.6 V peak | 30 V (TPS709 p. 4) |
| 40 V, 1 ms spike through 1 Ω | 28.9 V peak; 39.5 V without D_TVS | 30 V |
| F_VIN hold current | 0.35 A at 23 °C, 0.24 A at 60 °C (MF-NSMF) | this board: under 0.12 A |

### Limits for builders

- **A 5 V servo supply must not sag below about 4.2 V** at the header, or this board may restart. Below about 4.7 V, RX
  can fall under the 4 V the Maestro wants. 6 V leaves plenty of room. The Maestro itself is only specified from 5 V.
- **The Maestro is not protected against a reversed supply.** This board survives one. Pololu's guide and product pages mention no
  protection on the Maestro, and this board can't add any: the supply reaches the Maestro first.
- **The supply voltage goes straight to the servos.** Don't use one above their rating, or above 16 V.
- **Fuse the servo supply's lead** for the servos' current. Nothing on this board limits it.

### Bench checklist

1. Current-limited 5 V into the socket's GND and VIN, no Maestro: +3V3 = 3.25–3.35 V, +5V_REF over 4.2 V, idle current noted.
2. Reverse it at 16 V, without a Maestro: no current, nothing powered.
3. 16 V hot-plugged: scope VSYS, peak under 30 V.
4. Short VSYS to GND from a 3 A supply: F_VIN trips, and recovers once the short is removed.
5. With a Maestro and servos on 5 V and 6 V: neither board resets when all the servos start together.
6. Fitted on each Maestro model: measure the height for the M3 standoffs, and check that servo plugs and both USB plugs clear.

## MCU, CAN and the Maestro's signals

| Block | Parts | Notes |
|---|---|---|
| MCU | mcu (STM32C092FBP6), Y_HSE (20 MHz), R_BOOT | As DroidCANBridge V1.1. The crystal clocks CAN. |
| CAN | can_xcvr (TCAN334GDR), J_CAN1, J_CAN2, F_CAN_GND, R_TERM, J_TERM | PunderWorks CAN standard. CAN_GND joins board GND through a resettable fuse. |
| Maestro RX | Q_MRX, R_MRX_MCU, R_MRX | 3.3 V to 5 V. |
| Maestro TX | Q_MTX, R_MTX_MCU | 5 V to 3.3 V. |
| Maestro RST | Q_RST, with a 100 kΩ gate pull-down | High on the MCU pin pulls the line low. |
| Maestro ERR | R_ERR_TOP, R_ERR_BOT | 56 kΩ over 100 kΩ. |

### MCU pins

| Pad | Pin | Use | While resetting or in the ROM bootloader |
|---|---|---|---|
| 1 | PB7 | Maestro TX in (USART1 RX) | Input or open-drain: safe |
| 2, 3 | PC14, PC15 | Crystal | |
| 6 | NRST | Reset from the USB port, 2.2 µF | |
| 7 | PA0 | RST switch | Untouched; pull-down keeps the Maestro running |
| 8 | PA1 | Spare | Untouched |
| 9, 10 | PA2, PA3 | USB serial (USART2 TX, RX) | The bootloader's USART2 |
| 11 | PA4 | ERR | Input with pull-down: safe |
| 12–15 | PA5, PA6, PA7, PA8 | Spare | The bootloader drives PA6 |
| 16 | PA11 | CAN RX | Untouched, because the bootloader never sees 0x7F on PA12 |
| 17 | PA12 | CAN TX | Input with pull-up: bus idle |
| 18 | PA13 | Unused (SWDIO, not brought out) | |
| 19 | PA14 | BOOT0, 10 kΩ to GND, driven high from the USB port | |
| 20 | PB6 | Maestro RX out (USART1 TX), **open-drain** | Open-drain: line idles high |

Bootloader states are from ST's [AN2606](https://www.st.com/resource/en/application_note/an2606-stm32-microcontroller-system-memory-boot-mode-stmicroelectronics.pdf)
Rev 71, Table 19. It pulls down PA4–PA7, so the RST switch is not on those.

### Numbers

Worst case over part and supply tolerance. Simulated rows are from `scripts/spice/maestro_serial.py`, which
uses generic models. Pololu publishes no electrical data for the Maestro's pins, so its side is assumed there.

| Check | Result | Limit (source) |
|---|---|---|
| Maestro RX high, 200 kbit/s, 100 pF | 4.17 V simulated with +5V_REF at 4.2 V, its lowest on a 5 V supply | 4 V (Pololu guide 1.b) |
| Maestro RX low | 0.06 V simulated | 0.8 V (TTL, assumed) |
| MCU RX | 0.08 V low, 3.2 V high simulated | 0.96 V, 2.24 V (DS14720, 0.3 and 0.7 × VDD) |
| ERR at the MCU, Maestro at 4.5–5.25 V | 2.88–3.37 V | 2.35 V high at VDD 3.35 V |
| RST pulled low against 10 kΩ | 6 mV simulated | 0.8 V (assumed) |
| MCU pins with only the Maestro on (its USB) | 3.36 V simulated, on ERR | 4.0 V unpowered (DS14720 Table 21) |
| The same without the BSS138s | 5.1 V simulated | **over 4.0 V**, which is why they are there |
| Current into a Maestro that is off | 1.3 mA simulated, both lines | |
| Load on +5V_REF | 1.1 mA | 150 mA (TPS709) |
| 3.3 V load | 15 mA MCU + 70 mA CAN + 3 mA | 600 mA (TPS560430) |
| Crystal gm_crit | 0.69 mA/V, worst-case crystal | 1.5 mA/V (DS14720 Table 39) |

### For the firmware

- PB6 must be open-drain. Push-pull would drive a Maestro that is off.
- When the Maestro is off, its TX reads low. A long low on MCU RX means "no Maestro", not data.
- Never pulse RST without being asked: a restart stops the Maestro's script and moves its servos.
- 128 KB of flash ends at 0x0801FFFF. The CAN bootloader takes the first 32 KB. The node ID and settings take the last two 2 KB pages
  (`src/core/memory_map.h`).

### Known limit: a loose ground above 14 V

If the servo supply's ground comes off the Maestro while V+ and a CAN cable stay connected, F_CAN_GND trips and this board's
GND rises towards the supply. The CAN pins then sit below GND by up to the supply voltage. The TCAN334's
absolute maximum is ±14 V, so on a 14–16 V supply that fault can destroy it. DroidCANBridge runs on 5 V and
doesn't have this problem. Below 14 V, reconnecting the ground is enough.

### Bench checklist

1. The Maestro answers at 115.2 kbit/s with baud detection and at 200 kbit/s fixed. Scope RX: over 4 V high.
2. With TXIN unconnected, the Maestro's TX is clean on every Mini.
3. ERR reads low normally, and high with the red LED on.
4. The Maestro on USB with the shield unpowered: it still works in the Maestro Control Center, and the red LED stays
   off. +5V_REF is off then, so RX may float or read low and raise a serial error.
5. Shield on USB only, Maestro unpowered: +5V_REF is on, so check that the Maestro stays off and draws only about 1 mA through RX.
6. Reset the MCU, and enter the bootloader: the Maestro keeps running through both.
   The same through an update over CAN.
7. Measure the crystal frequency error over CAN against another node, cold and warm.

## USB programming port

| Block | Parts | Notes |
|---|---|---|
| Connector | J_USB (GCT USB4105-GF-A), D_ESD (USBLC6-2SC6), R_CC1, R_CC2 | USB-C, USB 2.0. |
| USB to serial | U_USB (CH340X), R_DTR | To the ROM bootloader's USART2. R_DTR turns pin 6 into DTR. |
| Its supply | U_USB3V3 (AP2112K-3.3) | The CH340X is on only when USB is plugged in. |
| Automatic reset | Q_NRST (MMBT3904), R_NRST, Q_BOOT (BSS84), 2.2 µF on NRST | See below. No reset or boot buttons. |
| Bench power | D_USB (MBR0540), R_VBUS | USB powers the shield, not the Maestro or servos. |

| Computer sets | Effect |
|---|---|
| RTS only | MCU held in reset |
| DTR only | BOOT0 high |
| Both, or neither | Nothing: the firmware runs |

**To enter the bootloader:** RTS only for at least 40 ms, then DTR only, then wait 250 ms. **To restart:** RTS only for 40 ms, then neither.
The web installer does this (`installer/js/webserial.js`).

**To start newly written firmware**, release both lines, then send the bootloader's GO command. A reset isn't enough on
a new chip: it re-reads whether its flash is empty only at power-up or an option-byte reload (RM0490 §3.1.4). BOOT0
must be low first, because the firmware's first run resets the chip itself.

### Numbers

Simulated rows are worst case from `scripts/spice/usb_boot.py`, with generic models.

| Check | Result | Limit (source) |
|---|---|---|
| BOOT0 while NRST rises, RTS and DTR changing up to 5 ms apart | 2.66 V simulated | 2.31 V high (DS14720, 0.7 × VDD) |
| Console open with both lines set, or USB unplugged | NRST 3.3 V, BOOT0 0 V simulated | firmware runs |
| VSYS before the 3.3 V supply starts, 4.4 V USB port | 4.38 V simulated | 4.0 V worst-case start (TPS560430 p. 5) |
| Capacitance USB sees at plug-in | 5.4 µF nominal: 1 µF at the port, 4.4 µF on VSYS | 10 µF (USB 2.0) |
| VSYS running, 4.4 V USB port, 0.5 Ω cable | 4.01 V simulated | 3.65 V worst-case shutdown |
| CH340X supply | 3.25–3.35 V | 3.1–3.6 V (CH340 §6.3) |
| Voltage on an open USB port, 16 V supply | 0.1 V from 20 µA into R_VBUS | MBR0540 leakage at 25 °C and 40 V. Much higher when hot (up to 13 mA at 100 °C); D_ESD then clamps it. |

The CH340X is rated for −20 to 70 °C. It is only on while USB is plugged in.

The 2.2 µF on NRST also delays every start by up to about 0.2 s.

### Bench checklist

1. Plug in USB alone: +3V3 and +3V3_USB come up, MAESTRO_VIN stays at 0 V.
2. Flash a blank board, then flash it again: the second time tests the automatic reset. Scope NRST and BOOT0. Try macOS, Windows and Linux.
3. Open and close a serial console: the firmware keeps running, or at worst restarts once.
4. Plug and unplug USB with the Maestro's supply on: the MCU never stays in reset or ends up in the bootloader.
5. Supply at 16 V, USB unplugged, board warm: VBUS stays under 5 V.
6. Unplug USB halfway through flashing: the board can be flashed again.

## Fab files

[`production/`](production/) holds the Gerbers and job file (4 layers, 1.6 mm), the PTH/NPTH drills with maps, the
purchasing BOM and the placement file. The placement file lists the 48 parts PCBWay places, all on the top, and the
three fiducials. J1–J4 and the jumper shunt SH1 are hand-soldered or loose: the BOM marks them Hand and DNP.
Check PCBWay's placement preview for rotation and pin 1 on U1–U7, Q1–Q5, D1–D3 and J5.

Regenerate everything after any board change. Refill and save the pours first, because the exporters plot the
fills stored in the board file:

```sh
K=/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli; B=PCB/MaestroCAN.kicad_pcb
$K pcb drc --refill-zones --save-board --severity-all -o /tmp/drc.rpt $B   # refill, save, and check
$K pcb export gerbers --board-plot-params -o PCB/production/gerbers/ $B
$K pcb export drill --excellon-separate-th --generate-map --map-format gerberx2 -o PCB/production/gerbers/ $B
$K pcb export pos --format csv --units mm --side both --exclude-dnp -o PCB/production/bom/MaestroCAN-pos.csv $B
stackup bom PCB/stackup/board.kdl --locked | grep -v 'MountingHole:\|"Fiducial:' > PCB/production/bom/MaestroCAN-bom.csv
$K pcb render --side top --quality high --perspective --background opaque --zoom 0.9 -w 1400 --height 1500 -o PCB/assets/MaestroCAN-v1-front.png $B
$K pcb render --side bottom --quality high --background opaque --zoom 0.95 -w 1400 --height 1500 -o PCB/assets/MaestroCAN-v1-rear.png $B
```

`stackup bom` prints an error for each mounting hole and fiducial, because they have no part number. The filter
drops those lines.

[`MaestroCAN.kicad_pcb.zip`](MaestroCAN.kicad_pcb.zip) is the package for PCBWay: what their KiCad plugin (*PCBWay
Plug-in for KiCad*) uploads, namely its own Gerbers and drills, an IPC-D-356 netlist, `PCBWay_bom.csv` and
`PCBWay_positions.csv`. The plugin writes it beside the board as it uploads. Regenerate it with the files above.

Ask PCBWay not to substitute parts (other makers sell AP2112K, BSS138 and USBLC6 under the same numbers), and to
watch the CH340X (U7) for solder bridges: its pads are 0.15 mm apart, too close for solder mask between them.

Fab limits used on the board, from [PCBWay's capabilities page](https://www.pcbway.com/capabilities.html) (read
2026-12-30): silkscreen text at least 0.8 mm tall with 0.15 mm lines, and a 0.15 mm copper ring around each via
(0.5 mm via, 0.2 mm hole; PCBWay charges extra below 0.2 mm). Three 1 mm fiducials on the top side align the assembly machine.
There are no test points, by choice.

## Firmware plan

Decided 2026-12-30. The firmware is written ([src/](../src/README.md)) but hasn't run on a board. The web installer
([installer/](../README.md#installing-the-firmware)) hasn't been used on one either.

**Four builds**, one each for the Micro 6, Mini 12, Mini 18 and Mini 24. The build fixes the channel count, so nothing
is detected or configured. Each has its own node name, because updates over CAN match images on it: a Mini 24 update then can't go onto a Mini 12 board. Nothing stops the wrong
build going on over USB, so the installer asks which Maestro it is.
The names are final, because Amidala will look for them: `com.punderworks.maestrocan.micro6`, `.mini12`, `.mini18` and
`.mini24`.

**Node IDs: 100–119**, a block of their own in PunderCAN. DroidCANBridge's 70–99 are set by hand, so a board
choosing for itself could take the ID of a bridge that is switched off.

- On first boot the board starts from a number made from the STM32's unique ID, skips IDs it hears in use, and saves
  the one it joins with. It keeps that ID through restarts and firmware updates.
- If another board has its ID, it picks another free one and saves that. PunderCAN listens for 1.5 s before joining,
  so a board that is already running keeps its ID and the newcomer moves.
- It waits a random time before joining. Two boards powered on together have almost the same uptime, which
  PunderCAN's conflict check needs to be over 1 s apart, so without the wait they could share an ID unnoticed.
  The wait is at most 0.4 s for a board that has an ID, so Amidala still recognises it after a restart. A board with none waits longer, so it can't take one that another board has saved.
- Each board also sends a number made from its chip's unique ID in its status message (`vendor_specific_status_code`).
  Two boards that still end up on one ID see different numbers there, and both move.
- The installer can set a fixed ID. That board never moves: if the ID is in use, it stays off the bus and keeps trying.

**Labels** are how people and Amidala name a board, because an ID can change. The default is unique, made from the
size and the chip's unique ID (such as `maestro24-7F3A`), and the builder can rename it. Amidala refuses to send to a label
that two boards share, and says so.

**Amidala has to change** before it can use these boards: it only looks for bridges in 70–99 (and the
vocalizer at 50) that have the DroidCANBridge node name.

## Decisions

- **One firmware build per Maestro size, not detection or a setting (2026-12-30).** See [Firmware plan](#firmware-plan).
- **Boards pick their own node ID (2026-12-30).** Setting IDs by hand would start every board on the same one. Having
  Amidala hand them out would keep boards off the bus without it.
- **USB-C with a CH340X, not an FTDI header (2026-12-30).** No adapter needed, for about $1.50 in main parts. PCBWay must be able to order
  it from LCSC, the only one of the four distributors that stocks it (62,140).
- **CP2102N as the fallback, not a drop-in (2026-12-30).** Its pins don't match: the CH340X is a 10-pin MSOP, and the CP2102N comes in 20,
  24 and 28-pin QFNs. If the CH340X can't be bought, the port needs a relayout. Mouser, DigiKey and LCSC all stock
  the CP2102N. The CH340E fits the same pads but has no DTR, so it must not be substituted: automatic reset would stop working.

- **MCU: STM32C092FBP6 (2026-12-30).** DroidCANBridge's chip with 128 KB of flash instead of 256 KB, so its firmware,
  bootloader and pin plan carry over. DroidCANBridge's app is about 40 KB and its bootloader 27 KB. Mouser had 2,743 and DigiKey
  8,735; LCSC had none. The FCP6 is a drop-in replacement. The STM32F072 has USB built in and far more stock,
  but its price was hard to justify.
- **PCBWay assembles the boards (2026-12-30).** JLCPCB's stock and part tiers don't decide part choices here.
- **BSS138 on both serial lines (2026-12-30).** DroidCANBridge drives its 5 V line straight from an open-drain pin. Here the
  Maestro can be powered over USB while this board is off, which would put 5 V on an unpowered pin.

- **Minis first, Micro supported (2026-12-30).** One 7-pin socket takes all four, so the separate set of holes
  first planned for the Micro isn't needed.
- **On top, not underneath (2026-12-30).** This replaces the first plan. Assembled Maestros have their pins
  pointing up, and requiring the partial kits would shut out most builders.
- **Powered by the Maestro, with no WAGO (2026-12-30).** Servo current no longer passes through this board, and builders wire one
  supply, to the Maestro. This replaces a WAGO that fed the servos through the header, and with it the 3 A fuse and the 100 µF
  capacitor. Dropping them saved about 6 mm of width.
- **No reverse polarity circuit (2026-12-30).** It would only have protected this board, and D_VSYS, needed anyway to keep USB power
  off the Maestro, already does that.
- **M3 holes in the outer corners (2026-12-30).** The socket alone can't take the push and pull of the CAN and USB plugs. The M2
  standoffs once planned over the Maestro are gone: their holes would take space from parts and differ between Minis and Micro.
- **Parts on one side, mostly 0402 (2026-12-30).** Assembling both sides costs too much, so size comes from smaller parts and
  the space over the Maestro. Capacitors that need a 50 V rating or a high value stay larger.
- **Four layers (2026-12-30).** An unbroken ground layer under the regulator, CAN and USB, on a board too dense for one on two layers.
- **No bulk capacitor (2026-12-30).** It would put more than USB's 10 µF behind the port, and hot-plug
  ringing stays under 22 V without one.
- **Serial pass-through over CAN (2026-12-30).** The board is a specialized DroidCANBridge: Maestro serial
  bytes travel over CAN both ways, so every serial command works without the firmware knowing it.
  Amidala already supports a Maestro behind a bridge. Settings that the Maestro only takes over USB stay on USB.
- **RST and ERR connected, TXIN not (2026-12-30).** RX and TX carry the commands. RST lets the firmware restart the
  Maestro, and ERR reports errors without polling. TXIN is for chaining several Maestros on one serial line, which CAN replaces.
  It would also have helped tell a Mini from a Micro, but the firmware build now says which Maestro it is.
- **Buck for 3.3 V (2026-12-30).** From 16 V a linear regulator would turn about 13 V × 0.1 A into over a watt of
  heat. TPS560430X3F is in the Stackup library and in stock at all four distributors, though thin at Mouser (328) and
  DigiKey (146). AP63203WU-7 was the first choice, and was out of stock everywhere.
