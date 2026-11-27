#include "code_store.h"

#include <ArduinoJson.h>
#include <LittleFS.h>

#include <map>

namespace code_store {

namespace {
constexpr const char* kPath = "/codes.json";
constexpr const char* kTmpPath = "/codes.tmp";
constexpr const char* kBadPath = "/codes.bad";

std::map<String, IrCode> codes;
bool mounted = false;

// Writes to a temp file first, then swaps it in, so a reset mid-write
// can't leave a half-written codes.json.
bool saveAll() {
  if (!mounted) return false;

  JsonDocument doc;
  doc["version"] = 1;
  JsonArray arr = doc["codes"].to<JsonArray>();
  for (const auto& kv : codes) {
    JsonObject o = arr.add<JsonObject>();
    o["name"] = kv.first;
    kv.second.toJson(o);
  }

  File f = LittleFS.open(kTmpPath, "w");
  if (!f) {
    Serial.println("code_store: cannot open temp file for writing");
    return false;
  }
  size_t written = serializeJson(doc, f);
  f.close();
  if (written == 0) {
    Serial.println("code_store: write failed");
    return false;
  }

  if (!LittleFS.rename(kTmpPath, kPath)) {
    // Some versions refuse to rename over an existing file.
    LittleFS.remove(kPath);
    if (!LittleFS.rename(kTmpPath, kPath)) {
      Serial.println("code_store: rename failed");
      return false;
    }
  }
  return true;
}

bool loadAll() {
  codes.clear();

  if (!LittleFS.exists(kPath)) {
    // A temp file without the main file means a save was interrupted
    // right after the old file was removed: recover it.
    if (LittleFS.exists(kTmpPath)) LittleFS.rename(kTmpPath, kPath);
    if (!LittleFS.exists(kPath)) return true;  // nothing saved yet
  }

  File f = LittleFS.open(kPath, "r");
  if (!f) return false;
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();

  if (err) {
    Serial.printf("code_store: %s is corrupt (%s), moved to %s\r\n", kPath,
                  err.c_str(), kBadPath);
    LittleFS.remove(kBadPath);
    LittleFS.rename(kPath, kBadPath);
    return false;
  }

  size_t skipped = 0;
  for (JsonObjectConst o : doc["codes"].as<JsonArrayConst>()) {
    String name = o["name"] | "";
    IrCode code;
    if (isValidName(name) && IrCode::fromJson(o, code)) {
      codes[name] = code;
    } else {
      skipped++;
    }
  }
  if (skipped) {
    Serial.printf("code_store: skipped %u invalid entries\r\n", skipped);
  }
  return true;
}
}  // namespace

bool begin() {
  // true = format the partition if it can't be mounted (first boot / erased).
  mounted = LittleFS.begin(true);
  if (!mounted) {
    Serial.println("code_store: LittleFS mount failed");
    return false;
  }
  bool ok = loadAll();
  Serial.printf("code_store: %u codes loaded (%u / %u bytes used)\r\n",
                codes.size(), usedBytes(), totalBytes());
  return ok;
}

bool isValidName(const String& name) {
  if (name.isEmpty() || name.length() > kMaxNameLen) return false;
  for (size_t i = 0; i < name.length(); i++) {
    char c = name[i];
    bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' ||
              c == '-';
    if (!ok) return false;
  }
  return true;
}

bool put(const String& name, const IrCode& code, bool* replaced) {
  if (!isValidName(name) || !code.valid()) return false;
  auto it = codes.find(name);
  bool existed = it != codes.end();
  IrCode previous;
  if (existed) previous = it->second;

  codes[name] = code;
  if (!saveAll()) {
    // Keep RAM consistent with flash.
    if (existed) codes[name] = previous;
    else codes.erase(name);
    return false;
  }
  if (replaced) *replaced = existed;
  return true;
}

bool get(const String& name, IrCode& out) {
  auto it = codes.find(name);
  if (it == codes.end()) return false;
  out = it->second;
  return true;
}

bool remove(const String& name) {
  auto it = codes.find(name);
  if (it == codes.end()) return false;
  IrCode previous = it->second;
  codes.erase(it);
  if (!saveAll()) {
    codes[name] = previous;
    return false;
  }
  return true;
}

bool clear() {
  auto previous = codes;
  codes.clear();
  if (!saveAll()) {
    codes = previous;
    return false;
  }
  return true;
}

std::vector<String> names() {
  std::vector<String> out;
  out.reserve(codes.size());
  for (const auto& kv : codes) out.push_back(kv.first);
  return out;
}

size_t count() { return codes.size(); }

size_t usedBytes() { return mounted ? LittleFS.usedBytes() : 0; }

size_t totalBytes() { return mounted ? LittleFS.totalBytes() : 0; }

}  // namespace code_store
