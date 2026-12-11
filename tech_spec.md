# Adaptive Water Sensor — Technical Specification

## 1. Project Overview

**Project Title:**  
Rancang Bangun Sistem Pemantauan Kualitas Air Adaptif Berbasis ESP32 dengan Deteksi Anomali dan Pengambilan Keputusan Otomatis.

Adaptive Water Sensor is an IoT-based water quality monitoring and automatic water-routing system. It measures water quality using multiple sensors, analyzes the collected measurements, detects abnormal conditions, and determines whether water should be stored, rejected, or temporarily delayed for further evaluation.

The ESP32 is responsible for sensor acquisition and physical actuator control. Firebase Realtime Database is used for data communication and storage, while the Flutter application provides monitoring and manual request functionality.

### 1.1 Main Objectives

- Monitor water quality using pH, turbidity, TDS, and temperature sensors.
- Collect and store sensor measurements.
- Detect abnormal readings and potential anomalies.
- Apply adaptive analysis and classification methods.
- Determine one of three system decisions: `STORE`, `DELAY`, or `REJECT`.
- Automatically control two solenoid valves.
- Provide real-time monitoring through a Flutter Android application.

---

## 2. Hardware Specification

### 2.1 Main Components

| Component | Quantity | Specification / Function |
|---|---:|---|
| ESP32 Dev Module | 1 | Main microcontroller |
| pH Sensor | 1 | E-201-C probe with PH-4502C analog interface |
| Turbidity Sensor | 1 | Analog optical turbidity sensor |
| TDS Sensor | 1 | Gravity Analog TDS Sensor SEN0244 |
| Temperature Sensor | 1 | Waterproof DS18B20 |
| 4-Channel Relay Module | 1 | Controls the two solenoid valves |
| Solenoid Valve 1 | 1 | 2W-025-08, DC 12V, 1/4 inch |
| Solenoid Valve 2 | 1 | 2W-025-08, DC 12V, 1/4 inch |
| DC 12V Power Supply | 1 | Supplies relay and solenoid valve circuits |
| USB Micro 5V Supply | 1 | Supplies ESP32 and its low-voltage circuit |

The system initially uses only two relay channels. The remaining two channels are reserved for future use.

### 2.2 Solenoid Valve Specification

Both solenoid valves have the same visible label and model:

| Parameter | Specification |
|---|---|
| Model | 2W-025-08 |
| Rated Voltage | DC 12V |
| Pipe Size | 1/4 inch |
| Operating Temperature | -5°C to 80°C |
| Minimum Pressure | 0 kg/cm² |
| Maximum Pressure | 10 kg/cm² |
| Quantity | 2 |

**Provisional valve type: Normally Closed (NC).**

The NC assumption is based on the commonly specified operating characteristics of the 2W-025-08 valve model. The physical units have not yet been electrically tested or independently verified.

Expected operation under this assumption:

- Coil without power: valve CLOSED.
- Coil supplied with 12V DC: valve OPEN.

If the actual valve behavior differs, the electrical control mapping must be revised.

### 2.3 Valve Responsibilities

| Valve | Name | Responsibility |
|---|---|---|
| Valve 1 | Storage Valve | Routes accepted water to the storage container |
| Valve 2 | Drainage Valve | Routes rejected water to the drainage outlet |

The two valves must not be commanded OPEN simultaneously.

### 2.4 Relay Module Specification

The installed module is a 4-channel relay board with the following visible components and markings:

| Parameter | Identification |
|---|---|
| Relay model | Songle SRD-12VDC-SL-C |
| Relay coil voltage | 12V DC |
| Number of channels | 4 |
| Input isolation components | Optocouplers visible on PCB |
| Control pins | GND, IN1, IN2, IN3, IN4, VCC |
| Relay supply connection | JD-VCC |
| Jumper | JD-VCC / VCC jumper |

Channel allocation:

