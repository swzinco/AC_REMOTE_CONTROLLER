#include "capture_log.h"

namespace capture_log {

namespace {
Entry ring[kSize];
uint32_t nextId = 1;
}  // namespace

void add(const IrCode& code) {
  Entry& e = ring[(nextId - 1) % kSize];
  e.id = nextId++;
  e.ms = millis();
  e.code = code;
}

uint32_t latestId() { return nextId - 1; }

void forEachSince(uint32_t since, const std::function<void(const Entry&)>& fn) {
  uint32_t latest = latestId();
  uint32_t oldest = latest >= kSize ? latest - kSize + 1 : 1;
  for (uint32_t id = max(since + 1, oldest); id <= latest; id++) {
    fn(ring[(id - 1) % kSize]);
  }
}

}  // namespace capture_log
