# ESP32 Firmware — Serial Monitor Mode

This firmware reads the pH, turbidity, TDS, and DS18B20 sensors, controls the two valve relays locally, and prints readings to the Arduino IDE Serial Monitor. It does **not** use Wi-Fi or Firebase.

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

The pH (PH-4502C), turbidity, and TDS (SEN0244) modules are read as analog inputs using the ESP32 core's built-in `analogRead()` function. They do not need additional sensor libraries. `WiFi`, HTTP, Firebase, and ArduinoJson libraries are not used in this Serial Monitor version.

## 2. Provisional pin map

These GPIOs match the constants in `esp32.ino`. Confirm the actual ESP32 board pinout and hardware before wiring.

| Sensor / relay signal | ESP32 GPIO | Firmware constant | Notes |
|---|---:|---|---|
| pH module analog output (`Po`/`AO`) | 34 | `PIN_PH` | ADC1 input; PH-4502C supply is 3.3 V. |
| Turbidity module analog output (`AO`) | 35 | `PIN_TURBIDITY` | ADC1 input. Verify the maximum output voltage. |
| TDS module analog output (`AO`) | 32 | `PIN_TDS` | ADC1 input. Verify output voltage and module supply. |
| DS18B20 data (`DQ`/`DATA`) | 4 | `PIN_ONEWIRE` | Usually needs a 4.7 kΩ pull-up from data to the appropriate supply. |
| Relay IN1 / K1 — storage valve | 25 | `RELAY_STORAGE` | Relay polarity and 3.3 V compatibility are unverified. |
| Relay IN2 / K2 — drain valve | 26 | `RELAY_DRAIN` | Relay polarity and 3.3 V compatibility are unverified. |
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

No `secrets.h` file or Firebase credentials are needed for this version.

## 4. Read the Serial Monitor

The sketch prints one reading every two seconds. Example:

```text
pH GPIO=34 | n=100 | ADC min=2110 max=2134 avg=2120.19 | V_est=1.709 V | pH=6.860 | status=ADC_OK_IN_DECISION_RANGE
Turbidity ADC relatif (bukan NTU): -14.8% | ADC=930 (0.750 V) | baseline=1092 | delta=-162 counts
TDS        : 1382.0 ppm | ADC 1.860 V
Suhu       : 25.00 C
Keputusan  : DELAY (Turbidity ADC is more than 10% below clear-water baseline)
Valve      : storage TUTUP | drain TUTUP
```

The TDS value above is an example from the 1382 ppm calibration solution. The pH diagnostic reports the pin, sample count, minimum/maximum/average raw ADC from the same batch, estimated voltage, calculated pH, and whether it is inside the configured 6.5-8.5 decision band. A pH estimate outside that band selects `DELAY`. The pH formula's supplied validation points are 4.01 and 6.86; readings above 6.86 are extrapolated and should be verified with an alkaline buffer. ADC rail and ADC read errors have separate statuses. Both the standalone calibration sketch and main firmware space the 100 pH samples by 10 ms; this adds about one second to each pH acquisition. Turbidity output is the relative ADC difference from the clear-water baseline (0% at baseline), not NTU. A value below -10% selects `DELAY`; -10% and above, including every positive value, passes the turbidity check. This is a local rule based on the observed sensor direction, not a general water-quality standard or a measurement of clarity percentage. Very low turbidity ADC readings (100 counts or less) also print a wiring/supply warning. TDS uses the calibrated polynomial factor and DS18B20 temperature compensation. If the DS18B20 is unavailable, the TDS output explicitly reports that compensation cannot be calculated and both valves remain closed.

This serial-only sketch does not upload any readings to Firebase.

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

- `CLEAR_WATER_TURBIDITY_BASELINE_RAW`: the clear-water reference ADC reading, currently set to `1092` from the measured sample. Keep the sensor depth, orientation, and lighting consistent when comparing readings.
- `TURBIDITY_SAMPLE_COUNT`: number of ADC samples averaged for each turbidity reading.
- `TURBIDITY_DELAY_THRESHOLD_PERCENT`: the local relative-signal threshold, currently `-10.0`. It delays only when the relative ADC change is below -10%; positive values pass the turbidity check regardless of magnitude.
- `TDS_FACTOR`: set to `0.8814` from the supplied 1382 ppm calibration. The standalone sketch `tds_calibration/tds_calibrastion/tds_calibrastion.ino` uses the same polynomial and a fixed 25 C assumption; the main firmware uses the DS18B20 for temperature compensation. Verify the module's signal output never exceeds 3.3 V at the ESP32 pin.
- `*_MIN` and `*_MAX`: configured above from the cited guidance; do not interpret these secondary/treatment indicators as proof of drinking-water safety.
- `RELAY_ACTIVE_LOW`: set only after verifying the relay board's trigger polarity.
- `SWITCH_DEADTIME_MS`: determine during relay/valve testing.

Turbidity is evaluated using the local clear-water ADC baseline, not an NTU conversion. Readings below -10% select `DELAY`; values at or above -10% pass that check, while pH, TDS, and temperature checks still apply. Keep sensor position and lighting consistent. This sketch is Serial Monitor only and does not currently upload readings to Firebase; the calibrated pH remains available as `Readings.ph` for integration with the existing `pH` database field.

## 6. Valve behavior

| Decision | Storage valve (K1) | Drain valve (K2) |
|---|---|---|
| `STORE` | OPEN | CLOSED |
| `REJECT` | CLOSED | OPEN |
| `DELAY` | CLOSED | CLOSED |

`DELAY` closes both valves locally. When switching between STORE and REJECT, the firmware turns both relay outputs off, waits for the configured dead time, then opens the target path. The displayed valve states are commanded states; no valve-position feedback is installed.

This version is for serial output and initial bench checks. Verify sensor voltage levels, calibration, relay behavior, and valve wiring before operating water flow.
