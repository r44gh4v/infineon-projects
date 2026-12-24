/* Only what changed goes to the panel, and it goes by DMA while the CPU does other work. */
#pragma GCC optimize("O3")
#include "display.h"
#include "tft_spi.h"
#include "cybsp.h"
#include <string.h>

#define TW  32                      /* one DMA burst wide */
#define TH  16
#define NX  (320 / TW)
#define NY  (240 / TH)

uint16_t display_fb[320 * 240] __attribute__((aligned(4)));
display_stat_t display_stat;

static uint32_t hash[NY][NX];
static struct { uint16_t x, y, w, h; } rects[NX * NY];
static volatile uint32_t rect_n, rect_i;
static volatile bool busy;
static uint32_t t_start;

static void next_rect(void)
{
    if (rect_i < rect_n) {
        uint32_t i = rect_i++;
        tft_dma_rect(display_fb, 320, rects[i].x, rects[i].y, rects[i].w, rects[i].h);
    } else {
        display_stat.xfer_us = (DWT->CYCCNT - t_start) / (SystemCoreClock / 1000000u);
        busy = false;
    }
}

bool display_init(uint32_t hz)
{
    tft_init(hz, 1);                /* landscape, golden ST7789P3 settings */
    return tft_dma_init(next_rect);
}

static uint32_t tile_hash(int tx, int ty)
{
    uint32_t h = 2166136261u;
    const uint32_t *p = (const uint32_t *)(const void *)&display_fb[ty * TH * 320 + tx * TW];
    for (int y = 0; y < TH; y++, p += 160) {
        for (int i = 0; i < TW / 2; i++) { h = (h ^ p[i]) * 16777619u; }
        h ^= h >> 15;
    }
    return h | 1u;
}

/* Call only when display_busy() is false. */
void display_commit(void)
{
    uint8_t dirty[NY][NX], count[NY] = { 0 };
    uint32_t n = 0, px = 0;
    for (int ty = 0; ty < NY; ty++) {
        for (int tx = 0; tx < NX; tx++) {
            uint32_t h = tile_hash(tx, ty);
            dirty[ty][tx] = h != hash[ty][tx];
            hash[ty][tx] = h;
            count[ty] = (uint8_t)(count[ty] + dirty[ty][tx]);
        }
    }
    for (int ty = 0; ty < NY; ty++) {
        if (count[ty] > NX * 7 / 10) {              /* mostly changed: send whole bands in one go */
            int e = ty + 1;
            while (e < NY && count[e] > NX * 7 / 10) { e++; }
            rects[n].x = 0; rects[n].y = (uint16_t)(ty * TH); rects[n].w = 320; rects[n].h = (uint16_t)((e - ty) * TH);
            px += 320u * rects[n].h;
            n++;
            ty = e - 1;
            continue;
        }
        for (int tx = 0; tx < NX; tx++) {
            if (!dirty[ty][tx]) { continue; }
            int e = ty + 1;
            while (e < NY && dirty[e][tx] && count[e] <= NX * 7 / 10) { dirty[e][tx] = 0; e++; }
            rects[n].x = (uint16_t)(tx * TW); rects[n].y = (uint16_t)(ty * TH); rects[n].w = TW; rects[n].h = (uint16_t)((e - ty) * TH);
            px += (uint32_t)TW * rects[n].h;
            n++;
        }
    }
    display_stat.pixels = px;
    if (n == 0u) { return; }
    rect_n = n;
    rect_i = 0;
    busy = true;
    t_start = DWT->CYCCNT;
    next_rect();
}

void display_invalidate(void) { memset(hash, 0, sizeof hash); }
bool display_busy(void) { return busy; }
