#include "ir_tx.h"

#include <IRsend.h>

#include "config.h"
#include "ir_rx.h"

namespace ir_tx {

namespace {
IRsend irsend(IR_TX_PIN);

// Keep the receiver off while we transmit to avoid capturing our own signal.
struct RxPauseGuard {
  RxPauseGuard() { ir_rx::pause(); }
  ~RxPauseGuard() { ir_rx::unpause(); }
};
}  // namespace

void begin() { irsend.begin(); }

bool send(const IrCode& code) {
  if (!code.valid()) return false;
  if (code.protocol == decode_type_t::UNKNOWN) {
    sendRaw(code.raw.data(), code.raw.size(), IR_CARRIER_KHZ);
    return true;
  }
  if (code.isState()) return sendState(code.protocol, code.state, code.nbytes);
  return send(code.protocol, code.value, code.bits);
}

bool sendWithRxOn(const IrCode& code) {
  if (!code.valid()) return false;
  if (code.protocol == decode_type_t::UNKNOWN) {
    irsend.sendRaw(code.raw.data(), code.raw.size(), IR_CARRIER_KHZ);
    return true;
  }
  if (code.isState()) return irsend.send(code.protocol, code.state, code.nbytes);
  return irsend.send(code.protocol, code.value, code.bits);
}

bool send(decode_type_t protocol, uint64_t value, uint16_t bits,
          uint16_t repeat) {
  RxPauseGuard guard;
  return irsend.send(protocol, value, bits, repeat);
}

bool sendState(decode_type_t protocol, const uint8_t* state, uint16_t nbytes) {
  RxPauseGuard guard;
  return irsend.send(protocol, state, nbytes);
}

void sendRaw(const uint16_t* timings, uint16_t len, uint16_t carrierKhz) {
  RxPauseGuard guard;
  irsend.sendRaw(timings, len, carrierKhz);
}

}  // namespace ir_tx
