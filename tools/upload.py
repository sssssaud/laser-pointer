#!/usr/bin/env python3
"""Flash an Arduino Pro Mini (old ATmegaBOOT, STK500v1) one command at a time, then show its Serial.

Why not avrdude: avrdude sends three sync commands back to back; this old bootloader's
2-byte UART buffer overruns, it miscounts errors and jumps to the sketch mid-upload
("expects sync byte 0x14 but got 0xe0"). Waiting for every reply avoids that.

Reset: pulses DTR (FTDI DTR -> Pro Mini DTR/GRN). On an adapter without DTR, tap RESET;
the sync loop keeps asking for 120 s.

usage: python3 -I tools/upload.py <file.hex> [port=/dev/ttyUSB0] [serial_seconds=20] [serial_baud=9600]
       python3 -I tools/upload.py --selftest
"""
import fcntl, os, select, struct, sys, termios, time

PAGE = 128                                   # ATmega328P flash page, bytes
TIOCMBIS, TIOCMBIC, DTR = 0x5416, 0x5417, struct.pack("I", 0x002)
OK = b"\x14\x10"


def parse_hex(text):
    """Intel HEX -> {byte_address: value}. Checks every record's checksum."""
    mem, base = {}, 0
    for n, line in enumerate(text.splitlines(), 1):
        line = line.strip()
        if not line:
            continue
        if not line.startswith(":"):
            raise ValueError(f"line {n}: not an Intel HEX record")
        rec = bytes.fromhex(line[1:])
        if sum(rec) & 0xFF:
            raise ValueError(f"line {n}: bad checksum")
        count, addr, kind, data = rec[0], (rec[1] << 8) | rec[2], rec[3], rec[4:-1]
        if len(data) != count:
            raise ValueError(f"line {n}: length mismatch")
        if kind == 0x00:
            for i, b in enumerate(data):
                mem[base + addr + i] = b
        elif kind == 0x01:
            break
        elif kind == 0x02:
            base = int.from_bytes(data, "big") << 4
        elif kind == 0x04:
            base = int.from_bytes(data, "big") << 16
    return mem


def pages(mem):
    """{addr: byte} -> sorted [(page_start, 128 bytes)], gaps padded with 0xFF."""
    out = {}
    for addr, b in mem.items():
        start = addr - addr % PAGE
        out.setdefault(start, bytearray(b"\xff" * PAGE))[addr - start] = b
    return sorted((s, bytes(p)) for s, p in out.items())


def open_port(port, baud):
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    a = termios.tcgetattr(fd)
    a[0] = a[1] = a[3] = 0
    a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL      # raw 8N1, no HUPCL
    a[4] = a[5] = getattr(termios, f"B{baud}")
    a[6][termios.VMIN] = a[6][termios.VTIME] = 0
    termios.tcsetattr(fd, termios.TCSANOW, a)
    return fd


def read_n(fd, n, timeout):
    buf, end = b"", time.time() + timeout
    while len(buf) < n and time.time() < end:
        if select.select([fd], [], [], 0.01)[0]:
            buf += os.read(fd, n - len(buf))
    return buf


def cmd(fd, payload, reply_len=0, timeout=0.5):
    """Send one STK500 command, wait for 0x14 <reply_len bytes> 0x10, return the middle."""
    os.write(fd, payload + b" ")
    r = read_n(fd, reply_len + 2, timeout)
    if len(r) != reply_len + 2 or r[0] != 0x14 or r[-1] != 0x10:
        raise IOError(f"command {payload[:1]!r}: bad reply {r.hex(' ') or '(none)'}")
    return r[1:-1]


