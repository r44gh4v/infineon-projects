# Handoff

Everything a person or a coding agent needs to continue this work from a fresh clone. State as of 24 December 2026.

## What exists

| Project | State |
|---|---|
| **TESSERA** (`music-instrument/`) | Playable. Main active project. Five scenes, sound on the board's speaker and/or a laptop browser. |
| **e84-shell** 0.5.1 (`firmware-apps/e84-shell/`) | Stable. Sensor and LED control over serial, JSON replies. TESSERA is built on top of this app. |
| **e84-tft-lab**, **e84-lvgl-lab** (`firmware-apps/`) | Working display demos: raw framebuffer and LVGL 9.5. |
| **Workbench** (`infineon-psoc-edge-e84-ai-kit/firmware/workbench/`) | Working. e84-shell plus Wi-Fi scan and BLE, used by the browser dashboard. Built by `tools/build_workbench.py`. |
| **Toolkit** (`infineon-psoc-edge-e84-ai-kit/`) | Working. `e84` CLI, dashboard, guides, backup and restore. |

## Hardware

- Infineon KIT_PSE84_AI, the variant with the USB camera. USB goes to **J1** (KitProg3: power, flashing, serial). J2 is the chip's own USB port.
- TESSERA also needs:
  - a 2.8" 240x320 SPI display with an ST7789P3 controller on J14 (3.3 V). Pin table: [display-lab/README.md](display-lab/README.md).
  - optionally a small speaker of 4 ohm or more on J8. Tested with 15 ohm.
- J5 and J17 are **1.8 V**. Connecting 3.3 V parts there can damage the board.

## Set up a fresh clone (Windows)

Only Windows has been tested. Run these in PowerShell from the folder you cloned.

1. **Clone to a path without spaces.** ModusToolbox cannot build otherwise.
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

5. **Create the shell app.** This downloads Infineon's Hello World and radar examples and Bosch's sensor drivers, adds our code, and builds.

       & $py firmware-apps/provision.py e84-shell --build

6. **Build and flash TESSERA, then open its web page:**

       & $py music-instrument/build.py --flash KIT_SERIAL
       & $py music-instrument/host/bridge.py

   Open http://127.0.0.1:8484. With a speaker on J8 the board also plays without a laptop.

The display demos: `& $py firmware-apps/provision.py e84-tft-lab --build` (or `e84-lvgl-lab`, which also downloads LVGL), then `e84.py flash e84-tft-lab -k KIT_SERIAL`.

**Checked on 24 December 2026:** all three `firmware-apps/` and TESSERA build from the sources in this repo, on the owner's PC with Infineon's examples and libraries already downloaded. Those new builds have not been flashed. Earlier builds of the same C code ran on the board. Nobody has yet done the whole setup on a second PC, so note anything that needs fixing here.

### Working without a board

TESSERA's logic, synth and serial bridge have tests that run on the PC. They need `gcc` on PATH (MSYS2 works):

    & $py music-instrument/tests/run_tests.py

Expected: 35 core, 304 synth and 14 bridge checks, 0 failed. It also draws every scene to image files in `music-instrument/tests/build/`.

## How the code fits together

- The chip has two cores you will use. In TESSERA the **CM33** reads sensors, runs the scenes and draws. The **CM55** runs the synth and feeds the speaker. They share memory through `firmware/shared/spk_link.h`.
- `music-instrument/firmware/core/` is plain C with no board code. This is what the PC tests cover. `board/` holds the drivers, `audio/` the CM55 synth, `host/` the serial-to-browser bridge and the browser synth.
- Start with [DESIGN.md](music-instrument/docs/DESIGN.md) for why it is built this way, and [the TESSERA README](music-instrument/README.md) for controls and serial commands.

### Sources and generated apps

ModusToolbox builds apps in `infineon-psoc-edge-e84-ai-kit/workspace/`. That folder is generated and not in Git.