| Relay Channel | Input | Connected Device |
|---|---|---|
| K1 | IN1 | Valve 1 — Storage |
| K2 | IN2 | Valve 2 — Drainage |
| K3 | IN3 | Reserved |
| K4 | IN4 | Reserved |

**Relay trigger polarity is currently unverified.**

Do not assume Active LOW or Active HIGH until the exact board behavior has been confirmed.

The module's compatibility with 3.3V ESP32 GPIO signals also remains unverified.

The JD-VCC/VCC jumper must remain in its current position until the module's power requirements and isolation configuration are confirmed. Do not change the jumper configuration based solely on generic 4-channel relay diagrams.

### 2.5 Power Architecture

The initial design uses two separate power sources:

1. USB Micro 5V supply for the ESP32 and its low-voltage circuit.
2. DC 12V supply for the relay module and solenoid valve circuit.

A buck converter is not included in the current cost-saving design.

Important electrical constraints:

- Never connect 12V directly to an ESP32 GPIO, 3V3, or 5V pin.
- Do not connect the positive outputs of the 5V and 12V supplies together.
- The relay input ground/reference arrangement must follow the actual module circuit.
- A common ground may be required depending on the input isolation configuration.
- Verify relay input voltage compatibility before connecting ESP32 GPIO pins.
- Confirm the valve coil current and relay contact suitability before final wiring.
- Provide suitable protection for inductive loads and observe the power supply's current capacity.
- Do not operate exposed mains wiring during assembly or testing.

The exact wiring diagram, GPIO assignments, and electrical output levels are pending hardware verification.

### 2.6 Sensor Electrical Constraints

ESP32 GPIO and ADC pins are not 5V tolerant.

- The calibrated PH-4502C setup uses a 3.3V module supply and analog output on ESP32 GPIO34.
- Verify the turbidity sensor output voltage before connecting it to the ESP32 ADC.
- Ensure the TDS sensor output remains within the ESP32 ADC input range.
- Use an appropriate voltage divider or signal-conditioning circuit where required.
- DS18B20 requires a suitable data pull-up arrangement, typically 4.7 kΩ, subject to the actual module and wiring.

Other sensor calibration coefficients and final GPIO assignments must be documented after hardware testing.

### 2.6.1 pH Sensor Calibration

The initial firmware calibration uses the E-201-C probe and PH-4502C interface with the following fixed acquisition configuration:

| Parameter | Value |
|---|---|
| PH-4502C supply | 3.3V |
| Analog output | GPIO34 (`PIN_PH`) |
| ADC resolution | 12-bit |
| ADC attenuation | `ADC_11db` |
| Samples per reading | 100, averaged before conversion |

Two-point calibration data supplied from buffer testing:

| Buffer reference pH | Average ADC |
|---:|---:|
| 4.01 | 2736.58 |
| 6.86 | 2120.19 |

The firmware converts the averaged ADC reading directly to pH; no voltage-based conversion is used:

```text
pH = 16.66318 - (0.00462373 × average ADC)
```

Reported calibration-point validation results are pH 4.01 read as 4.016 (difference +0.006) and pH 6.86 read as 6.874 (difference +0.014). The nominal runtime pH band is 6.5-8.5. The supplied prototype-validation table reports pH MAE 0.09; this value is used as a decision tolerance: STORE from 6.59 to 8.41, DELAY in the bands 6.41-6.59 and 8.41-8.59, and REJECT below 6.41 or above 8.59. Values above pH 6.86 are extrapolated from the supplied buffers; validate the upper part of the range with an alkaline buffer before relying on its accuracy. ADC rail readings are reported as unavailable. Do not assume accuracy over pH 0-14.

The calibrated numeric pH value is the sensor value intended for the existing Firebase `pH` field. The current serial-only firmware does not itself write to Firebase; this calibration does not add or change any Firebase paths or field names.

### 2.6.2 Water-Quality Decision Limits

