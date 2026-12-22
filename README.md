# nag-firmware

Minimal ESP32-C6 firmware for a NAG puck: BLE Wi-Fi provisioning (matches `nag-app`), HX711 load-cell reading, lifted /
set-down detection, and event upload to `nag-backend` with the per-device token. USB powered; no battery or sleep logic yet.

## License

- **Code** (source, firmware, scripts, config) is licensed under the [PolyForm Noncommercial License 1.0.0](LICENSE).
- **Documentation and design files** (READMEs, ARCHITECTURE.md, SUMMARY.md, DECISIONS.md, diagrams, hardware/3D-printable designs) are licensed under [CC BY-NC-SA 4.0](LICENSE-docs).

You may use, study, remix and share this for non-commercial purposes. Commercial use is not permitted: you may not sell it or build a commercial product from it. To ask about anything else, contact the repository owner.

> ## ⚠ Untested on hardware
> This environment has no ESP32 toolchain and no board. **The firmware has never been compiled for the ESP32-C6 and never run on a
> device.** Only `src/lift_detector.h` (pure C++) is tested – on a PC, with synthetic readings. Expect to fix compile errors and
> tune thresholds on first build. Treat everything else as a careful first draft.

## Hardware
ESP32-C6-DevKitC-1 · load cell + HX711 (DOUT → GPIO4, SCK → GPIO5; see `src/config.h`) · USB power. BOOT button = GPIO9.

## Build / flash (PlatformIO)
```bash
pio run -e esp32-c6 -t upload && pio device monitor
```
Uses the pioarduino platform (Arduino-ESP32 3.x), NimBLE-Arduino 2.x, ArduinoJson 7, bogde/HX711.

## Host test of the lift detector (works today)
```bash
g++ -std=c++17 -Wall -I src test/test_lift_detector.cpp -o /tmp/ld && /tmp/ld     # prints "ok"
```

## First-time setup
1. Flash. Open the serial monitor (115200). With the platform **empty** type `tare`; put a known weight on and type `cal 100` (grams). Saved to flash.
2. Provision from `nag-app` → "Add a puck". A puck with no saved Wi-Fi (or one that cannot join it, or with BOOT held 3 s at power-up) advertises over BLE as `NAG-XXXX`.
3. Other serial commands: `w` (print weight), `reset` (forget Wi-Fi + token, re-enter provisioning).

## Behaviour
* Samples at 10 Hz. `lifted` is sent (with the weight it had) when the reading falls below 50 % of the stable weight; `set_down` is
  sent (with the new stable weight) when a stable reading returns. The backend uses the two weights to check "came back lighter".
* A `weight` heartbeat every 60 s keeps the puck "online" server-side.
* Events are queued (50) with timestamps (SNTP) and retried, so a Wi-Fi drop doesn't lose lifts; backend accepts `occurred_at`.
* `POST {server}/v1/device/events` with `Authorization: Bearer <device token>`; body `{"events":[{"type","weight_g","occurred_at"}]}`.

## Known gaps
* HTTPS currently skips certificate verification (`events.cpp` TODO); use a plain LAN `http://` server or add your CA.
* BLE provisioning is open to anyone in radio range while the puck is in provisioning mode (no proof-of-possession code yet).
* No OTA, no battery/sleep, no tare drift compensation, thresholds are guesses.
