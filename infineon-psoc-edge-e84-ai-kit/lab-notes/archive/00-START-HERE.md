# How to use the board: start here

> Coming from Arduino or ESP32? Read [04-FROM-ARDUINO-AND-ESP32.md](04-FROM-ARDUINO-AND-ESP32.md) first: it maps everything you know onto this board.


On a new Windows PC, finish the [software setup](01-SETUP-GUIDE.md#1-software-setup) first. Open PowerShell in the kit folder and run these commands once per terminal. The alias is optional.

```powershell
Set-Alias e84 (Resolve-Path .\tools\e84.cmd).Path
e84 doctor
e84 kits
```

With several boards connected, add `-k` with the full serial to board commands. Check the current port first. For a new board, take a backup before programming. The examples without `-k` assume a single board.

## The idea in one paragraph
The board is a small computer with no screen. It runs **one program (firmware) at a time**, which you write on the PC, build, and copy onto the board ("flash"). It then runs on its own whenever it has power. The PC talks to it over USB through a **serial port** (see `e84 kits`), as lines of text.

## Plug in
- Use the USB-C port marked **J1 / KitProg3** (the one next to the debug chip). It powers the board, flashes it, and gives you the COM port. `e84 kits` should list it.
- The other USB-C (J2) is for the USB camera, or for making the board act as a USB device.
- Pins are **1.8 V**. Don't connect 3.3 V or 5 V sensors directly.

## Which way should I use?

| | Way | When | Power |
|---|---|---|---|
| ⭐ | **A. ModusToolbox in VS Code**: Infineon's official way | Real projects, anything serious | Everything: both cores, NPU, camera, Wi-Fi, BLE, radar, real debugger |
| | **B. MicroPython (Infineon's own build)**: the easy, robust way | Quick scripts and experiments, ESP32-MicroPython feel | I2C, SPI, PWM, ADC, PDM mic, Wi-Fi, timers. Not the NPU, camera or M55 |
| | **C. e84-shell + `e84` / dashboard / Python**: no coding | Exploring sensors, logging data for ML, PC-side programs | All on-board sensors, controlled from the PC |

They don't conflict: the board runs whichever you flashed last, and you can switch back any time.

### A. ModusToolbox in VS Code (Infineon's preferred way, recommended)
This is the ESP-IDF of this board. Install **Infineon ModusToolbox for VS Code** and **Cortex-Debug** for the IDE path. Each project is a folder in `workspace/` (no spaces allowed in the path).

```powershell
e84 examples radar                                      # browse ~60 official examples
e84 new mtb-example-psoc-edge-hello-world my-blinky     # copy one (VS Code files are generated too)
e84 build my-blinky                                     # build without programming
e84 code my-blinky                                      # open it in VS Code
```
With multiple kits, use `e84 build my-blinky --program -k COM9` to pick a target. For the default VS Code Program and F5 tasks, connect only the intended kit.

In VS Code:
- **Build:** `Ctrl+Shift+B`, or Terminal → Run Task → *Build*.
- **Program (flash):** Run Task → *Program*.
- **Debug:** `F5` → *Multi-Core Debug (KitProg3_MiniProg4)*. You get breakpoints, variables and registers on the real chip, which Arduino can't do.
- **Library Manager / Device Configurator:** Run Task → *Tool: ...*, or the ModusToolbox panel in the sidebar.
- **Serial output:** VS Code Serial Monitor, or `e84 monitor`.

Command-line equivalents: `e84 build my-blinky --program`, then `e84 monitor`.

Every project has three parts, because the chip has three processor setups:
- `proj_cm33_s`: security setup. Leave it alone.
- `proj_cm33_ns`: your main program on the 200 MHz core. **This is your "sketch".**
- `proj_cm55`: the 400 MHz core with the AI accelerator (NPU). Put heavy work here: audio, vision, neural networks.

### B. MicroPython (Infineon's build, easy and robust)
Infineon maintains its own MicroPython for this board. It's much more complete than the mainline port.

```powershell
e84 micropython          # downloads the latest Infineon release and flashes it
e84 monitor              # REPL; or use Thonny ("MicroPython (generic)", KitProg3 COM port) or: mpremote connect YOUR_COM_PORT
```
Tested on this kit (2026-12-11): REPL, `Pin` (LEDs), `I2C` (found all 4 sensors, read the SHT40), and `network.WLAN` (Wi-Fi scan). Also present: `SPI`, `PWM`, `ADC`, `Timer`, `PDM_PCM`, `deepcraft_model`, `asyncio`, `requests`.

```python
from machine import Pin, I2C
import time
led = Pin("P10_7", Pin.OUT)            # LED1; pin names are "P<port>_<pin>"
i2c = I2C(scl="P8_0", sda="P8_1", freq=400000)
print([hex(a) for a in i2c.scan()])    # ['0x18', '0x44', '0x68', '0x77']
i2c.writeto(0x44, b"\xfd"); time.sleep_ms(10); d = i2c.readfrom(0x44, 6)
print(-45 + 175 * ((d[0] << 8) | d[1]) / 65535, "C")
```
Docs: https://github.com/Infineon/micropython-psoc-edge (see `docs/psoc-edge/quickref.rst`). Back to the control firmware: `e84 flash-shell`.

### C. No coding: control firmware + `e84`
**e84-shell** is the lab control firmware. The shared Git checkout contains the dashboard and CLI. Ask the lab owner to provision a backed-up kit with the shell, or use a kit that already has it. The official examples and MicroPython can be used without the shell.

```powershell
e84 kits                 # identify the board serial and COM port
e84 cmd info             # expect fw: e84-shell before starting the dashboard
e84 cmd "read all"       # motion, temperature, humidity, pressure, sound, button
e84 cmd "rgb 1 0 0"      # RGB LED red
e84 shell                # type commands interactively; "help" lists them
e84 stream 20 imu --csv wave.csv   # record motion data (Ctrl+C stops)
e84 dashboard            # browser page with live charts and buttons
```
Choose your COM port in **Board**, then click **Connect**. Use **Refresh ports** after plugging another board in. The **Browser serial picker** is also available in Chrome or Edge. Disconnect the dashboard before opening that same port in a terminal.

From Python on the PC:
```python
from e84 import Board
with Board() as b:
    print(b.read("env")); b.rgb(0, 1, 0)
```
### Machine learning (with A, or B for running models)
1. Record data: with e84-shell, `e84 stream ... --csv`. Or use DEEPCRAFT Studio's streaming firmware.
2. Train a model in **DEEPCRAFT Studio** (installed). It exports C code or a model file.
3. Convert the model with the **DEEPCRAFT Model Converter** (installed) for the NPU.
4. Drop it into an ML example, for example `mtb-example-psoc-edge-ml-deepcraft-deploy-*`, then build and flash.

See [02-LEARNING-PATH.md](02-LEARNING-PATH.md) Levels 5–7.

## Getting unstuck
| Problem | Fix |
|---|---|
| `e84` says "Access is denied" on the selected COM port | Something else holds the port: dashboard tab, serial terminal, or another `e84 shell`. Close it. |
| Board doesn't answer | `e84 reset`. If the board runs a different demo, check its own UART instructions. For the confirmed old shell radar stall, see [bench status](BENCH.md). |
| Debugger "resets" a running board | OpenOCD's default connect *acquires* the chip (reset + halt in the boot ROM). To look at a running program without disturbing it, add `-c "set ENABLE_ACQUIRE 0"` before the `-f` options. |
| F5 says the GDB server quit | Stop any debug session already using the same KitProg3, including one in another VS Code window. Then rerun the launch with only the intended probe connected. |
| Want the factory demo back | Confirm the full serial and run `e84 restore -k SERIAL --check-only` before `e84 restore -k SERIAL`. See the [setup guide](01-SETUP-GUIDE.md). |
| Build error about spaces in the path | Projects must be in `workspace/` under a path without spaces |
| Several boards plugged in | Add `-k <serial or COM port>` to any `e84` command |

## What next
- [02-LEARNING-PATH.md](02-LEARNING-PATH.md): step-by-step skills, from blinky to multi-core AI
- [03-PROJECT-IDEAS.md](03-PROJECT-IDEAS.md): 40+ projects to build with the 7 kits
- [tools/README.md](tools/README.md): every `e84` and e84-shell command
- [01-SETUP-GUIDE.md](01-SETUP-GUIDE.md): what's installed and why
