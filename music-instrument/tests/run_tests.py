"""Build and run the portable-core host tests with a host gcc."""
import shutil, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CORE = ROOT / "firmware" / "core"
AUDIO = ROOT / "firmware" / "audio"
OUT = ROOT / "tests" / "build"

def build(gcc, main_c, exe, skip=(), srcs=None):
    srcs = [str(ROOT / "tests" / main_c)] + (srcs or [str(p) for p in sorted(CORE.glob("*.c")) if p.name not in skip])
    r = subprocess.run([gcc, "-std=c11", "-O2", "-Wall", "-Wextra", "-I", str(CORE), "-I", str(AUDIO), *srcs, "-o", str(exe), "-lm"])
    if r.returncode:
        sys.exit(r.returncode)


def main():
    gcc = shutil.which("gcc") or r"C:\msys64\ucrt64\bin\gcc.exe"
    OUT.mkdir(exist_ok=True)
    build(gcc, "test_core.c", OUT / "test_core.exe", skip=("app.c", "gfx2d.c"))
    build(gcc, "sim.c", OUT / "sim.exe")
    build(gcc, "test_synth.c", OUT / "test_synth.exe", srcs=[str(AUDIO / "synth.c")])
    for exe in ("test_core.exe", "test_synth.exe"):
        if subprocess.run([str(OUT / exe)], cwd=ROOT).returncode:
            sys.exit(1)
    if subprocess.run([str(OUT / "sim.exe")], cwd=ROOT).returncode:
        sys.exit(1)
    if subprocess.run([sys.executable, str(ROOT / "tests" / "test_bridge.py")], cwd=ROOT).returncode:
        sys.exit(1)
    print(f"screenshots and messages in {OUT}")


if __name__ == "__main__":
    main()
