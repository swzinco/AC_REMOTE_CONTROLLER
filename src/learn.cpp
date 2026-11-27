#include "learn.h"

#include "code_store.h"

namespace learn {

namespace {
bool active = false;
String name;
uint32_t deadline = 0;
String message;
bool lastOk = false;
uint32_t seq = 0;

void finish(bool ok, const String& msg) {
  active = false;
  lastOk = ok;
  message = msg;
  seq++;
  Serial.println(msg);
}
}  // namespace

bool start(const String& rawName, uint32_t timeoutSec, String& err) {
  String n = rawName;
  n.trim();
  n.toLowerCase();
  if (!code_store::isValidName(n)) {
    err = "Invalid name. Use 1-24 chars of a-z 0-9 _ -";
    return false;
  }
  if (timeoutSec < 1 || timeoutSec > 120) {
    err = "Timeout must be 1-120 seconds.";
    return false;
  }
  name = n;
  deadline = millis() + timeoutSec * 1000;
  active = true;
  message = "Waiting for '" + n + "'...";
  Serial.printf("Learning '%s': press the remote button now (%u s). "
                "'cancel' to stop.\r\n", n.c_str(), timeoutSec);
  return true;
}

bool cancel() {
  if (!active) return false;
  finish(false, "Learning '" + name + "' cancelled.");
  return true;
}

void onCapture(const IrCode& code) {
  if (!active) return;

  // Don't learn incomplete or repeat-only frames; keep waiting instead.
  if (code.overflow) {
    Serial.println("Learn: frame overflowed the buffer, press again.");
    return;
  }
  if (code.repeat) {
    Serial.println("Learn: got a repeat frame, press the button briefly.");
    return;
  }

  bool replaced = false;
  if (code_store::put(name, code, &replaced)) {
    finish(true, String(replaced ? "Replaced '" : "Saved '") + name + "': " +
                     code.toString());
  } else {
    finish(false, "Could not save '" + name + "' (storage error).");
  }
}

void loop() {
  if (active && static_cast<int32_t>(millis() - deadline) >= 0) {
    finish(false, "Learning '" + name + "' timed out. Nothing saved.");
  }
}

Status status() {
  Status s;
  s.active = active;
  s.name = name;
  s.remainingMs =
      active ? max<int32_t>(0, static_cast<int32_t>(deadline - millis())) : 0;
  s.message = message;
  s.lastOk = lastOk;
  s.seq = seq;
  return s;
}

}  // namespace learn
