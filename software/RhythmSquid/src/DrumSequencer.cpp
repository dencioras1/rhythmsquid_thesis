#include "DrumSequencer.h"
#include "Config.h"
#include <string.h>

DrumSequencer::DrumSequencer(RS485Driver& rs485)
: rs485_(rs485),
  tempo_((uint8_t)((uint16_t)DEFAULT_TEMPO_FADER * TEMPO_FADER_MAX / 127)),
  step_(0),
  counter_(0),
  midiClockAccum_(0),
  padQueueLen_(0) {}

void DrumSequencer::begin() {
  memset(track_,    0, sizeof(track_));
  memset(led_,      0, sizeof(led_));
  memset(padQueue_, 0, sizeof(padQueue_));
  padQueueLen_ = 0;

  for (uint8_t i = 0; i < kChannels; ++i) slider_[i] = DEFAULT_SLIDER;

  tempo_ = (uint8_t)((uint16_t)DEFAULT_TEMPO_FADER * TEMPO_FADER_MAX / 127);
  step_ = 0;
  counter_ = 0;
  midiClockAccum_ = 0;
}

void DrumSequencer::setTempo(uint8_t v) { tempo_ = v; }
uint8_t DrumSequencer::tempo() const { return tempo_; }

void DrumSequencer::setSlider(uint8_t ch, uint8_t v) {
  if (ch < kChannels) slider_[ch] = v;
}
uint8_t DrumSequencer::slider(uint8_t ch) const {
  return (ch < kChannels) ? slider_[ch] : 0;
}

const uint8_t* DrumSequencer::leds() const { return led_; }

bool DrumSequencer::isBottomRow(uint8_t note) const {
  return (note >= 64 && note < 72);
}

void DrumSequencer::handleBottomRow(uint8_t note) {
  // Original behavior: DimmerBoardWrite(0, 71-z, 5)
  rs485_.dimmerBoardWrite(0, (uint8_t)(71 - note), 5);
}

void DrumSequencer::clearPlayhead() {
  // Remove only the "playhead" highlights:
  // - current step highlight values: 5 (empty) or 1 (hit at current step)
  // Restore pads to their normal "programmed" state: 3 if track active else 0.
  for (uint8_t i = 0; i < kPads; ++i) {
    if (led_[i] == 5 || led_[i] == 1) {
      led_[i] = (track_[i] > 0) ? 3 : 0;
    }
  }
}

void DrumSequencer::clearAllPads() {
  memset(track_,    0, sizeof(track_));
  memset(led_,      0, sizeof(led_));
  memset(padQueue_, 0, sizeof(padQueue_));
  padQueueLen_ = 0;
}

void DrumSequencer::togglePad(uint8_t padNote) {
  if (padNote >= kPads) return;

  const uint8_t ch = (uint8_t)(padNote % kChannels);
  uint8_t& cell = track_[padNote];

  if (cell > 0) {
    // --- Deactivate: remove from FIFO queue ---
    cell = 0;
    for (uint8_t i = 0; i < padQueueLen_; ++i) {
      if (padQueue_[i] == padNote) {
        // Shift remaining entries down
        for (uint8_t j = i; j < padQueueLen_ - 1; ++j)
          padQueue_[j] = padQueue_[j + 1];
        padQueueLen_--;
        break;
      }
    }
  } else {
    // --- Activate ---
    if (padQueueLen_ >= MAX_ACTIVE_PADS) {
      // Evict the oldest pad (front of queue) — FIFO
      const uint8_t evict = padQueue_[0];
      track_[evict] = 0;
      led_[evict]   = 0;
      // Shift queue left
      for (uint8_t i = 0; i < padQueueLen_ - 1; ++i)
        padQueue_[i] = padQueue_[i + 1];
      padQueueLen_--;
    }
    // Add new pad at back of queue
    cell = (uint8_t)(slider_[ch] + 1);
    padQueue_[padQueueLen_++] = padNote;
  }

  // Update LED for the pressed pad right away. If the pad is under the
  // playhead (1 = hit, 5 = no hit), keep the playhead colour but reflect the
  // new state, so the UI gets immediate feedback.
  const bool on = (cell > 0);
  uint8_t& b = led_[padNote];
  if (b == 1 || b == 5) b = on ? 1 : 5;
  else                  b = on ? 3 : 0;
}

