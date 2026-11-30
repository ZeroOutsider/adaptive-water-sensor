#include <Arduino.h>

namespace Config {
constexpr uint8_t RELAY_PIN = 18;
constexpr bool RELAY_ACTIVE_LOW = true;
constexpr bool VALVE_OPENS_WHEN_RELAY_ON = true;
constexpr uint32_t OPEN_DURATION_MS = 5000;
constexpr uint32_t CLOSED_DURATION_MS = 5000;
}

void setRelay(bool energized) {
  const uint8_t activeLevel = Config::RELAY_ACTIVE_LOW ? LOW : HIGH;
  const uint8_t inactiveLevel = Config::RELAY_ACTIVE_LOW ? HIGH : LOW;
  digitalWrite(Config::RELAY_PIN, energized ? activeLevel : inactiveLevel);
}

void setValveOpen(bool open) {
  setRelay(open == Config::VALVE_OPENS_WHEN_RELAY_ON);
}

void setup() {
  const bool relayEnergizedToClose = !Config::VALVE_OPENS_WHEN_RELAY_ON;
  const uint8_t activeLevel = Config::RELAY_ACTIVE_LOW ? LOW : HIGH;
  const uint8_t inactiveLevel = Config::RELAY_ACTIVE_LOW ? HIGH : LOW;

  digitalWrite(Config::RELAY_PIN,
               relayEnergizedToClose ? activeLevel : inactiveLevel);
  pinMode(Config::RELAY_PIN, OUTPUT);

  Serial.begin(115200);
  setValveOpen(false);
  Serial.println("Single valve cycle; no Wi-Fi or Firebase.");
  Serial.println("Valve starts commanded CLOSED.");
}

void loop() {
  setValveOpen(true);
  Serial.println("Valve: OPEN");
  delay(Config::OPEN_DURATION_MS);

  setValveOpen(false);
  Serial.println("Valve: CLOSED");
  delay(Config::CLOSED_DURATION_MS);
}
