#include "synth.h"
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3")
#endif

#define SR   ((float)SYNTH_RATE)
#define N    SYNTH_BLOCK
#define NV   40
#define PI_F 3.14159265f

enum { SINE, TRI, SQR, SAW, NOISE, FM, TAPE, SMP };
enum { F_NONE, F_LP, F_BP, F_HP };
enum { P_TICK, P_CHIP, P_GLASS, P_TAPE, P_WOOD };

/* What to play. Times in seconds, sweeps are exponential like WebAudio's. */
typedef struct {
    int kind; float f, to, sweep;           /* pitch, optionally gliding to "to" */
    float peak, atk, dec, wait;
    float verb, echo; bool crush;
    int filt; float fc, fc_to, fc_sweep, q;
} spec_t;

typedef struct {
    spec_t s;
    bool  on;
    int   wait, atk_n, fk_n, ck_n;          /* blocks, samples, blocks, blocks */
    float ph[3], fk, ck, env, up, dn, idx, idx_k, z1, z2, pos;
} voice_t;

static voice_t vo[NV];
static float   sine[1025], ulaw_tab[256];
static int     pack;
static float   vol, vol_to, peak_out;
static int16_t smp[20000];
static volatile uint32_t smp_n;
static uint32_t rng = 0x2545F491u;

/* held voices: radar theremin and ambient chord. *_t = target */
static struct { float f, f_t, g, g_t, fc, fc_t, v, v_t, det, ph[2], z1, z2; int life; } air;
static struct { float f[4], f_t[4], g, g_t, fc, fc_t, hi, hi_t, lo[4], top[4], z1, z2; int life; bool set; } pad;

/* effects */
#define ECHO_N 12960
static const int FDN_N[4] = { 1433, 1847, 2269, 2753 }, AP_N[2] = { 229, 613 };
static float echo_buf[ECHO_N], fdn[4][2753], ap[2][613];
static float fdn_g[4], fdn_lp[4], echo_lp, comp, hp1, hp2;
static int   echo_i, fdn_i[4], ap_i[2];

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float hz(float m) { return 440.0f * powf(2.0f, (m - 69.0f) / 12.0f); }
static inline float wrap(float p) { return p - (float)(int)p; }
static inline float sinp(float p)           /* p = phase in turns, 0..1 */
{
    float x = p * 1024.0f;
    int i = (int)x;
    return sine[i & 1023] + (x - (float)i) * (sine[(i & 1023) + 1] - sine[i & 1023]);
}
static inline float white(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float)(int32_t)rng * 4.6566129e-10f; }
static inline float blep(float p, float d)  /* rounds the step of saw and square, so high notes do not alias */
{
    if (p < d) { p /= d; return p + p - p * p - 1.0f; }
    if (p > 1.0f - d) { p = (p - 1.0f) / d; return p * p + p + p + 1.0f; }
    return 0.0f;
}
static inline float wave(int k, float *ph, float d)
{
    float p = *ph, y;
    switch (k) {
        case TRI: y = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; break;
        case SQR: y = (p < 0.5f ? 1.0f : -1.0f) + blep(p, d) - blep(wrap(p + 0.5f), d); break;
        case SAW: y = 2.0f * p - 1.0f - blep(p, d); break;
        default:  y = sinp(p);
    }
    *ph = wrap(p + d);
    return y;
}

typedef struct { float a1, a2, a3, k; } svf_t;
static svf_t svf_set(float fc, float q)
{
    float g = tanf(PI_F * clampf(fc, 20.0f, SR * 0.45f) / SR), k = 1.0f / q;
    svf_t c = { .a1 = 1.0f / (1.0f + g * (g + k)), .k = k };
    c.a2 = g * c.a1;
    c.a3 = g * c.a2;
    return c;
}
static inline float svf(const svf_t *c, int type, float x, float *z1, float *z2)
{
    float v3 = x - *z2, v1 = c->a1 * *z1 + c->a2 * v3, v2 = *z2 + c->a2 * *z1 + c->a3 * v3;
    *z1 = 2.0f * v1 - *z1;
    *z2 = 2.0f * v2 - *z2;
    return type == F_LP ? v2 : type == F_BP ? c->k * v1 : x - c->k * v1 - v2;
}

