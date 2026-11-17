#pragma once
#include <Arduino.h>

// ---------- Shared serial line: USB (web UI) + RS485 (driver board) ----------
// The Mega's USB-B port and the stacked RS485 shield ("Animatronics Shield
// 2.0", E13-2015) both sit on Serial (pins 0/1). They share it like this:
//  - The RS485 transceiver is held in transmit mode permanently
//    (RS485_HOLD_TRANSMIT). On a typical MAX485-style transceiver this puts
//    its receiver output in high impedance, so only the USB chip drives
//    pin 0 (RX0): web UI -> sequencer works.
//  - Everything the sequencer transmits reaches both the laptop and the
//    driver board. The driver board ignores the web UI messages (they never
//    contain 0xFF, its packet header); the Node server must skip the dimmer
//    packets (see SerialControlInterface.h).
// UNVERIFIED for this shield (no schematic in the repo): that pin 2 is the
// transceiver direction pin with HIGH = transmit (the original firmware used
// it that way), and how its receiver output connects to pin 0.
// Safe only because the driver board never transmits
// (software/driverboard/src/main.cpp keeps its RS485 chip in listen mode).

// ---------- RS485 (Dimmerboard) ----------
#define RS485_PORT Serial
#define RS485_BAUD 115200      // must match the driver board's baud jumper
#define RS485_DIR_PIN 2
#define RS485_HOLD_TRANSMIT 1  // 1: DIR pin held HIGH (required while shared)

// ---------- Web UI control (USB serial) ----------
// Same UART as RS485, so necessarily the same baud rate.
#define CONTROL_PORT RS485_PORT
#define CONTROL_BAUD RS485_BAUD

// Maximum number of control bytes allowed to wait in the TX buffer. Keeps
// dimmer packets (which share the buffer) from queueing behind UI feedback:
// 24 bytes = ~2 ms at 115200 baud.
#define CONTROL_TX_MAX_QUEUED 24

// ---------- Debug ----------
// Never route debug output to Serial: it would mix text into both the web UI
// stream and the RS485 bus. To debug, point DEBUG_PORT at a free UART
// (e.g. Serial3, pins 14/15) and use a USB-TTL adapter.
#define ENABLE_DEBUG 0

// Route debug prints here when enabled
#define DEBUG_PORT Serial3
#define DEBUG_BAUD 115200

#if ENABLE_DEBUG
  #define DBG_BEGIN()  do { DEBUG_PORT.begin(DEBUG_BAUD); } while (0)
  #define DBG_PRINT(x) do { DEBUG_PORT.print(x); } while (0)
  #define DBG_PRINTLN(x) do { DEBUG_PORT.println(x); } while (0)
#else
  #define DBG_BEGIN()  do {} while (0)
  #define DBG_PRINT(x) do {} while (0)
  #define DBG_PRINTLN(x) do {} while (0)
#endif

// ---------- MIDI Sync over UART (TRS MIDI) ----------
#define ENABLE_SYNC_IO 1
#define SYNC_PORT Serial1
#define SYNC_MIDI_BAUD 31250

// External clock detection timeout (ms)
#define SYNC_EXT_TIMEOUT_MS 500

// ---------- Startup defaults ----------
// Must match the defaults in the web UI. Both are raw fader values (0-127),
// the same unit that is sent over the control port.
// Tempo: 51 -> 51 * TEMPO_FADER_MAX / 127 = 32 internal tempo units.
#define DEFAULT_TEMPO_FADER   51
// Channel strike force: ~5% of the fader range (0.05 * 127 = 6.35).
#define DEFAULT_SLIDER         6

// ---------- Educational limits ----------

// Maximum number of simultaneously active pads across the whole pattern.
// When a new pad is pressed above this limit, the oldest active pad is
// deactivated automatically (FIFO).
#define MAX_ACTIVE_PADS  24

// Inactivity timeout: after this many ms without any web UI input,
// all pads are silenced. The sequencer keeps running. (5 min = 300000)
#define INACTIVITY_TIMEOUT_MS  300000UL

// Tempo fader ceiling. The raw master fader sends 0-127; values above
// TEMPO_FADER_MAX are clamped to TEMPO_FADER_MAX before being passed to
// the sequencer. Reduce to lower the maximum BPM.
#define TEMPO_FADER_MAX  80

// Per-channel slider (pulse length / velocity) scaling.
// Both the floor and ceiling scale linearly with tempo:
//
//   at tempo == 0               -> output range is SLIDER_FLOOR .. SLIDER_MAX
//   at tempo == TEMPO_FADER_MAX -> output range is SLIDER_FLOOR_AT_MAX_TEMPO .. SLIDER_MIN_AT_MAX_TEMPO
//
// The fader travel is mapped across floor..ceiling at the current tempo,
// so the full physical range always does something useful.
// The RS485 output value is max(2 * scaledSlider, 5).
#define SLIDER_MAX                  60   // output ceiling at lowest tempo
#define SLIDER_MIN_AT_MAX_TEMPO     20   // output ceiling at highest tempo
#define SLIDER_FLOOR                 5   // output floor at lowest tempo
#define SLIDER_FLOOR_AT_MAX_TEMPO   10   // output floor at highest tempo (higher = harder minimum strike)