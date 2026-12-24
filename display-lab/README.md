# Display Lab — 2.8" 240×320 SPI TFT on Infineon `KIT_PSE84_AI`

Hands-on Research 2, real bench benchmarks, and reusable drivers for integrating a generic 2.8" 240×320 SPI TFT (`V1.1`) into *any* future `KIT_PSE84_AI` project (handheld music instrument, off-grid survival box, visual art, sensor HUD, etc.).

---

## 1. Verified Hardware Identity & Wiring

### Display Controller (probed over `SDO/MISO`!)
- **Module:** Generic 2.8" `240×RGB×320` SPI TFT `V1.1`
- **Actual Silicon:** **`ST7789P3`** — `RDDID (0x04)` = **`0x81 0x81 0xB3`** *(NOT ILI9341! Loading an ILI9341 driver gives a white screen.)*
- **Important timing detail:** MIPI DBI multi-byte reads (`0x04`, `0x09`) require **1 dummy clock cycle** after sending the command byte.
- **Confirmed pixel format R/W:** `0x3A=0x55` reads back `0x05` (RGB565); `0x3A=0x66` reads back `0x06` (RGB666).
- **Verified panel calibration (bench-tuned on live hardware):**
  - Polarity: **`INVOFF (0x20)`** — *this panel is normal-polarity (`INVON` inverts dark/light & cyan/red!).*
  - Color order: **`RGB` (`BGR = 0`, `MADCTL = 0x60` for `320×240` landscape).**
  - Analog registers: **preserve factory OTP defaults** for `VRHS`/`GAMMA` — override only the bench-tuned golden trio:
    - **`GCTRL (0xB7) = 0x35`**
    - **`VCOMS (0xBB) = 0x16`** *(swept live; `0x14–0x18` eliminated color spreading completely, whereas `0x2B` made lines worse!)*
    - **`FRCTRL2 (0xC6) = 0x1F`** *(cleanest horizontal lines across `0x01..0x1F`)*
  - `INVCTR (0xB4)` showed no visual effect on this panel.
  - SPI speed: `25 MHz` (`SCB10`) is electrically solid (dropping to `8.33 MHz` caused zero visual change).
  - Note: Subtle horizontal grid lines on flat mid-tones are a physical characteristic of generic low-cost 2.8" TN LCD glass; high-contrast dark themes + `VCOMS = 0x16` keep them minimal.

### Current Wiring (`J14` — the **3.3 V** `VDDIO6` header!)
> **Voltage rule:** Only `J14` (`P16.x`, `P17.x`) and `J7` (`P17.0/P17.1`) are **3.3 V**. Headers `J5` (`P9.0–P9.3`) and `J17` (`P13/P15`) are **1.8 V** — never wire a 3.3 V TFT directly there without level shifting.

| TFT Pin | `KIT_PSE84_AI` Signal | `J14` Pin | Hardware Peripheral |
|---|---|---|---|
| `VCC` | `VDD_3V3` | Pin 19 | 3.3 V power *(check TFT `J1` jumper)* |
| `GND` | `GND` | Pin 20 | Common ground |
| `LED` (BLK) | `VDD_3V3` | Pin 19 | Constant-on backlight *(move to `P16_5`/`P16_7` for `TCPWM0` PWM dimming)* |
| `SCK` | **`P16_0`** | Pin 6 | `SCB10_SPI_CLK` (HSIOM 18) |
| `SDI (MOSI)` | **`P16_1`** | Pin 5 | `SCB10_SPI_MOSI` (HSIOM 18) |
| `SDO (MISO)` | **`P16_2`** | Pin 8 | `SCB10_SPI_MISO` (HSIOM 18) — *enables ID read & future touch/SD* |
| `CS` | **`P16_3`** | Pin 7 | GPIO output, active LOW *(touch-bus friendly)* |
| `DC (RS)` | **`P16_4`** | Pin 10 | GPIO output (`LOW`=cmd, `HIGH`=data) |
| `RESET (RST)` | **`P16_6`** | Pin 12 | GPIO output, active LOW |

**Zero onboard conflicts:** `SCB0` = 1.8 V I2C, `SCB2` = Debug UART, `SCB3` = Radar SPI, `SCB4` = BT UART, `SCB5` = 3.3 V I2C (`P17.0/P17.1`). Both **`SCB10`** and **`SCB11`** (`P17.2/P17.3/P17.5/P17.7`) are completely free and non-secure (`CYCFG_PPC_SECURED_* = 0`).

---

## 2. Real Measured Benchmarks

