#include "SyncIO.h"

SyncIO::SyncIO(HardwareSerial& port, uint8_t rxPin)
: port_(port),
  rxPin_(rxPin),
  cfg_(),
  externalLocked_(false),
  lastClockMs_(0),
  lastClockUs_(0),
  lastGoodClockUs_(0),
  holdUntilMs_(0),
  consecutiveClocks_(0),
  rxClockCount_(0),
  rxStart_(false),
  rxStop_(false),
  rxContinue_(false),
  nextInternalClockUs_(0) {}


void SyncIO::begin(const Config& cfg) {
  cfg_ = cfg;
  port_.begin(cfg_.baud);

  // If caller provided a specific RX pin (Mega RX1 is 19), pull it up to avoid floating noise.
  if (rxPin_ != 255) {
    pinMode(rxPin_, INPUT_PULLUP);
  }

  externalLocked_ = false;
  consecutiveClocks_ = 0;

  // Make externalLocked() false immediately after boot
  lastClockMs_ = millis() - (uint32_t)cfg_.timeoutMs - 1;

  // Sanity-check state
  lastClockUs_ = 0;
  lastGoodClockUs_ = 0;
  holdUntilMs_ = 0;
  ignoreRxUntilMs_ = 0;

  rxClockCount_ = 0;
  rxStart_ = rxStop_ = rxContinue_ = false;

  nextInternalClockUs_ = micros();
}


bool SyncIO::externalLocked(uint32_t nowMs) const {
  if (!externalLocked_) return false;
  // Drop lock if we haven't seen clocks recently
  if ((uint32_t)(nowMs - lastClockMs_) > (uint32_t)cfg_.timeoutMs) return false;
  return true;
}

uint8_t SyncIO::consumeRxClockCount() {
  uint8_t n = rxClockCount_;
  rxClockCount_ = 0;
  return n;
}

bool SyncIO::consumeStart() {
  bool v = rxStart_;
  rxStart_ = false;
  return v;
}
bool SyncIO::consumeStop() {
  bool v = rxStop_;
  rxStop_ = false;
  return v;
}
bool SyncIO::consumeContinue() {
  bool v = rxContinue_;
  rxContinue_ = false;
  return v;
}

void SyncIO::setExternalLock_(bool locked) {
  externalLocked_ = locked;
  if (!locked) {
    consecutiveClocks_ = 0;
    lastClockUs_ = 0; // next received clock will be treated as "first"
  }
}


void SyncIO::handleRxByte_(uint8_t b, uint32_t nowMs, uint32_t nowUs) {
  // Ignore any incoming bytes during the blanking window
  if ((int32_t)(nowMs - ignoreRxUntilMs_) < 0) {
    return;
  }

  switch (b) {
    case MIDI_CLOCK: {
      // Compute dt between successive received clocks
      uint32_t dtUs = 0;
      if (lastClockUs_ != 0) {
        dtUs = nowUs - lastClockUs_;
      }
      lastClockUs_ = nowUs;

      // First clock after silence has no meaningful dt; don't lock from it
      if (dtUs == 0) {
        consecutiveClocks_ = 0;
        break;
      }

      // Sanity filter: reject unrealistic clock spacing (bursts/noise)
      if (dtUs < cfg_.minClockUs || dtUs > cfg_.maxClockUs) {
        consecutiveClocks_ = 0;
        break;
      }

      // Accepted valid clock
      lastClockMs_ = nowMs;
      lastGoodClockUs_ = dtUs;

      if (rxClockCount_ != 255) rxClockCount_++;

      if (consecutiveClocks_ < 255) consecutiveClocks_++;
      if (!externalLocked_ && consecutiveClocks_ >= cfg_.lockClocks) {
        setExternalLock_(true);
      }

      // Forward external clock to output if enabled
      if (cfg_.forwardExternal) {
        port_.write(MIDI_CLOCK);
      }
    } break;

    case MIDI_START:
      rxStart_ = true;
      consecutiveClocks_ = 0; // require clocks to lock
      if (cfg_.forwardExternal) port_.write(MIDI_START);
      break;

    case MIDI_CONTINUE:
      rxContinue_ = true;
      if (cfg_.forwardExternal) port_.write(MIDI_CONTINUE);
      break;

    case MIDI_STOP:
      rxStop_ = true;
      if (cfg_.forwardExternal) port_.write(MIDI_STOP);
      break;

    default:
      // Ignore other bytes; do not treat as external activity
      break;
  }
}

void SyncIO::sendStart() { port_.write(MIDI_START); }
void SyncIO::sendStop()  { port_.write(MIDI_STOP);  }

void SyncIO::update(uint32_t nowUs, uint32_t nowMs, uint32_t internalClockPeriodUs) {
  // ---- RX: parse incoming bytes ----
  while (port_.available() > 0) {
    const uint8_t b = (uint8_t)port_.read();
    handleRxByte_(b, nowMs, nowUs);
  }

  // If locked but no clocks recently, drop lock and start hold window
  if (externalLocked_ && (uint32_t)(nowMs - lastClockMs_) > (uint32_t)cfg_.timeoutMs) {
    setExternalLock_(false);
    holdUntilMs_ = nowMs + (uint32_t)cfg_.holdAfterLossMs;

      // NEW: blank RX briefly to ignore unplug/reset garbage
    ignoreRxUntilMs_ = nowMs + 500;   // start with 250ms; tune 100..500ms
  }

  if (!cfg_.generateInternal) return;
  if (externalLocked(nowMs)) return;

  // Choose internal clock period
  uint32_t periodUs = internalClockPeriodUs;

  // During hold window after losing external, keep last good external tempo if available
  if (holdUntilMs_ != 0 && (int32_t)(nowMs - holdUntilMs_) < 0) {
    if (lastGoodClockUs_ != 0) {
      periodUs = lastGoodClockUs_;
    }
  }

  if (periodUs == 0 || periodUs == 0xFFFFFFFFUL) return;

  // ---- TX: generate internal clocks (with burst limit) ----
  uint8_t sent = 0;
  while ((int32_t)(nowUs - nextInternalClockUs_) >= 0 && sent < cfg_.maxInternalCatchup) {
    port_.write(MIDI_CLOCK);

    // IMPORTANT: count internal clocks too so the sequencer advances in standalone mode
    if (rxClockCount_ != 255) rxClockCount_++;
     nextInternalClockUs_ = nowUs + periodUs;   // schedule next from now (NO catch-up)

    //nextInternalClockUs_ += periodUs;
    sent++;
  }
}
