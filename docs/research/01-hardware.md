# 01: KIT_PSE84_AI (PSOC Edge E84 AI Kit) hardware reference

Background research from December 2026. For current state see [HANDOFF](../../HANDOFF.md). This research includes examples for multiple kit revisions. Match the camera and board target to the hardware on your desk.

Researched 2026-12-08. Sources are official Infineon documents unless marked otherwise. Page references use the PDF page number.

## Sources

| Short name | Document | Rev / date |
|---|---|---|
| **UG** | [KIT_PSE84_AI Kit guide](https://www.infineon.com/assets/row/public/documents/30/44/infineon-kit-pse84-ai-user-guide-usermanual-en.pdf) (002-41506), 71 pp. Also online at [documentation.infineon.com](https://documentation.infineon.com/psocedge/docs/cci1762693051052) | Rev *B, 2026-04-14 (latest) |
| **QSG** | [Quick Start Guide](https://www.infineon.com/assets/row/public/documents/30/44/infineon-kit-pse84-ai-qsg-usermanual-en.pdf) (002-41846), 4 pp. | Rev *A, 04/2026 |
| **RN** | [Kit release notes](https://www.infineon.com/assets/row/public/documents/30/44/infineon-kit-pse84-ai-release-notes-usermanual-en.pdf) (002-41507) | Rev **, 2025-08-12 (**older than UG/QSG**) |
| **PB** | [Product brief](https://www.infineon.com/assets/row/public/documents/30/45/infineon-psoc-edge-e84-ai-kit-product-brief.pdf) | V3.0, 09/2026 |
| **DS** | [PSOC Edge E8x2/E8x3/E8x5/E8x6 Consumer datasheet](https://www.infineon.com/assets/row/public/documents/30/49/infineon-psoc-edge-e8x-consumer-datasheet-datasheet-en.pdf) (002-37630) | Rev *M, 2026-10-16 |
| **BSP** | [github.com/Infineon/TARGET_KIT_PSE84_AI](https://github.com/Infineon/TARGET_KIT_PSE84_AI): README, RELEASE.md, props.json, bsp.mk, config/design.modus | BSP v1.5.0 |
| **Web** | [Kit page](https://www.infineon.com/evaluation-board/kit-pse84-ai) (parametrics and ordering) | fetched 2026-12-08 |
| **CE-vision** | [mtb-example-psoc-edge-ml-deepcraft-deploy-vision](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-deploy-vision) (CE242145) | v2.6.0 |
| **CE-faceid** | [mtb-example-psoc-edge-ml-face-id](https://github.com/Infineon/mtb-example-psoc-edge-ml-face-id) + `docs/web_streaming.md` | v1.2.0+ |
| **AN235935** | [Getting started with PSOC Edge E8 MCU on ModusToolbox](https://www.infineon.com/assets/row/public/documents/30/42/infineon-an235935-getting-started-with-psoc-edge-e8-modustoolbox-applicationnotes-en.pdf) | (cited through search summary) |

> **Schematics, BOM and layout files** are on the kit webpage behind a "Register product" (myInfineon login) gate. I did not download them. The UG (pp. 21–65) reproduces most schematic fragments.

---

## 1. At a glance

| Item | Value |
|---|---|
| Kit name / BSP | `KIT_PSE84_AI`. The ModusToolbox build target is `APP_KIT_PSE84_AI` |
| Orderable part (OPN) | `KITPSE84AITOBO1`. Web list price was **US$72.57** on 2026-12-08 (may change) |
| MCU | **PSE846GPS2DBZC4A** (U1). PSOC Edge E84, BGA-220, **EPC2** security tier (UG p.7, BSP bsp.mk) |
| Board size / form | Small board with two USB-C ports on one short edge and the R-Pi DSI FPC connector on the other (QSG p.3–4 photos). Dimensions are not stated |
| Board revision | The 0.3 MP USB camera ships from **kit Rev *A**. Earlier boards (Rev **) shipped with an OV7675 DVP camera (UG p.6) |
| Power | 5 V from USB-C J1 or J2 (each 5 V/3 A max), or 3–5 V from J3 (battery/external, **not populated**) |
| Tools | ModusToolbox ≥3.5 (RN); BSP v1.5.0 validated on MTB 3.7.0. KitProg3 FW ≥2.80. DEEPCRAFT Studio ≥5.3 (RN) |

---

## 2. MCU: PSOC Edge E84 (PSE846GPS2DBZC4A)

### 2.1 Compute

| Block | Detail | Source |
|---|---|---|
| Primary application CPU | Arm **Cortex-M55** at **400 MHz** (HP mode). Helium (MVE) vector extension, FPU, DSP. 32 KB I-cache + 32 KB D-cache. **256 KB I-TCM + 256 KB D-TCM** (0-wait) | DS p.1, p.33 |
| NPU (high-performance) | Arm **Ethos-U55, 128 MACs/cycle**, clocked with the M55 (400 MHz). 128 × 400 MHz = 51.2 GMAC/s; the DS quotes this as "102.4 billion operations per second" (1 MAC = 2 ops). Supports 8-bit weights and weight compression. It runs a command stream from on-chip memory and raises an interrupt when done. Models go through the Vela optimizer from an int8 `.tflite` file | DS p.1, p.53 |
| Secondary / low-power CPU | Arm **Cortex-M33** at **200 MHz**. TrustZone, FPU, DSP, MPU, 16 KB I-cache | DS p.33 |
| NNLite (low-power NPU) | Infineon-proprietary accelerator attached to the M33, clocked with the M33. It has a 4-way integer SIMD MAC unit (up to 4 MAC/cycle) and accelerates one NN layer at a time. Supports dense, conv2D, depthwise conv2D, pooling, GRU, LSTM, and int8/16/32 data. Intended for always-on, low-complexity models such as wake-word and HAR | DS p.53–54 |
| Secure enclave | Separate **lock-step** secure-enclave CPU and crypto in the always-on domain: ROM boot, RoT, DICE, SCA/fault protection | DS p.26–27 |
| Graphics | 2.5D GPU, display controller, MIPI-DSI (2-lane, up to 1.5 Gbps/lane on this kit), MIPI-DBI | UG p.13, p.40 |
| Audio | 2× TDM/I2S, 1× PDM/PCM (up to 6 mics), acoustic activity detection (AAD) | UG p.13 |

**Max CPU clock by system power mode** (DS Table 3, p.33):

| System mode | Core voltage | M55 / U55 | M33 / NNLite |
|---|---|---|---|
| HP (High Performance) | 0.9 V | 400 MHz | 200 MHz |
| LP (Low Power) | 0.8 V | 140 MHz | 80 MHz |
| ULP (Ultra-Low Power) | 0.7 V | 50 MHz | 50 MHz |

Other system modes are Deep Sleep (wake in under 20 µs; also Deep Sleep-RAM and Deep Sleep-Off variants), and Hibernate (wake equals cold boot; only RTC, WDT and LPCOMP stay alive) (DS p.23–24). The BSP defaults are system active mode **HP** and system idle mode **Deep Sleep**, with VDDA and VDDD at 1800 mV (BSP README).

### 2.2 Power domains

| Domain | Contents |
|---|---|
| **High-performance domain** | Cortex-M55, Ethos-U55, 4-ch HPDMA (AXI), SoCMEM (5 MB), GPU/DSI, SMIF ×2, SDHC ×2, USB HS, TDM/I2S, PDM |
| **Low-power domain ("virtual always-on")** | Cortex-M33, NNLite, 1 MB SRAM, 512 KB RRAM, 2× 16-ch DMA, crypto, 11× SCB, I3C, TCPWM, CAN FD, Ethernet |
| **Deep Sleep / "true" always-on** | Autonomous Analog (SAR ADC 12–20 bit at 5 Msps, 2× 12-bit DAC, 4× opamp, LPCOMP), 1× Deep Sleep SCB, AAD, RTC, WDT, secure enclave |

Source: UG Figure 3 (p.13) and DS p.33. The system can enter Deep Sleep with the HP domain powered off while the M33 sleeps (DS p.24).

### 2.3 Memory (on-chip)

| Memory | Size | Notes |
|---|---|---|
| RRAM (non-volatile) | **512 KB** | 35 ns read, ~1 µs/bit write, 100k cycles, 20-year retention. 5120 B reserved for OTP and security assets. Part of it holds boot firmware (write-protected) (DS p.34–35, BSP README) |
| SRAM (M33 / low-power) | **1 MB** | Retention selectable in 64 KB steps |
| SoCMEM (system SRAM, HP domain) | **5120 KB** | 10 × 512 KB partitions with individual retention. Shared by M55 and M33 |
| M55 TCM | 256 KB ITCM + 256 KB DTCM | Fastest memory for M55 code and data |
| Boot ROM | 64 KB | Secure-enclave ROM boot |

The DS headline "up to 6.5 MB SRAM" = 5 MB SoCMEM + 1 MB SRAM + 0.5 MB TCM.

**Memory aliases** (BSP README). Each region has up to four addresses. For example, the external flash (SMIF0) appears at:
- 0x08000000: non-secure, CBUS (read-only, fast; used for XIP code)
- 0x60000000: non-secure, SBUS (read/write)
- 0x18000000: secure, CBUS
- 0x70000000: secure, SBUS

### 2.4 Security

- **EPC2** on this part (DS ordering table: `PSE846GPS2DBZC4 | BGA-220 | 5120 KB | U55 Y | GPU Y | EPC2 | 147 I/O`). EPC2 means SESIP/PSA Level 2. **EPC4** parts (the "GPS4" in the EVAL kit's PSE846GPS4DBZC4A) add secure-enclave runtime services (PSA crypto, attestation and secure storage through the SE). This kit **does not have EPC4 runtime services**.
- Hardware crypto: AES, 3DES, ChaCha20, ECC (up to P-521), RSA up to 4096, SHA2/SHA3, TRNG (DS p.34).
- TrustZone on the M33 plus Infineon MPC/PPC. TF-M runs in the M33 secure world, and mbedTLS uses the hardware acceleration.

### 2.5 Boot chain (important gotcha)

Boot sequence (DS p.27, AN235935, AN239191):

```
Secure Enclave ROM boot (RoT)
  -> Extended Boot (Infineon, in RRAM)
     -> CM33 SECURE app (proj_cm33_s: sets protection/TrustZone)
        -> CM33 NON-SECURE app (proj_cm33_ns: clocks, pins, peripherals)
           -> Cy_SysEnableCM55(MXCM55, CM55_APP_BOOT_ADDR, CM55_BOOT_WAIT_TIME_USEC)
              -> CM55 app (proj_cm55)
```

- **The M33 always runs first.** The M55 runs only after the CM33 non-secure project calls `Cy_SysEnableCM55()`. Every ModusToolbox PSOC Edge application therefore has **three projects** (`proj_cm33_s`, `proj_cm33_ns`, `proj_cm55`), even if your code only lives on the M55.
- By default, code examples run from **external QSPI flash**. Code is placed in `m33s_nvm`, `m33_nvm` and `m55_nvm` regions in flash and copied to RAM/TCM regions at boot (BSP README).
- Boot-select pin **P17.6** (UG p.55, Table 21): R188 populated (default) pulls it to 1, which the UG maps to **external QSPI flash**. Populating R187 instead pulls it to 0, which the UG maps to **internal RRAM**. There is no switch; changing it is a resistor rework.
  - ⚠️ The DS (p.55) describes P17.6 more generically. When the extended-boot policy enables `oem_alt_boot`, Low selects `OEM_APP_ADDRESS` and High selects `OEM_ALT_APP_ADDRESS`, and either address can be flash or RRAM. The UG's flash/RRAM mapping therefore depends on the factory-provisioned policy. Treat the UG mapping as correct for the as-shipped kit.
- Alternate serial interface (DFU provisioning through extended boot) is configured with P20.1/P20.2. The resistors R76/R77/R79/R80 are **DNI by default**, so this mode is disabled. With rework it supports UART, I2C or SPI on P9.0–P9.3 (header J5, also DNI) (UG p.55–56, p.60; DS p.56). UART settings are 115200 8N1; I2C is slave address 0x35 at 400 kHz. In this mode the device does **not** boot the application.

---

## 3. External memory on the kit

| Ref | Part | Size | Interface | MCU pins | Notes |
|---|---|---|---|---|---|
| U4 | Infineon **S25HS512TFABHI013** (SEMPER NOR) | **512 Mbit = 64 MB** | Quad-SPI on SMIF0 | D0–D3 = P1.0–P1.3, CS = P2.0, CLK = dedicated SMIF0_CLK | XIP and encryption supported. Default boot and code location. 1.8 V (UG p.35) |
| U3 | Infineon **S70KS1283GABHI020** HYPERRAM | **128 Mbit = 16 MB** | Octal xSPI / HyperBus on SMIF1 | D0–D7 = P4.0–P4.7, CS = P0.1, RWDS, CLK_P/N, MEMORY_RST = P0.0 | Self-refresh PSRAM, DDR 8-bit (UG p.16, p.36) |

> ⚠️ **Conflicting source:** the product brief (PB p.1) lists "S25FS128SAGBHM203 16MB Flash", and its block diagram (PB p.2) shows "S28HS01GT…". Those appear to be copied from the KIT_PSE84_EVAL SOM. The **UG, QSG and kit web parametrics ("64MB Flash, 16MB PSRAM") agree on 512 Mbit S25HS512T**, so trust that.

No SD-card slot is fitted. The MCU has 2× SDHC; one is used for the Wi-Fi SDIO link.

---

## 4. Onboard components (complete list, QSG p.3 numbering)

`*` means footprint only, not populated. `**` means the part is on the bottom side.

| # | Ref | Component | Part number | Interface / notes |
|---|---|---|---|---|
| 1 | J2 | PSOC E84 **USB-C device/host** connector | – | MCU USB HS. DRP, can power the board. Camera plugs in here |
| 2 | SW1 | User button | – | P7.0, active-low |
| 3 | D11, D14 | USB-C host/device mode LEDs | – | D11 = host (DFP). See note in §6 |
| 4 | J1 | **KitProg3 USB-C** (program/debug/UART/power) | – | Plug in here first |
| 5 | LED4 | KitProg3 status LED (amber) | – | See §6 |
| 6 | U18 | 6-axis IMU (accel + gyro) | Bosch **BMI270** | I2C 0x68 |
| 7 | LED1/2/3 | User LEDs: green, blue, RGB | – | Active-high |
| 8 | U22 | Humidity + temperature | Sensirion **SHT40-AD1B-R2** | I2C 0x44 |
| 9 | U5 | 60 GHz radar | Infineon XENSIV **BGT60TR13C** (BGT60TR13CE6327XUMA1) | SPI + IRQ + reset |
| 10 | U6 | Barometric pressure + temp | Infineon XENSIV **DPS368** (DPS368XTSA1) | I2C 0x77 |
| 11 | SW2 | Reset button | – | Drives XRES |
| 12 | U20 | 3-axis magnetometer | Bosch **BMM350** | **I3C**, address 0x15 |
| 13 | U1 | MCU | **PSE846GPS2DBZC4A** | – |
| 14 | J5* | Expansion / alternate serial header (1×6, 2.54 mm) | – | SERIAL_INT0..3 = P9.0..P9.3, VDD_1V8, GND |
| 15 | U25 | Wi-Fi/BT module | Murata Type 2FY **LBEE5HY2FY** (Infineon **CYW55513**) | SDIO 3.0 + HCI UART |
| 16 | ANT1 | Wi-Fi/BT chip antenna | – | Onboard |
| 17 | J10 | **Raspberry Pi-compatible MIPI-DSI** connector (15-pin FPC) | – | 2-lane DSI + I2C |
| 18 | J4* | 10-pin SWD/JTAG (1.27 mm) | Samtec FTSH-105-01-L-DV-K-P-TR | For MiniProg4 |
| 19 | U3 | 128 Mbit octal HYPERRAM | S70KS1283GABHI020 | SMIF1 |
| 20 | J14* | 3.3 V digital I/O header (2×10, 2.54 mm) | – | **Depopulated from Rev *A**. Was used for the DVP camera |
| 21 | J3* | Battery / external power input | Würth 620102131822 (2-pin, 2 mm) | 3–5 V. Also needs D15 TVS fitted |
| 22 | LED5 | Power LED (amber) | – | – |
| 23 | U7, U8 ** | Digital PDM MEMS microphones ×2 | Infineon XENSIV **IM73D122V01** (IM73D122V01XTMA1) | PDM. Spacing ~27 mm |
| 24 | J8* | Speaker connector (2-pin, 1.25 mm) | Molex 532610271 | Up to 2.5 W mono |
| 25 | U28 ** | Audio DAC + Class-D amplifier | **TI TLV320DAC3100** (named in the UG/PB block diagram) | I2S + I2C 0x18 |
| 26 | U4 ** | 512 Mbit QSPI NOR | S25HS512TFABHI013 | SMIF0 |
| 27 | U9, U10 ** | Analog MEMS microphones ×2 | Infineon XENSIV **IM73A135V01XTSA1** | MCU CTB opamps / SAR ADC. Spacing ~32 mm |
| 28 | J16* | Display power + capacitive-touch I2C (4-pin, 2.54 mm) | Samtec TSM-102-01-L-DH-A-P-TR | 5 V + I2C, for 7" displays |
| 29 | J7* | I2C **Qwiic** connector (4-pin, 1 mm) | Würth 620102131822 (as listed in UG Table 29) | 3.3 V I2C on P17.0/P17.1 |
| 30 | J17* | Analog I/O connector (2×10, 0.4 mm) | Hirose DF40C-20DP-0.4V(51) | P13.x / P15.x, 1.8 V |
| 31 | U2 | KitProg3 MCU | **PSOC 5LP CY8C5868LTI-LP039** | SWD, USB-UART, USB-I2C bridge |
| 32 | SW3 ** | KitProg3 mode button | – | Switches Bulk/HID mode |

Other parts from the UG text:
- Crystals and oscillators: 24 MHz external clock oscillator Y3 on P7.4 (EXT_CLK, recommended for USB). ECO crystal Y1 at 17.2032 MHz on P19.0/P19.1. WCO crystal Y2 at 32.768 kHz on P18.0/P18.1. A 32.768 kHz LPO oscillator Y4 for the 2FY module. An 80 MHz oscillator U24 for the radar (UG p.33, p.46, p.52).
- USB-C DRP controller U21, USB ESD protection U30, ideal-diode OR-ing U23/U26/U27, and five regulators (§7).

**Not on this kit:** no SD-card slot, no headphone jack (the DAC has a headphone driver, but only test points TP24/TP25 for analog **input** are mentioned), no Ethernet PHY, no CAN transceiver, no CAPSENSE, no Arduino or mikroBUS headers, no onboard display, and no battery charger. J3 is only an OR-ed power input; the UG mentions no charging IC. Treat it as "no charging" (uncertain, but none is listed).

### 4.1 Sensors and buses

| Sensor | Bus | Address | MCU pins | Interrupts | Notes |
|---|---|---|---|---|---|
| BMI270 IMU | I2C (1.8 V) | **0x68** (0x69 with R86 removed and R85 fitted) | SCL P8.0, SDA P8.1 | INT1 = **P7.7**, INT2 = **P6.6** | UG p.46 |
| BMM350 magnetometer | **I3C** (1.8 V) | **0x15** | SCL P3.0, SDA P3.1 | MAG_INT = **P6.4** | Can be reworked to I2C (R220/R223) (UG p.47) |
| DPS368 pressure | I2C (1.8 V) | **0x77** (0x76 with R84 fitted) | P8.0 / P8.1 | PSEN_INT = **P11.3** | UG p.41–42 |
| SHT40 humidity/temp | I2C (1.8 V) | **0x44** | P8.0 / P8.1 | – | UG p.48 |
| TLV320DAC3100 audio | I2C (1.8 V) + I2S | **0x18** | I2C P8.0/P8.1. I2S MCK P21.3, SCK P21.2, SD P21.1, FSYNC P12.3 | – | UG p.57 |
| BGT60TR13C radar | SPI (1.8 V) | – | CS P21.7, CLK P21.6, MOSI P21.5, MISO P21.4 | IRQ = **P20.3**, RESET (RXRES_L) = **P20.7** | 1 Tx, 3 Rx (L-shaped array), antennas in package. Clocked by the 80 MHz oscillator (UG p.44–46) |
| PDM mics (U7, U8) | PDM | – | CLK **P8.5**, DATA **P8.6** | – | One shared data line. **U8 = left** (SELECT tied to GND, data on the falling edge). **U7 = right** (SELECT tied to 1.8 V, data on the rising edge) (UG p.42) |
| Analog mics (U9 right, U10 left) | Analog to CTB opamps | – | AMIC1: INP P14.0, INN P14.1, OUT P14.2, REF P14.6. AMIC2: INP P14.4, INN P14.5, OUT P14.3, REF P14.7 | – | UG p.43 |

**The main 1.8 V I2C bus (P8.0/P8.1) is shared** by the IMU, pressure sensor, humidity sensor, audio DAC **and the KitProg3 USB-I2C bridge** (UG p.28). A separate 3.3 V I2C bus on P17.0/P17.1 goes to J7 (Qwiic), J14 and the DSI connector's I2C for touch. In the BSP, `CYBSP_I2C_CONTROLLER` = SCB0 (1.8 V bus) and `CYBSP_I2C_CAM_CONTROLLER` / `CYBSP_I2C_DISPLAY_CONTROLLER` = SCB5 (3.3 V bus).

### 4.2 Wi-Fi / Bluetooth

| Item | Value |
|---|---|
| Module | Murata Type 2FY **LBEE5HY2FY**, built on Infineon AIROC **CYW55513** |
| Wi-Fi | 802.11a/b/g/n/ac/ax, **1×1 SISO, 20 MHz**, up to MCS11 = 143 Mbps. Murata and Infineon list it as **tri-band 2.4/5/6 GHz (Wi-Fi 6/6E)**; the kit web parametrics say "Wi-Fi 6/6E". The UG title says "Wi-Fi 6" |
| Bluetooth | **5.4** BR/EDR/LE. 3 Mbps BR/EDR, 2 Mbps LE |
| Host interfaces | WLAN over SDIO 3.0 (SDHC0). BT over 4-wire HCI UART (SCB4) |
| Supplies | VBAT 3.3 V, VDDIO 1.8 V |
| Pins | SDIO CLK P12.0, CMD P21.0, D0 P12.1, D1 P12.2, D2 P12.4, D3 P12.5. WL_REG_ON P11.4, WL_HOST_WAKE P11.6. BT_REG_ON P11.0. BT UART (MCU side): RX P10.0, TX P10.1, CTS P10.2, RTS P10.3. BT_HOST_WAKE P10.4, BT_DEV_WAKE P10.6. P11.2 = "WL BT DEV WAKE" |
| BSP | `CYBSP_WIFI_CAPABLE` is **off by default**; define it to let the BSP initialize the SDIO interface. Components: `WIFI_INTERFACE_SDIO`, `MURATA-2FY`, `HCI-UART`. BT firmware library: `bt-fw-mur-cyw55513` |

UG Table 20 names the UART pins from the module's side (BT_UART_TXD = P10.0), while the BSP names them from the MCU side (`CYBSP_BT_UART_RX` = P10.0). Both describe the same wiring.

---

## 5. Camera support: USB camera (current) vs DVP OV7675 (older kits)

### 5.1 The USB camera (kit Rev *A and later; this is the user's camera)

| Item | Finding | Source |
|---|---|---|
| What ships | "0.3 MP USB camera module with USB-C cable" | UG p.6, QSG p.1. PB says "USB2.0 Camera module" |
| Identity (best evidence) | **HBVCAM OV7675 0.3 MP mini USB camera module**. It is a bare ~25 × 8 mm PCB with an OmniVision **OV7675** sensor and a built-in UVC bridge. USB **VID 0x058F / PID 0x5608** (Alcor Micro VID). Infineon's code examples list it first as a tested camera and define `HBV_CAM_0P3_VID/PID` for it. The UG Figure 32 photo shows a tiny stick-shaped module with a cable, which matches the HBVCAM part | CE-vision `usb_camera_task.h`, UG p.40. *Infineon does not print the vendor name in the UG; the HBVCAM identification is a strong inference* |
| Vendor specs (HBVCAM page) | 640×480 max at 30 fps. **YUY2 (uncompressed) output; MJPEG not listed**. USB 2.0, UVC. 50° FOV, fixed focus. 5 V ±5% | [hbvcamera.com](https://www.hbvcamera.com/0-3mp-pixel-usb-cameras/hbvcam-ov7675-0.3mp-mini-laptop-camera-module.html) (third-party) |
| Which port | **J2**, the PSOC E84 USB-C (MCU USB HS). **Not J1**, which is KitProg3 | UG p.39 |
| How it works | J2 is a **USB-C DRP** port with DRP controller U21. When the camera is attached, the controller switches J2 to **DFP (host)**, sources 5 V to the camera from the 5 V boost (U29), and the MCU runs as a **USB host**. **LED D11 lights** in host mode. Host VBUS current is limited to **500 mA** | UG p.23, p.37–39 |
| Firmware stack | **emUSB-Host** (SEGGER, Infineon-licensed) with its **UVC video class driver** ("Video Device Driver, only for PSE84"), on the **CM55** under FreeRTOS. CE-vision: `proj_cm55/deps/emusb-host.mtb` (latest-v2.X) and `usb_camera_task.c`. The USB DMA cannot reach every SRAM region, so USB buffers must be in DMA-accessible SRAM/SoCMEM. USB host does not run in Deep Sleep | CE-vision, emusb-host docs |
| Format and resolution used | The examples request `USBH_VIDEO_VS_FORMAT_UNCOMPRESSED` (**YUYV 4:2:2, 2 bytes/pixel**). Frame interval 333332 (100 ns units), which is **30 fps** for the 0.3 MP camera. CE-faceid runs the camera at **320×240 (UVC)** | CE-vision `usb_camera_task.h`, CE-faceid web_streaming.md |
| Real-world throughput | Face-ID: inference about 30 FPS, but the **whole application about 10 FPS** "due to memory constraints". Web streaming (JPEG over UART): 8–9 fps | CE-faceid |
| Other tested USB cams | Logitech C920 (046D:08E5), C920e (046D:08B6), HBVCAM OS02F10 2 MP (05A3:2B01). **Any other camera requires adding its VID/PID** in `usb_camera_task.c/.h`. Unsupported cameras show a "camera not supported" image | CE-vision |
| Adapter note | The code-example READMEs say that "a Type-A to Type-C converter is required to connect the USB camera". That applies to generic USB-A webcams. **The kit's own camera comes with a USB-C cable and plugs straight into J2** | CE-faceid, UG p.39 |
| Known stability tweak | CE-vision v2.2.0 "Enabled 24 MHz EXT_CLK to reduce USB camera transaction errors". **Use the 24 MHz external clock (P7.4, Y3) as the USB reference**, as the UG also recommends for USB (UG p.34) | CE-vision changelog |
| Code examples that use it | `mtb-example-psoc-edge-ml-deepcraft-deploy-vision` (rock/paper/scissors object detection; Makefile `CAMERA_TYPE = CAM_USB` by default) and `mtb-example-psoc-edge-ml-face-id`. The display used is a Waveshare 4.3" DSI. CE-faceid also streams to a PC browser over WebSerial on the AI kit | – |

### 5.2 DVP OV7675 camera (kit Rev ** only)

- Rev ** kits shipped an **OV7675 DVP camera module** (Arducam-style breakout) that plugged into **J14** (3.3 V 2×10 header) (RN p.3, UG p.53–54).
- **RN known issue:** the Pin 1 marking on the camera module does not match J14's Pin 1 silkscreen. Follow the UG/QSG orientation figure (UG Figure 53) (RN p.4).
- A level translator converts PCLK on J14 pin 13 (P11.1, input-only, `P11_1_IN_3V3`) (UG p.53–54).
- From **Rev *A, J14 is depopulated**, so the DVP option needs a header soldered on. The BSP still defines all DVP aliases (below), and CE-vision supports it with `CAMERA_TYPE = CAM_DVP`, which is allowed only for `APP_KIT_PSE84_AI`. Driver library: `camera-dvp-ov7675`.
- DVP pin map from the BSP design.modus: D0–D7 = P16.0–P16.7, VSYNC P17.2, HREF P17.3, XCLK P17.4 (TCPWM PWM), RESET P17.5, PWDN P17.7, PCLK P11.1, SCCB/I2C = 3.3 V I2C P17.0/P17.1. DMA aliases: `CYBSP_DMA_DVP_CAM_CONTROLLER`, `CYBSP_AXIDMAC_DVP_CAM_CONTROLLER`.

---

## 6. LEDs, buttons, USB ports

### LEDs

| LED | Color | Driven by | Pin | Active | BSP alias |
|---|---|---|---|---|---|
| LED1 | Green | MCU | **P10.7** | High | `CYBSP_USER_LED1` / `CYBSP_USER_LED` |
| LED2 | Blue | MCU | **P10.5** | High | `CYBSP_USER_LED2` |
| LED3 R | RGB red | MCU | **P20.6** | High | `CYBSP_LED_RGB_RED` / `CYBSP_USER_LED3` |
| LED3 G | RGB green | MCU | **P20.4** | High | `CYBSP_LED_RGB_GREEN` / `CYBSP_USER_LED5` |
| LED3 B | RGB blue | MCU | **P20.5** | High | `CYBSP_LED_RGB_BLUE` / `CYBSP_USER_LED4` |
| LED5 | Amber | Power present (J1, J2 or J3) | – | – | – |
| LED4 (QSG) / D12 (UG §3.2.2.4) | Amber | KitProg3 status | PSOC 5LP P1.4 | On = CMSIS-DAP Bulk (default). Ramping at 1 Hz = HID | – |
| D11 | – | J2 role | – | On = **host/DFP** (camera attached) | – |
| D14 (QSG) | – | J2 role | – | On = device/UFP. The UG text says "D12" here, which looks like a typo since D12 is the KitProg3 LED | – |

All user LEDs are behind FETs (PB/UG block diagram) and are active-high: `CYBSP_LED_STATE_ON = 1`. The BSP's LED5/LED4/LED3 numbering for the RGB channels does **not** match the silkscreen LED numbers.

### Buttons

| Button | Function | Pin | Notes |
|---|---|---|---|
| SW1 | User button | **P7.0** | Pulled to GND through 1 kΩ when pressed. **Configure an internal pull-up** (`CYBSP_BTN_PRESSED = 0`). Can wake the MCU from low-power modes. Aliases `CYBSP_USER_BTN`, `CYBSP_SW1` |
| SW2 | Reset | XRES | 4.7 kΩ pull-up |
| SW3 (bottom) | KitProg3 mode | PSOC 5LP P1.2 | Toggles CMSIS-DAP Bulk/HID |

### USB-C ports

| Port | Connected to | Roles | Power |
|---|---|---|---|
| **J1** | KitProg3 (PSOC 5LP) | Device only: CMSIS-DAP (Bulk default, HID), USB-UART (debug console), USB-I2C bridge | Sink 5 V (CC pulled down with 5.1 kΩ R3/R4), up to 3 A |
| **J2** | PSOC E84 USB HS PHY (480 Mbps) | **DRP**: device (UFP) to a PC, or **host** (DFP) for the camera and other USB devices | Sink 5 V/3 A as a device. Sources 5 V at **500 mA max** as a host |

J2 control pins: USB_ID P7.1, USB_DIR (plug orientation) P7.3, USB_OUT1/OUT2 (DFP current advertisement) P7.5/P7.6, USB_CF (over-current fault) P8.3 (UG Table 10). BSP aliases are `CYBSP_PSE84_USB_*`, and the USB block is `CYBSP_USB_DEVICE_0` (usbhs[0]).

---

## 7. Power

Inputs (UG p.21–24): KP_VBUS (J1), PE84_VBUS (J2) and VBAT_IN (J3) are combined into **VCC_IN** through ideal-diode OR-ing (U23/U26/U27).

| Regulator | Output | Feeds |
|---|---|---|
| U29 5 V **boost** (from VCC_IN) | VDD_5V | USB host VBUS on J2, DAC speaker supply, J16, and the downstream regulators |
| U13 3.3 V buck | VDD_3V3 / VCC_3V3 | 2FY VBAT, MCU 3.3 V I/O (VDDIO6, VDDUSB, VBAT), audio DAC AVDD/HPVDD, DSI display |
| U34 1.8 V buck | VDD_1V8 | MCU core supply and most I/O banks |
| U35 3.3 V LDO | – | Radar |
| U33 1.8 V LDO (from 3.3 V) | VCC_1V8 | MCU analog (VDDA, VDDIO7, VDDIO8), radar |
| MCU internal buck | VCCD 0.7/0.8/0.9 V | Core logic (ULP/LP/HP) |

**I/O voltage per port** (UG Table 7). This is the most common trap for wiring external parts: **almost everything is 1.8 V**.

| Ports | Level |
|---|---|
| P0–P15, P18–P21 | **1.8 V** |
| P16, P17 (VDDIO6) | **3.3 V** on this kit (the bank supports 1.8 or 3.3 V) |

Do **not** power the board through J4 pin 1 (VTARG reference only) (UG p.35).

---

## 8. Expansion headers and pinouts (QSG p.4)

### J14: 3.3 V digital header, 2×10, 2.54 mm (DNI from Rev *A)

| Left | Right |
|---|---|
| P17_7 | P17_5 |
| P16_0 | P16_1 |
| P16_2 | P16_3 |
| P16_4 | P16_5 |
| P16_6 | P16_7 |
| P17_4 | P11_1_IN_3V3 (input only) |
| P17_3 | P17_2 |
| I2C_SDA_3V3 (P17.1) | I2C_SCL_3V3 (P17.0) |
| GND | VDD_3V3 |

Note that P17.6 (boot select) is **not** on J14.

### J5: 1×6, 2.54 mm (DNI)

| Pin | Signal (my reading of UG Fig. 57) |
|---|---|
| 1 | VDD_1V8 |
| 2 | SERIAL_INT3 (P9.3) |
| 3 | SERIAL_INT2 (P9.2) |
| 4 | SERIAL_INT1 (P9.1) |
| 5 | SERIAL_INT0 (P9.0) |
| 6 | GND |

The QSG drawing lists the header from the other end (GND, INT0, INT1, INT2, INT3, VDD_1V8), which is the same pin order reversed. Two things support this reading. CE-faceid uses J5.1 = VDD_1V8, J5.2 = UART RX, J5.3 = UART TX and J5.6 = GND for a second log UART through a MiniProg4. The DS (p.56) assigns SCB1 UART RX = P9.3 and TX = P9.2. ⚠️ I inferred this from schematic net drawings, so check it with a meter before wiring. By default these are GPIO (1.8 V). The UG schematic also shows 100 kΩ pull-ups and I3C test points TP71/TP72 nearby.

### J17: analog I/O, 2×10, 0.4 mm board-to-board (DNI), 1.8 V

| Left | Right |
|---|---|
| VDD_5V | VCC_3V3 |
| VCC_1V8 | GND |
| A_IO_P15_0 … A_IO_P15_7 | A_IO_P13_7 … A_IO_P13_0 |

### J7: Qwiic I2C (DNI)

Pin 1 = GND, 2 = 3.3 V, 3 = SDA (P17.1), 4 = SCL (P17.0) (UG Table 30).

### J10: MIPI-DSI (R-Pi 15-pin FPC)

2 data lanes + clock, 3.3 V, plus I2C (SDA/SCL, 3.3 V) for touch. Supported displays (UG Table 11), all Waveshare: 2.8" 480×640, 4" 800×480, 4.3" 800×480 (the default in most code examples), and 5" 800×480 on J10 only. 7" 800×480 and 7" 1024×600 IPS need J10 + J16 (J16 supplies 5 V and touch I2C). Other R-Pi-pinout displays may work. **No display is included in the kit.**

### Free GPIO summary (for a learner)

Without rework, the only easily reachable spare I/O are the J5 pads (P9.0–P9.3, 1.8 V; you must solder a header) and test points. J14 (8× P16, P17.2–P17.5/P17.7, 3.3 V I2C) and J17 (16 analog-capable P13/P15 pins) each need a connector soldered on.

---

## 9. Full MCU pin map (UG Table 2 + BSP aliases)

| Pin | Function | BSP alias |
|---|---|---|
| P0.0 | Memory reset | `CYBSP_MEMORY_RESET` |
| P0.1 | PSRAM CS | `CYBSP_OSPI_RAM_CS` |
| P1.0–P1.3 | QSPI flash D0–D3 | `CYBSP_QSPI_D0..3` |
| P2.0 | QSPI CS | `CYBSP_QSPI_CS` |
| P3.0 / P3.1 | I3C SCL / SDA (BMM350) | `CYBSP_I3C_SCL/SDA` |
| P4.0–P4.7 | PSRAM D0–D7 | `CYBSP_OSPI_RAM_D0..7` |
| P6.0 | TDO / SWO | `CYBSP_SWJ_TDO` |
| P6.1 | TDI | `CYBSP_SWJ_TDI` |
| P6.2 | SWDIO / TMS | `CYBSP_SWJ_SWDIO` |
| P6.3 | SWCLK / TCK | `CYBSP_SWDCK` |
| P6.4 | Magnetometer INT | `CYBSP_MAG_INT` |
| P6.5 | Debug UART RX (from KitProg3 TX) | `CYBSP_DEBUG_UART_RX` (SCB2) |
| P6.7 | Debug UART TX (to KitProg3 RX) | `CYBSP_DEBUG_UART_TX` |
| P6.6 | IMU INT2 | `CYBSP_IMU_INT2` |
| P7.0 | User button SW1 | `CYBSP_USER_BTN` |
| P7.1 / P7.3 / P7.5 / P7.6 | USB ID / DIR / OUT1 / OUT2 | `CYBSP_PSE84_USB_*` |
| P7.4 | 24 MHz external clock in | `CYBSP_EXT_CLK` |
| P7.7 | IMU INT1 | `CYBSP_IMU_INT1` |
| P8.0 / P8.1 | I2C SCL / SDA 1.8 V (sensors, DAC, KitProg3 bridge) | `CYBSP_I2C_SCL/SDA` (SCB0) |
| P8.3 | USB over-current fault | `CYBSP_PSE84_USB_CF` |
| P8.5 / P8.6 | PDM CLK / DATA | `CYBSP_PDM_CLK/DATA` |
| P9.0–P9.3 | SERIAL_INT0–3 (J5) | `CYBSP_SERIAL_INT_0..3` |
| P10.0–P10.3 | BT UART | `CYBSP_BT_UART_*` (SCB4) |
| P10.4 / P10.6 | BT host wake / device wake | `CYBSP_BT_HOST_WAKE` / `CYBSP_BT_DEVICE_WAKE` |
| P10.5 / P10.7 | LED2 / LED1 | `CYBSP_USER_LED2/1` |
| P11.0 | BT_REG_ON | `CYBSP_BT_POWER` |
| P11.1 | DVP PCLK (J14 pin 13, input only) | `CYBSP_DVP_CAM_PCLK` |
| P11.2 | WL/BT dev wake | `CYBSP_BT_DEV_WAKE` |
| P11.3 | Pressure sensor INT | `CYBSP_PSEN_INT` |
| P11.4 / P11.6 | WL_REG_ON / WL_HOST_WAKE | `CYBSP_WIFI_WL_REG_ON` / `CYBSP_WIFI_HOST_WAKE` |
| P12.0–P12.2, P12.4–P12.5, P21.0 | Wi-Fi SDIO | `CYBSP_WIFI_SDIO_*` (SDHC0) |
| P12.3, P21.1–P21.3 | I2S TX FSYNC / SD / SCK / MCK | `CYBSP_I2S_TX_*` (TDM0) |
| P13.0–P13.7, P15.0–P15.7 | Analog I/O (J17) | – |
| P14.0–P14.7 | Analog mic CTB | `CYBSP_AMIC_*` |
| P16.0–P16.7, P17.2–P17.5, P17.7 | J14 / DVP camera | `CYBSP_DVP_CAM_*` |
| P17.0 / P17.1 | I2C 3.3 V (J7, J14, DSI touch, DVP SCCB) | `CYBSP_I2C_SCL_3V3/SDA_3V3` (SCB5) |
| P17.6 | BOOT select | `CYBSP_BOOT` |
| P18.0 / P18.1 | WCO | – |
| P19.0 / P19.1 | ECO | – |
| P20.1 / P20.2 | Alternate serial interface config | `CYBSP_ALT_SER_INT_CONFIG_*` |
| P20.3 | Radar IRQ | `CYBSP_RADAR_INT` |
| P20.4 / P20.5 / P20.6 | RGB green / blue / red | `CYBSP_LED_RGB_*` |
| P20.7 | Radar reset | `CYBSP_RADAR_RESET` |
| P21.4–P21.7 | Radar SPI MISO / MOSI / CLK / CS | `CYBSP_RSPI_*` / `CYBSP_SPI_*` (SCB3) |

⚠️ The UG Table 2 and the BSP swap the ALT_SER_INT_CONFIG numbering: UG has P20.1 = CONFIG_1, while the BSP has P20.1 = `CONFIG_2`.

**BSP clocks** (README): CLK_HF0 200 MHz (M33), CLK_HF1 400 MHz (M55), CLK_HF2 300 MHz, CLK_HF4 400 MHz, CLK_HF7 49 MHz (audio), CLK_HF12 24 MHz, and others.

---

## 10. Kit contents and variants

| Kit | Contents | Key differences |
|---|---|---|
| **KIT_PSE84_AI, Rev *A and later** (current) | AI board + **0.3 MP USB camera module with USB-C cable** (UG p.6, QSG p.1). The PB also lists a quick start guide. **No PC USB cable, display or speaker is listed** | J14 depopulated |
| KIT_PSE84_AI, Rev ** (2025) | AI board + **OV7675 DVP camera module** (RN p.3) | J14 populated for DVP |
| KIT_PSE84_EVAL (EPC2/EPC4) | E8 baseboard + **MOD_PSE84_SOMS2** SOM (PSE846GPS**4**DBZC4A on the EPC4 variant), Type-C cable, 4.3" (or 7") DSI touch display, 0.3 MP USB camera with **USB Type-A** cable. SOM memory: 128 Mb QSPI + **1 Gb Octal NOR** + 128 Mb HYPERRAM | Much bigger. USB host is a **Type-A J27** (firmware must drive USB_HOST_EN P17.5). Has CAPSENSE, Arduino and mikroBUS headers, M.2, BOOT **switch** SW6, speaker, thermistor. No radar, pressure or humidity sensors |
| KIT_PSE84_HMI | Ships with an ST7701S 4" display + HBVCAM OV7675 0.3 MP USB camera (CE-faceid) | HMI-focused |

The AI kit is the "low-cost kit with multiple sensors" (PB p.2). Unlike the EVAL kit, it has the radar, DPS368, SHT40 and analog mics on board.

---

## 11. Out-of-box (OOB) demo (QSG p.2, UG p.17)

1. Plug USB-C into **J1** (KitProg3). The amber power LED (**LED5**) turns on, and the green **LED1 blinks** to show the OOB demo is running.
2. Open a serial terminal on the **KitProg3 USB-UART COM port at 115200 8N1, no flow control**. Press **SW2** (reset). A boot banner and a **menu of demo applications** appear; type a number to select one.
3. Press **B** or **b** (or SW2) to return to the menu.
4. **Without a PC:** press **SW1** to start the **Voice Assistant** directly. The blue **LED2** turns on.
5. Demo applications (UG p.17):
   - **Voice Assistant**: PDM mic, wake word "**Okay Infineon**" followed by LED on/off and brightness commands (CE: `mtb-example-psoc-edge-voice-assistant-deploy`).
   - **Gesture Detection**: radar push and swipe left/right/up/down.
   - The QSG says the applications listed "may vary". A "Web-based OOB webpage" is also mentioned (URL not given in the QSG).
6. ⚠️ **The OOB firmware source and hex are not published.** According to an Infineon community answer, they are shared only through a support case ([community thread](https://community.infineon.com/t5/ModusToolbox/Where-can-I-find-the-OOB-out-of-the-box-Demo-firmware-for-the-KIT-PSE84-AI/td-p/1163286)). **Once you flash your own application, the OOB demo is gone** unless you request the hex. The individual demos exist as separate code examples on GitHub.

---

## 12. Programming and debugging

- Onboard **KitProg3** (PSOC 5LP) provides SWD at 1.8 V on P6.2/P6.3 plus XRES, a USB-UART on P6.5/P6.7, and a USB-I2C bridge on P8.0/P8.1 (UG Table 4, p.28). It measures target voltage with its ADC.
- Default mode is **CMSIS-DAP Bulk** (faster); HID is optional (UG p.18). The UG notes that "KitProg3 also supports CMSIS-DAP Bulk mode with two UARTs".
- Use the ModusToolbox launch configs "**<App> Program Application**" and "**<App> Debug MultiCore (KitProg3_MiniProg4)**" (UG p.19–20).
- External probe: populate J4 (Samtec FTSH-105) and use a MiniProg4 (pin map in UG Table 25, p.59). J4 supports SWD, JTAG and SWO.
- The flash loader is `PSE84_SMIF.FLM` v5.0.3 in BSP `config/FlashLoaders`.

---

## 13. BSP, tool versions, known issues

| Item | Value |
|---|---|
| BSP name | **KIT_PSE84_AI** (`TARGET_KIT_PSE84_AI`). Current version **v1.5.0** (adds LLVM/ATfE 22.1.0 support) |
| Device support library | `mtb-dsl-pse8xxgp` release-v1.6.0. Template `mtb-template-pse8xxgp` v1.5.0 |
| ModusToolbox | RN: ≥3.5. BSP RELEASE.md: **minimum 3.6.0**, validated on **3.7.0**. ⚠️ BSP `props.json` says `"min_tools": "3.7.0"`. CE-vision needs **MTB ≥3.8** (tested on 3.9) plus the **ModusToolbox Machine Learning Pack**. **Recommendation: use the latest MTB (3.8 or later)** |
| Toolchains (BSP 1.5.0) | GCC 14.2.1, IAR 9.50.1, Arm Compiler 6.22, ATfE 22.1.0 |
| KitProg3 FW | ≥ **2.80** (RN) |
| DEEPCRAFT Studio | ≥ **5.3** (RN) |
| Default build | `CORE?=CM33`, `VCORE_ATTRS?=NON_SECURE`; linker scripts `pse84_s_cm33`, `pse84_ns_cm33` and `pse84_ns_cm55` |
| BSP capabilities | adc, audio, bt, can, comp, cyw55513, dac, dma, epc2, gfx, i2c, i2s, i3c, led, low_power, memory_qspi, multi_core, **npu**, opamp, pdm, qspi, rtc, sdhc, sdio, smart_io, spi, std_crypto, switch, tdm, uart, **usb_device, usb_host**, wifi |

**Known issues and gotchas:**
1. **(RN)** DVP camera Pin 1 marking mismatch with J14 on Rev ** boards.
2. **(Doc conflicts)** The PB lists the wrong flash part (16 MB S25FS128S); the real part is 64 MB S25HS512T. The UG names the KitProg3 status LED LED4, D12 and D2 in different places. The UG names the J2 device-mode LED "D12" while the QSG says D14. The UG and BSP swap the P20.1/P20.2 ALT_SER config naming.
3. **(CE-vision)** Code examples do not build if you rename the BSP (custom BSP name) unless you edit the Makefile.
4. **(CE-faceid)** While web streaming is active, the KitProg3 UART carries the video stream, so firmware logs need a second UART (MiniProg4 on J5).
5. **(USB camera)** Unknown cameras need their VID/PID added. Use the 24 MHz EXT_CLK. USB buffers must be in DMA-reachable memory. The 500 mA VBUS limit on J2 rules out power-hungry webcams or hubs.
6. **(Silicon errata, DS p.158–159, B0 silicon)** Autonomous-analog wake-up-timer glitch (fixed in B1). LPCOMP interrupt glitch after Deep Sleep-Off/RAM wake. A SAR ADC FIFO overflow can require an Autonomous Analog reset.
7. **(Arduino/Zephyr, third-party)** Zephyr supports `kit_pse84_ai` (an RRAM support PR exists). The ArduinoCore-zephyr variant had a 16 KB LLEXT heap limit, raised to 32 KB in an open PR (#55).
8. **I/O is 1.8 V almost everywhere.** Only P16/P17 (J14, J7) are 3.3 V.
9. **M33 boots first.** The M55 app runs only after the CM33 NS project enables it. Edit all three projects consistently, and memory regions through the Memory Configurator.

---

## 14. Arm Ethos-U55 background (for this chip's configuration)

- Arm offers the Ethos-U55 in 32/64/128/256 MAC/cycle configurations. **PSOC Edge E84 uses the 128-MAC configuration**, which is the `ethos-u55-128` accelerator config when compiling models with Arm's **Vela** compiler (general Arm knowledge, consistent with DS p.53).
- Operators: int8 weights (DS) and int8/int16 activations. Typical CNN/RNN ops such as conv, depthwise conv, fully connected, pooling and elementwise are supported. Unsupported ops fall back to the Cortex-M55 through TFLite Micro and CMSIS-NN (Helium-optimized).
- In ModusToolbox, the ML Configurator and DEEPCRAFT Model Converter (both listed in the BSP `DEVICE_TOOL_IDS`) run Vela and generate the C model, using the `ml-tflite-micro` and `ml-middleware` libraries.
- The DS claims M55 + U55 is about 50× faster and about 25× more energy-efficient than a Cortex-M7 at the same clock for inference, and up to "480×" ML uplift versus Cortex-M systems (marketing figure).
