/* Left PDM microphone at 16 kHz: level, 16 spectrum bands and a 1.25 s sample recorder. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define MIC_REC_LEN 20000u      /* 1.25 s, one mu-law byte per sample */

bool mic_init(void);
/* Every 256 new samples: level in dBFS and 16 log-spaced bands (0..1). */
bool mic_poll(float *db, float bands[16]);
void mic_record_start(void);
bool mic_record_done(void);                 /* true once per finished recording */
const uint8_t *mic_record_data(void);
