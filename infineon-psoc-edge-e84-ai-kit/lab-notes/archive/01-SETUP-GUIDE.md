# PSOC Edge E84 AI Kit setup guide

Use this guide on Windows 11 with the KIT_PSE84_AI. Read [bench status](BENCH.md) for the hardware, versions and limits of each verified step.

---

## 0. What's in the box and what plugs where

```
            ┌──────────────────────────────────────────────┐
  J2 USB-C ─┤ PSOC E84 USB (device OR host)     [SW1 user] │
  J1 USB-C ─┤ KitProg3: program / debug / UART  [SW2 reset]│
            │                                              │
            │  radar BGT60TR13C   IMU BMI270  mag BMM350   │
            │  baro DPS368        hum SHT40   2x PDM mics  │
            │  Wi-Fi6/BT5.4 (CYW55513)  64MB QSPI  16MB RAM│
            │                                   J10 DSI ───┤ R-Pi display FPC
            └──────────────────────────────────────────────┘
```

| Port | Use it for |
|---|---|
| **J1** (next to the amber LED) | **Always** connect this to the PC. It provides power, flashing, debugging and the serial console on **115200 8N1**. Find its COM number with `e84 kits`. |
| **J2** | (a) The **USB camera** (the board switches J2 to host mode and LED D11 lights up), (b) DEEPCRAFT data streaming / USB-device demos to the PC. |

**Camera:** this kit has the USB camera variant. Use **J2** and select USB/UVC mode in the vision example. Several revisions of the USB module exist. Verify the supplied camera's USB vendor and product IDs before choosing its resolution or editing the example's device table. The parallel DVP camera uses a different connector and firmware setting.

**Voltage trap:** nearly every MCU pin is **1.8 V**. Only P16.x and P17.x (J14 and the J7 Qwiic connector, both unpopulated) are 3.3 V. Never connect 3.3 V or 5 V sensors directly to anything else.

---

## 1. Software setup

| Component | Version | Status |
|---|---|---|
| ModusToolbox Tools Package | 3.9.0 | ✅ installed (`C:\Users\r44gh4v\ModusToolbox\tools_3.9`) |
| ModusToolbox Setup (installer and updater) | 1.8.1 | ✅ (`C:\Users\r44gh4v\Infineon\ModusToolboxSetup`) |
| Programming Tools (OpenOCD, fw-loader, Programmer GUI) | 2.0 | ✅ (`C:\Infineon\Tools\ModusToolboxProgtools-2.0`) |
| Arm GCC | 14.2.1 | ✅ |
| Edge Protect Security Suite (image signing) | 2.4.0 | ✅ |
| DEEPCRAFT Studio | 5.16 | ✅ |
| J-Link, VS Code, git, Python 3.14 | – | ✅ |
| **ModusToolbox Machine Learning Pack** | 3.3.0 | ✅ Installed, checked locally 2026-12-15 |
| **DEEPCRAFT Model Converter** | 6.1 | ✅ Installed, checked locally 2026-12-15 |
| **ARM Toolchain for Embedded (LLVM_ARM)** | 22.1 | ✅ Installed, checked locally 2026-12-15 |
| ModusToolbox Eclipse IDE | – | not needed. VS Code is enough |
| pyserial (for the `e84` tool) | 3.5 | ✅ installed (user site-packages) |
| `e84` CLI + dashboard + e84-shell firmware | firmware 0.5.1 (check with `e84 cmd info`) | ✅ [tools/](tools/), local launcher |

The installed package versions were checked against the registry on 2026-12-08 (Tools 3.9.0, ProgTools 2.0.0, Edge Protect 2.4.0, GCC 14.2.1, DEEPCRAFT Studio 5.16).

### Set up a new Windows machine