/* ------------------------------------------------------------------ starting voices */
static void play(spec_t s)
{
    voice_t *v = &vo[0];
    for (int i = 0; i < NV; i++) {
        if (!vo[i].on) { v = &vo[i]; break; }
        if (vo[i].env < v->env && !vo[i].wait) { v = &vo[i]; }          /* full: replace the quietest */
    }
    memset(v, 0, sizeof *v);
    v->s = s;
    v->wait = (int)(s.wait * SR / N);
    v->atk_n = (int)(s.atk * SR) + 1;
    v->up = s.peak / (float)v->atk_n;
    v->dn = powf(0.0001f / fmaxf(s.peak, 0.0002f), 1.0f / (s.dec * SR));
    v->fk = v->ck = 1.0f;
    if (s.to > 0.0f)    { v->fk_n = (int)(s.sweep * SR / N) + 1;    v->fk = powf(s.to / s.f, 1.0f / (float)v->fk_n); }
    if (s.fc_to > 0.0f) { v->ck_n = (int)(s.fc_sweep * SR / N) + 1; v->ck = powf(s.fc_to / s.fc, 1.0f / (float)v->ck_n); }
    v->on = true;
}
#define PLAY(...) play((spec_t){ __VA_ARGS__ })
#define HISS(t, c, r, ...) PLAY(.kind = NOISE, .filt = t, .fc = c, .q = r, __VA_ARGS__)

static void note(float m, float v, float d, bool sample)
{
    float f = hz(m);
    if (sample && smp_n) {
        float rate = powf(2.0f, (m - 60.0f) / 12.0f) * 16000.0f / SR;
        PLAY(.kind = SMP, .f = rate, .peak = v, .atk = 0.004f, .dec = 9.0f, .verb = 0.3f, .echo = 0.3f);
        return;
    }
    switch (pack) {
    case P_TICK:
        PLAY(.kind = SINE, .f = f * 1.02f, .to = f, .sweep = 0.02f, .peak = 0.34f * v, .atk = 0.002f, .dec = d * 0.7f, .verb = 0.2f, .echo = 0.35f);
        PLAY(.kind = TRI, .f = f * 2.0f, .peak = 0.12f * v, .atk = 0.001f, .dec = 0.05f);
        HISS(F_BP, 3800.0f, 3.0f, .peak = 0.22f * v, .atk = 0.001f, .dec = 0.014f);
        break;
    case P_CHIP:
        PLAY(.kind = SQR, .f = f * 2.0f, .to = f, .sweep = 0.025f, .peak = 0.16f * v, .atk = 0.002f, .dec = d, .crush = true, .echo = 0.3f);
        PLAY(.kind = SQR, .f = f, .wait = 0.05f, .peak = 0.07f * v, .atk = 0.002f, .dec = d * 0.6f, .crush = true);
        break;
    case P_GLASS:
        PLAY(.kind = FM, .f = f, .sweep = d * 2.0f + 0.2f, .q = 0.63f * v, .peak = 0.22f * v, .atk = 0.003f, .dec = d * 4.0f + 0.5f, .verb = 0.7f, .echo = 0.2f);
        break;
    case P_TAPE:
        PLAY(.kind = TAPE, .f = f, .filt = F_LP, .fc = fminf(f * 9.0f, 9000.0f), .fc_to = fmaxf(f, 120.0f), .fc_sweep = d * 1.8f, .q = 2.0f,
             .peak = 0.2f * v, .atk = 0.008f, .dec = d * 2.0f + 0.15f, .verb = 0.3f, .echo = 0.4f);
        break;
    default:
        PLAY(.kind = SINE, .f = f, .peak = 0.34f * v, .atk = 0.002f, .dec = d * 1.8f + 0.2f, .verb = 0.25f);
        if (f * 3.93f < 20000.0f) { PLAY(.kind = SINE, .f = f * 3.93f, .peak = 0.09f * v, .atk = 0.002f, .dec = 0.09f, .verb = 0.25f); }
        if (f * 9.5f < 20000.0f)  { PLAY(.kind = SINE, .f = f * 9.5f, .peak = 0.03f * v, .atk = 0.002f, .dec = 0.04f, .verb = 0.25f); }
        HISS(F_LP, 1800.0f, 1.0f, .peak = 0.08f * v, .atk = 0.001f, .dec = 0.012f);
    }
}

