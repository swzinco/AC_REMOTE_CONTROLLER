#include <Arduino.h>

#include "capture_log.h"
#include "cli.h"
#include "code_store.h"
#include "config.h"
#include "ir_code.h"
#include "ir_rx.h"
#include "ir_tx.h"
#include "learn.h"
#include "net.h"
#include "web_api.h"

namespace {
decode_results results;
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(200);
  Serial.println();
  Serial.println("IR Remote Controller starting");
  Serial.printf("  TX pin: GPIO %u\r\n", IR_TX_PIN);
  Serial.printf("  RX pin: GPIO %u\r\n", IR_RX_PIN);

  code_store::begin();
  ir_tx::begin();
  ir_rx::begin();
  net::begin();
  web_api::begin();
  cli::begin();

  Serial.println("Ready. Point a remote at the receiver and press a button.");
}

void loop() {
  cli::loop();

  if (ir_rx::poll(results)) {
    ir_rx::printResult(results, cli::verbose());
    IrCode code = IrCode::fromResult(results);
    cli::onCapture(code);
    learn::onCapture(code);
    capture_log::add(code);
    ir_rx::resume();
  }

  learn::loop();
  net::loop();
  web_api::loop();
}
