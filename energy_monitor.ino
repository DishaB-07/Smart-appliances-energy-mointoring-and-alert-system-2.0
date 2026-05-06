/*
  energy_monitor.ino
  Smart Appliance Energy Monitor
  Board: Arduino Uno/Mega
  5 x ACS712 current sensors on A0–A4
  Buzzer on D8, LED on D9
*/

// ── Pin Config ─────────────────────────────────────────────────────────────────
const int SENSOR_PINS[5] = {A0, A1, A2, A3, A4};
const int BUZZER_PIN = 8;
const int LED_PIN    = 9;

// ── ACS712 Config ──────────────────────────────────────────────────────────────
// Sensitivity (mV/A): 185 for 5A, 100 for 20A, 66 for 30A
const float SENSITIVITY[5] = {185.0, 185.0, 100.0, 100.0, 185.0};
const float VCC     = 5.0;    // Arduino supply (use 3.3 if on 3.3V board)
const float MIDPOINT= 2.5;    // Sensor output at 0A
const int   SAMPLES = 500;    // Samples per RMS measurement
const float VOLTAGE = 230.0;  // Mains voltage (India = 230V)

// Appliance names
const char* NAMES[5] = {"AC", "FRIDGE", "WASHER", "MICRO", "LIGHTS"};

// ── Buzzer state ───────────────────────────────────────────────────────────────
bool alertOn = false;
unsigned long lastBuzz = 0;

void setup() {
  Serial.begin(9600);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  analogReference(DEFAULT); // Use VCC as reference
}

// ── RMS current measurement ────────────────────────────────────────────────────
float measureRMS(int pin, float sensitivity_mVperA) {
  float sumSq = 0;
  for (int i = 0; i < SAMPLES; i++) {
    int raw = analogRead(pin);
    float voltage = (raw / 1023.0) * VCC;
    float current = (voltage - MIDPOINT) / (sensitivity_mVperA / 1000.0);
    sumSq += current * current;
    delayMicroseconds(200); // ~5kHz sample rate — covers 50Hz mains
  }
  return sqrt(sumSq / SAMPLES);
}

void loop() {
  float amps[5], watts[5], total_amps = 0, total_watts = 0;

  for (int i = 0; i < 5; i++) {
    amps[i]  = measureRMS(SENSOR_PINS[i], SENSITIVITY[i]);
    watts[i] = amps[i] * VOLTAGE;
    total_amps  += amps[i];
    total_watts += watts[i];
  }

  // Serial output: TOTAL:x.xx,AC:x.xx,FRIDGE:x.xx,...
  Serial.print("TOTAL:"); Serial.print(total_amps, 2);
  for (int i = 0; i < 5; i++) {
    Serial.print(",");
    Serial.print(NAMES[i]);
    Serial.print(":");
    Serial.print(amps[i], 2);
  }
  Serial.println();

  // Buzzer & LED: Flask can send threshold via Serial in future;
  // for now, hard-coded 2000W (~8.7A) threshold
  float threshold_a = 2000.0 / VOLTAGE;
  if (total_amps > threshold_a) {
    if (!alertOn) alertOn = true;
    // Beep every 2s
    if (millis() - lastBuzz > 2000) {
      tone(BUZZER_PIN, 1000, 200);
      lastBuzz = millis();
    }
    digitalWrite(LED_PIN, HIGH);
  } else {
    alertOn = false;
    noTone(BUZZER_PIN);
    digitalWrite(LED_PIN, LOW);
  }

  delay(200); // ~1 reading/sec total (500 samples × 200µs = ~100ms per sensor × 5 = ~500ms + 200ms = ~700ms)
}
