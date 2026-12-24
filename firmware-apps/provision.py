"""Create the hand-written firmware apps in the kit's ModusToolbox workspace.

Run with the kit's Python (it has pyserial, which e84.py imports):

    infineon-psoc-edge-e84-ai-kit/.venv/Scripts/python.exe firmware-apps/provision.py e84-shell

Apps: e84-shell, e84-tft-lab, e84-lvgl-lab. Add --build to compile, --name to use another folder name.

Only our own sources are in Git. Infineon's licence does not allow publishing its example source, so
this script fetches Infineon's examples with Project Creator and applies our line edits locally.
Existing workspace apps are never overwritten: edits belong in firmware-apps/, then provision again
under a new --name, or remove the old workspace app yourself first.
"""
import argparse
import json
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
KIT = ROOT.parent / "infineon-psoc-edge-e84-ai-kit"
sys.path.insert(0, str(KIT / "tools"))

import build_workbench as wb  # noqa: E402

LVGL = ROOT.parent / "display-lab" / "vendor" / "lvgl"
LVGL_URL, LVGL_TAG = "https://github.com/lvgl/lvgl.git", "v9.5.0"
LVGL_UNUSED = (
    "draw/nema_gfx", "draw/nxp", "draw/renesas", "draw/sdl", "draw/vg_lite", "drivers/display/st_ltdc",
    "drivers/sdl", "drivers/wayland", "drivers/windows", "drivers/x11", "libs/ffmpeg", "libs/freetype",
    "libs/gltf", "libs/gstreamer", "libs/rlottie", "libs/thorvg",
)
SKIP = shutil.ignore_patterns("build", "libs", ".git", ".vscode", ".cache", "*.code-workspace", ".ninja_log", ".mtbqueryapi")

# Lines of the Hello World Makefile (exact match) and what replaces them.
MAKEFILE = {
    "e84-shell": {
        "DEFINES+=CY_RETARGET_IO_CONVERT_LF_TO_CRLF":
            "DEFINES+=CY_RETARGET_IO_CONVERT_LF_TO_CRLF\n"
            "# Bound the radar driver's soft-reset wait (its default can block for hours).\n"
            "DEFINES+=XENSIV_BGT60TRXX_RESET_WAIT_TIMEOUT=2000U",
        "LDFLAGS+=": "LDFLAGS+=-u _printf_float",
        "LDLIBS+=": "LDLIBS+=-lm",
    },
    "e84-tft-lab": {"LDLIBS+=": "LDLIBS+=-lm"},
    "e84-lvgl-lab": {
        "INCLUDES+=": "INCLUDES+=. lvgl",
        "DEFINES+=CY_RETARGET_IO_CONVERT_LF_TO_CRLF":
            "DEFINES+=CY_RETARGET_IO_CONVERT_LF_TO_CRLF LV_CONF_INCLUDE_SIMPLE",
        "LDFLAGS+=": "LDFLAGS+=-Wl,--defsym=APP_MSP_STACK_SIZE=0x4000",
        "LDLIBS+=": "LDLIBS+=-lm",
    },
}


def edit_makefile(path, changes):
    lines = path.read_text(encoding="utf-8").splitlines()
    for old, new in changes.items():
        if lines.count(old) != 1:
            raise RuntimeError(f"{path}: expected exactly one line {old!r}; Infineon's example has changed")
        lines[lines.index(old)] = new
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def add_shell_parts(project):
    """Sensor drivers, patched UART setup and radar preset used by e84-shell (and so by TESSERA)."""
    inputs = {"hello": wb.vendor_example("hello")}
    for key in wb.BOSCH:
        inputs[key] = wb.download_bosch(key)
        shutil.copytree(inputs[key], project / key)
    manifest = json.loads((wb.SOURCE / "source-edits.json").read_text())
    for name in ("retarget_io_init.c", "retarget_io_init.h", "bmm350/bmm350.c"):
        spec = manifest[name]
        lines = wb.read_pinned(inputs[spec["source"]] / spec["path"], spec["sha256"]).splitlines()
        for start, end, replacement in reversed(spec["edits"]):
            lines[start:end] = replacement
        (project / name).write_text("\n".join(lines) + "\n", encoding="utf-8")
    wb.make_radar_header(wb.vendor_example("radar"), project / "radar_presence.h")
    for name in ("mag.c", "mag.h"):
        shutil.copyfile(wb.SOURCE / name, project / name)
    shutil.copyfile(wb.SOURCE / "sensor-xensiv-bgt60trxx.mtb", project / "deps" / "sensor-xensiv-bgt60trxx.mtb")


def unused_lvgl(folder, names):
    """The build compiles every source it finds, so skip LVGL backends this board does not use. Headers stay."""
    here = Path(folder).relative_to(LVGL / "src").as_posix()
    backend = any(here == d or here.startswith(d + "/") for d in LVGL_UNUSED)
    drop = (".cpp", ".hpp", ".S") + ((".c",) if backend else ())
    return [n for n in names if n.endswith(drop) or n == "rapidjson"]


def add_lvgl(project):
    if not LVGL.is_dir():
        subprocess.run(["git", "clone", "--depth", "1", "--branch", LVGL_TAG, LVGL_URL, str(LVGL)], check=True)
    dst = project / "lvgl"
    shutil.copytree(LVGL / "src", dst / "src", ignore=unused_lvgl)
    for name in ("lvgl.h", "lvgl_private.h", "lv_version.h"):
        shutil.copyfile(LVGL / name, dst / name)
    for name in ("tft_spi.c", "tft_spi.h"):
        shutil.copyfile(ROOT / "e84-tft-lab" / name, project / name)


def provision(kind, name):
    if " " in str(wb.WORKSPACE):
        raise RuntimeError(f"ModusToolbox cannot build from a path with spaces: {wb.WORKSPACE}")
    app = wb.WORKSPACE / name
    if app.exists():
        raise RuntimeError(f"{app} already exists; use --name, or remove it yourself first")
    hello = wb.vendor_example("hello")
    shutil.copytree(hello, app, ignore=SKIP)
    project = app / "proj_cm33_ns"
    try:
        edit_makefile(project / "Makefile", MAKEFILE[kind])
        if kind == "e84-shell":
            add_shell_parts(project)
        elif kind == "e84-lvgl-lab":
            add_lvgl(project)
        for src in (ROOT / kind).iterdir():
            shutil.copyfile(src, project / src.name)
    except BaseException:
        shutil.rmtree(app)      # only ever the folder created above
        raise
    print(f"Created {app}")
    return app


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("app", choices=sorted(MAKEFILE))
    ap.add_argument("--name", help="workspace folder name (default: the app's own name)")
    ap.add_argument("--build", action="store_true")
    args = ap.parse_args()
    try:
        app = provision(args.app, args.name or args.app)
        if args.build:
            wb.compile_app(app)
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))


if __name__ == "__main__":
    main()
