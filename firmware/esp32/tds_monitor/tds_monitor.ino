#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <math.h>

namespace Config {
constexpr uint8_t PIN_TDS = 32;
constexpr uint8_t PIN_ONEWIRE = 4;
constexpr uint8_t TDS_SAMPLE_COUNT = 16;
constexpr uint8_t SAMPLE_DELAY_MS = 2;
constexpr uint32_t SAMPLE_INTERVAL_MS = 2000;
constexpr float TDS_FACTOR = 0.7882f;
constexpr float ADC_REFERENCE_VOLTAGE = 3.3f;
constexpr float ADC_MAX_COUNT = 4095.0f;
}

OneWire oneWire(Config::PIN_ONEWIRE);
DallasTemperature temperatureBus(&oneWire);
uint32_t lastSample = 0;

uint16_t readAverageTdsRaw() {
  uint32_t sum = 0;
  for (uint8_t i = 0; i < Config::TDS_SAMPLE_COUNT; ++i) {
    sum += analogRead(Config::PIN_TDS);
    delay(Config::SAMPLE_DELAY_MS);
  }
  return static_cast<uint16_t>(sum / Config::TDS_SAMPLE_COUNT);
}

float calculateTds(float voltage, float temperatureC) {
  if (!isfinite(voltage) || !isfinite(temperatureC)) return NAN;

  if (voltage < 0.0f) voltage = 0.0f;
  if (voltage > Config::ADC_REFERENCE_VOLTAGE) {
    voltage = Config::ADC_REFERENCE_VOLTAGE;
  }

  const float temperatureCoefficient =
      1.0f + 0.02f * (temperatureC - 25.0f);
  if (temperatureCoefficient <= 0.0f) return NAN;

  const float conductivity =
      133.42f * voltage * voltage * voltage -
      255.86f * voltage * voltage +
      857.39f * voltage;
  const float tds = conductivity / temperatureCoefficient * Config::TDS_FACTOR;
  return tds > 0.0f ? tds : 0.0f;
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetPinAttenuation(Config::PIN_TDS, ADC_11db);
  pinMode(Config::PIN_TDS, INPUT);
  temperatureBus.begin();

  Serial.println();
  Serial.println("=== ESP32 TDS Monitor ===");
  Serial.println("Serial Monitor only; no Wi-Fi, database, LCD, or relay control.");
  Serial.printf("TDS signal: GPIO %u | DS18B20 data: GPIO %u\n",
                static_cast<unsigned int>(Config::PIN_TDS),
                static_cast<unsigned int>(Config::PIN_ONEWIRE));
  Serial.printf("Samples: %u | TDS_FACTOR: %.4f | Interval: %lu ms\n",
                static_cast<unsigned int>(Config::TDS_SAMPLE_COUNT),
                Config::TDS_FACTOR,
                static_cast<unsigned long>(Config::SAMPLE_INTERVAL_MS));
  Serial.println("Pastikan tegangan sinyal TDS tidak melebihi 3.3 V.");
}

void loop() {
  if (millis() - lastSample < Config::SAMPLE_INTERVAL_MS) return;
  lastSample = millis();

  const uint16_t raw = readAverageTdsRaw();
  const float voltage =
      raw * (Config::ADC_REFERENCE_VOLTAGE / Config::ADC_MAX_COUNT);

  temperatureBus.requestTemperatures();
  const float temperatureC = temperatureBus.getTempCByIndex(0);
  const bool temperatureValid =
      temperatureC != DEVICE_DISCONNECTED_C && isfinite(temperatureC);

  Serial.printf("ADC=%u | V=%.3f V",
                static_cast<unsigned int>(raw), voltage);
  if (temperatureValid) {
    const float tds = calculateTds(voltage, temperatureC);
    Serial.printf(" | Suhu=%.2f C | TDS=%.1f ppm | TDS_FACTOR=%.4f\n",
                  temperatureC, tds, Config::TDS_FACTOR);
  } else {
    Serial.println(" | Suhu DS18B20 tidak terbaca; TDS tidak dapat dikompensasi.");
  }

  if (raw >= 4090) {
    Serial.println("Peringatan: ADC mendekati batas; cek tegangan output SIG.");
  }
}
