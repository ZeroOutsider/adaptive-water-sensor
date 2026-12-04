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
constexpr uint16_t TURBIDITY_LOW_SIGNAL_ADC_MAX = 100;
constexpr uint8_t PH_SAMPLE_COUNT = 100;
constexpr uint32_t PH_SAMPLE_INTERVAL_MS = 10;
constexpr float PH_SLOPE = -0.00462373f;
constexpr float PH_INTERCEPT = 16.66318f;

constexpr float TURBIDITY_DELAY_THRESHOLD_PERCENT = -10.0f;
constexpr float TDS_FACTOR = 0.8814f;

// pH and TDS are bounded; turbidity uses the local clear-water ADC baseline.
constexpr float PH_MIN = 6.5f, PH_MAX = 8.5f;
constexpr float TDS_MIN = 0.0f, TDS_MAX = 500.0f;
}

OneWire oneWire(Config::PIN_ONEWIRE);
DallasTemperature temperatureBus(&oneWire);

struct Readings {
  float ph, tds, temperature;
  float phAverageAdc;
  bool phAdcValid;
  bool phInDecisionRange;
  uint16_t phMinAdc, phMaxAdc;
  uint16_t turbidityRaw;
  int turbidityDelta;
  float turbidityChangePercent;
  float turbidityVoltage, tdsVoltage;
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

float calculatePH(float averageAdc) {
  return (Config::PH_SLOPE * averageAdc) + Config::PH_INTERCEPT;
}

void readPh(float &value, float &averageAdc, bool &adcValid,
            bool &inDecisionRange, uint16_t &minimumAdc,
            uint16_t &maximumAdc) {
  value = NAN;
  averageAdc = NAN;
  adcValid = false;
  inDecisionRange = false;
  minimumAdc = 0;
  maximumAdc = 0;
  uint32_t sum = 0;
  bool adcAtRail = false;
  for (uint8_t i = 0; i < Config::PH_SAMPLE_COUNT; ++i) {
    const int sample = analogRead(Config::PIN_PH);
    if (sample < 0 || sample > 4095) return;
    const uint16_t raw = static_cast<uint16_t>(sample);
    if (i == 0 || raw < minimumAdc) minimumAdc = raw;
    if (i == 0 || raw > maximumAdc) maximumAdc = raw;
    adcAtRail = adcAtRail || raw == 0 || raw == 4095;
    sum += raw;
    delay(Config::PH_SAMPLE_INTERVAL_MS);
  }

  averageAdc = sum / static_cast<float>(Config::PH_SAMPLE_COUNT);
  if (adcAtRail || averageAdc <= 0.0f || averageAdc >= 4095.0f) {
    return;
  }

  const float ph = calculatePH(averageAdc);
  if (isfinite(ph)) {
    value = ph;
    adcValid = true;
    inDecisionRange = ph >= Config::PH_MIN && ph <= Config::PH_MAX;
  }
}

float calculateTDS(float voltage, float tempC) {
  if (!isfinite(voltage) || !isfinite(tempC)) return NAN;
  if (voltage < 0.0f) voltage = 0.0f;
  if (voltage > 3.3f) voltage = 3.3f;

  const float temperatureCoefficient =
      1.0f + 0.02f * (tempC - 25.0f);
  if (temperatureCoefficient <= 0.0f) return NAN;

  const float conductivity =
      133.42f * voltage * voltage * voltage -
      255.86f * voltage * voltage +
      857.39f * voltage;
  const float tds = conductivity / temperatureCoefficient * Config::TDS_FACTOR;
  return tds > 0.0f ? tds : 0.0f;
}

Readings readSensors() {
  float phValue, phAverageAdc;
  bool phAdcValid, phInDecisionRange;
  uint16_t phMinAdc, phMaxAdc;
  readPh(phValue, phAverageAdc, phAdcValid, phInDecisionRange,
         phMinAdc, phMaxAdc);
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
  const float validTempC =
      (tempC == DEVICE_DISCONNECTED_C || !isfinite(tempC)) ? NAN : tempC;

  return {
    phValue,
    calculateTDS(tdsV, validTempC),
    validTempC,
    phAverageAdc, phAdcValid, phInDecisionRange, phMinAdc, phMaxAdc,
    turbidityRaw, turbidityDelta, turbidityChangePercent,
    turbidityV, tdsV
  };
}

bool validRange(float low, float high) {
  return isfinite(low) && isfinite(high) && low <= high;
}
bool within(float value, float low, float high) {
  return validRange(low, high) && value >= low && value <= high;
}

Decision evaluate(const Readings &r, const char **reason) {
  if (!isfinite(r.ph)) {
    *reason = "pH ADC reading unavailable";
    return Decision::DELAY;
  }
  if (!validRange(Config::PH_MIN, Config::PH_MAX)) {
    *reason = "pH decision limits not configured";
    return Decision::DELAY;
  }
  if (!r.phInDecisionRange) {
    *reason = "pH outside configured range (6.5-8.5)";
    return Decision::DELAY;
  }
  if (!isfinite(r.temperature)) {
    *reason = "DS18B20 reading invalid or sensor disconnected";
    return Decision::DELAY;
  }
  if (!isfinite(r.turbidityChangePercent)) {
    *reason = "Turbidity baseline comparison invalid";
    return Decision::DELAY;
  }
  if (r.turbidityChangePercent <
      Config::TURBIDITY_DELAY_THRESHOLD_PERCENT) {
    *reason = "Turbidity ADC is more than 10% below clear-water baseline";
    return Decision::DELAY;
  }
  if (!isfinite(r.tds)) {
    *reason = "TDS calculation invalid";
    return Decision::DELAY;
  }
  if (!validRange(Config::TDS_MIN, Config::TDS_MAX)) {
    *reason = "Decision limits not configured";
    return Decision::DELAY;
  }
  if (!within(r.tds, Config::TDS_MIN, Config::TDS_MAX)) {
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
  analogSetPinAttenuation(Config::PIN_PH, ADC_11db);
  temperatureBus.begin();

  Serial.println();
  Serial.println("=== Adaptive Water Sensor: Serial Monitor Mode ===");
  Serial.println("No Wi-Fi or Firebase connection is used.");
  Serial.println("Both valves start commanded CLOSED.");
  Serial.println("Verify relay polarity and GPIO voltage compatibility before connecting valve loads.");
  Serial.println("pH decision range: 6.5-8.5; outside this range both valves stay closed.");
  Serial.printf("TDS conversion uses calibrated factor %.4f and DS18B20 temperature compensation.\n",
                Config::TDS_FACTOR);
  Serial.printf("Turbidity DELAY threshold: below %.1f%% of clear-water ADC baseline.\n",
                Config::TURBIDITY_DELAY_THRESHOLD_PERCENT);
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
  const float phEstimatedVoltage = r.phAverageAdc * (3.3f / 4095.0f);
  if (r.phAdcValid) {
    Serial.printf("pH GPIO=%u | n=%u | ADC min=%u max=%u avg=%.2f | V_est=%.3f V | pH=%.3f | status=%s",
                  static_cast<unsigned int>(Config::PIN_PH),
                  static_cast<unsigned int>(Config::PH_SAMPLE_COUNT),
                  static_cast<unsigned int>(r.phMinAdc),
                  static_cast<unsigned int>(r.phMaxAdc), r.phAverageAdc,
                  phEstimatedVoltage, r.ph,
                  r.phInDecisionRange ? "ADC_OK_IN_DECISION_RANGE" : "ADC_OK_OUTSIDE_DECISION_RANGE");
  } else if (isfinite(r.phAverageAdc)) {
    Serial.printf("pH GPIO=%u | n=%u | ADC min=%u max=%u avg=%.2f | V_est=%.3f V | status=ADC_RAIL",
                  static_cast<unsigned int>(Config::PIN_PH),
                  static_cast<unsigned int>(Config::PH_SAMPLE_COUNT),
                  static_cast<unsigned int>(r.phMinAdc),
                  static_cast<unsigned int>(r.phMaxAdc), r.phAverageAdc,
                  phEstimatedVoltage);
  } else {
    Serial.printf("pH GPIO=%u | n=%u | status=ADC_READ_ERROR",
                  static_cast<unsigned int>(Config::PIN_PH),
                  static_cast<unsigned int>(Config::PH_SAMPLE_COUNT));
  }
  Serial.println();

  Serial.printf("Turbidity ADC relatif (bukan NTU): %+.1f%% | ADC=%u (%.3f V) | baseline=%u | delta=%+d counts",
                r.turbidityChangePercent,
                static_cast<unsigned int>(r.turbidityRaw), r.turbidityVoltage,
                static_cast<unsigned int>(Config::CLEAR_WATER_TURBIDITY_BASELINE_RAW),
                r.turbidityDelta);
  if (r.turbidityRaw <= Config::TURBIDITY_LOW_SIGNAL_ADC_MAX) {
    Serial.print(" | PERIKSA: sinyal ADC sangat rendah, cek AO/kabel/catu daya");
  }
  Serial.println();

  Serial.print("TDS        : ");
  if (isfinite(r.tds)) {
    Serial.printf("%.1f ppm", r.tds);
  } else if (!isfinite(r.temperature)) {
    Serial.print("tidak tersedia: suhu DS18B20 untuk kompensasi tidak terbaca");
  } else {
    Serial.print("tidak tersedia: periksa tegangan/output TDS");
  }
  Serial.printf(" | ADC %.3f V\n", r.tdsVoltage);

  if (isfinite(r.temperature)) {
    Serial.printf("Suhu       : %.2f C\n", r.temperature);
  } else {
    Serial.println("Suhu       : DS18B20 tidak terbaca");
  }

  Serial.printf("Keputusan  : %s (%s)\n", decisionName(currentDecision), reason);
  Serial.printf("Valve      : storage %s | drain %s\n",
                storageOpen ? "BUKA" : "TUTUP", drainOpen ? "BUKA" : "TUTUP");
}
