# Handoff

Everything a person or a coding agent needs to continue this work from a fresh clone. State as of 30 December 2026.

## Rules for coding agents

- Never flash a kit whose factory firmware has not been backed up. That firmware is not published anywhere.
- Select kits by full KitProg3 serial. COM port numbers change.
- Keep the folder layout. Use Git ignore rules to control what is published.
- Never commit factory backups, built firmware, raw logs, or Infineon files whose header forbids copying.
- Say what you tested on hardware, what you only built, and what you did not check.
- Update this file when the state or the open work changes.
- Inside the kit folder, also follow [its AGENTS.md](infineon-psoc-edge-e84-ai-kit/AGENTS.md).

## What exists

| Project | State |
|---|---|
| **TESSERA** (`music-instrument/`) | Playable. Main active project. Five scenes, sound on the board's speaker and/or a laptop browser. |
| **e84-shell** 0.5.1 (`workspace/e84-shell/`) | Stable. Sensor and LED control over serial, JSON replies. TESSERA is built on top of this app. |
| **e84-tft-lab**, **e84-lvgl-lab** (`workspace/`) | Working display demos: raw framebuffer and LVGL 9.5. |
| **Workbench** (`infineon-psoc-edge-e84-ai-kit/firmware/workbench/`) | Working. e84-shell plus Wi-Fi scan and BLE, used by the browser dashboard. Built by `tools/build_workbench.py`. |
| **Toolkit** (`infineon-psoc-edge-e84-ai-kit/`) | Working. `e84` CLI, dashboard, guides, backup and restore. |
| `workspace/e84-dashboard/`, `workspace/11-radar-driver-check/` | Kept for reference: the dashboard firmware that Workbench replaced, and the build that reproduces the radar freeze. |

`workspace/` means `infineon-psoc-edge-e84-ai-kit/workspace/`. The owner's development history and bench notes are in [lab-notes](infineon-psoc-edge-e84-ai-kit/lab-notes/): start with `BENCH.md` and `VS-CODE-HANDOFF.md`. They are dated mid December, so this file wins where they differ, and some links between the old notes no longer resolve. Project ideas and background research are in [lab-notes/archive](infineon-psoc-edge-e84-ai-kit/lab-notes/archive/).

## Hardware

- Infineon KIT_PSE84_AI, the variant with the USB camera. USB goes to **J1** (KitProg3: power, flashing, serial). J2 is the chip's own USB port.
- TESSERA also needs:
  - a 2.8" 240x320 SPI display with an ST7789P3 controller on J14 (3.3 V). Pin table: [display-lab/README.md](display-lab/README.md).
  - optionally a small speaker of 4 ohm or more on J8. Tested with 15 ohm.
- J5 and J17 are **1.8 V**. Connecting 3.3 V parts there can damage the board.

## Set up a fresh clone (Windows)

Only Windows has been tested. Run these in PowerShell from the folder you cloned.

1. **Clone to a path without spaces** (ModusToolbox cannot build otherwise), with the submodule:

       git clone --recurse-submodules https://github.com/r44gh4v/infineon-projects.git

2. **Install** ModusToolbox Tools 3.9, Programming Tools 2.0, Arm GCC 14.2.1 and Edge Protect Security Suite 2.4.0 from Infineon, plus Git and Python 3.11 or newer. Details: [first-hour guide](infineon-psoc-edge-e84-ai-kit/docs/first-hour.md).
3. **Prepare Python and check the tools:**

       cd infineon-psoc-edge-e84-ai-kit
       powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\setup-host.ps1
       .\.venv\Scripts\python.exe tools/e84.py doctor
       .\.venv\Scripts\python.exe tools/e84.py kits
       cd ..

   `kits` prints each board's serial. Use it wherever `KIT_SERIAL` appears below.
4. **Back up the factory firmware before the first flash.** Infineon does not publish it. If the board already runs something else, do not save that as the factory backup.

       $py = ".\infineon-psoc-edge-e84-ai-kit\.venv\Scripts\python.exe"
       & $py infineon-psoc-edge-e84-ai-kit/tools/e84.py backup -k KIT_SERIAL
       & $py infineon-psoc-edge-e84-ai-kit/tools/e84.py restore -k KIT_SERIAL --check-only