static bool starts(const char *s, const char *what) { return !strncmp(s, what, strlen(what)); }

static void drum(const char *k, float v)
{
    bool chip = pack == P_CHIP, soft = pack == P_WOOD || pack == P_GLASS;
    if (starts(k, "kick")) {
        PLAY(.kind = SINE, .f = soft ? 110 : 170, .to = 45, .sweep = 0.12f, .peak = 0.85f * v, .atk = 0.002f, .dec = soft ? 0.18f : 0.28f, .crush = chip);
        /* a small speaker cannot move 45 Hz: these two make the ear fill it in */
        PLAY(.kind = TRI, .f = soft ? 330 : 510, .to = 150, .sweep = 0.10f, .peak = 0.22f * v, .atk = 0.002f, .dec = 0.12f);
        HISS(F_HP, 2500, 1, .peak = 0.1f * v, .atk = 0.001f, .dec = 0.008f);
    } else if (starts(k, "snare")) {
        HISS(F_BP, soft ? 1400 : 2100, 0.8f, .peak = 0.32f * v, .atk = 0.001f, .dec = 0.16f, .crush = chip, .verb = 0.2f);
        PLAY(.kind = chip ? SQR : TRI, .f = 210, .to = 140, .sweep = 0.08f, .peak = 0.2f * v, .atk = 0.001f, .dec = 0.09f, .crush = chip);
    } else if (starts(k, "hat")) {
        HISS(F_HP, soft ? 6000 : 8500, 1, .peak = 0.2f * v, .atk = 0.001f, .dec = 0.04f, .crush = chip);
    } else if (starts(k, "clap")) {
        for (int i = 0; i < 3; i++) {
            HISS(F_BP, 1500, 1.4f, .wait = 0.013f * (float)i, .peak = 0.24f * v, .atk = 0.001f, .dec = i ? 0.11f : 0.02f, .crush = chip, .verb = 0.3f);
        }
    } else if (starts(k, "thud")) {
        PLAY(.kind = SINE, .f = 240, .to = 120, .sweep = 0.08f, .peak = 0.4f * v, .atk = 0.002f, .dec = 0.1f);
        HISS(F_LP, 900, 1, .peak = 0.12f * v, .atk = 0.001f, .dec = 0.025f);
    } else if (starts(k, "swell")) {
        HISS(F_BP, 500, 2, .fc_to = 5000, .fc_sweep = 1.4f, .peak = 0.16f * v, .atk = 1.1f, .dec = 1.1f, .verb = 1);
        for (int i = 0; i < 4; i++) { PLAY(.kind = SINE, .f = hz(72.0f + 7.0f * (float)i - (i > 1 ? 2.0f : 0.0f)), .peak = 0.035f, .atk = 0.9f, .dec = 1.4f, .verb = 1); }
    }
}

static void ui(const char *k, float v)
{
    if (starts(k, "tick")) {
        HISS(F_BP, 4200, 5, .peak = 0.2f * v, .atk = 0.0008f, .dec = 0.01f);
        PLAY(.kind = SINE, .f = 2100, .peak = 0.07f * v, .atk = 0.001f, .dec = 0.012f);
    } else if (starts(k, "toggle")) {
        PLAY(.kind = SQR, .f = 660, .peak = 0.09f * v, .atk = 0.001f, .dec = 0.035f, .echo = 0.2f);
        PLAY(.kind = SQR, .f = 990, .wait = 0.055f, .peak = 0.09f * v, .atk = 0.001f, .dec = 0.035f, .echo = 0.2f);
        HISS(F_HP, 3000, 1, .peak = 0.16f * v, .atk = 0.001f, .dec = 0.008f);
    } else if (starts(k, "swoosh")) {
        HISS(F_BP, 600, 3, .fc_to = 4800, .fc_sweep = 0.28f, .peak = 0.2f * v, .atk = 0.08f, .dec = 0.22f, .verb = 0.3f);
    } else {
        HISS(F_BP, 1700, 2, .peak = 0.3f * v, .atk = 0.001f, .dec = 0.025f);
        PLAY(.kind = TRI, .f = 180, .to = 90, .sweep = 0.08f, .peak = 0.3f * v, .atk = 0.001f, .dec = 0.08f);
        PLAY(.kind = SINE, .f = 1320, .wait = 0.05f, .peak = 0.08f * v, .atk = 0.002f, .dec = 0.11f, .echo = 0.5f);
    }
}

