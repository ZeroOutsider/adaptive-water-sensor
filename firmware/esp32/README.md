# ESP32 Firmware

This sketch reads pH, turbidity, TDS, and DS18B20 temperature, applies the configured rule-based decision limits, controls the storage and drain valves, and exchanges telemetry and commands with Firebase.

## Decisions

- pH and TDS use the validation tolerance bands configured in esp32.ino.
- Turbidity uses the empirical KAL index calibration in the firmware; it is not an NTU conversion.
- Sensor errors, boundary tolerance bands, sudden jumps (Rate of Change), and deviations from the learned baseline select DELAY.
- AUTO decisions combine hard safety limits with an anomaly-filtered EWMA baseline, noise-adaptive tolerance bands, and consecutive confirmation samples before switching valves.
- A one-time choice made while AUTO is in DELAY applies to the current sample; automatic evaluation resumes on the next sample.
- MANUAL mode continues to follow the app's valve command.

## Firebase

The sketch requires a private secrets.h beside esp32.ino with the Wi-Fi and Firebase values described in the repository setup notes. Keep the database secret out of version control and out of the mobile app.

## Hardware

Check sensor output voltage compatibility with ESP32 ADC pins and verify relay polarity and valve wiring before connecting valve loads. Both valves are closed on startup, and relay switching uses a break-before-make interlock.
