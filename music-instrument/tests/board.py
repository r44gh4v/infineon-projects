"""Talk to the running board: python tests/board.py [--port COM9] "stat" "scene air" sleep:2 ...
Prints every non-telemetry line; summarises telemetry rates."""
import collections, json, subprocess, sys, time
from pathlib import Path
import serial
from serial.tools import list_ports


def find_port():
    for p in list_ports.comports():
        if p.vid == 0x04B4:
            return p.device
    sys.exit("no KitProg3 port")


def save_shot(rows, path):
    """rows: {y: "count:rgb565hex,..."} -> PNG (via ffmpeg)."""
    ppm = bytearray(b"P6\n320 240\n255\n")
    for y in range(240):
        for run in rows.get(y, "320:0,").split(",")[:-1]:
            n, v = run.split(":")
            v = int(v, 16)
            ppm += bytes(((v >> 8) & 0xF8, (v >> 3) & 0xFC, (v << 3) & 0xF8)) * int(n)
    Path(path).with_suffix(".ppm").write_bytes(ppm)
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", str(Path(path).with_suffix(".ppm")), str(path)], check=True)
    print("saved", path, f"({len(rows)} rows)")


def check_gram(y, raw, want):
    """Panel memory (18-bit per pixel, unknown leading dummy bits) against what was sent."""
    bits = bin(int("1" + raw, 16))[3:]
    exp = [int(want[i:i + 4], 16) for i in range(0, len(want), 4)]
    best = (999, None)
    for off in range(0, 25):
        n = (len(bits) - off) // 24
        got = [int(bits[off + 24 * i:off + 24 * i + 24], 2) for i in range(min(n, 320))]
        wrong = sum(((g >> 19) & 31, (g >> 10) & 63, (g >> 3) & 31) != (e >> 11, (e >> 5) & 63, e & 31) for g, e in zip(got, exp))
        best = min(best, (wrong, off, len(got)))
    print(f"row {y}: {best[0]} of {best[2]} pixels wrong (bit offset {best[1]}), first raw {raw[:24]} sent {want[:16]}")


def main():
    args = sys.argv[1:]
    port = None
    if args[:1] == ["--port"]:
        port, args = args[1], args[2:]
    s = serial.Serial(port or find_port(), 1000000, timeout=0.05)
    s.reset_input_buffer()
    buf, counts, last = b"", collections.Counter(), {}
    bad = 0
    rows, gram = {}, {}

    def pump(seconds, show=True):
        nonlocal buf, bad
        end = time.time() + seconds
        while time.time() < end:
            buf += s.read(4096)
            *lines, buf = buf.split(b"\n")
            for ln in lines:
                ln = ln.strip()
                if not ln:
                    continue
                try:
                    m = json.loads(ln)
                except ValueError:
                    bad += 1
                    print("??", ln[:160])
                    continue
                counts[m.get("e")] += 1
                last[m.get("e")] = ln.decode()
                if m.get("e") in ("gram", "fb"):
                    gram[m["e"], m["y"]] = m["d"]
                    if m["e"] == "fb":
                        check_gram(m["y"], gram["gram", m["y"]], m["d"])
                if m.get("e") == "shot":
                    rows[m["y"]] = m["d"]
                if show and m.get("e") not in ("s", "air", "pad", "smp", "shot", "gram", "fb"):
                    print(ln.decode()[:400])

    pump(0.4)
    for a in args:
        if a.startswith("sleep:"):
            pump(float(a[6:]))
        elif a.startswith("png:"):
            rows.clear()
            s.write(b"shot\n")
            end = time.time() + 8
            while len(rows) < 240 and time.time() < end:
                pump(0.2)
            save_shot(rows, a[4:])
        else:
            s.write((a + "\n").encode())
            pump(0.5)
    pump(0.2)
    print("counts:", dict(counts), "unparsable:", bad)
    for k in ("s", "air", "pad"):
        if k in last:
            print("last", last[k])


if __name__ == "__main__":
    main()
