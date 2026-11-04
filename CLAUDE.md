# Hands-Free Laser Pointer (Engineering Exploration project)

## The idea
Teachers have to hold and aim a laser pointer by hand. This device makes it hands-free:
the teacher wears a small **ring** with a motion sensor. The ring sends hand tilt angles over
Bluetooth to a **base station**, which uses two servos (pan + tilt) to aim a laser at the board.

```
RING (transmitter)                          BASE STATION (receiver)
MPU6050 --I2C--> Pro Mini 3.3V --UART--> HC-05  ~~BT~~>  HC-05 --UART--> Nano 5V --PWM--> 2x SG90 (pan/tilt)
                                                                              \--D11--> Laser (<=1 mW, Class 2)
```

## Hardware
### Ring
| Part | Notes |
|---|---|
| Arduino Pro Mini **5V / 16 MHz** (ATmega328P; clock verified 2026-11-04: Serial readable only at 2× the set baud when built for 8 MHz) | No USB; programmed through a USB-to-TTL converter. **Run it at 5V**: at 3.3V the 16 MHz chip is out of spec and long serial bursts got corrupted |
| MPU6050 (GY-521) | I2C address 0x68 |
| HC-05 (slave) | VCC needs 3.6–6V; 3.3V logic → with the 5V Pro Mini its RX needs the 1k/2k divider (like the base) |
| 3.7V Li-ion + TP4056 (with OUT+/OUT−) + slide switch | Added LAST |

### Base
Arduino Nano (5V, CH340), HC-05 (master), 2x SG90 servos on a pan-tilt bracket, laser module
(<=1 mW, Class 2), 5V USB supply, 1k/2k divider on HC-05 RX, 470 µF cap on servo 5V.

## Ring wiring (current plan)
### Programming / power for now: FTDI FT232RL → Pro Mini (since 2026-11-04; replaced a flaky PL2303 that had no DTR)
| FT232RL | Pro Mini |
|---|---|
| GND | GND |
| VCC (jumper on **5V**) | VCC (not RAW) |
| TXD | RXI |
| RXD | TXO |
| DTR | DTR/GRN (auto-reset, no button needed) |
| CTS | not connected |

Battery plan needs a rethink (open): a 3.7V Li-ion into RAW gives the 5V/16 MHz board only ~3.5V, out of spec again. Options: MT3608 boost to 5V, or accept it after testing.

### MPU6050 → Pro Mini
| MPU6050 | Pro Mini |
|---|---|
| VCC | VCC (3.3V) |
| GND | GND |
| SDA | A4 (inner pad, not on edge row) |
| SCL | A5 (inner pad, not on edge row) |
| XDA, XCL, AD0, INT | not connected |

### HC-05 → Pro Mini (wired + working 2026-11-04; module MAC 20:26:01:00:41:3F, PIN 1234, 9600 baud)
| HC-05 | Pro Mini |
|---|---|
| VCC | Pro Mini VCC (5V from the FTDI for now; battery plan open, see above) |
| GND | GND |
| TXD | D10 (SoftwareSerial RX) |
| RXD | D11 (SoftwareSerial TX) through a divider: D11 → 10k → RXD, RXD → 10k → 10k → GND (5V → 3.3V) |
Pins 0/1 stay free for uploading and Serial debugging.

### Battery (LAST step)
Battery+ → TP4056 B+, Battery− → B−, TP4056 OUT+ → switch → Pro Mini RAW (+ HC-05 VCC),
OUT− → GND. Disconnect battery while programming.

## Toolchain (user's laptop: Nobara Linux (Fedora-based, use dnf), arduino-cli 1.5.2, avr core 1.8.8)
- Board: "Arduino Pro or Pro Mini", processor **"ATmega328P (5V, 16 MHz)"**: the chip runs at 16 MHz. Code built for
  8 MHz runs at half speed and its Serial comes out at 2× baud (garbage); that was the 2026-11-04 "garbage" bug
- arduino-cli FQBN: `arduino:avr:pro:cpu=16MHzatmega328`
- Port: usually `/dev/ttyUSB0` (user is in `dialout`; brltty is not installed)
- **Upload with `tools/upload.py`, not `arduino-cli upload`.** avrdude sends 3 sync commands back to back; this Pro
  Mini's old bootloader (ATmegaBOOT, FW 1.16) overruns its 2-byte UART buffer and jumps to the sketch mid-upload
  (`expects sync byte 0x14 but got 0xe0`). `upload.py` waits for every reply, retries garbled ones, verifies every page,
  then prints Serial. Stdlib only. Works without DTR too (tap RESET within 120 s). Self-check: `python3 -I tools/upload.py --selftest`
  `arduino-cli compile --fqbn arduino:avr:pro:cpu=16MHzatmega328 --output-dir build/mpu6050_test16 firmware/ring/mpu6050_test`
  `python3 -I tools/upload.py build/mpu6050_test16/mpu6050_test.ino.hex /dev/ttyUSB0 20 9600`  (hex, port, Serial seconds, baud)