/* ------------------------------------------------------------------ messages */
static const char *field(const char *s, char key)               /* value of a one-letter key */
{
    const char k[5] = { '"', key, '"', ':', 0 };
    const char *p = strstr(s, k);
    return p ? p + 4 : NULL;
}
static float num(const char *s, char key, float def)
{
    const char *p = field(s, key);
    return p ? strtof(p, NULL) : def;
}

static void held_off(void) { air.g_t = 0; pad.g_t = 0; }

void synth_msg(const char *s)
{
    const char *e = field(s, 'e'), *k = field(s, 'k');
    if (!e) { return; }
    k = k ? k + 1 : "";
    float v = num(s, 'v', 1.0f);
    if (starts(e, "\"n\"")) {
        const char *i = field(s, 'i');
        note(num(s, 'm', 60), v, clampf(num(s, 'd', 0.25f), 0.02f, 4.0f), i && starts(i, "\"sample"));
    } else if (starts(e, "\"d\"")) {
        drum(k, v);
    } else if (starts(e, "\"ui\"")) {
        ui(k, v);
    } else if (starts(e, "\"air\"")) {
        if (!strstr(s, "\"on\":1")) { air.g_t = 0; return; }
        float depth = num(s, 'r', 0.3f);
        air.f_t = hz(num(s, 'm', 60));
        air.fc_t = 250.0f * powf(24.0f, num(s, 'c', 0.5f));
        air.g_t = num(s, 'a', 0.8f) * (pack == P_CHIP ? 0.08f : 0.17f);
        air.v_t = 0.1f + depth * 0.9f;
        air.det = powf(2.0f, (8.0f + depth * 14.0f) / 1200.0f) * (pack == P_GLASS ? 2.0f : 1.0f);
        if (air.life <= 0 && air.g < 1e-4f) { air.f = air.f_t; air.fc = air.fc_t; }
        air.life = (int)(0.25f * SR / N);
    } else if (starts(e, "\"pad\"")) {
        const char *p = field(s, 'm');
        for (int i = 0; p && i < 4; i++) {
            char *end;
            float m = strtof(p + 1, &end);          /* skips "[" or "," */
            if (end == p + 1) { return; }
            pad.f_t[i] = hz(m);
            if (!pad.set) { pad.f[i] = pad.f_t[i]; }
            p = end;
        }
        pad.set = true;
        pad.fc_t = 200.0f * powf(20.0f, num(s, 'c', 0.5f));
        pad.g_t = num(s, 'a', 0.5f) * (pack == P_CHIP ? 0.035f : 0.07f);
        pad.hi_t = num(s, 's', 0) * 0.9f;
        pad.life = (int)(0.6f * SR / N);
    } else if (starts(e, "\"off\"")) {
        held_off();
    } else if (starts(e, "\"st\"")) {
        const char *p = strstr(s, "\"pack\":");
        if (p) { pack = (int)clampf(strtof(p + 7, NULL), 0, 4); }
    } else if (starts(e, "\"tone\"")) {             /* test signal */
        PLAY(.kind = SINE, .f = num(s, 'f', 1000), .peak = 0.3f, .atk = num(s, 'd', 1), .dec = 0.05f);
    }
}

void synth_volume(float v, int on) { vol_to = on ? clampf(v, 0, 1) * clampf(v, 0, 1) : 0.0f; }
int  synth_voices(void) { int n = 0; for (int i = 0; i < NV; i++) { n += vo[i].on; } return n; }
float synth_peak(void) { float p = peak_out; peak_out = 0; return p; }

void synth_sample(const uint8_t *u, uint32_t n)
{
    smp_n = 0;
    if (n > sizeof smp / sizeof smp[0]) { n = sizeof smp / sizeof smp[0]; }
    float peak = 1.0f;
    for (uint32_t i = 0; i < n; i++) { peak = fmaxf(peak, fabsf(ulaw_tab[u[i]])); }
    for (uint32_t i = 0; i < n; i++) {
        float fade = fminf(1.0f, fminf((float)i, (float)(n - i)) / 160.0f);
        smp[i] = (int16_t)(ulaw_tab[u[i]] / peak * fade * 27000.0f);
    }
    smp_n = n;
}

