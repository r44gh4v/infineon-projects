"""Serial-speed test for e84-shell >= 0.5.0 (R44-118). Exit code 0 = all checks passed.

  1. boots at 115200; "baud" status
  2. same-rate switch 115200 -> 115200 (proves the clock divider is writable from the non-secure core)
  3. revert: ask for 2 Mbaud but never confirm -> board must come back at 115200 by itself
  4. handshake at 1000000 / 2000000 via Board(baud=...)
  5. throughput: "stream 100 all" (radar on) for N s at each rate: lines/s, bad lines, rx errors
  6. back at 115200 afterwards

usage: python baud_test.py [KIT] [SECONDS_PER_RATE]
"""
import json
import sys
import time
from pathlib import Path

import serial

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import e84  # noqa: E402

kit = sys.argv[1] if len(sys.argv) > 1 else None
secs = int(sys.argv[2]) if len(sys.argv) > 2 else 15
k = e84.pick_kit(kit)
results = []


def check(name, cond, detail=""):
    results.append(bool(cond))
    print(f"[{'PASS' if cond else 'FAIL'}] {name} {detail}")


def raw_lines(ser, dur):
    out, end, buf = [], time.time() + dur, b""
    while time.time() < end:
        buf += ser.read(4096)
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            out.append(line.strip())
    return out


# 1 + 2: status and same-rate switch through the normal handshake
with e84.Board(kit) as b:
    info = b.info()
    check("firmware >= 0.5.0 at 115200", info and info.get("ver", "0") >= "0.5.0" and info.get("baud") == 115200,
          f"ver={info and info.get('ver')} baud={info and info.get('baud')}")
    st = b.cmd("baud")
    print("   baud status:", st)
    try:
        r = b.set_baud(115200)
        check("same-rate switch (divider writable from NS)", b.cmd("ping") is not None, str(r))
    except Exception as e:  # noqa: BLE001
        check("same-rate switch (divider writable from NS)", False, repr(e))

# 3: revert path with a raw port: request 2 Mbaud and never confirm
s = serial.Serial(k["port"], 115200, timeout=0.1)
s.reset_input_buffer()
s.write(b"\nbaud 2000000\n")
ack = [l for l in raw_lines(s, 0.5) if l.startswith(b"{")]
check("ack at old rate", any(b'"cmd":"baud"' in l for l in ack), str(ack[:1]))
s.baudrate = 115200          # stay at 115200 and wait for the board's 2 s revert
lines = raw_lines(s, 3.0)
check("board reverts to 115200 by itself", any(b'"reverted":true' in l for l in lines),
      str([l for l in lines if l.startswith(b"{")][:2]))
s.write(b"\nping\n")
check("answers at 115200 after revert", any(b"pong" in l for l in raw_lines(s, 0.6)))
s.close()

# 4 + 5: handshake and throughput per rate
for rate in (115200, 1000000, 2000000):
    try:
        with e84.Board(kit, baud=rate if rate != 115200 else None) as b:
            info = b.info()
            check(f"handshake {rate}", info and info.get("baud") == rate, f"info.baud={info and info.get('baud')}")
            b.cmd("radar on", timeout=4)
            e0 = b.cmd("baud") or {}
            b.ser.write(b"stream 100 all\n")
            good = bad = 0
            end = time.time() + secs
            buf = b""
            while time.time() < end:
                buf += b.ser.read(65536)
                while b"\n" in buf:
                    line, buf = buf.split(b"\n", 1)
                    line = line.strip()
                    if not line:
                        continue
                    try:
                        d = json.loads(line)
                        good += "t" in d
                    except ValueError:
                        bad += 1
            b.ser.write(b"stream off\n")
            time.sleep(0.3)
            b.ser.reset_input_buffer()
            e1 = b.cmd("baud") or {}
            errs = {kk: e1.get(kk, 0) - e0.get(kk, 0) for kk in ("rx_frame_err", "rx_overflow")}
            print(f"   {rate:>8} baud: {good / secs:6.1f} samples/s, bad lines {bad}, firmware rx errors {errs}")
            check(f"stream clean at {rate}", bad == 0 and all(v == 0 for v in errs.values()) and good > 0)
    except Exception as e:  # noqa: BLE001
        check(f"rate {rate}", False, repr(e))

# 6: closed Boards restore 115200
with e84.Board(kit) as b:
    info = b.info()
    check("back at 115200 after the test", info and info.get("baud") == 115200)
    print("   baud status:", b.cmd("baud"))

print("ALL PASS" if all(results) else f"{results.count(False)} FAILED")
sys.exit(0 if all(results) else 1)
