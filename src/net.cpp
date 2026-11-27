#include "net.h"

#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WiFi.h>

#include "config.h"

namespace net {

namespace {
constexpr const char* kPrefsNs = "hotspot";
constexpr uint16_t kDnsPort = 53;
const IPAddress kApIp(192, 168, 4, 1);
const IPAddress kApMask(255, 255, 255, 0);

DNSServer dns;
String apSsid;
String apPass;
bool running = false;
uint8_t lastClients = 0;

String defaultSsid() {
  uint64_t mac = ESP.getEfuseMac();  // byte 0 is the first MAC byte
  char buf[33];
  snprintf(buf, sizeof(buf), "%s-%02X%02X", AP_SSID_PREFIX,
           static_cast<uint8_t>(mac >> 32), static_cast<uint8_t>(mac >> 40));
  return buf;
}

void save() {
  Preferences p;
  p.begin(kPrefsNs, false);
  p.putString("ssid", apSsid);
  p.putString("pass", apPass);
  p.end();
}

void load() {
  Preferences p;
  p.begin(kPrefsNs, false);
  apSsid = p.getString("ssid", "");
  apPass = p.getString("pass", "");
  p.end();
  if (apSsid.isEmpty() || apPass.length() < 8) {
    if (apSsid.isEmpty()) apSsid = defaultSsid();
    if (apPass.length() < 8) apPass = AP_PASSWORD;
    save();
  }
}

void printConnectInfo() {
  Serial.printf("Hotspot: '%s'  password: %s\r\n", apSsid.c_str(),
                apPass.c_str());
  Serial.printf("Web UI:  http://%s/  (or http://%s.local/)\r\n",
                kApIp.toString().c_str(), HOSTNAME);
}

bool startAp() {
  // Calling softAP() again while running reconfigures it in place.
  running = WiFi.softAP(apSsid.c_str(), apPass.c_str(), AP_CHANNEL,
                        false /* hidden */, AP_MAX_CLIENTS);
  if (!running) {
    Serial.println("Hotspot: failed to start");
    return false;
  }
  printConnectInfo();
  return true;
}
}  // namespace

void begin() {
  load();
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(kApIp, kApIp, kApMask);
  if (!startAp()) return;

  if (CAPTIVE_PORTAL) {
    dns.setErrorReplyCode(DNSReplyCode::NoError);
    dns.start(kDnsPort, "*", kApIp);
  }
  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", WEB_PORT);
}

void loop() {
  if (!running) return;
  if (CAPTIVE_PORTAL) dns.processNextRequest();

  uint8_t n = clients();
  if (n != lastClients) {
    Serial.printf("Hotspot: %u phone(s) connected\r\n", n);
    lastClients = n;
  }
}

String ssid() { return apSsid; }
String password() { return apPass; }
IPAddress ip() { return kApIp; }
uint8_t clients() { return running ? WiFi.softAPgetStationNum() : 0; }

bool setSsid(const String& s) {
  if (s.isEmpty() || s.length() > 32) return false;
  apSsid = s;
  save();
  return startAp();
}

bool setPassword(const String& p) {
  if (p.length() < 8 || p.length() > 63) return false;
  apPass = p;
  save();
  return startAp();
}

void resetDefaults() {
  apSsid = defaultSsid();
  apPass = AP_PASSWORD;
  save();
  startAp();
}

void printStatus() {
  Serial.printf("Hotspot:  %s\r\n", running ? "running" : "NOT running");
  Serial.printf("Name:     %s\r\n", apSsid.c_str());
  Serial.printf("Password: %s\r\n", apPass.c_str());
  Serial.printf("Phones:   %u connected (max %u)\r\n", clients(), AP_MAX_CLIENTS);
  Serial.printf("Web UI:   http://%s/  (or http://%s.local/)\r\n",
                kApIp.toString().c_str(), HOSTNAME);
}

}  // namespace net
