# Adaptive Water Sensor

An ESP32-based adaptive water quality monitoring system that monitors pH, turbidity, Total Dissolved Solids (TDS), and water temperature. The system integrates anomaly-filtered adaptive baseline modelling (EWMA), noise-adaptive tolerance bands, Rate of Change (RoC) anomaly screening, and automated decision-making to support water quality monitoring and water flow control.

## Project Overview

Adaptive Water Sensor is an Internet of Things (IoT) project designed to monitor water quality through multiple sensors and evaluate measurement data using hard safety limits combined with lightweight, on-device adaptive baseline and stability logic.

The system uses an ESP32 as its main microcontroller to collect sensor readings, process data, communicate with Firebase Realtime Database, and control two solenoid valves through a relay module.

A Flutter-based Android application provides real-time monitoring, historical data visualization, and remote control.

## Key Features

- **Multi-Sensor Monitoring:** Measures pH, turbidity, TDS, and water temperature.
- **Anomaly-Filtered Adaptive Baseline:** Updates per-sensor EWMA baselines and running deviations only on clean `STORE` samples.
- **RoC & Baseline Deviation Screening:** Detects sudden signal spikes and shifts relative to the learned baseline, holding flow in `DELAY` until stable.
- **Noise-Adaptive Tolerance & Hard Safety Limits:** Widens boundary `DELAY` margins when sensor variance rises while keeping hard `REJECT` limits fixed.
- **Stability Confirmation (Anti-Chattering):** Requires consecutive consistent samples before transitioning into `STORE` or `REJECT`.
- **Automated Decision-Making:** Implements STORE, DELAY, and REJECT decision modes.
- **Automated Valve Control:** Controls two 12V solenoid valves using a 4-channel relay module.
- **Cloud Integration:** Uses Firebase Realtime Database for data storage and communication.
- **Mobile Application:** Provides an Android monitoring and control interface using Flutter.

## Hardware Components

| Component | Quantity | Description |
|---|---:|---|
| ESP32 Dev Module | 1 | Main microcontroller |
| E-201-C pH Probe + PH-4502C | 1 | pH measurement |
| Optical Turbidity Sensor | 1 | Water turbidity measurement |
| Gravity Analog TDS Sensor (SEN0244) | 1 | Total Dissolved Solids measurement |
| DS18B20 Waterproof | 1 | Water temperature measurement |
| 12V 4-Channel Relay Module | 1 | Solenoid valve control |
| 12V Solenoid Valve (1/4 inch) | 2 | Water flow control |

## pH Sensor Calibration

The current ESP32 firmware uses the E-201-C probe with the PH-4502C interface supplied at **3.3 V**, with its analog output connected to **GPIO34**. The ADC is configured for 12-bit resolution and `ADC_11db` attenuation; each pH reading averages 100 ADC samples before conversion.

The initial two-point calibration uses buffer pH 4.01 (average ADC 2736.58) and pH 6.86 (average ADC 2120.19):

```text
pH = 16.66318 - (0.00462373 × average ADC)
```

The supplied validation results were pH 4.01 → 4.016 (difference +0.006) and pH 6.86 → 6.874 (difference +0.014). The firmware decision band is pH 6.5-8.5; values outside it select `DELAY`. Readings above pH 6.86 are extrapolated from the supplied buffers and should be verified with an alkaline buffer before relying on them. ADC rail readings are reported as unavailable. See [tech_spec.md](./tech_spec.md) and [firmware/esp32/README.md](./firmware/esp32/README.md) for implementation details.

## Turbidity Baseline Decision

For the current ESP32 serial firmware, the turbidity sensor is read on GPIO 35 using the average of 32 ADC samples. The clear-water reference is set to **1092 ADC counts**, based on the current sensor and test setup. Initial cloudy-water readings were approximately **914–942 counts**; readings below **1000** have corresponded to cloudy samples in these tests.

The firmware reports relative change using:

```text
change (%) = (current ADC - 1092) / 1092 * 100
```

The current control rule selects `DELAY` when the relative change is below -10%; values at or above -10%, including any positive value, pass the turbidity check. This empirical threshold is specific to the current sensor, wiring, and measurement position; it is not an NTU calibration or a drinking-water safety measure. Readings with the sensor out of water (observed around 800–900) or with its optical path blocked (observed as 0) are not valid water turbidity measurements. Keep the sensor immersed at a consistent depth and orientation without touching the container or other objects.

The relative comparison now gates valve decisions, but pH, TDS, and temperature checks still apply. The turbidity percentage is a change in ADC signal, not a percent change in water clarity.

