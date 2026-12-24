"""Strand e84-shell at a fast rate (as a killed host session would), then check that 115200 traffic alone
brings it back through the firmware's link watchdog (e84-shell >= 0.5.1).

Cases, each at 1M and 2M:
  ping    board idle at the fast rate, host sends plain lines at 115200
  kick    board idle at the fast rate, host sends only 32 NUL bytes (what e84.py / the dashboard do last)
  stream  board streaming 'all' at 100 Hz at the fast rate (busy main loop), host sends plain lines at 115200

A case passes only if the switch was really confirmed (so the board was stranded, not just pending), the
board answers at 115200 afterwards, and the watchdog counter fe_reverts went up (so the 2 s confirm timeout
didn't do the work). Usage: python dev/strand_test.py COMx            exit code 0 = all passed
"""
import json
import sys
import time

import serial

port = sys.argv[1] if len(sys.argv) > 1 else sys.exit(__doc__)


def lines(s, secs):
    out, end = [], time.time() + secs
    while time.time() < end:
        ln = s.readline()
        if ln:
            out.append(ln.strip())
    return out


def jline(raw):
    try:
        return json.loads(raw.decode(errors="replace"))
    except ValueError:
        return None


def baud_status():
    with serial.Serial(port, 115200, timeout=0.3) as s:
        for _ in range(3):
            s.reset_input_buffer()
            s.write(b"\nbaud\n")
            for ln in lines(s, 0.6):
                d = jline(ln)
                if d and "fe_reverts" in d:
                    return d
    return None


def strand(rate, stream):
    """Switch to rate with the handshake, optionally start a stream, then drop the port. True if confirmed."""
    with serial.Serial(port, 115200, timeout=0.3) as s:
        time.sleep(0.05)
        s.reset_input_buffer()
        s.write(f"\nbaud {rate}\n".encode())
        ack = jline(s.readline() or b"")
        s.baudrate = rate
        time.sleep(0.01)
        s.reset_input_buffer()
        s.write(b"\nbaud ok\n")
        conf = None
        for ln in lines(s, 0.5):
            d = jline(ln)
            if d and d.get("cmd") == "baud ok":
                conf = d
                break
        if not (conf and conf.get("rate") == rate):
            print(f"   handshake to {rate} not confirmed: ack={ack} confirm={conf}")
            return False
        if stream:
            s.write(b"stream 100 all\n")
            got = lines(s, 0.5)
            if sum(1 for ln in got if b'"t"' in ln) < 10:
                print(f"   stream at {rate} not running ({len(got)} lines)")
                return False
    time.sleep(2.5)   # longer than the 2 s confirm window: from here only the link watchdog can help
    return True


def rescue(payload):
    """Talk at 115200 for up to 3 s. Returns the attempt number at which the board answered ping (0 = never).
    A ping's own reply is lost when the ping is what trips the watchdog, so attempt 1 means the payload did it."""
    with serial.Serial(port, 115200, timeout=0.2) as s:
        end, n = time.time() + 3, 0
        while time.time() < end:
            n += 1
            s.reset_input_buffer()
            s.write(payload)
            s.flush()
            time.sleep(0.3)
            s.write(b"\nping\n")
            if any(b"pong" in ln for ln in lines(s, 0.4)):
                s.write(b"\nstream off\n")
                return n
    return 0


ok_all = True
base = baud_status()
if not base:
    sys.exit("board does not answer 'baud' at 115200 (e84-shell >= 0.5.1 needed; try e84 reset)")
print("start:", base)
for case, payload, stream in (("ping", b"\nping\n", False), ("kick", b"\0" * 32, False),
                              ("stream", b"\nping\n", True)):
    for rate in (1000000, 2000000):
        before = baud_status()
        stranded = strand(rate, stream)
        back = stranded and rescue(payload)
        after = baud_status() if back else None
        wd = bool(after and before and after["fe_reverts"] > before["fe_reverts"])
        good = bool(stranded and back and wd and after["baud"] == 115200 and (case != "kick" or back == 1))
        ok_all &= good
        print(f"[{'PASS' if good else 'FAIL'}] {case:6s} @ {rate}: stranded={stranded} answered@115200 on attempt {back} "
              f"watchdog fired={wd}")
        if not back:
            print("   board lost: stopping (run: e84 reset)")
            sys.exit(1)
print("end:", baud_status())
print("ALL PASS" if ok_all else "FAILED")
sys.exit(0 if ok_all else 1)
