# Infineon PSOC Edge E84 projects

Projects for the Infineon **KIT_PSE84_AI** board: a sensor-played music instrument, display drivers, a sensor shell, and the tools to build, flash and recover the board.

| Folder | What it is |
|---|---|
| [`music-instrument/`](music-instrument/README.md) | **TESSERA**: tilt, tap and wave to play sound and light. The synth runs on the board. |
| [`display-lab/`](display-lab/README.md) | Wiring, tuning and measured speeds for a 2.8" ST7789P3 SPI display, plus MicroPython drivers |
| [`infineon-psoc-edge-e84-ai-kit/workspace/`](infineon-psoc-edge-e84-ai-kit/workspace/) | Our sources for `e84-shell` (sensor shell), `e84-tft-lab` and `e84-lvgl-lab` |
| [`infineon-psoc-edge-e84-ai-kit/`](infineon-psoc-edge-e84-ai-kit/README.md) | Beginner guides, the `e84` command-line tool, browser dashboard, backup and restore. Also published [on its own](https://github.com/r44gh4v/infineon-psoc-edge-e84-toolkit). |
| [`infineon-psoc-edge-e84-ai-kit/lab-notes/`](infineon-psoc-edge-e84-ai-kit/lab-notes/) | Bench notes, project ideas and background research |

## Continue this work

Clone to a path **without spaces**, then follow the setup in [HANDOFF.md](HANDOFF.md).

    git clone --recurse-submodules https://github.com/r44gh4v/infineon-projects.git

Using a coding agent? Open the clone in it and say:

> Read HANDOFF.md, check which setup steps are done on this machine, help me finish them, then suggest what to work on next.

New to the board? Start with the [first-hour guide](infineon-psoc-edge-e84-ai-kit/docs/first-hour.md).
