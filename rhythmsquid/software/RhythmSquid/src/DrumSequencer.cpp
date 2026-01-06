#include "DrumSequencer.h"
#include <string.h>

DrumSequencer::DrumSequencer(RS485Driver& rs485)
: rs485_(rs485),
  tempo_(32),
  step_(0),
  counter_(0),
  midiClockAccum_(0) {}

void DrumSequencer::begin() {
  memset(track_, 0, sizeof(track_));
  memset(led_,   0, sizeof(led_));

  for (uint8_t i = 0; i < kChannels; ++i) slider_[i] = 1;

  tempo_ = 32;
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
void DrumSequencer::togglePad(uint8_t padNote) {
  if (padNote >= kPads) return;

  const uint8_t ch = (uint8_t)(padNote % kChannels);
  uint8_t& cell = track_[padNote];

  // Original: toggle between 0 and slider[ch]+1
  cell = (cell > 0) ? 0 : (uint8_t)(slider_[ch] + 1);

  // Original-ish LED toggle for the pressed pad (when not step-highlight)
  uint8_t& b = led_[padNote];
  if (b == 3) b = 0;
  else if (b == 0) b = 3;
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

  for (uint8_t ch = 0; ch < kChannels; ++ch) {
    const uint8_t idxCur  = (uint8_t)(ch + step_ * kChannels);
    const uint8_t idxPrev = (uint8_t)(ch + prev  * kChannels);

    if (track_[idxCur] > 0) {
      led_[idxCur] = 1;

      // Original mapping:
      // channel = 7-n, value = max(2*slider, 5)
      const uint8_t outChan = (uint8_t)(7 - ch);
      const uint8_t outVal  = (uint8_t)max((int)(2 * slider_[ch]), 5);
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
  // midiClockAccum_ == 0 means “tick 0 of the step”
  // step_ == 0 means “first step of pattern”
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
