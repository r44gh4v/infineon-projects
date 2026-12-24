# Project ideas for 7× PSOC Edge E84 AI Kits

Legend
- **Sensors:** 📡 radar (60 GHz FMCW) · 🎙 2× PDM mics · 🧭 IMU · 🧲 magnetometer · 🌡 pressure/humidity · 📷 USB camera · 📶 Wi-Fi · 🔵 BLE · 🔌 USB device on J2 · 🖥 DSI display (to buy)
- **Difficulty:** ★ weekend · ★★ 1–2 weeks · ★★★ a month+ · ★★★★ "this is a thesis"
- **Novelty:** 🆕 = nobody has published this on PSOC Edge (per [research/03](research/03-community-projects.md)). The least-used features so far are the magnetometer, BLE, barometer, radar beyond gestures, custom vision models and low-power design.

Why this board is good at things: four kinds of sensing on one board (radar, stereo audio, 9-axis motion, environment), a real NPU (Ethos-U55, ~100 GOPS), a low-power second core, Wi-Fi 6 + BT 5.4, and USB host for a camera, all for about $65. Its weak spots: no MIPI camera, 0.3 MP stock camera (~10 FPS whole-app vision), 1.8 V I/O, no headers fitted, and no speaker fitted.

---

## 🏆 Top picks (start here)

| # | Project | Why |
|---|---|---|
| 1 | **Acoustic Triangulation Net** (M1) | Uses all 7 kits, is genuinely hard and novel, and makes a spectacular demo |
| 2 | **Contactless Vital-Signs Radar** (I1) | 🆕 Radar beyond gestures, with real-world value. Nobody has done it on this kit |
| 3 | **Radar Speed Gun** (F1) | ★★, instantly fun, teaches FMCW/Doppler properly |
| 4 | **Gesture → BLE Media Remote** (F2) | ★★ 🆕, combines factory radar gestures with unused BLE HID; you'll actually use it |
| 5 | **Predictive-Maintenance Node** (I3) | The classic industrial edge-AI portfolio piece, end to end: data → model → MQTT |
| 6 | **Cheating Rock-Paper-Scissors Robot** (F6) | Pure comedy, and the vision example nearly exists already |

---

## 🛰 M. Multi-kit projects (you have 7, so use them)

### M1. Acoustic Triangulation Net 🆕 ★★★★
Place 7 kits around a room, yard or field. Each listens with its stereo mics and classifies events on the NPU (clap, glass break, drone, gunshot-like bang, dog bark). It timestamps the onset to sub-millisecond accuracy, using Wi-Fi time sync (PTP-style ping exchange, or one kit emitting an ultrasonic chirp as a reference). A laptop solves time-difference-of-arrival and plots *where* the sound happened on a live map.
- 🎙📶 · CM55: classifier + onset detector · CM33: networking · Python hub with a TDOA solver.
- Stretch: also estimate direction on each node from its 2 mics (27 mm spacing) and fuse the bearings.

### M2. Whole-Home Radar Occupancy Mesh 🆕 ★★★
One kit per room. Radar presence (`xensiv-radar-presence`) gives macro and micro motion (micro motion catches someone sitting still or sleeping). Kits publish over MQTT to Home Assistant: per-room people present, a heatmap, "last seen", lights that turn off only when the room is truly empty. No cameras, privacy-friendly.
- 📡📶 · Low-power design: presence detection on the CM33 while the CM55 stays off.

### M3. Distributed Seismograph / Building-Health Network 🆕 ★★★
Put kits on different floors and walls. IMU at 400–1600 Hz plus barometer (which floor, ±1 m). Detect footsteps, door slams, washing-machine resonance, trucks passing, earthquakes. Wave arrival times across floors show propagation speed.
- 🧭🌡📶 · Includes anomaly detection on each node.

### M4. Swarm Orchestra ★★
Each kit is an instrument. Radar distance controls pitch and hand velocity controls volume (theremin), IMU tilt controls filters, and a tap on the board is a drum hit. Every kit enumerates as a **USB-MIDI** device on J2 (emUSB-Device) or sends OSC over Wi-Fi to a laptop DAW. Seven players, one band.
- 📡🧭🔌📶

