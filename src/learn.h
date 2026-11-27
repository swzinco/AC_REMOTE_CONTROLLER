#pragma once

#include <Arduino.h>

#include "ir_code.h"

// Learn mode, shared by the serial CLI and the web API:
// the next good capture is saved under the requested name.
namespace learn {

struct Status {
  bool active = false;
  String name;
  uint32_t remainingMs = 0;
  String message;     // result of the last learn attempt
  bool lastOk = false;
  uint32_t seq = 0;   // increments each time an attempt finishes
};

// Starts learning. Name is lowercased. On failure, `err` says why.
bool start(const String& name, uint32_t timeoutSec, String& err);
bool cancel();

void onCapture(const IrCode& code);
void loop();  // handles the timeout

Status status();

}  // namespace learn
