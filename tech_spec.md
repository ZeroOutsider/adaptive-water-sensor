# Technical Specification — Adaptive Water Sensor

**Project Name:** Adaptive Water Sensor  
**Project Type:** Internet of Things (IoT)  
**Platform:** ESP32 + Flutter + Firebase  
**Document Type:** Technical Specification for AI Coding Agents  
**Status:** Initial Development

---

## 1. Project Overview

Adaptive Water Sensor is an ESP32-based water quality monitoring and adaptive control system.

The system monitors four water quality parameters:

- pH
- Turbidity
- Total Dissolved Solids (TDS)
- Water Temperature

The collected sensor readings are processed to identify abnormal measurements and evaluate water quality conditions.

The system is designed to integrate adaptive baseline modeling, anomaly detection, machine learning, sensor fusion, and automated decision-making.

A Flutter Android application provides real-time monitoring and access to historical sensor data. Firebase Realtime Database acts as the communication layer between the ESP32 device and the mobile application.

The system also controls two 12V solenoid valves based on the decision-making process.

### 1.1 Main Objectives

1. Monitor water quality using multiple sensors.
2. Collect and store sensor measurements.
3. Detect abnormal sensor readings and potential water quality anomalies.
4. Apply adaptive algorithms and machine learning for data analysis.
5. Make automated decisions based on sensor conditions.
6. Control water flow through two solenoid valves.
7. Display real-time and historical information through a Flutter application.

---

## 2. System Architecture

The system consists of three primary components:

1. ESP32 Hardware and Firmware
2. Firebase Realtime Database
3. Flutter Android Application

### 2.1 Architecture Overview

```text
+--------------------------------------+
|              WATER SENSORS           |
|                                      |
|  pH | Turbidity | TDS | Temperature  |
+------------------+-------------------+
                   |
                   v
+--------------------------------------+
|               ESP32                  |
|                                      |
|  1. Sensor Data Acquisition           |
|  2. Data Validation                   |
|  3. Adaptive Baseline Modeling        |
|  4. Anomaly Detection                 |
|  5. Sensor Fusion                     |
|  6. Decision Engine                   |
|  7. Relay and Valve Control           |
+------------------+-------------------+
                   |
                   | Wi-Fi
                   v
+--------------------------------------+
|       Firebase Realtime Database     |
|                                      |
|  latest/                             |
|  history/                            |
|  control/                            |
+------------------+-------------------+
                   |
                   | Internet
                   v
+--------------------------------------+
|        Flutter Android Application   |
|                                      |
|  1. Real-Time Monitoring              |
|  2. Historical Measurements           |
|  3. Water Quality Status              |
|  4. System Control Status             |
+--------------------------------------+
```

### 2.2 Component Responsibilities

| Component | Responsibility |
|---|---|
| ESP32 | Sensor acquisition, local processing, decision-making, and valve control |
| Sensors | Measure water quality parameters |
| Relay Module | Switch the 12V solenoid valves |
| Firebase | Store measurements and synchronize system data |
| Flutter | Display monitoring data and system status |

The ESP32 must remain responsible for physical valve control. The mobile application must not directly control relay GPIO pins.

---

## 3. Hardware Specification

### 3.1 Main Hardware Components

| Component | Model / Type | Quantity |
|---|---|---:|
| Microcontroller | ESP32 Dev Module | 1 |
| pH Sensor | E-201-C BNC Probe | 1 |
| pH Interface | PH-4502C Analog Interface | 1 |
| Turbidity Sensor | Analog Optical Turbidity Sensor | 1 |
| TDS Sensor | Gravity Analog TDS Sensor SEN0244 | 1 |
| Temperature Sensor | Waterproof DS18B20 | 1 |
| Relay Module | 12V 4-Channel Relay Module | 1 |
| Solenoid Valve | 12V, 1/4-inch | 2 |
| Power Supply | 12V DC Power Supply | 1 |

### 3.2 Relay Channel Allocation