- Serial: 9600 baud (`arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=9600`)
- `firmware/ring/i2c_diag`: scans I2C with a timeout and prints SDA/SCL levels; use it whenever the MPU "disappears"

## Roadmap / status
| Phase | Task | Status |
|---|---|---|
| 1 | Pro Mini + USB-TTL wired, Blink uploaded | **Done, verified 2026-11-04**: 200 ms blink (16 MHz build) flashed + verified with `tools/upload.py` over the FTDI at 5V |
| 2 | MPU6050 wired, `firmware/ring/mpu6050_test` prints Roll/Pitch | **Done, verified on the Pro Mini 2026-11-04**: 2 s gyro calibration at startup (offsets X 117.6 / Y −130.4 raw ≈ 0.9 / −1.0 °/s) + start from accel angle. Still → Roll −0.1 / Pitch 1.5 (sensor sits ~1.5° tilted). Tilt test: Roll −34…+50°, Pitch −63…+74°, back to ~0 |
| 3 | HC-05 on ring: send FAKE angles first, then real ones | **3a done**: `firmware/ring/bt_fake` → laptop over BT (`tools/bt_read.py`): 157 good / 1 bad in 10 s, full ±45/±30 sweep. **3b**: `firmware/ring/ring_tx` (real angles, `roll,pitch\n` ~16/s) received over BT, 470 good / 0 bad in 30 s, still at −0.2/1.5. **Tilt over BT verified 20:35**: 465 good / 0 bad in 30 s, Roll −41.6…+65.3°, Pitch −73.7…+42.4°. **Phase 3 DONE** |
| 4 | Base: Nano + HC-05 receive and print angles | **Done 2026-11-04 22:32**: ring HC-05 set to MASTER via `firmware/ring/hc05_at` (ROLE=1, CMODE=0, BIND=2026,01,0037FC = base HC-05 20:26:01:00:37:FC; base HC-05 left at defaults, its RXD unconnected). Nano runs `firmware/base/base_rx`, prints `RX -1.0,0.9` from the ring over BT |
| 5 | Base: servos follow angles (map ±45° → 0–180°), laser on D11 | Code done in `base_rx` (pan D9, tilt D10, laser D11; strict line parsing; laser OFF after 500 ms without data). **Pending: wire servos + laser, test** |
| 6 | Battery/TP4056 on ring, enclosure, tuning (deadzone, smoothing, recalibrate button) | Pending |

Phase 2 result: flat → Roll≈0, Pitch≈1.5 (real mounting tilt); tilting swings both to ±35–75°.
Known tool issue: the FT232RL is a clone (kernel: "Unable to read latency timer"); it occasionally drops or
duplicates bytes on the board→laptop line. Uploads are safe (upload.py verifies every page); don't trust Serial byte counts.
Known limitation: yaw drifts (no magnetometer) — we use roll/pitch only.

## How to work with the user (important)
- The user (Saud) is a student. Map first: goal, steps, what can go wrong, fallback — then act.
- **One step at a time.** Give one small step, wait for him to confirm the result, then continue.
- Explain WHY for every wiring/code choice. Keep max 2–3 choices when asking him to decide.
- Test each module alone before integrating. Fake data before real hardware.
- You cannot see the hardware: ask him what the LED / Serial Monitor shows; diagnose before changing code.
- Never change the wiring plan silently; if you change it, say why and update this file.
- After each working state, commit to git (and push to GitHub when he has a remote) and update the status table above.
- Replies in English.

## Base wiring (Phase 4/5)
| Part | Nano |
|---|---|
| HC-05 VCC / GND / TXD | 5V / GND / D2 (RXD, EN, STATE empty) |
| Pan servo signal / Tilt servo signal | D9 / D10 (servo red → 5V, brown → GND, 470 µF across 5V-GND) |
| Laser module signal | D11 (− → GND) |
| Ring power (bench test) | Nano 5V → Pro Mini VCC, GND → GND |
Single-cable setup: the one USB cable goes to the FTDI, whose wires go to whichever board is being programmed.
