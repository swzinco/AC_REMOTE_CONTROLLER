#include "ir_code.h"

#include <IRsend.h>
#include <string.h>

String normalizeHex(String s) {
  s.replace(" ", "");
  if (s.startsWith("0x") || s.startsWith("0X")) s = s.substring(2);
  s.toUpperCase();
  for (size_t i = 0; i < s.length(); i++) {
    if (!isxdigit(static_cast<unsigned char>(s[i]))) return String();
  }
  return s;
}

IrCode IrCode::fromResult(const decode_results& r) {
  IrCode c;
  c.protocol = r.decode_type;
  c.bits = r.bits;
  c.repeat = r.repeat;
  c.overflow = r.overflow;

  if (c.protocol == decode_type_t::UNKNOWN) {
    uint16_t* timings = resultToRawArray(&r);  // allocated with new[]
    uint16_t len = getCorrectedRawLength(&r);
    c.raw.assign(timings, timings + len);
    delete[] timings;
  } else if (c.isState()) {
    c.nbytes = min<uint16_t>(r.bits / 8, kStateSizeMax);
    memcpy(c.state, r.state, c.nbytes);
  } else {
    c.value = r.value;
  }
  return c;
}

String IrCode::stateHex() const {
  String s;
  s.reserve(nbytes * 2);
  char hex[3];
  for (uint16_t i = 0; i < nbytes; i++) {
    snprintf(hex, sizeof(hex), "%02X", state[i]);
    s += hex;
  }
  return s;
}

bool IrCode::setStateHex(const String& in) {
  String hex = normalizeHex(in);
  if (hex.isEmpty() || hex.length() % 2 != 0 ||
      hex.length() / 2 > kStateSizeMax) {
    return false;
  }
  nbytes = hex.length() / 2;
  for (uint16_t i = 0; i < nbytes; i++) {
    state[i] = strtoul(hex.substring(i * 2, i * 2 + 2).c_str(), nullptr, 16);
  }
  bits = nbytes * 8;
  return true;
}

void IrCode::toJson(JsonObject o) const {
  o["protocol"] = typeToString(protocol);
  o["bits"] = bits;
  if (protocol == decode_type_t::UNKNOWN) {
    JsonArray a = o["raw"].to<JsonArray>();
    for (uint16_t t : raw) a.add(t);
  } else if (isState()) {
    o["state"] = stateHex();
  } else {
    o["value"] = uint64ToString(value, 16);
  }
}

bool IrCode::fromJson(JsonObjectConst o, IrCode& out) {
  out = IrCode();
  const char* proto = o["protocol"] | "";
  out.protocol = strToDecodeType(proto);
  out.bits = o["bits"] | 0;

  if (out.protocol == decode_type_t::UNKNOWN) {
    // strToDecodeType also returns UNKNOWN for names it doesn't know;
    // only accept it when raw timings are present.
    for (uint16_t t : o["raw"].as<JsonArrayConst>()) out.raw.push_back(t);
  } else if (out.isState()) {
    if (!out.setStateHex(o["state"] | "")) return false;
  } else {
    String hex = normalizeHex(o["value"] | "");
    if (hex.isEmpty() || hex.length() > 16) return false;
    out.value = strtoull(hex.c_str(), nullptr, 16);
    if (out.bits == 0) out.bits = IRsend::defaultBits(out.protocol);
  }
  return out.valid();
}

String IrCode::toString() const {
  String s = typeToString(protocol);
  if (protocol == decode_type_t::UNKNOWN) {
    s += " raw ";
    s += raw.size();
    s += " timings";
    return s;
  }
  s += " ";
  s += bits;
  s += " bits ";
  if (isState()) {
    s += stateHex();
  } else {
    s += "0x";
    s += uint64ToString(value, 16);
  }
  return s;
}
