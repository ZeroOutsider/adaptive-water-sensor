#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <math.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "secrets.h"
#include "firebase_root_ca.h"

// Sensor decisions run locally; telemetry and valve commands sync with Firebase over HTTPS.
namespace Config {
// Example pins. Confirm the actual board and wiring before use.
constexpr uint8_t PIN_PH = 34;
constexpr uint8_t PIN_TURBIDITY = 35;
constexpr uint8_t PIN_TDS = 32;
constexpr uint8_t PIN_ONEWIRE = 4;
constexpr uint8_t RELAY_STORAGE = 26; // IN1 / K1
constexpr uint8_t RELAY_DRAIN = 27;   // IN2 / K2

// Provisional: verify the exact relay board without valve loads.
constexpr bool RELAY_ACTIVE_LOW = true;
constexpr uint32_t SAMPLE_INTERVAL_MS = 1000;
constexpr uint32_t HISTORY_INTERVAL_MS = 30000;
constexpr uint32_t WIFI_RETRY_INTERVAL_MS = 10000;
constexpr uint32_t SWITCH_DEADTIME_MS = 1000; // determine by hardware testing
constexpr uint8_t TURBIDITY_SAMPLE_COUNT = 32;
constexpr uint16_t TURBIDITY_BASELINE_RAW = 3847;
constexpr uint16_t TURBIDITY_LOW_SIGNAL_ADC_MAX = 100;
constexpr uint8_t PH_SAMPLE_COUNT = 100;
constexpr uint16_t PH_SAMPLE_INTERVAL_US = 500;
constexpr float PH_SLOPE = -0.00462373f;
constexpr float PH_INTERCEPT = 16.66318f;

constexpr float TURBIDITY_DELAY_THRESHOLD_PERCENT = -10.0f;
constexpr float TDS_FACTOR = 0.7882f;

// pH and TDS are bounded; turbidity uses a local relative ADC baseline.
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
uint32_t lastHistoryUpload = 0;
uint64_t lastCommandTimestamp = 0;
bool commandBaselineLoaded = false;
bool manualOverride = false;
Decision manualDecision = Decision::DELAY;
const char *currentReason = "Waiting for sensor sample";
bool valveSwitchPending = false;
Decision valveSwitchTarget = Decision::DELAY;
uint32_t valveSwitchAt = 0;

// Firebase networking runs on the other ESP32 core so HTTPS latency never
// delays local sensor decisions or relay updates.
portMUX_TYPE firebaseMux = portMUX_INITIALIZER_UNLOCKED;
volatile int8_t pendingRemoteDecision = -1;
volatile int8_t pendingRemoteOperationMode = -1;
volatile bool pendingRemoteReturnToAuto = false;
Readings latestReadings{};
Decision latestDecision = Decision::DELAY;
bool latestManualOverride = false;
const char *latestReason = "Waiting for sensor sample";
bool latestTelemetryAvailable = false;
uint32_t telemetryGeneration = 0;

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
    valveSwitchPending = false;
    closeBothValves();
    currentDecision = Decision::DELAY;
    return;
  }

  if (valveSwitchPending) {
    if (next != valveSwitchTarget) {
      valveSwitchTarget = next;
      valveSwitchAt = millis() + Config::SWITCH_DEADTIME_MS;
      closeBothValves();
      currentDecision = Decision::DELAY;
      return;
    }
    if (static_cast<int32_t>(millis() - valveSwitchAt) < 0) return;
    valveSwitchPending = false;
  } else if ((currentDecision == Decision::STORE && next == Decision::REJECT) ||
             (currentDecision == Decision::REJECT && next == Decision::STORE)) {
    // Break-before-make without blocking the sensor loop during dead time.
    closeBothValves();
    currentDecision = Decision::DELAY;
    valveSwitchTarget = next;
    valveSwitchAt = millis() + Config::SWITCH_DEADTIME_MS;
    valveSwitchPending = true;
    return;
  } else if (next == currentDecision) {
    return;
  }

  closeBothValves();
  if (next == Decision::STORE) {
    setRelay(Config::RELAY_STORAGE, true);
    storageOpen = true;
  } else {
    setRelay(Config::RELAY_DRAIN, true);
    drainOpen = true;
  }
  currentDecision = next;
}

