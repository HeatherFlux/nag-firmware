// Posts events to nag-backend: POST {server}/v1/device/events, Authorization: Bearer <device token>.
// Events carry occurred_at (once SNTP has the time) so a puck that was offline can upload its backlog.
// UNTESTED ON HARDWARE.
#include "events.h"
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <time.h>
#include "config.h"

static String serverUrl, deviceToken;
static QueuedEvent queue[EVENT_QUEUE_SIZE];
static int qHead = 0, qCount = 0;

void eventsBegin(const String& server, const String& token) {
  serverUrl = server; deviceToken = token;
  configTime(0, 0, "pool.ntp.org", "time.google.com");
}

void eventsPush(const char* type, float weightG, bool hasWeight) {
  if (qCount == EVENT_QUEUE_SIZE) { qHead = (qHead + 1) % EVENT_QUEUE_SIZE; qCount--; }   // drop oldest
  time_t now = time(nullptr);
  queue[(qHead + qCount) % EVENT_QUEUE_SIZE] = { type, weightG, hasWeight, now > 1700000000 ? now : 0 };
  qCount++;
}

bool eventsFlush() {
  if (qCount == 0) return true;
  if (WiFi.status() != WL_CONNECTED) return false;

  JsonDocument doc;
  JsonArray arr = doc["events"].to<JsonArray>();
  int n = qCount > 20 ? 20 : qCount;
  for (int i = 0; i < n; i++) {
    QueuedEvent& e = queue[(qHead + i) % EVENT_QUEUE_SIZE];
    JsonObject o = arr.add<JsonObject>();
    o["type"] = e.type;
    if (e.hasWeight) o["weight_g"] = roundf(e.weightG * 10) / 10;
    if (e.at) { char buf[25]; struct tm t; gmtime_r(&e.at, &t); strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%SZ", &t); o["occurred_at"] = buf; }
  }
  String body; serializeJson(doc, body);

  HTTPClient http;
  WiFiClientSecure secure; WiFiClient plain;
  bool ok = false;
  bool https = serverUrl.startsWith("https://");
  // TODO(owner): https currently skips certificate verification. Pin your server's CA with secure.setCACert(...) before real use.
  if (https) secure.setInsecure();
  if (https ? http.begin(secure, serverUrl + "/v1/device/events") : http.begin(plain, serverUrl + "/v1/device/events")) {
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Authorization", "Bearer " + deviceToken);
    http.setTimeout(8000);
    int code = http.POST(body);
    ok = code >= 200 && code < 300;
    if (code == 401) Serial.println("[nag] server rejected the device token (401). Re-add this puck in the app.");
    else if (!ok) Serial.printf("[nag] post failed: %d\n", code);
    http.end();
  }
  if (ok) { qHead = (qHead + n) % EVENT_QUEUE_SIZE; qCount -= n; }
  return ok && qCount == 0;
}
