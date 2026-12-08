# Progress

Last updated: 2026-11-04

## Status
| Phase | What | State |
|---|---|---|
| 1 | Pro Mini uploads | Done (FT232RL with DTR, 5V, `tools/upload.py`) |
| 2 | MPU6050 roll/pitch + gyro calibration | Done (still ≈ 0 / 1.5°, tilt ±35–75°) |
| 3 | Ring HC-05 sends angles over Bluetooth | Done (465 lines / 0 bad in 30 s, laptop as receiver) |
| 4 | Base Nano receives angles | Done (ring HC-05 = master, bound to base HC-05) |
| 5 | Servos follow, laser on D11 | Code done; **working, but resets under load** (see issues) |
| 6 | Battery, enclosure, tuning | Pending |

## Open issues
1. **Power brownouts (blocker for Phase 5)**: two SG90s + Nano + ring + 2 HC-05s on one laptop USB
   port. Fast servo moves dip 5V → everything restarts, Bluetooth drops, laser/servos stop.
   Software mitigations in place (staggered servo start, 4°/step speed limit, 1° deadband).
   Real fix: 2A charger instead of the laptop, 470 µF across servo 5V, or servos on their own 5V
   supply with common GND.
2. **Battery plan**: the board is 5V/16 MHz; a 3.7V Li-ion into RAW is out of spec → MT3608 boost to 5V.
3. **Laser cutoff test** not yet done properly: pull the *ring HC-05's* VCC (not only the Pro Mini's)
   and confirm the laser goes off within 0.5 s.
4. The FT232RL is a clone: it sometimes drops/duplicates bytes on the board→laptop line. Uploads are
   safe (verified per page); don't trust Serial byte counts.

## Next
Fix power (issue 1) → laser cutoff test → servo direction check → Phase 6.

## Demo 2026-12-09: checklist
**Get today:** 470–1000 µF 16V electrolytic capacitor · 2A phone charger · 2nd USB cable (same socket type as the
boards) · power bank (for a wireless ring) · tape / rubber band to strap the ring to a finger.

**Power for the demo**
- Base (Nano + 2 servos + laser + HC-05): 2A charger → Nano USB. Capacitor: + leg to servo 5V, striped − to GND.
- Ring: power bank → USB → FT232RL (jumper 5V) → Pro Mini VCC/GND. Fallback: 2 long wires from the base 5V/GND.

**Test tonight:** ring still 2 s at power-on → laser on, servos centred → tilt both ways (servo direction right?)
→ run 5 min without a reset → switch the ring off: laser off within 0.5 s → mount laser straight ahead
→ **record a video of it working** (plan B).

**On stage:** base on, ring on and still for 2 s, wait ~10 s for both HC-05s to double-blink, tilt the hand,
then switch the ring off to show the laser safety cutoff. Never aim the laser at people.
