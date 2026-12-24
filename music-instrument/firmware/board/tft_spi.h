/*******************************************************************************
 * tft_spi.h - Reusable 240x320 SPI TFT Driver for Infineon KIT_PSE84_AI
 *
 * Uses hardware SCB10 SPI on J14 (3.3 V header):
 *   SCK   -> P16_0 (J14 pin 6)  SCB10_SPI_CLK
 *   MOSI  -> P16_1 (J14 pin 5)  SCB10_SPI_MOSI
 *   MISO  -> P16_2 (J14 pin 8)  SCB10_SPI_MISO
 *   CS    -> P16_3 (J14 pin 7)  GPIO output (active LOW, touch-bus friendly)
 *   DC    -> P16_4 (J14 pin 10) GPIO output (LOW=cmd, HIGH=data)
 *   RESET -> P16_6 (J14 pin 12) GPIO output (active LOW)
 *
 * Auto-detects ST7789P3 (0x8181B3), ST7789 (0x85xxxx), and ILI9341 (0x9341).
 * Colors passed to fill/rect APIs are standard RGB565 (0xF800 = RED).
 * Pixels streamed to tft_blit_rgb565_be() are big-endian (wire order).
 * Pixels streamed to tft_blit_rgb565_le() are little-endian (LVGL default)
 * and byte-swapped on the fly inside the FIFO loop (zero extra RAM!).
 ******************************************************************************/
#ifndef TFT_SPI_H
#define TFT_SPI_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "cy_pdl.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TFT_NATIVE_W   240U
#define TFT_NATIVE_H   320U

/* Standard RGB565 palette */
#define TFT_BLACK      0x0000U
#define TFT_WHITE      0xFFFFU
#define TFT_RED        0xF800U
#define TFT_GREEN      0x07E0U
#define TFT_BLUE       0x001FU
#define TFT_CYAN       0x07FFU
#define TFT_MAGENTA    0xF81FU
#define TFT_YELLOW     0xFFE0U
#define TFT_ORANGE     0xFD20U
#define TFT_PURPLE     0x780FU
#define TFT_GRAY       0x8410U
#define TFT_DKGRAY     0x2104U
#define TFT_NAVY       0x000FU

typedef enum {
    TFT_DRV_UNKNOWN  = 0,
    TFT_DRV_ST7789P3 = 1,
    TFT_DRV_ST7789   = 2,
    TFT_DRV_ILI9341  = 3
} tft_driver_t;

typedef struct {
    tft_driver_t driver;
    uint8_t      id[4];
    uint16_t     width;
    uint16_t     height;
    uint8_t      rotation;
    bool         invert;
    bool         bgr;
    uint32_t     spi_hz;
} tft_state_t;

/* Initialize GPIOs, SCB10 clock & SPI, probe controller ID, run panel init. */
cy_rslt_t tft_init(uint32_t target_hz, uint8_t rotation);

/* Query current state / driver name */
const tft_state_t *tft_get_state(void);
const char        *tft_driver_name(tft_driver_t drv);

/* Runtime hardware settings */
uint32_t tft_set_spi_hz(uint32_t target_hz); /* returns actual Hz achieved */
void     tft_hard_reset(void);
void     tft_set_rotation(uint8_t rot);
void     tft_set_inversion(bool on);
void     tft_set_bgr(bool bgr);
void     tft_sleep(bool enable);

/* Low-level command / register read */
void tft_cmd(uint8_t cmd, const uint8_t *data, size_t len);
void tft_read_reg_bb(uint8_t cmd, uint8_t *out, size_t len);

/* Window & high-speed FIFO-burst pixel streaming */
void tft_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
void tft_fill_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color);
void tft_fill(uint16_t color);
void tft_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color, uint16_t thick);

/* Stream big-endian RGB565 (already wire order) directly to (x,y,w,h) */
void tft_blit_rgb565_be(const uint16_t *pixels, uint16_t x, uint16_t y, uint16_t w, uint16_t h);

/* Stream little-endian RGB565 (native Cortex-M / LVGL order), swapping bytes in FIFO loop */
void tft_blit_rgb565_le(const uint16_t *pixels, uint16_t x, uint16_t y, uint16_t w, uint16_t h);

/* Hardware vertical scrolling (portrait coordinate space, height 320) */
void tft_scroll_def(uint16_t top_fixed, uint16_t scroll_height, uint16_t bottom_fixed);
void tft_scroll_pos(uint16_t vsp);

/* Optional hook for future shared-bus peripherals (e.g. XPT2046 touch) */
/* background transfer (see display.c) */
#define TFT_DMA_CHAIN 10
bool tft_dma_init(void (*done)(void));
void tft_dma_rect(const uint16_t *fb, uint16_t stride, uint16_t x, uint16_t y, uint16_t w, uint16_t h);
void tft_read_gram_bb(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t *out, size_t len);

void tft_spi_transfer_raw(const uint8_t *tx, uint8_t *rx, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* TFT_SPI_H */
