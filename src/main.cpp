// NAG puck firmware (ESP32-C6 + HX711 load cell). USB powered; no sleep logic yet.
// UNTESTED ON HARDWARE - see README.
#include <Arduino.h>
#include <HX711.h>
#include <Preferences.h>
#include <WiFi.h>
#include "config.h"
#include "events.h"
#include "lift_detector.h"
#include "provisioning.h"

static HX711 scale;
static LiftDetector detector;
static Credentials creds;
static uint32_t lastSample = 0, lastHeartbeat = 0;

static void loadCalibration() {
  Preferences p; p.begin("nag-cal", true);
  scale.set_offset(p.getLong("offset", 0));
  scale.set_scale(p.getFloat("scale", 420.0f));   // placeholder; calibrate with the serial commands
  p.end();
}
static void saveCalibration() {
  Preferences p; p.begin("nag-cal", false);
  p.putLong("offset", scale.get_offset()); p.putFloat("scale", scale.get_scale());
  p.end();
}

// Serial console (115200): `tare` with an EMPTY platform, then `cal <grams>` with a known weight on it, `reset` to forget Wi-Fi.
static void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n'); line.trim();
  if (line == "tare") { scale.tare(10); saveCalibration(); Serial.println("[nag] tared"); }
  else if (line.startsWith("cal ")) {
    float known = line.substring(4).toFloat();
    if (known > 0) { scale.set_scale(1.0f); long raw = scale.get_units(10); scale.set_scale(raw / known); saveCalibration(); Serial.printf("[nag] scale=%f\n", scale.get_scale()); }
  } else if (line == "reset") { clearCredentials(); Serial.println("[nag] credentials cleared, restarting"); delay(300); ESP.restart(); }
  else if (line == "w") Serial.printf("%.2f g\n", scale.get_units(3));
}

static bool bootButtonHeld(uint32_t ms) {
  pinMode(PIN_BOOT_BUTTON, INPUT_PULLUP);
  uint32_t t0 = millis();
  while (digitalRead(PIN_BOOT_BUTTON) == LOW) { if (millis() - t0 >= ms) return true; delay(20); }
  return false;
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("[nag] boot " FW_VERSION);

  scale.begin(PIN_HX711_DOUT, PIN_HX711_SCK);
  loadCalibration();

  bool force = bootButtonHeld(3000);
  bool have = loadCredentials(creds);
  String reason;
  if (force || !have || !joinWifi(creds, reason, WIFI_JOIN_TIMEOUT_MS)) {
    if (have && !force) Serial.printf("[nag] Wi-Fi join failed (%s) -> provisioning mode\n", reason.c_str());
    runBleProvisioning();     // never returns; restarts after success
  }
  Serial.printf("[nag] online, ip %s, server %s\n", WiFi.localIP().toString().c_str(), creds.server.c_str());
  eventsBegin(creds.server, creds.token);
}

void loop() {
  handleSerial();
  uint32_t now = millis();

  if (WiFi.status() != WL_CONNECTED) {            // simple reconnect; events keep queueing meanwhile
    static uint32_t lastTry = 0;
    if (now - lastTry > 15000) { lastTry = now; WiFi.reconnect(); }
  }

  if (now - lastSample >= SAMPLE_INTERVAL_MS && scale.is_ready()) {
    lastSample = now;
    float g = scale.get_units(1);
    switch (detector.update(g)) {
      case PuckEvent::Lifted:  Serial.printf("[nag] lifted (was %.1f g)\n", detector.baselineG()); eventsPush("lifted", detector.baselineG(), true); eventsFlush(); break;
      case PuckEvent::SetDown: Serial.printf("[nag] set down (%.1f g)\n", detector.stableG());     eventsPush("set_down", detector.stableG(), true);  eventsFlush(); break;
      default: break;
    }
  }

  if (now - lastHeartbeat >= HEARTBEAT_MS) {
    lastHeartbeat = now;
    if (!detector.isLifted()) eventsPush("weight", detector.currentG(), true);
    eventsFlush();
  }
  static uint32_t lastRetry = 0;                   // retry a failed upload every 5 s
  if (now - lastRetry > 5000) { lastRetry = now; eventsFlush(); }
}
