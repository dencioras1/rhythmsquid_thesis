#include "RS485Driver.h"

RS485Driver::RS485Driver(HardwareSerial& port, uint8_t dirPin, bool holdTransmit)
: serial_(port), dirPin_(dirPin), holdTransmit_(holdTransmit) {}

void RS485Driver::begin(uint32_t baud) {
  serial_.begin(baud);
  // Set the level before switching to output, so the pin never drives LOW
  // in hold mode (a LOW would briefly let the MAX485 drive the RX line).
  digitalWrite(dirPin_, holdTransmit_ ? HIGH : LOW);
  pinMode(dirPin_, OUTPUT);
}

void RS485Driver::dimmerBoardWrite(uint8_t board, uint8_t channel, uint8_t value) {
  const uint8_t checksum = (uint8_t)~(board + 0x04 + 0x03 + channel + value);
  const uint8_t buf[8] = { 0xFF, 0xFF, board, 0x04, 0x03, channel, value, checksum };

  if (holdTransmit_) {
    // Transceiver is always transmitting: just queue the bytes. No flush(),
    // so the sequencer doesn't stall until the packet is on the wire.
    serial_.write(buf, sizeof(buf));
    return;
  }

  digitalWrite(dirPin_, HIGH);
  serial_.write(buf, sizeof(buf));
  serial_.flush();              // wait until sent before releasing the bus
  digitalWrite(dirPin_, LOW);
}
