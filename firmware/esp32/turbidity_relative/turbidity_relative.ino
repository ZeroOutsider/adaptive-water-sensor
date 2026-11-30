#include <Arduino.h>

// Relative turbidity comparison only. This sketch does not calculate NTU.
// Confirm the sensor AO voltage is safe for the ESP32 before connecting it.
constexpr uint8_t PIN_TURBIDITY = 35; // ESP32 ADC1 input
constexpr uint32_t SAMPLE_INTERVAL_MS = 1000;
constexpr uint8_t SAMPLE_COUNT = 32;

constexpr uint16_t CLEAR_WATER_BASELINE_RAW = 1092;

uint16_t baselineRaw = CLEAR_WATER_BASELINE_RAW;
bool hasBaseline = true;
uint32_t lastSample = 0;

uint16_t readAverageRaw() {
  uint32_t sum = 0;
  for (uint8_t i = 0; i < SAMPLE_COUNT; ++i) {
    sum += analogRead(PIN_TURBIDITY);
    delay(2);
  }
  return static_cast<uint16_t>(sum / SAMPLE_COUNT);
}

void printHelp() {
  Serial.println("Commands: b = set baseline using current sample; r = reset baseline");
  Serial.println("Compare raw ADC readings under identical sensor position and lighting.");
  Serial.println("Relative change is not NTU and does not indicate safe drinking water.");
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12); // ESP32 readings are nominally 0..4095
  pinMode(PIN_TURBIDITY, INPUT);
  delay(300);
  Serial.println("=== Relative Turbidity Comparator ===");
  Serial.println("No NTU calibration; no valves are controlled by this sketch.");
  Serial.printf("Using clear-water baseline: ADC=%u\n", baselineRaw);
  printHelp();
}

void loop() {
  while (Serial.available() > 0) {
    const char command = static_cast<char>(Serial.read());
    if (command == 'b' || command == 'B') {
      baselineRaw = readAverageRaw();
      hasBaseline = true;
      Serial.printf("Baseline saved: ADC=%u\n", baselineRaw);
    } else if (command == 'r' || command == 'R') {
      hasBaseline = false;
      Serial.println("Baseline reset. Send b while the reference sample is measured.");
    }
  }

  if (millis() - lastSample < SAMPLE_INTERVAL_MS) return;
  lastSample = millis();

  const uint16_t raw = readAverageRaw();
  if (!hasBaseline) {
    Serial.printf("ADC=%u | Baseline not set (send b in reference sample)\n", raw);
    return;
  }

  const int difference = static_cast<int>(raw) - static_cast<int>(baselineRaw);
  const float changePercent = baselineRaw == 0
      ? NAN
      : (100.0f * difference / static_cast<float>(baselineRaw));
  Serial.printf("ADC=%u | baseline=%u | delta=%+d counts | change=%+.1f%%\n",
                raw, baselineRaw, difference, changePercent);
}
