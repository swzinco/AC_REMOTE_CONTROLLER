#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <IRrecv.h>
#include <IRremoteESP8266.h>
#include <IRutils.h>

#include <vector>

// One IR command, in whichever form is needed to send it again:
//  - simple protocols (NEC, Sony, ...): protocol + value + bits
//  - state protocols (most ACs):         protocol + state[] + nbytes
//  - UNKNOWN protocols:                  raw mark/space timings in µs
struct IrCode {
  decode_type_t protocol = decode_type_t::UNKNOWN;
  uint16_t bits = 0;
  uint64_t value = 0;
  uint8_t state[kStateSizeMax] = {};
  uint16_t nbytes = 0;
  std::vector<uint16_t> raw;

  // Capture flags (not persisted).
  bool repeat = false;    // protocol "repeat" frame (e.g. NEC held button)
  bool overflow = false;  // capture buffer overflowed, frame is incomplete

  bool isState() const { return hasACState(protocol); }
  bool valid() const {
    if (protocol == decode_type_t::UNKNOWN) return !raw.empty();
    return isState() ? nbytes > 0 : bits > 0;
  }

  // Builds an IrCode from a decoded capture.
  static IrCode fromResult(const decode_results& r);

  // State bytes <-> hex string ("2A0029D0...").
  String stateHex() const;
  bool setStateHex(const String& hex);

  // JSON (de)serialization for storage and the web API.
  void toJson(JsonObject o) const;
  static bool fromJson(JsonObjectConst o, IrCode& out);

  // e.g. "BLUESTARHEAVY 104 bits 2A0029D002DD04450080A10223"
  String toString() const;
};

// Removes spaces and an optional 0x prefix, uppercases. Returns "" if any
// non-hex character remains.
String normalizeHex(String s);
