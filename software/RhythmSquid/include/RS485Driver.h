#pragma once
#include <Arduino.h>

class RS485Driver {
public:
  // holdTransmit = true: the transceiver is put in transmit mode once and
  // left there. Needed when the UART is shared with the USB port (see
  // Config.h): in transmit mode the MAX485 releases the RX line.
  RS485Driver(HardwareSerial& port, uint8_t dirPin, bool holdTransmit);

  void begin(uint32_t baud);

  // FF FF ID LEN CMD CH VAL CHK
  void dimmerBoardWrite(uint8_t board, uint8_t channel, uint8_t value);

private:
  HardwareSerial& serial_;
  uint8_t dirPin_;
  bool holdTransmit_;
};
