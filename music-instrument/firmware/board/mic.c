#include "mic.h"
#include "cybsp.h"
#include <math.h>
#include <string.h>

#define MIC_CH_L  (2U)
#define MIC_CH_R  (3U)
#define RING      1024u
#define NFFT      256

static volatile int16_t ring[RING];
static volatile uint32_t wr;
static uint8_t rec[MIC_REC_LEN];          /* G.711 mu-law */
static volatile uint32_t rec_n = MIC_REC_LEN;
static volatile bool rec_active, rec_ready;

static uint8_t ulaw(int16_t s)
{
    int v = s, sign = 0;
    if (v < 0) { v = -v; sign = 0x80; }
    if (v > 32635) { v = 32635; }
    v += 132;
    int e = 7;
    for (int m = 0x4000; e > 0 && !(v & m); m >>= 1) { e--; }
    return (uint8_t)~(sign | (e << 4) | ((v >> (e + 3)) & 0x0F));
}

static void mic_isr(void)
{
    uint8_t cnt = Cy_PDM_PCM_Channel_GetNumInFifo(CYBSP_PDM_HW, MIC_CH_L);
    while (cnt--) {
        int16_t s = (int16_t)Cy_PDM_PCM_Channel_ReadFifo(CYBSP_PDM_HW, MIC_CH_L);
        ring[wr % RING] = s;
        wr++;
        if (rec_active) {
            rec[rec_n++] = ulaw(s);
            if (rec_n >= MIC_REC_LEN) { rec_active = false; rec_ready = true; }
        }
    }
    cnt = Cy_PDM_PCM_Channel_GetNumInFifo(CYBSP_PDM_HW, MIC_CH_R);
    while (cnt--) { (void)Cy_PDM_PCM_Channel_ReadFifo(CYBSP_PDM_HW, MIC_CH_R); }
    Cy_PDM_PCM_Channel_ClearInterrupt(CYBSP_PDM_HW, MIC_CH_L, CY_PDM_PCM_INTR_MASK);
    Cy_PDM_PCM_Channel_ClearInterrupt(CYBSP_PDM_HW, MIC_CH_R, CY_PDM_PCM_INTR_MASK);
}

bool mic_init(void)
{
    if (Cy_PDM_PCM_Init(CYBSP_PDM_HW, &CYBSP_PDM_config) != CY_PDM_PCM_SUCCESS) { return false; }
    if (Cy_PDM_PCM_Channel_Init(CYBSP_PDM_HW, &channel_2_config, MIC_CH_L) != CY_PDM_PCM_SUCCESS) { return false; }
    if (Cy_PDM_PCM_Channel_Init(CYBSP_PDM_HW, &channel_3_config, MIC_CH_R) != CY_PDM_PCM_SUCCESS) { return false; }
    Cy_PDM_PCM_Channel_Enable(CYBSP_PDM_HW, MIC_CH_L);
    Cy_PDM_PCM_Channel_Enable(CYBSP_PDM_HW, MIC_CH_R);
    Cy_PDM_PCM_Channel_ClearInterrupt(CYBSP_PDM_HW, MIC_CH_L, CY_PDM_PCM_INTR_MASK);
    Cy_PDM_PCM_Channel_SetInterruptMask(CYBSP_PDM_HW, MIC_CH_L, CY_PDM_PCM_INTR_RX_TRIGGER | CY_PDM_PCM_INTR_RX_OVERFLOW);
    const cy_stc_sysint_t irq = { .intrSrc = CYBSP_PDM_CHANNEL_2_IRQ, .intrPriority = 3U };
    if (Cy_SysInt_Init(&irq, mic_isr) != CY_SYSINT_SUCCESS) { return false; }
    NVIC_EnableIRQ(irq.intrSrc);
    Cy_PDM_PCM_Activate_Channel(CYBSP_PDM_HW, MIC_CH_L);
    Cy_PDM_PCM_Activate_Channel(CYBSP_PDM_HW, MIC_CH_R);
    return true;
}

static void fft256(float *re, float *im)
{
    for (int i = 1, j = 0; i < NFFT; i++) {
        int bit = NFFT >> 1;
        for (; j & bit; bit >>= 1) { j ^= bit; }
        j ^= bit;
        if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (int len = 2; len <= NFFT; len <<= 1) {
        float ang = -6.2831853f / (float)len, sr = cosf(ang), si = sinf(ang);
        for (int i = 0; i < NFFT; i += len) {
            float wr_ = 1.0f, wi = 0.0f;
            for (int k = 0; k < len / 2; k++) {
                int a = i + k, b = a + len / 2;
                float xr = re[b] * wr_ - im[b] * wi, xi = re[b] * wi + im[b] * wr_;
                re[b] = re[a] - xr; im[b] = im[a] - xi;
                re[a] += xr;        im[a] += xi;
                float n = wr_ * sr - wi * si;
                wi = wr_ * si + wi * sr;
                wr_ = n;
            }
        }
    }
}

bool mic_poll(float *db, float bands[16])
{
    /* FFT bin edges (62.5 Hz per bin), roughly logarithmic up to 8 kHz */
    static const uint8_t edge[17] = { 1, 2, 3, 4, 5, 6, 8, 10, 13, 17, 22, 29, 38, 50, 66, 90, 128 };
    static uint32_t done;
    if (wr - done < NFFT) { return false; }
    done = wr;
    uint32_t start = done - NFFT;
    static float re[NFFT], im[NFFT], win[NFFT];
    static bool init;
    if (!init) {
        for (int i = 0; i < NFFT; i++) { win[i] = 0.5f - 0.5f * cosf(6.2831853f * (float)i / (NFFT - 1)); }
        init = true;
    }
    float mean = 0.0f;
    for (int i = 0; i < NFFT; i++) { re[i] = (float)ring[(start + i) % RING]; mean += re[i]; }
    mean /= NFFT;
    float sum = 0.0f;
    for (int i = 0; i < NFFT; i++) {
        float s = re[i] - mean;
        sum += s * s;
        re[i] = s * win[i];
        im[i] = 0.0f;
    }
    float rms = sqrtf(sum / NFFT);
    *db = rms > 0.5f ? 20.0f * log10f(rms / 32768.0f) : -96.0f;
    fft256(re, im);
    for (int b = 0; b < 16; b++) {
        float e = 0.0f;
        for (int k = edge[b]; k < edge[b + 1]; k++) {
            float p = re[k] * re[k] + im[k] * im[k];
            if (p > e) { e = p; }
        }
        float amp = sqrtf(e) / (NFFT / 4.0f);                        /* ADC counts */
        float v = (20.0f * log10f(amp / 32768.0f + 1e-6f) + 78.0f) / 50.0f;
        bands[b] = v < 0 ? 0 : (v > 1 ? 1 : v);
    }
    return true;
}

void mic_record_start(void)
{
    NVIC_DisableIRQ(CYBSP_PDM_CHANNEL_2_IRQ);
    rec_n = 0;
    rec_ready = false;
    rec_active = true;
    NVIC_EnableIRQ(CYBSP_PDM_CHANNEL_2_IRQ);
}

bool mic_record_done(void)
{
    if (!rec_ready) { return false; }
    rec_ready = false;
    return true;
}

const uint8_t *mic_record_data(void) { return rec; }
