#pragma once

#include <IRrecv.h>

// IR receive & decode (Phase 4).
namespace ir_rx {

void begin();

// Returns true when a new frame was decoded into `out`.
// Call resume() after you are done with the result.
bool poll(decode_results& out);
void resume();

// Use around transmits so the receiver doesn't capture our own output.
void pause();
void unpause();

// Prints a summary of a decoded frame to Serial.
// verbose = true also prints the raw timing array and ready-to-paste C++ code.
void printResult(const decode_results& r, bool verbose);

}  // namespace ir_rx
