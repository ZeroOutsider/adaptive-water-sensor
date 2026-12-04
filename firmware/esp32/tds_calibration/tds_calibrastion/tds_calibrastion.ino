#include <Arduino.h>
#include <math.h>

// Analog TDS module: connect its signal output to this ESP32 ADC1 pin.
constexpr uint8_t PIN_TDS = 32;
constexpr uint8_t SAMPLE_COUNT = 32;
constexpr uint8_t SAMPLE_DELAY_MS = 2;
constexpr uint32_t SAMPLE_INTERVAL_MS = 1000;
constexpr float DEFAULT_TDS_FACTOR = 0.8814f;
constexpr float WATER_TEMP_C = 25.0f;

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
  return raw * (3.3f / 4095.0f);
}

float calculateTds(float voltage, float factor) {
  if (!isfinite(voltage) || !isfinite(factor) || factor <= 0.0f) return NAN;
  if (voltage < 0.0f) voltage = 0.0f;
  if (voltage > 3.3f) voltage = 3.3f;

  const float conductivity =
      133.42f * voltage * voltage * voltage -
      255.86f * voltage * voltage +
      857.39f * voltage;
  const float temperatureCoefficient =
      1.0f + 0.02f * (WATER_TEMP_C - 25.0f);
  return max(0.0f, conductivity / temperatureCoefficient * factor);
}

void printHelp() {
  Serial.println("Commands (send with newline):");
  Serial.println("  c <ppm>  Calibrate in a known TDS standard, e.g. c 707");
  Serial.printf("  r        Reset TDS_FACTOR to its default (%.4f)\n",
                DEFAULT_TDS_FACTOR);
  Serial.println("Use the Serial Monitor at 115200 baud.");
}

void processSerialCommand(float voltage) {
  if (Serial.available() == 0) return;

  String command = Serial.readStringUntil('\n');
  command.trim();
  if (command.length() == 0) return;

  if (command.equalsIgnoreCase("r")) {
    tdsFactor = DEFAULT_TDS_FACTOR;
    Serial.printf("TDS_FACTOR direset ke nilai default %.4f.\n",
                  DEFAULT_TDS_FACTOR);
  } else if (command.equalsIgnoreCase("h") ||
             command.equalsIgnoreCase("help")) {
    printHelp();
  } else if (command.length() > 2 &&
             (command.startsWith("c ") || command.startsWith("C "))) {
    const char *ppmText = command.c_str() + 2;
    char *parseEnd = nullptr;
    const float standardPpm = strtof(ppmText, &parseEnd);
    const float uncalibratedTds = calculateTds(voltage, 1.0f);
    if (parseEnd == ppmText || *parseEnd != '\0' ||
        !isfinite(standardPpm) || standardPpm <= 0.0f ||
        !isfinite(uncalibratedTds) || uncalibratedTds <= 0.0f) {
      Serial.println("Kalibrasi gagal: periksa nilai ppm dan pembacaan sensor.");
      return;
    }

    tdsFactor = standardPpm / uncalibratedTds;
    Serial.printf("Kalibrasi selesai: TDS_FACTOR=%.4f\n", tdsFactor);
    Serial.println("Faktor hanya berlaku untuk rumus pada sketch ini dan reset saat board restart.");
    Serial.println("Salin nilainya ke DEFAULT_TDS_FACTOR agar tersimpan permanen.");
  } else {
    Serial.println("Perintah tidak dikenal. Ketik h untuk bantuan.");
  }
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_TDS, ADC_11db);
  pinMode(PIN_TDS, INPUT);
  delay(300);

  Serial.println("=== Kalibrasi Modul TDS Analog ESP32 ===");
  Serial.println("Serial Monitor only; tidak menggunakan LCD atau ADS1115.");
  Serial.println("Kabel sinyal modul -> GPIO32; pastikan GND tersambung bersama.");
  Serial.println("Ikuti label/datasheet untuk VCC, GND, dan SIG; jangan mengandalkan warna kabel.");
  Serial.println("Tegangan SIG ke ESP32 harus maksimum 3.3 V.");
  Serial.println("Suhu dianggap 25 C. Celupkan probe ke larutan standar sebelum kalibrasi.");
  Serial.printf("TDS_FACTOR awal: %.2f\n", tdsFactor);
  printHelp();
}

void loop() {
  if (millis() - lastSample < SAMPLE_INTERVAL_MS) return;
  lastSample = millis();

  const uint16_t raw = readAverageRaw();
  const float voltage = rawToVoltage(raw);
  processSerialCommand(voltage);

  const float tds = calculateTds(voltage, tdsFactor);
  Serial.printf("ADC=%u | V=%.3f V | TDS=%.1f ppm | TDS_FACTOR=%.4f\n",
                raw, voltage, tds, tdsFactor);
  if (raw >= 4090) {
    Serial.println("Peringatan: ADC mendekati batas; cek tegangan output SIG.");
  }
}