### M5. Federated Learning Classroom 🆕 ★★★★
Each kit learns a local anomaly model (e.g. the "normal" sound of its own fan or room) with on-device fine-tuning of the last layer. Kits share only weights; a hub averages them and redistributes. This shows how privacy-preserving distributed AI works.

### M6. Laser-Tag-Without-Lasers ★★★
Players wear kits. You "shoot" by pointing (IMU heading + magnetometer bearing) and triggering a gesture. Hits resolve from relative bearings and BLE RSSI distance. Radar senses someone sneaking up behind you ("spidey sense" vibration on a small motor via J5).

### M7. Indoor Positioning with Magnetic Fingerprints 🆕 ★★★
Buildings have unique magnetic "fingerprints" from their steel structure. Walk a kit around to map the BMM350 field plus BLE beacons (the other 6 kits act as beacons), then locate yourself indoors without GPS. The magnetometer is the least-used sensor on this board.

---

## 🏭 I. Industrial / formal / research

### I1. Contactless Vital-Signs Monitor 🆕 ★★★
60 GHz FMCW picks up millimetre chest movement. Phase-track the range bin of the chest to get **breathing rate** (easy) and **heart rate** (hard: band-pass filtering and harmonic rejection). Helium DSP on the CM55. Output over BLE to a phone, or MQTT. Use cases: sleep monitoring, driver drowsiness, neonatal monitoring (research only).
- 📡🔵📶 · Validate against a phone camera PPG app or a chest strap.

### I2. Privacy-Preserving Radar Fall Detector ★★★ 🆕
Bathrooms can't have cameras. Train a DEEPCRAFT model on radar range-Doppler maps for fall, sit, lie and walk. Every published fall detector on this kit uses a worn IMU; this one needs nothing worn. Raise an alert via MQTT / Telegram bot.

### I3. Predictive-Maintenance Node ★★
Mount it on a motor, fan, pump or 3D printer. Record "healthy" IMU vibration (FFT features) plus sound. Train an **autoencoder anomaly detector** (DEEPCRAFT has an "anomalous vibration" accelerator), deploy it on the NPU, and publish a health score and alerts via MQTT to a Grafana dashboard. Add the barometer/humidity as an environmental context channel.

### I4. Analog Gauge & Meter Reader ★★★
Point the USB camera at a pressure gauge, water meter or 7-segment display. Detect the needle or digits (YOLO on the NPU, plus geometry for needle angle), read the value, and send it over MQTT. Retrofits old factories without rewiring. (Rutronik did a water meter with the old DVP camera; do it with USB camera + Wi-Fi + dashboard.)

### I5. PPE Compliance Gate ★★★
Radar presence wakes the system; the camera checks for helmet/vest/goggles with a custom YOLO model; the gate LED shows green or red, and events are logged (no images stored, so privacy-friendly). Low-power: the camera is only on when someone approaches.

### I6. Compressed-Air Leak Hunter ★★ 🆕
Leaks hiss in high frequencies. Handheld mode: stereo mics with a spectrum classifier, and the RGB LED turns redder as you get closer. Fixed mode: a leak alarm per zone.

### I7. Cleanroom / Lab Environment Sentinel ★★ 🆕
Pressure, humidity and temperature at 10 Hz. Detect **door opening from the pressure pulse** (rooms with HVAC over-pressure show a measurable step), count door events, alarm on humidity drift. Radar counts people present. Writes signed logs (crypto engine + TF-M) for audit trails.

### I8. Secure Edge Node Reference Design ★★★
Build a formal "security showcase":
- TF-M secure partition
- Encrypted boot
- MCUboot OTA with signed images (Edge Protect Bootloader)
- mTLS MQTT to AWS IoT
- Device attestation

⚠️ Use one dedicated kit. Provisioning/life-cycle steps are irreversible.

