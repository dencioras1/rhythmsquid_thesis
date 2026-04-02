


# RhythmSquid
### Mechanical Drum Computer — Operation Manual & Design Documentation

> A hands-on, physically actuated drum computer for educational and creative use. Eight solenoid tappers strike percussive surfaces under the control of an 8×8 step sequencer, driven by an AKAI APC Mini, synchronised over MIDI, and limited by a set of tunable educational constraints.

## Repository structure

- [actuators](./actuators/) 3D printfiles for solenoid holders, two different types: push and pull
- [atmegaDimmer](./atmegaDimmer/) first generation dimmer/control box, using RS485(dynamixel) protocol, using ATmega88. Programming with (for example) USB asp or AVRISPMKII AVR ISP adapter. In the current source it is possible to set the base-note (lowest note the card responds to) using the sustain pedal signal (hold pedal, press note)
- [microRS485-MIDI](./microRS485-MIDI/) MIDI adapter for controlling dimmer card, for example through ableton. 
- [images](./images/) (just for this manual)
- [rhythmsquid](./rhythmsquid/) design files for squid:
    - [design](./rhythmsquid/design/) design files: laser cut wood, 3D print
    - [electronics](./rhythmsquid/electronics/) schematics (modules)
    - [software](./rhythmsquid/software/) original Arduino sketch, sketch with sync built in, dimmer card source (without base note selection)
    - [tapper](./rhythmsquid/tapper/) more tapper designs (improved plate and 'diaper')


---

## Table of Contents

