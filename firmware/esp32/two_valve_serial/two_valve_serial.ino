#include <Arduino.h>

namespace Config {
constexpr uint8_t VALVE_1_PIN = 26;
constexpr uint8_t VALVE_2_PIN = 27;
// Sesuaikan dengan modul relay. Firmware utama proyek ini memakai active LOW.
constexpr bool RELAY_ACTIVE_LOW = true;
}

bool valve1Open = false;
bool valve2Open = false;

void writeValve(uint8_t pin, bool open) {
  const uint8_t activeLevel = Config::RELAY_ACTIVE_LOW ? LOW : HIGH;
  const uint8_t inactiveLevel = Config::RELAY_ACTIVE_LOW ? HIGH : LOW;
  digitalWrite(pin, open ? activeLevel : inactiveLevel);
}

void setValve1(bool open) {
  valve1Open = open;
  writeValve(Config::VALVE_1_PIN, open);
}

void setValve2(bool open) {
  valve2Open = open;
  writeValve(Config::VALVE_2_PIN, open);
}

void printStatus() {
  Serial.print("Katup 1 (GPIO 26): ");
  Serial.println(valve1Open ? "BUKA" : "TUTUP");
  Serial.print("Katup 2 (GPIO 27): ");
  Serial.println(valve2Open ? "BUKA" : "TUTUP");
}

void printHelp() {
  Serial.println("Perintah Serial Monitor:");
  Serial.println("  1      - buka katup 1 (GPIO 26)");
  Serial.println("  2      - buka katup 2 (GPIO 27)");
  Serial.println("  0      - tutup kedua katup");
  Serial.println("  status - tampilkan status katup");
  Serial.println("  help   - tampilkan bantuan");
}

void handleCommand(String command) {
  command.trim();
  command.toLowerCase();

  if (command == "1") {
    setValve1(true);
    Serial.println("Katup 1 diperintahkan BUKA.");
  } else if (command == "2") {
    setValve2(true);
    Serial.println("Katup 2 diperintahkan BUKA.");
  } else if (command == "0" || command == "tutup") {
    setValve1(false);
    setValve2(false);
    Serial.println("Kedua katup diperintahkan TUTUP.");
  } else if (command == "status") {
    printStatus();
  } else if (command == "help") {
    printHelp();
  } else if (!command.isEmpty()) {
    Serial.println("Perintah tidak dikenal. Ketik 'help' untuk bantuan.");
  }
}

void setup() {
  // Tulis kondisi relay OFF sebelum mengatur pin sebagai output.
  const uint8_t inactiveLevel = Config::RELAY_ACTIVE_LOW ? HIGH : LOW;
  digitalWrite(Config::VALVE_1_PIN, inactiveLevel);
  digitalWrite(Config::VALVE_2_PIN, inactiveLevel);
  pinMode(Config::VALVE_1_PIN, OUTPUT);
  pinMode(Config::VALVE_2_PIN, OUTPUT);

  Serial.begin(115200);
  setValve1(false);
  setValve2(false);
  Serial.println("Kontrol dua katup melalui Serial Monitor siap.");
  Serial.println("Kedua katup dimulai dalam keadaan TUTUP.");
  printHelp();
}

void loop() {
  if (Serial.available() > 0) {
    handleCommand(Serial.readStringUntil('\n'));
  }
}
