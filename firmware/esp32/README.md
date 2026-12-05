# ESP32 Firmware — Firebase + Serial Monitor

This firmware reads pH, turbidity, TDS, and DS18B20 sensors, makes automatic decisions locally, publishes telemetry to Firebase Realtime Database, and listens for mobile app valve commands. It also prints readings to Serial Monitor.

> **Important:** Relay polarity and some sensor limits remain provisional. pH decisions now use the configured 6.5-8.5 band; values outside it select `DELAY` and command both valves closed. The pH equation was tested at buffers 4.01 and 6.86, so the part above 6.86 is extrapolated and should be checked with an alkaline buffer.

## 1. Install Arduino IDE components

Install Arduino IDE 2.x, then install the ESP32 board package:

1. Open **Tools → Board → Boards Manager…**.
2. Search for `esp32` and install **esp32 by Espressif Systems**.
3. Open **Tools → Manage Libraries…** and install:

| Search for | Used for |
|---|---|
| `OneWire` by Paul Stoffregen | DS18B20 data communication. |
| `DallasTemperature` by Miles Burton | Reading DS18B20 temperature. |
| `ArduinoJson` by Benoit Blanchon | Firebase JSON encoding and parsing. |

The pH (PH-4502C), turbidity, and TDS (SEN0244) modules are read as analog inputs using the ESP32 core's built-in `analogRead()` function. Wi-Fi, HTTPS, and HTTP come with the ESP32 board package. Install ArduinoJson for Firebase data encoding and command parsing.

## 2. Provisional pin map

These GPIOs match the constants in `esp32.ino`. Confirm the actual ESP32 board pinout and hardware before wiring.

| Sensor / relay signal | ESP32 GPIO | Firmware constant | Notes |
|---|---:|---|---|
| pH module analog output (`Po`/`AO`) | 34 | `PIN_PH` | ADC1 input; PH-4502C supply is 3.3 V. |
| Turbidity module analog output (`AO`) | 35 | `PIN_TURBIDITY` | ADC1 input. Verify the maximum output voltage. |
| TDS module analog output (`AO`) | 32 | `PIN_TDS` | ADC1 input. Verify output voltage and module supply. |
| DS18B20 data (`DQ`/`DATA`) | 4 | `PIN_ONEWIRE` | Usually needs a 4.7 kΩ pull-up from data to the appropriate supply. |
| Relay IN1 / K1 — storage valve | 26 | `RELAY_STORAGE` | Relay polarity and 3.3 V compatibility are unverified. |
| Relay IN2 / K2 — drain valve | 27 | `RELAY_DRAIN` | Relay polarity and 3.3 V compatibility are unverified. |
| Relay IN3 / K3 | — | — | Reserved; leave disconnected. |
| Relay IN4 / K4 | — | — | Reserved; leave disconnected. |

### Wiring safety

- Check every analog sensor output before connecting it. ESP32 pins are not 5 V tolerant; use voltage division or signal conditioning when needed.
- Supply the PH-4502C module with 3.3 V as used during calibration, and verify its analog output remains within the ESP32 ADC input range.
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

The sketch requires `secrets.h` beside `esp32.ino`, defining `WIFI_SSID_VALUE`, `WIFI_PASSWORD_VALUE`, `FIREBASE_DATABASE_URL`, and `FIREBASE_DATABASE_SECRET`. Keep it private. `firebase_root_ca.h` validates Firebase HTTPS; do not disable certificate validation.

## Standalone TDS Monitor

For TDS-only serial readings, open `tds_monitor/tds_monitor.ino` in Arduino IDE, select the ESP32 board and port, upload it, and open Serial Monitor at 115200 baud. This sketch uses the main firmware's TDS pin (GPIO 32), DS18B20 data pin (GPIO 4), 16 ADC samples, 2-second reporting interval, `TDS_FACTOR = 0.7882`, and the same temperature-compensated calculation. It does not access Firebase or control relays. Install the `OneWire` and `DallasTemperature` libraries listed above. The DS18B20 must be connected for TDS output; if it is missing, the sketch prints the ADC voltage and reports that TDS cannot be temperature-compensated.

