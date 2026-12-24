# 03 – Community projects built on PSOC Edge E84 (KIT_PSE84_AI and related boards)

Background research from December 2026. For current state see [HANDOFF](../../HANDOFF.md). This research includes examples for multiple kit revisions. Match the camera and board target to the hardware on your desk.

Researched 2026-12-08. Sources: Hackster search (scraped via browser before Cloudflare blocked further page loads), GitHub search (`gh search repos`), web search, element14, Infineon community, Imagimob, CNX, YouTube listings.

**Caveat:** Hackster project pages returned HTTP 403 / Cloudflare blocks, so some community Hackster entries below are described from titles and search snippets only. These are marked *(snippet only)*. Difficulty ratings are my estimates.

Legend: Radar = BGT60TR13C 60 GHz, Mics = 2x PDM MEMS, IMU = BMI270 (AI kit), Mag = BMM350, Baro = DPS368, Cam-DVP = OV7675, Cam-UVC = USB camera on J2 (USB-C host), NPU = Ethos-U55.

---

## 1. Hackster.io – community (non-Infineon) projects on PSOC Edge E84

| # | Project | Author | Sensors / features | Build stack | Difficulty |
|---|---|---|---|---|---|
| 1 | [GHOSTWIRE: A Sixth Sense for PSoC Edge City](https://www.hackster.io/ruinkeen/ghostwire-a-sixth-sense-for-psoc-edge-city-4d650b) | Ruin Keen | Cyberpunk **wrist wearable** that "senses what's behind you" using radar + sound + motion AI, on-device, "weeks on one charge" → Radar, Mics, IMU, low-power | Boss Battle entry; DEEPCRAFT likely *(snippet only)* | Advanced |
| 2 | [Cyber-Sentinel E84: AI Perimeter & Survival Guardian](https://www.hackster.io/skruglewicz/cyber-sentinel-e84-ai-perimeter-survival-guardian-a865c9) | skruglewicz (Stephen Kruglewicz) | Perimeter/intrusion guardian for Boss Battle (sensors not confirmed) | *(snippet only)* | Intermediate–Advanced |
| 3 | [QR Code Detection using PSOC Edge](https://www.hackster.io/556148/qr-code-detection-using-psoc-edge-a8124a) | Frederik Büttner, Holger | **Cam-UVC** + display; Quirc / ZBar decoding; `USBH_ISRTask` handles USB camera frames | ModusToolbox, C (non-ML CV) | Intermediate |
| 4 | [Offline Voice Control using DEEPCRAFT Voice Assistant](https://www.hackster.io/542646/offline-voice-control-using-deepcraft-voice-assistant-0a1f78) | team 542646 | Mics; custom wake word + commands; sends commands to an Arduino over UART | ModusToolbox, `mtb-example-psoc-edge-voice-assistant-deploy`, DEEPCRAFT Voice Assistant | Beginner–Intermediate |
| 5 | [Offline Voice Control – DEEPCRAFT Voice Assistant – Demo 2](https://www.hackster.io/holger/offline-voice-control-deepcraft-voice-assistant-demo-2-7d74f3) | Holger | Mics, voice commands driving hardware | DEEPCRAFT Voice Assistant | Beginner–Intermediate |
| 6 | [Sensor Robot for Radar Surface Detection](https://www.hackster.io/537665/sensor-robot-for-radar-surface-detection-71fc5c) | team 537665 | E84 is the **central unit with a 7" touch display**; PSOC Control C3 does motor control; PSOC 6 AI board does the radar surface/material classification | Multi-board; GUI on E84 | Advanced |
| 7 | [Using DEEPCRAFT Ready Models in ModusToolbox](https://www.hackster.io/clark-jarvis/using-deepcraft-ready-models-in-modustoolbox-4a054e) | Clark Jarvis | Ready models (gesture, fall, audio) | ModusToolbox + DEEPCRAFT | Beginner |

Also seen: [Generate Range-Doppler Map on DeepCraft](https://www.hackster.io/rishabh-verma/generate-range-doppler-map-on-deepcraft-8f8f63) (Rishabh Verma; radar data handling in DEEPCRAFT, board not confirmed).

### Contest: "PSOC Edge City" and "Boss Battle in the AI Arena" (Hackster x Infineon, 2026)
- [PSOC Edge City](https://events.hackster.io/infineon-psoc-edge-city) is an education programme launched around June 2026. Weeks 10–13 cover DEEPCRAFT Studio, Model Converter, Voice Assistant and Audio Enhancement.
- [Boss Battle in the AI Arena](https://www.hackster.io/contests/infineon-boss-battle) was announced around October 2026. Entrants get 8 weeks to build a "futuristic, cyberpunk" project on KIT_PSE84_AI + DEEPCRAFT that beats Infineon's reference build.
- The reference "boss" build is [Survival Sensor Box](https://www.hackster.io/Infineon_Team/survival-sensor-box-taking-on-the-psoc-edge-ai-boss-battle-9e7664) (Infineon Maker Team, Sep 2026; also on the [Infineon blog](https://community.infineon.com/t5/Blogs/Survival-Sensor-Box-Taking-on-the-PSOC-Edge-AI-Boss-Battle/ba-p/1268593)):
  - Siren **direction-of-arrival** from the stereo PDM mics (16 kHz). The DEEPCRAFT model outputs 8 × 45° sectors + noise/unlabeled.
  - Wi-Fi scan plus **Wi-Fi direction finding**: it combines RSSI with IMU heading and guides the user with LEDs.
  - Environmental monitoring (baro), motion/vibration tracking.
  - Mostly MicroPython on the CM33, with the CM55 running the DEEPCRAFT model. NeoPixel output.
  - It does **not** use the radar or camera, so a vision- or radar-based entry would set itself apart.
- Known entries so far are GHOSTWIRE and Cyber-Sentinel E84. The submissions page was blocked, so the full list is unknown.

## 2. Hackster.io – Infineon_Team tutorials/projects (official, but good templates)
- [PSOC Edge AI Kit & Microphone](https://www.hackster.io/Infineon_Team/psoc-edge-ai-kit-microphone-2f4b32), [& IMU](https://www.hackster.io/Infineon_Team/psoc-edge-e84-ai-kit-imu-513cb5), [& Barometric Pressure](https://www.hackster.io/Infineon_Team/psoc-edge-e84-ai-kit-barometric-pressure-sensor-1b1e18): MicroPython sensor basics.
- [MicroPython on PSOC Edge E84 AI Kit](https://www.hackster.io/Infineon_Team/micropython-on-psoc-edge-e84-ai-kit-611aed) and [Edge AI Made Easy with DEEPCRAFT & MicroPython I](https://www.hackster.io/Infineon_Team/edge-ai-made-easy-with-deepcraft-micropython-part-i-657848) / [II](https://www.hackster.io/Infineon_Team/edge-ai-made-easy-with-deepcraft-micropython-part-ii-fa5edf).
- [DEEPCRAFT Voice Assistant with MicroPython](https://www.hackster.io/Infineon_Team/psoc-edge-and-deepcraft-voice-assistant-with-micropython-86d83c) (Jul 2026).
- [Low-latency voice control with PSOC Edge & Home Assistant](https://www.hackster.io/Infineon_Team/low-latency-voice-control-with-psoc-edge-home-assistant-7eb539): Wi-Fi + voice.
- [AI Baby Cry Detector with Home Assistant](https://www.hackster.io/Infineon_Team/ai-baby-cry-detector-with-home-assistant-integration-05576f).
- [ROS 2 with Two PSOC Edge E84 AI Kits](https://www.hackster.io/Infineon_Team/ros-2-with-two-infineon-psoc-edge-e84-ai-kits-3d8366) (micro-ROS over Wi-Fi).
- [Wi-Fi Tracked Vehicle](https://www.hackster.io/Infineon_Team/wi-fi-tracked-vehicle-with-psoc-and-micropython-d07773): E84 as motor controller with a TLE94112 shield, PSOC 6 AI kit as joystick, UDP over a soft-AP.
- [Board-to-Board Wi-Fi with MicroPython](https://www.hackster.io/Infineon_Team/board-to-board-wifi-communication-with-micropython-on-psoc-044bc4).
- [PSOC Edge E84 AI Kit and Arduino](https://www.hackster.io/Infineon_Team/psoc-edge-e84-ai-kit-and-arduino-the-ultimate-maker-combo-e8932b): **Arduino core now supports KIT_PSE84_AI** (late 2026).
- [Chessgame 2.0 (self-moving chessboard, Stockfish)](https://www.hackster.io/Infineon_Team/chessgame-2-0-play-stockfish-on-a-self-moving-chessboard-3e5831): appears in PSOC Edge searches. It is not confirmed whether the E84 is the main MCU.

## 3. GitHub – non-Infineon repos (KIT_PSE84_AI / EVAL / HMI / Edgi-Talk)

### KIT_PSE84_AI
| Repo | What it is | Sensors | Stack | Difficulty |
|---|---|---|---|---|
| [Mouser-Electronics/Edge_AI_Baby_Monitor_with_60GHz_Radar_and_Cry_Detection](https://github.com/Mouser-Electronics/Edge_AI_Baby_Monitor_with_60GHz_Radar_and_Cry_Detection) (write-up on [ElectronicsForU](https://www.electronicsforu.com/special/edge-ai-baby-monitor-with-60ghz-radar-and-cry-detection)) | Display UI, live camera preview, radar motion, audio playback, cry classification | Radar, Mics, **Cam-UVC** (emUSB-Host UVC, YUYV→RGB565), DSI display, speaker | ModusToolbox, LVGL (PSOC_Edge_Graphics_LVGL_Demo v2.3.0), DEEPCRAFT | Advanced |
| [Jifsopeon/kit_pse84_ai_iaq](https://github.com/Jifsopeon/kit_pse84_ai_iaq) / [Rutronik-Singapore/Multimodal-Smoking-Detector](https://github.com/Rutronik-Singapore/Multimodal-Smoking-Detector) | Smoking detector. A SEN66 decision tree runs on the CM33, and a camera object detector for smoking gestures runs on the CM55. BLE stream to a .NET MAUI app | External SEN66, Radar (presence/distance), **Cam-UVC**, display, BLE | ModusToolbox, multi-core, BLE | Advanced |
| [RutronikSystemSolutions/kit_pse84_ai_ml_yolo](https://github.com/RutronikSystemSolutions/kit_pse84_ai_ml_yolo) | YOLO digit reader for a **water meter** + PC GUI | **Cam-DVP (OV7675)**, NPU | ModusToolbox, TFLM | Intermediate–Advanced |
| [RutronikSystemSolutions/kit_pse84_ai_sensor_wifi_streaming](https://github.com/RutronikSystemSolutions/kit_pse84_ai_sensor_wifi_streaming) (+ `_usb_streaming`) | Streams OV7675 video + raw radar over Wi-Fi/USB to a C# GUI, with a Python script that syncs radar to video for labelling | **Cam-DVP**, Radar, Wi-Fi | ModusToolbox, C#, Python | Intermediate |
| [Rutronik radar-gesture + keyword AI control demo](https://www.rutronik.com/article/ai-on-the-edge-rutronik-system-solutions-develops-demo-for-ai-control-with-radar-based-gesture-control-using-infineons-psoctm-edge-e84) | Radar gestures + KWS fused for appliance control | Radar, Mics | DEEPCRAFT | Intermediate |
| [avnet-iotconnect/avnet-iotc-mtb-psoc-edge-rm](https://github.com/avnet-iotconnect/avnet-iotc-mtb-psoc-edge-rm), [-baby-monitor](https://github.com/avnet-iotconnect/avnet-iotc-mtb-psoc-edge-baby-monitor), [-motion](https://github.com/avnet-iotconnect/avnet-iotc-mtb-psoc-edge-motion) | Ready Models (cry, cough, alarm, siren, radar gesture, IMU fall) → /IOTCONNECT cloud. The CM55 infers and the CM33 publishes | Mics, Radar, IMU, Wi-Fi | ModusToolbox, DEEPCRAFT, MQTT cloud | Beginner–Intermediate |
| [Franzxyw/psoc-edge-siren-direction-classifier](https://github.com/Franzxyw/psoc-edge-siren-direction-classifier), [dari089/hackatom](https://github.com/dari089/hackatom), [csantiagorivera/LSA-96-Final-Model](https://github.com/csantiagorivera/LSA-96-Final-Model) | Siren direction / emergency-vehicle classifiers (EESTech Challenge 2026 Munich, hackathons). Conv1D on the 2 mics, majority-vote stabiliser | Mics, NPU | DEEPCRAFT + ModusToolbox | Intermediate |
| [andhieSetyabudi/PSE84_AI_Radar_presence](https://github.com/andhieSetyabudi/PSE84_AI_Radar_presence) | Macro/micro presence, printed to UART | Radar | ModusToolbox (classic DSP, no ML) | Intermediate |
| [wind-apprentice/psoc_edge_radar_fft](https://github.com/wind-apprentice/psoc_edge_radar_fft) | Raw radar IF → range-FFT spectrum CSV | Radar, Helium DSP | ModusToolbox, sensor-dsp | Intermediate |
| [legalstark/psoc-e84-ai-kit-rtthread](https://github.com/legalstark/psoc-e84-ai-kit-rtthread) | Community **RT-Thread** dual-core port: LVGL 9.2 launcher on a Waveshare 5" DSI, Wi-Fi, NPU person-detect benchmark, **J2 UVC camera preview** | Cam-UVC, DSI, Wi-Fi, NPU | RT-Thread, LVGL, VG-Lite | Advanced |
| [acabtech/PSE84_all](https://github.com/acabtech/PSE84_all) | "Enable every board component" bring-up template | All | ModusToolbox | Intermediate |
| [tesaiot/*](https://github.com/tesaiot/automated-firmware-skills), [AIC BentoClaw](https://github.com/Advance-Innovation-Centre-AIC/TESAIoT_KIT_PSE84_AI-Game-BentoClaw) | Thai TESAIoT dev kit (AI kit on QWA309 base board): SDK, Claude Code skills, and an **AI claw-machine game console** firmware | — | ModusToolbox + MicroPython | — |
| [shinjuyeop/Infineon](https://github.com/shinjuyeop/Infineon) | Terrain classification HIL for a Unitree G1 humanoid (MuJoCo sim → INT8 model on the kit) | IMU (virtual) | ModusToolbox, HIL | Advanced |
| [chileong/PSOC_Edge_DEEPCRAFT_Audio_Enhancement_KIT_PSE84_AI](https://github.com/chileong/PSOC_Edge_DEEPCRAFT_Audio_Enhancement_KIT_PSE84_AI) | Audio enhancement (noise suppression / beamforming) | Mics | DEEPCRAFT Audio Enhancement | Intermediate |
| [mattytrentini/build-micropython-psoc-edge-docker](https://github.com/mattytrentini/build-micropython-psoc-edge-docker) | MicroPython port build container | — | MicroPython | — |

### KIT_PSE84_EVAL / HMI / other E84 boards
- [divyanshmishra1/psoc-edge-smart-room-assistant](https://github.com/divyanshmishra1/psoc-edge-smart-room-assistant): meeting-room node with MQTT, voice commands, booking sync and sensors (EVAL, Wi-Fi 6).
- [lenzhao/DigitalFrame](https://github.com/lenzhao/DigitalFrame): digital photo frame on EVAL (skeleton only).
- [anthonyly23/MTB-LVGL_Ebike](https://github.com/anthonyly23/MTB-LVGL_Ebike) (LVGL e-bike dashboard), [arvi-kris-cy/hmi_thermostat](https://github.com/arvi-kris-cy/hmi_thermostat) (HMI kit thermostat), [nitikorn20/psoc-edge-lvgl-capsense](https://github.com/nitikorn20/psoc-edge-lvgl-capsense).
- [sjcbulldog/edgebasic](https://github.com/sjcbulldog/edgebasic): a BASIC interpreter on the EVAL kit.
- [andhieSetyabudi/LPC_vocoder_psoc_edge](https://github.com/andhieSetyabudi/LPC_vocoder_psoc_edge): LPC vocoder (voice-changer DSP).
- [Yuliawis/PSOC_Edge_Noise_Detection](https://github.com/Yuliawis/PSOC_Edge_Noise_Detection), [Yuliawis/PSOC_Edge_Motor_Control](https://github.com/Yuliawis/PSOC_Edge_Motor_Control), [fanfare-ff/PSOC-Edge-Mega](https://github.com/fanfare-ff/PSOC-Edge-Mega) (custom Arduino Mega-format E84 board), [HalloYang06/PSOC_E84_robot](https://github.com/HalloYang06/PSOC_E84_robot) (rehab robotic arm with E84 + NanoPi ROS).

### Edgi-Talk (RT-Thread x Infineon E84 handheld, [Crowd Supply](https://www.crowdsupply.com/rt-thread/edgi-talk), [CNX](https://www.cnx-software.com/2025/12/05/edgi-talk-machine-learning-platform-features-infineon-psoc-edge-e84-soc/), [Hackster news](https://www.hackster.io/news/talk-to-the-hand-held-34f48eb27f28))
A large Chinese student/competition ecosystem (2026 RT-Thread embedded contest, Edgi-Talk track). The ideas port well to the AI kit:
- YOLOv5 **eye-closure / drowsiness** detection ([zhanghf170-dotcom](https://github.com/zhanghf170-dotcom/PSOC-EDGI-TALK)); **PCB defect detection** with YOLO26n ([lcd955](https://github.com/lcd955/PCB_defect_detection)); smoke/fire detection + voiceprint ID ([ddyy891](https://github.com/ddyy891/Edgi_Talk_DualCore_Project)).
- Cough detection and a child cough-rehab cloud ([zmk740](https://github.com/zmk740/edgi-talk), [wangxinxian520-lgtm](https://github.com/wangxinxian520-lgtm/edgi-talk-cough-cloud)); environmental-sound alert system ([p32qc3](https://github.com/p32qc3/Edgi-Talk)); **insect sound classifier with Edge Impulse** ([CoreBoxer](https://github.com/CoreBoxer/Edgi_Talk_M55_Insect_Detector)). This is the only Edge Impulse use found on E84.
- Fall monitor ([lixacm](https://github.com/lixacm/Edgi-Talk-Fall-Monitor)), IMU gesture (circle/wave) ([ryan-jameson](https://github.com/ryan-jameson/Edgi-Talk-IMU-AI)), LoRa gateway ([lixacm](https://github.com/lixacm/Edgi-Talk-LoRa-Gateway)).
- Vision-guided desk-organising robot arm with RoArm-M2 ([baiyucity](https://github.com/baiyucity/edgitalk-roarm-desktop-organizer)); desktop "Watcher" visual monitor ([yidianyiko](https://github.com/yidianyiko/edgi-talk-watcher)); WALL-E voice companion robot ([LOW6666](https://github.com/LOW6666/ZhiBan-WallE)); CareBot ([YuujinT](https://github.com/YuujinT/CareBot_on_EdgiTalk)).
- Smart kitchen range-hood panel, smart-home panels ([ARongvv](https://github.com/ARongvv/edgi_smart_home)), PocketJS rhythm game ([1024971823](https://github.com/1024971823/PocketJS_for_Edgi-Talk)).
- E84 health monitor: PPG/SpO2/ECG/HRV + LVGL + web dashboard ([chijinhao520](https://github.com/chijinhao520/psoc-edge-health-monitor)); predictive-maintenance inspection cluster with vibration + sound + temperature fusion ([04-22](https://github.com/04-22/psoc-edge-inspection-cluster), [devinhuang2001/EdgeDoctor-RT](https://github.com/devinhuang2001/EdgeDoctor-RT)); multimodal smart lighting with KWS + PIR/ALS ([Arcues397](https://github.com/Arcues397/psoc-edge-multimodal-light)).

## 4. Reviews, videos, trade-show demos
- **element14 RoadTest** (5 testers, reviews due June 2026):
  - [From Teardown to Doomsday Cyberdeck](https://community.element14.com/products/roadtest/rv/roadtest_reviews/1918/psoc-edge-e84-ai-kit-from-teardown-to-doomsday-cyberdeck) by giemme2009 turns the kit into a solar-powered, off-grid edge-AI cyberdeck (no PC, wall power or network). It also tests the factory radar gestures (push/swipe at about 60 cm).
  - "Supporting Sustainable STEAM Projects with Edge AI" by alfadar is an education angle.
- **YouTube:**
  - [DEEPCRAFT, gesture & audio ML on Ethos-U55, IMU, 60 GHz radar](https://www.youtube.com/watch?v=5uy4C2Dn14o)
  - [Engineering Bench Talk (Ricky Flores)](https://www.youtube.com/watch?v=nLxIMg6sSWE)
  - [Future Electronics overview](https://www.youtube.com/watch?v=bn9kWvEKi28)
  - [Unboxing](https://www.youtube.com/watch?v=NDuJdH8PLMU)
  - Infineon "Rock-paper-scissors detection showcase" (Feb 2026)
- **embedded world 2026:**
  - Infineon showed a PSOC Edge carousel HMI and a smart thermostat on the HMI kit.
  - [Future Electronics](https://content.futureelectronics.com/embedded-world-2026/) showed face detection + pose (rock-paper-scissors), AI siren detection, and radar-gesture climate control.
  - Hitex showed Face ID.
  - Qt showed a DEEPCRAFT-integrated carousel.
- **Embedded World North America 2026:** on-device **6.5M-param language model (Nexus Ember) + 16M-param FastConformer streaming STT** running on PSOC Edge ([ComSoc blog](https://techblog.comsoc.org/2026/11/03/infineon-psoc-mcus-expand-tinyml-into-a-broader-range-of-edge-ai-applications/)).
- **DEEPCRAFT Ready Models available on E84** ([deploy-ready-model](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-deploy-ready-model)): cough, factory alarm, baby cry, siren, sound direction-of-arrival, radar gesture, IMU fall. Radar presence exists only as a commercial Ready Model, not as a free Accelerator.

## 5. USB (UVC) camera vs OV7675 DVP camera
Newer kits ship a 0.3 MP **USB UVC camera** on J2 (USB-C host, 320×240 YUYV at about 30 fps). The kit guide says the OV7675 DVP module is no longer supplied.
- **Cam-UVC users:**
  - Mouser baby monitor
  - Jifsopeon / Rutronik-SG smoking detector
  - QR Code Detection (Hackster)
  - legalstark RT-Thread port
  - Infineon CEs: face-id, deepcraft-deploy-vision (hand gesture), rock-paper-scissors, aihub-deploy-vision. AI Hub vision also lists the Logitech C920.
- **OV7675 DVP users:** Rutronik YOLO water-meter reader, Rutronik Wi-Fi/USB radar+camera streaming. Older-kit owners only.
- **Takeaway:** the community has standardised on UVC. A project that uses a better UVC webcam (C920, 2 MP OS02F10) is low-risk because the AI Hub example already supports them.

## 6. Patterns

**Popular (saturated):**
1. **Audio classification and voice control** is the most common category: Voice Assistant wake word + commands, baby cry, siren detection and direction, cough, Home Assistant voice. The Ready Models make it easy.
2. **Siren direction-of-arrival** is everywhere: the boss project, the EESTech challenge and hackathons.
3. **Cloud dashboards** (Avnet IoTConnect, Home Assistant, MQTT).
4. **LVGL HMIs** (thermostat, e-bike, launchers), mostly on the EVAL/HMI kits or Edgi-Talk.
5. **Factory radar gestures** demoed in reviews, but rarely extended.

**Underexplored (opportunities):**
- **Radar beyond gestures:** only raw FFT and classic presence repos exist. Nobody has built vital signs (breathing/heart rate), radar fall detection (all fall detection uses the IMU), people counting, sleep tracking, radar-camera fusion for privacy, or custom DEEPCRAFT radar models.
- **Magnetometer (BMM350):** no uses found at all (compass, metal or vehicle detection, AR heading).
- **Barometer:** used only in tutorials and the boss box. Floor/altitude tracking and weather prediction are open.
- **IMU custom models:** fall detection and activity recognition exist as Ready Models. Custom gesture "air-writing", sports form or tool-usage models are rare on the AI kit (more common on Edgi-Talk).
- **NPU-heavy vision:** a handful of projects (YOLO water meter, smoking gestures, QR, face-id CE). There is no pose-driven fitness coach, no OCR/vision-language, and no multi-model pipelines. The on-device LLM/STT demo from Infineon has no community follow-up.
- **BLE:** used only once (smoking detector to a phone app). BLE beacons/mesh, BLE HID (radar gesture → BLE keyboard/media remote), or phone companion apps are wide open.
- **Wi-Fi direction-finding / RF sensing:** only the boss project.
- **Dual-core low-power design** (CM33 + NNLite always-on, waking the CM55/U55): only GHOSTWIRE claims weeks of battery life.
- **Multi-sensor fusion** (radar + audio + camera) appears only in the Mouser baby monitor and the smoking detector.
- **Edge Impulse:** essentially absent (one Edgi-Talk audio project). It would be a novel how-to for the AI kit.
- **Arduino core** support is brand new (late 2026), so Arduino-library-based builds on KIT_PSE84_AI are unexplored.

**Least-used onboard features (ranked):** Magnetometer < BLE < Barometer < Radar (beyond the stock gesture demo) < camera with custom-trained models < NPU running non-DEEPCRAFT models. Mics and IMU are the most used.

## 7. Portable ideas from comparable Ethos-U55 / edge-vision boards
From Grove Vision AI V2 (Himax WE2 + Ethos-U55), Nicla Vision and Alif Ensemble ecosystems on Hackster:
- Wildlife and bird-feeder cameras that log species (e.g. a dual-camera hummingbird catcher). On the AI kit: UVC cam + NPU + Wi-Fi upload.
- Pan/tilt object-tracking camera with servos on the Arduino headers.
- PPE/helmet detector, fire/smoke detector robot.
- Pet/person-presence doorbell with a low-power trigger. On the AI kit, radar presence wakes the camera instead of a PIR.
- Gesture-controlled games (AI Fruit Ninja, rock-paper-scissors), pose-to-3D stickman streaming.
- Water-/gas-meter OCR (already done once by Rutronik on OV7675; could be redone with UVC + Wi-Fi).
