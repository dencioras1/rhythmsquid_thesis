//////////////////////////////////////////////////////////////////////////////////////////////////
// Rhythm Squid 
// 
// Code controlling a mechanical drum computer using an Arduino Mega ADK.
// An 8-channel switch board is connected through RS485, the user input is
// given through a web UI over USB serial (see SerialControlInterface.h); both
// share Serial (see Config.h). A synchronisation option is added through
// hardware (TRS) MIDI.
// 
// Besides MegaADK and the RS485 8-channel board, a DFrobot RS485 shield is used, as well
// as a custom TRS midi-in-out board. By default the tempo fader in the web UI controls timing
// which is also sent as MIDI clock to the MIDI out. The channel faders set the
// pulse length per channel sent to the RS485 driver board. 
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
#include "Config.h"
#include "RS485Driver.h"
#include "DrumSequencer.h"
#include "SerialControlInterface.h"

#if ENABLE_SYNC_IO
  #include "SyncIO.h"
#endif

// Keep this consistent with your original "feel" mapping (used only for period derivation)
static constexpr uint16_t LOOPDELAY_MS = 50;

// UI feedback check interval (doesn't affect sequencing timing). Short,
// because each call only sends up to CONTROL_TX_MAX_QUEUED bytes.
static constexpr uint16_t LED_REFRESH_MS = 2;

RS485Driver rs485(RS485_PORT, RS485_DIR_PIN, RS485_HOLD_TRANSMIT);
DrumSequencer sequencer(rs485);
SerialControlInterface ctrl(CONTROL_PORT, CONTROL_TX_MAX_QUEUED);

// Raw (0-127) tempo fader value, kept so it can be reported back to the UI.
// The sequencer itself stores the scaled value.
static uint8_t tempoFader = DEFAULT_TEMPO_FADER;

#if ENABLE_SYNC_IO
// Arduino Mega: RX1 is pin 19
static constexpr uint8_t RX1_PIN = 19;
SyncIO syncio(SYNC_PORT, RX1_PIN);

static bool startPending = false;
static bool sentStop = false;
// Start equal to the default tempo, so the first fader move doesn't look
// like a 0 -> running transition (which would queue a MIDI Start).
static uint8_t lastTempo = (uint8_t)((uint16_t)DEFAULT_TEMPO_FADER * TEMPO_FADER_MAX / 127);
#endif

// ---------- Rest timer ----------
// Timestamp of the last web UI interaction. Reset to 0 after a timeout fires
// so it doesn't trigger again until the next real interaction.
static uint32_t lastActivityMs = 0;

// ---------- Web UI callbacks ----------
// Pads are set explicitly (velocity > 0 = on, 0 = off), so a repeated
// selection can't flip a pad back. The resulting LED change is sent back
// to the UI by ctrl.flush().
static void onPad(uint8_t note, uint8_t velocity) {
  lastActivityMs = millis();  // record activity
  if (note < 64) {
    sequencer.setPad(note, velocity > 0);
  } else if (sequencer.isBottomRow(note) && velocity > 0) {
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
    ctrl.reportCC(cc, value);  // confirm to the UI
    return;
  }

  // Master fader CC56 -> tempo, scaled to 0..TEMPO_FADER_MAX (standalone only)
  if (cc == 56) {
    uint8_t scaledValue = (uint8_t)((uint16_t)value * TEMPO_FADER_MAX / 127);

#if ENABLE_SYNC_IO
    if (syncio.externalLocked(millis())) {
      // ignore tempo fader when slaved to external clock; report the
      // unchanged value so the UI fader snaps back
      ctrl.reportCC(cc, tempoFader);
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

    tempoFader = value;
    sequencer.setTempo(scaledValue);
    ctrl.reportCC(cc, value);  // confirm to the UI
    return;
  }
}

void setup() {
  // RS485 / dimmerboard first: puts the MAX485 in transmit mode as early
  // as possible, which frees the shared RX line for the USB port.
  rs485.begin(RS485_BAUD);

  // Web UI control link (same UART, see Config.h)
  ctrl.begin(CONTROL_BAUD);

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

  // Report the startup fader values so the UI starts in sync.
  for (uint8_t ch = 0; ch < DrumSequencer::kChannels; ++ch) {
    ctrl.reportCC((uint8_t)(SerialControlInterface::kCCFirst + ch), sequencer.slider(ch));
  }
  ctrl.reportCC(SerialControlInterface::kCCTempo, tempoFader);

  ctrl.setPadCallback(onPad);
  ctrl.setCCCallback(onCC);

  DBG_PRINTLN("Ready");
}

void loop() {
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

  // 6) LED + fader feedback to the UI at a fixed rate (independent from
  //    clock/timing). Non-blocking: only writes what fits in the TX buffer.
  static uint32_t nextLedMs = 0;
  if ((int32_t)(nowMs - nextLedMs) >= 0) {
    nextLedMs += LED_REFRESH_MS;
    ctrl.flush(sequencer.leds());
  }

  // 7) Read web UI input every loop.
  ctrl.poll();
}