5. **Complete the `e84-shell` app.** The repo has our sources in `workspace/e84-shell/`. Infineon's own files are not included, so fetch two of its examples:

       cd infineon-psoc-edge-e84-ai-kit
       .\.venv\Scripts\python.exe tools/e84.py new mtb-example-psoc-edge-hello-world 01-hello-world
       .\.venv\Scripts\python.exe tools/e84.py new mtb-example-psoc-edge-ml-deepcraft-deploy-radar 10-radar-example

   Save this block as `logs/complete-app.py`:

```python
"""Add the files that are not in Git to one app in workspace/. Run from the kit folder."""
import json, re, shutil, sys
sys.path.insert(0, "tools")
import build_workbench as w

name = sys.argv[1]
root = w.KIT_DIR.parent
stock, app = w.WORKSPACE / "01-hello-world", w.WORKSPACE / name
ns = app / "proj_cm33_ns"
radar = w.WORKSPACE / "10-radar-example"


def fill(src, dst, skip):
    """Copy only the files that are not there yet, so our sources are never overwritten."""
    for f in src.rglob("*"):
        rel = f.relative_to(src)
        if f.is_file() and not skip(rel) and not (dst / rel).exists():
            (dst / rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(f, dst / rel)


fill(stock, app, lambda r: bool({"build", "libs", ".git", ".vscode"} & set(r.parts))
     or r.suffix == ".code-workspace" or r.name in (".ninja_log", ".mtbqueryapi"))

if name in ("e84-shell", "11-radar-driver-check"):
    # UART setup with our edits, and the radar preset.
    edits = json.loads((w.SOURCE / "source-edits.json").read_text())
    for file in ("retarget_io_init.c", "retarget_io_init.h"):
        spec = edits[file]
        lines = w.read_pinned(stock / spec["path"], spec["sha256"]).splitlines()
        for start, end, new in reversed(spec["edits"]):
            lines[start:end] = new
        (ns / file).write_text("\n".join(lines) + "\n", encoding="utf-8")
    w.make_radar_header(radar, ns / "radar_presence.h")

if name == "e84-shell":
    # TESSERA needs the same UART setup and the radar gesture preset.
    board = root / "music-instrument" / "firmware" / "board"
    for file in ("retarget_io_init.c", "retarget_io_init.h"):
        shutil.copy2(ns / file, board / file)
    text = (radar / "proj_cm55" / "radar_settings.h").read_text(encoding="utf-8")
    regs = re.findall(r"0x[0-9a-fA-F]+UL", re.search(r"register_list_p1\[\] = \{([^}]+)\}", text)[1])
    assert len(regs) == 38, "the radar example's P1 preset has changed"
    (board / "radar_regs_gesture.h").write_text(
        "#pragma once\n#include <stdint.h>\nstatic const uint32_t radar_gesture_regs[38] = {\n"
        + ",\n".join(regs) + "\n};\n", encoding="utf-8")

if name == "e84-lvgl-lab":
    # LVGL from the submodule, without the backends this board does not use.
    lvgl = root / "display-lab" / "vendor" / "lvgl"
    unused = ("draw/nema_gfx/", "draw/nxp/", "draw/renesas/", "draw/sdl/", "draw/vg_lite/",
              "drivers/display/st_ltdc/", "drivers/sdl/", "drivers/wayland/", "drivers/windows/",
              "drivers/x11/", "libs/ffmpeg/", "libs/freetype/", "libs/gltf/", "libs/gstreamer/",
              "libs/rlottie/", "libs/thorvg/")
    fill(lvgl / "src", ns / "lvgl" / "src", lambda r: r.suffix in (".cpp", ".hpp", ".S")
         or "rapidjson" in r.parts or (r.suffix == ".c" and r.as_posix().startswith(unused)))
    for file in ("lvgl.h", "lvgl_private.h", "lv_version.h"):
        shutil.copy2(lvgl / file, ns / "lvgl" / file)
print("completed", app)
```

   Then run it, fetch the libraries and build:

       .\.venv\Scripts\python.exe logs/complete-app.py e84-shell
       .\.venv\Scripts\python.exe tools/e84.py deps e84-shell
       .\.venv\Scripts\python.exe tools/e84.py build e84-shell
       cd ..