uint16_t readAverageRaw(uint8_t pin, uint8_t sampleCount) {
  uint32_t sum = 0;
  for (uint8_t i = 0; i < sampleCount; ++i) {
    sum += analogRead(pin);
    delayMicroseconds(250);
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
    delayMicroseconds(Config::PH_SAMPLE_INTERVAL_US);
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
      static_cast<int>(Config::TURBIDITY_BASELINE_RAW);
  const float turbidityChangePercent =
      100.0f * turbidityDelta / Config::TURBIDITY_BASELINE_RAW;

  // Use the conversion started during the previous sample. Conversion is
  // asynchronous, so it cannot hold up the 1-second control loop.
  const float tempC = temperatureBus.getTempCByIndex(0);
  const float validTempC =
      (tempC == DEVICE_DISCONNECTED_C || !isfinite(tempC)) ? NAN : tempC;
  temperatureBus.requestTemperatures();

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
    *reason = "Turbidity ADC is more than 10% below reference baseline";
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

#include "firebase_transport.h"

void firebaseTask(void *parameter) {
  (void)parameter;
  uint32_t lastWifiRetry = 0;
  uint32_t lastCommandPoll = 0;
  uint32_t publishedGeneration = 0;

  for (;;) {
    const uint32_t now = millis();
    if (WiFi.status() != WL_CONNECTED &&
        now - lastWifiRetry >= Config::WIFI_RETRY_INTERVAL_MS) {
      lastWifiRetry = now;
      WiFi.reconnect();
    }

    if (WiFi.status() == WL_CONNECTED) {
      if (now - lastCommandPoll >= 1000) {
        lastCommandPoll = now;
        pollFirebaseCommand();
      }

      Readings readings;
      Decision decision;
      const char *reason;
      uint32_t generation;
      bool available;
      bool manualMode;
      portENTER_CRITICAL(&firebaseMux);
      readings = latestReadings;
      decision = latestDecision;
      reason = latestReason;
      generation = telemetryGeneration;
      available = latestTelemetryAvailable;
      manualMode = latestManualOverride;
      portEXIT_CRITICAL(&firebaseMux);

      if (available && generation != publishedGeneration) {
        publishFirebaseData(readings, decision, reason, manualMode);
        publishedGeneration = generation;
      }
    }

    vTaskDelay(pdMS_TO_TICKS(20));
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
  temperatureBus.setWaitForConversion(false);
  temperatureBus.requestTemperatures();
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID_VALUE, WIFI_PASSWORD_VALUE);
  xTaskCreatePinnedToCore(firebaseTask, "firebase", 16384, nullptr, 1, nullptr, 0);

  Serial.println();
  Serial.println("=== Adaptive Water Sensor: Firebase Mode ===");
  Serial.println("Connecting to Wi-Fi; sensor decisions remain local.");
  Serial.println("Both valves start commanded CLOSED.");
  Serial.println("Verify relay polarity and GPIO voltage compatibility before connecting valve loads.");
  Serial.println("pH decision range: 6.5-8.5; outside this range both valves stay closed.");
  Serial.printf("TDS conversion uses calibrated factor %.4f and DS18B20 temperature compensation.\n",
                Config::TDS_FACTOR);
  Serial.printf("Turbidity DELAY threshold: below %.1f%% of reference ADC baseline.\n",
                Config::TURBIDITY_DELAY_THRESHOLD_PERCENT);
  Serial.printf("Turbidity reference baseline: ADC=%u\n",
                static_cast<unsigned int>(Config::TURBIDITY_BASELINE_RAW));
}

void loop() {
  if (millis() - lastSample < Config::SAMPLE_INTERVAL_MS) return;
  lastSample += Config::SAMPLE_INTERVAL_MS;

  const Readings r = readSensors();
  const char *automaticReason = "";
  const Decision automaticDecision = evaluate(r, &automaticReason);

  int8_t remoteDecision = -1;
  int8_t remoteOperationMode = -1;
  bool remoteReturnToAuto = false;
  portENTER_CRITICAL(&firebaseMux);
  remoteDecision = pendingRemoteDecision;
  pendingRemoteDecision = -1;
  remoteOperationMode = pendingRemoteOperationMode;
  pendingRemoteOperationMode = -1;
  remoteReturnToAuto = pendingRemoteReturnToAuto;
  pendingRemoteReturnToAuto = false;
  portEXIT_CRITICAL(&firebaseMux);
  if (remoteOperationMode == 1) {
    if (!manualOverride) manualDecision = currentDecision;
    manualOverride = true;
  } else if (remoteOperationMode == 0) {
    manualOverride = false;
  }
  if (remoteDecision >= 0) {
    manualDecision = static_cast<Decision>(remoteDecision);
    manualOverride = !remoteReturnToAuto;
  }

  // A one-shot manual decision is honored for this sample, then AUTO resumes.
  if (remoteDecision >= 0 && remoteReturnToAuto) {
    currentReason = "One-time manual command from AquaSense app";
    applyDecision(manualDecision);
    manualOverride = false;
  } else if (manualOverride) {
    currentReason = "Manual command from AquaSense app";
    applyDecision(manualDecision);
  } else if (automaticDecision != Decision::STORE) {
    manualOverride = false;
    currentReason = automaticReason;
    applyDecision(automaticDecision);
  } else {
    currentReason = automaticReason;
    applyDecision(automaticDecision);
  }

  portENTER_CRITICAL(&firebaseMux);
  latestReadings = r;
  latestDecision = currentDecision;
  latestManualOverride = manualOverride;
  latestReason = currentReason;
  latestTelemetryAvailable = true;
  ++telemetryGeneration;
  portEXIT_CRITICAL(&firebaseMux);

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
                static_cast<unsigned int>(Config::TURBIDITY_BASELINE_RAW),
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

  Serial.printf("Keputusan  : %s (%s)\n", decisionName(currentDecision), currentReason);
  Serial.printf("Valve      : storage %s | drain %s\n",
                storageOpen ? "BUKA" : "TUTUP", drainOpen ? "BUKA" : "TUTUP");
}
