"""Stage TESSERA into the kit's ModusToolbox workspace, build it and optionally flash it.

    python build.py                    build
    python build.py --flash SERIAL     build and program that kit

The app lives in <kit>/workspace/e84-instrument. It is generated: edit the sources here, not there.
The project skeleton (BSP, secure and CM55 projects, libraries) comes from the kit's e84-shell app.
"""
import argparse
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
KIT = ROOT.parent / "infineon-psoc-edge-e84-ai-kit"
SKELETON = KIT / "workspace" / "e84-shell"
APP = KIT / "workspace" / "e84-instrument"
E84 = [str(KIT / ".venv" / "Scripts" / "python.exe"), str(KIT / "tools" / "e84.py")]
MARK = "# --- TESSERA ---"


def stage():
    if not SKELETON.is_dir():
        sys.exit(f"missing {SKELETON}: provision e84-shell first (kit tools/README.md)")
    if not APP.exists():
        shutil.copytree(SKELETON, APP, ignore=shutil.ignore_patterns("build", ".ninja*", "*.code-workspace", ".mtbqueryapi"))
    ns = APP / "proj_cm33_ns"
    for stale in ("main.c", "radar_presence.h", "mag.c", "mag.h", "retarget_io_init.c", "retarget_io_init.h"):
        (ns / stale).unlink(missing_ok=True)
    cm55 = APP / "proj_cm55"
    (cm55 / "main.c").unlink(missing_ok=True)
    for proj, folder in ((ns, "core"), (ns, "board"), (ns, "shared"), (cm55, "audio"), (cm55, "shared")):
        dst = proj / folder
        shutil.rmtree(dst, ignore_errors=True)
        shutil.copytree(ROOT / "firmware" / folder, dst)
    mk = ns / "Makefile"
    text = mk.read_text(encoding="utf-8")
    if MARK not in text:
        line = "include $(CY_TOOLS_DIR)/make/start.mk"
        extra = f"{MARK}\nLDFLAGS+=-Wl,--defsym=APP_MSP_STACK_SIZE=0x4000\n\n"
        mk.write_text(text.replace(line, extra + line), encoding="utf-8")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--flash", metavar="SERIAL")
    args = ap.parse_args()
    stage()
    rc = subprocess.run(E84 + ["build", "e84-instrument", "--config", "Release"]).returncode
    if rc == 0 and args.flash:
        rc = subprocess.run(E84 + ["flash", "e84-instrument", "-k", args.flash]).returncode
    sys.exit(rc)


if __name__ == "__main__":
    main()
