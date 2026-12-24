"""Radar fault-injection test (R44-90 follow-up). Needs e84-shell >= 0.3.2 on the kit.

Holds the radar in hardware reset through the debugger (non-invasive: ENABLE_ACQUIRE 0, re-writes the
P20.7 RXRES_L output-clear register every 50 ms while the app keeps running; the firmware's own recovery
pulses the pin high, so a single write would not keep the radar dead), then checks:
  1. the shell keeps answering while the radar is dead (ping latency)
  2. presence / live go false (no stale result)
  3. after release the watchdog re-configures the radar and frames resume
  4. radar off / on cycles work, "radar off" before "radar on" is safe

usage: python radar_faults.py [KIT] [HOLD_S]      exit code 0 = all checks passed
"""
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import e84  # noqa: E402

kit = sys.argv[1] if len(sys.argv) > 1 else None
hold_s = int(sys.argv[2]) if len(sys.argv) > 2 else 6
k = e84.pick_kit(kit)
P20_OUT_CLR, P20_OUT_SET, RXRES_L = 0x42810A04, 0x42810A08, 0x80
results = []


def check(name, cond, detail=""):
    results.append(cond)
    print(f"[{'PASS' if cond else 'FAIL'}] {name} {detail}")


def ocd_cmd(cmds):
    return [str(x) for x in [e84.OPENOCD, "-s", e84.OPENOCD_SCRIPTS, "-c", "set ENABLE_ACQUIRE 0", "-c",
            f"adapter serial {k['serial']}", "-f", "interface/kitprog3.cfg", "-f", "target/infineon/pse84xgxs2.cfg",
            "-c", cmds]]


def ocd(cmds):
    a = [e84.OPENOCD, "-s", e84.OPENOCD_SCRIPTS, "-c", "set ENABLE_ACQUIRE 0", "-c", f"adapter serial {k['serial']}",
         "-f", "interface/kitprog3.cfg", "-f", "target/infineon/pse84xgxs2.cfg", "-c", cmds]
    return subprocess.run([str(x) for x in a], capture_output=True, text=True, timeout=60).returncode


def radar(b):
    return b.cmd("radar", timeout=3) or {}


print("-- debugger reset, so the radar has never been on (tests 'radar off' before 'radar on')")
check("debugger reset", ocd("init; reset run; shutdown") == 0)
time.sleep(3)
with e84.Board(kit) as b:
    info = b.info()
    print("firmware:", info and info.get("ver"))
    check("radar is off after reset", info is not None and info.get("sensors", {}).get("radar") is False)
    up0, t_up0 = info["uptime_ms"], time.time()
    check("radar off before on is safe", (b.cmd("radar off") or {}).get("ok") is True and b.cmd("ping") is not None)
    check("radar on", (b.cmd("radar on", timeout=4) or {}).get("ok") is True)
    time.sleep(2)
    r0 = radar(b)
    check("frames flowing", r0.get("live") is True and r0.get("frames", 0) > 5, f"frames={r0.get('frames')}")

print(f"-- holding radar in reset for {hold_s} s")
n_writes = int(hold_s / 0.05)
holder = subprocess.Popen(ocd_cmd(f"init; for {{set i 0}} {{$i < {n_writes}}} {{incr i}} "
                                  f"{{ mww {P20_OUT_CLR:#x} {RXRES_L:#x}; sleep 50 }}; shutdown"),
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(1.0)   # let OpenOCD connect
with e84.Board(kit) as b:
    lat = []
    t0 = time.time()
    while time.time() - t0 < hold_s:
        t = time.time()
        ok = b.cmd("ping", timeout=3) is not None
        lat.append((time.time() - t) if ok else 99.0)
        time.sleep(0.2)
    worst = max(lat)
    check("shell answers while radar is dead", worst < 3.0, f"pings={len(lat)} worst={worst * 1000:.0f} ms")
    r1 = radar(b)
    s1 = b.cmd("read radar", timeout=3) or {}
    check("live=false while dead", r1.get("live") is False, f"stalls={r1.get('stalls')}, recoveries={r1.get('recoveries')}")
    check("presence=false while dead", s1.get("presence") is False and s1.get("radar_live") is False)

check("debugger hold loop finished", holder.wait(timeout=60) == 0)
print("-- releasing radar reset")
check("debugger write (reset high)", ocd(f"init; mww {P20_OUT_SET:#x} {RXRES_L:#x}; shutdown") == 0)
with e84.Board(kit) as b:
    t0 = time.time()
    r2 = {}
    while time.time() - t0 < 15:          # back-off is at most 8 s
        r2 = radar(b)
        if r2.get("live"):
            break
        time.sleep(0.5)
    f_a = r2.get("frames", 0)
    time.sleep(2)
    f_b = radar(b).get("frames", 0)
    check("radar recovered by itself", r2.get("live") is True and f_b > f_a,
          f"after {time.time() - t0:.1f} s, recoveries={r2.get('recoveries')}, frames {f_a}->{f_b}")

    for i in range(3):
        off = (b.cmd("radar off") or {}).get("ok") is True
        s = b.cmd("read radar") or {}
        on = (b.cmd("radar on", timeout=4) or {}).get("ok") is True
        time.sleep(1.5)
        live = radar(b).get("live") is True
        check(f"off/on cycle {i + 1}", off and on and live and "presence" not in s)
    info = b.info()
    expect = up0 + (time.time() - t_up0) * 1000 * 0.9
    check("no reboot during the test", info is not None and info.get("uptime_ms", 0) >= expect,
          f"uptime={info and info.get('uptime_ms')} ms, expected >= {expect:.0f}")

print("ALL PASS" if all(results) else f"{results.count(False)} FAILED")
sys.exit(0 if all(results) else 1)
