# TESSERA: a sensor-played visual sound toy on the PSOC Edge E84 AI kit

## Intent
A creative-technology experiment, not a product: use as much of the board as possible to play
sound and drive a colourful display. Sound comes out of the kit's speaker, the laptop, or both. The sound world is tactile
UI clicks, pocket-synth and soft-synth tones. The first visual idea is a colourful grid.

Not goals: industrial robustness, wireless, a finished instrument.

## Approaches considered
| | Where the music logic lives | Trade-off |
|---|---|---|
| A. Sensor streamer | Board streams raw values; laptop decides everything | Fastest to iterate, but the display cannot be tightly in step with the sound, and nothing carries over to a standalone device |
| B. Board is the instrument (first version) | Board does sensing, gestures, scenes, notes and drawing; laptop is only a sound module | Display and notes stay in step; swapping the laptop for an on-board I2S speaker later changes only the sound layer. Sound design lives in the browser |
| **C. All on board, including synthesis (now)** | As B, plus a synth on the CM55 | Added when a speaker was wired to J8. The laptop synth stays as a second output |

The design follows the user's standing instruction to work autonomously, so B was picked without a
round of questions.

## Parts
- **Firmware** (CM33, bare metal, C): sensor drivers, `core/` (portable, unit-tested on the laptop),
  display flush, serial protocol.
- **Audio core** (CM55, C): `firmware/audio`, synth and I2S output to the DAC.
- **Host** (`host/bridge.py` + `host/web/`): serial to browser bridge and a WebAudio synth.

## Scenes
| Scene | Picture | Played with |
|---|---|---|
| MOSAIC | 8x6 colour pads, a glowing marble | tilt rolls the marble over notes; tap = chord ripple; shake = scatter; radar hand = brightness |
| AIR | orb and trail over a dim grid | radar hand position = pitch and tone; swipes and circles trigger events |
| BEAT | 4 tracks x 16 steps | tilt moves the edit cursor, tap toggles, shake randomises, height = tempo |
| SPECTRA | mic spectrum mosaic | room sound and claps; SW1 long records a board-mic sample to play |
| ORBIT | compass mandala | heading = key, height = octave, breath on the humidity sensor = shimmer |

Global: face-down mutes, SW1 short = next scene, RGB LED follows the note colour.

## Left open
Radar direction signs and tilt axes depend on how the board is held, so they are runtime flags.
Ethos-U55, Wi-Fi, BLE, USB and camera are unused in this version.
