//////////////////////////////////////////////////////////////////////////////////////////////////
// Rhythm Squid 
// 
// Code controlling a mechanical drum computer using an Arduino Mega ADK with 
// USB Host. An 8-channel switch board is connected through RS485, the user input
// is given through an AKAI APC mini (8x8 USB-midi switch board) and a synchronisation 
// option is added through hardware (TRS) MIDI. 
// 
// Besides MegaADK and the RS485 8-channel board, a DFrobot RS485 shield is used, as well
// as a custom TRS midi-in-out board. By default the master fader on the APC controls timing
// which is also sent as MIDI clock to the MIDI out. The faders are sending the default
// pulse length per channel to the RS485 driver board. 
// As soon as a MIDI clock-in is received the controller will overrule the internal clock and 
// follow the received midi sync. THe panels have a soft-MIDI-thru signal, so any number
// of squids can be daisy-chained
//
// e13, January 2026
// 
// original Squid code has been broken down into separate library files
// using chatGPT 5.2
//////////////////////////////////////////////////////////////////////////////////////////////////
#include <Arduino.h>
#include <Usb.h>
#include <usbh_midi.h>
#include "Config.h"
#include "RS485Driver.h"
#include "DrumSequencer.h"
#include "APCminiInterface.h"

#if ENABLE_SYNC_IO
  #include "SyncIO.h"
#endif

#if ENABLE_USB_HITS
  #include "UsbHitInput.h"
#endif

// Keep this consistent with your original "feel" mapping (used only for period derivation)
static constexpr uint16_t LOOPDELAY_MS = 50;

// UI/LED refresh (doesn't affect sequencing timing)
static constexpr uint16_t LED_REFRESH_MS = 20;

USB Usb;
USBH_MIDI Midi(&Usb);

RS485Driver rs485(RS485_PORT, RS485_DIR_PIN);
DrumSequencer sequencer(rs485);
APCminiInterface apc(Usb, Midi);

#if ENABLE_USB_HITS
UsbHitInput usbHits(USB_HIT_PORT, rs485, USB_HIT_MIN_VALUE, USB_HIT_MAX_VALUE);
#endif

#if ENABLE_SYNC_IO
// Arduino Mega: RX1 is pin 19
static constexpr uint8_t RX1_PIN = 19;
SyncIO syncio(SYNC_PORT, RX1_PIN);

static bool startPending = false;
static bool sentStop = false;
static uint8_t lastTempo = 0;
#endif

// ---------- Rest timer ----------
// Timestamp of the last APC Mini interaction. Reset to 0 after a timeout fires
// so it doesn't trigger again until the next real interaction.
static uint32_t lastActivityMs = 0;

// ---------- APC callbacks ----------
static void onPad(uint8_t note) {
  lastActivityMs = millis();  // record activity
  if (note < 64) {
    sequencer.togglePad(note);
  } else if (sequencer.isBottomRow(note)) {
    sequencer.handleBottomRow(note);
  }
}

static void onCC(uint8_t cc, uint8_t value) {
  lastActivityMs = millis();  // record activity

  // Sliders CC48..55 -> channel velocities.
  // Store the raw fader value (0-127); the tempo-dependent ceiling is applied
  // in advanceStep_() at the moment each step fires, so a tempo change takes
  // effect immediately without needing to touch the sliders again.
  if (cc >= 48 && cc < 56) {
    sequencer.setSlider((uint8_t)(cc - 48), value);
    return;
  }

  // Master fader CC56 -> tempo, scaled to 0..TEMPO_FADER_MAX (standalone only)
  if (cc == 56) {
    uint8_t scaledValue = (uint8_t)((uint16_t)value * TEMPO_FADER_MAX / 127);

#if ENABLE_SYNC_IO
    if (syncio.externalLocked(millis())) {
      // ignore tempo fader when slaved to external clock
      return;
    }
    // Edge detection
    const uint8_t newTempo = scaledValue;

    // tempo -> 0 : request STOP once
    if (newTempo == 0 && lastTempo != 0) {
      sentStop = false;     // allow sending stop in loop
      startPending = false; // cancel any pending start
    }

    // tempo 0 -> >0 : request START at next pattern boundary
    if (newTempo != 0 && lastTempo == 0) {
      startPending = true;
      sentStop = false;     // we're running again
    }

    lastTempo = newTempo;
#endif

    sequencer.setTempo(scaledValue);
    return;
  }
}

