#pragma once
#include <Arduino.h>

// ---------- Debug ----------
#define ENABLE_DEBUG 1

// Route debug prints here when enabled
#define DEBUG_PORT Serial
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
#define RS485_PORT Serial
#define RS485_BAUD 115200
#define RS485_DIR_PIN 2

// ---------- MIDI Sync over UART (TRS MIDI) ----------
#define ENABLE_SYNC_IO 1
#define SYNC_PORT Serial1
#define SYNC_MIDI_BAUD 31250

// External clock detection timeout (ms)
#define SYNC_EXT_TIMEOUT_MS 500
