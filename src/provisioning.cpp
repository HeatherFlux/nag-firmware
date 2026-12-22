// BLE provisioning. Protocol (must match nag-app/src/protocol.ts and ARCHITECTURE.md):
//   service  NAG_SERVICE_UUID
//   INFO       (read)         {"fw":"0.1.0","id":"<mac>"}
//   PROVISION  (write)        {"ssid","password","server","token"}
//   STATUS     (read,notify)  idle | connecting | connected | failed:<reason>
// UNTESTED ON HARDWARE.
#include "provisioning.h"
#include <ArduinoJson.h>
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <WiFi.h>
#include "config.h"

static Preferences prefs;

bool loadCredentials(Credentials& c) {
  prefs.begin("nag", true);
  c.ssid = prefs.getString("ssid", ""); c.password = prefs.getString("pw", "");
  c.server = prefs.getString("server", ""); c.token = prefs.getString("token", "");
  prefs.end();
  return c.valid();
}
void saveCredentials(const Credentials& c) {
  prefs.begin("nag", false);
  prefs.putString("ssid", c.ssid); prefs.putString("pw", c.password);
  prefs.putString("server", c.server); prefs.putString("token", c.token);
  prefs.end();
}
void clearCredentials() { prefs.begin("nag", false); prefs.clear(); prefs.end(); }

bool joinWifi(const Credentials& c, String& reason, uint32_t timeoutMs) {
  WiFi.mode(WIFI_STA);
  WiFi.begin(c.ssid.c_str(), c.password.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) {
    if (WiFi.status() == WL_NO_SSID_AVAIL) { reason = "network not found"; return false; }
    if (WiFi.status() == WL_CONNECT_FAILED) { reason = "bad password"; return false; }
    delay(200);
  }
  if (WiFi.status() == WL_CONNECTED) return true;
  reason = "timeout"; return false;
}

static NimBLECharacteristic* statusChar = nullptr;
static volatile bool pending = false;
static Credentials pendingCreds;

static void setStatus(const String& s) {
  if (!statusChar) return;
  statusChar->setValue((const uint8_t*)s.c_str(), s.length());
  statusChar->notify();
}

class ProvisionCb : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* ch, NimBLEConnInfo& info) override {
    std::string v = ch->getValue();
    JsonDocument doc;
    if (deserializeJson(doc, v) != DeserializationError::Ok) { setStatus("failed:bad payload"); return; }
    pendingCreds.ssid = doc["ssid"].as<String>(); pendingCreds.password = doc["password"] | "";
    pendingCreds.server = doc["server"].as<String>(); pendingCreds.token = doc["token"].as<String>();
    if (!pendingCreds.valid()) { setStatus("failed:missing fields"); return; }
    pending = true;   // handled in the main loop below (don't block the BLE task)
  }
};

void runBleProvisioning() {
  String mac = WiFi.macAddress(); mac.replace(":", "");
  String name = "NAG-" + mac.substring(mac.length() - 4);
  NimBLEDevice::init(name.c_str());
  NimBLEServer* server = NimBLEDevice::createServer();
  NimBLEService* svc = server->createService(NAG_SERVICE_UUID);

  NimBLECharacteristic* info = svc->createCharacteristic(NAG_CHAR_INFO, NIMBLE_PROPERTY::READ);
  String infoJson = String("{\"fw\":\"") + FW_VERSION + "\",\"id\":\"" + mac + "\"}";
  info->setValue((const uint8_t*)infoJson.c_str(), infoJson.length());

  NimBLECharacteristic* prov = svc->createCharacteristic(NAG_CHAR_PROVISION, NIMBLE_PROPERTY::WRITE);
  prov->setCallbacks(new ProvisionCb());

  statusChar = svc->createCharacteristic(NAG_CHAR_STATUS, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  statusChar->setValue("idle");

  svc->start();
  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(NAG_SERVICE_UUID);
  adv->setName(name.c_str());
  adv->start();
  Serial.printf("[nag] provisioning mode, advertising as %s\n", name.c_str());

  for (;;) {
    if (pending) {
      pending = false;
      setStatus("connecting");
      String reason;
      if (joinWifi(pendingCreds, reason, WIFI_JOIN_TIMEOUT_MS)) {
        saveCredentials(pendingCreds);
        setStatus("connected");
        delay(2000);              // let the notification reach the phone
        ESP.restart();
      } else {
        WiFi.disconnect(true);
        setStatus("failed:" + reason);
      }
    }
    delay(100);
  }
}
