#include "SerialControlInterface.h"
#include <string.h>

SerialControlInterface::SerialControlInterface(HardwareSerial& port, uint8_t maxQueued)
: port_(port),
  maxQueued_(maxQueued < 3 ? 3 : maxQueued),
  txCapacity_(0),
  onPad_(nullptr),
  onCC_(nullptr),
  rxStatus_(0),
  rxCount_(0),
  ledCursor_(0),
  ccDirty_(0) {
  memset(lastLed_, 0xFF, sizeof(lastLed_));
  memset(ccValue_, 0, sizeof(ccValue_));
}

void SerialControlInterface::begin(uint32_t baud) {
  port_.begin(baud);
  port_.flush();                            // make sure the TX buffer is empty
  txCapacity_ = port_.availableForWrite();  // = free space when empty
  invalidateAll();
}

void SerialControlInterface::setPadCallback(PadCallback cb) { onPad_ = cb; }
void SerialControlInterface::setCCCallback(CC_Callback cb)  { onCC_  = cb; }

void SerialControlInterface::poll(uint8_t maxBytes) {
  while (maxBytes-- && port_.available() > 0) {
    const uint8_t b = (uint8_t)port_.read();

    if (b >= 0xF8) continue;  // realtime bytes: ignore, don't break a message

    if (b & 0x80) {
      // Status byte: start a new message if it's one we understand.
      rxStatus_ = (b == kStatusNoteOn || b == kStatusCC) ? b : 0;
      rxCount_ = 0;
      continue;
    }

    if (rxStatus_ == 0) continue;  // data byte without a valid status: drop

    rxData_[rxCount_++] = b;
    if (rxCount_ == 2) {
      handleMessage_(rxStatus_, rxData_[0], rxData_[1]);
      rxStatus_ = 0;  // no running status: every message carries its status
      rxCount_ = 0;
    }
  }
}

void SerialControlInterface::handleMessage_(uint8_t status, uint8_t d1, uint8_t d2) {
  if (status == kStatusNoteOn) {
    if (onPad_) onPad_(d1, d2);
  } else if (status == kStatusCC) {
    if (d1 == kCCStateRequest) {
      invalidateAll();
    } else if (onCC_) {
      onCC_(d1, d2);
    }
  }
}

void SerialControlInterface::reportCC(uint8_t cc, uint8_t value) {
  if (cc < kCCFirst || cc >= kCCFirst + kCCCount) return;
  const uint8_t i = (uint8_t)(cc - kCCFirst);
  ccValue_[i] = value & 0x7F;
  ccDirty_ |= (uint16_t)(1u << i);
}

void SerialControlInterface::invalidateAll() {
  memset(lastLed_, 0xFF, sizeof(lastLed_));
  ccDirty_ = (uint16_t)((1u << kCCCount) - 1);
}

bool SerialControlInterface::write3_(uint8_t a, uint8_t b, uint8_t c) {
  // Bytes already waiting in the TX buffer (ours and dimmer packets).
  const int queued = txCapacity_ - port_.availableForWrite();
  if (queued + 3 > maxQueued_) return false;
  port_.write(a);
  port_.write(b);
  port_.write(c);
  return true;
}

void SerialControlInterface::flush(const uint8_t* led64) {
  // Fader values first (few, and they confirm user input).
  for (uint8_t i = 0; i < kCCCount && ccDirty_; ++i) {
    const uint16_t bit = (uint16_t)(1u << i);
    if (!(ccDirty_ & bit)) continue;
    if (!write3_(kStatusCC, (uint8_t)(kCCFirst + i), ccValue_[i])) return;
    ccDirty_ &= (uint16_t)~bit;
  }

  // Changed LEDs, round-robin so a full resend spreads over several calls.
  for (uint8_t n = 0; n < 64; ++n) {
    const uint8_t idx = ledCursor_;
    const uint8_t v = led64[idx] & 0x7F;
    if (v != lastLed_[idx]) {
      if (!write3_(kStatusNoteOn, idx, v)) return;  // resume here next call
      lastLed_[idx] = v;
    }
    ledCursor_ = (uint8_t)((ledCursor_ + 1) & 63);
  }
}
