# TESSERA

A sensor-played light and sound toy on the PSOC Edge E84 AI kit. The board senses, draws and decides
the notes, and plays them on its own speaker, the laptop, or both. It needs only USB power to play.

## Play it
From this folder, with the kit plugged in and no other program using its serial port:

    ../infineon-psoc-edge-e84-ai-kit/.venv/Scripts/python.exe host/bridge.py

Open http://127.0.0.1:8484. **Play on** has a switch and a volume for the board speaker and for the laptop.
After a reset the board speaker is on and the laptop is off.

**Port** picks the serial port: Automatic uses the first kit found, or choose one (kits show the first four
characters of their serial number). Disconnect frees the port for flashing or a serial terminal. The choice
lasts until the bridge stops; `--port COM9` starts it on a given port.

| Scene | What to do |
|---|---|
| MOSAIC | tilt rolls the marble, each tile is a note; tap = chord, shake = scatter |
| AIR | hold a hand over the radar and move it: pitch and tone; circle = loop, swipes = sound and octave |
| BEAT | tilt moves the cursor, tap toggles a step, shake = new pattern, height = tempo |
| SPECTRA | room sound; clap; hold SW1 to record, tap to play the recording |
| ORBIT | turning the board picks the key, tapping adds orbits, breathing on it shimmers |

SW1 short: next scene. SW1 long: centre (in BEAT: clear, in SPECTRA: record). Face down: mute.

## Serial commands (1,000,000 baud, also from the web page)
- `scene next|<name>`, `pack tick|chip|glass|tape|wood`, `scale next`, `root 0-11`, `bpm n`, `mute`, `recenter`
- `flip tx|ty|tswap` tilt directions, `flip rx|ry|rswap` radar directions. These last until reset;
  the defaults are in `app_init()` in `firmware/core/app.c`.
- `lcd rate 39|50|60` panel refresh, `lcd mhz n` display bus speed, `lcd test` write/read-back check
- `speaker on|off|test`, `vol 0-100` board speaker; `laptop on|off`; `spk` audio core health
- `stat` health and timing, `wobble n` fakes tilting for n seconds, `help` lists the rest

## Build and test
    python build.py [--flash PROBE_SERIAL]
    python tests/run_tests.py          # logic on the laptop
    python tests/speaker_check.py      # plays a tone, listens with the board's mic (choose Disconnect in the Port menu first)
    python tests/board.py stat "wobble 5" sleep:4 stat png:shot.png

Use the kit's `.venv` Python. `build.py` generates the app in the kit's `workspace/e84-instrument`; edit here, not there.

## Board speaker
- Speaker on J8, 4 ohm or more. Gain is the DAC's lowest (6 dB): roughly 0.3 W at most into 15 ohm.
- The CM55 runs the synth (`firmware/audio/synth.c`, same five packs as the browser) at 48 kHz and feeds the
  TLV320DAC3100 over I2S. The CM33 sends it the same JSON lines through shared memory (`firmware/shared/spk_link.h`).
- The TDM FIFO interrupt asks for 32 frames at a time, as in Infineon's `mtb-example-psoc-edge-i2s`. DAC registers
  follow the TI datasheet (SLAS671C, section 6.3.10.15).
- A small speaker cannot play deep bass, so everything below 140 Hz is filtered out.

## Why it is smooth
- Pixels and radar samples move by DMA. The CPU never waits for either. Only changed areas are sent.
- Radar maths runs in slices of about 0.25 ms between motion readings.
- Tilt comes from gyro plus accelerometer, so it does not trail behind the hand.
- Serial output goes through a ring buffer.
- DMA sources must be in RAM: a source word in flash made the radar read fail.