1. [Overview](#1-overview)
2. [Operation Manual](#2-operation-manual)
   - 2.1 [Power-on and startup](#21-power-on-and-startup)
   - 2.2 [The APC Mini interface](#22-the-apc-mini-interface)
   - 2.3 [Programming a pattern](#23-programming-a-pattern)
   - 2.4 [Tempo control](#24-tempo-control)
   - 2.5 [Channel velocity (tapper force)](#25-channel-velocity-tapper-force)
   - 2.6 [MIDI synchronisation](#26-midi-synchronisation)
   - 2.7 [Educational limits](#27-educational-limits)
   - 2.8 [Inactivity rest timer](#28-inactivity-rest-timer)
   - 2.9 [Daisy-chaining multiple units](#29-daisy-chaining-multiple-units)
3. [Design Documentation](#3-design-documentation)
   - 3.1 [System architecture](#31-system-architecture)
   - 3.2 [Software — ATmega ADK (main controller)](#32-software--atmega-adk-main-controller)
   - 3.3 [Software — Driver board firmware](#33-software--driver-board-firmware)
   - 3.4 [Electronics — Driver board](#34-electronics--driver-board)
   - 3.5 [Electronics — MIDI breakout board](#35-electronics--midi-breakout-board)
   - 3.6 [Electronics — Arduino Mega ADK](#36-electronics--arduino-mega-adk)
   - 3.7 [Electronics — DFRobot RS485 shield](#37-electronics--dfrobot-rs485-shield)
   - 3.8 [Mechanical — Case (laser cut)](#38-mechanical--case-laser-cut)
   - 3.9 [Mechanical — Case additions (3D printed)](#39-mechanical--case-additions-3d-printed)
   - 3.10 [Mechanical — Tappers](#310-mechanical--tappers)
4. [Bill of Materials (BOM)](#4-bill-of-materials-bom)

---

## 1. Overview

RhythmSquid is a mechanically actuated step sequencer. Eight channels each drive a solenoid tapper that physically strikes a surface — a drum pad, a tin can, a wooden block, or whatever the player places underneath. The pattern is programmed live on an AKAI APC Mini, tempo and velocity are set with its faders, and the whole system can be locked to an external MIDI clock for ensemble use.

A set of software-configurable educational limits makes the instrument suitable for group workshops: the maximum number of active steps, the tempo range, the strike force, and the relationship between speed and force can all be tuned for the age group and context.

---

## 2. Operation Manual

### 2.1 Power-on and startup

1. Connect the AKAI APC Mini to the USB-A host port on the Arduino Mega ADK.
2. Power the unit. The controller boots in approximately 2 seconds.
3. The APC Mini grid will be dark (all pads off). The sequencer starts running immediately at the last tempo set by the master fader.
4. If a MIDI clock source is connected to the TRS MIDI input it will be detected automatically within one second of receiving clock pulses.

### 2.2 The APC Mini interface

```
┌─────────────────────────────────┐
│  Col: 0  1  2  3  4  5  6  7   │  ← Channel (tapper) number
│                                 │
│  [ ][ ][ ][ ][ ][ ][ ][ ]  row 7  (step 7)
│  [ ][ ][ ][ ][ ][ ][ ][ ]  row 6
│  [ ][ ][ ][ ][ ][ ][ ][ ]  row 5
│  [ ][ ][ ][ ][ ][ ][ ][ ]  row 4
│  [ ][ ][ ][ ][ ][ ][ ][ ]  row 3
│  [ ][ ][ ][ ][ ][ ][ ][ ]  row 2
│  [ ][ ][ ][ ][ ][ ][ ][ ]  row 1
│  [ ][ ][ ][ ][ ][ ][ ][ ]  row 0  (step 0, first step)
│                                 │
│  [B][B][B][B][B][B][B][B]       │  ← Bottom row (scene buttons)
│                                 │
│  |  |  |  |  |  |  |  |  |M|   │  ← Faders (ch 0–7 + master)
└─────────────────────────────────┘
```

**Grid pads** — Each column is one tapper channel (0 = left, 7 = right). Each row is one step in the 8-step sequence (row 0 = step 0, the first to play). Press a pad to toggle a hit on or off.

**LED colours**
| LED state | Meaning |
|---|---|
| Off | No hit programmed |
| Green (3) | Hit programmed |
| Yellow (1) | Current playhead position — hit playing now |
| Red (5) | Current playhead position — no hit |

**Bottom row** — Triggers a one-shot pulse on the corresponding channel at a fixed test velocity. Useful for checking tapper alignment without running the sequencer.

**Channel faders (CC 48–55)** — Set the strike force (pulse length) for each tapper independently. Fader fully down = minimum force; fully up = maximum force at the current tempo (see §2.5).

**Master fader (CC 56)** — Sets the sequencer tempo. Fully down = stopped; fully up = maximum tempo (configurable, default ≈ 63% of the hardware limit).

### 2.3 Programming a pattern

- Press any pad in the 8×8 grid to toggle a hit on that step for that channel.
- An active pad lights green. Press it again to remove the hit.
- The pattern plays back in real time; changes take effect immediately on the next pass.
- If the educational pad limit is active, pressing a new pad when the limit is reached will automatically remove the oldest active pad (FIFO — first in, first out). The removed pad's LED goes dark as confirmation.

### 2.4 Tempo control

The master fader (rightmost, CC 56) controls tempo when the unit is running standalone (no external MIDI clock). The fader value is scaled to the configured tempo range:

- Fader at 0 → sequencer stopped (sends MIDI Stop to output)
- Fader moving from 0 upward → sequencer starts at the next pattern boundary (sends MIDI Start)
- Fader at maximum → top tempo (default: approximately 80 internal units; adjust `TEMPO_FADER_MAX` in `Config.h`)

When an external MIDI clock is detected, the master fader is ignored and tempo is locked to the incoming clock.

### 2.5 Channel velocity (tapper force)

Each channel fader (CC 48–55) sets the RS485 output value that controls the solenoid pulse length for that channel. The actual output is scaled dynamically based on the current tempo:

- At low tempo: fader travel covers `SLIDER_FLOOR` to `SLIDER_MAX`
- At high tempo: fader travel covers `SLIDER_FLOOR_AT_MAX_TEMPO` to `SLIDER_MIN_AT_MAX_TEMPO`

This means the maximum achievable strike force automatically decreases as tempo increases, protecting the mechanism from over-driving at high repetition rates. The scaling is recalculated on every step, so a tempo change takes effect immediately without moving the faders.

### 2.6 MIDI synchronisation

RhythmSquid has a TRS MIDI input and output (Type A or B depending on the breakout board build — verify with your specific board).

**As a clock follower (slave):** Connect a MIDI clock source to the TRS MIDI input. The unit detects incoming clock pulses and locks to them within a configurable number of clocks (default: 12, approximately one step). The master fader is ignored while locked. Clock loss is detected after a configurable timeout (default: 500 ms) and the unit reverts to internal clock.

**As a clock master:** When running standalone, the unit generates and transmits MIDI clock on the TRS MIDI output, derived from the master fader tempo. Start and Stop messages are transmitted when the fader crosses zero.

**Daisy-chain / soft thru:** The MIDI output forwards received external clock, allowing multiple RhythmSquid units to be chained in series.

### 2.7 Educational limits

All limits are set in `include/Config.h` and take effect after recompiling and uploading. No runtime menu is required.

| Parameter | Constant | Default | Effect |
|---|---|---|---|
| Max active pads | `MAX_ACTIVE_PADS` | 8 | Maximum hits in the pattern; oldest removed on overflow (FIFO) |
| Tempo ceiling | `TEMPO_FADER_MAX` | 80 | Master fader top maps to this internal tempo value |
| Slider ceiling (low tempo) | `SLIDER_MAX` | 60 | Maximum output value when tempo is at minimum |
| Slider ceiling (high tempo) | `SLIDER_MIN_AT_MAX_TEMPO` | 20 | Maximum output value when tempo is at maximum |
| Slider floor (low tempo) | `SLIDER_FLOOR` | 5 | Minimum output value when tempo is at minimum |
| Slider floor (high tempo) | `SLIDER_FLOOR_AT_MAX_TEMPO` | 10 | Minimum output value when tempo is at maximum |
| Inactivity timeout | `INACTIVITY_TIMEOUT_MS` | 300000 | Milliseconds before all pads are silenced (5 minutes) |

### 2.8 Inactivity rest timer

If no pad or fader on the APC Mini is touched for the duration set by `INACTIVITY_TIMEOUT_MS` (default 5 minutes), all programmed hits are cleared and the grid goes dark. The sequencer continues running and the tempo setting is preserved. The next pad press or fader movement resets the timer and programming can begin again immediately.

### 2.9 Daisy-chaining multiple units

Connect the TRS MIDI output of unit 1 to the TRS MIDI input of unit 2, and so on. Each unit's MIDI thru forwards the clock signal. All units will lock to the same external clock source, or to unit 1's internal clock if no external clock is present. Each unit has its own APC Mini and operates its own pattern independently.

---

## 3. Design Documentation

### 3.1 System architecture

```
┌─────────────────────────────────────────────────────────────┐
│                      Arduino Mega ADK                       │
│                                                             │
│  USB Host ←──── AKAI APC Mini (USB MIDI)                   │
│                                                             │
│  Serial1  ←──── TRS MIDI In  (31250 baud)                  │
│  Serial1  ────→ TRS MIDI Out (31250 baud, via breakout)    │
│                                                             │
│  Serial   ←──→  DFRobot RS485 Shield                       │
│  Pin 2    ────→ RS485 Direction control                     │
└──────────────────────┬──────────────────────────────────────┘
                       │ RS485 bus (115200 baud)
                       ↓
              ┌─────────────────┐
              │   Driver Board  │  (8-channel solenoid driver)
              │  (own firmware) │
              └────────┬────────┘
                       │ 8× solenoid outputs
              ┌────────┴────────┐
              │   Tappers ×8    │  (solenoid + mounting + head)
              └─────────────────┘
```

All inter-board communication is over a single RS485 bus. The MIDI breakout board is a passive adapter between the ATmega's UART and the TRS MIDI connectors.

### 3.2 Software — ATmega ADK (main controller)

**Repository path:** `src/` and `include/`
**Platform:** PlatformIO, Arduino framework, target `megaADK`
**Language:** C++

#### Source files

| File | Role |
|---|---|
| `include/Config.h` | All tunable constants — educational limits, pin assignments, baud rates, sync parameters |
| `include/DrumSequencer.h` / `src/DrumSequencer.cpp` | 8×8 step sequencer, FIFO pad management, tempo-scaled velocity output |
| `include/APCminiInterface.h` / `src/ApcMiniInterface.cpp` | USB MIDI host driver wrapper for the AKAI APC Mini |
| `include/RS485Driver.h` / `src/RS485Driver.cpp` | RS485 framing and dimmer board write commands |
| `include/SyncIO.h` / `src/SyncIO.cpp` | MIDI clock input/output, external lock detection, internal clock generation |
| `src/main.cpp` | Top-level setup, loop, callback wiring, rest timer, tempo and slider scaling |

#### Key design decisions

**FIFO pad limiting** — When `MAX_ACTIVE_PADS` is reached, the oldest active pad is evicted rather than ignoring the new press. This keeps the instrument responsive and musical for young players who will otherwise become confused when the grid stops responding.

**Tempo-scaled velocity** — The RS485 output value for each channel is computed inside `DrumSequencer::advanceStep_()` on every step tick, using the live tempo value. This means tempo changes instantly affect strike force without requiring the player to move the faders. Both the floor and ceiling of the fader range scale linearly between their low-tempo and high-tempo configured values.

**Slider value storage** — Raw fader values (0–127) are stored in the sequencer. Scaling is deferred to fire time, so previously set values are automatically recalculated whenever the tempo changes.

**MIDI clock architecture** — `SyncIO` generates an internal clock derived from the tempo fader, forwards it to the MIDI output, and accepts an external clock on the MIDI input. External lock is detected after a configurable number of consecutive valid clocks, and lost after a configurable timeout. The sequencer is always driven by `tickFromMidiClock()` regardless of whether the source is internal or external.

**Rest timer** — Implemented in `main.cpp` using a `lastActivityMs` timestamp updated by both APC Mini callbacks. Checked once per loop iteration; fires `DrumSequencer::clearAllPads()` which also resets the FIFO queue.

#### Tuning parameters (all in `Config.h`)

```cpp
#define MAX_ACTIVE_PADS             8       // FIFO pad limit
#define INACTIVITY_TIMEOUT_MS  300000UL     // 5 minutes in ms
#define TEMPO_FADER_MAX             80      // master fader ceiling (0-127)
#define SLIDER_MAX                  60      // velocity ceiling at low tempo
#define SLIDER_MIN_AT_MAX_TEMPO     20      // velocity ceiling at high tempo
#define SLIDER_FLOOR                 5      // velocity floor at low tempo
#define SLIDER_FLOOR_AT_MAX_TEMPO   10      // velocity floor at high tempo
```

#### Dependencies

- [USB Host Shield 2.0](https://github.com/felis/USB_Host_Shield_2.0) (bundled in `lib/`)
- PlatformIO Arduino framework for AVR

### 3.3 Software — Driver board firmware

**Repository path:** *(separate repository / directory — to be documented)*
**Platform:** *(to be specified — e.g. ATtiny, STM32, or other)*
**Language:** *(to be specified)*

The driver board runs its own firmware that receives RS485 packets from the main controller and converts them into timed solenoid pulses on eight independent output channels. The packet format is:

```
[device address] [channel 0-7] [pulse value 0-255]
```

The pulse value controls the on-time of the solenoid drive signal, directly setting the strike force of the tapper. Value 0 is silent; higher values produce longer and therefore harder strikes, up to the hardware limit set in the driver firmware.

> **TODO:** Add driver board firmware source path, build instructions, and packet timing details.

### 3.4 Electronics — Driver board


### Dimmer box
![dimmerbox](./images/dimmer.jpg)

With the jumper switches channel selection (0..3), baudrate (low: 115200, high: 1000000), mode (dimmer or pulse-time) can be selected. 

    sideview on dimmercard for squid
                              c0 c1 m  bd
    pwr]_____________________[on on on off]___

    |channel 0:| c0 on,  c1 on            |
    |channel 1:| c0 off, c1 on            |
    |channel 2:| c0 on,  c2 off           |
    |channel 3:| c0 off, c2 off           |
    |mode:     | pulse: on, dimmer: off   |
    |baudrate: | 115200: off, 1000000: on |


**Design files path:** *(to be specified — e.g. `hardware/driver-board/`)*
**Tool:** *(to be specified — e.g. KiCad, EasyEDA)*

The driver board accepts the RS485 bus and drives eight solenoid channels. Key design features:

- RS485 transceiver for bus connection
- 8× high-side or low-side solenoid driver outputs (specify transistor/MOSFET type)
- Flyback diode protection on each solenoid output
- Onboard microcontroller running the driver firmware
- Power input for solenoid supply (specify voltage — typically 12–24 V)
- Logic supply derived from or separate to solenoid supply

> **TODO:** Add schematic PDF path, PCB layout image, Gerber file path, and key component references.

### 3.5 Electronics — MIDI breakout board

**Design files path:** *(to be specified)*
**Tool:** *(to be specified)*

A small passive breakout that connects the Arduino Mega ADK's hardware UART (Serial1, pins 18/19) to standard 3.5 mm TRS MIDI connectors. The board contains:

- 1× TRS MIDI input with optocoupler isolation (6N138 or equivalent)
- 1× TRS MIDI output with current-limiting resistors
- Pin header for connection to the Mega ADK or RS485 shield
- TRS connector type: 3.5 mm (MIDI Type A or B — verify build)

> **TODO:** Add schematic PDF path, PCB layout image, Gerber file path.

### 3.6 Electronics — Arduino Mega ADK

The main controller board. Key specifications relevant to this project:

- MCU: ATmega2560
- USB Host controller: MAX3421E (on-board, used for APC Mini connection)
- UARTs: 4× hardware UART; Serial (pins 0/1) used for RS485, Serial1 (pins 18/19) used for MIDI
- Operating voltage: 5 V
- Digital I/O: Pin 2 used for RS485 direction control
- Pin 7: driven HIGH on startup as a USB Host Shield workaround (see `ApcMiniInterface.cpp`)
- Pin 19: configured `INPUT_PULLUP` for MIDI RX

The Mega ADK is used rather than a standard Mega 2560 because of its built-in USB Host capability, which is required for the APC Mini connection without an additional shield.

### 3.7 Electronics — DFRobot RS485 Shield

A standard RS485 communication shield stacked on top of the Mega ADK.

- Converts the Mega's Serial UART (TX/RX on pins 0/1) to RS485 differential signalling
- Direction control pin: pin 2 (configured in `Config.h` as `RS485_DIR_PIN`)
- Baud rate: 115200 (configured in `Config.h` as `RS485_BAUD`)
- Bus topology: single master (Mega ADK) to single slave (driver board); can be extended to multiple slaves with address scheme

**Stacking note:** Verify that the DFRobot shield's UART pin mapping does not conflict with other shields when stacked.

### 3.8 Mechanical — Case (laser cut)

**Design files path:** *(to be specified — e.g. `hardware/case/laser/`)*
**Material:** *(to be specified — e.g. 4 mm birch plywood, 3 mm acrylic)*
**Tool:** *(to be specified — e.g. LightBurn, Inkscape SVG)*

The main case enclosures the electronics (Mega ADK, RS485 shield, MIDI breakout) and provides mounting points for the eight tapper assemblies. The laser-cut panels are assembled with finger joints or tab-and-slot (to be specified).

Panels:
- Top panel — tapper mounting holes (8×, specify diameter and spacing)
- Bottom panel — with rubber foot mounting points
- Front panel — USB host port cutout (APC Mini cable), power input
- Rear panel — RS485 connector, TRS MIDI in/out, power switch
- Left and right side panels

> **TODO:** Add file list (SVG/DXF), material thicknesses, kerf compensation values, and assembly order.

### 3.9 Mechanical — Case additions (3D printed)

**Design files path:** *(to be specified — e.g. `hardware/case/3dprint/`)*
**Format:** STL / source (Fusion 360 / FreeCAD / OpenSCAD — to be specified)
**Material:** PLA or PETG recommended

| Part | Description |
|---|---|
| Cover plates | Decorative / protective panels for laser-cut panel edges or openings |
| Feet | Rubber-insert feet for the underside of the case; provide grip and vibration isolation |

> **TODO:** Add per-part print settings (layer height, infill, supports), file names, and orientation notes.

### 3.10 Mechanical — Tappers

Each of the eight tapper assemblies consists of the following parts:

#### Solenoid

- Type: *(to be specified — push or pull, voltage, stroke length, force)*
- Operating voltage: *(to be specified)*
- Duty cycle: *(to be specified — important for educational use at sustained tempos)*
- Connection: two-wire; polarity to be observed if diode is asymmetric

#### 3D printed parts

**Design files path:** *(to be specified — e.g. `hardware/tappers/3dprint/`)*

| Part | Description |
|---|---|
| Mounting plate | Fixes the solenoid to the case top panel; aligns the stroke axis perpendicular to the playing surface |
| Tapper head | Tip attached to the solenoid's moving core; determines contact area and feel |
| Diaper | A retaining collar or sleeve that keeps the solenoid's core (plunger) captured when the solenoid is de-energised, preventing it from falling out during handling |

> **TODO:** Add per-part print settings, file names, material notes (the tapper head may benefit from flexible TPU for a softer strike), and assembly sequence.

#### Assembly notes

1. Thread the solenoid core through the diaper before inserting into the solenoid body.
2. Mount the solenoid into the mounting plate and secure to the case top panel.
3. Attach the tapper head to the core tip.
4. Connect the solenoid wires to the driver board output terminals, observing channel order.
5. Verify the stroke clears the playing surface by 1–2 mm at rest.

---

## 4. Bill of Materials (BOM)

> This BOM is a starting point. Quantities marked with `×?` are to be confirmed. Supplier and part number columns are left blank for you to populate.

| # | Description | Qty | Supplier | Part no. / notes |
|---|---|---|---|---|
| **Electronics** | | | | |
| 1 | Arduino Mega ADK | 1 | | |
| 2 | DFRobot RS485 Shield for Arduino | 1 | | |
| 3 | AKAI APC Mini (mk1 or mk2) | 1 | | USB MIDI controller |
| 4 | Driver board PCB (custom) | 1 | | See §3.4 |
| 5 | MIDI breakout board PCB (custom) | 1 | | See §3.5 |
| 6 | RS485 transceiver IC | 1 | | e.g. MAX485, SP3485 |
| 7 | Solenoid driver transistor / MOSFET | 8 | | e.g. TIP120, IRLZ44N |
| 8 | Flyback diode | 8 | | e.g. 1N4007 |
| 9 | Optocoupler (MIDI input isolation) | 1 | | e.g. 6N138, PC900V |
| 10 | 3.5 mm TRS jack, panel mount | 2 | | MIDI in + MIDI out |
| 11 | USB-A cable (APC Mini to Mega ADK) | 1 | | |
| 12 | Power supply (solenoid rail) | 1 | | Voltage TBD |
| 13 | Power supply (logic rail, 5 V / 9 V) | 1 | | or shared with above |
| 14 | Solenoid | 8 | | Spec TBD (see §3.10) |
| 15 | Resistors, capacitors (misc.) | ×? | | Per schematic |
| 16 | Pin headers / connectors | ×? | | Per board design |
| **Mechanical** | | | | |
| 17 | Laser-cut case panels | 1 set | | See §3.8 |
| 18 | 3D printed cover plates | ×? | | See §3.9 |
| 19 | 3D printed feet | 4 | | See §3.9 |
| 20 | Rubber inserts for feet | 4 | | |
| 21 | 3D printed tapper mounting plate | 8 | | See §3.10 |
| 22 | 3D printed tapper head | 8 | | See §3.10; consider TPU |
| 23 | 3D printed solenoid diaper | 8 | | See §3.10 |
| 24 | M3 screws, assorted lengths | ×? | | Case and tapper assembly |
| 25 | M3 nuts / heat-set inserts | ×? | | |
| 26 | Wood screws or bolts (case assembly) | ×? | | Finger joint / tab reinforcement |
| **Consumables** | | | | |
| 27 | Hookup wire (stranded, 24–26 AWG) | ×? | | Internal wiring |
| 28 | Heat shrink tubing | ×? | | |
| 29 | Cable ties | ×? | | |
| 30 | Wood glue or acrylic cement | ×? | | Case bonding if used |

---

*Documentation version: January 2026 — e13*
*Software modifications (educational limits): April 2026*