void setup() {
  // RS485 / dimmerboard
  rs485.begin(RS485_BAUD);

  // Web UI hit input over USB
#if ENABLE_USB_HITS
  usbHits.begin(USB_HIT_BAUD);
#endif

  // Sequencer state
  sequencer.begin();
  
  pinMode(19, INPUT_PULLUP);  // this might be unneccesary for the MIDI input
  // Debug
  DBG_BEGIN();
  DBG_PRINTLN("Boot");

#if ENABLE_SYNC_IO
  SyncIO::Config scfg;
  scfg.baud = 31250;
  scfg.lockClocks = 12;         // slightly more robust than 6
  scfg.timeoutMs  = 500;        // drop quickly after unplug/reset - was 100
  scfg.holdAfterLossMs = 10;    // keep last tempo briefly - was 2000 ms
  scfg.minClockUs = 1000;       // reject faster than ~312 BPM - was 8000
  scfg.maxClockUs = 200000;     // reject slower than ~25 BPM - was 100000
  scfg.maxInternalCatchup = 1;
  scfg.generateInternal = true;
  scfg.forwardExternal  = true;
  syncio.begin(scfg);

  DBG_PRINTLN("SyncIO enabled");
#endif

  // USB host + APCmini
  if (!apc.begin()) {
    DBG_PRINTLN("USB init failed");
    while (1) {}
  }

  apc.setPadCallback(onPad);
  apc.setCCCallback(onCC);

  DBG_PRINTLN("Ready");
}

void loop() {
  // USB task servicing
  apc.task();

  const uint32_t nowMs = millis();
  const uint32_t nowUs = micros();

#if ENABLE_SYNC_IO
  // 1) Sync update early for lowest jitter.
  const uint32_t clockPeriodUs = sequencer.internalClockPeriodMicros(LOOPDELAY_MS);
  syncio.update(nowUs, nowMs, clockPeriodUs);

  // 2) Handle incoming transport AFTER update() (so flags are fresh).
  //    Only relevant when externally synced (or if your sender uses start/stop).
  if (syncio.consumeStart()) {
    sequencer.resetPosition();
  }

  if (syncio.consumeStop()) {
    sequencer.stop();              // optional behavior (freeze / gate)
  }

  // 3) Advance sequencer by MIDI clocks (external OR internally generated).
  uint8_t clocks = syncio.consumeRxClockCount();
  while (clocks--) {
    sequencer.tickFromMidiClock();
  }

  // 4) Optional: if we are MASTER (no external lock), send Start/Stop based on tempo fader.
  if (!syncio.externalLocked(nowMs)) {
    if (sequencer.tempo() == 0) {
      if (!sentStop) {
        syncio.sendStop();
        sentStop = true;
        startPending = false;  // cancel any pending start
      }
    } else {
      sentStop = false;
      // Send START on pattern boundary: step 0 and tick-in-step 0.
      if (startPending && sequencer.atPatternStart()) {
        syncio.sendStart();
        startPending = false;
      }
    }
  }

#else
  // No SyncIO: fall back to original internal stepping model
  static uint32_t nextStepMs = 0;
  if ((int32_t)(nowMs - nextStepMs) >= 0) {
    nextStepMs += LOOPDELAY_MS;
    sequencer.tickInternal();
  }
#endif

  // 5) Rest timer: silence all pads after INACTIVITY_TIMEOUT_MS of no input.
  //    The sequencer keeps running; only the pattern is cleared.
  if (lastActivityMs != 0 && (nowMs - lastActivityMs) >= INACTIVITY_TIMEOUT_MS) {
    sequencer.clearAllPads();
    lastActivityMs = 0; // prevent re-firing every loop
    DBG_PRINTLN("Inactivity timeout: pads cleared");
  }

  // 6) LED refresh at a fixed rate (independent from clock/timing).
  static uint32_t nextLedMs = 0;
  if ((int32_t)(nowMs - nextLedMs) >= 0) {
    nextLedMs += LED_REFRESH_MS;
    apc.flushLedsIfChanged(sequencer.leds());
  }

  // 7) Poll APC MIDI input every loop.
  if (apc.isRunning()) {
    apc.poll(); // if you later add budgeting: apc.poll(8);
  }

#if ENABLE_USB_HITS
  // 8) Web UI hits over USB.
  usbHits.poll();
#endif
}