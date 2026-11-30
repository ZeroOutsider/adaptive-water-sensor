#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <math.h>

// Serial Monitor only: no Wi-Fi, Firebase, or cloud credentials are used.
namespace Config {
// Example pins. Confirm the actual board and wiring before use.
constexpr uint8_t PIN_PH = 34;
constexpr uint8_t PIN_TURBIDITY = 35;
constexpr uint8_t PIN_TDS = 32;
constexpr uint8_t PIN_ONEWIRE = 4;
constexpr uint8_t RELAY_STORAGE = 25; // IN1 / K1
constexpr uint8_t RELAY_DRAIN = 26;   // IN2 / K2

// Provisional: verify the exact relay board without valve loads.
constexpr bool RELAY_ACTIVE_LOW = true;
constexpr uint32_t SAMPLE_INTERVAL_MS = 2000;
constexpr uint32_t SWITCH_DEADTIME_MS = 1000; // determine by hardware testing
constexpr uint8_t TURBIDITY_SAMPLE_COUNT = 32;
constexpr uint16_t CLEAR_WATER_TURBIDITY_BASELINE_RAW = 1092;

// PH-4502C nominal estimate: pH = 21.34 - 5.70 * sensor output voltage.
// Adjust the scale if a voltage divider is used between AO and the ESP32.
constexpr float PH_SLOPE = -5.70f, PH_OFFSET = 21.34f;
constexpr float PH_VOLTAGE_SCALE = 1.0f;
constexpr float TURBIDITY_SLOPE = NAN, TURBIDITY_OFFSET = NAN;
constexpr float TDS_SLOPE = NAN, TDS_OFFSET = NAN;

// Set evidence-based operating limits after calibration.
constexpr float PH_MIN = NAN, PH_MAX = NAN;
constexpr float TURBIDITY_MIN = NAN, TURBIDITY_MAX = NAN;
constexpr float TDS_MIN = NAN, TDS_MAX = NAN;
constexpr float TEMP_MIN = NAN, TEMP_MAX = NAN;
}

OneWire oneWire(Config::PIN_ONEWIRE);
DallasTemperature temperatureBus(&oneWire);

struct Readings {
  float ph, turbidity, tds, temperature;
  uint16_t turbidityRaw;
  int turbidityDelta;
  float turbidityChangePercent;
  float phVoltage, turbidityVoltage, tdsVoltage;
};
enum class Decision { STORE, DELAY, REJECT };
Decision currentDecision = Decision::DELAY;
bool storageOpen = false;
bool drainOpen = false;
uint32_t lastSample = 0;

void setRelay(uint8_t pin, bool energized) {
  const uint8_t activeLevel = Config::RELAY_ACTIVE_LOW ? LOW : HIGH;
  const uint8_t inactiveLevel = Config::RELAY_ACTIVE_LOW ? HIGH : LOW;
  digitalWrite(pin, energized ? activeLevel : inactiveLevel);
}

void closeBothValves() {
  setRelay(Config::RELAY_STORAGE, false);
  setRelay(Config::RELAY_DRAIN, false);
  storageOpen = false;
  drainOpen = false;
}

void applyDecision(Decision next) {
  if (next == Decision::DELAY) {
    closeBothValves();
  } else {
    // Break-before-make: de-energize both channels before opening one.
    closeBothValves();
    if ((currentDecision == Decision::STORE && next == Decision::REJECT) ||
        (currentDecision == Decision::REJECT && next == Decision::STORE)) {
      delay(Config::SWITCH_DEADTIME_MS);
    }
    if (next == Decision::STORE) {
      setRelay(Config::RELAY_STORAGE, true);
      storageOpen = true;
    } else {
      setRelay(Config::RELAY_DRAIN, true);
      drainOpen = true;
    }
  }
  currentDecision = next;
}

uint16_t readAverageRaw(uint8_t pin, uint8_t sampleCount) {
  uint32_t sum = 0;
  for (uint8_t i = 0; i < sampleCount; ++i) {
    sum += analogRead(pin);
    delay(2);
  }
  return static_cast<uint16_t>(sum / sampleCount);
}

float rawToVoltage(uint16_t raw) {
  return raw * (3.3f / 4095.0f);
}

float readVoltage(uint8_t pin) {
  return rawToVoltage(readAverageRaw(pin, 16));
}

float calibrate(float voltage, float slope, float offset) {
  if (!isfinite(slope) || !isfinite(offset)) return NAN;
  return voltage * slope + offset;
}