1. In Infineon ModusToolbox Setup, install Tools 3.9, ModusToolbox Programming Tools 2.0, Arm GCC 14.2.1, and the matching Edge Protect Security Suite. Install the KitProg3 drivers included with the programming tools. Use Infineon's installer when prompted to authenticate.
2. Install Python 3.11 or newer and Git. Check that `python --version` and `git --version` run in a new terminal. Install VS Code, Infineon ModusToolbox for VS Code, and Cortex-Debug if you want IDE debugging. The measured extension versions are 1.14.0 and 1.12.1.
3. Place the checkout under a short path without spaces. From its root, run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\setup-host.ps1
.\tools\e84.cmd doctor
.\tools\e84.cmd kits
```

The script puts pyserial in the project-local `.venv`. `doctor` checks Python and the ModusToolbox executables. Connect the kit over J1 using a data cable. `kits` should list its KitProg3 serial and COM port. For customized install paths, set `E84_MTB_TOOLS` and `E84_PROGRAMMING_TOOLS` in the current terminal. Point them to the Tools 3.9 and Programming Tools 2.0 package directories respectively.

Install the Machine Learning Pack, DEEPCRAFT Studio and Model Converter only when following the ML path. The host bootstrap does not remove drivers, change machine execution policy, or modify system PATH.

---

## 2. Check KitProg3 firmware

The installed updater provides 2.90.1804. Replace SERIAL with the full serial from the device list and update only the intended probe.

```powershell
& "C:\Infineon\Tools\ModusToolboxProgtools-2.0\fw-loader\bin\fw-loader.exe" --device-list
& "C:\Infineon\Tools\ModusToolboxProgtools-2.0\fw-loader\bin\fw-loader.exe" --update-kp3 SERIAL
```
✅ Kit `1920038900212400` was updated 2.80 → **2.90.1804**.

---

## 3. ⚠️ Back up the factory demo BEFORE flashing anything

The first program operation replaces the factory demo. Save the original RRAM and QSPI contents under the board serial first. Use the full serial reported by `kits` in place of SERIAL.

```powershell
.\tools\e84.cmd kits
.\tools\e84.cmd backup -k SERIAL
.\tools\e84.cmd restore -k SERIAL --check-only
```

To replace the running application with that backup, use `.\tools\e84.cmd restore -k SERIAL`. The CLI checks both file sizes and SHA-256 hashes and pins OpenOCD to the selected serial. A repeat backup stops if the directory exists. A failed backup must be investigated before programming. A normal restore writes the used QSPI blocks only.

What the backup contains: internal RRAM user area (`0x22011000`, 356 KB) and the full 64 MB QSPI flash (`0x60000000`). Only about 5.3 MB is used: extended-boot images, the 3 core images, and the DEEPCRAFT models and audio assets.

### What the factory demo does
- On the selected KitProg3 serial console at 115200 press SW2 (reset) to get the menu. **1** = Voice Assistant ("**Okay Infineon**", then LED commands), **2** = Radar Gesture (stand the board upright about 60 cm away; push, swipe L/R/U/D; the red LED blinks). Press **b** to go back.
- Without a PC, press SW1 to start the Voice Assistant.
- The Ready Models in the demo have an evaluation timer. After a while it prints *"The evaluation period has ended…"*. Reset to restart it.

---

## 4. Workspace: paths must not contain spaces

Use [workspace/](workspace/) directly. Keep every part of the path free of spaces. The apps and shared libraries live here. No mapped drive or startup script is needed.

---
## 5. Create → build → flash (CLI)

From the kit folder, run the commands below after verifying the factory backup in section 3. Replace `SERIAL` with the full probe serial listed by `kits`. Skip `new` if the example folder already exists.

```powershell
.\tools\e84.cmd new mtb-example-psoc-edge-hello-world 01-hello-world
.\tools\e84.cmd build 01-hello-world
.\tools\e84.cmd flash 01-hello-world -k SERIAL
.\tools\e84.cmd monitor -k SERIAL
```

Expect OpenOCD to report `Verified OK`. LED1 should blink. With the monitor open, press SW2 to see the hello-world banner. Exit the monitor with Ctrl+C. Open the generated workspace with `.\tools\e84.cmd code 01-hello-world`. The debug task may reprogram the board, so use an already backed-up kit. Connect only the intended probe for the stock IDE launch.

Project Creator pulls the stock vendor app and its libraries from Infineon. For a library update or interrupted dependency fetch, run `.\tools\e84.cmd deps 01-hello-world` and build again. Run dependency jobs one at a time. The successful build combines the secure CM33, non-secure CM33 and CM55 images into `workspace/01-hello-world/build/app_combined.hex`.

**Serial console:** use PuTTY or Tera Term, or the VS Code "Serial Monitor" extension, on **115200 8N1** on the port shown by `e84 kits`. Only one program can open the selected port at a time.

### Build gotchas
- `CONFIG=Release` with GCC can fail on Helium (CMSIS-DSP) instructions in the ML examples. Use `CONFIG=Debug`, or `TOOLCHAIN=LLVM_ARM`.
- The voice-assistant example defaults to `TOOLCHAIN=LLVM_ARM`.
- Don't rename the BSP. Some examples (deploy-vision) check for `KIT_PSE84_AI` literally.
- Keep the workspace out of OneDrive-synced folders.

---

## 5b. The easy way: `e84` + e84-shell firmware + dashboard ✅

Full docs: [tools/README.md](tools/README.md). In short:
```powershell
e84 kits                 # which kits are plugged in (serial ↔ COM port)
e84 cmd info             # check for e84-shell on a provisioned kit
e84 cmd "read all"       # all sensors as JSON
e84 cmd "rgb 0 1 1"      # control LEDs
e84 shell                # interactive console
e84 stream 50 imu --csv data.csv     # record data
e84 dashboard            # live browser dashboard using the local COM picker
e84 new <example> <name>; e84 build <name> --program   # any Infineon example
```
Python: `from e84 import Board; b = Board(); b.read("env")`.

## 6. How a PSOC Edge app is structured (read once, saves hours)

```
Secure-Enclave ROM → Extended Boot (Infineon, RRAM)
   → proj_cm33_s   (Cortex-M33 SECURE: TrustZone/protection setup, then jumps to NS)
   → proj_cm33_ns  (Cortex-M33 NON-SECURE: clocks/pins/peripherals, Wi-Fi/BT; calls Cy_SysEnableCM55())
   → proj_cm55     (Cortex-M55 400 MHz + Helium + Ethos-U55 NPU: ML, camera, graphics, audio)
