# Hands-Free Laser Pointer

Engineering Exploration project (MGM University). A teacher wears a small **ring** with a motion
sensor; tilting the hand aims a laser on a **base station** at the board, so no hand-held pointer.

```
RING (wearable)                                   BASE STATION
MPU6050 --I2C--> Pro Mini 5V/16MHz --> HC-05  ~~BT~~>  HC-05 --> Nano --> 2x SG90 (pan D9 / tilt D10)
 roll/pitch        filter + send       (master)        (slave)           \--> laser (D11)
```

## How it works
- **Ring**: the Pro Mini reads the MPU6050, fuses gyro + accelerometer with a complementary filter
  (2 s gyro calibration at power-on), and sends `roll,pitch` lines ~16 times/s over Bluetooth.
- **Link**: the ring's HC-05 is configured as master and auto-connects to the base HC-05.
- **Base**: the Nano maps ±45° of hand tilt to the full servo range, moves the servos with a speed
  limit, and keeps the laser on only while valid data arrives (**laser off after 500 ms without data**).

## Repo layout
| Path | What |
|---|---|
| `firmware/ring/ring_tx` | Ring firmware (MPU6050 → Bluetooth) |
| `firmware/base/base_rx` | Base firmware (Bluetooth → servos + laser) |
| `firmware/ring/hc05_at` | One-time AT bridge to make the ring HC-05 master |
| `firmware/ring/mpu6050_test`, `i2c_diag`, `bt_fake` | Bench tests used to bring each part up alone |
| `tools/upload.py` | Pro Mini uploader (stdlib Python): works around avrdude/old-bootloader sync bug, verifies every page |
| `tools/bt_read.py` | Read the ring's angles on a Linux laptop over Bluetooth (stdlib) |
| `docs/` | Concept and early circuit diagrams (the wiring tables in `CLAUDE.md` are authoritative) |

## Build and upload
Needs `arduino-cli` with the `arduino:avr` core. Python tools need only Python 3 (no packages).

```bash
# Ring (Pro Mini, 5V/16 MHz, via FT232RL): compile, then flash with the custom uploader
arduino-cli compile --fqbn arduino:avr:pro:cpu=16MHzatmega328 --output-dir build/ring_tx firmware/ring/ring_tx
python3 -I tools/upload.py build/ring_tx/ring_tx.ino.hex /dev/ttyUSB0 10 9600

# Base (Nano, Optiboot)
arduino-cli compile --fqbn arduino:avr:nano:cpu=atmega328 --output-dir build/base_rx firmware/base/base_rx
arduino-cli upload -p /dev/ttyUSB0 --fqbn arduino:avr:nano:cpu=atmega328 --input-dir build/base_rx firmware/base/base_rx
```

Wiring, toolchain notes and the phase-by-phase status live in [`CLAUDE.md`](CLAUDE.md); current
state and open issues in [`PROGRESS.md`](PROGRESS.md).

## Safety
Use a Class 2 laser (≤1 mW) only. Never aim it at eyes. The base turns the laser off whenever the
ring's data stops (ring off, Bluetooth lost).
