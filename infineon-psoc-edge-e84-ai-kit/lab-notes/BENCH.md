# Bench status · 15 December 2026

See [VS Code handoff](VS-CODE-HANDOFF.md) for the latest hardware results and the paused build state.

Use the kit folder as your working directory. The local launcher is `.\tools\e84.cmd`. The CLI works directly with the renamed workspace. No mapped drives, startup changes or global PATH setup are needed.

| Kit | KitProg serial | Last port | Status |
|---|---|---|---|
| 1 | 1920038900212400 | COM8 | Disconnected. Last recorded firmware 0.3.0. Upgrade when available. |
| 2 | 1819048900212400 | COM9 | Probe 2.90.1804, e84-shell 0.5.1, five-minute radar test passed |
| 3 | 201B048900212400 | COM10 | Probe updated to 2.90.1804, rebuilt e84-shell 0.5.1 flashed and verified |
| 4–7 | Unknown | — | Back up separately before programming |

The three backup folders passed both size and SHA-256 checks. Kits 1 and 3 have identical original images. Kit 2 has different images. Always use the matching serial. The revised restore script was tested in check-only mode, including refusal of a mismatched folder. The earlier physical restore was on kit 1.

## Try both boards

From PowerShell in this directory, check the ports first.

```powershell
.\tools\e84.cmd kits
python tools\compare.py COM9 COM10 --seconds 20
```

Turn one board gently while the other stays still. Its rotation column (deg/s) should rise. Speak near one microphone and watch dBFS move toward zero. The script records levels only. Temperature includes board heating. Readings are sequential and unsuitable for acoustic triangulation. Each run writes a new CSV to [logs](logs/). The first capture (local record: `logs/compare-20261215-191501-536459.csv`) contains eight rows per board.

## Build and debug

```powershell
.\tools\e84.cmd build 01-hello-world
.\tools\e84.cmd code 01-hello-world
```

Build leaves firmware unchanged. Open `proj_cm33_ns/main.c` to see the application loop. Connect just one backed-up board before using the default VS Code Program or F5 tasks. With multiple probes, flash a built app with `.\tools\e84.cmd flash 01-hello-world -k COM10`. Return to the sensor shell with `.\tools\e84.cmd flash-shell -k COM10`.

## Evidence

- GCC_ARM rebuilt all three subprojects in each of 01-hello-world, e84-shell and 10-radar-example. VS Code files regenerated for each. The official radar example is separate from the shell driver fixes.
- Kit 2 serial (local record: `logs/kit2-final-baud.txt`) passed at 115200, 1M and 2M with 25.2, 83.7 and 97.9 full samples/s respectively and zero bad lines. Leave 921600 disabled.
- Kit 2 fault test (local record: `logs/kit2-final-faults.txt`) passed 15 checks. Radar recovered in 3.1 s. Five-minute run (local record: `logs/kit2-final-soak.txt`) recorded 3,001 samples without gaps or new stalls.
- Kit 3 passed six interrupted-link cases (local record: `logs/kit3-strand.txt`). The 27 recorded framing errors came from deliberately sending at the wrong speed. Radar (local record: `logs/kit3-radar.txt`) returned 601 samples in 60 s without gaps. Presence stayed true throughout both runs, so these checks establish streaming stability only.
- Both boards were left at 115200 with streams stopped and radar off.

## Follow-up results

- BLE Find Me on COM9 advertised and received GATT writes 1 and 0. Windows Bluetooth returned to its original off state. BLE hardware log (local record: `logs/ble-hardware-retry.txt`).
- Controlled radar comparison reproduced the stall with the vendor FIFO call at 13.38 seconds. The bounded control returned 499 frames in 50 seconds with zero overflows. The capture shows the SPI status wait and a raw overflow bit. The production shell was restored to COM9 with radar off. Radar comparison log (local record: `logs/radar-ab-rerun-com9.txt`).
- FreeRTOS Wi-Fi scan, dashboard, MicroPython PDM and the low-level debugger check are recorded in [the handoff](VS-CODE-HANDOFF.md).

