# 04 - Wider context: PSOC Edge E84 and KIT_PSE84_AI beyond Infineon's own pages

Background research from December 2026. For current state see [HANDOFF](../../HANDOFF.md). This research includes examples for multiple kit revisions. Match the camera and board target to the hardware on your desk.

Researched 2026-12-08. Prices and stock change quickly, so check them again before buying. "Unverified" means only one secondary source backs the claim.

---

## 1. Independent reviews and coverage

The kit gets little independent press. EE Times, Electronics Weekly, embedded.com, Elektor and Hackaday have not reviewed the kit itself; they only reprinted the 2024 family launch. Most hands-on content is distributor video or element14 RoadTests.

| Source | Type | Takeaways |
|---|---|---|
| [CNX Software - E81/E83/E84 launch (Apr 2024, updated at availability)](https://www.cnx-software.com/2024/04/19/infineon-psoc-edge-e81-e83-e84-cortex-m55-m33-mcu-machine-learning-iot-consumer-industrial-applications/) | News | Family split: E81 = M55+Helium+NNLite, E83 adds Ethos-U55, E84 adds the 2.5D GPU for HMI. ModusToolbox plus Imagimob (now DEEPCRAFT) "Ready Models". |
| [CNX Software - Edgi-Talk (Dec 2025)](https://www.cnx-software.com/2025/12/05/edgi-talk-machine-learning-platform-features-infineon-psoc-edge-e84-soc/), [LinuxGizmos](https://linuxgizmos.com/psoc-edge-e84-based-handheld-runs-rt-thread-for-local-machine-learning/), [Hackster news](https://www.hackster.io/news/rt-thread-targets-energy-efficient-edge-ai-ml-with-the-compact-all-in-one-edgi-talk-board-db7097bc98ef) | Third-party E84 board | RT-Thread handheld: E84, 128 MB PSRAM, 4.3" DSI touch, Wi-Fi 6/BLE, XiaoZhi LLM agent. $139 on [Crowd Supply](https://www.crowdsupply.com/rt-thread/edgi-talk), but the campaign was **suspended Jan 2026 at 3 % funded**. This suggests weak maker demand for E84 boards at that price. |
| [element14 RoadTest - "From Teardown to Doomsday Cyberdeck" (giemme2009, Jun 2026)](https://community.element14.com/products/roadtest/rv/roadtest_reviews/1918/psoc-edge-e84-ai-kit-from-teardown-to-doomsday-cyberdeck) | Hands-on review | Teardown confirms PSE846GPS2DBZC4A plus a PSoC 5LP running KitProg3. Factory demos and DEEPCRAFT install were OK. Only friction mentioned: a myInfineon account is required. Built a solar, offline, PC-free "cyberdeck" node and called the E84 a good fit. About 4.6/5 aggregate. |
| [element14 RoadTest - STEAM education angle (alfadar, Jun 2026)](https://community.element14.com/products/roadtest/) / [RoadTest page](https://community.element14.com/products/roadtest/rt/roadtests/701/apply_to_test_the_infineon_psoc_edge_e84_ai_evaluation_kit) | Review | Looks at the kit as a teaching platform for embedded AI. |
| [Hackster news - PSoC Edge launch](https://www.hackster.io/news/infineon-targets-on-device-artificial-intelligence-machine-learning-workloads-with-the-psoc-edge-b928fa6cedc9), [All About Circuits](https://www.allaboutcircuits.com/news/infineon-levels-up-machine-learning-performance-3-new-mcus/), [Embedded Computing Design](https://embeddedcomputing.com/technology/processing/compute-modules/infineon-technologies-introduced-new-psoc-edge-mcu-family-heightened-for-ml-applications), [Electronic Specifier](https://www.electronicspecifier.com/products/micros/infineon-announces-next-gen-psoc-edge-portfolio/) | Launch news | Repeat Infineon's "480x ML performance vs Cortex-M" claim. No testing. |
| YouTube: [DigiKey unboxing](https://www.youtube.com/watch?v=NDuJdH8PLMU), [Mouser Bench Talk hands-on](https://www.youtube.com/watch?v=nLxIMg6sSWE), [Future Electronics overview](https://www.youtube.com/watch?v=bn9kWvEKi28), [DEEPCRAFT gesture/audio/radar walkthrough](https://www.youtube.com/watch?v=5uy4C2Dn14o), [DevKit Weekly (HMI kit)](https://www.youtube.com/watch?v=4SJUogMDwtQ) | Video | All from distributors or vendors; no independent YouTube review found. |

**What reviewers and users praise:** many sensors for the price (60 GHz radar, mics, IMU, pressure, magnetometer, camera); Wi-Fi/BT on board; true offline AI; DEEPCRAFT capture, label, train, deploy flow; Zephyr, MicroPython and Arduino-Zephyr ports are appearing.
**What they complain about:** myInfineon login gates the downloads; heavy toolchain (ModusToolbox + DEEPCRAFT + Vela); the datasheet GOPS figure was confusing (see 2); board-level power is far above the chip spec (KitProg, see 7); camera apps are memory-bound (about 10 FPS overall).

---

## 2. Performance

### NPU configuration
- E84 = **Ethos-U55-128** (128 MAC/cycle) at up to 400 MHz. Early datasheets said **51.2 GOPS**. On the [Infineon community thread](https://community.infineon.com/t5/PSOC-Edge/PSOC-Edge-Ethos-U55-performance-NOF/td-p/1140707), Infineon agreed the Arm-style figure is **102.4 GOPS** (MAC = 2 ops) and said it would update the datasheet.
- CPU: Cortex-M55 @ 400 MHz (Helium) with 256 KB I-TCM + 256 KB D-TCM; Cortex-M33 @ 200 MHz + NNLite in the low-power domain; up to about 5 MB SoCMEM + 1 MB M33 SRAM; 512 KB RRAM.
- Infineon whitepaper ([Avnet copy](https://www.avnet.com/wcm/connect/80713f89-3e9d-41bc-ba10-91317a03d12e/infineon-psoc-edge-machine-learning.pdf?MOD=AJPERES&ContentCache=NONE&CACHE=NONE&CVID=pAG5Il-)) claims the M55 is roughly a Cortex-A7-class performer at about 1/10 the power.

### Measured inference numbers on E84 (third-party)
| Workload | Result | Source |
|---|---|---|
| YOLOv8n INT8, 320x320, chrysanthemum detection, on KIT_PSE84_AI | **233 ms/frame (4.29 FPS)** including NMS/post-processing; 0.97 W board average; 0.226 J/detection; 3.27 MiB RAM, 2.68 MiB flash. YOLOv5nu: **175 ms (5.7 FPS)**, 0.169 J | [Tran et al., J. Meas. Control Autom. 30(3) 2026](https://mca-journal.org/index.php/mca/article/download/448/222) (DOI 10.64032/mca.v30i3.448) |
| YOLOv5n INT8, 320x320 rice disease, on KIT_PSE84_AI | **about 60.7 ms (about 16 FPS)**, mAP > 90 %, 1.53 W board. About 10x faster than a Raspberry Pi 4 at 54 % less power | [Chu et al., J. Meas. Control Autom. 30(2) 2026](https://mca-journal.org/index.php/mca/article/download/410/205) (DOI 10.64032/mca.v30i2.410) |
| ECAPA-TDNN speaker verification (KIT_PSE84_EVAL) | 375.5 ms per 3 s window total; U55 part 111.7 ms; mel features on M55 38.6 ms | [rajan4705/SpeakerVerification_Edge](https://github.com/rajan4705/SpeakerVerification_Edge) |
| Face ID (Infineon CE, USB cam) | Model about 30 FPS, but the whole app runs at about 10 FPS because of memory | [mtb-example-psoc-edge-ml-face-id](https://github.com/Infineon/mtb-example-psoc-edge-ml-face-id) |

- **MLPerf Tiny:** no submission for PSOC Edge found. As a proxy, Alif reports KWS on Ethos-U55 at **3.35 ms**, with MFCC DSP taking 14.6-21.9 ms ([Alif](https://alifsemi.com/technology-insights/kws-mcu-npu-fast-low-power-inference/)). Arm/PyTorch ExecuTorch runs MLPerf Tiny models at ≤21.5 ms on a CPU-only M55 ([PyTorch blog](https://pytorch.org/blog/bringing-executorch-to-arm-cortex-m-cpus/)). Arm's WiseEye2 (U55) blog shows face mesh going from 3380 ms to 31 ms with the NPU ([Arm](https://developer.arm.com/community/arm-community-blogs/b/ai-blog/posts/ml-based-embedded-computer-vision)).
- For your own numbers, use the [mtb-example-psoc-edge-ml-profiler](https://github.com/infineon/mtb-example-psoc-edge-ml-profiler) CE. It reports CPU/NPU cycles; defaults are RESNET on M55+U55 and an MLP on M33+NNLite. Limitations: `tflm_less` is not supported on U55 and desktop validation is not available for U55.

### Power
- Datasheet (Consumer, battery-powered table) row SIDDSO "Deep Sleep-OFF": snippets show values around 3.9-20.7 µA typ (columns unclear, so verify in [datasheet §8.2.4](https://www.infineon.com/assets/row/public/documents/30/49/infineon-psoc-edge-e8x-consumer-datasheet-datasheet-en.pdf)). In the supply-powered configuration it is about 36 µA typ.
- [AN241681](https://documentation.infineon.com/psocedge/docs/udx1761932651136): E84 Deep Sleep about **920 µW** (VBAT 3.3 V + VDDD 1.8 V) in a Wi-Fi combo system. [WLAN low-power CE](https://github.com/Infineon/mtb-example-psoc-edge-wlan-lowpower): about 1.06 mW in Sleep.
- Always-on audio: an autonomous analog/PTComp acoustic activity detector (AAD) in Deep Sleep, plus Staged Voice Control (LPWWD on M33/NNLite, then HPWWD on M55/U55). No public µA figure for always-on audio was found.
- Board-level reality: active ML at about 1-1.5 W for the whole kit (papers above). In Deep Sleep, users measured about **20 mA** on the AI kit because KitProg3 and peripherals stay powered ([forum](https://community.infineon.com/t5/PSOC-6/Deep-Sleep-Mode-Current-Consumption-on-PSoC-Edge-E84-AI-Kit/td-p/1129265)). Use [mtb-example-psoc-edge-power-measurements](https://github.com/Infineon/mtb-example-psoc-edge-power-measurements) on the EVAL kit after the rework.

---

## 3. Comparison with similar edge-AI boards

| Board | AI compute | CPU | On-chip / board RAM | Connectivity | Approx. price | Tooling |
|---|---|---|---|---|---|---|
| **Infineon KIT_PSE84_AI** | Ethos-U55-128 @400 MHz = **102 GOPS** + NNLite + Helium | M55 400 MHz + M33 200 MHz | about 5-6 MB SRAM + 16 MB HyperRAM, 64 MB QSPI | **Wi-Fi + BT (CYW55513)**, USB-C host/device, MIPI-DSI | **$64-73** | ModusToolbox, DEEPCRAFT Studio, Vela, Zephyr, MicroPython (early), Arduino-Zephyr (PR) |
| Alif Ensemble E7 AppKit (AK-E7-AIML) | 2x U55: 256 MAC (204 GOPS) + 128 MAC (46 GOPS) = **250 GOPS** | 2x A32 + 2x M55 | 13.5 MB SRAM, 5.5 MB MRAM | none on chip (BLE on the B-series) | **$255** | Alif SDK, CMSIS, Zephyr, Vela, Edge Impulse |
| Alif Ensemble E3 kit | 2x U55 (256 + 128 MAC) | 2x M55 | up to about 4 MB SRAM | none | about $200+ (no public price found) | same as E7 |
| Seeed Grove Vision AI V2 | U55 (MAC count not public; about 64 is commonly cited, unverified) @400 MHz | 2x M55 (400/150 MHz) | 2.4 MB SRAM, 16 MB flash | none (pair it with a XIAO ESP32) | **$16** (about $29 with camera + XIAO) | SenseCraft no-code, SSCMA, Edge Impulse |
| ST STM32N6570-DK | Neural-ART @1 GHz = **600 GOPS** (about 3 TOPS/W) | M55 800 MHz | 4.2 MB SRAM + PSRAM | Ethernet, USB-C, MIPI-CSI camera, 5" LCD | **$215-224** (Nucleo-N657 about $76) | STM32Cube.AI / ST Edge AI Suite |
| NXP FRDM-MCXN947 | eIQ Neutron N1-16 = **4.8 GOPS** | 2x M33 150 MHz | 512 KB SRAM | Ethernet, USB, CAN | **$25** | MCUXpresso + eIQ Toolkit |
| Arduino Nicla Vision | none (CPU only) | STM32H747 M7 480 + M4 | 1 MB SRAM + 8 MB SDRAM | Wi-Fi + BLE | about $80-115 | OpenMV, Arduino, Edge Impulse |
| Espressif ESP32-S3-EYE | none (vector extension instructions) | 2x LX7 240 MHz | 512 KB + 8 MB PSRAM | Wi-Fi + BLE | **$45** | ESP-IDF, ESP-DL, ESP-WHO |
| Raspberry Pi Pico 2 | none | 2x M33 / Hazard3 150 MHz | 520 KB | none (Pico 2 W adds Wi-Fi) | **$5** | Pico SDK, MicroPython, TFLM |

**Where the E84 AI kit wins:** the best sensor set per dollar (radar + audio + IMU + pressure + camera); Wi-Fi/BT on board, which the Alif, ST, Grove and NXP boards lack; a real U55 at a mid-range price; a GPU plus DSI display for HMI; a low-power domain (M33 + NNLite + AAD) for always-on audio and radar; strong security (EPC2/EPC4, PSA L4 on some parts); and the DEEPCRAFT time-series and audio flow.
**Where it loses:** raw vision TOPS (STM32N6 has about 6x and Alif E7 about 2.5x the NPU throughput); no native MIPI-CSI camera on the AI kit, only USB UVC or the legacy DVP, while N6, Alif and Grove V2 have CSI; less SRAM than the Alif E7; a far smaller community than ESP32, Pico or Arduino; heavier, login-gated tooling; and Grove V2 is about 4x cheaper for a pure vision sensor.

Sources: [ST eStore](https://estore.st.com/en/stm32n6570-dk-cpn.html), [DigiKey Alif AK-E7-AIML](https://www.digikey.com/en/products/detail/alif-semiconductor/AK-E7-AIML/29296122), [Alif E7 series](https://alifsemi.com/ensemble-e7-series/), [CNX Grove Vision AI V2](https://www.cnx-software.com/2024/01/19/16-grove-vision-ai-v2-module-features-wiseeye2-hx6538-arm-cortex-m55-ethos-u55-ai-microcontroller/), [Seeed](https://seeedstudio.com/Grove-Vision-AI-Module-V2-p-5851.html), [NXP MCX shop](https://www.nxp.com/products/processors-and-microcontrollers/arm-microcontrollers/general-purpose-mcus/mcx-arm-cortex-m/shop-our-mcx-products:SHOP-MCX), [Design World on Neutron N1-16](https://www.designworldonline.com/use-mcus-with-integrated-neural-processing-accelerators-to-speed-the-design-of-edge-ml-systems/), [DigiKey ESP32-S3-EYE](https://www.digikey.com/en/products/detail/espressif-systems/ESP32-S3-EYE/17887518), [Hackster 2024 MCU AI vision board comparison](https://www.hackster.io/limengdu0117/2024-mcu-ai-vision-boards-performance-comparison-998505).

---

## 4. The USB camera on KIT_PSE84_AI

- **What ships:** Rev *A kits include a **0.3 MP USB camera module (HBVCAM, OV7675 sensor, UVC)** and a USB-C cable. The earlier **OV7675 DVP module on header J14 is no longer included** (older quick-start guides still show it) ([Infineon product info](https://www.infineon.com/product-information/kit_pse84_ai), [user guide PDF](https://www.infineon.com/assets/row/public/documents/30/44/infineon-kit-pse84-ai-user-guide-usermanual-en.pdf)).
- **Connection:** the camera plugs into **J2**, the dual-role USB-C port. The E84 runs as a USB host and powers the camera; LED D11 lights when the camera is attached. The camera has a Type-A plug, so a **Type-A to Type-C adapter** is needed ([face-id CE](https://github.com/Infineon/mtb-example-psoc-edge-ml-face-id)).
- **Cameras the face-id CE lists as supported:** HBVCAM OV7675 0.3 MP, **HBVCAM OS02F10 2 MP**, and the **Logitech C920**.
- **Format:** uncompressed **YUYV 320x240 at about 30 fps**, received through the SEGGER **emUSB-Host** video class (`USBH_VIDEO`, `emusb-host` release-v2.2.0) into SoCMEM buffers, then converted to RGB565 for the GPU and the model ([Mouser baby-monitor repo](https://github.com/Mouser-Electronics/Edge_AI_Baby_Monitor_with_60GHz_Radar_and_Cry_Detection), [ElectronicsForU write-up](https://www.electronicsforu.com/special/edge-ai-baby-monitor-with-60ghz-radar-and-cry-detection)). No source documents MJPEG support. Software JPEG decode on the M55 would be the bottleneck.
- **Code examples with a USB camera:** `mtb-example-psoc-edge-ml-face-id` (USB cam + 4.3" DSI + web streaming), `mtb-example-psoc-edge-ml-aihub-deploy-vision` (file `proj_cm55/usb_camera_task.c`; FreeRTOS tasks for webcam, inference and graphics) ([design doc](https://github.com/Infineon/mtb-example-psoc-edge-ml-aihub-deploy-vision/blob/master/docs/design_and_implementation.md)). Resolution is set with `CAMERA_WIDTH`/`CAMERA_HEIGHT` in `proj_cm55/Makefile`.
- **Limitations:** the overall app runs at about 10 FPS (memory bound). Web streaming goes out over the KitProg3 UART at 2 Mbaud, not Wi-Fi, and reaches only 8-9 fps of JPEG (Q85, about 6-7 KB per frame). It needs Chrome or Edge (WebSerial), and the browser holds the COM port ([web_streaming.md](https://github.com/Infineon/mtb-example-psoc-edge-ml-face-id/blob/master/docs/web_streaming.md)). Using J2 for the camera ties up the USB device role.

---

## 5. Pricing, availability and accessories

- **KIT_PSE84_AI = KITPSE84AITOBO1 (SP006137452).** [Mouser](https://www.mouser.com/en/ProductDetail/Infineon-Technologies/KITPSE84AITOBO1?qs=4dK74SdgGtw5H%2BZO02uuEQ%3D%3D): about **$63.60**. [DigiKey](https://www.digikey.com/en/products/detail/infineon-technologies/KITPSE84AITOBO1/27543655): **$72.57**, 140 in stock, 19-week factory lead time. Infineon store: $72.57 (88 in stock, Nov 2026). DigiKey UK: about £54-76. DigiKey India: about ₹6,900.
- Sibling kits: [KIT_PSE84_EVAL](https://www.digikey.com/en/products/detail/infineon-technologies/KITPSE84EVALTOBO1/27543657) about $275; [KIT_PSE84_HMI](https://www.mouser.com/en/new/infineon/infineon-kitpse84hmitobo1-hmi-kit/) about $141 (480x480 display, USB camera, radar, 6 mics, speaker).
- **Compatible accessories:**
  - Displays: **Waveshare 4.3" Raspberry Pi DSI LCD, 800x480** (default in the face-id and LVGL demos). Other Raspberry Pi-compatible MIPI-DSI panels; the ST7701S 4" 512x480 is used on the HMI kit.
  - Cameras: the bundled HBVCAM OV7675 USB, HBVCAM OS02F10 2 MP USB, Logitech C920 (UVC); the legacy OV7675 DVP on J14.
  - Expansion: the board's headers. Zephyr/Arduino-Zephyr board support now exposes Wire/I2C ([PR #38](https://github.com/Infineon/ArduinoCore-zephyr/pull/38)).
  - Alternative E84 hardware: Edgi-Talk (RT-Thread; campaign suspended).

---

## 6. Research papers and theses

- Tran M.H. et al., "Deployment of YOLOv8n for chrysanthemum growth stage detection on an edge AI device," *J. Meas. Control Autom.* 30(3), 2026, 70-81. Platform: KIT_PSE84_AI. [PDF](https://mca-journal.org/index.php/mca/article/download/448/222)
- Chu M.Q. et al., "Edge AI rice disease detection: A hardware performance comparison," *J. Meas. Control Autom.* 30(2), 2026, 18-24. Compares KIT_PSE84_AI, a Raspberry Pi 4 and an i7-13700K. [PDF](https://mca-journal.org/index.php/mca/article/download/410/205)
- TrainDeeploy ([arXiv 2603.09511](https://arxiv.org/pdf/2603.09511)) cites PSoC Edge as a commercial U55 SoC but has no measurements on it. General U55 research: soft-error resilience ([arXiv 2404.09317](https://arxiv.org/abs/2404.09317)) and AdaDINO on a U55 test chip ([arXiv 2604.15622](https://arxiv.org/pdf/2604.15622)).
- The student project [SpeakerVerification_Edge](https://github.com/rajan4705/SpeakerVerification_Edge) runs ECAPA-TDNN on KIT_PSE84_EVAL.
- No arXiv paper benchmarks PSOC Edge directly, and no MLPerf Tiny submission exists. This is an open gap you could fill.

---

## 7. Known gotchas reported by users

1. **Deep-sleep current looks about 1000x too high on the kit** (about 20 mA measured against µA in the spec). KitProg3 and peripherals are always powered, so use the EVAL kit with the rework and the power-measurements CE ([forum](https://community.infineon.com/t5/PSOC-6/Deep-Sleep-Mode-Current-Consumption-on-PSoC-Edge-E84-AI-Kit/td-p/1129265)). An external reset is needed after programming before entering DeepSleep-OFF. Running from RRAM adds about 600 nA ([power CE](https://github.com/Infineon/mtb-example-psoc-edge-power-measurements)).
2. **GOPS confusion:** the datasheet's 51.2 GOPS is 102.4 GOPS in Arm's counting ([forum](https://community.infineon.com/t5/PSOC-Edge/PSOC-Edge-Ethos-U55-performance-NOF/td-p/1140707)).
3. **A0 silicon boards are dead ends.** Current tools dropped support for them (they needed the Early Access Package), so use B0 silicon ([forum](https://community.infineon.com/t5/PSOC-Edge/PSoC-Edge-programming-issue-missing-support-library/td-p/1264314)).
4. **KitProg3 firmware must be v2.80 or later** and ModusToolbox v3.5 or later. Otherwise you get "unable to find CMSIS-DAP device" or "KitProg firmware is out of date". DAPLink mode is not recognized by the programmer, so use Bulk or HID. Killing OpenOCD leaves the probe in a bad state; replug it ([AN235935](https://www.infineon.com/assets/row/public/documents/30/42/infineon-an235935-getting-started-with-psoc-edge-e8-modustoolbox-applicationnotes-en.pdf), [KitProg3 UG](https://infineon.com/assets/row/public/documents/30/44/infineon-kitprog3-user-guide-usermanual-en.pdf?fileId=8ac78c8c93dda25b019548d13f6c1dcf)).
5. **"Access Restricted" errors when downloading ModusToolbox or DEEPCRAFT** with a myInfineon account; this may be export-control or region related ([forum](https://community.infineon.com/t5/PSOC-Edge/Access-Restricted-to-ModusToolbox-and-DEEPCRAFT-Studio-PSOC-Edge-E84-AI-Kit/td-p/1289082)).
6. **The Edge Protect Bootloader on the AI kit needs a board rework** (remove R188, fit R187) or `oem_alt_boot=false` in `policy_oem_provisioning.json` before provisioning. Provisioning cannot easily be undone ([CE](https://github.com/Infineon/mtb-example-edge-protect-bootloader)).
7. **The DEEPCRAFT deploy-ready-model CE fails with a custom BSP name** for KIT_PSE84_AI ([README](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-deploy-ready-model/blob/master/README.md)).
8. **Arduino-Zephyr port is immature:** the I2C clock divider bug (SCL at 6.25 MHz instead of 100 kHz) is fixed in [PR #38](https://github.com/Infineon/ArduinoCore-zephyr/pull/38). GPIO pulldown, open-drain and runtime mode switching do not work yet ([arduino PR #712](https://github.com/arduino/ArduinoCore-zephyr/pull/712)). Zephyr MCUboot for kit_pse84_ai is still a pending PR ([#121540](https://github.com/zephyrproject-rtos/zephyr/pull/121540)). MicroPython flashing needs Infineon's OpenOCD fork; stock OpenOCD has no PSE84 target ([mpflash PR #125](https://github.com/Josverl/mpflash/pull/125)).
9. **Memory placement matters:** large vision models need read-only weights in flash (XIP) and the tensor arena in SoCMEM. The YOLOv8n paper needed 3.27 MiB RAM, about half of the SRAM. The profiler CE runs all projects XIP from QSPI.
10. **USB camera:** needs an A-to-C adapter, is limited to YUYV 320x240 in practice, and the app runs at about 10 FPS. The camera occupies the only USB-C dual-role port.
11. No Reddit discussion of any substance was found. Infineon's community forum is the main place users report problems.
