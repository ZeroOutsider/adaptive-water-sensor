#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <math.h>

// Match the main firmware wiring.
constexpr uint8_t PIN_TDS = 32;
constexpr uint8_t PIN_ONEWIRE = 4;
constexpr uint8_t SAMPLE_COUNT = 32;
constexpr uint8_t SAMPLE_DELAY_MS = 2;
constexpr uint32_t SAMPLE_INTERVAL_MS = 1000;
constexpr float DEFAULT_TDS_FACTOR = 0.7882f;
constexpr float ADC_REFERENCE_VOLTAGE = 3.3f;
constexpr float ADC_MAX_COUNT = 4095.0f;

OneWire oneWire(PIN_ONEWIRE);
DallasTemperature temperatureBus(&oneWire);

float tdsFactor = DEFAULT_TDS_FACTOR;
uint32_t lastSample = 0;

uint16_t readAverageRaw() {
  uint32_t sum = 0;
  for (uint8_t i = 0; i < SAMPLE_COUNT; ++i) {
    sum += analogRead(PIN_TDS);
    delay(SAMPLE_DELAY_MS);
  }
  return static_cast<uint16_t>(sum / SAMPLE_COUNT);
}

float rawToVoltage(uint16_t raw) {
  return raw * (ADC_REFERENCE_VOLTAGE / ADC_MAX_COUNT);
}

float readWaterTemperatureC() {
  temperatureBus.requestTemperatures();
  const float tempC = temperatureBus.getTempCByIndex(0);
  if (tempC == DEVICE_DISCONNECTED_C || !isfinite(tempC)) return NAN;
  return tempC;
}

float calculateTds(float voltage, float tempC, float factor) {
  if (!isfinite(voltage) || !isfinite(tempC) ||
      !isfinite(factor) || factor <= 0.0f) {
    return NAN;
  }
  if (voltage < 0.0f) voltage = 0.0f;
  if (voltage > ADC_REFERENCE_VOLTAGE) voltage = ADC_REFERENCE_VOLTAGE;

  const float temperatureCoefficient = 1.0f + 0.02f * (tempC - 25.0f);
  if (temperatureCoefficient <= 0.0f) return NAN;

  const float conductivity =
      133.42f * voltage * voltage * voltage -
      255.86f * voltage * voltage +
      857.39f * voltage;
  return max(0.0f, conductivity / temperatureCoefficient * factor);
}

void printHelp() {
  Serial.println("Commands (send with newline):");
  Serial.println("  c <ppm>  Calibrate in a known TDS standard, e.g. c 707");
  Serial.printf("  r        Reset TDS_FACTOR to default (%.4f)\n",
                DEFAULT_TDS_FACTOR);
  Serial.println("Calibration and TDS use water temperature from DS18B20 on GPIO4.");
  Serial.println("Use Serial Monitor at 115200 baud.");
}

void processSerialCommand(float voltage, float tempC) {
  if (Serial.available() == 0) return;

  String command = Serial.readStringUntil('\n');
  command.trim();
  if (command.length() == 0) return;

  if (command.equalsIgnoreCase("r")) {
    tdsFactor = DEFAULT_TDS_FACTOR;
    Serial.printf("TDS_FACTOR reset to default %.4f.\n", tdsFactor);
  } else if (command.equalsIgnoreCase("h") ||
             command.equalsIgnoreCase("help")) {
    printHelp();
  } else if (command.length() > 2 &&
             (command.startsWith("c ") || command.startsWith("C "))) {
    const char *ppmText = command.c_str() + 2;
    char *parseEnd = nullptr;
    const float standardPpm = strtof(ppmText, &parseEnd);
    const float uncalibratedTds = calculateTds(voltage, tempC, 1.0f);

    if (parseEnd == ppmText || *parseEnd != '\0' ||
        !isfinite(standardPpm) || standardPpm <= 0.0f ||
        !isfinite(tempC) || !isfinite(uncalibratedTds) ||
        uncalibratedTds <= 0.0f) {
      Serial.println("Calibration failed: check the ppm value, probe, and DS18B20.");
      return;
    }

    tdsFactor = standardPpm / uncalibratedTds;
    Serial.printf("Calibration complete at %.2f C: TDS_FACTOR=%.4f\n",
                  tempC, tdsFactor);
    Serial.println("This reading is temperature-compensated to 25 C.");
    Serial.println("Copy this factor into the main sketch and TDS monitor to save it.");
  } else {
    Serial.println("Unknown command. Type h for help.");
  }
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_TDS, ADC_11db);
  pinMode(PIN_TDS, INPUT);
  temperatureBus.begin();
  delay(300);

  Serial.println();
  Serial.println("=== ESP32 TDS Calibration with DS18B20 ===");
  Serial.println("TDS signal: GPIO32 | DS18B20 data: GPIO4");
  Serial.println("Keep the TDS probe and reference solution at a stable temperature.");
  Serial.println("TDS will be temperature-compensated to 25 C using the DS18B20.");
  Serial.printf("TDS_FACTOR initial value: %.4f\n", tdsFactor);
  printHelp();
}

void loop() {
  if (millis() - lastSample < SAMPLE_INTERVAL_MS) return;
  lastSample = millis();

  const uint16_t raw = readAverageRaw();
  const float voltage = rawToVoltage(raw);
  const float tempC = readWaterTemperatureC();

  processSerialCommand(voltage, tempC);

  if (!isfinite(tempC)) {
    Serial.printf("ADC=%u | V=%.3f V | DS18B20 unavailable; TDS/calibration skipped.\n",
                  raw, voltage);
    return;
  }

  const float tds = calculateTds(voltage, tempC, tdsFactor);
  Serial.printf("ADC=%u | V=%.3f V | Suhu=%.2f C | TDS=%.1f ppm | TDS_FACTOR=%.4f\n",
                raw, voltage, tempC, tds, tdsFactor);

  if (raw >= 4090) {
    Serial.println("Warning: ADC near its limit; check the TDS signal voltage.");
  }
}

