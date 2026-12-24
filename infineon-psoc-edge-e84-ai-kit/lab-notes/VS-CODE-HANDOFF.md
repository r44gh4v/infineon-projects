# VS Code handoff · 15 December 2026

Open this project folder in the Codex extension for VS Code or start Codex CLI from it. Give the next session this file as context. The app projects and source live under `workspace/`. Build from that path directly. Keep new project material inside this folder. The user asked to avoid mapped drives, junctions and startup changes.

## Hardware evidence

| Check | Result | Evidence |
|---|---|---|
| Kit 2 | COM9, serial 1819048900212400, KitProg3 2.90.1804. This was the only kit Windows enumerated. Restored e84-shell 0.5.1 and confirmed 115200 with radar off. | Final board check (local record: `logs/radar-ab-rerun-com9.txt`) |
| Dashboard | Launcher COM picker worked in Chrome against real COM9 at 115200, 1M and 2M. LED acknowledgements, return to 115200, reconnect and disconnect verified. The original browser picker remains available. | Dashboard test (local record: `logs/dashboard-bench.txt`) |
| Wi-Fi | Stock Infineon FreeRTOS/WCM example built and programmed to COM9. Returned 11 distinct access points and began another scan. A network association or TCP session needs a separate test. | Wi-Fi test (local record: `logs/wifi-hardware.txt`) |
| Bluetooth LE | Kit 2 advertised as Find Me Target and the board confirmed Immediate Alert writes of 1 and 0 over UART. Windows Bluetooth started off. It was temporarily enabled for validation and restored to off. | BLE retry (local record: `logs/ble-hardware-retry.txt`) |
| MicroPython | Infineon v1.0.0 PDM at 16 kHz read 320 bytes with 159 distinct byte values. Tested pin names P8_5/P8_6. | PDM log (local record: `logs/mpy-mic.txt`) |
| Debug | VS Code F5 programmed hello-world and stopped at secure CM33 `main` with CM55 attached. Resuming that target produced the hello-world UART banner. The sensor shell was restored. | Resume capture (local record: `logs/release-vscode-resume.txt`) |
| Radar stock example | Factory-targeted Infineon CM55 gesture example used its P0 preset and its own SPI state machine. 421 inference outputs through 65 seconds on COM9. | Stock run (local record: `logs/radar-stock-65s.txt`) |

## Controlled radar result

On kit 2 (COM9), the 0.5.1 shell with the bounded FIFO reader produced 499 frames and answered 186 status requests in 50 seconds. It reported zero SPI timeouts, overflows, or stalls. The diagnostic image substituted only the vendor FIFO call in the application source and became silent at 13.38 seconds, including the UART wait.

OpenOCD attached with `ENABLE_ACQUIRE 0`. The sampled PC resolved to `Cy_SCB_SPI_GetTransferStatus`. SCB3 RX control was `0x23` (trigger setting), status was `0x22000022` (34 entries), raw RX interrupt was `0x2c` (including overflow bit `0x20`), and mask was `0x1`. This independently reproduces the failure in the shell's integration of the vendor driver and ties it to the overflow/transfer-wait path. The stock CM55 P0 demo ran for 65 seconds through a different acquisition path. The evidence supports retaining the bounded reader and narrowing the upstream draft to the reproduced conditions.

Repeat with `python tools/dev/radar_ab.py 1819048900212400` after building both images. The runner requires a per-kit backup and restores the bounded image. It skips stale UART replies with explicit reply predicates. The first attempt returned a delayed echo acknowledgement to an info request and was aborted. The host CLI now ignores delayed echo acknowledgements during non-echo commands.

## Pick up in this order

1. Physical compass validation (R44-117). Use the guided rotation script. Record reference headings and tilt error. Keep the heading labeled provisional until tested.
2. Verify the supplied USB/UVC camera (R44-102). Confirm its IDs and usable mode before building the stock example. Use the example's DSI output or implement explicit UART inference reporting.
3. Finish the remaining kits as they become available (R44-94). The new-builder walkthrough can use the private workshop repo and a backed-up kit.
4. Verify association and a local IP round trip on the owner's lab access point (R44-122). Scan and BLE service verification are done in R44-119. Combined Wi-Fi/BLE operation and shell integration are separate experiments.

## Build recovery

Concurrent Project Creator jobs collided in the shared library checkouts. Both radio apps were recovered by leaving them in separate app directories, setting `TARGET=APP_KIT_PSE84_AI`, and retrying `make getlibs` serially. The command runner inherited Git config settings that ModusToolbox's Cygwin Git rejected. On this host, clear `Env:GIT_CONFIG_COUNT` for the setup shell only before running getlibs. Do not print Git config environment values.

## Guide audit

Start with [Start Here](00-START-HERE.md) and [Bench status](BENCH.md). The setup and Arduino/ESP32 guides now use current port discovery and the USB camera variant. The learning path distinguishes stock display output from a UART-only adaptation. The five research notes retain their historical hardware and software references and point to the current bench results. Project ideas remain proposals.

[Linear project](https://linear.app/r44gh4v/project/psoc-edge-e84-ai-kits-e552da599724) records owner-visible status. R44-93 covers the dashboard. R44-119 covers verified Wi-Fi scanning and BLE GATT. R44-117 covers physical compass verification. R44-94 covers remaining kits.