6. **Build and flash TESSERA, then open its web page:**

       $py = ".\infineon-psoc-edge-e84-ai-kit\.venv\Scripts\python.exe"
       & $py music-instrument/build.py --flash KIT_SERIAL
       & $py music-instrument/host/bridge.py

   Open http://127.0.0.1:8484. With a speaker on J8 the board also plays without a laptop.

The display demos work the same way: run `logs/complete-app.py e84-tft-lab` (or `e84-lvgl-lab`), then `deps`, `build` and `flash` with that name.

**Checked on 24 December 2026:** `e84-shell`, both display labs and TESSERA were built from a fresh clone with the steps above, on the owner's PC. TESSERA came out byte for byte identical to the owner's build. Infineon's examples and libraries were copied from the owner's existing download, so `e84.py new` and a full `deps` download were not part of that check. The new builds were not flashed, and nobody has tried this on a second PC.

### Working without a board

TESSERA's logic, synth and serial bridge have tests that run on the PC. They need `gcc` on PATH (MSYS2 works):

    & $py music-instrument/tests/run_tests.py

Expected: 35 core, 304 synth and 14 bridge checks, 0 failed. It also draws every scene to image files in `music-instrument/tests/build/`.

## How the code fits together

- The chip has two cores you will use. In TESSERA the **CM33** reads sensors, runs the scenes and draws. The **CM55** runs the synth and feeds the speaker. They share memory through `firmware/shared/spk_link.h`.
- `music-instrument/firmware/core/` is plain C with no board code. This is what the PC tests cover. `board/` holds the drivers, `audio/` the CM55 synth, `host/` the serial-to-browser bridge and the browser synth.
- Start with [DESIGN.md](music-instrument/docs/DESIGN.md) for why it is built this way, and [the TESSERA README](music-instrument/README.md) for controls and serial commands.

### Where to edit

ModusToolbox builds the apps in `workspace/`.

