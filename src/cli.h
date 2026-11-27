#pragma once

#include "ir_code.h"

// Line-based serial command interface.
namespace cli {

void begin();

// Reads serial input and runs complete command lines.
void loop();

// Remembers the most recent capture so `replay` can send it back.
void onCapture(const IrCode& code);

// Whether received frames should be printed in verbose form.
bool verbose();

}  // namespace cli
