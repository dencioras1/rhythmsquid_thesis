#include "APCminiInterface.h"
#include <string.h>

APCminiInterface::APCminiInterface(USB& usb, USBH_MIDI& midi)
: usb_(usb), midi_(midi), onPad_(nullptr), onCC_(nullptr) {}

bool APCminiInterface::begin() {
  // Workaround for non UHS2.0 Shield (kept)
  pinMode(7, OUTPUT);
  digitalWrite(7, HIGH);

  if (usb_.Init() == -1) return false;
  delay(200);

  memset(lastLed_, 0xFF, sizeof(lastLed_)); // force first flush
  return true;
}

void APCminiInterface::task() { usb_.Task(); }
bool APCminiInterface::isRunning() const { return (usb_.getUsbTaskState() == USB_STATE_RUNNING); }

void APCminiInterface::setPadCallback(PadCallback cb) { onPad_ = cb; }
void APCminiInterface::setCCCallback(CC_Callback cb)  { onCC_  = cb; }

void APCminiInterface::poll(uint8_t maxMessages) {
  uint8_t outBuf[3];
  for (uint8_t i = 0; i < maxMessages; ++i) {
    const uint8_t size = midi_.RcvData(outBuf);
    if (size == 0) break;

    const uint8_t status = outBuf[0];
    const uint8_t d1     = outBuf[1];
    const uint8_t d2     = outBuf[2];

    if (status == 144) { if (onPad_) onPad_(d1); }
    else if (status == 176) { if (onCC_) onCC_(d1, d2); }
  }
}


void APCminiInterface::flushLedsIfChanged(const uint8_t* led64) {
  for (uint8_t n = 0; n < 64; ++n) {
    const uint8_t v = led64[n];
    if (v != lastLed_[n]) {
      sendNoteOn_(n, v);
      lastLed_[n] = v;
    }
  }
}

void APCminiInterface::sendNoteOn_(uint8_t note, uint8_t vel) {
  sendBuf_[0] = 0x90;
  sendBuf_[1] = note;
  sendBuf_[2] = vel;
  midi_.SendData(sendBuf_, 0);
}
