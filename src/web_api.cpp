#include "web_api.h"

#include <ArduinoJson.h>
#include <IRsend.h>
#include <WebServer.h>

#include "capture_log.h"
#include "code_store.h"
#include "config.h"
#include "ir_tx.h"
#include "learn.h"
#include "net.h"
#include "web_learn.h"
#include "web_ui.h"

namespace web_api {

namespace {
constexpr uint32_t kDefaultLearnSec = 15;

WebServer server(WEB_PORT);

void sendJson(int status, const JsonDocument& doc) {
  String out;
  serializeJson(doc, out);
  server.send(status, "application/json", out);
}

void sendError(int status, const String& msg) {
  JsonDocument d;
  d["ok"] = false;
  d["error"] = msg;
  sendJson(status, d);
}

void sendOk(const String& msg) {
  JsonDocument d;
  d["ok"] = true;
  d["message"] = msg;
  sendJson(200, d);
}

String nameArg() {
  String n = server.arg("name");
  n.trim();
  n.toLowerCase();
  return n;
}

void sendLearnStatus(int status) {
  learn::Status s = learn::status();
  JsonDocument d;
  d["active"] = s.active;
  d["name"] = s.name;
  d["remaining_ms"] = s.remainingMs;
  d["message"] = s.message;
  d["ok"] = s.lastOk;
  d["seq"] = s.seq;
  sendJson(status, d);
}

// ---- handlers -------------------------------------------------------------

void handleIndex() { server.send_P(200, "text/html", kIndexHtml); }

void handleLearnPage() { server.send_P(200, "text/html", kLearnHtml); }

void handleStyle() {
  server.sendHeader("Cache-Control", "max-age=300");
  server.send_P(200, "text/css", kStyleCss);
}

// Recent captures with id > since. Without `since`, returns only the newest
// id, so a page can start listening from "now".
void handleCaptures() {
  uint32_t latest = capture_log::latestId();
  uint32_t since = server.hasArg("since")
                       ? strtoul(server.arg("since").c_str(), nullptr, 10)
                       : latest;
  JsonDocument d;
  d["latest"] = latest;
  JsonArray arr = d["frames"].to<JsonArray>();
  capture_log::forEachSince(since, [&](const capture_log::Entry& e) {
    JsonObject o = arr.add<JsonObject>();
    e.code.toJson(o);
    o["id"] = e.id;
    o["ms"] = e.ms;
    o["repeat"] = e.code.repeat;
    o["overflow"] = e.code.overflow;
  });
  sendJson(200, d);
}

void handleStatus() {
  JsonDocument d;
  d["hostname"] = HOSTNAME;
  d["ssid"] = net::ssid();
  d["ip"] = net::ip().toString();
  d["clients"] = net::clients();
  d["uptime_s"] = millis() / 1000;
  d["free_heap"] = ESP.getFreeHeap();
  d["codes"] = code_store::count();
  d["fs_used"] = code_store::usedBytes();
  d["fs_total"] = code_store::totalBytes();
  sendJson(200, d);
}

void handleListCodes() {
  JsonDocument d;
  JsonArray arr = d["codes"].to<JsonArray>();
  IrCode code;
  for (const String& name : code_store::names()) {
    if (!code_store::get(name, code)) continue;
    JsonObject o = arr.add<JsonObject>();
    o["name"] = name;
    o["protocol"] = typeToString(code.protocol);
    o["bits"] = code.bits;
    o["summary"] = code.toString();
  }
  sendJson(200, d);
}

void handleGetCode() {
  String name = nameArg();
  IrCode code;
  if (!code_store::get(name, code)) return sendError(404, "No code '" + name + "'");
  JsonDocument d;
  code.toJson(d.to<JsonObject>());
  d["name"] = name;
  sendJson(200, d);
}

void handleAddCode() {
  JsonDocument body;
  if (deserializeJson(body, server.arg("plain"))) {
    return sendError(400, "Body must be JSON");
  }
  String name = body["name"] | "";
  name.trim();
  name.toLowerCase();
  if (!code_store::isValidName(name)) {
    return sendError(400, "Invalid name. Use 1-24 chars of a-z 0-9 _ -");
  }
  IrCode code;
  if (!IrCode::fromJson(body.as<JsonObjectConst>(), code)) {
    return sendError(400, "Invalid code: needs protocol plus state, value or raw");
  }
  if (code.isState()) {
    uint16_t expected = IRsend::defaultBits(code.protocol) / 8;
    if (code.nbytes != expected) {
      return sendError(400, String(typeToString(code.protocol)) + " needs " +
                                expected + " bytes");
    }
  }
  bool replaced = false;
  if (!code_store::put(name, code, &replaced)) {
    return sendError(500, "Storage error");
  }
  sendOk(String(replaced ? "Replaced '" : "Saved '") + name + "'");
}

void handleDeleteCode() {
  String name = nameArg();
  if (!code_store::remove(name)) return sendError(404, "No code '" + name + "'");
  sendOk("Deleted '" + name + "'");
}

void handleSend() {
  String name = nameArg();
  IrCode code;
  if (!code_store::get(name, code)) return sendError(404, "No code '" + name + "'");
  if (!ir_tx::send(code)) return sendError(500, "Send failed");
  Serial.printf("[web] TX '%s': %s\r\n", name.c_str(), code.toString().c_str());
  sendOk("Sent '" + name + "'");
}

void handleLearnStart() {
  uint32_t sec = server.hasArg("sec") ? server.arg("sec").toInt() : kDefaultLearnSec;
  String err;
  if (!learn::start(server.arg("name"), sec, err)) return sendError(400, err);
  sendLearnStatus(202);
}

void handleLearnStatus() { sendLearnStatus(200); }

void handleLearnCancel() {
  learn::cancel();
  sendLearnStatus(200);
}

// Unknown API paths get a JSON 404. Anything else (including the phone's
// connectivity checks like /generate_204 or /hotspot-detect.html) is
// redirected to the UI, which makes phones show the "sign in" prompt.
void redirectToUi() {
  server.sendHeader("Location", "http://" + net::ip().toString() + "/", true);
  server.send(302, "text/plain", "Redirecting to the IR Remote page");
}

void handleNotFound() {
  if (server.uri().startsWith("/api/")) return sendError(404, "Not found");
  redirectToUi();
}

// Connectivity-check URLs phones request after joining a Wi-Fi network.
// Handled explicitly so they don't log "handler not found" errors.
const char* const kProbePaths[] = {
    "/generate_204",  "/gen_204",       "/hotspot-detect.html",
    "/library/test/success.html",       "/connecttest.txt",
    "/ncsi.txt",      "/redirect",      "/canonical.html",
    "/success.txt",   "/favicon.ico",
};
}  // namespace

void begin() {
  server.on("/", HTTP_GET, handleIndex);
  server.on("/learn", HTTP_GET, handleLearnPage);
  server.on("/style.css", HTTP_GET, handleStyle);
  server.on("/api/captures", HTTP_GET, handleCaptures);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/codes", HTTP_GET, handleListCodes);
  server.on("/api/codes", HTTP_POST, handleAddCode);
  server.on("/api/codes", HTTP_DELETE, handleDeleteCode);
  server.on("/api/code", HTTP_GET, handleGetCode);
  server.on("/api/send", HTTP_POST, handleSend);
  server.on("/api/learn", HTTP_GET, handleLearnStatus);
  server.on("/api/learn", HTTP_POST, handleLearnStart);
  server.on("/api/learn/cancel", HTTP_POST, handleLearnCancel);
  for (const char* path : kProbePaths) server.on(path, HTTP_ANY, redirectToUi);
  server.onNotFound(handleNotFound);
  server.begin();
}

void loop() { server.handleClient(); }

}  // namespace web_api