void DrumSequencer::setPad(uint8_t padNote, bool on) {
  if (padNote >= kPads) return;
  if ((track_[padNote] > 0) == on) return;  // already in the requested state
  togglePad(padNote);
}

void DrumSequencer::tickInternal() {
  // Original style: counter += tempo; if counter > 120 => step
  counter_ += tempo_;
  if (counter_ > 120) {
    counter_ = 0;
    advanceStep_();
  }
}

void DrumSequencer::tickFromMidiClock() {
  // Advance a step every kClocksPerStep MIDI clock ticks
  midiClockAccum_++;
  if (midiClockAccum_ >= kClocksPerStep) {
    midiClockAccum_ = 0;
    advanceStep_();
  }
}

void DrumSequencer::advanceStep_() {
  step_++;
  if (step_ >= kSteps) step_ = 0;

  const uint8_t prev = (step_ == 0) ? (kSteps - 1) : (uint8_t)(step_ - 1);

  // Compute tempo-dependent floor and ceiling for slider output.
  // Both interpolate linearly between their low-tempo and high-tempo values.
  const uint8_t sliderCeiling = (TEMPO_FADER_MAX == 0) ? SLIDER_MAX :
      (uint8_t)(SLIDER_MAX -
                (uint16_t)(SLIDER_MAX - SLIDER_MIN_AT_MAX_TEMPO) * tempo_ / TEMPO_FADER_MAX);
  const uint8_t sliderFloor = (TEMPO_FADER_MAX == 0) ? SLIDER_FLOOR :
      (uint8_t)(SLIDER_FLOOR +
                (uint16_t)(SLIDER_FLOOR_AT_MAX_TEMPO - SLIDER_FLOOR) * tempo_ / TEMPO_FADER_MAX);

  for (uint8_t ch = 0; ch < kChannels; ++ch) {
    const uint8_t idxCur  = (uint8_t)(ch + step_ * kChannels);
    const uint8_t idxPrev = (uint8_t)(ch + prev  * kChannels);

    if (track_[idxCur] > 0) {
      led_[idxCur] = 1;

      // Map raw slider (0-127) across floor..ceiling at the current tempo.
      const uint8_t scaledSlider =
          sliderFloor + (uint8_t)((uint16_t)slider_[ch] * (sliderCeiling - sliderFloor) / 127);
      const uint8_t outChan = (uint8_t)(7 - ch);
      const uint8_t outVal  = (uint8_t)max((int)(2 * scaledSlider), 5);
      rs485_.dimmerBoardWrite(0, outChan, outVal);
    } else {
      led_[idxCur] = 5;
    }

    // Previous step: show 3 if active else 0
    led_[idxPrev] = (track_[idxPrev] > 0) ? 3 : 0;
  }
}

void DrumSequencer::resetPosition() {
  step_ = 0;
  midiClockAccum_ = 0;
}

void DrumSequencer::stop() {
  // optional: freeze step, clear LEDs, etc.
  clearPlayhead();
}

bool DrumSequencer::atPatternStart() const {
  // tickFromMidiClock() advances midiClockAccum_ and calls advanceStep_()
  // midiClockAccum_ == 0 means "tick 0 of the step"
  // step_ == 0 means "first step of pattern"
  return (step_ == 0) && (midiClockAccum_ == 0);
}

uint32_t DrumSequencer::internalClockPeriodMicros(uint16_t loopDelayMs) const {
  // Keep your original tempo mapping exactly, but don't hardcode 50ms.
  // stepPeriodMs = loopDelayMs * 120 / tempo
  // clockPeriodUs = stepPeriodMs*1000 / kClocksPerStep
  if (tempo_ == 0) return 0xFFFFFFFFUL;

  const uint32_t stepPeriodUs =
      (uint32_t)loopDelayMs * 120000UL / (uint32_t)tempo_;

  return stepPeriodUs / (uint32_t)kClocksPerStep;
}