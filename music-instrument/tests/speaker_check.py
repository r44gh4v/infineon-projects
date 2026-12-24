"""Does the board's speaker really make sound? Listens with the board's own microphone.
Also checks the audio core, the sample rate and frame rate, and counts false gestures while it plays."""
import base64, json, math, statistics as st, sys, time
import serial
from board import find_port

s = serial.Serial(find_port(), 1000000, timeout=0.02)
buf = b""


def run(cmds, seconds):
    global buf
    for c in cmds if isinstance(cmds, list) else [cmds]:
        s.write((c + "\n").encode()); time.sleep(0.03)
    out, end = [], time.time() + seconds
    while time.time() < end:
        buf += s.read(4096)
        *lines, buf = buf.split(b"\n")
        for ln in lines:
            try:
                out.append(json.loads(ln))
            except ValueError:
                if ln.strip(): print("??", ln[:120])
    return out


def ulaw(c):
    u = ~c & 255; v = (((u & 15) << 3) + 132) << ((u >> 4) & 7)
    return 132 - v if u & 128 else v - 132


def get(ms, e): return [m for m in ms if m["e"] == e]
def spk(): return get(run("spk", 0.25), "spk")[0]


run(["scene 0", "vol 70", "speaker on"], 1.5)
a = spk(); t0 = time.time()
print("speaker:", a)


def tone_level():
    """1 kHz level in a board-mic recording made during the test tone, against its neighbours (dB)."""
    run(["rec"], 0.1)
    ms = run("speaker test", 0.95) + run("speaker test", 1.9)
    x = {m["o"]: base64.b64decode(m["d"]) for m in get(ms, "smp")}
    raw = b"".join(x[k] for k in sorted(x))
    if len(raw) < 20000: return None, None
    pcm = [ulaw(c) for c in raw][3200:16000]
    def at(f):
        w = 2 * math.pi * f / 16000
        re = sum(v * math.cos(w * i) for i, v in enumerate(pcm)); im = sum(v * math.sin(w * i) for i, v in enumerate(pcm))
        return 20 * math.log10(2 * math.hypot(re, im) / len(pcm) / 32768 + 1e-9)
    return at(1000), st.median(at(f) for f in (900, 940, 960, 1040, 1060, 1100))


for i in range(2):
    for name, cmds in (("on ", ["vol 70", "speaker on"]), ("off", ["speaker off"])):
        run(cmds, 0.5)
        level, near = tone_level()
        print(f"speaker {name}: 1 kHz {level:.1f} dB, neighbours {near:.1f} dB" if level else "recording incomplete")
run("speaker on", 0.3)
idle = run("", 3)
run("stat", 0.2)
play = run("wobble 6", 6.3)
b = spk(); stat = get(run("stat", 0.3), "stat")[0]
g = lambda ms: [m["k"] for m in get(ms, "g")]
print("gestures while idle:", g(idle), "| while playing:", g(play), "| notes:", len(get(play, "n")))
print(f"rate {(b['frames'] - a['frames']) / (b['ms'] - a['ms']) * 1000:.0f} Hz, underflows {b['underflows']}, audio core load max {b['load']}%")
print({k: stat[k] for k in ("fps", "loop_max_us", "render_us", "dsp_us", "radar_err", "i2c_err", "dropped")}, b)
