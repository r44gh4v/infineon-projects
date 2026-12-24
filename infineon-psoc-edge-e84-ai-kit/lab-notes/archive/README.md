# PSOC Edge E84 AI Kit (KIT_PSE84_AI) × 7

Windows bring-up, learning material and host tools for builders sharing the seven Infineon kits. Start with the [human walkthrough](00-START-HERE.md), or use the [board skill](.agents/skills/psoc-edge-e84/SKILL.md) and [agent instructions](AGENTS.md) when working with Codex.

**[Bench status](BENCH.md)** · **[VS Code handoff](VS-CODE-HANDOFF.md)** · **[Linear project](https://linear.app/r44gh4v/project/psoc-edge-e84-ai-kits-e552da599724)**

The [workshop repository](https://github.com/r44gh4v/psoc-edge-e84-kit-workshop) is private. Builders with access can clone `main` and open the clone's root in VS Code or Codex CLI. Agents can use `$psoc-edge-e84` or read its linked skill file.

The shared guides are the foundation for everyone using the kits. Finish and validate the [onboarding walkthrough](BENCH.md#shared-guide-readiness) before starting the owner's [handheld instrument](HANDHELD-INSTRUMENT.md).

| File | What |
|---|---|
| **[00-START-HERE.md](00-START-HERE.md)** | **How to use the board day to day: plug in, control it, write firmware, ML, fixes** |
| **[04-FROM-ARDUINO-AND-ESP32.md](04-FROM-ARDUINO-AND-ESP32.md)** | **The ecosystem explained for Arduino/ESP32 users: concept map, blink side by side, every way to program the board** |
| [01-SETUP-GUIDE.md](01-SETUP-GUIDE.md) | Install, firmware update, **factory-demo backup**, build/flash workflow, ML tooling, other frameworks. Tested on this laptop |
| [02-LEARNING-PATH.md](02-LEARNING-PATH.md) | Levels 0–7, from blinky to multi-core edge AI, mapped to the 57 official examples |
| [03-PROJECT-IDEAS.md](03-PROJECT-IDEAS.md) | 40+ project ideas (multi-kit, industrial, fun, research), with top picks and a roadmap |
| [research/](research/) | Deep reference: [hardware](research/01-hardware.md) (pins, buses, boot, camera), [software](research/02-software.md) (all 158 examples, ML flow, licences), [community projects](research/03-community-projects.md), [reviews/benchmarks/comparisons](research/04-wider-context.md), [e84-shell roadmap plans](research/05-e84-shell-roadmap-plans.md) (magnetometer, faster serial, Wi-Fi; each checked by a second agent) |
| [tools/](tools/) | **`e84` CLI + Python API, browser dashboard, e84-shell control firmware**: the easy way to flash and control kits |
| [backups/](backups/) | Factory backup and recovery scripts. Per-serial images stay local |
| [workspace/](workspace/) | Local ModusToolbox apps and `mtb_shared`, populated by Project Creator |
| [firmware/](firmware/) and [logs/](logs/) | Local downloads and bench evidence. Git carries the directory notes |
| `downloads/` and `tools/local/legacy/` | Lab-only vendor references and historical desktop scripts |

## Start from a checkout

Install the vendor tools using the [setup guide](01-SETUP-GUIDE.md#1-software-setup). In the kit folder, run the host bootstrap and list connected probes.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\setup-host.ps1
.\tools\e84.cmd kits
```

Use the full serial with `-k` for backup and programming. Check out under a path without spaces. Vendor apps, firmware binaries, raw logs, per-kit backups and the lab-local shell workspace stay out of the source repository. The dashboard works with kits already running the lab's sensor shell. See [dashboard instructions](00-START-HERE.md#c-no-coding-control-firmware--e84).

- [x] Kit detected (KitProg3 on COM8), chip PSE846GPS2DBZC4A B0, boot OK
- [x] KitProg3 FW 2.80 → 2.90
- [x] Factory demo backed up and restore verified
- [x] Hello-world created, built, flashed and verified on UART
- [x] Installed Infineon software checked on Dec 10; Multi-Sense pack removed; installer cache cleared
- [x] e84-shell firmware + `e84` CLI + dashboard built (launcher COM picker tested live); kit 1920038900212400 now runs e84-shell
- [x] Mainline MicroPython evaluated (v1.29 / v1.30-preview): REPL works, but no I2C/Wi-Fi yet. Infineon's fork v1.0.0 has them, tested 2026-12-11 (REPL, I2C sensors, Wi-Fi scan; `e84 micropython`)
- [x] ML Pack, DEEPCRAFT Model Converter, ARM Toolchain for Embedded installed (verified 2026-12-10)
- [x] e84-shell v0.2 added PDM microphones (level, peak, pitch); v0.3 adds the 60 GHz radar with on-board presence/range processing (`radar on`); v0.3.1 fixes the radar freeze (an SPI driver hang, not a reset), soak-tested on kit 2; v0.3.2 adds a radar watchdog (stale presence is never reported) and input checks; v0.4.0 adds the BMM350 magnetometer over I3C (`read mag`, compass heading, calibration). Heading axes still need a bench check (`python tools/dev/compass_bench.py`); v0.5.0/0.5.1 add runtime link speed 1M/2M (`--baud`, dashboard Link selector; 921600 dropped because KitProg3 garbles it) with a watchdog that falls back to 115200, and a non-blocking SHT40 read. Bench-tested on kit 2: `all` streams at 100 samples/s at 2M
- [x] Arduino/ESP32 ecosystem guide (04-FROM-ARDUINO-AND-ESP32.md); project tracked in Linear (project P-R44-3)
- [ ] Set up remaining kits individually. See [bench status](BENCH.md).