### I9. Drill / Tool Material Classifier ★★
Clip a kit to a power drill. IMU + audio tell you what you're drilling into (wood, metal, concrete). A DEEPCRAFT accelerator exists as a starting point; extend it with a magnetometer channel for metal detection. It's a fun classifier, not a safety device: never rely on it to find live cables.

### I10. Tiny On-Device Language Interface ★★★★
Infineon demoed a 6.5M-parameter language model plus a streaming speech-to-text model on PSOC Edge (Embedded World NA 2026); nobody has followed up. Goal: ask the board questions by voice offline ("what's the humidity?", "when did someone last enter?") with a constrained intent model plus templated answers over UART or a display.

### I11. Radar-Based People Counter for Doorways 🆕 ★★★
Mount it over a door, point the radar down, and track direction of passage to get in/out counts. Retail and library occupancy without cameras.

---

## 🎉 F. Fun / quirky / hobby

### F1. Radar Speed Gun ★★
FMCW Doppler gives the speed of a thrown ball, a car passing the window, your sprint, or a fan blade (with care). Show it on the serial console or a DSI display, or announce "**87 km/h!**" through a PC via USB audio.

### F2. Gesture → BLE Media Remote / Presentation Clicker 🆕 ★★
Radar swipe left/right gives the previous/next slide or track, push gives play/pause. The board presents itself as a **BLE HID keyboard** to your laptop or phone, so it works with Spotify, PowerPoint and YouTube. The factory gesture model already exists; the BLE HID part is the novel work.

### F3. Radar Theremin / Air Piano ★★
Hand distance controls pitch and hand speed controls vibrato, sent as USB-MIDI on J2 to any DAW. Pairs with M4.

### F4. Secret-Knock Lock ★★
Mic or IMU on a door learns your knock rhythm (DTW, or a tiny model). The correct knock unlocks: drive a servo or relay via J5 (1.8 V, so use a level shifter or MOSFET).

### F5. Spell-Casting Wand ★★
The kit is the wand. Train 6–10 air-drawn gestures (circle, zigzag, flick…) with DEEPCRAFT on the IMU; each "spell" toggles smart lights over Wi-Fi (Hue/WLED/Home Assistant). Add a voice incantation with KWS for a two-factor spell.

### F6. Cheating Rock-Paper-Scissors Robot ★★
The camera sees your hand forming the shape at 30 fps and the board picks the winning counter ~100 ms before you finish. Start from the `deploy-vision` RPS example. Add an "honest mode" to compare win rates, and a servo hand or display. Hilarious at demos.

### F7. Cat Door Bouncer ★★★
Radar wakes the camera, and the camera classifies *your* cat vs other cats, raccoons or "cat with a mouse in its mouth" (deny entry!). Drives a solenoid latch.

### F8. Bark/Meow Translator & Pet Diary ★★
Classify dog/cat vocalisations (bark, whine, howl, growl, meow types) and keep a timeline: "Rex was anxious 14:02–14:20". Push a phone notification over Wi-Fi.

### F9. Snore & Sleep Lab 🆕 ★★★
Radar breathing rate and movement (I1-lite) plus the snore Ready Model, with stages estimated from motion. Morning report on a web page served by the board. No wearable.

### F10. Haunted Halloween Prop ★★
Radar detects someone approaching at 2 m, the camera checks "adult or kid?", and the prop plays a matching scare: a PC soundboard via USB audio, or J8 speaker if soldered. Triggers relays for fog and lights.

### F11. Air-Writing Digits & Letters ★★
Write in the air with the kit; the IMU trajectory goes through a 1D-CNN to text typed via BLE/USB HID. A real "pen without paper".

### F12. Posture & Focus Coach ★★
Kit on your monitor. Radar measures distance and lean, the mics hear typing rhythm, the camera optionally checks posture. It nudges you after 20 minutes of slouching (RGB LED goes amber).

### F13. Applause-O-Meter / Party Lights ★
Sound-level and beat detection drive WLED or Hue over Wi-Fi. Seven kits around a party give spatial loudness.

