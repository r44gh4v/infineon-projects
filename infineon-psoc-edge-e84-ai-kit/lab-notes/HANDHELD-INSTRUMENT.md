# Handheld interactive instrument

## Concept

A handheld instrument that turns movement into sound and gives visible feedback while you play. Tilt shapes a voice, a deliberate wrist flick accents the rhythm, and a free-hand gesture can transform a held phrase. The instrument should be playable after a short introduction.

## First playable version

- **Pulse.** Tilt left or right to sweep a filter. Tilt forward to change note length. Use a calibrated neutral position and smooth both controls. A sharp flick adds a percussion hit on the next beat subdivision.
- **Feedback.** Show tempo, play state, tilt and triggered notes. Keep a physical mute control and make recalibration easy to find.
- **Sound.** Use one synthesized bass voice and one percussion voice. Provide a reproducible default preset and a bounded output level.
- **Test.** Ask someone to start the pulse, change its tone, trigger an accent and mute it. Note where they hesitate or cause an accidental trigger.

## Features and order of integration

| Feature | Role |
|---|---|
| BMI270 six-axis IMU | Main input. Relative tilt and deliberate transients give immediate control. |
| TLV320DAC3100 DAC and amplifier | Drive mono audio from the board. Verify J8 population, speaker load and harness for this board revision. Prove an I²S tone before running continuous DMA audio. |
| MIPI DSI | Bring up the Waveshare 4.3-inch 800×480 reference panel with Infineon's LVGL example. Confirm cable and power requirements, then check the assembly in hand. |
| 60 GHz radar | Add one free-hand action, such as holding an effect. Check false triggers while the whole device is moving and compare with the stationary case. Start from the verified bounded acquisition path. |
| PDM microphones | Use loudness or onset to add an accent. Test with the built-in speaker playing and measure how often the instrument triggers itself. A dedicated listening mode is an option. |
| Camera and Ethos-U55 | Prototype a later visual gesture mode once the USB module is identified and capture works. Use local processing and show when the camera is active. |
| DSP | Use deterministic synthesis, filter, envelope and onset detection code. Profile before moving work to Helium or choosing a classifier for the NPU. |

Hardware references: [Infineon kit guide](https://www.infineon.com/assets/row/public/documents/30/44/infineon-kit-pse84-ai-user-guide-usermanual-en.pdf#page=64), [audio driver](https://github.com/Infineon/audio-codec-tlv320dac3100), and [LVGL example and display support](https://github.com/Infineon/mtb-example-psoc-edge-gfx-lvgl-demo).

## Implementation milestones

1. **Play it on the desk.** Use e84-shell motion data with a host synth and a simple feedback screen. Tune the mapping with a second player before committing to the enclosure.
2. **Prove audio and display separately.** Play a steady tone through the board. Run LVGL on the candidate display. Record the working parts, launch steps and logs so others can reuse them.
3. **Integrate on the kit.** Create a separate ModusToolbox application. Give audio its own clock and DMA buffers, send timestamped sensor events to the audio engine, and update the display independently. Initial targets are zero underruns in ten minutes and under 30 ms for immediate continuous control. Measure quantized note delay separately.
4. **Add gestures.** Try one radar action and one microphone action in isolation and together. Record missed and false triggers before deciding what belongs in the regular performance mode.
5. **Fit it in the hand.** Measure typical and peak power while playing. Then make choices about grip, speaker cavity, radar clearance and portable power.

## Visual direction

Take cues from Marathon's bold typography, vibrant accents and industrial markings. Use original symbols, type, enclosure graphics and sounds. Consider a high-visibility accent for each mode, large musical readouts, and a pulse indicator driven by the rhythm. Give mute, playing and armed states visibly different treatments. [Bungie's discussion of the visual direction](https://blog.playstation.com/2026/01/19/marathon-releases-march-5-new-limited-edition-dualsense-controller-revealed/).

## Shared kit resources

Start with the [shared setup guide](01-SETUP-GUIDE.md), [learning path](02-LEARNING-PATH.md) and [project ideas](03-PROJECT-IDEAS.md). Keep the instrument app independent and add verified speaker, display and sensor bring-up steps to the shared material. [Current hardware evidence](BENCH.md).