void synth_init(void)
{
    for (int i = 0; i <= 1024; i++) { sine[i] = sinf(2.0f * PI_F * (float)i / 1024.0f); }
    for (int i = 0; i < 256; i++) {
        int u = ~i & 0xFF, a = (((u & 15) << 3) + 132) << ((u >> 4) & 7);
        ulaw_tab[i] = (float)((u & 0x80) ? 132 - a : a - 132);
    }
    for (int i = 0; i < 4; i++) { fdn_g[i] = powf(10.0f, -3.0f * (float)FDN_N[i] / (1.4f * SR)); }
}

/* ------------------------------------------------------------------ rendering */
static void render_voice(voice_t *v, float *dry, float *crush, float *verb, float *echo)
{
    if (v->wait > 0) { v->wait--; return; }
    const spec_t *s = &v->s;
    float d = s->kind == SMP ? s->f : s->f / SR;
    svf_t c = { 0 };
    if (s->filt) { c = svf_set(s->fc, s->q); }
    if (s->kind == FM && v->idx_k == 0.0f) {
        v->idx = s->q / (2.0f * PI_F);
        v->idx_k = powf(0.001f, 1.0f / (s->sweep * SR));
    }
    float *bus = s->crush ? crush : dry;
    uint32_t n = smp_n;
    for (int i = 0; i < N; i++) {
        float y;
        switch (s->kind) {
        case NOISE: y = white(); break;
        case FM:
            y = sinp(wrap(v->ph[0] + v->idx * sinp(v->ph[1]) + 1.0f));
            v->ph[0] = wrap(v->ph[0] + d);
            v->ph[1] = wrap(v->ph[1] + 3.5f * d);
            v->idx *= v->idx_k;
            break;
        case TAPE:
            y = wave(SAW, &v->ph[0], d * 0.9948f) + wave(SAW, &v->ph[1], d * 1.0064f) + wave(SINE, &v->ph[2], d * 0.5f);
            break;
        case SMP: {
            uint32_t p = (uint32_t)v->pos;
            if (p + 1u >= n) { v->on = false; return; }
            float a = smp[p], b = smp[p + 1u];
            y = (a + (b - a) * (v->pos - (float)p)) / 32768.0f;
            v->pos += d;
            break;
        }
        default: y = wave(s->kind, &v->ph[0], d);
        }
        if (s->filt) { y = svf(&c, s->filt, y, &v->z1, &v->z2); }
        if (v->atk_n > 0) { v->env += v->up; v->atk_n--; } else { v->env *= v->dn; }
        y *= v->env;
        bus[i] += y;
        verb[i] += y * s->verb;
        echo[i] += y * s->echo;
    }
    if (v->fk_n > 0) { v->fk_n--; v->s.f *= v->fk; }
    if (v->ck_n > 0) { v->ck_n--; v->s.fc *= v->ck; }
    if (v->atk_n <= 0 && v->env < 1.2e-4f) { v->on = false; }
}

static inline void glide(float *v, float to, float tau) { *v += (to - *v) * fminf(1.0f, (float)N / (tau * SR)); }