- **TESSERA:** edit in `music-instrument/firmware/`, then run `build.py`. It copies the sources into `workspace/e84-instrument/`, which is generated.
- **e84-shell and the display labs:** edit directly in `workspace/<app>/proj_cm33_ns/`, then `e84.py build <app>`.
- The kit's own `.gitignore` excludes `workspace/`, `lab-notes/` and `tools/dev/`. Files already tracked here update normally. A **new** file in those folders needs `git add -f`.
- The kit folder is also published by itself as the [toolkit repo](https://github.com/r44gh4v/infineon-psoc-edge-e84-toolkit), without the workspace sources, lab notes and dev scripts. On the owner's computer it has its own Git history, so a toolkit change is committed in both places.

### What is not in this repo

| Left out | Why | How to get it |
|---|---|---|
| Infineon source that forbids copying: `retarget_io_init.*`, the CM55 and secure `main.c`, the BLE helpers, radar register presets | Their file headers and licence | Infineon's examples, fetched in setup step 5 |
| Stock examples, board support and libraries | Downloaded by ModusToolbox | `e84.py new` and `e84.py deps` |
| Factory firmware backups | Infineon's firmware, tied to one board | Back up your own board |
| Built firmware and downloaded binaries | Rebuilt or downloaded by the tools | Build it |
| Raw bench logs | They record nearby Wi-Fi networks | Findings are in this file, `lab-notes/` and [verification.md](infineon-psoc-edge-e84-ai-kit/docs/verification.md) |

## Open work

**TESSERA**

- Check by hand: tilt left/right was mirrored and has been flipped, but nobody has confirmed it on the board. Radar swipe directions are also unconfirmed. `flip` commands change both at runtime. Make lasting changes in `app_init()` in `core/app.c`.
- Judge the speaker's sound quality by ear.
- Try on hardware: compass (ORBIT), breath on the humidity sensor (ORBIT), microphone recording (SPECTRA).
- Watch for false radar gestures and false claps while the board moves or plays.
- Ideas not started: camera, the Ethos-U55 AI accelerator, Wi-Fi, BLE, battery power, enclosure.

**Shell, Workbench and dashboard**

- Compass: readings work, but the axis mapping against the motion sensor needs a bench check with `tools/dev/compass_bench.py`. Treat headings as provisional.
- Wi-Fi: scanning works. Joining a network and moving data is untested.
- Radar gestures and the camera still run only in separate Infineon firmware, not inside Workbench. See [workbench-multicore.md](infineon-psoc-edge-e84-ai-kit/docs/workbench-multicore.md).
- Longer-term plans: [e84-shell roadmap](infineon-psoc-edge-e84-ai-kit/lab-notes/archive/research/05-e84-shell-roadmap-plans.md). Follow its "Corrected plan" sections. Parts, such as the magnetometer and faster serial, are already done.

**Any time:** [project ideas](infineon-psoc-edge-e84-ai-kit/lab-notes/archive/03-PROJECT-IDEAS.md).

## What matters to the owner

- Smooth, immediate response comes before more features. Measure with TESSERA's `stat` and `wobble` commands before calling something smooth.
- Use the board's hardware the way Infineon intends. Check the vendor docs and examples before inventing a workaround.
- Keep everything inside the project folder. No mapped drives, `subst`, or machine-wide changes.

## Traps that already cost time

**Serial**

- Only one program can use a COM port. Close the dashboard, bridge or terminal before flashing.
- e84-shell boots at 115200 and can switch to 1M or 2M. Do not use 921600: KitProg3 garbles it. TESSERA always uses 1M.
- When looking for a board that may be at a fast rate, try the fast rate **before** 115200. Traffic at 115200 makes e84-shell 0.5.1 fall back to 115200.

**Radar**

- Do not use the vendor library's `xensiv_bgt60trxx_get_fifo_data()` in the shell. After a receive overflow it waits forever and freezes the firmware. Use the bounded `radar_fifo_read()` in `e84-shell`'s `main.c`.
- Keep `XENSIV_BGT60TRXX_RESET_WAIT_TIMEOUT` set. The default can block for hours.

**Magnetometer**

- The BMM350 is on the I3C bus (P3.0/P3.1), not the I2C sensor bus. Bosch's driver needs its soft reset removed from `bmm350_init()`; the scripts apply that edit.
- I3C setup commands can block for about 5 seconds. Never retry them automatically in the main loop.

**Display and memory**

- The panel is an ST7789P3. An ILI9341 driver shows a white screen.
- LVGL and TESSERA need a 16 KB CM33 stack (`APP_MSP_STACK_SIZE=0x4000`). The 4 KB default crashes.
- DMA sources must be in RAM. A source word in flash made radar reads fail.

**Debugging and building**

- A normal OpenOCD connection resets and halts the chip, which looks like "stuck in boot ROM". To inspect running firmware, add `-c "set ENABLE_ACQUIRE 0"` before the first `-f`.
- Keep the clone's path short, about 45 characters at most. Deeper folders break the Windows path limit and the build stops with "Object file ... exceeds".
- "SSL certificate problem" during `new` or `deps`: check for a Windows system proxy. ModusToolbox uses it and does not trust a proxy that inspects HTTPS.
- If `build.py` fails because `e84-shell` was not complete yet, delete `workspace/e84-instrument` and run it again.
- Do not download libraries for two apps at once (`e84.py deps` or `new`). They share `workspace/mtb_shared`.
- If `make getlibs` fails on Git config errors, clear `GIT_CONFIG_COUNT` in that terminal and retry.
- If a setup step reports that a source revision differs, Infineon has changed its example. Check out the older example version, or update the edits in `firmware/workbench/source-edits.json`.

**Platforms**

- Mainline MicroPython lacks I2C, SPI and Wi-Fi for this chip. Use Infineon's fork: `e84.py micropython -k KIT_SERIAL`.
- In December 2026 Infineon's Arduino core covered only GPIO, serial and I2C.

## Scripts for bench testing

`infineon-psoc-edge-e84-ai-kit/tools/dev/` has the owner's test scripts for serial speed, radar, compass, wireless and the dashboard. Each explains itself at the top. They were written for one bench, so expect assumptions such as default COM ports. The wireless and BLE scripts need `bleak`. Many flash or reset the board: read one before running it.

## Boards seen

Boards that have been connected. The kit number is a label for the owner's use; the serial identifies the board. Give a new board the next number. When you connect or flash a board, update its row.

| Board | Serial starts | Latest recorded firmware | Recorded | Factory backup |
|---|---|---|---|---|
| Kit 1 | `1920` | `e84-shell` 0.3.0 | 11 December 2026 or earlier | Saved |
| Kit 2 | `1819` | TESSERA | 24 December 2026 | Saved |
| Kit 3 | `201B` | `e84-shell` 0.5.1 | 15 December 2026 | Saved |