### F14. Bicycle / Skateboard Black Box ★★★
IMU crash detection, barometer climb/descent, magnetometer heading, and a ring buffer that saves the 30 s before an impact to flash. Optional camera snapshot. Ride stats over BLE to a phone.

### F15. Hand-Gesture Game Controller ★★
Radar + IMU become a USB-HID gamepad on J2. Play Pong, Flappy-style games, or emulators with swipes and tilts. Use 2 kits for two-player.

### F16. Wildlife Camera Trap ★★★
Radar is a better trigger than PIR: it sees through foliage. Battery-powered via J3. On a trigger, take a camera frame, classify the species on the NPU, and keep only the interesting images (to QSPI flash), uploaded over Wi-Fi when in range.

### F17. Magnetic Treasure Hunt / Stud Finder 🆕 ★
Hide magnets around the house; the BMM350 gives a hot/cold LED and sound. The same code finds wall studs (nails) and wires.

### F18. "Who's Behind Me?" Desk Guard ★
Radar behind your monitor detects someone approaching your desk and locks the screen or switches the window via USB HID (Win+L or Alt+Tab).

### F19. Plant/Room "Breath" Monitor ★
SHT40 humidity shows who's in a closed room (CO₂ proxy via humidity rise); combine with radar presence for a "room needs airing" LED.

### F20. Elevator Floor Logger ★
Barometer alone: count floors travelled per day, detect elevator vs stairs (the IMU confirms steps), and run a stair-climbing leaderboard across 7 kits/people.

---

## 🧪 R. Research-y / learning showcases

| Project | Idea |
|---|---|
| **R1. NPU benchmark suite** | Run MLPerf-Tiny models (KWS, VWW, ResNet, AD) on CM33 / CM33+NNLite / CM55 / CM55+U55. Publish latency, energy and memory. **Nobody has published this for PSOC Edge**, so it's a great blog post or paper |
| **R2. Radar + camera fusion dataset** | Synchronised radar cube + video for labelling (like the Rutronik tool, but with the USB camera). Publish an open dataset |
| **R3. Edge Impulse → PSOC Edge pipeline** | 🆕 Write the missing how-to: EI project → int8 TFLite → Vela → ModusToolbox app |
| **R4. Zephyr vs FreeRTOS vs MicroPython** | Same sensor-to-MQTT app in three stacks; compare footprint, power and dev time |
| **R5. Ultra-low-power always-on** | KWS on the CM33+NNLite in LP/ULP mode with the CM55 off. Measure µA (power through J3, KitProg off) |
| **R6. Sound DoA with 2 mics, done properly** | GCC-PHAT vs a learned DoA model; quantify accuracy vs the DEEPCRAFT Ready Model |

---

## 🧰 Building blocks you'll reuse everywhere

1. **Sensor → MQTT skeleton** (CM33 Wi-Fi + CM55 inference over IPC). Most projects above start from this.
2. **USB-camera frame grabber** from `deploy-vision` / `face-id` (YUYV → RGB565/grayscale → model input).
3. **Radar front-end** (driver, range-FFT, Doppler-FFT, presence) using `sensor-xensiv-bgt60trxx` + `sensor-dsp`.
4. **BLE HID** device (keyboard / media keys).
5. **USB device classes** on J2: HID, audio, (MIDI, CDC) via emUSB-Device.
6. **Data logger to QSPI LittleFS** for collecting training data in the field without a PC.

## Suggested roadmap
1. **Week 1–2:** Learning path levels 0–2 on 2 kits. Build the MQTT skeleton (building block 1).
2. **Week 3–4:** F1 Radar Speed Gun + F2 Gesture Remote (radar fluency + BLE).
3. **Month 2:** I3 Predictive Maintenance (the full DEEPCRAFT workflow) + F6 RPS robot (vision + NPU).
4. **Month 3+:** a flagship. M1 Acoustic Triangulation Net or I1 Vital-Signs Radar.
