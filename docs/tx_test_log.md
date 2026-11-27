# Phase 5: TX Test Log

**Date:**
**Tester:**
**Module power:** 3.3 V / 5 V (circle one)
**Target device:** Air conditioner (BLUESTARHEAVY protocol)

## 1. Wiring check

- [ ] White → GPIO 25 (TX)
- [ ] Green → GPIO 26 (RX)
- [ ] Red → 3V3, Black → GND
- [ ] Bulk capacitor across VCC–GND

## 2. LED check (camera)

Look at the IR LEDs through a phone camera (the front camera often works best) and run `burst 10`.

- [ ] LEDs visibly flash on every send

## 3. Functional test

1. Turn the AC on with its own remote, and check the ESP32 captured the frame.
2. Change a setting with the remote (e.g. temp down), so the AC differs from the captured state.
3. Type `replay`. The AC should beep and return to the captured setting.

| Captured state | Command | AC reacted? | Notes |
|---|---|---|---|
| | `replay` | | |
| | `send BLUESTARHEAVY <hex>` | | |

## 4. Range test

Use `burst 5 2000` at each distance. Count the beeps.

| Distance | On-axis (x/5) | 30° off-axis (x/5) |
|---|---|---|
| 1 m | | |
| 3 m | | |
| 5 m | | |
| 8 m | | |

## 5. Stability

- [ ] `burst 100 200` completes with no reset (no `ets Jul 29 2019` boot banner mid-run)

## 6. Issues / observations

-
