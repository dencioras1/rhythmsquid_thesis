#pragma once
#include <Arduino.h>

// ---------- Debug ----------
#define ENABLE_DEBUG 0

// Route debug prints here when enabled. Not Serial: that is the USB port,
// used by the web UI (see USB hit input below). To debug, use a free UART
// (Serial3 = pins 14/15) with a USB-TTL adapter.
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

// ---------- RS485 (Dimmerboard) ----------
#define RS485_PORT Serial2
#define RS485_BAUD 57600
#define RS485_DIR_PIN 22

// ---------- USB hit input (web UI) ----------
// The web page keeps time and sends one 3-byte message per hit over the
// Arduino's USB port (protocol: include/UsbHitInput.h). Must match BAUD_RATE
// in the web UI's serial-output.js.
#define ENABLE_USB_HITS 1
#define USB_HIT_PORT Serial
#define USB_HIT_BAUD 115200

// Allowed strike values from the web UI. Same range the APC sliders can
// produce: max(2 * scaledSlider, 5), so 5 .. 2 * SLIDER_MAX.
#define USB_HIT_MIN_VALUE 5
#define USB_HIT_MAX_VALUE (2 * SLIDER_MAX)

// ---------- MIDI Sync over UART (TRS MIDI) ----------
#define ENABLE_SYNC_IO 1
#define SYNC_PORT Serial1
#define SYNC_MIDI_BAUD 31250

// External clock detection timeout (ms)
#define SYNC_EXT_TIMEOUT_MS 500

// ---------- Educational limits ----------

// Maximum number of simultaneously active pads across the whole pattern.
// When a new pad is pressed above this limit, the oldest active pad is
// deactivated automatically (FIFO).
#define MAX_ACTIVE_PADS  24

// Inactivity timeout: after this many ms without any APC Mini input,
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