## Remaining checks

- R44-117 · Physical compass calibration and tilt validation.
- R44-102 · Supplied USB camera on J2 and NPU inference.
- R44-123 · VS Code F5 debugging, breakpoint and resume.
- R44-122 · Join the owner's lab Wi-Fi network and verify local IP traffic.
- R44-94 · Reconnect kit 1 and finish onboarding kits 4–7.
- R44-116 · The upstream radar report is still a draft.

## Shared guide readiness

Use [Start Here](00-START-HERE.md) and the [setup guide](01-SETUP-GUIDE.md) as a first-time user would. Record the exact kit serial, tool versions and any steps that require help. The following checks define when the shared walkthrough is ready to hand to another builder. [Linear R44-92](https://linear.app/r44gh4v/issue/R44-92).

| Step | What the next user should be able to verify | Evidence or gap |
|---|---|---|
| Identify and back up | Match the port to the KitProg3 serial. Validate both backup hashes before flashing. | Three kit backups verified. Repeat the walkthrough on a second kit or with a new builder. |
| Build and program | Build hello-world from the real workspace path. Flash to the selected serial and observe the console or LED. | An isolated checkout installed the host tools, fetched the example, and built all three targets. Its combined image matched the bench build byte for byte. |
| Inspect and control | Use the CLI and dashboard to read sensors, toggle an LED, disconnect and release the port. | Proven on COM9. The local dashboard launcher is the documented default. |
| Debug | Launch VS Code F5, stop at a breakpoint, inspect and resume. | The owner reached CM33 secure `main` in VS Code with the CM55 debug session attached. I resumed the same target via its OpenOCD session and captured the hello-world UART banner. |
| Recover | Verify the per-serial recovery image and return the board to the sensor shell. | Current script wrote and verified the saved regions on kit 2 and the sensor shell was restored. The factory-demo menu did not appear in the UART capture. An earlier menu test passed on kit 1. |
| Optional peripherals | Identify extra parts, verify the stock demo and record exactly what worked. | Wi-Fi scan and BLE GATT passed. Wi-Fi association, compass orientation, USB camera, DSI and speaker have separate checks. |

Cross-check the human guides and [agent instructions](AGENTS.md) against the resulting notes. Keep remaining hardware-specific tests visible. The [instrument brief](HANDHELD-INSTRUMENT.md) is ready for discussion. Implementation follows the shared walkthrough.

### Release checks on 16 December 2026

- Windows PowerShell bootstrapped the project-local Python environment. Python 3.14.9 and pyserial 3.5 found the expected ModusToolbox 3.9 and Programming Tools 2.0 executables.
- A fresh staged snapshot fetched the official hello-world app, generated its VS Code workspace and built all three targets. The combined HEX was 201,465 bytes. Its SHA-256 matched the existing bench build. Evidence lives locally in `logs/release-clean-host.txt`, `logs/release-clean-create.txt` and `logs/release-clean-build.txt`.
- All three saved backup sets passed their size and SHA-256 checks. On kit 2, the restore wrote and verified RRAM plus nine populated QSPI ranges. The original factory menu was not captured on UART. A verified shell flash booted and answered `info` afterward. Local records include `logs/release-restore-final.txt` and `logs/release-post-restore-final.txt`.
- The dashboard launcher passed another live test on COM9 from the project Python environment. The browser streamed at 115200, 1M and 2M, acknowledged LED commands, disconnected and reconnected. The CLI reopened the released port and read firmware 0.5.1 at 115200 with radar off. Local records include `logs/release-dashboard-hardware.txt` and `logs/release-after-f5-info.txt`. See [dashboard instructions](tools/README.md#dashboard).
- The [board skill](.agents/skills/psoc-edge-e84/SKILL.md) passed the skill validator. The tracked Markdown links and Python syntax were checked against the staged snapshot.
