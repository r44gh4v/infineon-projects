"""Guided compass bench test (R44-117). You move the board; the script records and checks.

Step 1  calibration: slowly rotate the board through every orientation (figure-8, flip it over) for ~30 s.
Step 2  flat headings: lay the board flat, USB cable pointing the same way as a phone compass's top edge,
        and turn it to face N, E, S, W (use your phone compass). The script reads the heading at each.
Step 3  tilt: at one direction, tilt the board ~30 deg forward, back, left, right. Heading should stay
        within ~10 deg if the axis map is right.

The results tell us whether MAG_AXIS_MAP / MAG_AXIS_SIGN in workspace/e84-shell/proj_cm33_ns/mag.c are right.
Nothing is changed on the board except the (RAM-only) calibration.

usage: python compass_bench.py [KIT]
"""
import math
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import e84  # noqa: E402

kit = sys.argv[1] if len(sys.argv) > 1 else None


def avg_heading(b, n=10):
    xs = ys = 0.0
    got = 0
    for _ in range(n):
        d = b.cmd("read compass", timeout=3) or {}
        h = d.get("heading")
        if h is not None:
            xs += math.cos(math.radians(h))
            ys += math.sin(math.radians(h))
            got += 1
        time.sleep(0.1)
    return (math.degrees(math.atan2(ys, xs)) % 360) if got else None


def diff(a, b):
    return (a - b + 180) % 360 - 180


with e84.Board(kit) as b:
    print("mag status:", (b.cmd("mag", timeout=3) or {}).get("mag", {}).get("ok"))
    input("\nStep 1: press Enter, then rotate the board slowly in every direction for 30 s ...")
    print(b.cmd("mag cal start"))
    for s in range(30, 0, -5):
        print(f"  keep rotating ... {s} s")
        time.sleep(5)
    print("calibration:", b.cmd("mag cal stop", timeout=3))
    d = b.cmd("read mag", timeout=3) or {}
    if d.get("mag"):
        print(f"  |m| after calibration = {math.sqrt(sum(v * v for v in d['mag'])):.1f} uT (Earth: ~25-65)")

    res = {}
    for name, true_deg in (("NORTH", 0), ("EAST", 90), ("SOUTH", 180), ("WEST", 270)):
        input(f"\nStep 2: lay it FLAT, facing {name} (phone compass), press Enter ...")
        h = avg_heading(b)
        res[name] = h
        print(f"  heading = {h:.1f} deg" if h is not None else "  no heading")
    ok = [h for h in res.values() if h is not None]
    if len(ok) == 4:
        steps = [diff(res["EAST"], res["NORTH"]), diff(res["SOUTH"], res["EAST"]), diff(res["WEST"], res["SOUTH"])]
        print("\n  steps N->E->S->W:", [f"{s:+.0f}" for s in steps], "(expect about +90 each)")
        if all(60 < s < 120 for s in steps):
            print("  direction of rotation: OK")
        elif all(-120 < s < -60 for s in steps):
            print("  heading runs BACKWARDS: one horizontal axis sign is flipped (MAG_AXIS_SIGN)")
        else:
            print("  steps are uneven: calibration or axis map (swapped axes) is off")
        print(f"  offset at north: {diff(res['NORTH'], 0):+.0f} deg (a constant offset is expected: magnetic declination "
              "and which edge counts as 'forward')")

    input("\nStep 3: keep it facing NORTH, press Enter, then tilt it ~30 deg forward/back/left/right over 10 s ...")
    hs = []
    t0 = time.time()
    while time.time() - t0 < 10:
        d = b.cmd("read compass", timeout=3) or {}
        if d.get("heading") is not None:
            hs.append(d["heading"])
        time.sleep(0.1)
    if hs and res.get("NORTH") is not None:
        worst = max(abs(diff(h, res["NORTH"])) for h in hs)
        print(f"  worst heading change while tilting: {worst:.0f} deg "
              f"({'tilt compensation OK' if worst < 15 else 'tilt compensation wrong: check MAG_AXIS_MAP/SIGN (z axis)'})")
    print("\nPaste this whole output into the chat so the axis map can be fixed if needed.")