```
- Every app has **3 sub-projects**, even if you only write code in one of them.
- The M33 (200 MHz, low-power domain, with the NNLite accelerator) suits always-on sensing, connectivity and control. The M55 (400 MHz, high-performance domain) runs the heavy work and can be powered off.
- The cores talk over **IPC pipes** (see the `ipc-pipes` example) or shared memory (`m33_m55_shared` in SoCMEM).
- Code runs XIP from the 64 MB QSPI flash by default. The Ethos-U55 tensor arena **must be in SoCMEM** (5 MB on-chip).
- Memory layout is set in the Memory Configurator (`bsps/TARGET_APP_KIT_PSE84_AI/config/design.modus`). If you move the M55 image, update `CM55_APP_BOOT_ADDR`.

---

## 7. ML tooling: which one when

| You want to… | Use |
|---|---|
| Collect sensor data (mic/IMU/radar/baro/humidity/mag) and train a model without writing ML code | **DEEPCRAFT Studio** (installed). Flash the *data-collection* firmware (below), use the Graph UX to record and label, train in the cloud (3,000 free min/month), then *Generate code* to get `model.c/.h` |
| Use a ready-made model (cry, cough, snore, siren, sound direction, radar gesture, IMU fall) | DEEPCRAFT **Ready Models** + example `ml-deepcraft-deploy-ready-model` (60-day evaluation licence) |
| Bring your own TFLite/ONNX/PyTorch model (YOLO, MobileNet, your Keras net, Edge Impulse export…) | **DEEPCRAFT Model Converter** (installed). It quantizes, compiles with Vela for the Ethos-U55-128, then validates on target. Or do it by hand: `pip install ethos-u-vela` → `vela --accelerator-config ethos-u55-128 model_int8.tflite` |
| Profile a model on the NPU vs the M55 | Examples `ml-profiler` / `ml-deepcraft-profiler` (need the ML Pack / Model Converter) |
| Voice commands with a custom wake word | **DEEPCRAFT Voice Assistant** (web tool, login) + `voice-assistant-deploy` |

### DEEPCRAFT data collection (streaming firmware)
1. Download `KIT_PSE84_AI_data_collection.zip` from the [Imagimob AI-kit page](https://developer.imagimob.com/deepcraft-studio/getting-started/infineon-boards/psoc-edge-e84-ai-kit), or build the `mtb-example-psoc-edge-ml-deepcraft-data-collection` example.
2. Flash the hex with the **ModusToolbox Programmer** (`C:\Infineon\Tools\ModusToolboxProgtools-2.0\mtb-programmer\mtb-programmer.exe`, KitProg3 CMSIS-DAP BULK, board KIT_PSE84_AI), or use the web flasher <https://osts.infineon.com/devkit>.
3. **Move the cable from J1 to J2.** Studio streams over the MCU's own USB port. Wi-Fi streaming is also possible; set it up on the J1 console with `WIFI Setup`.
4. In Studio: New project → Graph UX → add board sensor nodes, a Data Track and a Label node, plus a **Local Camera** node (the laptop webcam) to film yourself while recording, which makes labelling easier.
5. Record the radar **on its own**. The other sensors can be recorded together.

---

## 8. Other ways to program it

| Framework | Status on KIT_PSE84_AI | Good for |
|---|---|---|
| **ModusToolbox C (FreeRTOS)** | First-class; everything works | Everything, especially camera, NPU and graphics |
| **MicroPython** (`psoc-edge` port) | ⚠️ **Tested here 2026-12-08: too early.** v1.29.0 and the v1.30 preview (2026-12-04) boot and give a REPL, but `machine` only has Pin/UART/RTC: **no I2C/SPI, so no sensors, and no Wi-Fi**. I2C and SPI are open PRs (micropython#19772, #19922). Flash with `e84 flash firmware.hex` (the package zip contains a plain hex) | Revisit when those PRs merge. **Better option found 2026-12-10:** Infineon's own fork [micropython-psoc-edge v1.0.0](https://github.com/Infineon/micropython-psoc-edge/releases) has I2C, SPI, PWM, Timer, ADC, PDM mic and Wi-Fi. **Tested here 2026-12-11:** REPL, Pin, I2C (all 4 sensors answer, SHT40 read), Wi-Fi scan. Install with `e84 micropython`. PDM capture also passed with a 320-byte hardware read |
| **Zephyr** | Upstream board `kit_pse84_ai` (m33, m33/ns, m55 with sysbuild) | RTOS-portable projects, west tooling. Some I2C/GPIO bugs reported |
| **Arduino** | Preview (Zephyr-based core, CM33 only; no ADC/PWM/Wi-Fi/USB yet) | Very simple sketches. Not ready for serious use |
| **Rust** | PAC only (`psoc-pac-pse8x4`) | Adventurous only |
| **Edge Impulse** | No official support | Export TFLite int8 → Model Converter/Vela |

MicroPython. Use the Infineon fork for sensors and Wi-Fi: `e84 micropython` downloads it into `firmware\micropython\` and flashes it. Mainline (GPIO/UART only) for comparison:
```powershell
# package from https://micropython.org/download/KIT_PSE84_AI/ (zip = firmware.hex + flash loader)
e84 flash firmware\micropython\mainline\pkg130\firmware.hex
e84 monitor        # or Thonny → "MicroPython (generic)" → your KitProg3 COM port
# >>> from machine import Pin; Pin('P10_7', Pin.OUT).value(1)   # LED1 on
```
Download the desired mainline package from the upstream page. The shareable checkout does not carry firmware binaries.

---

## 9. Raw tools cheat-sheet

```powershell
$o="C:\Infineon\Tools\ModusToolboxProgtools-2.0\openocd"
# identify chip / boot status
& "$o\bin\openocd.exe" -s "$o\scripts" -f interface/kitprog3.cfg -f target/infineon/pse84xgxs2.cfg -c "init; shutdown"
# reset the board from the PC
& "$o\bin\openocd.exe" -s "$o\scripts" -f interface/kitprog3.cfg -f target/infineon/pse84xgxs2.cfg -c "init; reset run; shutdown"
```
This kit reports: `PSE846GPS2DBZC4A`, silicon **B0** (rev 0x21), Extended Boot 1.1.0.1700, life-cycle **DEVELOPMENT**, `CYBOOT_SUCCESS`.
Use `pse84xgxs2.cfg` (the EPC2 part), **not** `pse84xgxs4.cfg`.

Multiple kits plugged in at once: get serials with `fw-loader --device-list`, then add `-c "adapter serial <serial>"` before `-f interface/kitprog3.cfg` in OpenOCD (flash `build/app_combined.hex` with `-c "program {…/app_combined.hex} verify reset exit"`). For `make program`, the simplest approach is one kit plugged in at a time. Each kit gets its own COM port.

---

## 10. Shopping list (optional, unlocks more projects)

| Item | Why |
|---|---|
| **Waveshare 4.3" DSI LCD (800×480, R-Pi 15-pin)** | The display most examples assume (LVGL, face-id, vision demos). check each example for other supported panels |
| Logitech C920 or HBVCAM OS02F10 2 MP | Better camera than the 0.3 MP stick (supported out of the box) |
| 2.54 mm pin headers + 1.25 mm 2-pin Molex 53261 + small 8 Ω speaker | Solder J5 (spare 1.8 V I/O) and J8 (speaker on the TLV320DAC3100 amp) |
| JST/Würth 2-pin 2 mm + 1S LiPo or 3× AA pack | J3 battery input (no charger on board) |
| 1.8 V↔3.3 V level shifter (TXS0108E / BSS138) | Connect any 3.3 V hardware to the 1.8 V pins |
| Qwiic connector (1 mm) | J7 3.3 V I2C. Add any Qwiic/STEMMA QT sensor |
