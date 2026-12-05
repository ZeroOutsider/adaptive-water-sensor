# AquaSense mobile app

AquaSense shows live sensor readings, history, and STORE / REJECT / DELAY valve controls directly from Firebase. No login is required. Android Firebase settings come from `android/app/google-services.json`.

## Setup

1. Publish `database.rules.json` in Firebase Console under Realtime Database → Rules.
2. Run `flutter pub get` and `flutter run`.

The rules grant public read/write access only to `/devices/AWS-ESP32-01`. Anyone who can reach this database can read or overwrite its data and send valve commands. Do not store personal or confidential data under this path.

The app reads `/devices/AWS-ESP32-01/telemetry/latest`, `/devices/AWS-ESP32-01/telemetry/history`, and `/devices/AWS-ESP32-01/status/lastSeen`; valve commands are written to `/devices/AWS-ESP32-01/commands/valveMode`.