Connect the TDS module signal output to GPIO 32 and share ground with the ESP32. Connect the DS18B20 data line to GPIO 4 with its required pull-up (typically 4.7 kΩ). Verify both sensor outputs and wiring against their module documentation; ESP32 inputs are not 5 V tolerant.

## 4. Read the Serial Monitor

The main sketch samples and makes a local valve decision every second. Example:

```text
pH GPIO=34 | n=100 | ADC min=2110 max=2134 avg=2120.19 | V_est=1.709 V | pH=6.860 | status=ADC_OK_IN_DECISION_RANGE
Turbidity ADC relatif (bukan NTU): -14.8% | ADC=3278 (2.642 V) | baseline=3847 | delta=-569 counts
TDS        : 1382.0 ppm | ADC 1.860 V
Suhu       : 25.00 C
Keputusan  : DELAY (Turbidity ADC is more than 10% below reference baseline)
Valve      : storage TUTUP | drain TUTUP
```

The TDS value above is an example from the 1382 ppm calibration solution. The pH diagnostic reports the pin, sample count, minimum/maximum/average raw ADC from the same batch, estimated voltage, calculated pH, and whether it is inside the configured 6.5-8.5 decision band. A pH estimate outside that band selects `DELAY`. The pH formula's supplied validation points are 4.01 and 6.86; readings above 6.86 are extrapolated and should be verified with an alkaline buffer. ADC rail and ADC read errors have separate statuses. The main firmware samples the 100 pH readings 500 microseconds apart, instead of waiting 10 milliseconds between each reading, and reads the DS18B20 asynchronously. Sensor evaluation and relay updates stay local while Firebase HTTPS requests run on the other ESP32 core. Turbidity output is the relative ADC difference from the configured reference baseline (0% at baseline), not NTU. The baseline is currently set to ADC 3847 per the latest sample. A value below -10% selects `DELAY`; -10% and above, including every positive value, passes the turbidity check. This is a local rule based on the observed sensor direction, not a general water-quality standard or a measurement of clarity percentage. Very low turbidity ADC readings (100 counts or less) also print a wiring/supply warning. TDS uses the calibrated polynomial factor and DS18B20 temperature compensation. If the DS18B20 is unavailable, the TDS output explicitly reports that compensation cannot be calculated and both valves remain closed.

The main sketch uploads live data every sample and appends history every 30 seconds. The standalone TDS monitor remains serial-only.

## 5. Calibration and decision settings

The pH reading uses the E-201-C probe and PH-4502C module with the validated setup:

- Module supply: 3.3 V; analog output: GPIO 34 (`PIN_PH`).
- ADC: 12-bit resolution, `ADC_11db` attenuation, 100 readings averaged for each pH value.
- Calibration buffers: pH 4.01 at average ADC 2736.58 and pH 6.86 at average ADC 2120.19.
- Conversion: `pH = 16.66318 - (0.00462373 × average ADC)`.
- Reported validation: pH 4.01 read as 4.016 (difference +0.006); pH 6.86 read as 6.874 (difference +0.014).
- The runtime decision band is pH 6.5-8.5; values below or above it select `DELAY`. Calibration measurements are available at pH 4.01 and 6.86, so the upper part of the decision band is extrapolated and should be checked with an alkaline buffer before relying on it. ADC rail readings are reported as unavailable.

The coefficients and validation results above are from the supplied two-point test. Do not extrapolate this calibration to pH 0-14.

The configured decision thresholds and their scope are:

