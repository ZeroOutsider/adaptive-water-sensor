# AquaSense mobile app

AquaSense shows live sensor readings, history, and STORE / REJECT / DELAY valve controls directly from Firebase. No login is required. Android Firebase app settings come from `android/app/google-services.json`; the Realtime Database URL is explicitly set in `lib/main.dart` so reads and commands use the same regional database as the ESP32.

## Setup

1. Make sure `android/app/google-services.json` belongs to Firebase project `adaptivewatersensor` and matches the Android package `com.example.adaptive_water_sensor`.
2. Create/enable the Realtime Database in the Asia Southeast 1 region, then publish `database.rules.json` in Firebase Console under Realtime Database → Rules.
3. Run `flutter pub get` and `flutter run` from this Flutter project folder.

The rules grant public read/write access only to `/devices/AWS-ESP32-01`. Anyone who can reach this database can read or overwrite its data and send valve commands. Do not store personal or confidential data under this path.

The app reads `/devices/AWS-ESP32-01/telemetry/latest`, `/devices/AWS-ESP32-01/telemetry/history`, and `/devices/AWS-ESP32-01/status/lastSeen`; valve commands are written to `/devices/AWS-ESP32-01/commands/valveMode`. The database URL is `https://adaptivewatersensor-default-rtdb.asia-southeast1.firebasedatabase.app` and is configured explicitly in `lib/main.dart`.

Choose MANUAL in the valve panel to let the app control the ESP32. STORE, REJECT, and DELAY commands stay active until AUTO is selected. In MANUAL, sensor classification does not override the selected valve command. In AUTO, ESP32 sensor rules choose the valve state. The firmware keeps its break-before-make relay interlock in both modes.

When AUTO reports DELAY, the app temporarily requests MANUAL so the user can choose one valve action. The ESP32 applies that choice for one sample, then returns to AUTO. If the automatic result remains DELAY, that episode does not repeatedly prompt until the automatic decision clears or changes.
