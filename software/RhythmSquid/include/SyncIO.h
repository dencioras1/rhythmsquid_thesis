#pragma once
#include <Arduino.h>

// MIDI realtime bytes
static constexpr uint8_t MIDI_CLOCK    = 0xF8;
static constexpr uint8_t MIDI_START    = 0xFA;
static constexpr uint8_t MIDI_CONTINUE = 0xFB;
static constexpr uint8_t MIDI_STOP     = 0xFC;

class SyncIO {
public:
  struct Config {
    uint32_t baud = 31250;

    // How many consecutive MIDI clock bytes (0xF8) needed to "lock" to external.
    // 6 clocks is 1/4 note at 24ppqn? No: 24 clocks per quarter note.
    // This is just a validation count to reject noise; 6 is a good start.
    uint8_t  lockClocks = 6;

    // If no external clocks for this long, drop external lock (ms)
    uint16_t timeoutMs = 500;

    // How many MIDI clocks to send per call when internal clock is behind
    // (burst limiting; normally 1)
    uint8_t  maxInternalCatchup = 1;

    // If true, enable internal MIDI clock generation when external not locked
    bool     generateInternal = true;

    // If true, forward received realtime bytes (clock/start/stop/continue) to TX
    bool     forwardExternal = true;

        // ---- Sanity filter for incoming MIDI clock (0xF8) ----
    // Accepted range for time between clocks (us). Rejects bursts/noise.
    // Defaults cover roughly ~25..312 BPM (24 PPQN clock).
    uint32_t minClockUs = 8000;     // too fast -> noise
    uint32_t maxClockUs = 100000;   // too slow -> ignore / not lock

    // After external clock disappears, keep last good external period for a bit (ms)
    uint16_t holdAfterLossMs = 1500;
  };

  explicit SyncIO(HardwareSerial& port, uint8_t rxPin = 255);

  void begin(const Config& cfg);

  // Call as often as possible. Handles RX parsing, forwarding, and internal clock generation.
  // internalClockPeriodUs: period between MIDI clocks (0xF8) in microseconds.
  void update(uint32_t nowUs, uint32_t nowMs, uint32_t internalClockPeriodUs);

  // True if we consider external clock present/locked.
  bool externalLocked(uint32_t nowMs) const;

  // Returns how many MIDI clock ticks (0xF8) were received since last consume.
  uint8_t consumeRxClockCount();

  // Returns true if a START/STOP/CONTINUE was received since last consume (optional).
  bool consumeStart();
  bool consumeStop();
  bool consumeContinue();

  void sendStart();
  void sendStop();  

private:
  void handleRxByte_(uint8_t b, uint32_t nowMs, uint32_t nowUs);
  void setExternalLock_(bool locked);

  HardwareSerial& port_;
  uint8_t rxPin_;

  Config cfg_;

  // External detection / lock state
  bool externalLocked_;
  uint32_t lastClockMs_;
  uint8_t consecutiveClocks_;

  // RX event counters/flags
  volatile uint8_t rxClockCount_;
  volatile bool rxStart_;
  volatile bool rxStop_;
  volatile bool rxContinue_;

  // Internal clock scheduler
  uint32_t nextInternalClockUs_;
  // Sanity-check timing for received clocks (noise rejection)
  uint32_t lastClockUs_;        // timestamp (us) of last *received* 0xF8 (raw)
  uint32_t lastGoodClockUs_;    // last accepted dt between clocks (us)

  // Hold last good external tempo briefly after external clock disappears
  uint32_t holdUntilMs_;        // while nowMs < holdUntilMs_, keep lastGoodClockUs_
  uint32_t ignoreRxUntilMs_;   // ignore external RX until this time (ms)

};
