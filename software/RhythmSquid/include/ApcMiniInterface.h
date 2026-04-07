#pragma once
#include <Arduino.h>
#include <Usb.h>
#include <usbh_midi.h>

class APCminiInterface {
public:
  using PadCallback = void (*)(uint8_t note);
  using CC_Callback = void (*)(uint8_t cc, uint8_t value);

  APCminiInterface(USB& usb, USBH_MIDI& midi);

  bool begin();
  void task();
  bool isRunning() const;

  void setPadCallback(PadCallback cb);
  void setCCCallback(CC_Callback cb);

  void poll(uint8_t maxMessages = 8);   
  void flushLedsIfChanged(const uint8_t* led64);

private:
  void sendNoteOn_(uint8_t note, uint8_t vel);

  USB& usb_;
  USBH_MIDI& midi_;
  PadCallback onPad_;
  CC_Callback onCC_;

  uint8_t lastLed_[64];
  uint8_t sendBuf_[4];
};
