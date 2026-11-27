#pragma once

#include <IRremoteESP8266.h>
#include <stdint.h>

#include "ir_code.h"

// IR transmit (Phase 5).
// Every send pauses the receiver so we don't capture our own signal.
namespace ir_tx {

void begin();

// Sends a captured / stored code, whatever its type.
bool send(const IrCode& code);

// Same, but leaves the receiver running so it can catch the reflection
// (loopback self-test). Normal sends should use send().
bool sendWithRxOn(const IrCode& code);

// Simple value-based protocols (NEC, Sony, Samsung, ...).
bool send(decode_type_t protocol, uint64_t value, uint16_t bits,
          uint16_t repeat = 0);

// State-based protocols (most air conditioners).
bool sendState(decode_type_t protocol, const uint8_t* state, uint16_t nbytes);

// Raw timings in microseconds, for UNKNOWN protocols.
void sendRaw(const uint16_t* timings, uint16_t len,
             uint16_t carrierKhz = 38);

}  // namespace ir_tx
