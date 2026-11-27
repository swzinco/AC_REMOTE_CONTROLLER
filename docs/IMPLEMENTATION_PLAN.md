# IR Remote Controller: Implementation Plan

**Hardware:** Adafruit Infrared IR Remote Transceiver (Product #5990) + ESP32
**Goal:** An ESP32-based device that can **receive/learn** IR remote codes and **transmit** them on demand. Control comes from serial first, then Wi-Fi.

---

## 0. Hardware Reference

| Item | Detail |
|---|---|
| Module | Adafruit #5990: 2× 940 nm IR LEDs (emitter) + 38 kHz demodulating receiver |
| Connector | 4-pin STEMMA JST PH 2 mm (cable not included), plus solder pads |
| Supply | 3–5 V |
| LED current | ~200 mA per LED at 5 V (pulsed) |
| Range | 10 m+ (claimed) |
| Limits | 38 kHz / 940 nm remote protocols only. Not for proximity sensing or other carrier frequencies |

**JST PH wire colors**

| Wire | Function |
|---|---|
| Red | VCC (3–5 V) |
| Black | GND |
| White | TX: data **to** the IR LEDs (ESP32 output) |
| Green | RX: demodulated signal **from** the receiver (ESP32 input, active-low) |

---

## Phase 1: Bill of Materials & Setup

1. **Gather parts**
   - [ ] ESP32 dev board (original ESP32, e.g. ESP32-DevKitC; the board needs GPIO 25/26)
   - [ ] Adafruit #5990 IR Transceiver
   - [ ] JST PH 4-pin to male-header cable (e.g. Adafruit #3955) or solder wires to the pads
   - [ ] USB cable, breadboard, jumper wires
   - [ ] 100–470 µF electrolytic capacitor (bulk decoupling for the LED current pulses)
   - [ ] Any IR remote (TV, AC, etc.) for testing
   - [ ] Optional: a phone camera. Most can see 940 nm IR light, which helps when debugging TX

2. **Install the toolchain.** Pick one:
   - **PlatformIO (recommended)**: VS Code → install the *PlatformIO IDE* extension.
   - **Arduino IDE 2.x**: add the ESP32 board package (Espressif `esp32` core).

3. **Choose the IR library**
   - **`IRremoteESP8266`** (crankyoldgit), recommended. It supports ESP32 despite the name and has the widest protocol coverage, including air-conditioner state protocols.
   - Alternative: **`Arduino-IRremote`** (z3t0/ArminJo), which is simpler and works for common TV protocols.

---

## Phase 2: Wiring

### 2.1 Pin assignment

| Transceiver | ESP32 pin | Notes |
|---|---|---|
| Red (VCC) | **3V3** (see 2.2) | |
| Black (GND) | **GND** | |
| White (TX) | **GPIO 25** | Output, driven by the RMT/LEDC peripheral |
| Green (RX) | **GPIO 26** | Input |

GPIO 25 and 26 are general-purpose pins, not strapping pins, so they are safe to use at boot. They are also the ESP32's DAC outputs, so don't use the DAC in this project, and don't put audio code on these pins. These pin numbers apply to the original ESP32 (e.g. ESP32-DevKitC). ESP32-S3 boards have no GPIO 25 and C3 boards don't have 25 or 26, so choose other pins if you change boards.

**Avoid these pins:** strapping pins (GPIO 0, 2, 5, 12, 15), flash pins (GPIO 6–11), and input-only pins (34–39) for TX. On ESP32-S3/C3 boards, check the board's pinout for its own strapping pins.

### 2.2 Power: 3.3 V vs 5 V (important)

- The receiver output (green) swings to **VCC**. ESP32 GPIOs are **not 5 V tolerant**.
- **Start at 3.3 V.** It is the safest option, and range is usually fine for room-scale use.
- **If you need more range, use 5 V.** Power the module from the board's 5V/VIN pin, but do one of these first:
  - check the Adafruit schematic to confirm what level the RX output is pulled up to, **or**
  - add a level shifter or a voltage divider (e.g. 10 kΩ / 20 kΩ) on the green RX line.
- Put the bulk capacitor across VCC–GND close to the module. The LEDs draw high pulsed current that can cause brown-out resets on the 3.3 V regulator.

### 2.3 Checklist
- [ ] Wire per table, double-check VCC/GND polarity
- [ ] Add decoupling cap
- [ ] Power up and confirm the board does not reset or brown out

---

## Phase 3: Project Skeleton

1. Create a PlatformIO project:

   ```ini
   ; platformio.ini
   [env:esp32dev]
   platform  = espressif32
   board     = esp32dev
   framework = arduino
   monitor_speed = 115200
   lib_deps  =
       crankyoldgit/IRremoteESP8266
   ```

2. Suggested folder layout:

   ```
   Remote-Controller/
   ├── platformio.ini
   ├── include/
   │   └── config.h          # pin numbers, Wi-Fi creds (gitignored), constants
   ├── src/
   │   ├── main.cpp          # setup/loop, wiring modules together
   │   ├── ir_rx.cpp/.h      # receive & decode
   │   ├── ir_tx.cpp/.h      # transmit
   │   ├── code_store.cpp/.h # save/load learned codes (NVS / LittleFS)
   │   └── web_api.cpp/.h    # Wi-Fi + HTTP/MQTT control (Phase 7)
   └── test/
   ```

3. `config.h`:

   ```cpp
   #pragma once
   constexpr uint16_t IR_TX_PIN = 25;  // white wire -> IR LEDs
   constexpr uint16_t IR_RX_PIN = 26;  // green wire <- IR receiver
   constexpr uint16_t IR_CAPTURE_BUFFER = 1024; // large enough for AC remotes
   constexpr uint8_t  IR_TIMEOUT_MS     = 50;   // raise for long AC frames
   ```

---

## Phase 4: Receive (RX) Bring-Up

**Goal:** Decode button presses from a real remote and print them to serial.

1. Start from the library example **`IRrecvDumpV2`** (or `IRrecvDumpV3`).
2. Set `kRecvPin = IR_RX_PIN`, buffer size `1024`, timeout `50` ms.
3. Flash, open the serial monitor at 115200, point a remote at the receiver, press buttons.
4. Expected output: protocol name (NEC, Sony, Samsung, …), value, bit count, plus a raw timing array.

Minimal sketch:

```cpp
#include <IRrecv.h>
#include <IRutils.h>
#include "config.h"

IRrecv irrecv(IR_RX_PIN, IR_CAPTURE_BUFFER, IR_TIMEOUT_MS, true);
decode_results results;

void setup() {
  Serial.begin(115200);
  irrecv.enableIRIn();
}

void loop() {
  if (irrecv.decode(&results)) {
    Serial.println(resultToHumanReadableBasic(&results));
    Serial.println(resultToSourceCode(&results));
    irrecv.resume();
  }
}
```

**Done when:**
- [ ] Repeated presses of the same button give consistent decoded values
- [ ] At least one remote decodes to a known protocol (not `UNKNOWN`)
- [ ] Note the codes of 3–5 buttons in a test table for Phase 5

**Troubleshooting**
- Nothing received: check the green wire/pin, VCC, and that the remote is 38 kHz (most are).
- Garbage/`UNKNOWN`: increase the buffer or timeout, and move away from sunlight or fluorescent lights.

---

## Phase 5: Transmit (TX) Bring-Up

**Goal:** Send a known code and see the target device react.

1. Start from the library example **`IRsendDemo`**.
2. Set `kIrLed = IR_TX_PIN`.
3. Send one of the codes captured in Phase 4:

```cpp
#include <IRsend.h>
#include "config.h"

IRsend irsend(IR_TX_PIN);

void setup() {
  Serial.begin(115200);
  irsend.begin();
}

void loop() {
  irsend.sendNEC(0x20DF10EF, 32);   // example: replace with your captured code
  delay(2000);
}
```

4. **Visual check:** look at the LEDs through a phone camera. They should flicker when sending.
5. Point at the target device (TV etc.) and confirm it responds.

**Done when:**
- [ ] Device reacts to the transmitted code
- [ ] Test range at 1 m, 3 m, 5 m+ and note the results at 3.3 V (and 5 V if used)
- [ ] No resets or brown-outs while transmitting

---

## Phase 6: Learn & Store Codes

**Goal:** Capture a button once, give it a name, and replay it later, including after a reboot.

1. **Data model**

   ```cpp
   struct IrCode {
     char           name[24];   // e.g. "tv_power"
     decode_type_t  protocol;   // NEC, SONY, ... or UNKNOWN
     uint64_t       value;      // for simple protocols
     uint16_t       bits;
     uint8_t        state[53];  // for AC (state-based) protocols
     uint16_t       rawLen;     // for UNKNOWN -> raw timings
     uint16_t*      raw;        // raw timings in µs
   };
   ```

2. **Send strategy by type**
   - Known simple protocol → `irsend.send(protocol, value, bits)`
   - AC / state protocol → `irsend.send(protocol, state, nbytes)`
   - Unknown → `irsend.sendRaw(raw, rawLen, 38)` (38 kHz)

3. **Persistence**
   - Small set (< ~50 codes): **NVS** via `Preferences.h`.
   - Larger, raw-heavy sets: **LittleFS** with a JSON file (`ArduinoJson`).

4. **Avoid self-echo:** call `irrecv.disableIRIn()` before transmitting and `enableIRIn()` afterwards, so the receiver doesn't capture the device's own output.

5. **Serial command interface** (for testing before Wi-Fi):

   ```
   learn <name>     -> wait for next IR frame, save as <name>
   send <name>      -> transmit stored code
   list             -> list stored codes
   delete <name>    -> remove code
   ```

**Done when:**
- [ ] Learn → reboot → send works for simple and raw codes
- [ ] No self-capture during transmit

---

## Phase 7: Remote Control Interface (Wi-Fi)

Pick one or more:

| Option | Use case | Notes |
|---|---|---|
| **HTTP REST + web page** | Phone/browser control | `ESPAsyncWebServer`. Endpoints `GET /codes`, `POST /send/{name}`, `POST /learn/{name}` |
| **MQTT** | Home Assistant / Node-RED | `PubSubClient`. Topic `ir/send` with payload = code name |
| **BLE** | No Wi-Fi available | NimBLE-Arduino |

**Decision: hotspot only.** The ESP32 runs its own Wi-Fi access point (`IR-Remote-XXXX`, default password from `AP_PASSWORD` in `config.h`) and phones join it directly. It never connects to a router. A captive-portal DNS makes phones show a "sign in" prompt that opens the UI at `http://192.168.4.1/`.

Steps:
1. Start the hotspot. Name and password are stored in NVS and can be changed with the `hotspot` serial command.
2. mDNS (`ir-remote.local`) as an alternative to the IP address.
3. Implement the endpoints/topics by reusing the Phase 6 functions. Keep the transport layer thin.
4. Simple web UI: a list of buttons generated from stored codes, plus a "Learn" button.
**Done when:**
- [ ] Phone joins the hotspot and the UI opens
- [ ] Code can be sent from the phone
- [ ] Learn works through the web UI
- [ ] Phone can leave and rejoin the hotspot without a device reboot

---

## Phase 8: Robustness & Polish

- [ ] **Watchdog / reconnect logic** for Wi-Fi and MQTT
- [ ] **OTA updates** (`ArduinoOTA` or HTTP OTA) so no USB is needed after install
- [ ] **Status LED** (learning / sending / error)
- [ ] **Repeat handling:** configurable repeat count for codes that need multiple frames
- [ ] **Macros:** sequences like "TV on → wait 2 s → input HDMI1"
- [ ] **Logging levels** over serial
- [ ] **Power check:** measure peak current during TX and confirm the supply margin

---

## Phase 9: Testing & Validation

| Test | Method | Pass criteria |
|---|---|---|
| RX decode consistency | Press each button 10× | ≥ 9/10 identical decodes |
| TX functional | Send each stored code | Target reacts every time |
| Range | Send at 1/3/5/8/10 m, on-axis and 30° off-axis | Record max reliable range |
| Ambient light | Test near window/sunlight | Note any degradation |
| Persistence | Learn → power cycle → send | Code survives reboot |
| Stress | Send 500 codes in a loop | No resets, no memory leak (watch `ESP.getFreeHeap()`) |
| Network | Kill Wi-Fi AP, restore | Auto-reconnect < 30 s |

---

## Phase 10: Enclosure & Deployment

1. Mount the transceiver with a **clear line of sight**. IR does not pass through most plastics, so use an IR-transparent window or keep the LEDs exposed.
2. Aim the LEDs toward the target devices. Bouncing off a wall or ceiling often works in small rooms.
3. Power from a 5 V USB supply rated ≥ 1 A.
4. Label the device with its mDNS name/IP.
5. Write user documentation: how to learn a new code and how to recover Wi-Fi setup.

---

## Milestone Summary

| # | Milestone | Deliverable |
|---|---|---|
| M1 | Hardware wired | Board powers up, no resets |
| M2 | RX working | Decoded codes in serial monitor |
| M3 | TX working | Target device responds to sent code |
| M4 | Learn & store | Codes persist across reboot, serial CLI |
| M5 | Wi-Fi control | Web UI / MQTT control works |
| M6 | Production-ready | OTA, reconnect, tests passed, enclosure |

---

## References

- Adafruit product page #5990: https://www.adafruit.com/product/5990
- IRremoteESP8266 library: https://github.com/crankyoldgit/IRremoteESP8266
- Arduino-IRremote library: https://github.com/Arduino-IRremote/Arduino-IRremote
- ESP32 GPIO / strapping pins: Espressif ESP32 datasheet & board pinout
