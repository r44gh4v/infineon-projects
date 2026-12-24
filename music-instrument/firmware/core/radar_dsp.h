/* Hand tracker for BGT60TR13C, gesture preset: 3 RX x 32 chirps x 64 samples.
 * Pure C: no hardware dependencies, unit-tested on the host (tests/test_core.c). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define RD_NS    64   /* samples per chirp */
#define RD_NC    32   /* chirps per frame  */
#define RD_NRX    3
#define RD_NB    (RD_NS / 2)
#define RD_FRAME (RD_NS * RD_NC * RD_NRX)

#define RD_BIN_M      0.037474f   /* c / (2 * 4 GHz) */
#define RD_CHIRP_S    0.000299787f
#define RD_LAMBDA_M   0.004958f   /* 60.5 GHz */

typedef struct {
    bool  present;
    float range_m;
    float az;      /* -1..1, sine of azimuth   (RX3 vs RX1 phase / pi) */
    float el;      /* -1..1, sine of elevation (RX3 vs RX2 phase / pi) */
    float vel;     /* m/s, sign follows Doppler bin */
    float snr;     /* peak power / noise floor */
    float mag;     /* peak amplitude, ADC counts */
} radar_target_t;

typedef struct {
    float    bg_re[RD_NRX][RD_NB], bg_im[RD_NRX][RD_NB];
    uint32_t frames;
    uint32_t held;          /* consecutive frames with a target */
    int      max_bin;       /* furthest range bin searched */
    float    snr_thr;       /* power ratio */
    float    min_mag;       /* absolute amplitude floor, ADC counts */
    float    motion[RD_NB]; /* per-range energy of the last frame, for display */
} radar_dsp_t;

void radar_dsp_init(radar_dsp_t *s);
/* frame: interleaved [chirp][sample][rx], 12-bit ADC codes */
/* Whole frame at once, or begin + slices (each well under 0.3 ms on the board) until slice returns true. */
void radar_dsp_begin(const uint16_t *frame);
bool radar_dsp_slice(radar_dsp_t *s, radar_target_t *out);
bool radar_dsp_busy(void);
void radar_dsp_process(radar_dsp_t *s, const uint16_t *frame, radar_target_t *out);
