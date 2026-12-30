# Workshop handoff report

The shared workshop is ready for independent builders. The [public repository](https://github.com/r44gh4v/psoc-edge-e84-workshop) was independently cloned back at `cd08fd9`. Access to the old chat, this folder, Linear, or the [private repository](https://github.com/r44gh4v/psoc-edge-e84-ai-kit-workshop) is unnecessary to run the public first lab. The public release has fresh Git history. Earlier notes remain in the private history and this workspace.

## Give everyone the same route

1. Send the [first-hour guide](https://github.com/r44gh4v/psoc-edge-e84-workshop/blob/main/docs/first-hour.md). It starts with J1, detection and a per-kit backup. Builders then create Infineon's Hello World example, observe its UART and LED, and change the blink delay.
2. Next, choose a single [feature lab](https://github.com/r44gh4v/psoc-edge-e84-workshop/blob/main/docs/features.md). The board map translates Arduino and ESP32 concepts. Debugging, recovery, and the optional dashboard have their own short instructions.
3. If working with an AI agent, open the checkout root. `$psoc-edge-e84` points the agent to the same guides and specifies the board's flash, UART, camera and debugger details. `$hardware-bringup` works for another board or component. Its bench record captures exact hardware, power, setup, observed result, and final device state.

## Evidence

| Check | Observed |
|---|---|
| Public staging audit | 26 files. Relative links and anchors resolve within the checkout. All tracked Python parses. A fresh public clone matched the audited tree. The public tree contains no factory dumps, firmware binaries, raw logs, vendor device trees or bench identifiers. |
| Host from the curated tree | A fresh project-local Python environment installed the pinned serial dependency. The launcher found the expected ModusToolbox and Programming Tools executables. It read firmware status and an IMU measurement from the connected kit. |
| Native build and debugging | The preceding clean-checkout run fetched stock Hello World and built all three subprojects. The combined HEX matched the existing bench build. VS Code F5 reached secure CM33 main, with CM55 attached, and resuming produced the Hello World UART banner. |
| Fresh MicroPython replay | The launcher fetched the pinned Infineon v1.0.0 HEX. The published sensor sequence found I²C address 0x44 and read 43.657584 °C on the powered board. The lab shell was restored, verified on COM9 at 115200 with radar off. |
| Dashboard, radios and radar | Live serial dashboard was tested at all three baud rates. Stock Wi-Fi scanning and BLE GATT writes passed. The controlled radar comparison documented a vendor FIFO overflow in the custom shell and stable acquisition with the bounded path. |
| Recovery | Three factory image sets passed checksum checks. The restore script wrote and verified saved regions on kit 2. That run did not show the factory-demo menu. Earlier kit 1 work did show the menu. |
| Skills | Both skill folders passed the format validator. The board skill points to the actual public workflow. The general skill separates setup, hardware observation, fault isolation and handoff. |

Raw evidence stays in the local `logs/` folder. The product-neutral record with scope and limitations is in the [shared verification page](../docs/verification.md).

## Where material lives now

| Location | Contents |
|---|---|
| [Repo root](../README.md) and `docs/` | One entry point and six focused guides for shared use |
| [Host tools](../tools/README.md) | Python setup, CLI, dashboard and multi-kit recorder |
| `workspace/`, `firmware/` and `backups/oob-*/` | Local examples, vendor downloads and per-device snapshots |
| `tools/dev/` and `tools/local/legacy/` | Local diagnostic scripts and old machine-specific helpers. They are outside the public history. |
| [Archive](archive/) | Original setup and learning material, research sources, project ideas and historical tool reference. Read current public guides for current steps. |
| [Bench notes](BENCH.md) and [handoff history](VS-CODE-HANDOFF.md) | The detailed private development and test record. |
| [Instrument brief](HANDHELD-INSTRUMENT.md) | Individual project. Kept out of the shared workshop. No new instrument implementation was done. |

The public guide works for a builder with a factory kit and an internet connection for vendor setup. The dashboard still needs the lab's sensor shell already on the kit. A second Windows machine and a first-time builder have not done the whole path end to end. Camera, display, speaker, Wi-Fi association and physical compass validation remain independent feature tests.

## Git maintenance

Update, 30 December 2026: the private repository was removed. In the kit folder, `origin` is now the public toolkit. The paragraph below is history.

`origin` is the private repository and the default destination for local `main`. `public` publishes only the clean `public-workshop` branch to the public repository's `main`. For future updates, review the exact content before publishing. Keep the public history descended from its reviewed public commit, without bringing in private commit ancestry or local artifacts.
