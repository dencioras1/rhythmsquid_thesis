#include "RS485Driver.h"

RS485Driver::RS485Driver(HardwareSerial& port, uint8_t dirPin)
: serial_(port), dirPin_(dirPin) {}

void RS485Driver::begin(uint32_t baud) {
  serial_.begin(baud);
  pinMode(dirPin_, OUTPUT);
  digitalWrite(dirPin_, LOW);
}

void RS485Driver::dimmerBoardWrite(uint8_t board, uint8_t channel, uint8_t value) {
  const uint8_t checksum = (uint8_t)~(board + 0x04 + 0x03 + channel + value);
  const uint8_t buf[8] = { 0xFF, 0xFF, board, 0x04, 0x03, channel, value, checksum };

  digitalWrite(dirPin_, HIGH);
  serial_.write(buf, sizeof(buf));
  serial_.flush();              // matches your current behavior
  digitalWrite(dirPin_, LOW);
}
