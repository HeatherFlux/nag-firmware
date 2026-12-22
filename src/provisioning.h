#pragma once
#include <Arduino.h>

struct Credentials { String ssid, password, server, token; bool valid() const { return ssid.length() && server.length() && token.length(); } };

bool loadCredentials(Credentials& c);
void saveCredentials(const Credentials& c);
void clearCredentials();
// Join Wi-Fi with the credentials; true on success. `reason` set on failure.
bool joinWifi(const Credentials& c, String& reason, uint32_t timeoutMs);
// Start BLE provisioning and block until the app delivers working credentials (then restarts the chip).
void runBleProvisioning();
