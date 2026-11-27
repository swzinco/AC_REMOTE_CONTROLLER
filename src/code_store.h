#pragma once

#include <Arduino.h>

#include <vector>

#include "ir_code.h"

// Named IR codes, persisted to LittleFS as /codes.json (Phase 6).
// All codes are kept in RAM; every change rewrites the file.
namespace code_store {

constexpr size_t kMaxNameLen = 24;

// Mounts LittleFS (formatting it on first use) and loads saved codes.
bool begin();

// Names: 1-24 chars of a-z, 0-9, '_' or '-'.
bool isValidName(const String& name);

// Adds or replaces a code and saves to flash. `replaced` reports an overwrite.
bool put(const String& name, const IrCode& code, bool* replaced = nullptr);
bool get(const String& name, IrCode& out);
bool remove(const String& name);
bool clear();

std::vector<String> names();  // sorted
size_t count();

// Filesystem usage, in bytes.
size_t usedBytes();
size_t totalBytes();

}  // namespace code_store
