# Phase 4: RX Test Log

**Date:**
**Tester:**
**Board:** ESP32-DevKitC
**Module power:** 3.3 V / 5 V (circle one)
**Firmware:** Phase 4 build

## 1. Wiring check

- [ ] Red → 3V3
- [ ] Black → GND
- [ ] White → GPIO 25 (TX, unused in this phase)
- [ ] Green → GPIO 26 (RX)
- [ ] Bulk capacitor across VCC–GND
- [ ] Boot banner shows `TX pin: GPIO 25` / `RX pin: GPIO 26`

## 2. Remotes tested

| # | Device / brand | Remote model | Detected protocol |
|---|---|---|---|
| 1 | Air conditioner (brand TBD) | | BLUESTARHEAVY (104 bits / 13-byte state, AC protocol) |
| 2 | | | |

### Remote 1: first captures (button names TBD)

AC remotes send the **whole state** (mode, temperature, fan…) on every press, so pressing the same button twice can give different codes. For AC remotes, replace the consistency test in section 4 with: *same remote setting → same state*.

| Frame | State (13 bytes) | Differs from frame 1 at |
|---|---|---|
| 1 | `2A 80 28 D0 02 E5 04 4D 00 80 30 03 23` | n/a |
| 2 | `2A 00 29 D0 02 E5 04 4D 00 80 B1 02 23` | bytes 1, 2, 10, 11 |
| 3 | `2A 00 28 D0 02 E5 04 4D 00 80 B0 02 23` | bytes 1, 10, 11 |
| 4 | `2A 00 29 D0 02 E5 04 4D 00 80 B1 02 23` | identical to frame 2 |

The library can send this protocol (`irsend.send(BLUESTARHEAVY, state, 13)`) but has no decoder for its settings, so no `AC:` line is printed.

### Remote 1: second session (button names TBD)

| Frame | State (13 bytes) | Notes |
|---|---|---|
| 1 | `2A 00 2A D0 02 DD 04 45 00 80 A2 02 23` | |
| 2 | `2A 00 29 D0 02 DD 04 45 00 80 A1 02 23` | |
| 3 | `2A 01 29 D0 02 DD 04 45 00 80 A2 02 23` | |
| 4 | `2A 00 29 D0 02 DD 04 45 00 80 A1 02 23` | identical to frame 2 |
| 5 | `2A 01 29 D0 02 DD 04 45 00 80 A2 02 23` | identical to frame 3 |

Repeated states decode identically, so reception is reliable.

### Protocol findings so far

| Byte | Observed values | Meaning (so far) |
|---|---|---|
| 0 | always `2A` | Header / fixed |
| 1 | `00`, `01`, `80` | Probably the button or command that was pressed. Unconfirmed |
| 2 | `28`, `29`, `2A` | A setting (low nibble changes). Unconfirmed |
| 5, 7 | `E5`/`DD`, `4D`/`45` | Changed between sessions. Unconfirmed |
| 10 | varies | **Checksum = (byte1 + … + byte9) & 0xFF.** Verified on every distinct frame |
| 11 | `02`, `03` | Unconfirmed |
| 12 | always `23` | Footer / fixed |

**Consequence for Phase 5+:** replaying captured states as-is is safe. To *build* a state (e.g. set the temperature directly), recompute byte 10 after changing any of bytes 1–9.

## 3. Button codes (feeds Phase 5)

Copy `Protocol`, `Bits` and `Value` from the serial monitor. For UNKNOWN or AC remotes, turn on verbose mode (`v`) and save the raw array or state.

| Remote # | Button | Protocol | Bits | Value / State | Notes |
|---|---|---|---|---|---|
| 1 | Power | | | | |
| 1 | Vol + | | | | |
| 1 | Vol − | | | | |
| 1 | Ch + | | | | |
| 1 | Mute | | | | |

## 4. Consistency test

Press each button 10 times from about 1 m. Pass = at least 9 of 10 identical decodes (ignore frames marked `Repeat: yes`).

| Button | Identical / 10 | Pass? |
|---|---|---|
| | | |

## 5. Receive range

Test on-axis and at 30° off-axis.

| Distance | On-axis OK? | 30° OK? |
|---|---|---|
| 1 m | | |
| 3 m | | |
| 5 m | | |
| 8 m | | |

## 6. Issues / observations

-