Only two relay channels are initially used.

| Relay Channel | Connected Device | Purpose |
|---|---|---|
| CH1 | Solenoid Valve 1 | Water flow control |
| CH2 | Solenoid Valve 2 | Water flow control |
| CH3 | Unused | Reserved |
| CH4 | Unused | Reserved |

CH3 and CH4 must not be assigned additional functions without explicit project requirements.

### 3.3 Power Architecture

The system currently uses two separate power sources.

**Power Source 1 — ESP32**

- USB Micro-B 5V power supply.
- Powers the ESP32 development board.
- Sensors receive power according to their respective voltage requirements.

**Power Source 2 — Actuator System**

- 12V DC power supply.
- Powers the 12V relay module.
- Supplies power to the two 12V solenoid valves through relay contacts.

**Important Electrical Constraints:**

- Do not connect the 12V positive supply directly to ESP32 pins.
- Do not connect 12V to sensor analog outputs or ESP32 ADC pins.
- Verify sensor output voltage before connecting analog signals to the ESP32.
- ESP32 GPIO and ADC pins must remain within their electrical limits.
- Check whether the relay input circuit requires a common ground reference with the ESP32.
- Never connect the 5V and 12V positive rails together.
- Verify relay contact ratings and solenoid current requirements.
- Do not assume that the relay module is active-HIGH or active-LOW. Verify its actual behavior before implementation.
- Do not add a buck converter unless the hardware design is explicitly revised.

### 3.4 Sensor Interface Considerations

**pH Sensor**

- Probe: E-201-C.
- Interface: PH-4502C.
- Output: Analog voltage.
- Requires calibration before pH measurements can be considered reliable.

**Turbidity Sensor**

- Analog optical sensor.
- Output: Analog voltage.
- Requires calibration and an appropriate conversion method to obtain meaningful turbidity measurements.

**TDS Sensor**

- Model: Gravity Analog TDS Sensor SEN0244.
- Output: Analog voltage.
- TDS calculation should consider temperature compensation where applicable.

**Temperature Sensor**

- Model: Waterproof DS18B20.
- Digital OneWire communication.
- Typically requires a 4.7 kΩ pull-up resistor between the data line and its supply voltage.

Do not invent GPIO pin assignments. Ask for the confirmed wiring diagram or hardware pin allocation before implementing final pin definitions.

---

## 4. Software Technology Stack

| Layer | Technology |
|---|---|
| ESP32 Firmware | C++ |
| Firmware Development Environment | Arduino IDE |
| Mobile Application | Flutter |
| Mobile Programming Language | Dart |
| Backend / Data Storage | Firebase Realtime Database |
| Wireless Communication | Wi-Fi |
| Machine Learning Development | Python |
| Version Control | Git and GitHub |

### 4.1 Development Boundaries

- The mobile application is Android-focused.
- Flutter is used for the mobile application only.
- No web dashboard is included in the current project scope.
- Firebase Realtime Database is the primary data synchronization service.
- ESP32 performs physical actuator control.
- Python may be used for dataset processing, model training, and evaluation.
- Do not introduce Laravel, Node.js backend services, or additional databases unless explicitly requested.

---

## 5. Firebase Realtime Database Structure

The initial database structure is:

```json
{
  "AdaptiveWaterSensor": {
    "latest": {
      "pH": 7.0,
      "turbidity": 10.0,
      "tds": 150.0,
      "temperature": 25.0,
      "timestamp": 0
    },
    "history": {
      "record_1": {
        "pH": 7.0,
        "turbidity": 10.0,
        "tds": 150.0,
        "temperature": 25.0,
        "timestamp": 0
      }
    },
    "control": {
      "valve_1": false,
      "valve_2": false
    }
  }
}
```

The numerical values above are illustrative examples, not actual sensor measurements or approved water quality thresholds.

### 5.1 Database Responsibilities

