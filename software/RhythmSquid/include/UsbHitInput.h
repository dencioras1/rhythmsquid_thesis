#pragma once
#include <Arduino.h>
#include "RS485Driver.h"

// One-way hit input from the web UI over the Arduino's USB port.
//
// The web page keeps time itself and sends one message per hit; the Arduino
// only forwards it to the driver board. The APC Mini and the built-in
// sequencer keep working unchanged (they are separate from this input).
//
// Every message is 3 bytes, MIDI-shaped: one status byte (>= 0x80) followed
// by two data bytes (< 0x80). A receiver that loses a byte resyncs on the
// next status byte. Bytes in hexadecimal:
//
//   90 40+t v   hit tapper t (0-7) with strike value v
//               v = 0     : ignored (no hit)
//               v = 1-127 : clamped to minValue..maxValue (see Config.h),
//                           then sent to the driver board as is
//
// Tapper t goes to driver board output 7 - t, the same mapping the
// sequencer and the APC bottom row use. Any other message is ignored.
class UsbHitInput {
public:
  static constexpr uint8_t kStatusNoteOn = 0x90;
  static constexpr uint8_t kFirstHitNote = 0x40;  // 64: tapper 0
  static constexpr uint8_t kTappers      = 8;

  UsbHitInput(HardwareSerial& port, RS485Driver& rs485,
              uint8_t minValue, uint8_t maxValue);

  void begin(uint32_t baud);

  // Read and handle incoming bytes (at most maxBytes per call, so a burst
  // can't stall the sequencer clock).
  void poll(uint8_t maxBytes = 32);

private:
  void handleMessage_(uint8_t status, uint8_t d1, uint8_t d2);

  HardwareSerial& port_;
  RS485Driver& rs485_;
  uint8_t minValue_;
  uint8_t maxValue_;

  uint8_t rxStatus_;   // 0 = waiting for a status byte
  uint8_t rxData_[2];
  uint8_t rxCount_;
};
