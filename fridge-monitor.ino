/*
  Light-Triggered Mini-Fridge Door Monitor
  Alexi Scott, November 2026
  https://alexi-scott.github.io

  A photocell taped inside the fridge watches the interior light, which only
  turns on when the door is open. An LM311 comparator turns that light level
  into a clean HIGH/LOW signal for the Arduino. The Arduino debounces the
  signal, logs every door event over serial with a timestamp and how long the
  door was open, and sounds an alarm if the door stays open too long.

  Wiring (Arduino Uno):
    D2  <- LM311 output (with 10 kOhm pull-up to 5 V). HIGH = light on = door open
    D8  -> 1 kOhm -> base of 2N3904 transistor, which switches the 8 Ohm speaker
    D7  -> 330 Ohm -> LED -> GND

  Serial monitor: 9600 baud.
*/

// ---- Pin assignments ----
const int SENSOR_PIN = 2;    // comparator output
const int SPEAKER_PIN = 8;   // drives the transistor for the speaker
const int LED_PIN = 7;       // alarm LED

// ---- Timing settings ----
// The sensor reading has to stay the same for this long before it counts as
// a real door change. This filters out flicker when the light level sits right
// at the comparator's threshold.
const unsigned long DEBOUNCE_MS = 1000;

// How long the door can stay open before the alarm goes off.
// 60 s for real use; change to 10000 (10 s) for testing and the demo video.
const unsigned long ALARM_AFTER_MS = 60000;

// ---- State ----
int stableState;               // last confirmed door state (HIGH = open, LOW = closed)
int lastReading;               // most recent raw reading, possibly still bouncing
unsigned long lastChange;      // time (ms) the raw reading last changed
unsigned long openedAt = 0;    // time (ms) the door was confirmed open
bool alarmOn = false;          // true while the alarm is sounding

void setup() {
  pinMode(SENSOR_PIN, INPUT);  // the comparator's pull-up sets the HIGH level
  pinMode(SPEAKER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  Serial.begin(9600);

  // Start from whatever the door is doing right now, so there is no false
  // event at power-up.
  lastReading = digitalRead(SENSOR_PIN);
  stableState = lastReading;
  lastChange = millis();
  if (stableState == HIGH) openedAt = millis();
  Serial.println(stableState == HIGH ? "0.0 s  OPEN" : "0.0 s  CLOSED");
}

void loop() {
  int reading = digitalRead(SENSOR_PIN);

  // Any change in the raw reading restarts the debounce timer.
  if (reading != lastReading) {
    lastReading = reading;
    lastChange = millis();
  }

  // Accept a new door state only after the reading has held steady for
  // DEBOUNCE_MS. Events are timestamped with lastChange (when the change
  // actually started), not when the debounce finished, so the logged times
  // and open durations stay accurate.
  if (reading != stableState && millis() - lastChange >= DEBOUNCE_MS) {
    stableState = reading;
    Serial.print(lastChange / 1000.0, 1);  // timestamp in seconds, 1 decimal

    if (stableState == HIGH) {
      // Door just opened: remember when, for the alarm and the duration log.
      openedAt = lastChange;
      Serial.println(" s  OPEN");
    } else {
      // Door just closed: log how long it was open and shut off the alarm.
      Serial.print(" s  CLOSED (open for ");
      Serial.print((lastChange - openedAt) / 1000.0, 1);
      Serial.println(" s)");
      alarmOn = false;
      noTone(SPEAKER_PIN);
      digitalWrite(LED_PIN, LOW);
    }
  }

  // Alarm: door has been open longer than ALARM_AFTER_MS.
  // (Unsigned subtraction keeps this correct even when millis() rolls over
  // after about 49 days.)
  if (stableState == HIGH && millis() - openedAt >= ALARM_AFTER_MS) {
    if (!alarmOn) {
      alarmOn = true;
      Serial.println("ALARM: fridge left open");  // log once, not every loop
    }

    // Beep and flash together: 300 ms on, 300 ms off, without using delay(),
    // so the loop keeps reading the sensor and the alarm stops the moment the
    // door closes.
    bool on = (millis() / 300) % 2 == 0;
    if (on) tone(SPEAKER_PIN, 1000);  // 1 kHz tone
    else noTone(SPEAKER_PIN);
    digitalWrite(LED_PIN, on ? HIGH : LOW);
  }
}