| Measurement | Configured limit | Source and interpretation |
|---|---:|---|
| pH | 6.5-8.5 | EPA secondary drinking-water range; aesthetic/operational guidance, not a health-based safety determination. |
| TDS | 0-500 mg/L (approximately ppm for this firmware) | EPA secondary maximum contaminant level; aesthetic guidance, not a health-based limit. |
| Turbidity relative ADC change | ≥ -10% | Local empirical decision rule: values below -10% select `DELAY`; -10% or higher pass the turbidity check. Positive values have no upper cutoff. This is not NTU or a drinking-water safety limit. |
| Temperature | No independent acceptance band | DS18B20 temperature is used for TDS compensation; invalid/disconnected readings hold both valves closed. |

Source for pH and TDS guidance: [EPA Secondary Drinking Water Standards](https://www.epa.gov/sdwa/secondary-drinking-water-standards-guidance-nuisance-chemicals). These sensor readings alone cannot establish that water is potable; microbiological and other chemical hazards are not measured.

Edit the `Config` section near the top of `esp32.ino` for calibration and decision settings:

- `TURBIDITY_BASELINE_RAW`: relative ADC zero point, currently set to `3847` from the latest sample. Keep sensor position, depth, and lighting consistent when comparing readings.
- `TURBIDITY_SAMPLE_COUNT`: number of ADC samples averaged for each turbidity reading.
- `TURBIDITY_DELAY_THRESHOLD_PERCENT`: the local relative-signal threshold, currently `-10.0`. It delays only when the relative ADC change is below -10%; positive values pass the turbidity check regardless of magnitude.
- `TDS_FACTOR`: set to `0.7882` from the supplied 1382 ppm calibration. The standalone sketch `tds_calibration/tds_calibrastion/tds_calibrastion.ino` uses the same polynomial and a fixed 25 C assumption; the main firmware uses the DS18B20 for temperature compensation. Verify the module's signal output never exceeds 3.3 V at the ESP32 pin.
- `*_MIN` and `*_MAX`: configured above from the cited guidance; do not interpret these secondary/treatment indicators as proof of drinking-water safety.
- `RELAY_ACTIVE_LOW`: set only after verifying the relay board's trigger polarity.
- `SWITCH_DEADTIME_MS`: determine during relay/valve testing.

Turbidity is evaluated relative to the configured ADC baseline, not converted to NTU. Readings below -10% select `DELAY`; values at or above -10% pass that check, while pH, TDS, and temperature checks still apply. Keep sensor position and lighting consistent. The firmware publishes the calibrated value as `ph` at `/devices/AWS-ESP32-01/telemetry/latest`, with the other sensor fields and valve states.

## 6. Valve behavior

| Decision | Storage valve (K1) | Drain valve (K2) |
|---|---|---|
| `STORE` | OPEN | CLOSED |
| `REJECT` | CLOSED | OPEN |
| `DELAY` | CLOSED | CLOSED |

`DELAY` closes both valves locally. When switching between STORE and REJECT, the firmware turns both relay outputs off and keeps sampling during the configured dead time, then opens the target path if that decision is still valid. The displayed valve states are commanded states; no valve-position feedback is installed.

The main firmware now supports Firebase while keeping sensor decisions local. Verify sensor voltage levels, calibration, relay behavior, and valve wiring before operating water flow.

## Firebase data and valve commands

Live data updates `/devices/AWS-ESP32-01/telemetry/latest`, history is appended to `/devices/AWS-ESP32-01/telemetry/history` every 30 seconds, and `/devices/AWS-ESP32-01/status/lastSeen` uses Firebase server time. The firmware polls `/devices/AWS-ESP32-01/commands/valveMode`. MANUAL enables app valve commands; AUTO resumes sensor-based decisions. STORE, REJECT, and DELAY commands switch relays through the existing break-before-make interlock. If AUTO reports DELAY, the app requests MANUAL so the user can choose one valve action. That choice is applied for one sample, then AUTO resumes. The active operation mode is published as `operationMode`. The command present at boot is ignored so old requests are not replayed.

The Firebase database secret is a privileged legacy credential. Keep `secrets.h` out of version control and never include the secret in the mobile app. The app uses operator Firebase Authentication and database rules.
