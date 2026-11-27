#pragma once

#include <stdint.h>

// ---------------------------------------------------------------------------
// Hardware: Adafruit IR Transceiver #5990 (STEMMA JST PH)
//   Red   -> 3V3      Black -> GND
//   White -> IR_TX_PIN (data to IR LEDs)
//   Green -> IR_RX_PIN (demodulated signal from 38 kHz receiver, active-low)
// ---------------------------------------------------------------------------
constexpr uint16_t IR_TX_PIN = 25;  // white wire -> IR LEDs
constexpr uint16_t IR_RX_PIN = 26;  // green wire <- IR receiver

// ---------------------------------------------------------------------------
// IR receive tuning
// ---------------------------------------------------------------------------
constexpr uint16_t IR_CAPTURE_BUFFER = 1024;  // large enough for AC remotes
constexpr uint8_t  IR_TIMEOUT_MS     = 50;    // raise for long AC frames
constexpr uint16_t IR_MIN_UNKNOWN    = 12;    // ignore noise shorter than this

// ---------------------------------------------------------------------------
// IR transmit
// ---------------------------------------------------------------------------
constexpr uint16_t IR_CARRIER_KHZ = 38;

// ---------------------------------------------------------------------------
// Network: Wi-Fi hotspot only (the ESP32 is the access point)
// ---------------------------------------------------------------------------
constexpr const char* HOSTNAME       = "ir-remote";  // http://ir-remote.local/
constexpr uint16_t    WEB_PORT       = 80;
constexpr const char* AP_SSID_PREFIX = "IR-Remote";  // -> "IR-Remote-418C"
constexpr const char* AP_PASSWORD    = "12345678";   // default, 8-63 chars
constexpr uint8_t     AP_CHANNEL     = 6;
constexpr uint8_t     AP_MAX_CLIENTS = 4;
constexpr bool        CAPTIVE_PORTAL = true;  // "sign in" prompt opens the UI

// ---------------------------------------------------------------------------
// Serial
// ---------------------------------------------------------------------------
constexpr uint32_t SERIAL_BAUD = 115200;
