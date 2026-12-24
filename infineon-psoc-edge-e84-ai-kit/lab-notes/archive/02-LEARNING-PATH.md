# Learning path: from blinky to multi-core edge AI

Start from a backed-up kit and the [setup walkthrough](01-SETUP-GUIDE.md). To create a stock app from this list, substitute its ID and a local folder name.

```powershell
.\tools\e84.cmd new mtb-example-psoc-edge-hello-world 01-hello-world
.\tools\e84.cmd build 01-hello-world
```

For each exercise, record the example ID, the result you expected, the result you saw, and the single change you made. When sharing a recipe with another builder, include any required display, speaker, camera, or other part.

With 7 kits, one person can keep a "known-good" kit on the factory demo and use the others for experiments. In a group, each person takes a kit and a level.

---

## Level 0: Orientation (1 evening)
- **Read:** [research/01-hardware.md](research/01-hardware.md) §1–6 (what's on the board, pins, ports) and [01-SETUP-GUIDE.md](01-SETUP-GUIDE.md) §6 (boot chain / 3 projects).
- **Play** with the factory demo: voice ("Okay Infineon, turn on the light") and radar gestures.
- **Checkpoint:** after programming hello-world, see the LED blink and the reset banner in the serial console.
- **Do this:** in `proj_cm33_ns/main.c`, change the blink rate. Then blink LED2 (`CYBSP_USER_LED2`) from the **CM55** project (`proj_cm55/main.c`), so each core owns one LED. That proves you understand that both cores run.

## Level 1: MCU fundamentals (1–2 weeks)
| Example | What you learn | Do this |
|---|---|---|
| `mtb-example-psoc-edge-gpio-interrupt` | GPIO, interrupts, SW1 (P7.0, active-low) | Button-press counter; long-press vs short-press |
| `mtb-example-psoc-edge-pwm-square-wave` | TCPWM timers/PWM | Breathe the RGB LED (P20.4–6) with PWM; mix colours |
| `mtb-example-psoc-edge-uart-transmit-receive-dma` | UART + DMA | A tiny command shell on the selected KitProg3 COM port (`led on`, `rgb 255 0 80`) |
| `mtb-example-psoc-edge-rtc-basics`, `-wdt`, `-mcwdt` | Timekeeping, watchdogs | A clock that survives resets; a watchdog that catches a deliberate hang |
| `mtb-example-psoc-edge-nvm-read-write`, `-emulated-eeprom`, `-serial-flash-readwrite`, `-filesystem-littlefs-freertos` | RRAM, QSPI flash, LittleFS | Persist settings; log sensor data to a file on the 64 MB flash |
| `mtb-example-psoc-edge-ipc-pipes` | **CM33 ↔ CM55 messaging** (the single most important skill on this chip) | CM33 reads a sensor and sends it to the CM55, which processes it and returns a result |
| `mtb-example-psoc-edge-sram-loading` | Running code from RAM, memory regions | Read the Memory Configurator and find where each core's code lives |

**Tools to learn:** `make device-configurator` (pins/clocks), `make library-manager`, `make vscode` + debugging. Set breakpoints on both cores with the "Multi-Core Debug (KitProg3_MiniProg4)" launch config.

## Level 2: Onboard sensors (1–2 weeks)
| Sensor | Bus / addr | Start from | Do this |
|---|---|---|---|
| BMI270 IMU | I2C 0x68 (P8.0/8.1), INT P7.7 | `mtb-example-psoc-edge-sensor-hub-imu` | Tilt-to-colour on the RGB LED; step counter; tap detection via INT |
| DPS368 pressure | I2C 0x77 | Library Manager → `sensor-xensiv-dps3xx` | Floor/altitude tracker (≈0.1 hPa ≈ 1 m); detect a door slam as a pressure pulse |
| SHT40 humidity/temp | I2C 0x44 | Library `sensor-humidity-sht4x` | Breath detector (humidity spike when you blow on it); dew-point display |
| BMM350 magnetometer | **I3C** 0x15 | Library `sensor-orientation-bmm350` (+ `bmm350` Bosch API) | Tilt-compensated compass with the IMU; detect a magnet / door-closed sensor |
| PDM mics ×2 | P8.5/P8.6 | `mtb-example-psoc-edge-pdm-pcm` | Sound-level meter; clap detector; stereo L/R time difference to tell which side a sound came from |
| BGT60TR13C radar | SPI (P21.4–7), IRQ P20.3 | `mtb-example-psoc-edge-ml-deepcraft-deploy-radar`; libraries `sensor-xensiv-bgt60trxx` (driver), `xensiv-radar-presence` and `xensiv-radar-gestures` (Infineon algorithms), `sensor-dsp`; community [psoc_edge_radar_fft](https://github.com/wind-apprentice/psoc_edge_radar_fft) | Range-FFT, print the distance to your hand; then velocity (Doppler); then presence with `xensiv-radar-presence` |
| IMU (C driver) | – | Library `sensor-motion-bmi270` | – |
| Everything at once | – | [acabtech/PSE84_all](https://github.com/acabtech/PSE84_all) (community bring-up) | One "sensor dashboard" that prints all sensors at 10 Hz |

**Shortcut:** MicroPython has drivers and Hackster tutorials for the IMU, mics and barometer. Use it to explore a sensor in minutes, then port to C.

## Level 3: Connectivity (1–2 weeks)
| Example | Do this |
|---|---|
| `mtb-example-psoc-edge-wifi-scan` | List APs with RSSI; rough "warmer/colder" Wi-Fi direction finder |
| `mtb-example-psoc-edge-wifi-mqtt-client` | Publish all sensors to MQTT (Mosquitto on the laptop or HiveMQ); build a dashboard in Node-RED or Home Assistant |
| `mtb-example-psoc-edge-wifi-web-server`, `-https-server` | A web page served by the board, with live sensor values and buttons for the LEDs |
| `mtb-example-psoc-edge-wifi-https-client`, `-secure-tcp-*` | Call a REST API (weather) and show the result |
| `mtb-example-psoc-edge-btstack-findme`, `-btstack-wifi-onboarding` | BLE GATT basics; provision Wi-Fi credentials from a phone |
| `mtb-example-psoc-edge-usb-device-hid-mouse` | **The board as a USB mouse on J2.** Next: tilt the IMU to move the cursor |
| `mtb-example-psoc-edge-usb-device-audio-recorder` | The board as a USB microphone for the PC |
| `mtb-example-psoc-edge-otw-update` | Firmware update over Wi-Fi |

## Level 4: Edge AI with DEEPCRAFT (2–3 weeks)
1. **Deploy what exists:** `ml-deepcraft-deploy-ready-model` (cry/cough/snore/siren/DoA/gesture/fall), then `ml-deepcraft-deploy-audio`, `-deploy-motion`, `-deploy-radar`, `voice-assistant-deploy` (LLVM_ARM).
2. **Collect your own data:** `ml-deepcraft-data-collection` firmware, DEEPCRAFT Studio Graph UX, record about 10 minutes per class.
3. **Train and deploy your own model:** start from an *Accelerator* (formerly Starter Model): human activity, keyword spotting, siren, rock-paper-scissors. Change the classes to your own, train in the cloud, *Generate code*, and drop the result into `proj_cm55/model/`.
   - **Do this:** an IMU "magic wand" with 4 custom motions → RGB colour.
   - **Do this:** a keyword spotter for 3 words of your choice → LEDs.
4. **Custom voice:** DEEPCRAFT Voice Assistant (web): your own wake word + intents, then `voice-assistant-deploy`.
5. **Audio enhancement:** the DEEPCRAFT Audio Enhancement pack: noise suppression / beamforming on the stereo mics before classification.

## Level 5: Vision + NPU (2–4 weeks)
| Example | Do this |
|---|---|
| `mtb-example-psoc-edge-ml-deepcraft-deploy-vision` | USB camera on J2 → rock/paper/scissors object detection on the Ethos-U55. The stock example displays boxes on a DSI screen. A display-free run needs UART reporting added to the app. |
| `mtb-example-psoc-edge-ml-face-id` | Face enrolment and recognition. Its **web-streaming mode** shows the camera in your PC browser (WebSerial). **No display needed** |
| `kit_pse84_ai_ml_yolo` (Rutronik) | YOLO digit reader (written for the old DVP camera; port it to USB camera capture) |
| `ml-profiler`, `ml-deepcraft-profiler` | Measure the same model on CM55 vs U55: latency, memory, and the speed-up |
| Bring your own model | Train YOLOv8n / MobileNet on your own objects (Ultralytics / Keras / Edge Impulse), export int8 TFLite, run it through Model Converter (Vela, `ethos-u55-128`), and deploy. Reference numbers from published papers: YOLOv8n-320 ≈ 233 ms, YOLOv5n ≈ 61 ms per frame |

**Key constraints:** the USB camera gives YUYV 320×240/640×480 at 30 fps; a full app runs at about 10 FPS. The tensor arena lives in SoCMEM (5 MB). Operators the U55 can't run fall back to the M55 (Helium).

## Level 6: Graphics (needs a DSI display)
`gfx-lvgl-demo`, `gfx-lvgl-multiscreen-pos`, `gfx-single-double-buffering` (LVGL 9.5 + VGLite GPU + MIPI-DSI). **Do this:** a live sensor dashboard with radar range plot, IMU horizon and audio spectrum.

## Level 7: Low power, security, production
| Topic | Examples / docs | Do this |
|---|---|---|
| Low power | DS power modes (HP/LP/ULP/Deep Sleep/Hibernate), `low_power` BSP config, NNLite on the CM33 | Always-on keyword or radar trigger on the **CM33** while the M55 is off, waking the M55 only for heavy inference. Measure current with a USB power meter. KitProg3 adds about 20 mA, so power from J3 for honest numbers |
| Security | `basic-secure-app`, `tfm-crypto`, `crypto-sha`, `encrypted-boot`, `edge-protect-bootloader` (MCUboot + OTA) | Sign images with your own key, do a secure OTA. ⚠️ Provisioning/life-cycle changes are **irreversible**; use one dedicated kit |
| Multi-framework | MicroPython, Zephyr (`west build -b kit_pse84_ai/pse846gps2dbzc4a/m33`) | Port one of your projects to Zephyr |

---

## Reference stack (bookmark these)
- Kit guide (71 pp, the bible): <https://www.infineon.com/assets/row/public/documents/30/44/infineon-kit-pse84-ai-user-guide-usermanual-en.pdf>
- AN235935 *Getting started with PSOC Edge E8 on ModusToolbox*; AN237849 *PSOC Edge security*
- ModusToolbox user guide and VS Code guide: `$HOME\ModusToolbox\docs_3.9\` on the default installation
- DEEPCRAFT docs: <https://developer.imagimob.com>
- Infineon Hackster tutorials: <https://www.hackster.io/Infineon_Team/projects>
- Forums: <https://community.infineon.com/t5/PSOC-Edge/bd-p/PSOCEdge>
- Hackster "PSOC Edge City" course (weeks 10–13 cover DEEPCRAFT / Model Converter / Voice Assistant)
