#define PH_PIN 34

// Koefisien kalibrasi dua titik
const float PH_SLOPE = 0.00462373;
const float PH_INTERCEPT = 16.66318;

void setup() {
  Serial.begin(115200);

  analogReadResolution(12);
  analogSetPinAttenuation(PH_PIN, ADC_11db);

  delay(1000);
  Serial.println("=== PH SENSOR CALIBRATION ===");
}

void loop() {
  const int sampleCount = 100;
  long totalADC = 0;

  // Ambil 100 sampel ADC
  for (int i = 0; i < sampleCount; i++) {
    totalADC += analogRead(PH_PIN);
    delay(10);
  }

  float avgADC = totalADC / (float)sampleCount;

  // Konversi ADC menjadi estimasi tegangan
  float voltage = avgADC * (3.3 / 4095.0);

  // Hitung pH berdasarkan kalibrasi dua titik
  float pH = PH_INTERCEPT - (PH_SLOPE * avgADC);

  Serial.print("ADC: ");
  Serial.print(avgADC, 2);

  Serial.print(" | Voltage: ");
  Serial.print(voltage, 3);

  Serial.print(" V | pH: ");
  Serial.println(pH, 2);

  delay(1000);
}