# ESP32 Firmware — Serial Monitor Mode

This firmware reads the pH, turbidity, TDS, and DS18B20 sensors, controls the two valve relays locally, and prints readings to the Arduino IDE Serial Monitor. It does **not** use Wi-Fi or Firebase.

> **Important:** GPIO assignments, relay polarity, sensor calibration, and decision limits are provisional. Until calibration and limits are configured, the firmware selects `DELAY` and commands both valves closed.

## 1. Install Arduino IDE components

Install Arduino IDE 2.x, then install the ESP32 board package:

1. Open **Tools → Board → Boards Manager…**.
2. Search for `esp32` and install **esp32 by Espressif Systems**.
3. Open **Tools → Manage Libraries…** and install:

| Search for | Used for |
|---|---|
| `OneWire` by Paul Stoffregen | DS18B20 data communication. |
| `DallasTemperature` by Miles Burton | Reading DS18B20 temperature. |

The pH (PH-4502C), turbidity, and TDS (SEN0244) modules are read as analog inputs using the ESP32 core's built-in `analogRead()` function. They do not need additional sensor libraries. `WiFi`, HTTP, Firebase, and ArduinoJson libraries are not used in this Serial Monitor version.

## 2. Provisional pin map

These GPIOs match the constants in `esp32.ino`. Confirm the actual ESP32 board pinout and hardware before wiring.

| Sensor / relay signal | ESP32 GPIO | Firmware constant | Notes |
|---|---:|---|---|
| pH module analog output (`AO`) | 34 | `PIN_PH` | ADC1 input. Verify the voltage is safe for ESP32. |
| Turbidity module analog output (`AO`) | 35 | `PIN_TURBIDITY` | ADC1 input. Verify the maximum output voltage. |
| TDS module analog output (`AO`) | 32 | `PIN_TDS` | ADC1 input. Verify output voltage and module supply. |
| DS18B20 data (`DQ`/`DATA`) | 4 | `PIN_ONEWIRE` | Usually needs a 4.7 kΩ pull-up from data to the appropriate supply. |
| Relay IN1 / K1 — storage valve | 25 | `RELAY_STORAGE` | Relay polarity and 3.3 V compatibility are unverified. |
| Relay IN2 / K2 — drain valve | 26 | `RELAY_DRAIN` | Relay polarity and 3.3 V compatibility are unverified. |
| Relay IN3 / K3 | — | — | Reserved; leave disconnected. |
| Relay IN4 / K4 | — | — | Reserved; leave disconnected. |

### Wiring safety

- Check every analog sensor output before connecting it. ESP32 pins are not 5 V tolerant; use voltage division or signal conditioning when needed.
- Never connect 12 V to an ESP32 pin. Keep the positive 5 V and 12 V supply rails separate.
- Verify whether the relay board requires a shared ground/reference. Do not change its JD-VCC/VCC jumper without confirming the board's circuit and power requirements.
- Verify relay trigger polarity without valve loads. The current `RELAY_ACTIVE_LOW` setting is only a placeholder.
- Confirm valve behavior, relay COM/NO/NC wiring, coil current, relay contact rating, and inductive-load protection before connecting valve power.

## 3. Upload the sketch

1. In Arduino IDE, choose **File → Open…** and open `esp32.ino` from this folder.
2. Connect the ESP32 by USB.
3. Select the matching board under **Tools → Board** and the ESP32 port under **Tools → Port**.
4. Click **Upload**.
5. Open **Tools → Serial Monitor** and set the baud rate to **115200**.

No `secrets.h` file or Firebase credentials are needed for this version.

## 4. Read the Serial Monitor

The sketch prints one reading every two seconds. Example:

```text
pH (estimasi): 7.00
Turbidity  : belum dikalibrasi | ADC=930 (0.750 V) | baseline=1092 | delta=-162 counts | change=-14.8%
TDS        : belum dikalibrasi | ADC 2.198 V
Suhu       : 28.69 C
Keputusan  : DELAY (Calibration missing or sensor reading invalid)
Valve      : storage TUTUP | drain TUTUP
```

The pH line is shown as an estimated pH value, not volts. Turbidity shows its raw ADC reading and relative change from the configured clear-water baseline; this is not NTU. Turbidity and TDS remain uncalibrated until their conversion settings are configured.

This serial-only sketch does not upload any readings to Firebase.

## 5. Calibration and decision settings

Edit the `Config` section near the top of `esp32.ino` after measuring the actual hardware:

- `PH_SLOPE` and `PH_OFFSET`: the sketch starts with the nominal PH-4502C estimate `pH = 21.34 - 5.70 × voltage`. This is not a calibration; calibrate against known pH buffer solutions for reliable readings.
- `PH_VOLTAGE_SCALE`: set this to the ratio of the PH-4502C `AO` voltage to the voltage reaching the ESP32 pin. Leave at `1.0` only when there is no divider or other scaling between AO and the pin.
- `CLEAR_WATER_TURBIDITY_BASELINE_RAW`: the clear-water reference ADC reading, currently set to `1092` from the measured sample. Keep the sensor depth, orientation, and lighting consistent when comparing readings.
- `TURBIDITY_SAMPLE_COUNT`: number of ADC samples averaged for each turbidity reading.
- `TURBIDITY_SLOPE`/`TURBIDITY_OFFSET` and `TDS_SLOPE`/`TDS_OFFSET`: calibrate voltage to NTU or ppm using known standards. The calculation is `value = voltage × slope + offset`.
- `*_MIN` and `*_MAX`: set accepted measurement limits based on appropriate references and experiments.
- `RELAY_ACTIVE_LOW`: set only after verifying the relay board's trigger polarity.
- `SWITCH_DEADTIME_MS`: determine during relay/valve testing.

Turbidity and TDS conversion and all decision-limit constants start as `NAN` intentionally. The displayed turbidity change is a relative comparison only; it is not an NTU calibration and does not change valve decisions. Until all readings and limits are valid, the decision remains `DELAY`. Turbidity and TDS may need sensor-specific conversion curves; do not assume a linear conversion is accurate outside its calibrated range. The pH estimate is also not suitable for water-quality decisions until calibrated.

## 6. Valve behavior

| Decision | Storage valve (K1) | Drain valve (K2) |
|---|---|---|
| `STORE` | OPEN | CLOSED |
| `REJECT` | CLOSED | OPEN |
| `DELAY` | CLOSED | CLOSED |

`DELAY` closes both valves locally. When switching between STORE and REJECT, the firmware turns both relay outputs off, waits for the configured dead time, then opens the target path. The displayed valve states are commanded states; no valve-position feedback is installed.

This version is for serial output and initial bench checks. Verify sensor voltage levels, calibration, relay behavior, and valve wiring before operating water flow.
