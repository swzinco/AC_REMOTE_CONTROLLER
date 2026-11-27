#include "cli.h"

#include <Arduino.h>
#include <IRsend.h>
#include <IRutils.h>

#include "code_store.h"
#include "ir_rx.h"
#include "ir_tx.h"
#include "learn.h"
#include "net.h"

namespace cli {

namespace {
constexpr uint32_t kDefaultLearnSec = 15;

String line;
IrCode lastCapture;
bool verboseOn = false;

void printHelp() {
  Serial.println("Commands (type, then Enter):");
  Serial.println(" Capture & send");
  Serial.println("  last                      show the last captured code");
  Serial.println("  replay                    send the last captured code");
  Serial.println("  burst <n> [ms]            send the last capture n times "
                 "(default every 1000 ms)");
  Serial.println("  send <name>               send a saved code");
  Serial.println("  loopback [name]           TX self-test: send and check the "
                 "reflection matches");
  Serial.println("  send <PROTO> <hex> [bits] send a code typed in, e.g.");
  Serial.println("                              send NEC 20DF10EF");
  Serial.println(" Saved codes");
  Serial.println("  learn <name> [sec]        save the next remote press as "
                 "<name> (default 15 s)");
  Serial.println("  cancel                    stop learning");
  Serial.println("  save <name>               save the last capture as <name>");
  Serial.println("  add <name> <PROTO> <hex> [bits]");
  Serial.println("                            save a typed-in code");
  Serial.println("  list                      list saved codes");
  Serial.println("  show <name>               show a saved code");
  Serial.println("  delete <name>             delete a saved code");
  Serial.println("  clear yes                 delete ALL saved codes");
  Serial.println(" Wi-Fi hotspot");
  Serial.println("  hotspot                   show name, password, web address");
  Serial.println("  hotspot name <name>       rename the hotspot (1-32 chars)");
  Serial.println("  hotspot password <pw>     change the password (8-63 chars)");
  Serial.println("  hotspot reset             default name + default password");
  Serial.println(" Other");
  Serial.println("  v                         toggle verbose RX output");
  Serial.println("  help                      show this help");
  Serial.println("Names: up to 24 chars of a-z 0-9 _ - (e.g. ac_cool_24)");
}

// Splits "first rest of line" into first word and the rest.
void splitFirst(const String& s, String& first, String& rest) {
  int sp = s.indexOf(' ');
  first = sp < 0 ? s : s.substring(0, sp);
  rest = sp < 0 ? String() : s.substring(sp + 1);
  rest.trim();
}

// Lowercases and validates a code name, printing an error if invalid.
bool takeName(String name, String& out) {
  name.trim();
  name.toLowerCase();
  if (!code_store::isValidName(name)) {
    Serial.println("Invalid name. Use 1-24 chars of a-z 0-9 _ -");
    return false;
  }
  out = name;
  return true;
}

// Parses "<PROTO> <hex> [bits]" into a code. Prints the error on failure.
bool parseCode(const String& args, IrCode& code) {
  String proto, rest;
  splitFirst(args, proto, rest);
  if (proto.isEmpty() || rest.isEmpty()) {
    Serial.println("Expected: <PROTO> <hex> [bits]");
    return false;
  }

  code = IrCode();
  code.protocol = strToDecodeType(proto.c_str());
  if (code.protocol == decode_type_t::UNKNOWN) {
    Serial.printf("Unknown protocol '%s'.\r\n", proto.c_str());
    return false;
  }

  if (code.isState()) {
    uint16_t expected = IRsend::defaultBits(code.protocol) / 8;
    String hex = normalizeHex(rest);
    if (hex.isEmpty() || hex.length() % 2 != 0) {
      Serial.println("State must be hex digits only (0-9, A-F), two per byte.");
      return false;
    }
    if (hex.length() / 2 != expected) {
      Serial.printf("%s needs %u bytes, got %u.\r\n", proto.c_str(), expected,
                    hex.length() / 2);
      return false;
    }
    return code.setStateHex(hex);
  }

  String hexPart, bitsPart;
  splitFirst(rest, hexPart, bitsPart);
  String hex = normalizeHex(hexPart);
  if (hex.isEmpty() || hex.length() > 16) {
    Serial.println("Value must be 1-16 hex digits.");
    return false;
  }
  code.value = strtoull(hex.c_str(), nullptr, 16);
  code.bits = bitsPart.isEmpty() ? IRsend::defaultBits(code.protocol)
                                 : bitsPart.toInt();
  if (code.bits == 0) {
    Serial.println("Bit count unknown for this protocol. Pass [bits].");
    return false;
  }
  return true;
}

void reportSend(const IrCode& code) {
  Serial.print("TX: ");
  Serial.print(code.toString());
  Serial.println(ir_tx::send(code) ? "  -> sent" : "  -> FAILED");
}

bool requireCapture() {
  if (lastCapture.valid()) return true;
  Serial.println("Nothing captured yet. Press a remote button first.");
  return false;
}

void saveCode(const String& name, const IrCode& code) {
  bool replaced = false;
  if (code_store::put(name, code, &replaced)) {
    Serial.printf("%s '%s': %s\r\n", replaced ? "Replaced" : "Saved",
                  name.c_str(), code.toString().c_str());
  } else {
    Serial.printf("Could not save '%s' (storage error).\r\n", name.c_str());
  }
}

// ---- commands -------------------------------------------------------------

void cmdLast() {
  if (!requireCapture()) return;
  Serial.print("Last capture: ");
  Serial.println(lastCapture.toString());
}

void cmdReplay() {
  if (requireCapture()) reportSend(lastCapture);
}

void cmdBurst(const String& args) {
  if (!requireCapture()) return;
  String nStr, msStr;
  splitFirst(args, nStr, msStr);
  long n = nStr.toInt();
  long ms = msStr.isEmpty() ? 1000 : msStr.toInt();
  if (n <= 0 || n > 1000 || ms < 100) {
    Serial.println("Usage: burst <n 1-1000> [ms >= 100]");
    return;
  }
  Serial.printf("Sending %ld times, every %ld ms. Any key aborts.\r\n", n, ms);
  for (long i = 1; i <= n; i++) {
    Serial.printf("[%ld/%ld] ", i, n);
    reportSend(lastCapture);
    uint32_t until = millis() + ms;
    while (static_cast<int32_t>(millis() - until) < 0) {
      if (Serial.available()) {
        while (Serial.available()) Serial.read();
        Serial.println("Burst aborted.");
        return;
      }
      delay(10);
    }
  }
}

void cmdSend(const String& args) {
  if (args.isEmpty()) {
    Serial.println("Usage: send <name>  or  send <PROTO> <hex> [bits]");
    return;
  }
  IrCode code;
  if (args.indexOf(' ') < 0) {
    // One word: a saved code.
    String name = args;
    name.toLowerCase();
    if (!code_store::get(name, code)) {
      Serial.printf("No saved code '%s'. Type 'list'.\r\n", name.c_str());
      return;
    }
    Serial.printf("[%s] ", name.c_str());
  } else if (!parseCode(args, code)) {
    return;
  }
  reportSend(code);
}

// Loopback self-test: transmit with the receiver on and check that the
// reflection decodes to exactly the code we sent. Validates the whole TX path
// (pin, LEDs, carrier, timing) without the target device.
void cmdLoopback(const String& args) {
  IrCode code;
  String label;
  if (args.isEmpty()) {
    if (!requireCapture()) return;
    code = lastCapture;
    label = "last capture";
  } else {
    label = args;
    label.toLowerCase();
    if (!code_store::get(label, code)) {
      Serial.printf("No saved code '%s'. Type 'list'.\r\n", label.c_str());
      return;
    }
  }
  if (code.protocol == decode_type_t::UNKNOWN) {
    Serial.println("Loopback needs a decoded protocol (raw codes can't be "
                   "compared exactly).");
    return;
  }

  decode_results r;
  while (ir_rx::poll(r)) ir_rx::resume();  // drop anything pending

  Serial.printf("Loopback '%s': TX %s\r\n", label.c_str(),
                code.toString().c_str());
  ir_tx::sendWithRxOn(code);

  uint32_t until = millis() + 800;
  while (static_cast<int32_t>(millis() - until) < 0) {
    if (ir_rx::poll(r)) {
      IrCode rx = IrCode::fromResult(r);
      ir_rx::resume();
      bool same = rx.protocol == code.protocol &&
                  (code.isState()
                       ? rx.nbytes == code.nbytes &&
                             memcmp(rx.state, code.state, code.nbytes) == 0
                       : rx.value == code.value && rx.bits == code.bits);
      Serial.printf("  RX: %s\r\n", rx.toString().c_str());
      Serial.println(same ? "  PASS: received exactly what was sent"
                          : "  FAIL: received code differs from what was sent");
      if (!same) {
        // First/last raw timings (µs, mark/space alternating) for diagnosis.
        uint16_t* t = resultToRawArray(&r);
        uint16_t n = getCorrectedRawLength(&r);
        Serial.print("  raw:");
        for (uint16_t i = 0; i < n; i++) Serial.printf(" %u", t[i]);
        Serial.println();
        delete[] t;
      }
      return;
    }
    delay(5);
  }
  Serial.println("  NO ECHO: nothing received. Hold a white card 5-10 cm in "
                 "front of the module and retry.");
}

void cmdLearn(const String& args) {
  String nameArg, secArg, err;
  splitFirst(args, nameArg, secArg);
  long sec = secArg.isEmpty() ? kDefaultLearnSec : secArg.toInt();
  if (sec < 1) sec = 0;  // let learn::start report the range error
  if (!learn::start(nameArg, sec, err)) Serial.println(err);
}

void cmdCancel() {
  if (!learn::cancel()) Serial.println("Not learning.");
}

void cmdHotspot(const String& args) {
  String sub, rest;
  splitFirst(args, sub, rest);
  sub.toLowerCase();

  if (sub.isEmpty() || sub == "status") {
    net::printStatus();
  } else if (sub == "name") {
    // Rest of the line, so names may contain spaces.
    if (rest.isEmpty() || rest.length() > 32) {
      Serial.println("Hotspot name must be 1-32 characters.");
      return;
    }
    Serial.println("Restarting hotspot; phones must rejoin.");
    if (!net::setSsid(rest)) Serial.println("Could not change the name.");
  } else if (sub == "password" || sub == "pass") {
    if (rest.length() < 8 || rest.length() > 63) {
      Serial.println("Password must be 8-63 characters.");
      return;
    }
    Serial.println("Restarting hotspot; phones must rejoin.");
    if (!net::setPassword(rest)) Serial.println("Could not change the password.");
  } else if (sub == "reset") {
    Serial.println("Restarting hotspot; phones must rejoin.");
    net::resetDefaults();
  } else {
    Serial.println("Usage: hotspot | hotspot name <name> | "
                   "hotspot password <pw> | hotspot reset");
  }
}

void cmdSave(const String& args) {
  String name;
  if (!takeName(args, name) || !requireCapture()) return;
  saveCode(name, lastCapture);
}

void cmdAdd(const String& args) {
  String nameArg, rest, name;
  splitFirst(args, nameArg, rest);
  if (!takeName(nameArg, name)) return;
  IrCode code;
  if (parseCode(rest, code)) saveCode(name, code);
}

void cmdList() {
  auto names = code_store::names();
  Serial.printf("%u saved codes (%u / %u bytes used)\r\n", names.size(),
                code_store::usedBytes(), code_store::totalBytes());
  IrCode code;
  for (const String& name : names) {
    if (code_store::get(name, code)) {
      Serial.printf("  %-24s %s\r\n", name.c_str(), code.toString().c_str());
    }
  }
}

void cmdShow(const String& args) {
  String name;
  if (!takeName(args, name)) return;
  IrCode code;
  if (!code_store::get(name, code)) {
    Serial.printf("No saved code '%s'.\r\n", name.c_str());
    return;
  }
  Serial.printf("%s: %s\r\n", name.c_str(), code.toString().c_str());
  if (code.protocol == decode_type_t::UNKNOWN) {
    Serial.print("  raw: ");
    for (size_t i = 0; i < code.raw.size(); i++) {
      Serial.print(code.raw[i]);
      Serial.print(i + 1 < code.raw.size() ? "," : "\r\n");
    }
  }
}

void cmdDelete(const String& args) {
  String name;
  if (!takeName(args, name)) return;
  if (code_store::remove(name)) {
    Serial.printf("Deleted '%s'.\r\n", name.c_str());
  } else {
    Serial.printf("No saved code '%s'.\r\n", name.c_str());
  }
}

void cmdClear(const String& args) {
  if (args != "yes") {
    Serial.printf("This deletes all %u saved codes. Type 'clear yes' to "
                  "confirm.\r\n", code_store::count());
    return;
  }
  Serial.println(code_store::clear() ? "All saved codes deleted."
                                     : "Clear failed (storage error).");
}

void run(String cmdLine) {
  cmdLine.trim();
  if (cmdLine.isEmpty()) return;

  String cmd, args;
  splitFirst(cmdLine, cmd, args);
  cmd.toLowerCase();

  if (cmd == "help" || cmd == "h" || cmd == "?") printHelp();
  else if (cmd == "v") {
    verboseOn = !verboseOn;
    Serial.printf("Verbose output: %s\r\n", verboseOn ? "ON" : "OFF");
  }
  else if (cmd == "last") cmdLast();
  else if (cmd == "replay" || cmd == "r") cmdReplay();
  else if (cmd == "burst") cmdBurst(args);
  else if (cmd == "send") cmdSend(args);
  else if (cmd == "learn") cmdLearn(args);
  else if (cmd == "loopback" || cmd == "selftest") cmdLoopback(args);
  else if (cmd == "cancel") cmdCancel();
  else if (cmd == "save") cmdSave(args);
  else if (cmd == "add") cmdAdd(args);
  else if (cmd == "list" || cmd == "ls") cmdList();
  else if (cmd == "show") cmdShow(args);
  else if (cmd == "delete" || cmd == "del" || cmd == "rm") cmdDelete(args);
  else if (cmd == "clear") cmdClear(args);
  else if (cmd == "hotspot" || cmd == "wifi") cmdHotspot(args);
  else Serial.printf("Unknown command '%s'. Type 'help'.\r\n", cmd.c_str());
}
}  // namespace

void begin() {
  line.reserve(128);
  printHelp();
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r' || c == '\n') {
      if (line.length()) {
        run(line);
        line = "";
      }
    } else if (c == '\b' || c == 0x7F) {
      if (line.length()) line.remove(line.length() - 1);
    } else if (line.length() < 200) {
      line += c;
    }
  }
}

void onCapture(const IrCode& code) { lastCapture = code; }

bool verbose() { return verboseOn; }

}  // namespace cli
