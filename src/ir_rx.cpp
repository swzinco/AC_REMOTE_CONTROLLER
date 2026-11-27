#include "ir_rx.h"

#include <Arduino.h>
#include <IRac.h>
#include <IRutils.h>

#include "config.h"

namespace ir_rx {

namespace {
IRrecv irrecv(IR_RX_PIN, IR_CAPTURE_BUFFER, IR_TIMEOUT_MS, true);
uint32_t frameCount = 0;
}  // namespace

void begin() {
  irrecv.setUnknownThreshold(IR_MIN_UNKNOWN);
  irrecv.setTolerance(kTolerance);  // library default (25%)
  irrecv.enableIRIn();
}

bool poll(decode_results& out) { return irrecv.decode(&out); }

void resume() { irrecv.resume(); }

void pause() { irrecv.disableIRIn(); }

void unpause() { irrecv.enableIRIn(); }

void printResult(const decode_results& r, bool verbose) {
  frameCount++;

  Serial.printf("---- Frame #%lu @ %lu ms ----\r\n",
                static_cast<unsigned long>(frameCount),
                static_cast<unsigned long>(millis()));

  // Compact one-line summary, easy to copy into the RX test log.
  Serial.printf("Protocol: %-14s Bits: %-4u Repeat: %-3s Raw len: %u\r\n",
                typeToString(r.decode_type, r.repeat).c_str(), r.bits,
                r.repeat ? "yes" : "no", r.rawlen);

  if (hasACState(r.decode_type)) {
    Serial.print("State:    ");
    Serial.println(resultToHexidecimal(&r));
    // Human-readable AC settings (mode, temp, fan...) when the protocol is known.
    String desc = IRAcUtils::resultAcToString(&r);
    if (desc.length()) {
      Serial.print("AC:       ");
      Serial.println(desc);
    }
  } else {
    Serial.printf("Value:    0x%llX\r\n", static_cast<unsigned long long>(r.value));
    if (r.address || r.command) {
      Serial.printf("Address:  0x%X  Command: 0x%X\r\n", r.address, r.command);
    }
  }

  if (r.overflow) {
    Serial.printf("WARNING: capture buffer overflow (>%u). "
                  "Raise IR_CAPTURE_BUFFER in config.h\r\n", IR_CAPTURE_BUFFER);
  }
  if (r.decode_type == decode_type_t::UNKNOWN) {
    Serial.println("Note:     UNKNOWN protocol. Raw timings will be needed to "
                   "replay it (press 'v' for verbose).");
  }

  if (verbose) {
    Serial.println("-- Timing --");
    Serial.print(resultToTimingInfo(&r));
    Serial.println("-- Source code --");
    Serial.print(resultToSourceCode(&r));
  }
  Serial.println();
}

}  // namespace ir_rx
