// UNO MIDI CLOCK + START/STOP TRANSMITTER (TTL serial)
// TX pin 1 @ 31250 baud
// Pot on A0 mapped to tempoValue 0..127 (matches ADK CC56 semantics)
//
// ADK match:
// clockPeriodUs = 500000 / tempoValue   (tempoValue 1..127)
// bar = 8 steps * 12 clocks/step = 96 clocks
//
// Behavior:
// - tempoValue == 0: send STOP once, no clocks, LED off
// - tempoValue > 0 and previously 0: send START once, reset bar counter, start clocks
// - No catch-up: if loop stalls, it resyncs schedule to now (no burst)

static const uint32_t MIDI_BAUD = 31250;
static const uint8_t  POT_PIN  = A0;

static const uint8_t LED_PIN = 13;

static const uint8_t MIDI_CLOCK = 0xF8;
static const uint8_t MIDI_START = 0xFA;
static const uint8_t MIDI_STOP  = 0xFC;

static const uint8_t CLOCKS_PER_STEP = 12;
static const uint8_t STEPS_PER_BAR   = 8;
static const uint16_t CLOCKS_PER_BAR = (uint16_t)CLOCKS_PER_STEP * (uint16_t)STEPS_PER_BAR; // 96

static uint8_t  tempoValue = 0;
static uint8_t  lastTempoValue = 0;
static bool     running = false;

static uint32_t nextClockUs = 0;
static uint16_t barClockCount = 0;

// LED pulse duration (ms) at each bar boundary
static const uint16_t BAR_PULSE_MS = 30;
static uint32_t ledOffAtMs = 0;

static inline uint8_t readTempoValue() {
  int raw = analogRead(POT_PIN); // 0..1023

  // Map to 0..127 inclusive
  uint32_t v = (uint32_t)raw * 127UL / 1023UL;
  uint8_t t = (uint8_t)v;

  // Optional: small deadzone near zero to make "stop" easier
  if (t <= 1) t = 0;

  return t;
}

static inline uint32_t clockPeriodUsFromTempo(uint8_t t) {
  if (t == 0) return 0xFFFFFFFFUL;
  // Exact match to ADK mapping
  return 500000UL / (uint32_t)t;
}

static inline void ledPulseBar(uint32_t nowMs) {
  digitalWrite(LED_PIN, HIGH);
  ledOffAtMs = nowMs + BAR_PULSE_MS;
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  Serial.begin(MIDI_BAUD);

  running = false;
  nextClockUs = micros();
  barClockCount = 0;
}

void loop() {
  const uint32_t nowUs = micros();
  const uint32_t nowMs = millis();

  // Turn off LED after pulse
  if (ledOffAtMs != 0 && (int32_t)(nowMs - ledOffAtMs) >= 0) {
    digitalWrite(LED_PIN, LOW);
    ledOffAtMs = 0;
  }

  tempoValue = readTempoValue();

  // Transition to STOP
  if (tempoValue == 0 && lastTempoValue != 0) {
    Serial.write((uint8_t)MIDI_STOP);
    running = false;
    barClockCount = 0;
    digitalWrite(LED_PIN, LOW);
    ledOffAtMs = 0;
  }

  // Transition to START
  if (tempoValue != 0 && lastTempoValue == 0) {
    Serial.write((uint8_t)MIDI_START);
    running = true;
    barClockCount = 0;
    ledPulseBar(nowMs);      // indicate "bar 1" start immediately

    // resync scheduler to now (NO catch-up)
    nextClockUs = nowUs;
  }

  lastTempoValue = tempoValue;

  if (!running) return;

  const uint32_t periodUs = clockPeriodUsFromTempo(tempoValue);
  if (periodUs == 0xFFFFFFFFUL) return;

  // If we are late by more than one period, resync (prevents bursts)
  if ((int32_t)(nowUs - nextClockUs) >= (int32_t)periodUs) {
    nextClockUs = nowUs;
  }

  // Send one clock when due (NO catch-up)
  if ((int32_t)(nowUs - nextClockUs) >= 0) {
    Serial.write((uint8_t)MIDI_CLOCK);
    nextClockUs = nowUs + periodUs;

    // Count clocks for bar boundary LED pulse
    barClockCount++;
    if (barClockCount >= CLOCKS_PER_BAR) {
      barClockCount = 0;
      ledPulseBar(nowMs);
    }
  }
}