**latest/**

Stores the most recent sensor measurements.

The ESP32 updates this node whenever a new valid measurement is published.

**history/**

Stores timestamped measurement records.

Each record should have a unique key to prevent previous measurements from being overwritten.

**control/**

Stores the commanded state of each solenoid valve.

- `true`: Open command.
- `false`: Close command.

The stored command represents the requested valve state, not verified physical valve feedback.

### 5.2 Data Consistency

- Use consistent parameter names across firmware, Firebase, and Flutter.
- Use numeric values for sensor measurements.
- Use Unix timestamps in milliseconds unless another format is explicitly agreed upon.
- Handle missing, null, invalid, and disconnected data safely.
- Do not display fabricated sensor values when Firebase data is unavailable.
- Avoid creating duplicate history records during network reconnection.

---

## 6. Firmware Specification

The ESP32 firmware is responsible for sensor acquisition, data processing, decision-making, database communication, and valve control.

### 6.1 Main Firmware Responsibilities

1. Initialize hardware and sensor interfaces.
2. Connect to Wi-Fi.
3. Read all sensors.
4. Validate sensor measurements.
5. Convert raw sensor readings into meaningful measurement values.
6. Execute the data processing pipeline.
7. Determine the system decision.
8. Control the solenoid valves.
9. Publish measurements to Firebase.
10. Handle errors and connection failures.

### 6.2 Recommended Processing Pipeline

```text
START
  |
  v
Initialize ESP32 and Sensors
  |
  v
Connect to Wi-Fi
  |
  v
Read Sensor Measurements
  |
  v
Validate Sensor Data
  |
  v
Adaptive Baseline Modeling
  |
  v
Anomaly Detection
  |
  v
Sensor Fusion
  |
  v
Decision Engine
  |
  +---------------------------+
  |                           |
  v                           v
Control Solenoid Valves    Publish Data
  |                           |
  +-------------+-------------+
                |
                v
          Repeat Cycle
```

### 6.3 Sensor Data Validation

Before processing measurements:

- Check whether sensor readings are available.
- Detect invalid or out-of-range raw values.
- Handle disconnected sensors.
- Prevent invalid readings from being treated as normal water measurements.
- Avoid using uncalibrated sensor conversions as verified measurements.

### 6.4 Adaptive Baseline Modeling

The system is intended to use Exponentially Weighted Moving Average (EWMA) for adaptive baseline modeling.

EWMA is used to maintain a baseline that can gradually adapt to changes in measurement behavior.

The baseline should not be updated indiscriminately using anomalous or invalid readings.

### 6.5 Anomaly Detection

The planned anomaly detection methods include:

- Threshold-based detection.
- Rate of Change (RoC).
- Isolation Forest.

Each method has a different purpose:

| Method | Purpose |
|---|---|
| Threshold Detection | Identify readings outside configured limits |
| Rate of Change | Detect unusually rapid measurement changes |
| Isolation Forest | Identify multivariate anomalous patterns |

Threshold values must be configurable and should not be invented by the coding agent.

### 6.6 Machine Learning

The planned machine learning algorithm is Random Forest.

Its intended purpose is to classify water quality conditions using sensor measurements and extracted features.

Implementation requirements:

- Training data must be documented.
- Feature names and data types must remain consistent.
- Training and testing data must be separated appropriately.
- Evaluation metrics must be recorded.
- The model must not be considered validated without experimental evaluation.

The ESP32 deployment method for the trained model has not yet been finalized.

Do not assume that a Python model can run directly on the ESP32 without an appropriate deployment strategy.

### 6.7 Sensor Fusion

Sensor fusion combines information from multiple sensors to evaluate overall water quality conditions.

The planned approach uses weighted sensor fusion.

The agent must not invent sensor weights or claim that all parameters have equal importance.

Weights and fusion rules must be documented and configurable.

### 6.8 Decision Engine

The planned decision engine uses three primary outcomes:

| Decision | Meaning |
|---|---|
| STORE | Accept and store valid measurements |
| DELAY | Delay the decision because the measurements require further evaluation |
| REJECT | Reject invalid or unreliable measurements |

The exact conditions for each outcome must be explicitly defined before final implementation.

The valve control logic must be based on the approved decision rules.

Do not assume that STORE automatically means opening both valves or that REJECT automatically means opening a particular valve.

### 6.9 Safety Requirements

- Solenoid valves must default to a safe state during ESP32 startup.
- Invalid sensor readings must not trigger unsafe actuator behavior.
- Wi-Fi disconnection must not disable local safety logic.
- Firebase failures must not prevent essential local control.
- Valve states should be initialized explicitly.
- Prevent rapid and repeated relay switching where possible.

---

## 7. Flutter Application Specification

The Flutter application is the primary user interface for monitoring the system.

### 7.1 Main Features

1. Real-time sensor monitoring.
2. Display pH measurements.
3. Display turbidity measurements.
4. Display TDS measurements.
5. Display water temperature.
6. Display water quality status.
7. Display historical measurements.
8. Display system and valve command status.
9. Display Firebase connection or data availability status.

### 7.2 Application Requirements

- Use Dart and Flutter.
- Use Firebase Realtime Database as the data source.
- Keep the UI responsive when data is loading.
- Handle missing and unavailable database values.
- Separate UI components from data access logic.
- Avoid placing all application logic inside a single widget.
- Use reusable widgets for sensor cards and status indicators.
- Do not fabricate readings when the device is disconnected.

### 7.3 Suggested Application Organization

```text
mobile/
└── adaptive_water_sensor_flutter/
    ├── android/
    ├── ios/
    ├── lib/
    │   ├── main.dart
    │   ├── models/
    │   ├── services/
    │   ├── screens/
    │   ├── widgets/
    │   └── utils/
    ├── test/
    ├── pubspec.yaml
    └── README.md
```

This is a proposed organization. The agent should inspect the existing Flutter project before changing its structure.

Do not delete generated Flutter files without a technical reason.

---

## 8. Repository Structure

The current repository is intended to follow this structure:

```text
adaptive-water-sensor/
│
├── README.md
├── tech_spec.md
├── .gitignore
│
├── firmware/
│   └── esp32/
│
└── mobile/
    └── adaptive_water_sensor_flutter/
        ├── android/
        ├── ios/
        ├── lib/
        ├── test/
        ├── pubspec.yaml
        ├── pubspec.lock
        └── README.md
```

### 8.1 Repository Rules

- ESP32 firmware belongs in `firmware/esp32/`.
- Flutter source code belongs in `mobile/adaptive_water_sensor_flutter/`.
- Root documentation belongs in the repository root.
- Keep the Flutter project's own README.
- Do not create unnecessary directories before they are needed.
- Do not commit generated build files, local IDE settings, or secrets.
- Keep `pubspec.lock` under version control for the Flutter application.

---

## 9. Implementation Roadmap

Development must be performed incrementally.

### Phase 1 — Repository Preparation

- Verify the repository structure.
- Configure the root `.gitignore`.
- Confirm Flutter project integrity.
- Prepare the ESP32 firmware directory.

### Phase 2 — Hardware Testing

Test each sensor independently:

1. pH sensor.
2. Turbidity sensor.
3. TDS sensor.
4. DS18B20 temperature sensor.

Verify sensor output, calibration, and electrical safety before combining sensors.

### Phase 3 — Integrated Firmware

- Combine sensor acquisition.
- Implement data validation.
- Implement measurement conversion.
- Implement periodic measurement cycles.
- Verify stable sensor readings.

### Phase 4 — Firebase Integration

- Configure Firebase Realtime Database.
- Connect ESP32 to Wi-Fi.
- Publish the latest sensor measurements.
- Store historical measurements.
- Test reconnection and failure handling.

### Phase 5 — Flutter Application

- Configure Firebase for Flutter.
- Implement real-time sensor monitoring.
- Implement historical data display.
- Implement system status indicators.
- Test missing and disconnected data handling.

### Phase 6 — Adaptive Processing and Machine Learning

- Collect measurement datasets.
- Develop EWMA baseline modeling.
- Implement threshold and RoC detection.
- Develop Isolation Forest.
- Train and evaluate Random Forest.
- Implement sensor fusion.
- Implement the decision engine.

### Phase 7 — Automated Valve Control

- Verify relay operation.
- Test each solenoid valve independently.
- Implement the approved control rules.
- Test safe startup and failure conditions.
- Verify the complete system.

---

## 10. Instructions for AI Coding Agents

The following rules must be followed throughout development.

### 10.1 General Rules

1. Read this document before modifying the project.
2. Inspect the existing repository and source files before creating new files.
3. Understand the existing implementation before changing it.
4. Follow the current technology stack.
5. Do not introduce unnecessary dependencies.
6. Do not rewrite working code without a clear reason.
7. Keep the implementation modular and maintainable.
8. Explain significant changes and their purpose.
9. Provide complete code when asked to implement a feature.
10. Identify assumptions and unresolved requirements explicitly.

### 10.2 Hardware Rules

- Never invent GPIO pin assignments.
- Never assume sensor calibration values.
- Never assume analog output voltage is safe for the ESP32.
- Never connect 12V directly to ESP32 GPIO or ADC pins.
- Never modify the agreed two-power-source architecture without approval.
- Never assign functions to CH3 or CH4 without approval.
- Ask for the wiring details when required information is missing.

### 10.3 Software Rules

- Maintain consistent Firebase field names.
- Keep the ESP32 responsible for local physical control.
- Keep Flutter responsible for displaying monitoring information.
- Avoid hardcoded credentials and API secrets.
- Handle network errors and missing data.
- Do not generate fake sensor data for production logic.
- Clearly separate test data from real measurements.

### 10.4 Machine Learning Rules

- Do not invent datasets or experimental results.
- Do not claim model accuracy without actual evaluation.
- Clearly distinguish simulated data from real sensor data.
- Document model features and labels.
- Document training and testing procedures.
- Do not deploy a model to ESP32 until the deployment approach is established.

### 10.5 Development Workflow

For every requested task:

1. Inspect relevant files.
2. Explain the implementation plan briefly.
3. Implement only the requested scope.
4. Check for errors.
5. Explain which files were created or modified.
6. Provide the commands needed to test the implementation.
7. Identify any remaining limitations.

Do not implement multiple development phases at once unless explicitly requested.

---

## 11. Unresolved Technical Decisions

The following items require confirmation during development.

| Item | Status |
|---|---|
| ESP32 GPIO pin allocation | Not finalized |
| Sensor calibration coefficients | Not finalized |
| ADC voltage conditioning | Requires verification |
| Measurement sampling interval | Not finalized |
| Water quality thresholds | Not finalized |
| EWMA parameters | Not finalized |
| Isolation Forest configuration | Not finalized |
| Random Forest dataset and labels | Not finalized |
| Model deployment to ESP32 | Not finalized |
| Sensor fusion weights | Not finalized |
| STORE / DELAY / REJECT rules | Not finalized |
| Valve decision mapping | Not finalized |
| Firebase security rules | Not finalized |
| Wi-Fi configuration strategy | Not finalized |

AI agents must not silently decide these parameters.

If a task depends on an unresolved decision, explain the missing information and ask for confirmation when necessary.

---

## 12. Final Development Principle

The primary objective is to build a working, testable, and well-documented Adaptive Water Sensor prototype.

Prioritize the following order:

1. Electrical safety.
2. Reliable sensor measurements.
3. Stable ESP32 firmware.
4. Reliable Firebase communication.
5. Functional Flutter monitoring.
6. Validated anomaly detection and machine learning.
7. Safe automated valve control.

Every feature must be implemented and tested incrementally.

**Do not prioritize architectural complexity over a working and experimentally verifiable prototype.**