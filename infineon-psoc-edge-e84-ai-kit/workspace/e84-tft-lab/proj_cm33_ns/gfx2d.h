/*******************************************************************************
 * gfx2d.h - Lightweight RGB565 framebuffer 2D/3D graphics & font library
 ******************************************************************************/
#ifndef GFX2D_H
#define GFX2D_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint16_t *fb;   /* Native little-endian RGB565 pixel buffer */
    uint16_t  w;
    uint16_t  h;
} gfx_canvas_t;

static inline uint16_t gfx_rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((r & 0xF8U) << 8) | ((g & 0xFCU) << 3) | (b >> 3));
}

uint16_t gfx_hsv565(uint8_t h, uint8_t s, uint8_t v);

void gfx_clear(gfx_canvas_t *c, uint16_t color);
void gfx_pixel(gfx_canvas_t *c, int32_t x, int32_t y, uint16_t color);
void gfx_hline(gfx_canvas_t *c, int32_t x, int32_t y, int32_t w, uint16_t color);
void gfx_vline(gfx_canvas_t *c, int32_t x, int32_t y, int32_t h, uint16_t color);
void gfx_fill_rect(gfx_canvas_t *c, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color);
void gfx_rect(gfx_canvas_t *c, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color);
void gfx_line(gfx_canvas_t *c, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color);
void gfx_circle(gfx_canvas_t *c, int32_t cx, int32_t cy, int32_t r, uint16_t color);
void gfx_fill_circle(gfx_canvas_t *c, int32_t cx, int32_t cy, int32_t r, uint16_t color);
void gfx_draw_char(gfx_canvas_t *c, int32_t x, int32_t y, char ch, uint16_t fg, uint16_t bg, uint8_t scale, bool opaque);
void gfx_draw_text(gfx_canvas_t *c, int32_t x, int32_t y, const char *s, uint16_t fg, uint16_t bg, uint8_t scale, bool opaque);

#endif /* GFX2D_H */
