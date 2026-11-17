#pragma once
#include <Arduino.h>

// Two-way control link between the sequencer and the web UI (via its Node
// server) over USB serial. Replaces the AKAI APC Mini.
//
// Every message is 3 bytes, MIDI-shaped: one status byte (>= 0x80) followed
// by two data bytes (< 0x80). A receiver that loses a byte resyncs on the
// next status byte.
//
// Host -> sequencer
//   0x90 note 0x7F   note 0-63 : pad ON   (note % 8 = channel, note / 8 = step)
//   0x90 note 0x00   note 0-63 : pad OFF
//   0x90 note 0x7F   note 64-71: one-shot test hit for column (note - 64)
//   0xB0 48-55 value           : strike force for column (cc - 48), raw 0-127
//   0xB0 56    value           : tempo, raw 0-127 (0 = stop)
//   0xB0 0x7F  0x00            : state request -> sequencer resends everything
//   Data bytes must be 0-127; a byte >= 0x80 is always read as a new status.
//
// Sequencer -> host
//   0x90 note colour  note 0-63: pad LED (0 off, 3 hit, 1 playhead+hit,
//                                5 playhead without hit)
//   0xB0 48-56 value           : current fader values (raw 0-127)
//   After every boot the sequencer sends its full state unasked.
//
// Shared line (see Config.h): the host ALSO receives the RS485 dimmer
// packets, interleaved between (never inside) the messages above:
//   0xFF 0xFF id len  followed by len bytes   (currently len = 4)
// The host must skip these. 0xFF never occurs in a control message.
//
// Output is non-blocking and capped: at most maxQueued bytes of control
// output wait in the TX buffer, so dimmer packets are never held up for
// long and a full state dump never stalls the clock.
class SerialControlInterface {
public:
  static constexpr uint8_t kStatusNoteOn = 0x90;
  static constexpr uint8_t kStatusCC     = 0xB0;
  static constexpr uint8_t kCCFirst      = 48;  // channel 0 strike force
  static constexpr uint8_t kCCTempo      = 56;
  static constexpr uint8_t kCCCount      = 9;   // 48..56
  static constexpr uint8_t kCCStateRequest = 0x7F;

  using PadCallback = void (*)(uint8_t note, uint8_t velocity);
  using CC_Callback = void (*)(uint8_t cc, uint8_t value);

  // maxQueued: max control bytes waiting in the TX buffer (see Config.h).
  SerialControlInterface(HardwareSerial& port, uint8_t maxQueued);

  void begin(uint32_t baud);

  void setPadCallback(PadCallback cb);
  void setCCCallback(CC_Callback cb);

  // Read and dispatch incoming messages (bounded per call).
  void poll(uint8_t maxBytes = 32);

  // Record the current value of a fader (CC 48..56) and queue it for sending.
  void reportCC(uint8_t cc, uint8_t value);

  // Send queued fader values and changed LEDs, as far as the TX buffer allows.
  void flush(const uint8_t* led64);

  // Force a resend of all LEDs and fader values (state request).
  void invalidateAll();

private:
  void handleMessage_(uint8_t status, uint8_t d1, uint8_t d2);
  bool write3_(uint8_t a, uint8_t b, uint8_t c);

  HardwareSerial& port_;
  uint8_t maxQueued_;
  int txCapacity_;        // availableForWrite() of an empty TX buffer
  PadCallback onPad_;
  CC_Callback onCC_;

  // RX parser state
  uint8_t rxStatus_;   // 0 = waiting for a status byte
  uint8_t rxData_[2];
  uint8_t rxCount_;

  // TX state
  uint8_t lastLed_[64];   // last LED value sent; 0xFF = unknown / resend
  uint8_t ledCursor_;     // round-robin scan position
  uint8_t ccValue_[kCCCount];
  uint16_t ccDirty_;      // bit i set -> ccValue_[i] needs sending
};