Measured on full `320×240` RGB565 frames (`153,600` bytes/frame):

| Stack / Medium | Clock | 4-Frame Time | Full-Screen FPS | Wire Speed | Free Heap / Notes |
|---|---:|---:|---:|---:|---|
| **MicroPython `1.29.0-preview`** | `10–50 MHz` | `1,105 ms` | **`3.62 FPS`** | `0.56 MB/s` | **~45 KB free heap** (17.7 KB max contiguous!). Clamped SPI speed & **`512 B` chunk timeout bug**! |
| **ModusToolbox C (`SCB10` FIFO)** | `8.33 MHz` | `590 ms` | **`6.78 FPS`** | `1.04 MB/s` | **99.9%** of wire limit |
| **ModusToolbox C (`SCB10` FIFO)** | `12.50 MHz` | `393 ms` | **`10.18 FPS`** | `1.56 MB/s` | **99.9%** of wire limit |
| **ModusToolbox C (`SCB10` FIFO)** | **`25.00 MHz`** | **`197 ms`** | **`20.30 FPS`** | **`3.12 MB/s`** | **99.8%** of wire limit! Zero overhead for LE→BE byte-swap. **101 KB** free CM33 heap + **4.7 MB** SoCMEM + **16 MB** HyperRAM. |
| **ModusToolbox C Animated Full-FB** | `25.00 MHz` | ~53 ms/frame | **`18.8 FPS`** | — | Every single pixel rendered & streamed in software on CM33 @ 200 MHz |
| **LVGL v9.5.0 (`e84-lvgl-lab`)** | **`25.00 MHz`** | partial dirty-rect | **`28–49 FPS`** | — | Measured live (`49 FPS / 6% CPU` on SYSTEM, `48 FPS / 20% CPU` on SENSORS, `35 FPS / 52% CPU` on SYNTH!). **`382 KB`** total flash (all 3 cores + 5 fonts + dark theme), **`151 KB`** `.bss` (`96 KB` LVGL heap + `50 KB` partial double buffers). **Gotcha:** raise CM33 stack to **`16 KB`** (`APP_MSP_STACK_SIZE=0x4000`; default `4 KB` faults inside LVGL!). |

*(With partial dirty-rect updates — e.g. LVGL widgets, spectrum bars, or text labels — effective animation speed hits **30–60 FPS** on `SCB10 @ 25 MHz`.)*

---

## 3. All Mainstream Ways to Use This Display (Flexible Comparison)

| Approach | Where It Lives | Best For | Pros | Watch-Outs |
|---|---|---|---|---|
| **1. MicroPython (`machine.SPI` + `framebuf`)** | `display-lab/micropython/` (`tft.py`, `demos.py`) | Quick 5-minute hardware sanity checks & tiny REPL scripts | No compile step | Preview port on E84 has **~45 KB free heap** (cannot fit a 150 KB framebuffer or LVGL), **512 B SPI write limit**, and ~3.62 FPS clamp. |
| **2. Raw C + Full RGB565 Framebuffer (`tft_spi.c` + `gfx2d.c`)** | `workspace/e84-tft-lab/` | Creative visuals, synth spectrums, oscilloscopes, pixel art, 2D/3D demos, custom games, retro terminals | Tiny, zero dependencies, **20.3 FPS full-screen**, direct pixel control, easy to blend with audio DSP | You build your own widgets/layout if you need menus or buttons. |
| **3. LVGL v9.5.0 (Bare-Metal OR FreeRTOS)** | `workspace/e84-lvgl-lab/` + `display-lab/vendor/lvgl/` | Polished dashboards, multi-tab menus, rotary arcs/knobs, sliders, live charts, dark/light themes, touch UIs | Industry-standard, **official Infineon support** (`mtb-example-psoc-edge-lvgl-dual-display`), built-in `st7789`/`ili9341` drivers, partial double-buffering (`50 KB`), seamless FreeRTOS & touch hooks | Larger compile (first build ~60s with Ninja; incremental ~2s). |
| **4. Hardware Vertical Scroll (`0x33`/`0x37`)** | Supported in both `tft.py` & `tft_spi.c` | Live scrolling spectrograms, radar/seismic waterfalls, off-grid log consoles | **Zero-copy**, writes only 1 row/step for silky smooth scrolling | Only works in portrait axis (`320 px` axis). |
| **5. CM55 (400 MHz + Helium + SoCMEM) + VG-Lite GPU** | Port `tft_spi.c` to `proj_cm55` | Heavy all-in-one projects (audio synth + radar + ML + sleek UI simultaneously) | Keeps CM33 free for sensors/radios/housekeeping; **VG-Lite 2.5D GPU** renders anti-aliased vectors into SoCMEM, then `SCB10` DMA streams to the TFT | Needs IPC/shared-memory mailbox between CM33 & CM55 if CM33 owns sensors. |
| **6. Hardware `GFXSS DBI-C` SPI** *(optional rewire)* | `cy_graphics.h` (`GFX_DISP_TYPE_DBI_C`) | Pure write-only Display Controller offload from `DCNano 8000` | Zero CPU pixel push | **Requires swapping 3 jumpers** (`P16_0=CS, P16_1=CLK, P16_2=MOSI, P16_3=DC`) and loses **`MISO` (no ID read or shared touch)**. Usually unnecessary vs `SCB10` + DMA. |
| **7. Zephyr / Arduino-Zephyr** | External | Sharing Arduino libraries later | Familiar API | Still immature on `KIT_PSE84_AI` (SPI/Wi-Fi/USB incomplete). |