Readings readSensors() {
  const float phV = readVoltage(Config::PIN_PH);
  const uint16_t turbidityRaw =
      readAverageRaw(Config::PIN_TURBIDITY, Config::TURBIDITY_SAMPLE_COUNT);
  const float turbidityV = rawToVoltage(turbidityRaw);
  const float tdsV = readVoltage(Config::PIN_TDS);
  const int turbidityDelta =
      static_cast<int>(turbidityRaw) -
      static_cast<int>(Config::CLEAR_WATER_TURBIDITY_BASELINE_RAW);
  const float turbidityChangePercent =
      100.0f * turbidityDelta / Config::CLEAR_WATER_TURBIDITY_BASELINE_RAW;

  temperatureBus.requestTemperatures();
  const float tempC = temperatureBus.getTempCByIndex(0);

  return {
    calibrate(phV * Config::PH_VOLTAGE_SCALE, Config::PH_SLOPE, Config::PH_OFFSET),
    calibrate(turbidityV, Config::TURBIDITY_SLOPE, Config::TURBIDITY_OFFSET),
    calibrate(tdsV, Config::TDS_SLOPE, Config::TDS_OFFSET),
    (tempC == DEVICE_DISCONNECTED_C || !isfinite(tempC)) ? NAN : tempC,
    turbidityRaw, turbidityDelta, turbidityChangePercent,
    phV, turbidityV, tdsV
  };
}

bool validRange(float low, float high) {
  return isfinite(low) && isfinite(high) && low <= high;
}
bool within(float value, float low, float high) {
  return validRange(low, high) && value >= low && value <= high;
}

Decision evaluate(const Readings &r, const char **reason) {
  if (!isfinite(r.ph) || !isfinite(r.turbidity) || !isfinite(r.tds) ||
      !isfinite(r.temperature)) {
    *reason = "Calibration missing or sensor reading invalid";
    return Decision::DELAY;
  }
  if (!validRange(Config::PH_MIN, Config::PH_MAX) ||
      !validRange(Config::TURBIDITY_MIN, Config::TURBIDITY_MAX) ||
      !validRange(Config::TDS_MIN, Config::TDS_MAX) ||
      !validRange(Config::TEMP_MIN, Config::TEMP_MAX)) {
    *reason = "Decision limits not configured";
    return Decision::DELAY;
  }
  if (!within(r.ph, Config::PH_MIN, Config::PH_MAX) ||
      !within(r.turbidity, Config::TURBIDITY_MIN, Config::TURBIDITY_MAX) ||
      !within(r.tds, Config::TDS_MIN, Config::TDS_MAX) ||
      !within(r.temperature, Config::TEMP_MIN, Config::TEMP_MAX)) {
    *reason = "Reading outside configured limits";
    return Decision::REJECT;
  }
  *reason = "All readings are within configured limits";
  return Decision::STORE;
}

const char *decisionName(Decision d) {
  switch (d) {
    case Decision::STORE: return "STORE";
    case Decision::REJECT: return "REJECT";
    default: return "DELAY";
  }
}

void printValueOrStatus(float value, uint8_t decimals) {
  if (isfinite(value)) {
    Serial.printf("%.*f", decimals, value);
  } else {
    Serial.print("belum dikalibrasi");
  }
}

void setup() {
  // Start with relay channels de-energized.
  const uint8_t inactiveLevel = Config::RELAY_ACTIVE_LOW ? HIGH : LOW;
  digitalWrite(Config::RELAY_STORAGE, inactiveLevel);
  digitalWrite(Config::RELAY_DRAIN, inactiveLevel);
  pinMode(Config::RELAY_STORAGE, OUTPUT);
  pinMode(Config::RELAY_DRAIN, OUTPUT);
  closeBothValves();

  Serial.begin(115200);
  analogReadResolution(12);
  temperatureBus.begin();

  Serial.println();
  Serial.println("=== Adaptive Water Sensor: Serial Monitor Mode ===");
  Serial.println("No Wi-Fi or Firebase connection is used.");
  Serial.println("Both valves start commanded CLOSED.");
  Serial.println("Verify relay polarity and GPIO voltage compatibility before connecting valve loads.");
  Serial.println("pH uses a nominal PH-4502C estimate; calibrate against buffer solutions.");
  Serial.printf("Clear-water turbidity baseline: ADC=%u\n",
                static_cast<unsigned int>(Config::CLEAR_WATER_TURBIDITY_BASELINE_RAW));
}

void loop() {
  if (millis() - lastSample < Config::SAMPLE_INTERVAL_MS) return;
  lastSample = millis();

  const Readings r = readSensors();
  const char *reason = "";
  applyDecision(evaluate(r, &reason));

  Serial.println();
  Serial.print("pH (estimasi): ");
  printValueOrStatus(r.ph, 2);
  Serial.println();

  Serial.print("Turbidity  : ");
  printValueOrStatus(r.turbidity, 2);
  Serial.printf(" | ADC=%u (%.3f V) | baseline=%u | delta=%+d counts | change=%+.1f%%\n",
                static_cast<unsigned int>(r.turbidityRaw), r.turbidityVoltage,
                static_cast<unsigned int>(Config::CLEAR_WATER_TURBIDITY_BASELINE_RAW),
                r.turbidityDelta, r.turbidityChangePercent);

  Serial.print("TDS        : ");
  printValueOrStatus(r.tds, 1);
  Serial.printf(" | ADC %.3f V\n", r.tdsVoltage);

  Serial.print("Suhu       : ");
  printValueOrStatus(r.temperature, 2);
  Serial.println(" C");

  Serial.printf("Keputusan  : %s (%s)\n", decisionName(currentDecision), reason);
  Serial.printf("Valve      : storage %s | drain %s\n",
                storageOpen ? "BUKA" : "TUTUP", drainOpen ? "BUKA" : "TUTUP");
}
