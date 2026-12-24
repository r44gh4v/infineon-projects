# Coming from Arduino and ESP32

You already know how microcontrollers work. This page maps what you know onto this board's world, so nothing feels foreign. Nothing here asks you to use less of the board; it only explains where things live.

## The big picture in one table

| You know (Arduino / ESP32) | Here (PSOC Edge E84) | Notes |
|---|---|---|
| Arduino IDE / ESP-IDF | **ModusToolbox** (installed) + VS Code | ModusToolbox is closest to **ESP-IDF**: make-based, C, vendor drivers, examples. |
| `idf.py create-project` / "File > Examples" | `e84 new <example> <name>` (Project Creator) | About 60 official examples for this kit. `e84 examples` lists them. |
| Board package / `sdkconfig` board choice | **BSP** (`bsps/TARGET_APP_KIT_PSE84_AI`) | Pin names, clocks and peripherals for this board. |
| `idf.py menuconfig` | **Device Configurator** (`design.modus`) | Graphical pin, clock and peripheral setup. It generates C code (`cycfg_*.c`). |
| Library Manager / `idf_component.yml` | **Library Manager** / `deps/*.mtb` files | One line per library (URL + version), then `make getlibs`. |
| Sketch (`.ino`) | **Application** made of **3 projects** | See "Why three projects?" below. |
| `setup()` then `loop()` | `main()`: init code, then `for (;;) { ... }` | Same idea; you write the loop yourself. |
| Upload button / `idf.py flash` | `e84 build <app> --program` (= `make program`) | Goes through the on-board **KitProg3** debugger. No boot button needed, and it never "fails to connect". |
| Serial Monitor | `e84 monitor -k COM9` (use the port from `e84 kits`; 115200 by default) | `printf()` goes to the KitProg3 COM port, like `Serial.print`. |
| `Serial.print("x=%d")` | `printf("x=%d\r\n", x);` | Already wired up by `retarget-io`. Floats need `-u _printf_float` (e84-shell has it). |
| `pinMode` / `digitalWrite` / `digitalRead` | `Cy_GPIO_Write(port, pin, v)` / `Cy_GPIO_Read(...)` | The pin mode is usually set in Device Configurator, so no `pinMode` call is needed. |
| `delay(ms)` / `millis()` | `Cy_SysLib_Delay(ms)` / your own SysTick counter (see e84-shell) | With FreeRTOS: `vTaskDelay`. |
| `Wire` (I2C) | `mtb_hal_i2c_*` (HAL) or `Cy_SCB_I2C_*` (low-level PDL) | The sensors share one I2C bus on P8.0/P8.1. |
| `SPI` | `Cy_SCB_SPI_*` / `mtb_hal_spi_*` | The radar is on SPI (SCB3). |
| `analogRead` | SAR ADC in the Autonomous Analog block (HAL ADC / PDL) | Start from the ADC example (`e84 examples adc`). |
| `analogWrite` (PWM) | TCPWM (`Cy_TCPWM_*`, HAL PWM) | |
| `attachInterrupt` | GPIO interrupt + `Cy_SysInt_Init` + `NVIC_EnableIRQ` | |
| ESP32 Wi-Fi / BLE built into the chip | Separate **CYW55513** Wi-Fi 6 + BT 5.4 chip over SDIO/UART | Use the `wifi-core-freertos-lwip-mqtt` and `btstack` middleware and the Wi-Fi/BLE examples. |
| ESP32 dual core (two equal cores) | **Cortex-M33 (200 MHz) + Cortex-M55 (400 MHz) + Ethos-U55 NPU** | Unequal cores: M33 for control and I/O, M55 + NPU for audio, vision and AI. |
| FreeRTOS (always on in ESP-IDF) | FreeRTOS is optional, add it as a library | Many examples use it, some are bare-metal. |
| 3.3 V GPIO | **1.8 V GPIO** (except P16/P17, which are 3.3 V) | **Most important difference.** Use level shifters for 3.3/5 V parts. |
| Partition table | Memory map (RRAM 0x22..., QSPI flash 0x60...) | Set by the BSP; you rarely touch it. |
| Bootloader (ROM + 2nd stage) | Secure Enclave → Extended Boot → your app | Locked down and secure. You can't brick it from normal flashing. |
| TensorFlow Lite Micro on ESP32-S3 | **DEEPCRAFT Studio** + Model Converter → NPU | The Ethos-U55 NPU runs supported layers much faster than the CPU can. |

## Why three projects?
The chip uses Arm **TrustZone**, which splits the chip into a protected "secure" side and a normal side:
- `proj_cm33_s`: the secure side. It sets up memory protection and then hands over. **You almost never edit this.**
- `proj_cm33_ns`: your main program on the M33. **This is your "sketch".**
- `proj_cm55`: the big core. In simple apps it just sleeps; put DSP, camera and ML code here when you need speed.

One `make program` builds and flashes all three. Think of it as an ESP32 project whose second core and bootloader come pre-wired.

## Blink, side by side