### Relay Configuration

The system uses one 12V 4-channel relay module.

- Channel 1: Solenoid Valve 1 (in use).
- Channel 2: Solenoid Valve 2 (in use).
- Channel 3: Reserved for future development.
- Channel 4: Reserved for future development.

## Power Supply

The current prototype uses two separate power sources without a DC-DC buck converter.

| Power Source | Voltage | Connected Components |
|---|---:|---|
| USB Micro | 5V | ESP32 and sensor power distribution according to sensor requirements |
| DC Power Supply | 12V | Relay module and two solenoid valves |

The two power sources are kept separate. Signal connections between the ESP32 and relay module follow the electrical requirements of the relay module.

## System Architecture

The system consists of the following main stages:

1. **Sensor Data Acquisition:** Collects pH, turbidity, TDS, and temperature readings.
2. **Calibration & Compensation:** Applies two-point pH calibration with temperature compensation, temperature-compensated TDS conversion, and empirical turbidity KAL calculation.
3. **Sensor Validation & Hard Limits:** Checks for disconnected sensors, ADC rail readings, calibration ranges, and hard `REJECT` boundaries.
4. **Adaptive Baseline & Anomaly Screening:** Evaluates Rate of Change (RoC), noise-adaptive tolerance bands, and deviation from the anomaly-filtered EWMA baseline.
5. **Confirmation & Decision Engine:** Applies consecutive sample confirmation to select STORE, DELAY, or REJECT without relay chattering.
6. **Cloud Communication:** Sends measurement data and receives control commands via Firebase Realtime Database.
7. **Automated Control:** Controls the solenoid valves through the relay module with a break-before-make interlock.
8. **Mobile Monitoring:** Displays monitoring information through the Flutter Android application.

## Decision Methods

| Method | Function |
|---|---|
| Calibration & Compensation | Converts raw ADC readings with DS18B20 temperature compensation |
| Hard Safety Limits | Enforces fixed outer boundaries so slow drift cannot bypass `REJECT` |
| Anomaly-Filtered EWMA | Tracks normal water baseline and running deviation only on clean samples |
| Rate of Change & Deviation | Flags sudden jumps or shifts relative to the learned baseline as `DELAY` |
| Noise-Adaptive Tolerance | Widens inner `DELAY` caution bands when running sensor variance increases |
| Confirmation Hysteresis | Requires consecutive consistent samples before entering `STORE` or `REJECT` |
| Decision Engine | Determines STORE, DELAY, or REJECT decisions |

## Firebase Realtime Database

Firebase Realtime Database is used to store sensor readings, historical records, and valve control commands.

Proposed database structure:

```text
AdaptiveWaterSensor/
│
├── latest/
│   ├── pH
│   ├── turbidity
│   ├── tds
│   ├── temperature
│   └── timestamp
│
├── history/
│   ├── record_1/
│   │   ├── pH
│   │   ├── turbidity
│   │   ├── tds
│   │   ├── temperature
│   │   └── timestamp
│   │
│   └── record_2/
│       └── ...
│
└── control/
    ├── valve_1
    └── valve_2
```

- `latest`: Stores the most recent sensor readings.
- `history`: Stores historical sensor measurements for analysis and visualization.
- `control`: Stores valve control commands.

## Software & Technologies

- **Arduino IDE / C++** – ESP32 firmware development.
- **Firebase Realtime Database** – Cloud data storage and communication.
- **Flutter / Dart** – Android application development.

## Development Status

**Status: Under Development**

The project is being developed progressively through the following stages:

- [ ] Hardware integration and sensor calibration.
- [ ] ESP32 firmware development.
- [ ] Sensor data acquisition and testing.
- [ ] Firebase Realtime Database integration.
- [ ] Historical data collection and validation.
- [ ] Rule-based decision logic and fault handling.
- [ ] Automated relay and solenoid valve control.
- [ ] Flutter Android application development.
- [ ] Full system integration and testing.

## Research Reference

This project is inspired by the following research:

Aggarwal, A., Khajuria, K., Jha, A., & Sinha, J. K. (2026). Adaptive multi-sensor water quality monitoring system with anomaly-filtered baseline modelling and autonomous decision control. *Journal of Water Process Engineering, 92*, 110769.

**DOI:** https://doi.org/10.1016/j.jwpe.2026.110769

The research provides a methodological reference for multi-sensor water quality monitoring and autonomous decision-making.

The hardware configuration and implementation are adapted to the available components and requirements of this project.

---

*Adaptive Water Sensor — An IoT-based approach to adaptive water quality monitoring and automated control.*
