#include "UsbHitInput.h"

UsbHitInput::UsbHitInput(HardwareSerial& port, RS485Driver& rs485,
                         uint8_t minValue, uint8_t maxValue)
: port_(port),
  rs485_(rs485),
  minValue_(minValue),
  maxValue_(maxValue),
  rxStatus_(0),
  rxData_{0, 0},
  rxCount_(0) {}

void UsbHitInput::begin(uint32_t baud) {
  port_.begin(baud);
  rxStatus_ = 0;
  rxCount_ = 0;
}

void UsbHitInput::poll(uint8_t maxBytes) {
  while (maxBytes-- > 0 && port_.available() > 0) {
    const uint8_t b = (uint8_t)port_.read();

    if (b >= 0x80) {          // status byte: start a new message
      rxStatus_ = b;
      rxCount_ = 0;
      continue;
    }
    if (rxStatus_ == 0) {     // data byte without a status byte: skip
      continue;
    }

    rxData_[rxCount_++] = b;
    if (rxCount_ == 2) {
      handleMessage_(rxStatus_, rxData_[0], rxData_[1]);
      rxStatus_ = 0;          // no running status: each message needs its own
      rxCount_ = 0;
    }
  }
}

void UsbHitInput::handleMessage_(uint8_t status, uint8_t d1, uint8_t d2) {
  if (status != kStatusNoteOn) return;
  if (d1 < kFirstHitNote || d1 >= kFirstHitNote + kTappers) return;
  if (d2 == 0) return;

  const uint8_t tapper = (uint8_t)(d1 - kFirstHitNote);
  uint8_t value = d2;
  if (value < minValue_) value = minValue_;
  if (value > maxValue_) value = maxValue_;

  rs485_.dimmerBoardWrite(0, (uint8_t)(7 - tapper), value);
}
