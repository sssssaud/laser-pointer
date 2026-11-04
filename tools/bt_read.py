#!/usr/bin/env python3
"""Read the ring's "<roll>,<pitch>" lines over Bluetooth (HC-05, RFCOMM channel 1) on the laptop.
Pair once first: bluetoothctl -> pair <MAC> (PIN 1234) -> trust <MAC>. Stdlib only (Linux).

usage: python3 -I tools/bt_read.py [MAC=20:26:01:00:41:3F] [seconds=10]
"""
import socket, sys, time

mac = sys.argv[1] if len(sys.argv) > 1 else "20:26:01:00:41:3F"
secs = float(sys.argv[2]) if len(sys.argv) > 2 else 10

s = socket.socket(socket.AF_BLUETOOTH, socket.SOCK_STREAM, socket.BTPROTO_RFCOMM)
s.settimeout(10)
try:
    s.connect((mac, 1))
except OSError as e:
    sys.exit(f"connect to {mac} failed: {e} (powered? paired? another device already connected?)")
print(f"connected to {mac}", flush=True)
s.settimeout(1)

buf, good, bad, end = b"", [], 0, time.time() + secs
while time.time() < end:
    try:
        chunk = s.recv(256)
    except socket.timeout:
        continue
    if not chunk:
        break
    buf += chunk
    *lines, buf = buf.split(b"\n")
    for raw in lines:
        try:
            roll, pitch = (float(v) for v in raw.decode().strip().split(","))
            good.append((roll, pitch))
        except ValueError:                                  # garbled or partial line
            bad += 1
s.close()

print(f"{len(good)} good lines, {bad} bad in {secs:g} s ({len(good) / secs:.1f}/s)")
if good:
    step = max(1, len(good) // 10)
    print("sample:", "  ".join(f"{r:.1f},{p:.1f}" for r, p in good[::step]))
    print(f"roll {min(r for r, _ in good):.1f}..{max(r for r, _ in good):.1f} | "
          f"pitch {min(p for _, p in good):.1f}..{max(p for _, p in good):.1f}")
