#pragma once
#include <Arduino.h>

class RS485Driver {
public:
  RS485Driver(HardwareSerial& port, uint8_t dirPin);

  void begin(uint32_t baud);

  // FF FF ID LEN CMD CH VAL CHK
  void dimmerBoardWrite(uint8_t board, uint8_t channel, uint8_t value);

private:
  HardwareSerial& serial_;
  uint8_t dirPin_;
};
