#pragma once
#include <Arduino.h>
#include "RS485Driver.h"

class DrumSequencer {
public:
  static constexpr uint8_t kChannels = 8;
  static constexpr uint8_t kSteps    = 8;
  static constexpr uint8_t kPads     = kChannels * kSteps; // 64

  // If your grid step corresponds to an 8th note, then 24 PPQN / 2 = 12 clocks/step.
  static constexpr uint8_t kClocksPerStep = 12;

  explicit DrumSequencer(RS485Driver& rs485);

  void begin();

  // Legacy internal stepping (original style): call every LOOPDELAY_MS
  void tickInternal();

  // External or internal MIDI clock stepping: call once per MIDI clock (0xF8)
  void tickFromMidiClock();

  void resetPosition();
  void stop();
  bool atPatternStart() const;

  void setTempo(uint8_t v);
  uint8_t tempo() const;

  void setSlider(uint8_t ch, uint8_t v);
  uint8_t slider(uint8_t ch) const;

  void togglePad(uint8_t padNote);

  // Set a pad explicitly on or off (idempotent; same FIFO limit as togglePad).
  void setPad(uint8_t padNote, bool on);

  bool isBottomRow(uint8_t note) const;
  void handleBottomRow(uint8_t note);
  void clearPlayhead();

  // Silence all pads (e.g. called by the inactivity rest timer).
  // The sequencer keeps running; pads are simply all set to zero.
  void clearAllPads();

  const uint8_t* leds() const;

  // Derive MIDI clock period from your original tempo mapping.
  // loopDelayMs must match the cadence used by tickInternal() in main.
  uint32_t internalClockPeriodMicros(uint16_t loopDelayMs) const;

private:
  void advanceStep_();

  RS485Driver& rs485_;

  uint8_t track_[kPads]; // 0 or "velocity-ish"
  uint8_t led_[kPads];   // LED values (0 off, 3 hit, 1/5 playhead)
  uint8_t slider_[kChannels];

  uint8_t tempo_;
  uint8_t step_;

  // For legacy internal stepping
  uint16_t counter_;

  // For MIDI clock stepping
  uint8_t midiClockAccum_;

  // FIFO queue for MAX_ACTIVE_PADS enforcement.
  // Stores pad indices in activation order (oldest first).
  uint8_t padQueue_[kPads];
  uint8_t padQueueLen_;
};