The firmware uses the following configurable operating limits:

| Measurement | Configured limit | Basis and limitation |
|---|---:|---|
| pH | Nominal 6.5-8.5; MAE tolerance ±0.09 | STORE 6.59-8.41; boundary bands select DELAY; beyond 6.41-8.59 selects REJECT. The nominal EPA secondary range is aesthetic/operational guidance, not a health-based safety determination. |
| TDS | Nominal 0-500 mg/L (approximately ppm); MAE tolerance ±12 ppm | STORE up to 488; 488-512 selects DELAY; above 512 selects REJECT. The nominal EPA secondary maximum is aesthetic guidance, not a health-based limit. Current firmware factor is 0.7882 with DS18B20 temperature compensation. |
| Turbidity KAL | 0-49 clear; >49-75 cloudy; >75-150 very cloudy | Local empirical conversion; outside 0-150 selects DELAY, cloudy categories select REJECT. KAL is not NTU; the paper's <4 NTU and 1.8 NTU MAE require a calibrated KAL-to-NTU conversion before use. |
| Temperature | No independent acceptance band | DS18B20 readings are used for pH electrode-slope and TDS compensation. |

Source for pH and TDS guidance: [EPA Secondary Drinking Water Standards](https://www.epa.gov/sdwa/secondary-drinking-water-standards-guidance-nuisance-chemicals). These measurements alone cannot establish that water is potable; microbiological and other chemical hazards are not measured.

---

## 3. System Architecture

The system consists of three primary components:

1. ESP32 firmware.
2. Firebase Realtime Database.
3. Flutter Android application.

### 3.1 ESP32 Responsibilities

The ESP32 is the main controller and authority for physical actuator operation.

Responsibilities:

- Read pH, turbidity, TDS, and temperature sensors.
- Process and validate sensor readings.
- Perform the configured anomaly screening and decision logic.
- Determine `STORE`, `DELAY`, or `REJECT`.
- Control both solenoid valves locally.
- Upload current sensor measurements to Firebase.
- Store measurement history.
- Publish the current decision and commanded valve states.
- Receive and validate manual requests from Flutter.
- Maintain safe actuator behavior when Firebase connectivity is lost.

Physical valve control must not depend on Flutter being connected.

### 3.2 Firebase Responsibilities

Firebase Realtime Database is used for:

- Latest sensor measurements.
- Historical sensor measurements.
- Current system decision.
- Commanded valve states.
- Manual requests from Flutter.

Firebase is not the direct actuator controller. ESP32 validates and executes all physical control decisions.

### 3.3 Flutter Responsibilities

The Flutter application provides:

- Latest sensor readings.
- Sensor measurement history.
- Current decision status.
- Decision reason.
- Valve commanded states.
- Manual request interface.
- Connectivity and system status information.

Flutter may submit a manual request, but it must never directly write physical valve command states.

---

## 4. Valve Control and Decision Logic

### 4.1 Decision Definitions

The system has three decision states:

| Decision | Meaning |
|---|---|
| STORE | Water is accepted for storage |
| DELAY | Water requires temporary evaluation or waiting |
| REJECT | Water is rejected and routed to drainage |

### 4.2 Required Valve Logic

The following logical behavior is mandatory:

| System Decision | Valve 1 — Storage | Valve 2 — Drainage |
|---|---|---|
| STORE | OPEN | CLOSED |
| REJECT | CLOSED | OPEN |
| DELAY | CLOSED | CLOSED |

This logical mapping must not be changed during implementation without an explicit design revision.

### 4.3 Provisional Electrical Mapping

Under the provisional NC valve assumption:

| Valve Command | Expected Coil State | Expected Physical State |
|---|---|---|
| OPEN | 12V energized | OPEN |
| CLOSED | 12V de-energized | CLOSED |

The relay contacts must be wired so that the valve receives the correct 12V supply when its relay channel is activated.

The exact COM, NO, and NC terminal selection depends on the verified relay behavior and wiring arrangement.

The GPIO HIGH/LOW values cannot yet be finalized because relay trigger polarity is unverified.

### 4.4 STORE Operation

When the decision is `STORE`:

1. Ensure Valve 2 is CLOSED.
2. Ensure the drainage path is not energized.
3. Open Valve 1.
4. Publish the decision and commanded valve states to Firebase.

Expected final state:

- Valve 1: OPEN.
- Valve 2: CLOSED.

### 4.5 REJECT Operation

When the decision is `REJECT`:

1. Ensure Valve 1 is CLOSED.
2. Ensure the storage path is not energized.
3. Open Valve 2.
4. Publish the decision and commanded valve states to Firebase.

Expected final state:

- Valve 1: CLOSED.
- Valve 2: OPEN.

### 4.6 DELAY Operation

`DELAY` is the locally enforced safe state.

When the decision becomes `DELAY`:

1. ESP32 immediately commands Valve 1 CLOSED.
2. ESP32 immediately commands Valve 2 CLOSED.
3. Do not wait for Firebase communication.
4. Reject any Flutter manual request that attempts to open either valve.
5. Keep both valves closed throughout DELAY.
6. When DELAY ends, perform a fresh sensor evaluation before selecting a new decision.
7. Do not automatically reopen a valve merely because the DELAY timer or waiting condition has ended.

Expected final state:

- Valve 1: CLOSED.
- Valve 2: CLOSED.

The DELAY safe state must remain locally enforceable when Firebase is disconnected.

### 4.7 Break-Before-Make Switching

When changing between STORE and REJECT:

- Close the currently open valve first.
- Allow a configurable transition delay.
- Open the target valve only after the previous valve has been commanded CLOSED.
- Never intentionally energize both valve coils simultaneously.

The transition delay must be determined during hardware testing.

### 4.8 Logical State vs Electrical State

The software must distinguish between:

- Logical valve command: OPEN or CLOSED.
- Relay input level: HIGH or LOW.
- Relay contact state: COM connected to NO or NC.
- Physical valve state: OPEN or CLOSED.

A Firebase value of `commanded_state: true` means the valve is commanded OPEN. It does not mean the GPIO must be HIGH.

The current hardware does not include valve-position feedback sensors. Therefore, the application must not claim that the physical valve position has been independently confirmed.

### 4.9 Startup Behavior

At startup:

1. Initialize actuator control outputs using the verified electrical polarity.
2. Command both valves CLOSED.
3. Initialize sensor acquisition.
4. Establish Firebase connectivity when available.
5. Begin normal decision processing only after required initialization and sensor validation.

The electrical initialization sequence cannot be finalized until relay trigger polarity and valve behavior are verified.

---

## 5. Firebase Realtime Database Structure

The initial database structure is:

```text
AdaptiveWaterSensor/
├── latest/
│   ├── pH
│   ├── turbidity
│   ├── tds
│   ├── temperature
│   └── timestamp
│
├── history/
│   └── {push_id}/
│       ├── pH
│       ├── turbidity
│       ├── tds
│       ├── temperature
│       └── timestamp
│
└── control/
    ├── decision/
    │   ├── status
    │   ├── reason
    │   └── timestamp
    │
    ├── valves/
    │   ├── valve_1/
    │   │   └── commanded_state
    │   └── valve_2/
    │       └── commanded_state
    │
    └── manual_request/
        ├── enabled
        ├── valve_1
        ├── valve_2
        ├── requested_at
        └── requested_by
```

### 5.1 Data Types

| Field | Type | Description |
|---|---|---|
| pH | Number | pH measurement |
| turbidity | Number | Turbidity measurement |
| tds | Number | TDS measurement |
| temperature | Number | Temperature measurement |
| timestamp | Number | Unix timestamp in milliseconds |
| status | String | STORE, DELAY, or REJECT |
| reason | String | Decision explanation |
| commanded_state | Boolean | true = OPEN, false = CLOSED |
| enabled | Boolean | Manual request enabled flag |
| valve_1 | Boolean | Requested state for Valve 1 |
| valve_2 | Boolean | Requested state for Valve 2 |
| requested_at | Number | Request timestamp |
| requested_by | String | Requesting user identifier |

Sensor readings must be stored as numeric values, not strings.

### 5.2 Data Write Rules

- `latest`: ESP32 uses `set()` to overwrite current readings.
- `history`: ESP32 uses `push()` to append one record per completed measurement cycle.
- `control/decision`: ESP32 writes the current decision.
- `control/valves`: ESP32 writes commanded valve states.
- `control/manual_request`: Flutter writes manual requests.
- Flutter must never write directly to `control/valves`.

Avoid duplicate history records caused solely by Firebase reconnection.

### 5.3 Manual Request Validation

ESP32 must validate all incoming manual requests.

Rules:

- Reject requests that attempt to open both valves simultaneously.
- Reject any request to open a valve while the system is in DELAY.
- Never allow Flutter to bypass local DELAY enforcement.
- Do not execute malformed or incomplete requests.
- Record or acknowledge the result of processed requests.
- ESP32 remains the authority for physical actuation.

The complete manual override policy for STORE and REJECT must be defined separately before implementation.

### 5.4 Authentication and Security

- Use authenticated Firebase access.
- Keep ESP32 and Flutter credentials appropriately separated.
- Do not store administrator or service-account private keys in firmware.
- Configure database rules to prevent unauthorized writes.
- Flutter users must not be granted unrestricted write access to valve command paths.

---

## 6. Software Technology Stack

| Component | Technology |
|---|---|
| Microcontroller firmware | C++ |
| Firmware development | Arduino IDE |
| Microcontroller | ESP32 |
| Mobile application | Flutter |
| Programming language | Dart |
| Database | Firebase Realtime Database |
| Machine learning development | Python |
| Version control | Git and GitHub |

### 6.1 Firmware

The firmware handles:

- Sensor initialization and acquisition.
- Sensor calibration and validation.
- Data processing.
- Anomaly screening.
- Decision generation.
- Relay and valve control.
- Firebase communication.
- Manual request validation.
- Local safe-state enforcement.

### 6.2 Mobile Application

Flutter is used for Android application development.

The mobile application must display the values and statuses received from Firebase. It must not independently determine physical valve output levels.

### 6.3 Machine Learning Environment

Python is used for:

- Dataset preparation.
- Data analysis.
- Model training.
- Model evaluation.
- Parameter optimization.

Deployment of trained models to ESP32 has not yet been finalized. Do not assume that the full Python model runs directly on ESP32.

---

## 7. Data Processing and Decision Methods

The planned processing pipeline includes:

1. Sensor acquisition.
2. Data validation.
3. Adaptive baseline calculation.
4. Threshold and Rate of Change screening.
5. Anomaly detection.
6. Sensor fusion.
7. Classification.
8. Confidence calculation.
9. Decision generation.

### 7.1 EWMA Adaptive Baseline

Exponentially Weighted Moving Average (EWMA) is planned to maintain an adaptive baseline for sensor readings.

The smoothing parameter and initialization strategy must be determined through experiments.

### 7.2 Threshold and Rate of Change

Threshold screening checks whether measurements exceed configured boundaries.

Rate of Change screening detects sudden changes between consecutive readings.

Threshold values and acceptable rates of change must be supported by appropriate references, calibration, and experimental data.

### 7.3 Isolation Forest

Isolation Forest is planned as an unsupervised anomaly detection method.

Its purpose is to identify potentially abnormal measurement patterns.

Training parameters and evaluation must be documented after dataset collection.

### 7.4 Random Forest

Random Forest is planned as a classification method.

The classification dataset must be labeled using an appropriate and documented water-quality decision reference.

Do not invent training results or claim a trained model is available before implementation and evaluation.

### 7.5 Weighted Sensor Fusion

Sensor fusion is planned to combine information from multiple sensors.

Sensor weights must be determined using justified methodology and experimental evaluation.

### 7.6 Confidence Score

The system plans to calculate a confidence score to describe the reliability of the generated decision.

The calculation and decision boundaries remain to be defined.

### 7.7 Decision Engine

The Decision Engine produces one of:

- `STORE`
- `DELAY`
- `REJECT`

The Engine must ensure that the generated decision is consistent with the required valve mapping in Section 4.

The treatment of sensor faults, missing data, and low-confidence classifications must be specified and tested before deployment. Do not silently treat every sensor fault as REJECT without a documented policy.

---

## 8. Repository Structure

Expected repository structure:

```text
adaptive-water-sensor/
│
├── README.md
├── tech_spec.md
│
├── firmware/
│   └── esp32/
│
└── mobile/
    └── adaptive_water_sensor_flutter/
```

The firmware and Flutter application are maintained in the same GitHub repository but developed as separate components.

---

## 9. Development Phases

### Phase 1 — Hardware Verification

- Identify and verify both solenoid valves.
- Verify relay trigger polarity.
- Verify relay input compatibility with ESP32 3.3V GPIO.
- Verify relay power and jumper configuration.
- Confirm valve coil current and power supply capacity.
- Determine GPIO assignments.
- Finalize safe wiring.

### Phase 2 — Sensor Integration

- Connect the pH sensor.
- Connect the turbidity sensor.
- Connect the TDS sensor.
- Connect the DS18B20 temperature sensor.
- Verify voltage levels.
- Calibrate sensors.
- Test sensor readings.

### Phase 3 — Basic Firmware

- Initialize sensors.
- Read and validate measurements.
- Implement measurement timestamps.
- Implement local valve control.
- Test STORE, REJECT, and DELAY logic.

### Phase 4 — Firebase Integration

- Create Firebase project and Realtime Database.
- Configure ESP32 authentication.
- Upload latest measurements.
- Upload history records.
- Publish decision and valve command states.
- Implement manual request processing.

### Phase 5 — Flutter Development

- Configure Firebase in Flutter.
- Display latest measurements.
- Display measurement history.
- Display decision status and reason.
- Display commanded valve states.
- Implement manual request interface.

### Phase 6 — Data Collection and Machine Learning

- Collect measurement data.
- Prepare and label the dataset.
- Implement EWMA.
- Implement threshold and Rate of Change screening.
- Train and evaluate Isolation Forest.
- Train and evaluate Random Forest.
- Implement sensor fusion.
- Evaluate confidence score and decision logic.

### Phase 7 — System Integration and Evaluation

- Integrate firmware, Firebase, and Flutter.
- Test automatic valve control.
- Test DELAY enforcement during Firebase disconnection.
- Test manual request validation.
- Test sensor fault scenarios.
- Evaluate decision accuracy and system reliability.
- Document experimental results.

---

## 10. Testing Requirements

### 10.1 Valve Control Tests

| Test | Expected Result |
|---|---|
| STORE | Valve 1 OPEN, Valve 2 CLOSED |
| REJECT | Valve 1 CLOSED, Valve 2 OPEN |
| DELAY | Both valves CLOSED |
| STORE to REJECT | Close Valve 1 before opening Valve 2 |
| REJECT to STORE | Close Valve 2 before opening Valve 1 |
| DELAY during STORE | Both valves commanded CLOSED |
| DELAY during REJECT | Both valves commanded CLOSED |

### 10.2 Communication Tests

| Test | Expected Result |
|---|---|
| Firebase connected | Sensor data and control status synchronized |
| Firebase disconnected during DELAY | Both valves remain locally commanded CLOSED |
| Firebase reconnects | Data synchronization resumes without duplicate history caused solely by reconnect |
| Invalid manual request | Request rejected by ESP32 |
| Manual open request during DELAY | Request rejected |

### 10.3 Hardware Verification Tests

Before final operation:

- Confirm the physical valve's normal position.
- Confirm relay active polarity.
- Confirm relay input compatibility with ESP32 GPIO.
- Confirm the relay contact configuration.
- Confirm the actual supply voltage.
- Confirm valve current and relay contact capacity.
- Confirm startup behavior.
- Confirm that both valves cannot be intentionally opened simultaneously.

---

## 11. Current Hardware Verification Status

The following status reflects the components identified from photographs and the current design assumptions.

| Item | Status |
|---|---|
| ESP32 Dev Module | Selected |
| pH sensor | Selected |
| Turbidity sensor | Selected |
| Gravity TDS sensor | Selected |
| DS18B20 | Selected |
| 4-channel relay module | Identified from PCB and relay markings |
| Relay coil voltage | 12V DC, identified from relay marking |
| Relay trigger polarity | Not verified |
| ESP32 3.3V input compatibility | Not verified |
| Relay JD-VCC/VCC configuration | Identified, electrical configuration not verified |
| Valve 1 model | 2W-025-08 |
| Valve 2 model | 2W-025-08 |
| Valve rated voltage | 12V DC |
| Valve type | NC assumed; physical behavior not verified |
| Valve coil current | Not yet confirmed |
| GPIO assignments | Pending |
| Final wiring | Pending hardware verification |

### 11.1 Provisional Assumptions

The current implementation may use these assumptions as a starting point:

1. Both 2W-025-08 valves are treated as Normally Closed.
2. Applying 12V DC to a valve coil opens the valve.
3. Removing coil power closes the valve.
4. Relay K1 controls Valve 1.
5. Relay K2 controls Valve 2.
6. K3 and K4 remain unused.
7. Relay trigger polarity is not assumed.
8. ESP32 GPIO compatibility is not assumed until verified.

These assumptions must remain clearly documented in firmware comments and hardware documentation until verified.

If a physical test or manufacturer specification contradicts an assumption, update the relevant hardware configuration and control mapping rather than forcing the hardware to follow an incorrect assumption.

---

## 12. Technical Constraints and Implementation Rules

1. ESP32 is the authority for physical actuator control.
2. Flutter must not write directly to valve command paths.
3. DELAY always commands both valves CLOSED locally.
4. DELAY enforcement must not depend on Firebase connectivity.
5. Both valves must never be intentionally commanded OPEN simultaneously.
6. Valve logical states must be separated from GPIO electrical levels.
7. Relay trigger polarity must be configurable and verified.
8. Do not assume relay OFF always means valve CLOSED without checking valve type.
9. Do not connect 12V directly to ESP32 GPIO or low-voltage pins.
10. Do not connect sensor outputs exceeding the ESP32 ADC input range.
11. Do not invent calibration values, thresholds, sensor weights, model accuracy, or experimental results.
12. All unverified hardware properties must remain documented as provisional.
13. Update this specification when hardware verification or experimental results change the design.

---

## 13. Change Log

### 2026-11-28 — Hardware Identification Update

- Identified both solenoid valves as model 2W-025-08, DC 12V, 1/4 inch.
- Both valves have matching visible model labels.
- Updated the provisional valve type to Normally Closed (NC), pending physical verification.
- Identified the relay markings as Songle SRD-12VDC-SL-C.
- Confirmed the relay coil rating is 12V DC from its marking.
- Identified the four-channel relay board's optocouplers and control pins.
- Documented the JD-VCC/VCC jumper.
- Kept relay trigger polarity and ESP32 3.3V input compatibility unverified.
- Preserved the established STORE, REJECT, and DELAY valve behavior.
- Kept final GPIO assignments and wiring pending hardware verification.
