/* Range FFT per chirp, subtract a slow background, Doppler FFT per range bin, take the strongest cell.
 * The angle comes from the phase difference between antennas in that cell. */
#pragma GCC optimize("O3")
#include "radar_dsp.h"
#include <math.h>
#include <string.h>

#define PI_F 3.14159265f

/* On the board, run the inner loops from SRAM: fetching them from external flash is several times slower. */
#ifdef __arm__
#define RD_HOT __attribute__((section(".cy_ramfunc"), noinline))
#else
#define RD_HOT
#endif

static float tw_re[RD_NS / 2], tw_im[RD_NS / 2], win_r[RD_NS], win_d[RD_NC];
static float R_re[RD_NRX][RD_NC][RD_NB], R_im[RD_NRX][RD_NC][RD_NB];

/* radix-2, n = 32 or 64 (twiddles are for 64) */
RD_HOT static void fft(float *re, float *im, int n)
{
    for (int i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) { j ^= bit; }
        j ^= bit;
        if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (int len = 2; len <= n; len <<= 1) {
        int step = RD_NS / len;
        for (int i = 0; i < n; i += len) {
            for (int k = 0; k < len / 2; k++) {
                float wr = tw_re[k * step], wi = tw_im[k * step];
                int a = i + k, b = a + len / 2;
                float xr = re[b] * wr - im[b] * wi, xi = re[b] * wi + im[b] * wr;
                re[b] = re[a] - xr; im[b] = im[a] - xi;
                re[a] += xr;        im[a] += xi;
            }
        }
    }
}

void radar_dsp_init(radar_dsp_t *s)
{
    memset(s, 0, sizeof *s);
    s->max_bin = 21;        /* ~0.8 m */
    s->snr_thr = 14.0f;
    s->min_mag = 12.0f;     /* ADC counts */
    for (int i = 0; i < RD_NS / 2; i++) {
        tw_re[i] = cosf(2.0f * PI_F * (float)i / RD_NS);
        tw_im[i] = -sinf(2.0f * PI_F * (float)i / RD_NS);
    }
    for (int i = 0; i < RD_NS; i++) { win_r[i] = 0.5f - 0.5f * cosf(2.0f * PI_F * (float)i / (RD_NS - 1)); }
    for (int i = 0; i < RD_NC; i++) { win_d[i] = 0.5f - 0.5f * cosf(2.0f * PI_F * (float)i / (RD_NC - 1)); }
}

static float wrap_pi(float a)
{
    while (a > PI_F)  { a -= 2.0f * PI_F; }
    while (a < -PI_F) { a += 2.0f * PI_F; }
    return a;
}

/* Work in progress for one frame. Each slice is short, so the caller can keep up with motion and drawing. */
static const uint16_t *W_frame;
static int   W_unit;
static float best, best_re[RD_NRX], best_im[RD_NRX];
static int   best_k, best_d;
static float peak_per_bin[RD_NB], dc_re_k[RD_NRX][RD_NB], dc_im_k[RD_NRX][RD_NB];

/* Two real chirps share one complex FFT: X1 = even part, X2 = odd part of the spectrum. */
RD_HOT static void range_pair(int rx, int c)
{
    float re[RD_NS], im[RD_NS], m0 = 0.0f, m1 = 0.0f;
    const uint16_t *p = &W_frame[c * RD_NS * RD_NRX + rx], *q = p + RD_NS * RD_NRX;
    for (int n = 0; n < RD_NS; n++) { m0 += (float)p[n * RD_NRX]; m1 += (float)q[n * RD_NRX]; }
    m0 /= RD_NS; m1 /= RD_NS;
    for (int n = 0; n < RD_NS; n++) {
        re[n] = ((float)p[n * RD_NRX] - m0) * win_r[n];
        im[n] = ((float)q[n * RD_NRX] - m1) * win_r[n];
    }
    fft(re, im, RD_NS);
    for (int k = 0; k < RD_NB; k++) {
        int j = (RD_NS - k) & (RD_NS - 1);
        R_re[rx][c][k]     = 0.5f * (re[k] + re[j]);
        R_im[rx][c][k]     = 0.5f * (im[k] - im[j]);
        R_re[rx][c + 1][k] = 0.5f * (im[k] + im[j]);
        R_im[rx][c + 1][k] = 0.5f * (re[j] - re[k]);
    }
}

