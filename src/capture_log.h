#pragma once

#include <Arduino.h>

#include <functional>

#include "ir_code.h"

// Ring buffer of the most recent IR captures, each with an increasing id, so
// web pages can poll for "everything after id N" (used by the /learn page).
namespace capture_log {

constexpr size_t kSize = 20;

struct Entry {
  uint32_t id = 0;
  uint32_t ms = 0;  // millis() at capture
  IrCode code;
};

void add(const IrCode& code);

// Id of the newest capture (0 = none yet).
uint32_t latestId();

// Calls fn for each stored capture with id > since, oldest first.
void forEachSince(uint32_t since, const std::function<void(const Entry&)>& fn);

}  // namespace capture_log
