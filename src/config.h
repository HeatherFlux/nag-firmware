#pragma once
// ---- pins (ESP32-C6-DevKitC-1). Change to match your wiring. ----
#define PIN_HX711_DOUT 4
#define PIN_HX711_SCK  5
#define PIN_BOOT_BUTTON 9   // hold 3 s at power-up to re-enter provisioning

// ---- behaviour ----
#define SAMPLE_INTERVAL_MS   100     // 10 Hz
#define HEARTBEAT_MS         60000   // weight heartbeat (keeps the puck "online")
#define WIFI_JOIN_TIMEOUT_MS 20000
#define EVENT_QUEUE_SIZE     50
#define FW_VERSION "0.1.0"

// ---- BLE provisioning protocol (must match nag-app/src/protocol.ts) ----
#define NAG_SERVICE_UUID   "4e414700-0000-4000-8000-00805f9b34fb"
#define NAG_CHAR_INFO      "4e414701-0000-4000-8000-00805f9b34fb"
#define NAG_CHAR_PROVISION "4e414702-0000-4000-8000-00805f9b34fb"
#define NAG_CHAR_STATUS    "4e414703-0000-4000-8000-00805f9b34fb"
