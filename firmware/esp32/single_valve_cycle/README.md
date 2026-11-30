# Single Solenoid Valve Cycle

This standalone ESP32 sketch repeatedly opens one solenoid valve for 5 seconds and closes it for 5 seconds. It uses one relay and does not connect to Wi-Fi or Firebase.

## Upload

Open `single_valve_cycle.ino` in Arduino IDE, select the correct ESP32 board and port, then upload. Open Serial Monitor at 115200 baud to see the commanded state.

## Wiring and configuration

- Connect the relay input to GPIO 25 (`RELAY_PIN`).
- `RELAY_ACTIVE_LOW` defaults to `true`; change it if the relay activates on HIGH.
- `VALVE_OPENS_WHEN_RELAY_ON` defaults to `true` for a normally-closed valve. Set it to `false` for a normally-open valve.
- Open and closed durations are set by `OPEN_DURATION_MS` and `CLOSED_DURATION_MS`.
- Use a suitable external supply for the valve. Never power a solenoid directly from an ESP32 GPIO. Verify relay contact ratings, relay polarity, valve type, and wiring before connecting valve power.

The sketch commands the valve closed on startup. Serial output reflects commanded states, not physical position feedback.
