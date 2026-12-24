# 02 — Software ecosystem for the PSOC™ Edge E84 AI Kit (BSP `KIT_PSE84_AI`)

For current hardware checks and local versions, see [Bench status](../BENCH.md). This research includes examples for multiple kit revisions. Match the camera and board target to the hardware on your desk.

> Research date: 2026-12-08. Sources: the GitHub API (all 2,440 repos in the `Infineon` org were enumerated), the ModusToolbox super-manifest, BSP and code-example (CE) manifests, Infineon/Imagimob docs, and a read-only look at the local install.
> "KIT_PSE84_AI = Yes" means the app shows up for this BSP in Project Creator. This was worked out by checking the app's `req_capabilities_v2` / `req_capabilities_per_version_v2` against the BSP's `prov_capabilities` in the live manifests. That is the same matching Project Creator does.

---

## 0. TL;DR

- **BSP**: [`TARGET_KIT_PSE84_AI`](https://github.com/Infineon/TARGET_KIT_PSE84_AI). Latest is `release-v1.5.0` (2026-10-22); the first release, v1.0.0, came out 2025-09. MCU `PSE846GPS2DBZC4A` (EPC2, B0 silicon), radio LBEE5HY2FY (CYW55513). Manifest capabilities: `adc audio bsp_gen6 bt can … gfx … kit_pse84_ai … multi_core npu … pdm pse8xxgp qspi … usb_device usb_host wifi`.
- **IDE/CLI**: ModusToolbox™ (MTB) Tools Package **3.9** (already installed) + Arm GCC 14.2.1 (installed) + Edge Protect Security Suite 2.4.0 (installed). The BSP and all libraries come from GitHub at `make getlibs` time. **No PSOC Edge "pack" is needed** (the old Early-Access Pack was only for A0 silicon).
- **What you still need to install for ML work**: the **ModusToolbox Machine Learning Pack** (latest 3.3.0) and the **DEEPCRAFT™ Model Converter**. Both come from the Infineon Developer Center and need an Infineon account login. DEEPCRAFT Studio 5.16 is already installed.
- **57 apps** in the manifests support KIT_PSE84_AI: 47 Infineon `mtb-example-psoc-edge-*`, plus Edge Protect Bootloader, a Wi-Fi/BT tester, 5 Avnet /IOTCONNECT demos and 3 Rutronik demos. In total **158** `mtb-example-psoc-edge-*` repos exist. Many target only the EVAL or HMI kits because they need Ethernet, CAN, extra headers or a TFT.
- **Camera/vision on the AI kit**: `ml-deepcraft-deploy-vision` (USB UVC camera **or** the bundled OV7675 DVP camera), `ml-face-id` (USB camera), Rutronik `kit_pse84_ai_ml_yolo` (OV7675 DVP + YOLO), Rutronik `kit_pse84_ai_sensor_{usb,wifi}_streaming` (streams camera + radar to a PC), and Avnet `aivision-webrtc` (Kinesis WebRTC + RPS gesture). These do **not** list the AI kit: `ml-aihub-deploy-vision` (person segmentation), `rock-paper-scissors-detection` and `rock-paper-scissors-game`. They list only EVAL/E846 (and HMI). Porting is possible because the AI kit has the same RPi MIPI-DSI connector and a USB-C host port.

### First example from the CLI (Windows, `modus-shell` or Git Bash)

```bash
# 0) put tools on PATH (modus-shell does this for you)
export PATH="/c/Users/r44gh4v/ModusToolbox/tools_3.9/project-creator:$PATH"

# 1) create
project-creator-cli --board-id KIT_PSE84_AI --app-id mtb-example-psoc-edge-hello-world \
    --user-app-name HelloPSE84AI --target-dir "D:/mtb_projects"
#   (project-creator runs git clone + make getlibs and sets TARGET=KIT_PSE84_AI in common.mk)

# 2) build (all 3 projects: proj_cm33_s, proj_cm33_ns, proj_cm55 -> signed/combined hex)
cd D:/mtb_projects/HelloPSE84AI
make getlibs                     # only needed if you cloned manually / changed deps
make build -j TOOLCHAIN=GCC_ARM  # TARGET comes from common.mk

# 3) flash via on-board KitProg3 (USB-C J1 = KitProg3), then open the KitProg3 COM port @115200 8N1
make program TOOLCHAIN=GCC_ARM
# optional: generate VS Code workspace
make vscode
```

To list everything Project Creator offers for this kit, run `project-creator-cli --list-apps KIT_PSE84_AI`.

---

## 1. Code examples on GitHub

### 1.1 How the list was produced
- `gh repo list Infineon --limit 4000` returned 2,440 repos. 212 of them match `psoc-edge|pse8|e84|deepcraft|imagimob`.
- 158 are `mtb-example-psoc-edge-*` code examples. The rest are BSPs, trainings, testers, libraries and DEEPCRAFT repos.
- **AI-kit support** was taken from the live manifests (`mtb-ce-manifest-fv2.xml`, `mtb-bt-app-manifest-fv2.xml` and the partner CE manifests) by matching capabilities against the `KIT_PSE84_AI` entry in `mtb-bsp-manifest-fv2.xml`.
- "README only*" means the repo README lists `KIT_PSE84_AI` but the manifest does not offer it for that BSP yet. You can still create it with `project-creator-cli` + `--board-id KIT_PSE84_AI`, or by running `make bsp TARGET=KIT_PSE84_AI`.

### 1.2 Apps that support KIT_PSE84_AI (authoritative manifest list, 57)

| Category | Apps |
|---|---|
| Getting started | `mtb-example-psoc-edge-hello-world`, `mtb-example-psoc-edge-empty-app` |
| **Machine learning** | `ml-deepcraft-data-collection`, `ml-deepcraft-deploy-audio`, `ml-deepcraft-deploy-motion`, `ml-deepcraft-deploy-radar`, `ml-deepcraft-deploy-ready-model`, `ml-deepcraft-deploy-vision`, `ml-deepcraft-profiler`, `ml-face-id`, `ml-profiler`; Avnet `avnet-iotc-mtb-psoc-edge-{baby-monitor,motion,rm}`; Rutronik `kit_pse84_ai_ml_yolo` |
| **Audio / voice** | `voice-assistant-deploy` (DEEPCRAFT Voice Assistant: "OK Infineon" wake word + commands), `ae-application` (DEEPCRAFT Audio Enhancement); Avnet `avnet-iotc-mtb-psoc-edge-voice-assistant` |
| **Graphics** | `gfx-lvgl-demo`, `gfx-lvgl-multiscreen-pos`, `gfx-single-double-buffering`; Avnet `avnet-iotc-mtb-psoc-edge-aivision-webrtc` |
| Sensing | `sensor-hub-imu`; Rutronik `kit-pse84-ai-sensor-usb-streaming`, `kit-pse84-ai-sensor-wifi-streaming` (OV7675 camera + BGT60TR13C radar to PC) |
| Peripherals | `dsp-convolution`, `emulated-eeprom`, `filesystem-littlefs-freertos`, `gpio-interrupt`, `ipc-pipes`, `mcwdt`, `nvm-read-write`, `pdm-pcm`, `pwm-square-wave`, `rtc-basics`, `serial-flash-readwrite`, `uart-transmit-receive-dma`, `usb-device-audio-recorder`, `usb-device-hid-mouse`, `wdt` |
| Security | `mtb-example-edge-protect-bootloader`, `basic-secure-app`, `crypto-sha`, `encrypted-boot`, `otw-update`, `sram-loading`, `tfm-crypto` |
| Bluetooth | `btstack-findme`, `btstack-wifi-onboarding` |
| Wi-Fi | `wifi-https-client`, `wifi-https-server`, `wifi-mqtt-client`, `wifi-scan`, `wifi-secure-tcp-client`, `wifi-secure-tcp-server`, `wifi-web-server`, `mtb-tester-psoc-edge-wifi-bluetooth` |

(Unprefixed names are `mtb-example-psoc-edge-<name>`.)

Partner repos:
- Avnet /IOTCONNECT: <https://github.com/avnet-iotconnect/avnet-iotc-mtb-psoc-edge-aivision-webrtc>, `...-baby-monitor`, `...-motion`, `...-rm` (Ready Model), `...-voice-assistant`
- Rutronik: <https://github.com/RutronikSystemSolutions/kit_pse84_ai_ml_yolo>, <https://github.com/RutronikSystemSolutions/kit_pse84_ai_sensor_usb_streaming>, <https://github.com/RutronikSystemSolutions/kit_pse84_ai_sensor_wifi_streaming>

### 1.3 Spotlight: the requested categories

**USB-host camera (UVC) and vision**
| Example | AI kit | What it does | Camera / display |
|---|:-:|---|---|
| [ml-deepcraft-deploy-vision](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-deploy-vision) | Yes | Rock/paper/scissors hand-gesture object detection with a DEEPCRAFT model on CM55 + Ethos-U55 (`NPU=U55`, `COMPONENTS+=U55 USBH ...`). Drop-in `model.c/.h` from DEEPCRAFT Studio. | USB UVC: HBVCAM OV7675 0.3MP, Logitech C920/C920e, HBVCAM OS02F10 2MP. **DVP OV7675 (bundled with the AI kit)** if you set `CAMERA_TYPE=CAM_DVP` in `proj_cm55/Makefile`. Waveshare 4.3" RPi DSI (800x480). On the AI kit the USB host port is Type-C, so you need an A-to-C adapter. |
| [ml-face-id](https://github.com/Infineon/mtb-example-psoc-edge-ml-face-id) | Yes | Face detection, enrolment and recognition. Inference runs at ~30 FPS; the whole app at ~10 FPS. Overlays bounding boxes with user ID or "unknown". | USB camera (same list), Waveshare 4.3" DSI. BSP ≥ 1.3.0. |
| [ml-aihub-deploy-vision](https://github.com/Infineon/mtb-example-psoc-edge-ml-aihub-deploy-vision) | - (EVAL, E846) | Person segmentation using a model from the [DEEPCRAFT Model Zoo](https://github.com/Infineon/deepcraft-model-zoo-for-psoc). | USB camera + 4.3" DSI |
| [rock-paper-scissors-detection](https://github.com/Infineon/mtb-example-psoc-edge-rock-paper-scissors-detection) | - | Real-time RPS detection with on-screen scores | USB camera + 4.3" DSI |
| [rock-paper-scissors-game](https://github.com/Infineon/mtb-example-psoc-edge-rock-paper-scissors-game) | - | Full game UI with single, double and AI-bot modes | USB camera + 4.3" DSI |
| [usb-host-cdc-echo](https://github.com/Infineon/mtb-example-psoc-edge-usb-host-cdc-echo) | - | emUSB-Host CDC (the generic USB-host starting point) | - |
| Rutronik [kit_pse84_ai_ml_yolo](https://github.com/RutronikSystemSolutions/kit_pse84_ai_ml_yolo) | Yes | YOLO inference on the OV7675 DVP camera stream | on-board DVP |
| Avnet [aivision-webrtc](https://github.com/avnet-iotconnect/avnet-iotc-mtb-psoc-edge-aivision-webrtc) | Yes | Amazon Kinesis WebRTC video + DEEPCRAFT RPS gesture detection + /IOTCONNECT cloud | camera |
| [DEEPCRAFT Model Zoo for PSOC](https://github.com/Infineon/deepcraft-model-zoo-for-psoc) | prebuilt hex | Prebuilt `.hex` + `fw/` artifacts. Vision: **Yolov8nPersonDetection**, Yolov8nPose, Yolov8nImageSegmentation, YoloX, SwiftYolo, TinyYolov2, SSDMobileNetV1/V2, **ArcFace**, MobileFaceNet, HandLandmarks, MovenetLightning, DeepLabv3, Yolact, EfficientNetV2-S, EfficientnetLite, Squeezenet, DarkNet53, Resnet50V2FoodClassification, MobileNetV2LeafDisease. Non-vision: RadarEntranceCounter, MovementTypeDetectionDeploy, VoltageCurrentAnomalyDetection. Published via the [DEEPCRAFT AI Hub](https://deepcraft.infineon.com). | mostly USB cam + DSI |
| [psoc-edge-nvidia-tao](https://github.com/Infineon/psoc-edge-nvidia-tao) | n/a | Notebooks: NVIDIA TAO DetectNet_v2 / PeopleNet, then TFLite int8 for PSOC Edge (needs an NVIDIA GPU) | - |

The common camera libraries are [`emusb-host`](https://github.com/Infineon/emusb-host) (Segger emUSB-Host with UVC class, via `COMPONENTS+=USBH USBH_BASE`), [`camera-dvp-ov7675`](https://github.com/Infineon/camera-dvp-ov7675), [`display-dsi-waveshare-4-3-lcd`](https://github.com/Infineon/display-dsi-waveshare-4-3-lcd) and `display-tft-st7701s` (HMI kit). If you use a USB camera that is not on the list, edit the VID/PID in `usb_camera_task.c/.h`.

**Radar (BGT60TR13C on the AI kit)**
- [ml-deepcraft-deploy-radar](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-deploy-radar) is supported and is the default `TARGET` for KIT_PSE84_AI. It does gesture detection (push, circle, …) with a DEEPCRAFT `model.c/h`, fed through `IMAI_enqueue()/IMAI_dequeue()`. `proj_cm55/radar_settings.h` has presets: P1 = gesture, P2/P3 = presence (low/high frame rate). It works with the Gesture Classification Ready Model.
- The libraries are [`sensor-xensiv-bgt60trxx`](https://github.com/Infineon/sensor-xensiv-bgt60trxx), [`xensiv-radar-gestures`](https://github.com/Infineon/xensiv-radar-gestures), [`xensiv-radar-presence`](https://github.com/Infineon/xensiv-radar-presence) and [`xensiv-radar-sensing`](https://github.com/Infineon/xensiv-radar-sensing). The gesture and presence libraries have no PSOC Edge example yet, but they are plain C over the bgt60trxx driver.
- Model Zoo: `RadarEntranceCounter`. MicroPython: [`micropython-radar-bgt60`](https://github.com/Infineon/micropython-radar-bgt60).

**Voice and keyword spotting**
- [voice-assistant-deploy](https://github.com/Infineon/mtb-example-psoc-edge-voice-assistant-deploy) (AI kit: Yes) runs the DEEPCRAFT Voice Assistant: wake word + commands on CM55. The default toolchain is **LLVM_ARM 19.1.5** (ARM 6.22 is also supported; there is no GCC). Custom models come from the [DEEPCRAFT Voice Assistant cloud tool](https://www.infineon.com/design-resources/embedded-software/deepcraft-edge-ai-solutions/deepcraft-voice-assistant), which needs a login. Copy its output to `proj_cm55/source/voice_assistant/va_models` and set `DEEPCRAFT_PROJECT_NAME` in `common.mk`.
- [ml-deepcraft-deploy-audio](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-deploy-audio) (Yes): PDM mic → DEEPCRAFT model (e.g. the Keyword-detection starter model).
- [ml-deepcraft-deploy-ready-model](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-deploy-ready-model) (Yes) covers the Ready Models: Baby Cry, Cough, Factory Alarm, Direction-of-Arrival, Siren (audio), Gesture Classification (radar), Fall Detection (BMI270). Pick one with `MODEL_SELECTION` in the cm55 Makefile.
- [ae-application](https://github.com/Infineon/mtb-example-psoc-edge-ae-application) (Yes): DEEPCRAFT Audio Enhancement (AEC, beamforming, noise suppression).
- EVAL-kit only: `mains-powered-local-voice`, `battery-powered-local-voice`, `local-voice-sensory-deploy` (Sensory TrulyHandsfree), `audiomark-port`.
- Libraries: [`audio-voice-core`](https://github.com/Infineon/audio-voice-core), [`audio-front-end`](https://github.com/Infineon/audio-front-end), [`audio-sw-codecs`](https://github.com/Infineon/audio-sw-codecs). MicroPython version: [micropython-psoc-edge-ai-model](https://github.com/Infineon/micropython-psoc-edge-ai-model) (`make FRAMEWORK=deepcraft|tflm`).

**LVGL / display**: `gfx-lvgl-demo` (Yes), `gfx-lvgl-multiscreen-pos` (Yes) and `gfx-single-double-buffering` (Yes) run on the Waveshare 4.3" RPi DSI on the AI kit's R-Pi MIPI-DSI connector. EVAL/HMI only: `gfx-lvgl-smartwatch` (AMOLED), `lvgl-dual-display`, `hmi-thermostat`, `gfx-vglite`, `gfx-cpu-gpu-rendering`, `gfx-rlad`, `jpeg-image-decoder`.

**Ethos-U55 examples**: `ml-profiler` and `ml-deepcraft-profiler` let you choose CM55+U55 or CM33(+NNLite). `ml-deepcraft-deploy-vision` and `ml-face-id` use `NPU=U55` / `COMPONENTS+=U55` with model and arena in SoCMEM (`CY_ML_MODEL_MEM=.cy_socmem_data`, `CY_ML_ARENA_MEM=.cy_socmem_data`).

### 1.4 Full catalog of `mtb-example-psoc-edge-*` (158 repos, categorized)

Legend: Yes = offered for KIT_PSE84_AI by the manifest; README only* = README lists the AI kit but the manifest does not offer it yet; - = not listed (EVAL/HMI/E846 only, though often portable).

### ML / DEEPCRAFT / vision / voice (18)

| Repo | KIT_PSE84_AI | Description |
|---|:-:|---|
| [ae-application](https://github.com/Infineon/mtb-example-psoc-edge-ae-application) | Yes | Process audio data using Infineon's DEEPCRAFT Audio Enhancement (AE) solution, which includes a suite of audio processing algorithms useful for... |
| [audiomark-port](https://github.com/Infineon/mtb-example-psoc-edge-audiomark-port) | - | Run audio benchmarking on the PSOC Edge MCU |
| [battery-powered-local-voice](https://github.com/Infineon/mtb-example-psoc-edge-battery-powered-local-voice) | - | Infineon’s low power audio pipeline on the PSOC Edge MCU for battery powered applications |
| [local-voice-sensory-deploy](https://github.com/Infineon/mtb-example-psoc-edge-local-voice-sensory-deploy) | - | Deploy Sensory models for wake word and command inferencing on PSOC Edge MCU |
| [mains-powered-local-voice](https://github.com/Infineon/mtb-example-psoc-edge-mains-powered-local-voice) | - | Infineon's PSOC Edge MCU's "local voice", which refers to its ability to perform speech recognition, audio processing, inferencing, and triggering... |
| [ml-aihub-deploy-vision](https://github.com/Infineon/mtb-example-psoc-edge-ml-aihub-deploy-vision) | - | A real-time human segmentation detection that uses a USB camera to capture live video and person segmentation model from [DEEPCRAFT - Model Zoo... |
| [ml-deepcraft-data-collection](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-data-collection) | Yes | DEEPCRAFT streaming protocol v2 firmware: streams on-board sensor data (mic, IMU, radar, etc.) into DEEPCRAFT Studio for data collection |
| [ml-deepcraft-deploy-audio](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-deploy-audio) | Yes | Deploy a machine learning (ML) model to detect audio generated using DEEPCRAFT Studio on Infineon's PSOC Edge MCU |
| [ml-deepcraft-deploy-motion](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-deploy-motion) | Yes | Deploy a machine learning (ML) model to detect motion generated using DEEPCRAFT Studio on Infineon's PSOC Edge MCU |
| [ml-deepcraft-deploy-radar](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-deploy-radar) | Yes | Deploy a machine learning (ML) model using DEEPCRAFT Studio to detect gestures captured by Infineon's XENSIV radar on the PSOC Edge MCU |
| [ml-deepcraft-deploy-ready-model](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-deploy-ready-model) | Yes | Integrate a Ready Model library from the DEEPCRAFT Studio on ModusToolbox |
| [ml-deepcraft-deploy-vision](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-deploy-vision) | Yes | A real-time hand gesture detection that uses a USB camera to capture live video and a DEEPCRAFT Studio object detection model to detect hand... |
| [ml-deepcraft-profiler](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-profiler) | Yes | Use the DEEPCRAFT development flow on PSOC Edge MCU, where you can have a pre-trained neural network (NN) model, which can be profiled and... |
| [ml-face-id](https://github.com/Infineon/mtb-example-psoc-edge-ml-face-id) | Yes | Infineon’s comprehensive real-time face ID solution on the PSOC Edge MCU, interfacing with a USB camera and a 4.3-inch MIPI DSI display to support... |
| [ml-profiler](https://github.com/Infineon/mtb-example-psoc-edge-ml-profiler) | Yes | Use the ModusToolbox Machine Learning (ModusToolbox-ML) development flow on PSOC Edge MCU, where you can have a pre-trained neural network (NN)... |
| [rock-paper-scissors-detection](https://github.com/Infineon/mtb-example-psoc-edge-rock-paper-scissors-detection) | - | Real-time rock/paper/scissors hand detection with USB camera + 4.3in MIPI-DSI display (VGLite rendering, CM55 inference) |
| [rock-paper-scissors-game](https://github.com/Infineon/mtb-example-psoc-edge-rock-paper-scissors-game) | - | Rock-paper-scissors game (1P/2P/AI bot) using DEEPCRAFT object-detection model on USB-camera video + display |
| [voice-assistant-deploy](https://github.com/Infineon/mtb-example-psoc-edge-voice-assistant-deploy) | Yes | Use Infineon's PSOC Edge MCU to deploy DEEPCRAFT Voice Assistant (VA) models to detect wake words and spoken commands using natural language |

### Graphics / display / LVGL (12)

| Repo | KIT_PSE84_AI | Description |
|---|:-:|---|
| [gfx-cpu-gpu-rendering](https://github.com/Infineon/mtb-example-psoc-edge-gfx-cpu-gpu-rendering) | - | The PSOC Edge MCU's graphics capabilities by displaying an image on a TFT LCD using two different methods: |
| [gfx-data-retention-psram](https://github.com/Infineon/mtb-example-psoc-edge-gfx-data-retention-psram) | - | Display-data retention across low-power modes on the PSOC Edge E84 device with a Waveshare 4.3-inch MIPI DSI display (800×480) |
| [gfx-dsi-ulpm-data-lane](https://github.com/Infineon/mtb-example-psoc-edge-gfx-dsi-ulpm-data-lane) | - | Entry and exit in MIPI Display Serial Interface Ultra-Low-Power Mode (DSI ULPM) on the data lane only |
| [gfx-lvgl-demo](https://github.com/Infineon/mtb-example-psoc-edge-gfx-lvgl-demo) | Yes | Render a 2D graphics demo using the Light and Versatile Graphics Library (LVGL) on the PSOC Edge MCU with the following supported displays |
| [gfx-lvgl-multiscreen-pos](https://github.com/Infineon/mtb-example-psoc-edge-gfx-lvgl-multiscreen-pos) | Yes | A multi-screen LVGL application on the PSOC Edge MCU, with spring transitions, page lifecycle events, and run-time themes |
| [gfx-lvgl-smartwatch](https://github.com/Infineon/mtb-example-psoc-edge-gfx-lvgl-smartwatch) | - | Highlights Infineon's comprehensive support for high-performance and low-power graphics applications on PSOC Edge MCU |
| [gfx-rlad](https://github.com/Infineon/mtb-example-psoc-edge-gfx-rlad) | - | Utilize the Run-Length Adaptive Dithering (RLAD) decoder present in the graphics subsystem of PSOC Edge MCU to decompress and display images that... |
| [gfx-single-double-buffering](https://github.com/Infineon/mtb-example-psoc-edge-gfx-single-double-buffering) | Yes | How to use the graphics subsystem of PSOC Edge MCU to render images on an LCD screen, utilizing either single or double buffering mode: |
| [gfx-vglite](https://github.com/Infineon/mtb-example-psoc-edge-gfx-vglite) | - | Utilize Vivante's platform-independent VGLite Graphics APIs to carry out hardware-accelerated 2D vector drawing operations and render the... |
| [hmi-thermostat](https://github.com/Infineon/mtb-example-psoc-edge-hmi-thermostat) | - | A smart thermostat panel user interface, designed to mimic the features of a real thermostat |
| [jpeg-image-decoder](https://github.com/Infineon/mtb-example-psoc-edge-jpeg-image-decoder) | - | JPEG decoding and rendering on PSOC Edge E84 device using the graphics subsystem and a Waveshare 4.3-inch MIPI DSI display (800×480) |
| [lvgl-dual-display](https://github.com/Infineon/mtb-example-psoc-edge-lvgl-dual-display) | - | Drive two displays simultaneously on a PSOC Edge MCU, each rendering an independent Light and Versatile Graphics Library (LVGL) user interface |

### USB (8)

| Repo | KIT_PSE84_AI | Description |
|---|:-:|---|
| [usb-device-audio-playback](https://github.com/Infineon/mtb-example-psoc-edge-usb-device-audio-playback) | - | Setup the USB block of PSOC Edge MCU using Segger's emUSB-device middleware |
| [usb-device-audio-recorder](https://github.com/Infineon/mtb-example-psoc-edge-usb-device-audio-recorder) | Yes | Implement an audio recorder application by setting up the USB block of PSOC Edge MCU as a USB Audio Class (UAC) device using the Segger's... |
| [usb-device-cdc-echo](https://github.com/Infineon/mtb-example-psoc-edge-usb-device-cdc-echo) | - | Use Segger's emUSB device middleware to set up the USB block in PSOC MCU for the Communication Device Class (CDC) |
| [usb-device-hid-generic](https://github.com/Infineon/mtb-example-psoc-edge-usb-device-hid-generic) | - | The usage of the emUSB-device middleware to configure the USB block in PSOC Edge MCU as a generic Human Interface Device (HID), which takes help... |
| [usb-device-hid-mouse](https://github.com/Infineon/mtb-example-psoc-edge-usb-device-hid-mouse) | Yes | Use Segger's emUSB-device middleware to set up the USB block in PSOC Edge MCU for the Human Interface Device (HID) class |
| [usb-device-msc-filesystem-freertos](https://github.com/Infineon/mtb-example-psoc-edge-usb-device-msc-filesystem-freertos) | - | The usage of Segger's emUSB-device middleware to set up the USB block of PSOC Edge MCU as a Mass Storage Class (MSC) device and run the (FatFs) file |
| [usb-host-cdc-echo](https://github.com/Infineon/mtb-example-psoc-edge-usb-host-cdc-echo) | - | Set up the USB block in the PSOC Edge MCU as a Communication Device Class (CDC) host using the emUSB-host middleware |
| [usb-suspend-resume](https://github.com/Infineon/mtb-example-psoc-edge-usb-suspend-resume) | - | How an PSOC Edge MCU detects a USB suspend condition, enters a low-power state, and restores normal operation when USB activity resumes |

### Bluetooth (AIROC BTSTACK) (29)

| Repo | KIT_PSE84_AI | Description |
|---|:-:|---|
| [btstack-a2dp-sink](https://github.com/Infineon/mtb-example-psoc-edge-btstack-a2dp-sink) | - | This application showcases an A2DP Sink utilizing the AIROC Wi-Fi & Bluetooth combo chip, connected to the PSOC Edge MCU via the PSOC Edge E84... |
| [btstack-a2dp-source](https://github.com/Infineon/mtb-example-psoc-edge-btstack-a2dp-source) | - | The functionality of Bluetooth Classic Advanced Audio Distribution Profile (A2DP) Source and Audio/Video Remote Control Profile (AVRCP) on the... |
| [btstack-alert-client](https://github.com/Infineon/mtb-example-psoc-edge-btstack-alert-client) | - | Bluetooth LE Alert Notification Profile (ANP) from client side using PSOC Edge E84 Evaluation kit |
| [btstack-alert-server](https://github.com/Infineon/mtb-example-psoc-edge-btstack-alert-server) | - | Bluetooth LE Alert Notification Profile (ANP) from server side using PSOC Edge E84 Evaluation kit |
| [btstack-broadcast-sink](https://github.com/Infineon/mtb-example-psoc-edge-btstack-broadcast-sink) | - | Bluetooth LE Audio Broadcast Sink functionality with PSOC Edge E84 MCU as the Bluetooth host and AIROC CYW55513 Wi-Fi & Bluetooth combo chip as... |
| [btstack-broadcast-source](https://github.com/Infineon/mtb-example-psoc-edge-btstack-broadcast-source) | - | Bluetooth LE Audio Broadcast Source functionality with PSOC Edge E84 MCU as the Bluetooth host and AIROC CYW55513 Wi-Fi & Bluetooth combo chip as... |
| [btstack-capsense-buttons-slider](https://github.com/Infineon/mtb-example-psoc-edge-btstack-capsense-buttons-slider) | - | A Bluetooth LE GATT Server implemented using PSOC Edge E84 MCU with AIROC CYW55513 Wi-Fi & Bluetooth combo chip with a 5-segment linear slider and... |
| [btstack-cts-client](https://github.com/Infineon/mtb-example-psoc-edge-btstack-cts-client) | - | The implementation of Bluetooth LE GAP Central - GATT Server with Current Time Service (CTS) using Infineon's PSOC |
| [btstack-cts-server](https://github.com/Infineon/mtb-example-psoc-edge-btstack-cts-server) | - | The implementation of Bluetooth LE GAP Central - GATT Server with Current Time Service (CTS) using Infineon's PSOC |
| [btstack-eatt-client](https://github.com/Infineon/mtb-example-psoc-edge-btstack-eatt-client) | - | A Bluetooth Enhanced Attribute protocol (EATT) Client using the AIROC Bluetooth stack |
| [btstack-eatt-server](https://github.com/Infineon/mtb-example-psoc-edge-btstack-eatt-server) | - | A Bluetooth Enhanced ATT (EATT) Server using the AIROC Bluetooth stack |
| [btstack-ess](https://github.com/Infineon/mtb-example-psoc-edge-btstack-ess) | - | The usage of a custom Bluetooth Low Energy (LE) service called environmental sensing service (ESS) to send notifications from a peripheral device... |
| [btstack-findme](https://github.com/Infineon/mtb-example-psoc-edge-btstack-findme) | Yes | The implementation of a simple Bluetooth Immediate Alert Service (IAS)-based Find Me Profile (FMP) using the Infineon PSOC Edge MCU with AIROC... |
| [btstack-gatt-caching-client](https://github.com/Infineon/mtb-example-psoc-edge-btstack-gatt-caching-client) | - | The use of a dynamic Bluetooth Low Energy system using a caching mechanism between a Bluetooth LE Server and Bluetooth LE Client |
| [btstack-gatt-caching-server](https://github.com/Infineon/mtb-example-psoc-edge-btstack-gatt-caching-server) | - | The use of a dynamic Bluetooth Low Energy system using a custom caching mechanism between a Bluetooth LE Server and Bluetooth LE Client |
| [btstack-hello-sensor](https://github.com/Infineon/mtb-example-psoc-edge-btstack-hello-sensor) | - | The use of a custom Bluetooth Low Energy service to send notifications from a peripheral device (PSOC Edge E84 Evaluation kit) to a central device... |
| [btstack-hfp-ag](https://github.com/Infineon/mtb-example-psoc-edge-btstack-hfp-ag) | - | This application demonstrates a hands-free profile (HFP) audio gateway (AG) using the AIROC Bluetooth stack |
| [btstack-hfp-hf](https://github.com/Infineon/mtb-example-psoc-edge-btstack-hfp-hf) | - | This application demonstrates a Hands-Free profile - Hands-Free (HFP-HF) using the AIROC Bluetooth stack |
| [btstack-isoc-central](https://github.com/Infineon/mtb-example-psoc-edge-btstack-isoc-central) | - | The implementation of an Isochronous (ISOC) Central using Bluetooth Low Energy on the PSOC Edge E84 MCU with AIROC CYW55513/CYW55512 Wi-Fi &... |
| [btstack-isoc-peripheral](https://github.com/Infineon/mtb-example-psoc-edge-btstack-isoc-peripheral) | - | The implementation of an Isochronous (ISOC) Peripheral using Bluetooth Low Energy on a PSOC Edge MCU with AIROC CYW55513/CYW55512 Wi-Fi &... |
| [btstack-multi-beacon](https://github.com/Infineon/mtb-example-psoc-edge-btstack-multi-beacon) | - | The implementation of a beacon, which advertises Eddystone and iBeacon UUID data using the Infineon PSOC Edge MCU with AIROC CYW55513/CYW55512... |
| [btstack-ota](https://github.com/Infineon/mtb-example-psoc-edge-btstack-ota) | - | An over-the-air (OTA) firmware update via a Bluetooth interface using the Arm Cortex M33 CPU on Infineon's PSOC Edge MCU coupled with AIROC... |
| [btstack-periodic-adv](https://github.com/Infineon/mtb-example-psoc-edge-btstack-periodic-adv) | - | The implementation of a Bluetooth LE periodic advertiser functionality using an Arm Cortex-M33 CPU on PSOC Edge MCU coupled with AIROC... |
| [btstack-periodic-sync](https://github.com/Infineon/mtb-example-psoc-edge-btstack-periodic-sync) | - | The implementation of a Bluetooth LE periodic advertiser sync functionality using an Arm Cortex-M33 CPU on PSOC Edge MCU coupled with AIROC... |
| [btstack-peripheral-privacy](https://github.com/Infineon/mtb-example-psoc-edge-btstack-peripheral-privacy) | - | The privacy features available to you in Bluetooth 5.0 and above using PSOC Edge MCU coupled with AIROC CYW55513/CYW55512 Wi-Fi & Bluetooth combo... |
| [btstack-sensor-hub](https://github.com/Infineon/mtb-example-psoc-edge-btstack-sensor-hub) | - | Features a Bluetooth LE custom GATT Server (PSOC Edge E84/E846 MCU with AIROC CYW55513/CYW55512 Wi-Fi & Bluetooth combo chip) and the GATT client... |
| [btstack-unicast-sink](https://github.com/Infineon/mtb-example-psoc-edge-btstack-unicast-sink) | - | Bluetooth LE Audio Unicast Sink functionality with PSOC Edge E84 MCU as the Bluetooth host and AIROC CYW55513/CYW55512 Wi-Fi & Bluetooth combo... |
| [btstack-wifi-iot-gateway](https://github.com/Infineon/mtb-example-psoc-edge-btstack-wifi-iot-gateway) | - | Implementing a Bluetooth Wi-Fi IoT gateway using the MQTT client library and Bluetooth host stack on PSOC Edge MCU coupled with AIROC... |
| [btstack-wifi-onboarding](https://github.com/Infineon/mtb-example-psoc-edge-btstack-wifi-onboarding) | Yes | Uses the Arm Cortex-M33 CPU of Infineon's PSOC Edge MCU to communicate with the AIROC™ CYW55513/CYW55512 combo devices and control the Wi-Fi and... |

### Wi-Fi / Ethernet / cloud / OTA (21)

| Repo | KIT_PSE84_AI | Description |
|---|:-:|---|
| [aws-provisioning](https://github.com/Infineon/mtb-example-psoc-edge-aws-provisioning) | - | AWS Fleet Provisioning by Claim using an Arm Cortex-M33 CPU on PSOC Edge MCU |
| [azure-iot](https://github.com/Infineon/mtb-example-psoc-edge-azure-iot) | - | Connect to Azure IoT services using the Azure Software Development Kit (SDK) for Embedded C and Infineon's Wi-Fi connectivity SDK |
| [ethernet-mqtt-client](https://github.com/Infineon/mtb-example-psoc-edge-ethernet-mqtt-client) | - | The implementation of an MQTT client using the MQTT library on Infineon's PSOC Edge MCU |
| [ethernet-secure-tcp-client](https://github.com/Infineon/mtb-example-psoc-edge-ethernet-secure-tcp-client) | - | The implementation of a secure TCP client with PSOC Edge E84 MCU |
| [ethernet-secure-tcp-server](https://github.com/Infineon/mtb-example-psoc-edge-ethernet-secure-tcp-server) | - | The implementation of a secure TCP server with PSOC Edge E84 MCU |
| [ota-wifi-https](https://github.com/Infineon/mtb-example-psoc-edge-ota-wifi-https) | - | The firmware update of user application over-the-air (OTA) via the Wi-Fi interface using HTTPS/HTTP protocol, using Arm Cortex-M33 CPU on PSOC... |
| [ota-wifi-mqtt](https://github.com/Infineon/mtb-example-psoc-edge-ota-wifi-mqtt) | - | The firmware update of user application over-the-air (OTA) via the Wi-Fi interface using MQTT protocol, using Arm Cortex M33 CPU on PSOC Edge MCU... |
| [wifi-dual-core-virtual-mqtt-client](https://github.com/Infineon/mtb-example-psoc-edge-wifi-dual-core-virtual-mqtt-client) | - | Connect to an MQTT client using both the local and virtual connectivity APIs on separate cores |
| [wifi-https-client](https://github.com/Infineon/mtb-example-psoc-edge-wifi-https-client) | Yes | The implementation of a Hypertext Transfer Protocol Secure (HTTPS) Client using PSOC Edge MCU with AIROC CYW55513 Wi-Fi & Bluetooth combo chip |
| [wifi-https-server](https://github.com/Infineon/mtb-example-psoc-edge-wifi-https-server) | Yes | The implementation of a Hypertext Transfer Protocol Secure (HTTPS) Server using PSOC Edge MCU with AIROC CYW55513 Wi-Fi & Bluetooth combo chip |
| [wifi-mqtt-client](https://github.com/Infineon/mtb-example-psoc-edge-wifi-mqtt-client) | Yes | The implementation of an MQTT client using the MQTT library on PSOC Edge MCU |
| [wifi-scan](https://github.com/Infineon/mtb-example-psoc-edge-wifi-scan) | Yes | Configure different scan filters provided in the Wi-Fi Connection Manager (WCM) middleware and scan for the available Wi-Fi networks using PSOC... |
| [wifi-secure-tcp-client](https://github.com/Infineon/mtb-example-psoc-edge-wifi-secure-tcp-client) | Yes | The implementation of a secure TCP client with Infineon's PSOC Edge E84 MCU and AIROC CYW55513/CYW55512 Wi-Fi & Bluetooth combo chip |
| [wifi-secure-tcp-server](https://github.com/Infineon/mtb-example-psoc-edge-wifi-secure-tcp-server) | Yes | The implementation of a secure TCP server with Infineon's PSOC Edge E84 MCU and AIROC CYW55513/CYW55512 Wi-Fi & Bluetooth combo chip |
| [wifi-tcp-client](https://github.com/Infineon/mtb-example-psoc-edge-wifi-tcp-client) | - | The implementation of Transmission Control Protocol (TCP) client running on PSOC Edge MCU with AIROC CYW55513 Wi-Fi & Bluetooth combo chips |
| [wifi-tcp-server](https://github.com/Infineon/mtb-example-psoc-edge-wifi-tcp-server) | - | The implementation of a TCP server with PSOC Edge MCU with AIROC CYW55513/CYW55512 Wi-Fi & Bluetooth combo chips |
| [wifi-udp-client](https://github.com/Infineon/mtb-example-psoc-edge-wifi-udp-client) | - | The implementation of a UDP client running on Infineon's PSOC Edge MCU paired with AIROC CYW55513/CYW55512 Wi-Fi & Bluetooth combo chips |
| [wifi-udp-server](https://github.com/Infineon/mtb-example-psoc-edge-wifi-udp-server) | - | The implementation of a UDP server running on the PSOC Edge MCU with AIROC CYW55513/CYW55512 Wi-Fi and Bluetooth combo chips |
| [wifi-web-server](https://github.com/Infineon/mtb-example-psoc-edge-wifi-web-server) | Yes | Wi-Fi provisioning via a SoftAP and setting up a web server using the PSOC Edge MCU with AIROC CYW55513 Wi-Fi & Bluetooth combo chip |
| [wlan-lowpower](https://github.com/Infineon/mtb-example-psoc-edge-wlan-lowpower) | - | The low-power operation of a host PSOC Edge E84 MCU and a WLAN AIROC CYW55513 Wi-Fi & Bluetooth combo chip using the network activity handlers... |
| [wlan-offloads](https://github.com/Infineon/mtb-example-psoc-edge-wlan-offloads) | - | Various WLAN offloads offered by Infineon's AIROC Wi-Fi devices using the PSOC Edge MCU |

### Security / TF-M / boot (26)

| Repo | KIT_PSE84_AI | Description |
|---|:-:|---|
| [active-tamper-smartio](https://github.com/Infineon/mtb-example-psoc-edge-active-tamper-smartio) | - | An active tamper circuit using the Smart I/O feature implemented on Infineon's PSOC Edge MCU |
| [basic-secure-app](https://github.com/Infineon/mtb-example-psoc-edge-basic-secure-app) | Yes | Is designed to guide you through the project-signing process (of *proj_cm33_s*) in the application to demonstrate how to extend the root of trust... |
| [cm33-ramapp](https://github.com/Infineon/mtb-example-psoc-edge-cm33-ramapp) | - | Leverage the Alternate Serial Interface (ASF) capabilities of the Extended Boot to load and execute a CM33 RAM APP directly from SRAM |
| [crypto-aes](https://github.com/Infineon/mtb-example-psoc-edge-crypto-aes) | - | Encrypts and decrypts user input data using the AES algorithm with a 128-bit key |
| [crypto-sha](https://github.com/Infineon/mtb-example-psoc-edge-crypto-sha) | Yes | Generate a 32-byte hash value or message digest for an arbitrary user input message with the Secure hash algorithm 256 (SHA-256) using the... |
| [dfu-user-defined-commands](https://github.com/Infineon/mtb-example-psoc-edge-dfu-user-defined-commands) | - | Utilize Infineon's Device Firmware Update (DFU) middleware (MW) to send DFU user-defined commands over a serial interface, such as UART, SPI, or I2C |
| [encrypted-boot](https://github.com/Infineon/mtb-example-psoc-edge-encrypted-boot) | Yes | Image encryption, execution, and updates using EdgeProtect bootloader |
| [epc2-tfm-attestation](https://github.com/Infineon/mtb-example-psoc-edge-epc2-tfm-attestation) | - | This is a TF-M-based code example for demonstrating the initial attestation on Infineon's PSOC Edge MCU |
| [epc2-tfm-crypto](https://github.com/Infineon/mtb-example-psoc-edge-epc2-tfm-crypto) | README only* | Cryptography using Trusted Firmware-M (TF-M) on PSOC Edge MCU |
| [epc2-tfm-power-management](https://github.com/Infineon/mtb-example-psoc-edge-epc2-tfm-power-management) | - | This is a basic code example for getting started with Power management using Trusted Firmware-M (TF-M) and FreeRTOS on PSOC Edge MCU |
| [epc2-tfm](https://github.com/Infineon/mtb-example-psoc-edge-epc2-tfm) | - | This is a basic code example for getting started with TrustedFirmware-M (TF-M) on Infineon's PSOC Edge MCU |
| [epc4-tfm-attestation](https://github.com/Infineon/mtb-example-psoc-edge-epc4-tfm-attestation) | - | This is a TF-M based code example for demonstrating the Initial Attestation on PSOC Edge MCU |
| [epc4-tfm-crypto](https://github.com/Infineon/mtb-example-psoc-edge-epc4-tfm-crypto) | - | Cryptography using Trusted Firmware-M (TF-M) on PSOC Edge MCU |
| [epc4-tfm-power-management](https://github.com/Infineon/mtb-example-psoc-edge-epc4-tfm-power-management) | - | This is a basic code example for getting started with Power management using Trusted Firmware-M (TF-M) and FreeRTOS on PSOC Edge MCU |
| [epc4-tfm](https://github.com/Infineon/mtb-example-psoc-edge-epc4-tfm) | - | This is a basic code example for getting started with TrustedFirmware-M (TF-M) on Infineon's PSOC Edge MCU |
| [mbedtls-psa-crypto](https://github.com/Infineon/mtb-example-psoc-edge-mbedtls-psa-crypto) | - | Use PSA APIs from the Mbed TLS library for cryptographic operations on Infineon's PSOC Edge MCU |
| [otw-update](https://github.com/Infineon/mtb-example-psoc-edge-otw-update) | Yes | Utilize Infineon's Device Firmware Update (DFU) middleware (MW) to update firmware over a serial interface (over-the-wire (OTW)), such as UART,... |
| [psa-crypto](https://github.com/Infineon/mtb-example-psoc-edge-psa-crypto) | - | Use the PSA Crypto API for cryptographic operations on Infineon's PSOC Edge MCU |
| [secure-nonsecure-gpio](https://github.com/Infineon/mtb-example-psoc-edge-secure-nonsecure-gpio) | - | This code sample illustrates how to configure GPIOs as Secure and Non-secure for PSOC Edge MCU devices |
| [secure-power-management](https://github.com/Infineon/mtb-example-psoc-edge-secure-power-management) | - | Secure power management of Infineon's PSOC Edge devices using Infineon's secure request framework (SRF), where non-secure CM33 application... |
| [secure-smif-access](https://github.com/Infineon/mtb-example-psoc-edge-secure-smif-access) | - | Implement protection on the Serial Memory Interface (SMIF) and granting controlled access to applications for predefined, selected regions of the... |
| [sram-loading](https://github.com/Infineon/mtb-example-psoc-edge-sram-loading) | Yes | A simple application running from SRAM memory |
| [tfm-attestation](https://github.com/Infineon/mtb-example-psoc-edge-tfm-attestation) | README only* | This is a TF-M-based code example for demonstrating the initial attestation on Infineon's PSOC Edge MCU |
| [tfm-basic](https://github.com/Infineon/mtb-example-psoc-edge-tfm-basic) | - | This is a basic code example for getting started with Trusted Firmware-M (TF-M) on Infineon's PSOC Edge MCU |
| [tfm-crypto](https://github.com/Infineon/mtb-example-psoc-edge-tfm-crypto) | Yes | Cryptography using Trusted Firmware-M (TF-M) on PSOC Edge MCU |
| [tfm-power-management](https://github.com/Infineon/mtb-example-psoc-edge-tfm-power-management) | - | This is a basic code example for getting started with Power management using Trusted Firmware-M (TF-M) and FreeRTOS on PSOC Edge MCU |

### Low power (4)

| Repo | KIT_PSE84_AI | Description |
|---|:-:|---|
| [lpcomp-hibernate-wakeup](https://github.com/Infineon/mtb-example-psoc-edge-lpcomp-hibernate-wakeup) | - | The functionality of wakeup from Hibernate mode using a low-power comparator (LPComp) |
| [power-measurements](https://github.com/Infineon/mtb-example-psoc-edge-power-measurements) | - | Achieve selected power modes listed as SIDs in the PSOC Edge E84 MCU datasheet for different configurations |
| [rtc-periodic-wakeup](https://github.com/Infineon/mtb-example-psoc-edge-rtc-periodic-wakeup) | - | The process of entering into System DeepSleep and Hibernate modes, as well as the means to awaken from them using the RTC alarm |
| [switching-power-modes](https://github.com/Infineon/mtb-example-psoc-edge-switching-power-modes) | - | Transition between the following system power modes in Infineon's PSOC Edge E84 MCUs: |

### Audio peripherals (5)

| Repo | KIT_PSE84_AI | Description |
|---|:-:|---|
| [dac-sine-wave](https://github.com/Infineon/mtb-example-psoc-edge-dac-sine-wave) | - | The generation of a continuous sine wave using the Autonomous Analog DAC on an Arm Cortex-M33 CPU in a PSOC Edge MCU |
| [i2s](https://github.com/Infineon/mtb-example-psoc-edge-i2s) | - | Use the Inter-IC Sound (I2S) hardware block PSOC Edge MCU to interface with an audio codec |
| [pdm-pcm](https://github.com/Infineon/mtb-example-psoc-edge-pdm-pcm) | Yes | Use the pulse-density modulation (PDM)/pulse-code modulation (PCM) hardware block of PSOC Edge MCU with a digital microphone |
| [pdm-to-i2s](https://github.com/Infineon/mtb-example-psoc-edge-pdm-to-i2s) | - | Route pulse-density modulation (PDM) audio data to the Inter-IC Sound (I2S) interface in PSOC Edge MCU |
| [smartio-i2s](https://github.com/Infineon/mtb-example-psoc-edge-smartio-i2s) | - | Uses a SPI resource and smart I/O in PSOC Edge MCU to implement the Inter-IC Sound (I2S) controller interface (Tx only) |

### Sensors (3)

| Repo | KIT_PSE84_AI | Description |
|---|:-:|---|
| [imu-bmi270-freertos](https://github.com/Infineon/mtb-example-psoc-edge-imu-bmi270-freertos) | README only* | Interface PSOC Edge MCU with an Inertial Measurement Unit (IMU) sensor over an I2C interface within a FreeRTOS task using the BMI270 motion sensor... |
| [sensor-hub-data-acquisition](https://github.com/Infineon/mtb-example-psoc-edge-sensor-hub-data-acquisition) | - | Collect raw data from onboard sensors on a PSOC Edge E84 Evaluation Kit |
| [sensor-hub-imu](https://github.com/Infineon/mtb-example-psoc-edge-sensor-hub-imu) | Yes | Collect raw data from onboard BMI270 sensor on a PSOC Edge Kit |

### Basics / peripherals / OS / benchmarks (32)

| Repo | KIT_PSE84_AI | Description |
|---|:-:|---|
| [adc-basic](https://github.com/Infineon/mtb-example-psoc-edge-adc-basic) | - | The use of the ADC PDL driver to perform voltage measurements using Arm Cortex-M33 CPU on PSOC Edge MCU |
| [canfd](https://github.com/Infineon/mtb-example-psoc-edge-canfd) | - | Controller area network flexible data-rate (CAN FD) is a communication protocol typically used for broadcasting sensor data and control... |
| [coremark-port](https://github.com/Infineon/mtb-example-psoc-edge-coremark-port) | - | Run core benchmarking on the PSOC Edge MCU |
| [dsp-convolution](https://github.com/Infineon/mtb-example-psoc-edge-dsp-convolution) | Yes | The convolution theorem with the use of the Complex Fast Fourier Transform (FFT), complex-by-complex multiplication, and support functions, which... |
| [empty-app](https://github.com/Infineon/mtb-example-psoc-edge-empty-app) | Yes | This is a minimal starter application template for PSOC Edge MCU devices |
| [emulated-eeprom](https://github.com/Infineon/mtb-example-psoc-edge-emulated-eeprom) | Yes | Electrically Erasable Programmable Read-Only Memory (EEPROM) emulation in user non-volatile memory (NVM) of PSOC Edge MCU using `emeeprom` middleware |
| [filesystem-emfile-freertos](https://github.com/Infineon/mtb-example-psoc-edge-filesystem-emfile-freertos) | - | Implement an emFile embedded filesystem on an Arm Cortex M33 CPU using PSOC Edge MCU |
| [filesystem-littlefs-freertos](https://github.com/Infineon/mtb-example-psoc-edge-filesystem-littlefs-freertos) | Yes | Implement a Little file system (LittleFS) on an Arm Cortex M33 CPU using PSOC Edge MCU |
| [gpio-interrupt](https://github.com/Infineon/mtb-example-psoc-edge-gpio-interrupt) | Yes | Use a GPIO pin configured as an input to trigger interrupts to Arm Cortex-M33 CPU on the PSOC Edge MCU |
| [hello-world](https://github.com/Infineon/mtb-example-psoc-edge-hello-world) | Yes | A simple UART communication by printing the "Hello world" message on a terminal and blinking an LED using an Arm Cortex-M33 CPU on PSOC Edge MCU |
| [i2c-controller-ezi2c-target](https://github.com/Infineon/mtb-example-psoc-edge-i2c-controller-ezi2c-target) | - | The use of the I2C controller with an EzI2C target on Arm Cortex-M33 CPU on PSOC Edge MCU |
| [i3c-controller](https://github.com/Infineon/mtb-example-psoc-edge-i3c-controller) | - | The use of the Improved Inter-Integrated Communication (I3C) resource in controller mode in Arm Cortex-M33 CPU on PSOC Edge MCU |
| [i3c-target](https://github.com/Infineon/mtb-example-psoc-edge-i3c-target) | - | The use of the Improved Inter-Integrated Communication (I3C) resource in target mode in Arm Cortex-M33 CPU on PSOC Edge MCU |
| [ipc-pipes](https://github.com/Infineon/mtb-example-psoc-edge-ipc-pipes) | Yes | Use the inter-processor communication (IPC) driver to implement a message pipe in PSOC Edge MCU |
| [ipc-sema](https://github.com/Infineon/mtb-example-psoc-edge-ipc-sema) | - | Use the inter-processor communication (IPC) Peripheral Driver Library (PDL) driver to implement a semaphore in PSOC Edge MCU |
| [mcwdt](https://github.com/Infineon/mtb-example-psoc-edge-mcwdt) | Yes | Explains how to set up a multi-counter watchdog timer (MCWDT) resource using the MCWDT PDL driver to measure inter-event timing on the PSOC Edge... |
| [nvm-read-write](https://github.com/Infineon/mtb-example-psoc-edge-nvm-read-write) | Yes | The non-volatile memory (NVM) refers to the internal Resistive Random Access Memory (RRAM) present in the low-power domain of PSOC Edge MCU |
| [posix-freertos](https://github.com/Infineon/mtb-example-psoc-edge-posix-freertos) | - | The usage of the FreeRTOS-POSIX library for Infineon MCUs |
| [psram-xip](https://github.com/Infineon/mtb-example-psoc-edge-psram-xip) | - | Interface an external PSRAM using the serial memory interface (SMIF) in octal-SPI DDR mode in Infineon's PSOC Edge MCUs using the serial memory... |
| [pwm-dt](https://github.com/Infineon/mtb-example-psoc-edge-pwm-dt) | - | The TCPWM dead-time mode function |
| [pwm-dual-compare-capture](https://github.com/Infineon/mtb-example-psoc-edge-pwm-dual-compare-capture) | - | The generation of asymmetric PWM signals using two compare registers available in the TCPWM block of Infineon's PSOC Edge MCU device |
| [pwm-square-wave](https://github.com/Infineon/mtb-example-psoc-edge-pwm-square-wave) | Yes | Generates a square wave using the Pulse Width Modulation (PWM) driver exercised on Arm Cortex-M33 CPU of PSOC Edge MCU |
| [pwm-timer](https://github.com/Infineon/mtb-example-psoc-edge-pwm-timer) | - | Generates an interrupt every second with the TIMER driver and toggles the user LED when a timer interrupt is generated |
| [rtc-basics](https://github.com/Infineon/mtb-example-psoc-edge-rtc-basics) | Yes | The usage of the real-time clock (RTC) in Infineon MCUs |
| [serial-flash-readwrite](https://github.com/Infineon/mtb-example-psoc-edge-serial-flash-readwrite) | Yes | Interface an external Quad Serial Peripheral Interface (QSPI) NOR flash memory with the PSOC Edge MCU using the serial memory library |
| [smartio-ramping-led](https://github.com/Infineon/mtb-example-psoc-edge-smartio-ramping-led) | - | This example uses a pulse-width modulation (PWM) resource and smart I/O to implement a ramping LED, where an LED gradually cycles through... |
| [smartio-sgpio-target](https://github.com/Infineon/mtb-example-psoc-edge-smartio-sgpio-target) | - | Uses a SPI resource and smart I/O in PSOC Edge MCU to implement the serial general purpose input/output (SGPIO) target interface, which is a... |
| [spi-dma](https://github.com/Infineon/mtb-example-psoc-edge-spi-dma) | - | Utilize the Serial Peripheral Interface (SPI) in controller and target modes with Direct Memory Access (DMA) on PSOC Edge E84 MCU |
| [stepper-motor-control](https://github.com/Infineon/mtb-example-psoc-edge-stepper-motor-control) | - | Drives a 28BYJ-48 stepper motor through a ULN2003 driver board using the Arm Cortex-M55 CPU on the PSOC Edge E84 MCU |
| [tcpwm-frequency-measurement](https://github.com/Infineon/mtb-example-psoc-edge-tcpwm-frequency-measurement) | - | Measure the frequency of a periodic digital signal using the TCPWM peripheral in PSOC Edge MCU |
| [uart-transmit-receive-dma](https://github.com/Infineon/mtb-example-psoc-edge-uart-transmit-receive-dma) | Yes | The UART transmit and receive operation in Arm Cortex-M33 CPU on PSOC Edge E84 MCU using Direct Memory Access (DMA) |
| [wdt](https://github.com/Infineon/mtb-example-psoc-edge-wdt) | Yes | This example explains how to set up a watchdog timer (WDT) using the WDT PDL drivers |

### 1.5 Other PSOC Edge repos (non-example)

| Type | Repos |
|---|---|
| BSPs | [TARGET_KIT_PSE84_AI](https://github.com/Infineon/TARGET_KIT_PSE84_AI), TARGET_KIT_PSE84_EVAL_EPC2/EPC4, TARGET_KIT_PSE846_EVAL_EPC2, TARGET_KIT_PSE84_HMI; device support `mtb-dsl-pse8xxgp`, `mtb-dsl-pse8xxgo`, `mtb-dsl-pse8x6`; templates `mtb-template-pse8xxgp`, etc. |
| Boot/security | [ifx-mcuboot-pse84](https://github.com/Infineon/ifx-mcuboot-pse84), [ifx-tf-m-pse84epc2](https://github.com/Infineon/ifx-tf-m-pse84epc2), ifx-tf-m-pse84epc4, [mtb-example-edge-protect-bootloader](https://github.com/Infineon/mtb-example-edge-protect-bootloader) (MCUboot-based; ECDSA-P256 and PQC ML-DSA) |
| Testers | `mtb-tester-psoc-edge-wifi-bluetooth` (iPerf + BLE console; AI kit Yes), `mtb-tester-psoc-edge-enterprise-security` |
| Trainings | [psoc-training-edge-e8x6](https://github.com/Infineon/psoc-training-edge-e8x6) (index), `mtb-training-psoc-edge-e84-introduction`, `-e84-intro-ecosystem`, `-e84-features`, `-memory-usage`, `-graphics`, `-adv-voice-audio`, `-ml-importing-profiling`, `-security-{intro,extended-boot,edge-protect-bootloader,encryption,tfm,epc2-vs-epc4,system-design,tips-tricks}`; general: [training-modustoolbox](https://github.com/Infineon/training-modustoolbox) (index, links to the DEEPCRAFT Studio and Model Converter training manuals), [training-modustoolbox-level1-getting-started](https://github.com/Infineon/training-modustoolbox-level1-getting-started), [training-modustoolbox-level3-machine-learning](https://github.com/Infineon/training-modustoolbox-level3-machine-learning) (PSoC 6 oriented), level3-wifi, level3-bluetooth |
| ML middleware | [ml-middleware](https://github.com/Infineon/ml-middleware) (`mtb_ml_*` API, streaming validation, experimental ExecuTorch), [ml-tflite-micro](https://github.com/Infineon/ml-tflite-micro) (TFLM with CMSIS-NN/Helium + Ethos-U kernel; `COMPONENTS+=ML_TFLM` or `ML_TFLM_LESS`, `ML_INT8x8`/`ML_INT16x8`/`ML_FLOAT32`), [ml-executorch](https://github.com/Infineon/ml-executorch), `ml-inference` (deprecated) |
| DEEPCRAFT | [deepcraft-model-zoo-for-psoc](https://github.com/Infineon/deepcraft-model-zoo-for-psoc), [deepcraft-studio-accelerators](https://github.com/Infineon/deepcraft-studio-accelerators) (starter models), [deepcraft-ai-hub](https://github.com/Infineon/deepcraft-ai-hub), [tensor-streaming-protocol](https://github.com/Infineon/tensor-streaming-protocol), [deepcraft-public-unit-library](https://github.com/Infineon/deepcraft-public-unit-library), deepcraft-micropython-converter, deepcraft-micropython-data-acquisition, micropython-deepcraft-model-interface |
| MicroPython | [micropython-psoc-edge](https://github.com/Infineon/micropython-psoc-edge) (Infineon fork, now upstreamed), [mtb-micropython-psoc-edge-integration](https://github.com/Infineon/mtb-micropython-psoc-edge-integration), [micropython-psoc-edge-ai-model](https://github.com/Infineon/micropython-psoc-edge-ai-model) |
| Zephyr / Arduino | [ifx-zephyr](https://github.com/Infineon/ifx-zephyr), ifx-zephyr-sdk, ifx-zephyr-hal_infineon, [Infineon/ArduinoCore-zephyr](https://github.com/Infineon/ArduinoCore-zephyr) |
| Rust | [svd2pac](https://github.com/Infineon/svd2pac) generates the `psoc-pac-pse8x4` crate |

---

## 2. Project structure, boot and build

### 2.1 Three-project application (every PSOC Edge E84 CE)
```
<app>/
  Makefile            MTB_TYPE=APPLICATION; MTB_PROJECTS=proj_cm33_s proj_cm33_ns proj_cm55
  common.mk           TARGET=KIT_PSE84_AI, TOOLCHAIN=GCC_ARM, CONFIG=Debug,
                      COMBINE_SIGN_JSON?=configs/boot_with_extended_boot.json
  common_app.mk       finds ~/ModusToolbox/tools_* -> CY_TOOLS_DIR; CY_COMPILER_GCC_ARM_DIR override
  configs/boot_with_extended_boot.json   signer/combiner recipe (MCUboot header, relocate, merge)
  proj_cm33_s/        Secure CM33 (SPE): protection, MPC/PPC setup, NSC veneers, then jumps to NS
  proj_cm33_ns/       Non-secure CM33 (NSPE): BSP init (clocks/pins), retarget-io, enables CM55
  proj_cm55/          CM55 app (ML, graphics, audio, USB host ...), Helium, Ethos-U55
  bsps/TARGET_KIT_PSE84_AI/   (created by getlibs / project-creator) incl. design.modus, memory config
  build/project_hex/  proj_*.hex -> *_signed.hex / combined hex used by `make program`
```
- **Boot chain**: ROM boot → Secure Enclave (RoT) → **Extended Boot** (in RRAM). Extended Boot reads the BOOT pin (P17.6, pulled HIGH by default on the AI kit) and jumps to the first image in **external QSPI flash** (XIP). That image (`proj_cm33_s`) must be in **MCUboot format**: header (0x400) + trailer with hash TLV. On an unprovisioned device only the format and hash are checked. With secure boot provisioned (Edge Protect tools), the image must be signed with the OEM key.
- `proj_cm33_s` sets up protection, then launches `proj_cm33_ns`. That calls `Cy_SysEnableCM55(MXCM55, CYMEM_CM33_0_m55_nvm_START + CYBSP_MCUBOOT_HEADER_SIZE, 10)` to start the CM55. If you change the memory layout in the Memory Configurator, update `CM55_APP_BOOT_ADDR`.
- **Memory**: ITCM/DTCM (CM55), SRAM (CM33 S/NS), SoCMEM (`m55_code_secondary`, `m33_m55_shared`, `gfx_mem`; ML arena/model for U55), RRAM (`user_nvm`, reserved boot), and external QSPI 512 Mb (`m33s_nvm`, `m33_nvm`, `m55_nvm` + trailers). The 128 Mb Octal PSRAM is used by graphics/ML examples. Generated files are in `bsps/TARGET_KIT_PSE84_AI/config/GeneratedSource/cymem_*`.
- Other boot options: `sram-loading` and `cm33-ramapp` (load to SRAM through the Extended Boot ASF), `basic-secure-app` (shows how signing works), `encrypted-boot`, and Edge Protect Bootloader (OTA, swap/overwrite). OTW update needs BOOT switch P17.6 LOW.
- References: [AN235935 Getting started with PSOC Edge E8 on ModusToolbox](https://documentation.infineon.com/psocedge/docs/gvn1761931639426), [AN237849 Getting started with PSOC Edge security](https://www.infineon.com/assets/row/public/documents/30/42/infineon-an237849-getting-started-psoc-edge-security-applicationnotes-en.pdf), [PSOC Edge reference manual](https://documentation.infineon.com/psocedge/docs/rjz1750400461292), [KIT_PSE84_AI kit guide](https://documentation.infineon.com/psocedge/docs/cci1762693051052) ([PDF](https://www.infineon.com/assets/row/public/documents/30/44/infineon-kit-pse84-ai-user-guide-usermanual-en.pdf)), [kit release notes](https://www.infineon.com/assets/row/public/documents/30/44/infineon-kit-pse84-ai-release-notes-usermanual-en.pdf).

### 2.2 CLI build and flash
| Command | Purpose |
|---|---|
| `project-creator-cli --list-boards` / `--list-apps KIT_PSE84_AI` | Discover IDs |
| `project-creator-cli -b KIT_PSE84_AI -a <app-id> --user-app-name X -d <dir>` | Clone + `make getlibs` + set the BSP |
| `make getlibs` | Fetch the BSP and `deps/*.mtb` libs into `mtb_shared` (`../mtb_shared` by default) |
| `make build [-j] TOOLCHAIN=GCC_ARM\|LLVM_ARM\|ARM\|IAR CONFIG=Debug\|Release` | Builds all 3 projects, then signs and combines |
| `make program` / `make program_proj` (application level) | Build + flash over KitProg3 (OpenOCD from the Programming Tools) |
| `make qprogram` | Flash without rebuilding |
| `make bsp TARGET=KIT_PSE84_AI` / `make library-manager` | Switch or add a BSP |
| `make vscode` / `make eclipse` / `make uvision` / `make ewarm` | Export IDE projects |
| `make device-configurator`, `make ml-configurator`, `make memory-configurator` style targets | Launch configurators |
| `make get_app_info`, `make printlibs` | Diagnostics |

- **Toolchains**: GCC_ARM 14.2.1 is the default for most CEs. LLVM_ARM (19.1.5 or the Arm Toolchain for Embedded 22.1) is the **default for voice-assistant-deploy** and optional for vision. ARM 6.22 is optional. The GCC Release build of some ML CEs fails because GCC 14.2.1 does not recognize some Helium instructions in CMSIS-DSP; use Debug, or LLVM/ARM.
- Windows: run from **modus-shell** (`tools_3.9/modus-shell/Cygwin.bat`) or Git Bash. `common_app.mk` auto-discovers `~/ModusToolbox/tools_*`. Avoid OneDrive and very long paths.

### 2.3 IDEs
- **VS Code** (recommended by Infineon since MTB 3.x): `make vscode` writes `<app>.code-workspace` + `.vscode/` (launch configs for KitProg3/OpenOCD and J-Link, tasks for Build/Program). Install the "ModusToolbox Assistant" extension. Guide: [MTB VS Code user guide](https://www.infineon.com/MTBVSCodeUserGuide) (local copy: `docs_3.9/mt_vscode_user_guide.pdf`).
- **Eclipse IDE for ModusToolbox**: since 3.x this is a separate download (Infineon Developer Center). It is **not installed locally**. It has a Quick Panel with "Build Application" and "<App> Program/Debug (KitProg3_MiniProg4)". [Guide](https://www.infineon.com/MTBEclipseIDEUserGuide).
- Keil µVision (`.cprj`) and IAR (`.ipcf`) exports also exist. Note that TFLM does not support IAR.
- Dashboard: `tools_3.9/dashboard/dashboard.exe` launches Project Creator, configurators and IDE exports.

---

## 3. Machine-learning flow

### 3.1 Compute targets on the E84
| Engine | Where | Model form | Notes |
|---|---|---|---|
| **Ethos-U55-128 NPU** (400 MHz) | Driven by **CM55** | int8x8 / int16x8 TFLite compiled with **Vela** (custom `ethos-u` op + CPU fallback ops) | `NPU=U55`, `COMPONENTS+=U55`; tensor arena **must be in SoCMEM**; desktop validation is not available for U55 |
| **CM55 + Helium (MVE)** | CM55 | TFLM with CMSIS-NN (`ARM_MATH_HELIUM`) or ExecuTorch (experimental) | float32 layers fall back here |
| **CM33 + NNLite** | CM33 NS (low-power domain) | TFLM or **TFLM-less (interpreterless)** for models under ~400 KB | `NN_NPU_ENABLE` (CM33 only) |

### 3.2 Toolchain options
1. **DEEPCRAFT™ Studio** (Imagimob; v5.16 installed). This is the full pipeline: data → Graph UX labeling → training (cloud, 3,000 free compute minutes/month) → **Code generation**. Target Device can be PSOC 6 / PSOC Edge **M33/NNLite** / **M55/U55** / **M55**. You set quantization (Int8x8/Int16x8, calibration data), Vela options (tensor allocator, system config, Size or Performance optimization, memory mode, arena cache), CMSIS-DSP preprocessing (F32/Q15/Q31) and sparsity packing. The output is `model.c` + `model.h`, using the Edge API `IMAI_init/IMAI_enqueue/IMAI_dequeue`. Copy them into a CE `proj_cm55/model/` (or let Studio write straight into a linked MTB project). [Code-gen docs](https://developer.imagimob.com/deepcraft-studio/code-generation/code-gen-infineon-boards), [Edge API](https://developer.imagimob.com/deepcraft-studio/deployment/edge-api), [deploy on PSOC Edge](https://developer.imagimob.com/deepcraft-studio/deployment/deploy-models-supported-boards/deploy-model-PSOC-6-PSOC-Edge), [deploy vision](https://developer.imagimob.com/deepcraft-studio/deployment/deploy-models-supported-boards/deploy-vision-model-PSOC-Edge).
2. **DEEPCRAFT™ Model Converter** (bring your own model: `.tflite`/`.h5`/ONNX/PyTorch). It replaces the older ML Configurator flow for many CEs. Its project file is `project.byom`. It does Vela compile, quantization, "Interpreterless" or "Use ExecuTorch" options, and Validate-on-Target over UART at 1 Mbps. Install it from the Infineon Developer Center. Used by `ml-deepcraft-profiler`. [Docs](https://developer.imagimob.com/deepcraft-model-converter), [training manual](https://developer.imagimob.com/deepcraft-model-converter/training-manual), [product page](https://www.infineon.com/design-resources/embedded-software/deepcraft-edge-ai-solutions/deepcraft-model-converter).
3. **ModusToolbox Machine Learning Pack** (ML Configurator 3.x, `design.mtbml`; `make ml-configurator`). It installs to `~/ModusToolbox/packs/ModusToolbox-Machine-Learning-Pack/`. ML Pack 3.0+ added PSOC Edge targets (*CM55+U55*, *CM33+NNLite2*) and a Vela options panel. The latest is **3.3.0.2864** (2026-07-17); the current user guide requires tools 3.8+ and pack 3.3.0. Used by `ml-profiler`. Makefile variables: `NN_TYPE`, `NN_MODEL_NAME`, `NN_MODEL_FOLDER`, `NN_INFERENCE_ENGINE=tflm|tflm_less|executorch`, `NN_NPU_ENABLE`. [Pack download](https://softwaretools.infineon.com/tools/com.ifx.tb.tool.modustoolboxpackmachinelearning), [ML user guide](https://www.infineon.com/assets/row/public/documents/30/44/infineon-modustoolbox-machine-learning-user-guide-usermanual-en.pdf), [ML Configurator guide](https://www.infineon.com/assets/row/public/documents/30/44/infineon-modustoolbox-machine-learning-configurator-user-guide-usermanual-en-Z8F47171345.pdf), [MTB for ML page](https://www.infineon.com/design-resources/development-tools/sdk/modustoolbox-software/modustoolbox-machine-learning), training deck [Importing & profiling a pre-trained model on PSOC Edge](https://www.infineon.com/assets/row/public/documents/30/56/infineon-psoc-edge-importing-profiling-pre-trained-ml-model-ctw-en.pdf).
4. **Manual / upstream Arm flow**: `pip install ethos-u-vela`, then `vela --accelerator-config ethos-u55-128 --optimise Performance model_int8.tflite`. This gives `*_vela.tflite`. Convert it to a C array and run it with `ml-tflite-micro` + `ml-middleware` (`COMPONENTS+=ML_TFLM U55 ML_INT8x8`, `DEFINES+=TF_LITE_STATIC_MEMORY CY_ML_MODEL_MEM=.cy_socmem_data`). The ML Pack 3.3 Configurator also accepts Vela-processed models. Docs: [Vela (CMSIS-Ethos-U)](https://arm-software.github.io/CMSIS-Ethos-U/main/vela/index.html), [Vela source](https://gitlab.arm.com/artificial-intelligence/ethos-u/ethos-u-vela), [PyPI](https://pypi.org/project/ethos-u-vela/), [Arm blog](https://developer.arm.com/community/arm-community-blogs/b/ai-blog/posts/vela-compiler-deploy-your-nn-model-on-the-arm-ethos-u-micronpu), [TFLite Micro](https://github.com/tensorflow/tflite-micro).
5. **NVIDIA TAO**: [psoc-edge-nvidia-tao](https://github.com/Infineon/psoc-edge-nvidia-tao) gives a TFLite int8 model, which you then feed into Model Converter or Vela.

### 3.3 DEEPCRAFT Studio with the AI kit (from developer.imagimob.com)
- **Streaming firmware**: [`KIT_PSE84_AI_data_collection.zip`](https://developer.imagimob.com/deepcraft-studio/getting-started/infineon-boards/psoc-edge-e84-ai-kit). Builds from 2026-05-12 onward support **Serial + Wi-Fi**. There are two ways to flash it:
  - The web OOB page <https://osts.infineon.com/devkit>: AI Kit → *Experience Application with DEEPCRAFT Studio* (KitProg3 CMSIS-DAP over WebUSB).
  - **ModusToolbox Programmer** ≥ 3.8 (the installed ProgTools 2.0 bundles it): Programmer = KitProg3 CMSIS-DAP BULK, Board = KIT_PSE84_AI, open the hex, Connect, Program.
  - The source equivalent is the CE `ml-deepcraft-data-collection` (Tensor Streaming Protocol v2).
- **Connectors**: flash through **J1 (KitProg3)**, then move the USB cable to **J2 (USB-C device)** for streaming. J1 also serves the serial console for Wi-Fi setup (`WIFI Setup`, `WIFI start`, `set_boardname`, `passwd`). J3 is battery/external power (unpopulated by default).
- **Graph UX**: New project → Templates → Graph UX → Generic → Empty. Add sensor nodes from Node Explorer → *Boards*: Microphone (PDM/PCM, 8–48 kHz), IMU (50–400 Hz), Magnetometer, DPS pressure (8–128 Hz), SHT4x humidity, Radar. Then add a Data Track, a Predefined Labels node and an optional **Local Camera** node (PC webcam) with a Video Track to help labeling. Radar must be collected **alone**; the other sensors can run at the same time. [Data collection page](https://developer.imagimob.com/deepcraft-studio/data-preparation/data-collection/collect-data-infineon-boards/collect-data-edge-ai-kit), [Graph UX overview](https://developer.imagimob.com/deepcraft-studio/getting-started/graph-ux/graph-ux-overview), [image data without a kit](https://developer.imagimob.com/deepcraft-studio/data-preparation/data-collection/collect-data-without-kit/collect-image-data-using-graph-ux), [registering custom sensors via Protocol v2](https://developer.imagimob.com/deepcraft-studio/getting-started/tensor-streaming-protocol/registering-sensors-using-protocolv2).
- **Studio Accelerators (formerly Starter Models; open source)**: [list](https://developer.imagimob.com/deepcraft-studio/getting-started/starter-models-project-templates/starter-models), repo [deepcraft-studio-accelerators](https://github.com/Infineon/deepcraft-studio-accelerators).
  - IMU: human activity, fall detection, anomalous vibration, drill material.
  - Audio: siren, baby cry, drill material, gunshot, **keyword detection** (Google Speech Commands), chainsaw, home sounds.
  - CAPSENSE: touch.
  - Camera (YOLO): **Rock-Paper-Scissors**, termite detection.
  - The New Project dialog can also *Create ModusToolbox™ Project* directly.
- **Ready Models** (production-grade, pre-trained; [docs](https://developer.imagimob.com/deepcraft-ready-models)): Baby Cry, Cough, Snore, Siren, Gesture Classification (radar), plus Factory Alarm, Direction of Arrival and Fall Detection, which the CE lists. They are now downloaded inside Studio (New Project → Ready Model). Each project includes data, preprocessor, model and Graph UX. Deploy them with `ml-deepcraft-deploy-ready-model`. Commercial use needs a license (see §5).
- **Out-of-box demos** on the AI kit: a voice assistant on the PDM mic (wake word → LED) and radar gesture detection.
- Other links: [Install Studio](https://developer.imagimob.com/deepcraft-studio/install-download-studio), [release notes](https://developer.imagimob.com/release-notes), [Studio training manual](https://developer.imagimob.com/deepcraft-studio/training-manual), [Building Edge AI models for PSOC (PDF)](https://www.infineon.com/row/public/documents/30/59/building-edge-ai-models-for-psoc.pdf), [forum](https://community.infineon.com/t5/DEEPCRAFT/bd-p/DEEPCRAFT).

---

## 4. Other OS, frameworks and stacks

| Framework | Status for KIT_PSE84_AI | Details / links |
|---|---|---|
| **FreeRTOS** | First-class | The [`freertos`](https://github.com/Infineon/freertos) asset is used by most CEs (`COMPONENTS+=FREERTOS`). Also `freertos-posix` (`posix-freertos` CE), and TF-M + FreeRTOS CEs. |
| **Zephyr** | **Upstream board `kit_pse84_ai`** (Infineon calls it "Zephyr-Ready") | Targets: `kit_pse84_ai/pse846gps2dbzc4a/m33` (CM33-S), `/m33/ns` (TF-M + NS), `/m55` (needs `--sysbuild`; a CM33 `enable_cm55` image is built automatically). Flash with `west flash`, using the **Infineon OpenOCD** (from ModusToolbox Programming Tools: `-DOPENOCD=C:/Infineon/Tools/ModusToolboxProgtools-2.0/openocd/bin/openocd.exe`) or probe-rs. Drivers: GPIO, UART, I2C, SPI, PWM, ADC, DAC, CAN FD, I2S, PDM, RTC, SDHC, USB HS, WDT, BMI270/DPS310/SHT4x; Wi-Fi over SPI (on the m55 target), BT HCI UART. Secure boot is not on by default. Docs: [Zephyr board page](https://docs.zephyrproject.org/latest/boards/infineon/kit_pse84_ai/doc/index.html), [Infineon Zephyr page](https://www.infineon.com/design-resources/embedded-software/zephyr), downstream [ifx-zephyr](https://github.com/Infineon/ifx-zephyr). |
| **Arduino** | Preview, via the Zephyr-based core | Boards Manager URL: `https://github.com/Infineon/ArduinoCore-zephyr/releases/latest/download/package_infineon_pse84_index.json` → "Infineon PSOC Edge Boards" → *Infineon KIT-PSE84-AI*. Run *Burn Bootloader* first. Runs on the CM33-S core. Not yet supported: ADC/PWM analogRead/Write, SPI (unverified), Wi-Fi, USB, RTC. Upstream PR [arduino/ArduinoCore-zephyr#712](https://github.com/arduino/ArduinoCore-zephyr/pull/712) was opened 2026-10-22. Tutorial: [Hackster](https://www.hackster.io/Infineon_Team/psoc-edge-e84-ai-kit-and-arduino-the-ultimate-maker-combo-e8932b). The older `arduino-core-psoc6` core is PSoC 6 only. |
| **MicroPython** | **Mainline port `psoc-edge` (v1.29.0); KIT_PSE84_AI is the only board** | Working: REPL, QSPI filesystem, Pin/UART/RTC (+IRQ); Wi-Fi/BLE per the download page. Flash: `curl -sL https://raw.githubusercontent.com/micropython/micropython/master/ports/psoc-edge/tools/mp-ifx-flash.py > mp-ifx-flash.py` then `python mp-ifx-flash.py from-package --board KIT_PSE84_AI --zip-package psoc-edge-package.zip`. Use Thonny with "MicroPython (generic)". Links: [download](https://micropython.org/download/KIT_PSE84_AI/), [docs](https://docs.micropython.org/en/latest/psoc-edge/general.html), [quickref](https://docs.micropython.org/en/latest/psoc-edge/quickref.html), AI on CM55 next to MPY: [micropython-psoc-edge-ai-model](https://github.com/Infineon/micropython-psoc-edge-ai-model), [Hackster MPY on AI kit](https://www.hackster.io/Infineon_Team/micropython-on-psoc-edge-e84-ai-kit-611aed), [IMU tutorial](https://www.hackster.io/Infineon_Team/psoc-edge-e84-ai-kit-imu-513cb5), [Voice Assistant + MPY](https://www.hackster.io/Infineon_Team/psoc-edge-and-deepcraft-voice-assistant-with-micropython-86d83c). |
| **Rust** | Early / PAC only | Official preview PAC [`psoc-pac-pse8x4`](https://docs.rs/psoc-pac-pse8x4/latest/psoc_pac_pse8x4/) (v0.1.0, 2026-05, generated by Infineon's svd2pac). The [`psoc`](https://docs.rs/psoc/latest/psoc/) HAL does not cover Edge yet. There is no Embassy port. Community reference: [krabitls-rs PR #163](https://github.com/kaidokert/krabitls-rs/pull/163) (E84 crypto backend, linker layout, probe-rs runner). Target triple `thumbv8m.main-none-eabihf`. You would have to reproduce the Extended Boot MCUboot header yourself (e.g. `imgtool sign`). |
| **Edge Impulse** | **No official support found** (as of 2026-12) | Edge Impulse documents only PSoC 6 boards (CY8CKIT-062S2, 062-BLE). Workaround: export a TFLite int8 model from Edge Impulse, then run it through DEEPCRAFT Model Converter or Vela, and deploy with `ml-deepcraft-profiler` or `ml-tflite-micro`. |
| **LVGL** | Supported (LVGL **v9.5.0** asset (`lvgl.mtb`), touch drivers ft5406/ft5446/gt911/ili2511) | `gfx-lvgl-demo`, `gfx-lvgl-multiscreen-pos`. GPU: Vivante **VGLite** 2.5D (`gfx-vglite` CE, VGLite driver in the PDL graphics subsystem), DC/MIPI-DSI. |
| **Audio libs** | Supported | `audio-voice-core`, `audio-front-end` (AFE: AEC, beamforming, NS), DEEPCRAFT Audio Enhancement ([QSG](https://www.infineon.com/assets/row/public/documents/30/44/infineon-deepcraft-audio-enhancement-qsg-usermanual-en.pdf)), `audio-sw-codecs`, Sensory and Cyberon (partner manifest) for local voice. |
| **AIROC Wi-Fi** | Supported (CYW55513 over SDIO) | [`wifi-core-freertos-lwip-mbedtls`](https://github.com/Infineon/wifi-core-freertos-lwip-mbedtls) bundles WHD, lwIP, mbedTLS, [wifi-connection-manager](https://github.com/Infineon/wifi-connection-manager) and [secure-sockets](https://github.com/Infineon/secure-sockets); `whd-bsp-integration`. Enable with `CYBSP_WIFI_CAPABLE`. |
| **AIROC Bluetooth** | Supported (HCI-UART) | [`btstack`](https://github.com/Infineon/btstack) + [`btstack-integration`](https://github.com/Infineon/btstack-integration); 29 btstack CEs (only findme and wifi-onboarding are listed for the AI kit, but most are portable). Bluetooth Configurator is in `tools_3.9/bt-configurator`. |
| **Cloud** | Supported | [`mqtt`](https://github.com/Infineon/mqtt), [`aws-iot-device-sdk-port`](https://github.com/Infineon/aws-iot-device-sdk-port), `aws-iot`; CEs `wifi-mqtt-client` (AI kit Yes), `aws-provisioning` (fleet provisioning), `azure-iot`, `ota-wifi-mqtt/https` (`ota-update` lib); Avnet /IOTCONNECT demos (AWS/Azure backends, Kinesis WebRTC); Golioth partner manifest. |
| **Security** | TF-M (`ifx-tf-m-pse84epc2`), PSA Crypto, mbedTLS, Edge Protect Bootloader (MCUboot), Edge Protect Security Suite (`edgeprotecttools` CLI, Secure Policy Configurator, Edge Protect Configurator) | AI kit = EPC2 part. |

---

## 5. Licensing and accounts

| Item | Requirement |
|---|---|
| ModusToolbox tools, BSPs, CEs, middleware (GitHub) | Free. Cypress/Infineon EULA plus per-repo licenses (mostly Apache-2.0 / Infineon permissive). `make getlibs` needs no account. |
| Packs (ML Pack, CAPSENSE/Multi-Sense, Edge Protect Suite, GCC package, Eclipse IDE, Model Converter) via **ModusToolbox Setup / Infineon Developer Center (IDC)** | **Infineon account login required** (same as community.infineon.com / softwaretools.infineon.com). Fix for login problems: log in at softwaretools.infineon.com in the default browser, then press Login in Setup. ([installation guide](https://www.infineon.com/assets/row/public/documents/30/68/infineon-modustoolbox-software-installation-guide-gettingstarted-en.pdf), [KBA](https://community.infineon.com/t5/Knowledge-Base-Articles/ModusToolbox-Tools-Package-download-entrance/ta-p/842024)) |
| **DEEPCRAFT Studio** ([licensing metrics & fees](https://developer.imagimob.com/legal/licensing-metrics-and-fees)) | Development/evaluation is **free** for all MCUs, including YOLO, with 3,000 cloud compute minutes per month and community support. **Production on Infineon MCUs/NPUs is free, except YOLO.** Production use of YOLO-based vision models needs a separate paid license from Imagimob (price on request). Optional paid extras: more compute, SLA, expert services. You need an Imagimob/Infineon account to sign in and use cloud training. |
| **Ready Models** | 60-day evaluation under the [AI Model Evaluation License](https://developer.imagimob.com/legal/ai-model-evaluation-license-agreement). Commercial use needs a license from Imagimob sales. |
| **DEEPCRAFT Voice Assistant** | Cloud tool with a login; users register individually ([T&Cs](https://deepcraft-voice-assistant.infineon.com/DEEPCRAFT%E2%84%A2%20Voice%20Assistant%20Ts%20and%20Cs%20(02Sep2025).pdf)). The default "OK Infineon" model ships in the CE. |
| Sensory / Cyberon voice | Third-party licenses (evaluation libraries in CEs). |
| Arm Compiler 6 (`TOOLCHAIN=ARM`) | Needs an Arm license. GCC and LLVM are free. |

---

## 6. Local install audit (read-only, 2026-12-08)

| Component | Status | Location |
|---|---|---|
| ModusToolbox Tools Package | **3.9.0.18765** ✔ | `C:\Users\r44gh4v\ModusToolbox\tools_3.9` (project-creator, library-manager, device-/qspi-/smartio-/usbdev-/bt-configurators, dashboard, modus-shell, make, mtbgetlibs, mtbideexport, lcs-manager-cli, signcombinemkgen, memoryreport, dfuh-tool …) |
| Docs | ✔ | `ModusToolbox\docs_3.9` (mtb_user_guide.pdf, mt_vscode_user_guide.pdf, mt_ide_user_guide.pdf, Signer-combiner_user-guide.pdf …) |
| Packs | Only **CAPSENSE & Multi-Sense Pack 1.8.0** | `ModusToolbox\packs\ModusToolbox-Multi-Sense-Pack` |
| Arm GNU Toolchain (MTB package) | **14.2.1.265** ✔ | `C:\Users\r44gh4v\Infineon\Tools\mtb-gcc-arm-eabi\14.2.1\gcc` (registered with IDC; if make can't find it, set `CY_COMPILER_GCC_ARM_DIR=C:/Users/r44gh4v/Infineon/Tools/mtb-gcc-arm-eabi/14.2.1/gcc`) |
| Edge Protect Security Suite | **2.4.0.977** ✔ (needed for PSOC Edge signing and provisioning) | `C:\Users\r44gh4v\Infineon\Tools\ModusToolbox-Edge-Protect-Security-Suite-2.4.0` (edgeprotecttools, secure-policy-configurator, edge-protect-configurator) |
| ModusToolbox Programming Tools | **2.0.0.2521** ✔ (Programmer GUI, OpenOCD, fw-loader, KitProg3 FW, kit DB includes KIT_PSE84_AI) | `C:\Infineon\Tools\ModusToolboxProgtools-2.0` |
| ModusToolbox Setup | 1.8.0 ✔ | `C:\Users\r44gh4v\Infineon\ModusToolboxSetup` |
| DEEPCRAFT Studio | **5.16.7527** ✔ | `C:\Users\r44gh4v\AppData\Local\Programs\Imagimob Studio` |
| SEGGER J-Link | V9.76a ✔ | `C:\Program Files\SEGGER\JLink_V976a` |
| **ModusToolbox Machine Learning Pack** | ✘ **missing**. Install 3.3.0 via ModusToolbox Setup / IDC. Needed for `ml-profiler` and `make ml-configurator`. | (would go to `ModusToolbox\packs\ModusToolbox-Machine-Learning-Pack`) |
| **DEEPCRAFT Model Converter** | ✘ missing. Install via IDC. Needed for `ml-deepcraft-profiler` and BYOM. | |
| Eclipse IDE for ModusToolbox | ✘ not installed (optional; VS Code is installed) | |
| LLVM_ARM (Arm Toolchain for Embedded / LLVM Embedded Toolchain) | ✘ not found. Needed for **voice-assistant-deploy** (default `LLVM_ARM`) and handy for Release builds of Helium code. Available as an MTB package in Setup, or from Arm. | |
| ModusToolbox VS Code extension ("ModusToolbox Assistant") | Not verified | VS Code Marketplace |
| Python `ethos-u-vela` | Not installed (optional; the ML Pack and Model Converter bundle Vela) | `pip install ethos-u-vela` (needs Python ≥ 3.10; Python 3.14 may lack wheels, so prefer a 3.11/3.12 venv) |
| PSOC Edge device support | Comes from GitHub (`mtb-dsl-pse8xxgp`, BSP) at getlibs time. **No local pack is needed.** | |

KitProg3 firmware: the kit needs **≥ 2.80** (MTB ≥ 3.5 for the AI kit; HMI release notes say MTB ≥ 3.7). Update with `C:\Infineon\Tools\ModusToolboxProgtools-2.0\fw-loader\bin\fw-loader.exe --update-kp3`. ProgTools 2.0 ships its own `kp-firmware`.

---

## 7. Common pitfalls (community and CE READMEs)

1. **Wrong USB port**: program and debug through **J1 (KitProg3)**; DEEPCRAFT streaming uses **J2 (USB-C device)**. The USB **host** port for UVC cameras is Type-C, so use an A→C OTG adapter.
2. **Default TARGET**: CE `common.mk` defaults to `KIT_PSE84_EVAL_EPC2`. Use `--board-id KIT_PSE84_AI` (project-creator rewrites it) or edit `TARGET=KIT_PSE84_AI`. Some CEs (deploy-vision) **break if you rename the BSP** (custom BSP name), because the Makefile checks `KIT_PSE84_AI` literally.
3. **A0 silicon / "device unavailable in database"**: early kits with A0 (Version 0x11) are not supported by current tools; this has been reported on [the community forum](https://community.infineon.com/t5/PSOC-Edge/PSoC-Edge-programming-issue-missing-support-library/td-p/1264314). Retail AI kits are B0.
4. **Extended boot doesn't start the app**: the first image must have an MCUboot header (`boot_with_extended_boot.json`). If the device was provisioned for secure boot, sign with the OEM key. Check the BOOT pin P17.6 (HIGH = boot from external flash; LOW is needed for OTW/serial update).
5. **GCC Release + Helium** build errors (CMSIS-DSP): use `CONFIG=Debug` or `TOOLCHAIN=LLVM_ARM`.
6. **IAR is not supported** for TFLM-based CEs.
7. Ethos-U55: the tensor arena must be in SoCMEM, models must be int8/int16 quantized, and float layers fall back to the CM55. `tflm_less` is not supported on U55.
8. Avoid OneDrive-synced folders (a known DEEPCRAFT issue), and avoid long Windows paths with `mtb_shared`.
9. Wi-Fi streaming: the PC network profile must be *Private*, on the same subnet, and stay on one access point.

---

## 8. Learning resources
- PSOC Edge doc hub: <https://documentation.infineon.com/psocedge/docs/hgn1762692110909> (dev kits), [E84 product page](https://www.infineon.com/products/microcontroller/32-bit-psoc-arm-cortex/32-bit-psoc-edge-arm/psoc-edge-e84), [kit page](https://www.infineon.com/evaluation-board/kit-pse84-ai), [product brief](https://www.infineon.com/assets/row/public/documents/30/45/infineon-psoc-edge-e84-ai-kit-product-brief.pdf).
- [PSOC Developer Journey videos](https://www.infineon.com/product-information/psocdeveloper/develop) (MCU flow + DEEPCRAFT) and Infineon Academy, both linked from [training-modustoolbox](https://github.com/Infineon/training-modustoolbox). No dedicated, current KIT_PSE84_AI YouTube walkthrough was found; the developer-journey videos and Hackster tutorials are the best visual material.
- Hackster Infineon_Team projects (AI kit + Arduino / MicroPython / IMU / Voice Assistant), the [community offline-voice project](https://community.infineon.com/t5/Projects/Offline-voice-control-using-DEEPCRAFT-Voice-Assistant/ba-p/1170157), and the [element14 RoadTest review](https://community.element14.com/products/roadtest/rv/roadtest_reviews/1918/psoc-edge-e84-ai-kit-from-teardown-to-doomsday-cyberdeck).
- Forums: [PSOC Edge board](https://community.infineon.com/t5/PSOC-Edge/bd-p/PSOCEdge), [DEEPCRAFT](https://community.infineon.com/t5/DEEPCRAFT/bd-p/DEEPCRAFT), [ModusToolbox](https://community.infineon.com/t5/ModusToolbox/bd-p/ModusToolbox).
- Manifests used for this research: [mtb-super-manifest](https://github.com/Infineon/mtb-super-manifest), [mtb-bsp-manifest](https://github.com/Infineon/mtb-bsp-manifest), [mtb-ce-manifest](https://github.com/Infineon/mtb-ce-manifest).