- TESSERA: edit in `music-instrument/firmware/`, run `build.py`. It copies the sources in each time.
- The three `firmware-apps/`: `provision.py` copies the sources **once** and refuses to overwrite. After editing a source, copy that file into `workspace/<app>/proj_cm33_ns/` and run `e84.py build <app>`, or provision under a new `--name`.
- The toolkit folder is a copy of the [separate toolkit repo](https://github.com/r44gh4v/infineon-psoc-edge-e84-toolkit) plus `tools/dev/`. Changes here do not reach that repo by themselves.
- TESSERA's workspace app is copied from `e84-shell` the first time only.

### What is not in this repo

| Left out | Why | How to get it |
|---|---|---|
| Infineon examples, libraries, and files derived from them (`retarget_io_init.*`, radar presets) | Licence does not allow publishing the source | Downloaded and patched by the scripts |
| LVGL | Third party, large | `provision.py e84-lvgl-lab` clones v9.5.0 |
| Factory firmware backups | Infineon's firmware, tied to one board | Back up your own board |
| Built firmware, logs, raw bench notes | Generated or private | Build it. Useful findings are in this file and [verification.md](infineon-psoc-edge-e84-ai-kit/docs/verification.md). |

## Open work

**TESSERA**

- Check by hand: tilt left/right was mirrored and has been flipped, but nobody has confirmed it on the board. Radar swipe directions are also unconfirmed. `flip` commands change both at runtime. Make lasting changes in `app_init()` in `core/app.c`.
- Judge the speaker's sound quality by ear.
- Try on hardware: compass (ORBIT), breath on the humidity sensor (ORBIT), microphone recording (SPECTRA).
- Watch for false radar gestures and false claps while the board moves or plays.
- Ideas not started: camera, the Ethos-U55 AI accelerator, Wi-Fi, BLE, battery power, enclosure.

**Shell, Workbench and dashboard**

- Compass: readings work, but the axis mapping against the motion sensor needs a bench check with `tools/dev/compass_bench.py`. Treat headings as provisional.
- Rerun `baud_test.py`, `radar_soak.py` and `radar_faults.py` from `tools/dev/` against the final 0.5.1 build.
- Wi-Fi: scanning works. Joining a network and moving data is untested.
- Radar gestures and the camera still run only in separate Infineon firmware, not inside Workbench. See [workbench-multicore.md](infineon-psoc-edge-e84-ai-kit/docs/workbench-multicore.md).
- Longer-term plans: [e84-shell roadmap](docs/research/05-e84-shell-roadmap-plans.md). Follow its "Corrected plan" sections. Parts, such as the magnetometer and faster serial, are already done.

**Any time:** [project ideas](docs/project-ideas.md).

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

- Do not use the vendor library's `xensiv_bgt60trxx_get_fifo_data()` in the shell. After a receive overflow it waits forever and freezes the firmware. Use the bounded `radar_fifo_read()` in `e84-shell/main.c`.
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
- Do not download libraries for two apps at once (`e84.py deps`, `new` or `provision.py`). They share `workspace/mtb_shared`.
- If `make getlibs` fails on Git config errors, clear `GIT_CONFIG_COUNT` in that terminal and retry.
- If `provision.py` reports that a source revision differs, Infineon has changed its example. Check out the older example version, or update the edits in `firmware/workbench/source-edits.json`.

**Platforms**

- Mainline MicroPython lacks I2C, SPI and Wi-Fi for this chip. Use Infineon's fork: `e84.py micropython -k KIT_SERIAL`.
- In December 2026 Infineon's Arduino core covered only GPIO, serial and I2C.

## Scripts for bench testing

`infineon-psoc-edge-e84-ai-kit/tools/dev/` has the owner's test scripts for serial speed, radar, compass, wireless and the dashboard. Each explains itself at the top. They were written for one bench, so expect assumptions such as default COM ports. The wireless and BLE scripts need `bleak`. Many flash or reset the board: read one before running it.