static void render_held(float *dry, float *verb)
{
    if (air.life > 0 && --air.life == 0) { air.g_t = 0; }
    if (pad.life > 0 && --pad.life == 0) { pad.g_t = 0; }
    float g0 = air.g;
    glide(&air.g, air.g_t, air.g_t > 0 ? 0.04f : 0.08f);
    if (air.g > 1e-5f) {
        static const uint8_t W1[5] = { TRI, SQR, SINE, SAW, SINE }, W2[5] = { TRI, SQR, TRI, SAW, SINE };
        glide(&air.f, air.f_t, 0.025f);
        glide(&air.fc, air.fc_t, 0.04f);
        glide(&air.v, air.v_t, 0.1f);
        svf_t c = svf_set(air.fc, 2.2f);
        for (int i = 0; i < N; i++) {
            float y = wave(W1[pack], &air.ph[0], air.f / SR) + wave(W2[pack], &air.ph[1], air.f * air.det / SR);
            y = svf(&c, F_LP, y, &air.z1, &air.z2) * (g0 + (air.g - g0) * (float)i / N);
            dry[i] += y;
            verb[i] += y * air.v;
        }
    } else { air.g = 0; }
    g0 = pad.g;
    glide(&pad.g, pad.g_t, pad.g_t > 0 ? 0.4f : 0.25f);
    if (pad.g > 1e-5f) {
        static const uint8_t W[5] = { TRI, SQR, SINE, SAW, TRI };
        glide(&pad.fc, pad.fc_t, 0.15f);
        glide(&pad.hi, pad.hi_t, 0.2f);
        for (int j = 0; j < 4; j++) { glide(&pad.f[j], pad.f_t[j], 0.3f); }
        svf_t c = svf_set(fmaxf(pad.fc, 60.0f), 1.12f);
        for (int i = 0; i < N; i++) {
            float lo = 0, hi = 0;
            for (int j = 0; j < 4; j++) {
                lo += wave(W[pack], &pad.lo[j], pad.f[j] * (1.0f + 0.0035f * ((float)j - 1.5f)) / SR);
                hi += wave(SINE, &pad.top[j], 4.0f * pad.f[j] * (1.0f + 0.005f * ((float)j - 1.5f)) / SR);
            }
            float y = (svf(&c, F_LP, lo, &pad.z1, &pad.z2) + hi * pad.hi) * (g0 + (pad.g - g0) * (float)i / N);
            dry[i] += y;
            verb[i] += y * 0.8f;
        }
    } else { pad.g = 0; }
}

void synth_render(int16_t out[N])
{
    float dry[N] = { 0 }, crush[N] = { 0 }, verb[N] = { 0 }, echo[N] = { 0 };
    for (int i = 0; i < NV; i++) { if (vo[i].on) { render_voice(&vo[i], dry, crush, verb, echo); } }
    render_held(dry, verb);

    static svf_t hp;
    if (hp.k == 0.0f) { hp = svf_set(140.0f, 0.75f); }          /* the speaker cannot play lower: save its cone and the power */
    float v0 = vol;
    glide(&vol, vol_to, 0.02f);
    for (int i = 0; i < N; i++) {
        float x = dry[i] + floorf(crush[i] * 6.0f + 0.5f) / 6.0f;

        /* echo: 0.27 s, darker each time round */
        float e = echo_buf[echo_i];
        echo_lp += 0.29f * (e - echo_lp) + 1e-20f;
        echo_buf[echo_i] = echo[i] * 0.22f + echo_lp * 0.34f;
        if (++echo_i == ECHO_N) { echo_i = 0; }
        x += echo_lp;

        /* reverb: two diffusers into a four-line feedback network */
        float r = verb[i] * 0.3f;
        for (int a = 0; a < 2; a++) {
            float z = ap[a][ap_i[a]], w = r - 0.6f * z;
            ap[a][ap_i[a]] = w + 1e-20f;
            r = z + 0.6f * w;
            if (++ap_i[a] == AP_N[a]) { ap_i[a] = 0; }
        }
        float t[4], sum = 0;
        for (int l = 0; l < 4; l++) {
            fdn_lp[l] += 0.45f * (fdn[l][fdn_i[l]] - fdn_lp[l]) + 1e-20f;
            t[l] = fdn_lp[l] * fdn_g[l];
            sum += t[l];
        }
        for (int l = 0; l < 4; l++) {
            fdn[l][fdn_i[l]] = r + t[l] - 0.5f * sum;
            if (++fdn_i[l] == FDN_N[l]) { fdn_i[l] = 0; }
        }
        x += 0.5f * (t[0] - t[1] + t[2] - t[3]);

        /* louder and even: high-pass, compress, round off the peaks */
        x = svf(&hp, F_HP, x, &hp1, &hp2) * 2.4f;
        float a = fabsf(x);
        comp += (a > comp ? 0.01f : 0.0001f) * (a - comp);
        if (comp > 0.3f) { x *= 0.3f / comp + 0.25f * (1.0f - 0.3f / comp); }
        x = x / sqrtf(1.0f + x * x) * 1.15f;
        x = clampf(x, -1.0f, 1.0f) * (v0 + (vol - v0) * (float)i / N);
        a = fabsf(x);
        if (a > peak_out) { peak_out = a; }
        out[i] = (int16_t)(x * 32000.0f);
    }
}
