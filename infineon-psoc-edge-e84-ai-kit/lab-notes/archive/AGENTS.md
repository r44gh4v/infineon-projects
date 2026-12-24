# Instructions for agents working on the PSOC Edge E84 AI kits

## Start here

- Read [Bench status](BENCH.md) and [the handoff](VS-CODE-HANDOFF.md) before changing the firmware or guides. Check [Linear](https://linear.app/r44gh4v/project/psoc-edge-e84-ai-kits-e552da599724) for current issue scope. Use the logs linked from those files as the evidence. The old chat and research notes contain historical assumptions.
- The human walkthrough starts at [Start Here](00-START-HERE.md). Keep that guide approachable. Record implementation details, exact reproduction steps, and source limitations in the handoff or the appropriate research note.
- Prioritize [shared guide readiness](BENCH.md#shared-guide-readiness) before implementing the owner's [handheld instrument](HANDHELD-INSTRUMENT.md). Keep reusable bring-up instructions in the shared guides and instrument decisions in the brief.
- Use the real project path. Keep new files in this folder. The owner asked to avoid mapped drives, junctions, and startup changes. Use PowerShell and the existing ModusToolbox installation. Keep generated builds, Git/SDK scratch files and logs in this workspace.

## Hardware and safety of experiments

- Run `python tools/e84.py kits` before testing. COM numbers change. Use the full KitProg3 serial for flash, reset and backup. On a new kit, capture and verify the per-serial factory backup before programming. The project is for the USB camera variant. The camera itself connects to J2. Confirm the actual USB IDs before assuming its sensor or format.
- Close serial clients before taking a port. The dashboard, CLI and UART bench scripts share one exclusive handle per board. When flashing a demo temporarily, restore `e84-shell` and verify an `info` reply and the final baud. Keep radar off at idle unless asked otherwise.
- A normal OpenOCD attach can reset the target. For a fault snapshot put `-c "set ENABLE_ACQUIRE 0"` before the target config. Time spent halted for register reads is a test intervention. Avoid drawing reset conclusions from a normal acquisition.
- Keep stock vendor demos, reproduced failures, and production firmware distinct in the issue evidence. For radar, a valid control changes only the FIFO call, holds settings and kit constant, and records PC, SCB3 FIFO status and UART activity at a stall. A run that reaches its timeout establishes behavior for that interval.

## Project map and build

| Area | Location |
|---|---|
| Daily-use sensor firmware | `workspace/e84-shell/proj_cm33_ns/main.c` |
| Diagnostic radar variant | `workspace/11-radar-driver-check` and `tools/dev/radar_ab.py` |
| Radio examples | `workspace/20-wifi-scan`, `workspace/21-ble-findme` and `tools/dev/wireless_bench.py` |
| Serial CLI and dashboard | `tools/e84.py`, `tools/dashboard_server.py`, `tools/dashboard.html` |
| Factory flash dumps | `backups/oob-<serial>/` |
| Evidence | `logs/` and linked Linear issues |

Use `.\tools\e84.cmd build <app>` from the kit folder. The MCU app has three subprojects. Leave `TARGET=APP_KIT_PSE84_AI` for the Project Creator apps with the local BSP. Run `make getlibs` jobs serially to protect shared Git checkouts. See the handoff for the Cygwin Git environment issue and exact recovery.

## Record the result

- Give each test a target identity, firmware or checkout, command, duration, pass criteria, observed result and log path. Record the restored hardware state or the exact intervention still needed.
- Label claims as hardware verified, build verified, historical, or pending. Wi-Fi scans verify reception and repeat scanning. A BLE advertisement and service write verify the peripheral path. Access point association, IP traffic, concurrent radio operation, and integration with the sensor shell have independent acceptance criteria.
- Update the Linear issue's main description when an earlier conclusion is overturned. Keep the historical comments so later agents can reconstruct the experiment. Keep vendor reports in draft until the owner requests posting.
