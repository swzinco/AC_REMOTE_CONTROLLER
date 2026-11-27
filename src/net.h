#pragma once

#include <Arduino.h>
#include <IPAddress.h>

// Wi-Fi hotspot (access point) only: the ESP32 creates its own network and
// phones join it directly. No router needed.
//
// The hotspot name defaults to "IR-Remote-XXXX" (from the chip's MAC) and the
// password to AP_PASSWORD (config.h). Both are stored in NVS and can be
// changed with the `hotspot` CLI command.
//
// A captive-portal DNS answers every name with the ESP32's IP, so phones
// show a "sign in to network" prompt that opens the web UI.
namespace net {

void begin();
void loop();  // serves DNS, reports clients joining/leaving

String ssid();
String password();
IPAddress ip();
uint8_t clients();

// Change settings; the hotspot restarts and connected phones must rejoin.
bool setSsid(const String& ssid);          // 1-32 chars
bool setPassword(const String& password);  // 8-63 chars
void resetDefaults();  // default name + AP_PASSWORD

void printStatus();

}  // namespace net
