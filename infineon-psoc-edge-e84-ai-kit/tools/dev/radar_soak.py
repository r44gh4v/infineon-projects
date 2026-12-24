"""Radar soak (R44-90): radar on + 'all' stream for N seconds.

Reports sample rate, gaps, presence count and the firmware's radar counters.
A stall (no sample for 5 s) is reported as FAIL instead of waiting forever.

usage: python radar_soak.py [KIT] [SECONDS] [HZ]
exit code: 0 = pass, 1 = fail
"""
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import e84  # noqa: E402

kit = sys.argv[1] if len(sys.argv) > 1 else None
dur = int(sys.argv[2]) if len(sys.argv) > 2 else 300
hz = int(sys.argv[3]) if len(sys.argv) > 3 else 10

with e84.Board(kit) as b:
    r = b.cmd("radar on", timeout=4)
    print("radar on:", r)
    if not (r and r.get("ok")):
        sys.exit("FAIL: radar did not start")
    time.sleep(1.5)
    st0 = b.cmd("radar") or {}      # counters are cumulative since "radar on": judge only this run's deltas
    b.cmd(f"stream {hz} all")
    n = gaps = pres = 0
    last_t = last_frames = None
    frames_stuck = 0
    stalled = False
    t0 = time.time()
    while time.time() - t0 < dur:
        d = b._readjson(time.time() + 5)
        if d is None:
            print(f"STALL: no sample for 5 s at {time.time() - t0:.0f} s")
            stalled = True
            break
        if "t" not in d:
            continue
        n += 1
        if last_t is not None and d["t"] - last_t > 3000 / hz:
            gaps += 1
        last_t = d["t"]
        pres += bool(d.get("presence"))
        fr = d.get("frames")
        if fr is None or fr == last_frames:
            frames_stuck += 1
        last_frames = fr
    b.ser.write(b"stream off\n")
    time.sleep(0.3)
    b.ser.reset_input_buffer()
    el = time.time() - t0
    print(f"samples {n} in {el:.0f} s = {n / max(el, 1e-9):.1f}/s, gaps {gaps}, presence-true {pres}, "
          f"samples without a new radar frame {frames_stuck}")
    st = b.cmd("radar")
    print("radar:", st)
    print("info:", b.info())

KEYS = ("errors", "spi_timeouts", "spi_overflows", "stalls", "recoveries")
delta = {k: (st or {}).get(k, -1) - st0.get(k, 0) for k in KEYS}
print("counter deltas during the soak:", delta)
expected_frames = n / hz * 10 * 0.8              # radar preset runs at 10 fps
ok = (not stalled and st is not None and gaps == 0 and all(st.get(k) is not None for k in KEYS)
      and all(v == 0 for v in delta.values()) and st.get("live") is True
      and st.get("frames", 0) - st0.get("frames", 0) >= expected_frames)
print("PASS" if ok else "FAIL")
sys.exit(0 if ok else 1)
