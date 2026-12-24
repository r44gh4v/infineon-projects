#include "speaker.h"
#include "cybsp.h"
#include "sensors.h"
#include "spk_link.h"
#include <stdio.h>
#include <string.h>

#define DAC_ADDR 0x18u
speaker_t speaker = { .volume = 70 };
static uint32_t fade_start;
static uint32_t dropped;

static bool wr(uint8_t page, uint8_t reg, uint8_t v)
{
    return i2c_reg_write(DAC_ADDR, 0, &page, 1) && i2c_reg_write(DAC_ADDR, reg, &v, 1);
}
static uint8_t rd(uint8_t page, uint8_t reg)
{
    uint8_t v = 0xFF;
    if (i2c_reg_write(DAC_ADDR, 0, &page, 1)) { (void)i2c_reg_read(DAC_ADDR, reg, &v, 1); }
    return v;
}

void speaker_boot(void)
{
    memset((void *)SPK, 0, sizeof *SPK);
    SPK->volume = (float)speaker.volume / 100.0f;
    /* 49.152 MHz / 4 = 12.288 MHz; the board support package sets 2.048 MHz (16 kHz speech) */
    const en_clk_dst_t grp = (en_clk_dst_t)CYBSP_TDM_CONTROLLER_0_CLK_DIV_GRP_NUM;
    Cy_SysClk_PeriPclkDisableDivider(grp, CY_SYSCLK_DIV_16_5_BIT, CYBSP_TDM_CONTROLLER_0_CLK_DIV_NUM);
    Cy_SysClk_PeriPclkSetFracDivider(grp, CY_SYSCLK_DIV_16_5_BIT, CYBSP_TDM_CONTROLLER_0_CLK_DIV_NUM, 3U, 0U);
    Cy_SysClk_PeriPclkEnableDivider(grp, CY_SYSCLK_DIV_16_5_BIT, CYBSP_TDM_CONTROLLER_0_CLK_DIV_NUM);
    __DSB();
}

bool speaker_init(void)
{
    static const uint8_t R[][3] = {                 /* page, register, value */
        { 0, 4, 0x00 },                             /* clock from MCLK, PLL off */
        { 0, 11, 0x81 }, { 0, 12, 0x82 }, { 0, 13, 0 }, { 0, 14, 128 },   /* 12.288 MHz / 1 / 2 / 128 = 48 kHz */
        { 0, 27, 0x00 },                            /* I2S, 16 bit, clocks are inputs */
        { 0, 60, 1 }, { 0, 116, 0 },                /* plain playback; volume by register, not by pin */
        { 1, 31, 0x04 },                            /* headphone drivers off */
        { 1, 35, 0x40 },                            /* left DAC to the left mixer, which feeds the speaker */
        { 1, 38, 0x80 },                            /* mixer to the speaker amplifier, 0 dB */
        { 1, 42, 0x04 },                            /* amplifier: lowest gain (6 dB), unmuted */
        { 0, 63, 0x90 },                            /* left DAC on, left channel data */
        { 0, 65, 0 }, { 0, 66, 0 }, { 0, 64, 0x04 }, /* 0 dB, left unmuted, right muted */
    };
    uint32_t t0 = millis();
    while (SPK->frames == 0u && millis() - t0 < 200u) { }     /* the DAC needs the clock running */
    if (SPK->frames == 0u || !wr(0, 1, 1)) { return false; }
    Cy_SysLib_Delay(2);
    for (uint32_t i = 0; i < sizeof R / sizeof R[0]; i++) { if (!wr(R[i][0], R[i][1], R[i][2])) { return false; } }
    speaker.ok = rd(0, 14) == 128u && rd(1, 42) == (0x04u | (rd(1, 42) & 1u));
    return speaker.ok;
}

void speaker_send(const char *json)
{
    if (!speaker.ok) { return; }
    if (SPK->wr - SPK->rd >= SPK_SLOTS) { dropped++; return; }
    strncpy(SPK->line[SPK->wr % SPK_SLOTS], json, SPK_LINE - 1u);     /* boot cleared the last byte */
    __DMB();
    SPK->wr++;
}

void speaker_sample(const uint8_t *ulaw, uint32_t n)
{
    memcpy(SPK->smp, ulaw, n < SPK_SMP ? n : SPK_SMP);
    __DMB();
    SPK->smp_seq++;
}

void speaker_on(bool on)
{
    if (!speaker.ok) { return; }
    speaker.on = on;
    if (on) { fade_start = 0; (void)wr(1, 32, 0x86); }           /* class-D amplifier on */
    else    { fade_start = millis() | 1u; speaker_send("{\"e\":\"off\"}"); }
    SPK->on = on;
}

void speaker_volume(int p)
{
    speaker.volume = p < 0 ? 0 : (p > 100 ? 100 : p);
    SPK->volume = (float)speaker.volume / 100.0f;
}

void speaker_tick(void)
{
    if (fade_start && millis() - fade_start > 250u) { fade_start = 0; (void)wr(1, 32, 0x06); }
}

int speaker_status(char *out, int n)
{
    int r = snprintf(out, (size_t)n, "{\"e\":\"spk\",\"ok\":%d,\"on\":%d,\"vol\":%d,\"core\":%lu,\"frames\":%lu,\"ms\":%lu,\"underflows\":%lu,"
                     "\"load\":%.1f,\"voices\":%lu,\"peak\":%.2f,\"dropped\":%lu,\"amp\":%u,\"dac\":%u,\"flags\":%u}",
                     speaker.ok, speaker.on, speaker.volume, (unsigned long)SPK->state, (unsigned long)SPK->frames, (unsigned long)millis(),
                     (unsigned long)SPK->underflows, (double)SPK->load_max / 10.0, (unsigned long)SPK->voices, (double)SPK->peak,
                     (unsigned long)dropped, rd(1, 32), rd(0, 37), rd(0, 44));
    SPK->load_max = 0;
    return r;
}
