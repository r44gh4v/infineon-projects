/* TESSERA synth for the board's own speaker: plays the JSON messages of core/app.c.
 * Same five sound packs as host/web/synth.js. Portable C; tests/test_synth.c renders it to WAV. */
#pragma once
#include <stdint.h>

#define SYNTH_RATE  48000
#define SYNTH_BLOCK 32

void synth_init(void);
void synth_msg(const char *json);
void synth_volume(float v, int on);                     /* 0..1, ramped */
void synth_sample(const uint8_t *ulaw, uint32_t n);     /* 16 kHz mic recording */
void synth_render(int16_t out[SYNTH_BLOCK]);            /* mono */
int   synth_voices(void);
float synth_peak(void);                                 /* highest output since the last call, 0..1 */