RD_HOT static void doppler_bin(radar_dsp_t *s, int k)
{
    float D_re[RD_NRX][RD_NC], D_im[RD_NRX][RD_NC];
    for (int rx = 0; rx < RD_NRX; rx++) {
        float dc_re = 0.0f, dc_im = 0.0f;
        for (int c = 0; c < RD_NC; c++) { dc_re += R_re[rx][c][k]; dc_im += R_im[rx][c][k]; }
        dc_re /= RD_NC; dc_im /= RD_NC;
        if (s->frames == 0) { s->bg_re[rx][k] = dc_re; s->bg_im[rx][k] = dc_im; }
        for (int c = 0; c < RD_NC; c++) {
            D_re[rx][c] = (R_re[rx][c][k] - s->bg_re[rx][k]) * win_d[c];
            D_im[rx][c] = (R_im[rx][c][k] - s->bg_im[rx][k]) * win_d[c];
        }
        fft(D_re[rx], D_im[rx], RD_NC);
        dc_re_k[rx][k] = dc_re; dc_im_k[rx][k] = dc_im;
    }
    for (int d = 0; d < RD_NC; d++) {
        float e = 0.0f;
        for (int rx = 0; rx < RD_NRX; rx++) { e += D_re[rx][d] * D_re[rx][d] + D_im[rx][d] * D_im[rx][d]; }
        if (e > peak_per_bin[k]) { peak_per_bin[k] = e; }
        if (e > best) {
            best = e; best_k = k; best_d = d;
            for (int rx = 0; rx < RD_NRX; rx++) { best_re[rx] = D_re[rx][d]; best_im[rx] = D_im[rx][d]; }
        }
    }
}

static void decide(radar_dsp_t *s, radar_target_t *out);

void radar_dsp_begin(const uint16_t *frame)
{
    W_frame = frame;
    W_unit = 0;
    best = 0.0f; best_k = best_d = 0;
    memset(peak_per_bin, 0, sizeof peak_per_bin);
    memset(best_re, 0, sizeof best_re);
    memset(best_im, 0, sizeof best_im);
}

bool radar_dsp_slice(radar_dsp_t *s, radar_target_t *out)
{
    enum { PAIRS = RD_NRX * RD_NC / 2 };
    if (!W_frame) { return false; }
    int bins = (s->max_bin < RD_NB ? s->max_bin : RD_NB) - 2, u = W_unit++;
    if (u < PAIRS) { range_pair(u % RD_NRX, u / RD_NRX * 2); return false; }
    if (u < PAIRS + bins) { doppler_bin(s, u - PAIRS + 2); return false; }
    decide(s, out);
    W_frame = NULL;
    return true;
}

bool radar_dsp_busy(void) { return W_frame != NULL; }

void radar_dsp_process(radar_dsp_t *s, const uint16_t *frame, radar_target_t *out)
{
    radar_dsp_begin(frame);
    while (!radar_dsp_slice(s, out)) { }
}

static void decide(radar_dsp_t *s, radar_target_t *out)
{
    /* noise floor: median of the per-range peaks */
    float sorted[RD_NB];
    int n = 0;
    for (int k = 2; k < s->max_bin && k < RD_NB; k++) {
        float v = peak_per_bin[k];
        int j = n++;
        while (j > 0 && sorted[j - 1] > v) { sorted[j] = sorted[j - 1]; j--; }
        sorted[j] = v;
        s->motion[k] = sqrtf(v);
    }
    float floor_ = (n ? sorted[n / 2] : 0.0f) + 1.0f;

    /* amplitude in ADC counts: undo the window gains (NS/4 for a real tone, NC/2 for the Doppler sum) */
    out->mag = sqrtf(best / RD_NRX) / ((RD_NS / 4.0f) * (RD_NC / 2.0f));
    out->snr = best / floor_;
    out->present = s->frames >= 8 && out->snr > s->snr_thr && out->mag > s->min_mag;

    /* Learn the background only after deciding: quickly while the scene is empty, barely with a hand in it. */
    float alpha = (s->frames < 8) ? 0.5f : (out->present ? 0.003f : 0.08f);
    for (int k = 2; k < s->max_bin && k < RD_NB; k++) {
        for (int rx = 0; rx < RD_NRX; rx++) {
            s->bg_re[rx][k] += alpha * (dc_re_k[rx][k] - s->bg_re[rx][k]);
            s->bg_im[rx][k] += alpha * (dc_im_k[rx][k] - s->bg_im[rx][k]);
        }
    }

    if (out->present) {
        float off = 0.0f;
        if (best_k > 2 && best_k < s->max_bin - 1) {
            float l = sqrtf(peak_per_bin[best_k - 1]), c = sqrtf(peak_per_bin[best_k]), r = sqrtf(peak_per_bin[best_k + 1]);
            float den = l - 2.0f * c + r;
            if (den < 0.0f) { off = 0.5f * (l - r) / den; }
        }
        out->range_m = ((float)best_k + off) * RD_BIN_M;
        float p0 = atan2f(best_im[0], best_re[0]), p1 = atan2f(best_im[1], best_re[1]), p2 = atan2f(best_im[2], best_re[2]);
        out->az = wrap_pi(p2 - p0) / PI_F;
        out->el = wrap_pi(p2 - p1) / PI_F;
        int sd = best_d < RD_NC / 2 ? best_d : best_d - RD_NC;
        out->vel = (float)sd / (RD_NC * RD_CHIRP_S) * RD_LAMBDA_M * 0.5f;
        s->held++;
        if (s->held > 600) { s->held = 0; }   /* something parked for ~20 s: let the background absorb it */
    } else {
        out->range_m = 0.0f; out->az = 0.0f; out->el = 0.0f; out->vel = 0.0f;
        s->held = 0;
    }
    s->frames++;
}