Arduino:
```cpp
void setup() { pinMode(LED_BUILTIN, OUTPUT); }
void loop()  { digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN)); delay(500); }
```

PSOC Edge (`proj_cm33_ns/main.c`; the hello-world example already contains this):
```c
#include "cybsp.h"
int main(void) {
    cybsp_init();                       /* = board setup: clocks, pins from Device Configurator */
    __enable_irq();
    for (;;) {                          /* = loop() */
        Cy_GPIO_Inv(CYBSP_USER_LED_PORT, CYBSP_USER_LED_PIN);
        Cy_SysLib_Delay(500);
    }
}
```
`CYBSP_USER_LED_PORT/PIN` are board names (LED1 is P10.7), like `LED_BUILTIN`. Other names include `CYBSP_USER_BTN_*` and `CYBSP_LED_RGB_RED_*`. They're all in `bsps/.../cycfg_pins.h`.

## Ways to program this board (as of December 2026)

| Option | Feels like | Works today | Gives up |
|---|---|---|---|
| **ModusToolbox C in VS Code** (Infineon's official way; extension installed; `e84 code <app>`) | ESP-IDF | Everything: both cores, NPU, camera, Wi-Fi, BLE, radar | More setup than Arduino |
| **e84-shell + `e84` / Python / dashboard** (ours) | Firmata / a serial command shell | All on-board sensors, LEDs, logging | Logic runs on the PC, not the board |
| **Infineon MicroPython fork v1.0.0** | MicroPython on ESP32 | **Tested here 2026-12-11:** Pin, I2C (all 4 sensors), Wi-Fi scan. Also has SPI, PWM, ADC, Timer, PDM mic, `deepcraft_model`. Flash with `e84 micropython` | Speed, camera, NPU |
| Mainline MicroPython 1.29/1.30 | MicroPython | Pin, UART, RTC only (I2C/SPI PRs pending) | Most peripherals for now |
| **Arduino IDE: Infineon ArduinoCore-zephyr 0.1.0** (9 Dec 2026) | Arduino | digital I/O, Serial, I2C | analogRead/Write, SPI, Wi-Fi, BLE, mics, M55, NPU |
| Zephyr RTOS (`west build -b kit_pse84_ai/...`) | ESP-IDF with an RTOS | GPIO, I2C, UART, PDM, I2S, ADC, PWM, USB, BLE, Wi-Fi (M55) | Vendor ML flow |
| DEEPCRAFT Studio streaming firmware | no-code | Streams every sensor to the PC for ML | Your own app logic |

Recommended path: **ModusToolbox in VS Code** (Infineon's official way) for real projects, with a real debugger (F5). Use **Infineon MicroPython** (`e84 micropython`) for quick ESP32-style scripts on the board, and **e84 tools** to explore sensors and log data from the PC. The Arduino core is worth watching, but it's too limited today.

Arduino IDE setup, for trying it out: Boards Manager URL `https://github.com/Infineon/ArduinoCore-zephyr/releases/latest/download/package_infineon_pse84_index.json`, then select the board "Infineon KIT-PSE84-AI". Flashing an Arduino sketch replaces e84-shell; get it back with `e84 flash-shell`.

## Your everyday loop (ModusToolbox)
1. `e84 new mtb-example-psoc-edge-hello-world my-app`: copy an example (like File > Examples > Save As).
2. `e84 code my-app`: opens it in VS Code with the Infineon extension. Edit `proj_cm33_ns/main.c`.
3. Build with `Ctrl+Shift+B`, then Run Task → *Program* (like Upload), or `e84 build my-app --program`. Press **F5** to debug with breakpoints.
4. `e84 monitor`: watch the `printf` output (like Serial Monitor).
5. Need a library? Run `library-manager` from ModusToolbox, or add a `deps/<lib>.mtb` file, then `make getlibs`.
6. Need a pin, clock or peripheral? Open Device Configurator: run `make config` inside the app folder.

## Things that will surprise you
- **1.8 V I/O.** A 3.3 V Arduino sensor can damage pins. Use level shifters, or the 3.3 V ports P16/P17.
- **No "boot" button dance.** KitProg3 flashes and resets the board for you.
- **Pins are set up graphically.** Device Configurator writes the init code, and `cybsp_init()` runs it.
- **Two printf targets.** Each core can print; in the examples both go to the same COM port.
- **Builds take longer** (about 1 minute at first) because three projects compile. Rebuilds are incremental.
- **Security.** Some areas are off-limits to the non-secure app, so you'll see "secure/non-secure" in names. Ignore it until you need it.

## Where to read more
- [00-START-HERE.md](00-START-HERE.md): daily use and fixes
- [02-LEARNING-PATH.md](02-LEARNING-PATH.md): exercises from blink to multi-core AI
- Infineon AN235935 *Getting started with PSOC Edge E8 & ModusToolbox* and AN241775 *Getting started with HAL on PSOC Edge*
- ModusToolbox AI Assistant (VS Code extension, preview): answers "how do I..." with the board's own docs