def sync(fd, wait_s):
    fcntl.ioctl(fd, TIOCMBIC, DTR); time.sleep(0.25)
    fcntl.ioctl(fd, TIOCMBIS, DTR)                          # falling edge -> reset via the 0.1 uF cap
    time.sleep(0.05)
    end = time.time() + wait_s
    while time.time() < end:
        termios.tcflush(fd, termios.TCIFLUSH)
        os.write(fd, b"0 ")
        if read_n(fd, 2, 0.06) == OK:
            termios.tcflush(fd, termios.TCIFLUSH)
            return True
    return False


def retry(fd, step, tries=5):
    """Run step(); on a garbled reply, flush, re-sync (no reset) and run it again.
    ponytail: blind retry is safe because every page is read back and compared at the end."""
    for attempt in range(tries):
        try:
            return step()
        except IOError as e:
            err = e
            time.sleep(0.05)
            for _ in range(10):
                termios.tcflush(fd, termios.TCIFLUSH)
                os.write(fd, b"0 ")
                if read_n(fd, 2, 0.06) == OK:
                    break
    raise err


def flash(fd, page_list):
    if retry(fd, lambda: cmd(fd, b"u", 3)) != b"\x1e\x95\x0f":
        raise IOError("chip signature is not ATmega328P")
    retry(fd, lambda: cmd(fd, b"P"))                        # enter programming mode

    def addr(start):
        word = start // 2
        cmd(fd, b"U" + bytes([word & 0xFF, word >> 8]))

    def write(start, data):
        addr(start)
        cmd(fd, b"d\x00\x80F" + data, timeout=1.0)          # write one page

    def check(start, data):
        addr(start)
        if cmd(fd, b"t\x00\x80F", PAGE, timeout=1.0) != data:
            raise IOError(f"verify mismatch at 0x{start:04x}")

    for start, data in page_list:
        retry(fd, lambda: write(start, data))
    for start, data in page_list:                           # read everything back
        retry(fd, lambda: check(start, data))
    retry(fd, lambda: cmd(fd, b"Q"))                        # leave programming mode; sketch starts


def selftest():
    mem = parse_hex(":0400000001020304F2\n:02000004000AF0\n:01000000AA55\n:00000001FF\n")
    assert mem[0] == 1 and mem[3] == 4 and mem[0xA0000] == 0xAA, mem
    p = pages({0: 1, 129: 2})
    assert [s for s, _ in p] == [0, 128] and p[0][1][:2] == b"\x01\xff" and p[1][1][1] == 2, p
    try:
        parse_hex(":0400000001020304F3")
        raise AssertionError("bad checksum not caught")
    except ValueError:
        pass
    print("selftest OK")


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    hexfile = sys.argv[1]
    port = sys.argv[2] if len(sys.argv) > 2 else "/dev/ttyUSB0"
    secs = float(sys.argv[3]) if len(sys.argv) > 3 else 20
    sbaud = int(sys.argv[4]) if len(sys.argv) > 4 else 9600
    with open(hexfile) as f:
        page_list = pages(parse_hex(f.read()))
    size = sum(len(d) for _, d in page_list)
    if page_list[-1][0] + PAGE > 30720:
        sys.exit("sketch overlaps the bootloader area (>30720 bytes)")

    fd = open_port(port, 57600)
    try:
        if not sync(fd, 120):
            sys.exit("NO SYNC: bootloader never answered (no DTR? tap RESET; check TXD->RXI, RXD->TXO)")
        flash(fd, page_list)
    finally:
        os.close(fd)
    print(f"UPLOAD OK: {len(page_list)} pages ({size} bytes) written and verified", flush=True)

    if secs > 0:
        time.sleep(0.3)
        fd = open_port(port, sbaud)
        out = read_n(fd, 10**9, secs).decode(errors="replace")
        os.close(fd)
        lines = [l for l in out.splitlines() if l.strip()]
        print(f"SERIAL {sbaud} baud, {secs:g} s, {len(lines)} lines:")
        print("\n".join(lines if len(lines) <= 16 else lines[:6] + ["..."] + lines[-8:]))


if __name__ == "__main__":
    main()