---

## 4. Adding Touch Later (`XPT2046` — Zero Rewiring!)

When you decide to connect the 5 touch pins (`T_CLK, T_CS, T_DIN, T_DO, T_IRQ`):

- **Option A (recommended — zero clock switching):** Put touch on **`SCB11`** (`J14` pins `P17_2=CLK, P17_3=MOSI, P17_5=MISO, P17_7=CS`) + 1 spare pin for `T_IRQ`. Display stays pinned at **25 MHz** permanently!
- **Option B (fewest pins — share `SCB10`):** Wire `T_CLK → P16_0`, `T_DIN → P16_1`, `T_DO → P16_2`, `T_CS → P16_5` (`J14` pin 9), `T_IRQ → P16_7` (`J14` pin 11). Switch `SCB10` down to **2 MHz** during touch reads via `tft_set_spi_hz(2000000)` and back to **25 MHz** for display flushes.
- **LVGL v9 hook:** Register one pointer device (`lv_indev_create()` → `LV_INDEV_TYPE_POINTER` → `lv_indev_set_read_cb()`). Every button, arc, slider, tab, and chart instantly becomes interactive!

---

## 5. What's Built & How to Switch Between Them

The two `workspace/` apps are generated from `firmware-apps/`. Create them first with `firmware-apps/provision.py` (see [HANDOFF](../HANDOFF.md)). `KIT_SERIAL` is the serial printed by `e84.py kits`.

| Lab | Path | Flash Command (from `infineon-psoc-edge-e84-ai-kit/`) | Controls |
|---|---|---|---|
| **Raw C Showcase** (`diag`, `synth`, `3D cube`, `plasma`, `console`, `sensor HUD`) | `workspace/e84-tft-lab/` | `.\.venv\Scripts\python.exe tools\e84.py flash e84-tft-lab -k KIT_SERIAL` | `SW1` cycles scenes; UART `0..5`, `b`=bench, `r`=rotate, `i`=invert, `g`=BGR, `a`=auto |
| **LVGL v9.5.0 UI** (`SYNTH` arcs/slider/switch, `SENSORS` live chart, `SYSTEM` perf monitor) | `workspace/e84-lvgl-lab/` | `.\.venv\Scripts\python.exe tools\e84.py flash e84-lvgl-lab -k KIT_SERIAL` | `SW1` switches tabs; UART `0..2`, `a`=auto |
| **MicroPython scripts** | `display-lab/micropython/` | `.\.venv\Scripts\python.exe tools\e84.py micropython -k COM9` | REPL (`tft.py`, `demos.py`) |

---

## 6. Recommended Starting Point for Your Real Project

- **Handheld music instrument:** Run **audio synthesis + DSP + UI on `CM55` under FreeRTOS** (400 MHz + Helium + 5 MB SoCMEM), keep **CM33** for sensors/radios/buttons. Use **LVGL v9** for preset/settings screens and **raw `gfx2d` / direct dirty-rect layer** for ultra-snappy oscilloscope/spectrum/beat visuals!
- **Off-grid survival / sensor box:** **CM33 NS** with **LVGL v9** (compact status cards, charts, battery/environment screens) or **raw `gfx2d` + hardware vertical scroll** for ultra-low-power live logs & radar waterfall. Put `LED` backlight on `P16_5` (`TCPWM0` PWM) and use `tft_sleep(true)` to save power!
- **Creative visual art / interactive installation:** **Raw full-framebuffer (`tft_spi.c` + `gfx2d.c`)** at 18–20+ FPS full-screen — zero widget overhead, instant color math!
