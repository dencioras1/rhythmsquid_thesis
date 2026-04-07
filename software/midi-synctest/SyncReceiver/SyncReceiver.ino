// UNO MIDI CLOCK RECEIVER (TTL serial)
// RX pin 0 @ 31250 baud
// Blinks onboard LED (pin 13) in sync with MIDI clock 0xF8

static const uint32_t MIDI_BAUD = 31250;
static const uint8_t LED_PIN = 13;

// Blink period in MIDI clocks:
// 24 = quarter note
// 12 = eighth note
// 6  = sixteenth note
static const uint8_t BLINK_CLOCKS = 1;

uint8_t clockCount = 0;
bool ledState = false;

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  Serial.begin(MIDI_BAUD);
}

void loop() {
  while (Serial.available() > 0) {
    uint8_t b = (uint8_t)Serial.read();

    if (b == 0xF8) { // MIDI clock tick
      clockCount++;
      if (clockCount >= BLINK_CLOCKS) {
        clockCount = 0;
        ledState = !ledState;
        digitalWrite(LED_PIN, ledState ? HIGH : LOW);
      }
    }
    else if (b == 0xFA) { // START
      // Optional: reset phase on start
      clockCount = 0;
      ledState = true;
      digitalWrite(LED_PIN, HIGH);
    }
    else if (b == 0xFC) { // STOP
      ledState = false;
      digitalWrite(LED_PIN, LOW);
    }
  }
}
